#include "ak_acoustics_manager.h"

#include "ak_portal_3d.h"
#include "ak_room_3d.h"
#include "core/wwise_gdextension.h"
#include <algorithm>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <utility>
#include <vector>

std::map<const SceneTree*, AkAcousticsManager::Work> AkAcousticsManager::trees;

namespace
{
constexpr double ACOUSTICS_RETRY_DELAY = 0.5;
constexpr unsigned int ACOUSTICS_MAX_ROOM_RETRIES = 4;
constexpr double ACOUSTICS_SOURCE_CHECK_INTERVAL = 0.1;
constexpr double ACOUSTICS_EDITOR_MOTION_INTERVAL = 0.1;
constexpr double ACOUSTICS_RUNTIME_MOTION_INTERVAL = 0.5;

template <typename T> T* resolve_acoustic_node(uint64_t p_id, const SceneTree* p_tree)
{
	T* node = Object::cast_to<T>(ObjectDB::get_instance(p_id));
	return node && node->is_inside_tree() && node->get_tree() == p_tree ? node : nullptr;
}
} //namespace

void AkAcousticsManager::Deadlines::schedule(uint64_t p_id, double p_time)
{
	cancel(p_id);
	times.emplace(p_id, p_time);
	ordered.emplace(p_time, p_id);
}

void AkAcousticsManager::Deadlines::cancel(uint64_t p_id)
{
	auto it = times.find(p_id);

	if (it != times.end())
	{
		ordered.erase({ it->second, p_id });
		times.erase(it);
	}
}

bool AkAcousticsManager::Deadlines::contains(uint64_t p_id) const { return times.find(p_id) != times.end(); }

void AkAcousticsManager::Deadlines::collect(double p_now, IDs& r_due)
{
	while (!ordered.empty() && ordered.begin()->first <= p_now)
	{
		const uint64_t id = ordered.begin()->second;
		r_due.insert(id);
		times.erase(id);
		ordered.erase(ordered.begin());
	}
}

void AkAcousticsManager::install(Node* p_host)
{
	ERR_FAIL_NULL(p_host);
	ERR_FAIL_COND(!p_host->is_inside_tree());

	auto& work = trees[p_host->get_tree()];

	if (!work.manager)
	{
		auto* manager = memnew(AkAcousticsManager);
		manager->set_name("AkAcousticsManager");
		manager->set_process_mode(Node::PROCESS_MODE_PAUSABLE);
		p_host->add_child(manager, false, Node::INTERNAL_MODE_BACK);
	}
}

void AkAcousticsManager::discard_if_unused(const SceneTree* p_tree)
{
	auto it = trees.find(p_tree);

	if (it != trees.end() && !it->second.manager && it->second.rooms.empty() && it->second.portals.empty())
	{
		trees.erase(it);
	}
}

void AkAcousticsManager::notify_wwise_initialized()
{
	// Portal placement can be computed before the sound engine is ready.
	for (auto& [tree, work] : trees)
	{
		work.portal_updates.insert(work.portals.begin(), work.portals.end());
	}
}

void AkAcousticsManager::_enter_tree()
{
	auto& work = trees[get_tree()];
	ERR_FAIL_COND(work.manager && work.manager != this);
	work.manager = this;
	get_tree()->connect("tree_changed", callable_mp(this, &AkAcousticsManager::on_tree_changed));
	set_process(true);
}

void AkAcousticsManager::_exit_tree()
{
	auto it = trees.find(get_tree());

	if (it != trees.end() && it->second.manager == this)
	{
		get_tree()->disconnect("tree_changed", callable_mp(this, &AkAcousticsManager::on_tree_changed));
		it->second.manager = nullptr;
		discard_if_unused(get_tree());
	}
}

void AkAcousticsManager::on_tree_changed()
{
	auto& work = trees.at(get_tree());
	work.source_paths_changed = true;
}

void AkAcousticsManager::register_room(AkRoom3D* p_room)
{
	auto& work = trees[p_room->get_tree()];
	const uint64_t id = p_room->get_instance_id();
	work.rooms.insert(id);
	work.sources.insert(id);
	work.room_updates.insert(id);
	work.room_retry_states.erase(id);
	work.room_paths_changed = true;
	work.changed_rooms.insert(id);
}

void AkAcousticsManager::unregister_room(AkRoom3D* p_room)
{
	const SceneTree* tree = p_room->get_tree();
	auto& work = trees.at(tree);
	const uint64_t id = p_room->get_instance_id();
	work.rooms.erase(id);
	work.sources.erase(id);
	work.unresolved_sources.erase(id);
	work.room_updates.erase(id);
	work.waiting_reverb_zones.erase(id);
	work.reverb_zone_dependencies_changed.insert(id);
	work.room_retry_states.erase(id);
	work.source_checks.cancel(id);
	work.room_retries.cancel(id);
	work.room_paths_changed = true;
	work.changed_rooms.insert(id);
	discard_if_unused(tree);
}

void AkAcousticsManager::register_portal(AkPortal3D* p_portal)
{
	auto& work = trees[p_portal->get_tree()];
	work.portals.insert(p_portal->get_instance_id());
	work.portal_updates.insert(p_portal->get_instance_id());
}

void AkAcousticsManager::unregister_portal(AkPortal3D* p_portal)
{
	const SceneTree* tree = p_portal->get_tree();
	auto& work = trees.at(tree);
	const uint64_t id = p_portal->get_instance_id();
	work.portals.erase(id);
	work.portal_updates.erase(id);
	work.portal_motion.cancel(id);

	if (p_portal->portal_registered)
	{
		Wwise* wwise = Wwise::get_singleton();
		if (wwise && wwise->is_initialized())
		{
			wwise->remove_portal(p_portal);
		}
	}

	discard_if_unused(tree);
}

void AkAcousticsManager::queue_room(AkRoom3D* p_room, bool p_reset_retry)
{
	auto it = trees.find(p_room->get_tree());
	const uint64_t id = p_room->get_instance_id();
	if (it != trees.end() && it->second.rooms.count(id))
	{
		if (p_reset_retry)
		{
			it->second.room_retries.cancel(id);
			it->second.room_retry_states.erase(id);
			it->second.waiting_reverb_zones.erase(id);
		}

		it->second.room_updates.insert(id);
	}
}

void AkAcousticsManager::queue_source(AkRoom3D* p_room)
{
	auto it = trees.find(p_room->get_tree());

	if (it != trees.end() && it->second.rooms.count(p_room->get_instance_id()))
	{
		it->second.sources.insert(p_room->get_instance_id());
	}
}

void AkAcousticsManager::queue_portal(AkPortal3D* p_portal)
{
	auto it = trees.find(p_portal->get_tree());

	if (it != trees.end() && it->second.portals.count(p_portal->get_instance_id()))
	{
		it->second.portal_updates.insert(p_portal->get_instance_id());
	}
}

void AkAcousticsManager::notify_room_paths_changed(const SceneTree* p_tree)
{
	auto it = trees.find(p_tree);

	if (it != trees.end())
	{
		it->second.room_paths_changed = true;
	}
}

void AkAcousticsManager::notify_room_changed(AkRoom3D* p_room)
{
	auto it = trees.find(p_room->get_tree());

	if (it != trees.end())
	{
		it->second.changed_rooms.insert(p_room->get_instance_id());
	}
}

void AkAcousticsManager::collect_ready_reverb_zones(Work& p_work, IDs& r_reverb_zones)
{
	if (p_work.reverb_zone_dependencies_changed.empty())
	{
		return;
	}

	for (auto it = p_work.waiting_reverb_zones.begin(); it != p_work.waiting_reverb_zones.end();)
	{
		const auto& dependencies = it->second;
		const bool ready = std::any_of(dependencies.begin(), dependencies.end(),
				[&p_work](uint64_t p_id) { return p_work.reverb_zone_dependencies_changed.count(p_id) != 0; });

		if (ready)
		{
			r_reverb_zones.insert(it->first);
			it = p_work.waiting_reverb_zones.erase(it);
		}
		else
		{
			++it;
		}
	}

	p_work.reverb_zone_dependencies_changed.clear();
}

void AkAcousticsManager::queue_portals_affected_by_rooms(const SceneTree* p_tree, Work& p_work)
{
	IDs changed;
	changed.swap(p_work.changed_rooms);

	if (changed.empty() || p_work.portals.empty())
	{
		return;
	}

	IDs affected = changed;
	for (uint64_t id : p_work.rooms)
	{
		if (changed.count(id))
		{
			continue;
		}

		auto* reverb_zone = resolve_acoustic_node<AkRoom3D>(id, p_tree);
		HashSet<uint64_t> visited;

		while (reverb_zone && reverb_zone->enable_reverb_zone && !visited.has(reverb_zone->get_instance_id()))
		{
			visited.insert(reverb_zone->get_instance_id());
			reverb_zone = reverb_zone->get_parent_room_node();

			if (reverb_zone && changed.count(reverb_zone->get_instance_id()))
			{
				affected.insert(id);
				break;
			}
		}
	}

	std::vector<AABB> bounds;

	for (uint64_t id : affected)
	{
		auto* room = resolve_acoustic_node<AkRoom3D>(id, p_tree);
		if (room && room->is_available_for_portal())
		{
			if (auto room_bounds = room->get_portal_query_bounds())
			{
				bounds.push_back(*room_bounds);
			}
		}
	}

	for (uint64_t id : p_work.portals)
	{
		auto* portal = resolve_acoustic_node<AkPortal3D>(id, p_tree);
		if (!portal || portal->rooms_need_update)
		{
			continue;
		}
		if (affected.count(portal->front_room_id) || affected.count(portal->back_room_id) ||
				portal->has_room_query_point_in(bounds))
		{
			portal->rooms_need_update = true;
			p_work.portal_updates.insert(id);
		}
	}
}

const AkAcousticsManager::IDs& AkAcousticsManager::get_rooms(const SceneTree* p_tree)
{
	static const IDs empty;
	const auto it = trees.find(p_tree);
	return it == trees.end() ? empty : it->second.rooms;
}

const AkAcousticsManager::IDs& AkAcousticsManager::get_portals(const SceneTree* p_tree)
{
	static const IDs empty;
	const auto it = trees.find(p_tree);
	return it == trees.end() ? empty : it->second.portals;
}

double AkAcousticsManager::get_time(const SceneTree* p_tree)
{
	const auto it = trees.find(p_tree);
	return it == trees.end() ? 0.0 : it->second.now;
}

void AkAcousticsManager::_process(double p_delta)
{
	const SceneTree* tree = get_tree();
	auto& work = trees.at(tree);

	if (work.manager != this)
	{
		return;
	}

	const bool editor = Engine::get_singleton()->is_editor_hint();
	Wwise* wwise = Wwise::get_singleton();
	const bool wwise_initialized = !editor && wwise && wwise->is_initialized();
	const double now = work.now += p_delta;

	const auto schedule_room_retry = [&work, now](uint64_t p_id, Work::RetryPhase p_phase)
	{
		auto& retry = work.room_retry_states[p_id];
		if (retry.phase != p_phase)
		{
			retry = { p_phase };
		}
		const unsigned int attempts = ++retry.failure_attempts;
		if (attempts > ACOUSTICS_MAX_ROOM_RETRIES)
		{
			retry.blocked = true;
			return;
		}
		const double delay = ACOUSTICS_RETRY_DELAY * (1u << (attempts - 1));
		work.room_retries.schedule(p_id, now + delay);
	};

	if (std::exchange(work.room_paths_changed, false))
	{
		for (uint64_t id : work.rooms)
		{
			auto* room = resolve_acoustic_node<AkRoom3D>(id, tree);

			if (!room || !room->enable_reverb_zone)
			{
				continue;
			}

			const ObjectID previous_parent = room->resolved_reverb_zone_parent;

			if (room->update_reverb_zone_parent_path())
			{
				room->reverb_zone_sync_pending = true;
				queue_room(room, previous_parent != room->resolved_reverb_zone_parent);
				work.changed_rooms.insert(id);
			}
		}
	}

	IDs sources;
	sources.swap(work.sources);

	if (std::exchange(work.source_paths_changed, false))
	{
		sources.insert(work.unresolved_sources.begin(), work.unresolved_sources.end());
	}

	work.source_checks.collect(now, sources);

	for (uint64_t id : sources)
	{
		if (auto* room = resolve_acoustic_node<AkRoom3D>(id, tree))
		{
			room->watch_containment_source();
			work.source_checks.cancel(id);

			if (room->needs_containment_poll())
			{
				work.source_checks.schedule(id, now + ACOUSTICS_SOURCE_CHECK_INTERVAL);
			}

			work.unresolved_sources.erase(id);

			if (room->has_unresolved_containment_source())
			{
				work.unresolved_sources.insert(id);
			}
		}
	}

	if (wwise_initialized)
	{
		IDs rooms;
		rooms.swap(work.room_updates);
		work.room_retries.collect(now, rooms);
		IDs reverb_zones;

		for (uint64_t id : rooms)
		{
			auto* room = resolve_acoustic_node<AkRoom3D>(id, tree);

			if (!room || work.room_retries.contains(id))
			{
				continue;
			}

			const auto retry = work.room_retry_states.find(id);

			if (retry != work.room_retry_states.end() && retry->second.blocked)
			{
				continue;
			}

			const bool was_pending = room->room_sync_pending;
			const AkRoom3D::RoomSync result = room->sync_wwise_room();

			if (result == AkRoom3D::RoomSync::RETRY)
			{
				schedule_room_retry(id, Work::RetryPhase::ROOM);
				continue;
			}

			if (result == AkRoom3D::RoomSync::WAIT_FOR_CHANGE)
			{
				work.room_retry_states[id] = { Work::RetryPhase::ROOM, 0, true };
				continue;
			}

			if (was_pending)
			{
				work.reverb_zone_dependencies_changed.insert(id);
			}

			if (!work.waiting_reverb_zones.count(id))
			{
				reverb_zones.insert(id);
			}
		}

		collect_ready_reverb_zones(work, reverb_zones);

		while (!reverb_zones.empty())
		{
			for (uint64_t id : reverb_zones)
			{
				auto* room = resolve_acoustic_node<AkRoom3D>(id, tree);

				if (!room || room->room_sync_pending)
				{
					continue;
				}

				const bool was_registered = room->reverb_zone_registered;
				const ObjectID previous_parent = room->registered_reverb_zone_parent;
				std::vector<uint64_t> dependencies;
				const auto result = room->sync_wwise_reverb_zone(dependencies);

				if (result == AkRoom3D::ReverbZoneSync::WAITING)
				{
					work.room_retry_states.erase(id);
					work.waiting_reverb_zones.emplace(id, std::move(dependencies));
				}
				else if (result == AkRoom3D::ReverbZoneSync::FAILED)
				{
					schedule_room_retry(id, Work::RetryPhase::REVERB_ZONE);
				}
				else
				{
					work.room_retry_states.erase(id);
					if (was_registered != room->reverb_zone_registered ||
							previous_parent != room->registered_reverb_zone_parent)
					{
						work.reverb_zone_dependencies_changed.insert(id);
					}
				}
			}

			reverb_zones.clear();
			collect_ready_reverb_zones(work, reverb_zones);
		}
	}
	else if (editor)
	{
		work.room_updates.clear();
		work.reverb_zone_dependencies_changed.clear();
	}

	queue_portals_affected_by_rooms(tree, work);

	IDs portals;
	portals.swap(work.portal_updates);
	work.portal_motion.collect(now, portals);

	for (uint64_t id : portals)
	{
		auto* portal = resolve_acoustic_node<AkPortal3D>(id, tree);

		if (!portal)
		{
			continue;
		}

		if (portal->rooms_need_update)
		{
			portal->refresh_connected_rooms();
			work.portal_motion.cancel(id);
		}
		else if (portal->portal_moved)
		{
			const double due = portal->last_room_query_time +
					(editor ? ACOUSTICS_EDITOR_MOTION_INTERVAL : ACOUSTICS_RUNTIME_MOTION_INTERVAL);

			if (now < due)
			{
				work.portal_motion.schedule(id, due);
			}
			else
			{
				portal->portal_moved = false;
				if (portal->has_moved_since_room_query())
				{
					portal->refresh_connected_rooms();
				}
			}
		}
	}

	if (wwise_initialized)
	{
		for (uint64_t id : portals)
		{
			auto* portal = resolve_acoustic_node<AkPortal3D>(id, tree);

			if (portal && portal->portal_needs_update)
			{
				portal->sync_wwise_portal();
			}
		}
	}
}
