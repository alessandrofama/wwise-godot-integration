#pragma once

#include <godot_cpp/classes/node.hpp>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace godot;

class AkRoom3D;
class AkPortal3D;

class AkAcousticsManager : public Node
{
	GDCLASS(AkAcousticsManager, Node);

	using IDs = std::unordered_set<uint64_t>;

	class Deadlines
	{
		std::set<std::pair<double, uint64_t>> ordered;
		std::unordered_map<uint64_t, double> times;

	public:
		void schedule(uint64_t p_id, double p_time);
		void cancel(uint64_t p_id);
		bool contains(uint64_t p_id) const;
		void collect(double p_now, IDs& r_due);
	};

	struct Work
	{
		enum class RetryPhase
		{
			ROOM,
			REVERB_ZONE
		};

		struct RoomRetryState
		{
			RetryPhase phase = RetryPhase::ROOM;
			unsigned int failure_attempts = 0;
			bool blocked = false;
		};

		AkAcousticsManager* manager = nullptr;
		IDs rooms;
		IDs portals;
		IDs sources;
		IDs unresolved_sources;
		IDs room_updates;
		IDs changed_rooms;
		IDs portal_updates;
		IDs reverb_zone_dependencies_changed;
		std::unordered_map<uint64_t, std::vector<uint64_t>> waiting_reverb_zones;
		std::unordered_map<uint64_t, RoomRetryState> room_retry_states;
		Deadlines source_checks;
		Deadlines room_retries;
		Deadlines portal_motion;
		bool room_paths_changed = false;
		bool source_paths_changed = false;
		double now = 0.0;
	};

	static std::map<const SceneTree*, Work> trees;
	static void discard_if_unused(const SceneTree* p_tree);
	static void collect_ready_reverb_zones(Work& p_work, IDs& r_reverb_zones);
	static void queue_portals_affected_by_rooms(const SceneTree* p_tree, Work& p_work);
	void on_tree_changed();

protected:
	static void _bind_methods() {}

public:
	static void install(Node* p_host);
	static void notify_wwise_initialized();
	static void register_room(AkRoom3D* p_room);
	static void unregister_room(AkRoom3D* p_room);
	static void register_portal(AkPortal3D* p_portal);
	static void unregister_portal(AkPortal3D* p_portal);
	static void queue_room(AkRoom3D* p_room, bool p_reset_retry);
	static void queue_source(AkRoom3D* p_room);
	static void queue_portal(AkPortal3D* p_portal);
	static void notify_room_paths_changed(const SceneTree* p_tree);
	static void notify_room_changed(AkRoom3D* p_room);
	static const IDs& get_rooms(const SceneTree* p_tree);
	static const IDs& get_portals(const SceneTree* p_tree);
	static double get_time(const SceneTree* p_tree);

	void _enter_tree() override;
	void _exit_tree() override;
	void _process(double p_delta) override;
};
