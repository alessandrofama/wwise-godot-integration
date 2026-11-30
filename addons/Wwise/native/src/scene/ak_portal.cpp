#include "ak_portal.h"

#include "ak_acoustics_manager.h"
#include "ak_room.h"
#include "core/wwise_gdextension.h"
#include <algorithm>
#include <cmath>
#include <godot_cpp/classes/engine.hpp>
#include <limits>

namespace
{
constexpr real_t PORTAL_MIN_BOX_SIZE = real_t(0.001);
constexpr real_t PORTAL_ROOM_QUERY_DISTANCE = real_t(0.01);
constexpr real_t PORTAL_ROOM_QUERY_ANGLE = real_t(Math_PI / 180.0);

bool prefers_room(const AkRoom* p_candidate, const AkRoom* p_current)
{
	if (!p_current)
	{
		return true;
	}

	const float priority = p_candidate->get_room_priority();
	const float current_priority = p_current->get_room_priority();

	return priority > current_priority ||
			(priority == current_priority && p_candidate->get_instance_id() < p_current->get_instance_id());
}

std::array<Vector3, 2> room_query_points(const Transform3D& p_transform, real_t p_half_depth)
{
	return { p_transform.xform(Vector3(0, 0, -p_half_depth)), p_transform.xform(Vector3(0, 0, p_half_depth)) };
}
} //namespace

void AkPortal::_bind_methods()
{
	ClassDB::bind_method(D_METHOD("set_box_size", "size"), &AkPortal::set_box_size);
	ClassDB::bind_method(D_METHOD("get_box_size"), &AkPortal::get_box_size);
	ClassDB::bind_method(D_METHOD("set_box_center", "center"), &AkPortal::set_box_center);
	ClassDB::bind_method(D_METHOD("get_box_center"), &AkPortal::get_box_center);
	ClassDB::bind_method(D_METHOD("set_box_state", "transform", "size", "center"), &AkPortal::set_box_state);
	ClassDB::bind_method(D_METHOD("set_initial_state", "state"), &AkPortal::set_initial_state);
	ClassDB::bind_method(D_METHOD("get_initial_state"), &AkPortal::get_initial_state);
	ClassDB::bind_method(D_METHOD("enable_portal"), &AkPortal::enable_portal);
	ClassDB::bind_method(D_METHOD("disable_portal"), &AkPortal::disable_portal);
	ClassDB::bind_method(D_METHOD("get_current_state"), &AkPortal::get_current_state);
	ClassDB::bind_method(D_METHOD("reset_portal_state"), &AkPortal::reset_portal_state);
	ClassDB::bind_method(D_METHOD("set_adjacent_room_bleed", "bleed"), &AkPortal::set_adjacent_room_bleed);
	ClassDB::bind_method(D_METHOD("get_adjacent_room_bleed"), &AkPortal::get_adjacent_room_bleed);
	ClassDB::bind_method(D_METHOD("is_portal_placement_valid"), &AkPortal::is_portal_placement_valid);
	ClassDB::bind_method(D_METHOD("get_configuration_warnings"), &AkPortal::_get_configuration_warnings);
	ClassDB::bind_method(D_METHOD("get_front_room"), &AkPortal::get_front_room);
	ClassDB::bind_method(D_METHOD("get_back_room"), &AkPortal::get_back_room);
	ClassDB::bind_method(D_METHOD("get_opposite_room", "room"), &AkPortal::get_opposite_room);
	ClassDB::bind_method(D_METHOD("get_world_extent"), &AkPortal::get_world_extent);
	ClassDB::bind_method(D_METHOD("get_portal_world_transform"), &AkPortal::get_portal_world_transform);
	ClassDB::bind_method(D_METHOD("update_connected_rooms"), &AkPortal::update_connected_rooms);
	ClassDB::bind_method(D_METHOD("set_portal"), &AkPortal::set_portal);

	ADD_SIGNAL(MethodInfo("box_changed"));
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "box_size"), "set_box_size", "get_box_size");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "box_center"), "set_box_center", "get_box_center");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "initial_state", PROPERTY_HINT_ENUM, "Disabled:0,Enabled:1"),
			"set_initial_state", "get_initial_state");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "adjacent_room_bleed", PROPERTY_HINT_RANGE, "0.0,10.0,0.01,or_greater"),
			"set_adjacent_room_bleed", "get_adjacent_room_bleed");
}

bool AkPortal::remove_portals_conflicting_with_reverb_zone(const AkRoom* p_reverb_zone, const AkRoom* p_parent)
{
	bool all_removed = true;
	Wwise* soundengine = Wwise::get_singleton();

	for (uint64_t id : AkAcousticsManager::get_portals(p_reverb_zone->get_tree()))
	{
		auto* portal = Object::cast_to<AkPortal>(ObjectDB::get_instance(id));

		if (!portal || !portal->portal_registered)
		{
			continue;
		}

		const AkRoom* front = portal->resolve_room(portal->registered_front_room_id);
		const AkRoom* back = portal->resolve_room(portal->registered_back_room_id);
		const AkRoom* front_root =
				front ? front->get_wwise_root_after_reverb_zone_change(p_reverb_zone, p_parent) : nullptr;
		const AkRoom* back_root =
				back ? back->get_wwise_root_after_reverb_zone_change(p_reverb_zone, p_parent) : nullptr;

		if (front_root == back_root)
		{
			if (!soundengine->remove_portal(portal))
			{
				all_removed = false;
				continue;
			}
			portal->portal_registered = false;
			portal->set_portal();
		}
	}

	return all_removed;
}

void AkPortal::_enter_tree()
{
	rooms_need_update = true;
	portal_needs_update = true;
	portal_moved = false;
	set_notify_transform(true);
	AkAcousticsManager::register_portal(this);
}

void AkPortal::_ready()
{
	if (!Engine::get_singleton()->is_editor_hint())
	{
		reset_portal_state();
	}
}

void AkPortal::_notification(int p_what)
{
	if (p_what == NOTIFICATION_TRANSFORM_CHANGED)
	{
		portal_moved = true;
		queue_update();
	}
	else if (p_what == NOTIFICATION_PATH_RENAMED)
	{
		queue_update();
	}
}

void AkPortal::queue_update()
{
	portal_needs_update = true;

	if (is_inside_tree())
	{
		AkAcousticsManager::queue_portal(this);
	}
}

void AkPortal::_exit_tree()
{
	AkAcousticsManager::unregister_portal(this);
	portal_registered = false;
	front_room_id = ObjectID();
	back_room_id = ObjectID();
	registered_front_room_id = ObjectID();
	registered_back_room_id = ObjectID();
}

void AkPortal::set_box_size(const Vector3& p_size) { set_box_state(get_transform(), p_size, box_center); }

Vector3 AkPortal::get_box_size() const { return box_size; }

void AkPortal::set_box_center(const Vector3& p_center) { set_box_state(get_transform(), box_size, p_center); }

Vector3 AkPortal::get_box_center() const { return box_center; }

void AkPortal::set_box_state(const Transform3D& p_transform, const Vector3& p_size, const Vector3& p_center)
{
	ERR_FAIL_COND_MSG(!p_size.is_finite() || !p_center.is_finite(), "AkPortal bounds must be finite.");

	const bool transform_changed = get_transform() != p_transform;
	const Vector3 size = p_size.maxf(PORTAL_MIN_BOX_SIZE);
	const bool bounds_changed = box_size != size || box_center != p_center;

	if (transform_changed)
	{
		set_transform(p_transform);
	}

	if (transform_changed || bounds_changed)
	{
		set_portal();
	}

	if (bounds_changed)
	{
		box_size = size;
		box_center = p_center;
		emit_signal("box_changed");
	}
}

std::array<Vector3, 12> AkPortal::get_box_corners() const
{
	const Vector3 half = box_size * 0.5f;
	const Vector3 ru = box_center + Vector3(half.x, half.y, 0);
	const Vector3 rd = box_center + Vector3(half.x, -half.y, 0);
	const Vector3 lu = box_center + Vector3(-half.x, half.y, 0);
	const Vector3 ld = box_center + Vector3(-half.x, -half.y, 0);
	const Vector3 depth(0, 0, half.z);

	return { ru - depth, rd - depth, lu - depth, ld - depth, ru + depth, rd + depth, lu + depth, ld + depth, ru, rd, lu,
		ld };
}

std::array<Vector3, 6> AkPortal::get_box_face_centers() const
{
	const Vector3 half = box_size * 0.5f;
	const Vector3 x(half.x, 0, 0), y(0, half.y, 0), z(0, 0, half.z);

	return { box_center + x, box_center - x, box_center + y, box_center - y, box_center + z, box_center - z };
}

void AkPortal::set_initial_state(AkUtils::AkAcousticPortalState p_state)
{
	initial_state = p_state;
#if defined(TOOLS_ENABLED)
	if (is_inside_tree() && Engine::get_singleton()->is_editor_hint())
	{
		update_gizmos();
	}
#endif
}

AkUtils::AkAcousticPortalState AkPortal::get_initial_state() const { return initial_state; }

void AkPortal::enable_portal()
{
	if (portal_state != AkUtils::PORTAL_STATE_OPEN)
	{
		portal_state = AkUtils::PORTAL_STATE_OPEN;
		queue_update();
	}
}

void AkPortal::disable_portal()
{
	if (portal_state != AkUtils::PORTAL_STATE_CLOSED)
	{
		portal_state = AkUtils::PORTAL_STATE_CLOSED;
		queue_update();
	}
}

AkUtils::AkAcousticPortalState AkPortal::get_current_state() const { return portal_state; }

void AkPortal::reset_portal_state()
{
	if (initial_state == AkUtils::PORTAL_STATE_OPEN)
	{
		enable_portal();
	}
	else
	{
		disable_portal();
	}
}

void AkPortal::set_adjacent_room_bleed(float p_bleed)
{
	ERR_FAIL_COND_MSG(!std::isfinite(p_bleed), "AkPortal adjacent room bleed must be finite.");
	const float bleed = Math::max(p_bleed, 0.0f);

	if (adjacent_room_bleed != bleed)
	{
		adjacent_room_bleed = bleed;
		queue_update();
	}
}

float AkPortal::get_adjacent_room_bleed() const { return adjacent_room_bleed; }

bool AkPortal::has_valid_transform() const
{
	const Transform3D transform = get_global_transform();
	const real_t determinant = transform.basis.determinant();

	if (!transform.is_finite() || !std::isfinite(determinant) || determinant == 0 ||
			!transform.xform(box_center).is_finite())
	{
		return false;
	}

	const Vector3 extent = box_size * transform.basis.get_scale().abs();
	constexpr real_t max_wwise_extent = std::numeric_limits<float>::max();

	return extent.is_finite() && extent.x * 0.5 >= std::numeric_limits<float>::min() &&
			extent.y * 0.5 >= std::numeric_limits<float>::min() &&
			extent.z * 0.5 >= std::numeric_limits<float>::min() && extent.x * 0.5 <= max_wwise_extent &&
			extent.y * 0.5 <= max_wwise_extent && extent.z * 0.5 <= max_wwise_extent &&
			transform.basis.orthonormalized().is_finite();
}

AkPortal::Placement AkPortal::get_placement() const
{
	if (is_inside_tree() && !has_valid_transform())
	{
		return Placement::INVALID_TRANSFORM;
	}

	const AkRoom* front = get_front_room();
	const AkRoom* back = get_back_room();

	if (front == back)
	{
		return front ? Placement::SAME_ROOM : Placement::BOTH_OUTDOORS;
	}

	const AkRoom* front_root = front ? front->get_root_room() : nullptr;
	const AkRoom* back_root = back ? back->get_root_room() : nullptr;

	return front_root == back_root ? Placement::SAME_REVERB_ZONE : Placement::VALID;
}

bool AkPortal::is_portal_placement_valid() const { return get_placement() == Placement::VALID; }

PackedStringArray AkPortal::_get_configuration_warnings() const
{
	PackedStringArray warnings;

	if (!is_inside_tree())
	{
		return warnings;
	}

	switch (get_placement())
	{
		case Placement::VALID:
			break;
		case Placement::BOTH_OUTDOORS:
			warnings.push_back("Both sides of the portal are Outdoors. At least one side must be inside an AkRoom.");
			break;
		case Placement::SAME_ROOM:
			warnings.push_back("Both sides of the portal are inside the same AkRoom.");
			break;
		case Placement::SAME_REVERB_ZONE:
			warnings.push_back("Both sides of the portal resolve to the same Reverb Zone hierarchy.");
			break;
		case Placement::INVALID_TRANSFORM:
			warnings.push_back(
					"The portal transform and scaled bounds must be finite and have nonzero scale on all axes.");
			break;
	}
	return warnings;
}

AkRoom* AkPortal::resolve_room(ObjectID p_room_id) const
{
	if (!p_room_id.is_valid() || !is_inside_tree())
	{
		return nullptr;
	}

	AkRoom* room = Object::cast_to<AkRoom>(ObjectDB::get_instance(p_room_id));

	return room && room->is_inside_tree() && room->get_tree() == get_tree() ? room : nullptr;
}

AkRoom* AkPortal::get_front_room() const { return resolve_room(front_room_id); }

AkRoom* AkPortal::get_back_room() const { return resolve_room(back_room_id); }

AkRoom* AkPortal::get_opposite_room(const AkRoom* p_room) const
{
	AkRoom* front = get_front_room();
	AkRoom* back = get_back_room();

	if (p_room == front)
	{
		return back;
	}

	return p_room == back ? front : nullptr;
}

Vector3 AkPortal::get_world_extent() const
{
	const Transform3D transform = is_inside_tree() ? get_global_transform() : get_transform();
	return box_size * transform.basis.get_scale().abs();
}

Transform3D AkPortal::get_portal_world_transform() const
{
	const Transform3D transform = is_inside_tree() ? get_global_transform() : get_transform();
	return Transform3D(transform.basis.orthonormalized(), transform.xform(box_center));
}

void AkPortal::find_connected_rooms(const Transform3D& p_transform, real_t p_half_depth)
{
	const auto [front_point, back_point] = room_query_points(p_transform, p_half_depth);
	const SceneTree* tree = get_tree();
	AkRoom* front = nullptr;
	AkRoom* back = nullptr;

	for (uint64_t id : AkAcousticsManager::get_rooms(tree))
	{
		auto* room = Object::cast_to<AkRoom>(ObjectDB::get_instance(id));

		if (!room || !room->is_available_for_portal())
		{
			continue;
		}

		if (prefers_room(room, front) && room->has_effect_on_location(front_point))
		{
			front = room;
		}

		if (prefers_room(room, back) && room->has_effect_on_location(back_point))
		{
			back = room;
		}
	}

	front_room_id = front ? ObjectID(front->get_instance_id()) : ObjectID();
	back_room_id = back ? ObjectID(back->get_instance_id()) : ObjectID();
}

bool AkPortal::has_room_query_point_in(const std::vector<AABB>& p_bounds) const
{
	const auto intersects = [&p_bounds](const Transform3D& transform, real_t half_depth)
	{
		const auto query_points = room_query_points(transform, half_depth);
		return std::any_of(p_bounds.begin(), p_bounds.end(),
				[&query_points](const AABB& bounds) {
					return bounds.has_point(query_points[0]) || bounds.has_point(query_points[1]);
				});
	};

	return !p_bounds.empty() &&
			((last_room_query_extent.z > 0 && intersects(last_room_query_transform, last_room_query_extent.z * 0.5)) ||
					(portal_moved && has_valid_transform() &&
							intersects(get_portal_world_transform(), get_world_extent().z * 0.5)));
}

bool AkPortal::has_moved_since_room_query() const
{
	if (!has_valid_transform())
	{
		return last_room_query_extent != Vector3();
	}

	const Transform3D transform = get_portal_world_transform();

	if (transform.origin.distance_squared_to(last_room_query_transform.origin) >=
					PORTAL_ROOM_QUERY_DISTANCE * PORTAL_ROOM_QUERY_DISTANCE ||
			!get_world_extent().is_equal_approx(last_room_query_extent))
	{
		return true;
	}

	const Basis& previous_basis = last_room_query_transform.basis;

	if ((transform.basis.determinant() < 0) != (previous_basis.determinant() < 0))
	{
		return true;
	}

	return transform.basis.get_rotation_quaternion().angle_to(previous_basis.get_rotation_quaternion()) >=
			PORTAL_ROOM_QUERY_ANGLE;
}

void AkPortal::update_connected_rooms()
{
	if (!is_inside_tree())
	{
		return;
	}

	refresh_connected_rooms();

	if (portal_needs_update)
	{
		AkAcousticsManager::queue_portal(this);
	}
}

void AkPortal::refresh_connected_rooms()
{
	const ObjectID prev_front = front_room_id;
	const ObjectID prev_back = back_room_id;

	if (has_valid_transform())
	{
		last_room_query_transform = get_portal_world_transform();
		last_room_query_extent = get_world_extent();
		find_connected_rooms(last_room_query_transform, last_room_query_extent.z * 0.5f);
	}
	else
	{
		front_room_id = ObjectID();
		back_room_id = ObjectID();
		last_room_query_extent = Vector3();
	}

	rooms_need_update = false;
	portal_moved = false;
	last_room_query_time = AkAcousticsManager::get_time(get_tree());

	portal_needs_update = portal_needs_update || prev_front != front_room_id || prev_back != back_room_id ||
			portal_registered != is_portal_placement_valid();

	if (Engine::get_singleton()->is_editor_hint())
	{
		update_configuration_warnings();
#if defined(TOOLS_ENABLED)
		update_gizmos();
#endif
	}
}

void AkPortal::set_portal()
{
	rooms_need_update = true;
	queue_update();
}

bool AkPortal::sync_wwise_portal()
{
	Wwise* soundengine = Wwise::get_singleton();

	if (!is_portal_placement_valid())
	{
		if (portal_registered && !soundengine->remove_portal(this))
		{
			return false;
		}

		portal_registered = false;
		portal_needs_update = false;
		return true;
	}

	if (soundengine->set_portal(this, get_portal_world_transform(), get_world_extent(), get_front_room(),
				get_back_room(), portal_state == AkUtils::PORTAL_STATE_OPEN, adjacent_room_bleed))
	{
		portal_registered = true;
		registered_front_room_id = front_room_id;
		registered_back_room_id = back_room_id;
		portal_needs_update = false;
		return true;
	}

	return false;
}
