#pragma once

#include "core/ak_utils.h"
#include <array>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <vector>

using namespace godot;

class AkRoom3D;

class AkPortal3D : public Node3D
{
	GDCLASS(AkPortal3D, Node3D);

protected:
	static void _bind_methods();
	void _notification(int p_what);

private:
	friend class AkAcousticsManager;
	friend class AkRoom3D;

	enum class Placement
	{
		VALID,
		BOTH_OUTDOORS,
		SAME_ROOM,
		SAME_REVERB_ZONE,
		INVALID_TRANSFORM,
	};

	Vector3 box_size{ 0.9f, 2.0f, 0.3f };
	Vector3 box_center;
	AkUtils::AkAcousticPortalState initial_state{ AkUtils::PORTAL_STATE_OPEN };
	AkUtils::AkAcousticPortalState portal_state{ AkUtils::PORTAL_STATE_OPEN };
	float adjacent_room_bleed{ 1.0f };

	ObjectID front_room_id;
	ObjectID back_room_id;
	ObjectID registered_front_room_id;
	ObjectID registered_back_room_id;
	bool rooms_need_update{ true };
	bool portal_needs_update{ true };
	bool portal_registered{ false };
	bool portal_moved{ false };
	double last_room_query_time{ 0.0 };
	Transform3D last_room_query_transform;
	Vector3 last_room_query_extent;

	bool has_valid_transform() const;
	Placement get_placement() const;
	AkRoom3D* resolve_room(ObjectID p_room_id) const;
	void find_connected_rooms(const Transform3D& p_transform, real_t p_half_depth);
	bool has_room_query_point_in(const std::vector<AABB>& p_bounds) const;
	bool has_moved_since_room_query() const;
	void refresh_connected_rooms();
	void queue_update();
	bool sync_wwise_portal();
	static bool remove_portals_conflicting_with_reverb_zone(const AkRoom3D* p_reverb_zone, const AkRoom3D* p_parent);

public:
	void _enter_tree() override;
	void _ready() override;
	void _exit_tree() override;
	PackedStringArray _get_configuration_warnings() const override;

	void set_box_size(const Vector3& p_size);
	Vector3 get_box_size() const;
	void set_box_center(const Vector3& p_center);
	Vector3 get_box_center() const;
	void set_box_state(const Transform3D& p_transform, const Vector3& p_size, const Vector3& p_center);

	std::array<Vector3, 12> get_box_corners() const;
	std::array<Vector3, 6> get_box_face_centers() const;

	void set_initial_state(AkUtils::AkAcousticPortalState p_state);
	AkUtils::AkAcousticPortalState get_initial_state() const;
	void enable_portal();
	void disable_portal();
	AkUtils::AkAcousticPortalState get_current_state() const;
	void reset_portal_state();

	void set_adjacent_room_bleed(float p_bleed);
	float get_adjacent_room_bleed() const;

	bool is_portal_placement_valid() const;
	AkRoom3D* get_front_room() const;
	AkRoom3D* get_back_room() const;
	AkRoom3D* get_opposite_room(const AkRoom3D* p_room) const;
	Vector3 get_world_extent() const;
	Transform3D get_portal_world_transform() const;
	void update_connected_rooms();
	void set_portal();
};
