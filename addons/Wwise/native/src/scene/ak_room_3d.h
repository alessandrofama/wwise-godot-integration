#pragma once

#include "core/types/wwise_aux_bus.h"
#include "core/utils.h"
#include "core/wwise_gdextension.h"
#include "scene/ak_event.h"
#include "scene/ak_geometry_3d.h"
#include "scene/ak_geometry_source.h"
#include "scene/ak_listener.h"
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <optional>
#include <vector>

using namespace godot;

class AkRoom3D : public Node3D
{
	GDCLASS(AkRoom3D, Node3D);

protected:
	static void _bind_methods();
	void _notification(int p_what);
	void _validate_property(PropertyInfo& p_property) const;

private:
	friend class AkAcousticsManager;

	enum class RoomSync
	{
		SUCCESS,
		RETRY,
		WAIT_FOR_CHANGE
	};
	enum class ReverbZoneSync
	{
		DONE,
		WAITING,
		FAILED
	};

	struct ContainmentPart
	{
		Ref<Resource> resource;
		Transform3D transform;
		bool operator==(const ContainmentPart& p_other) const
		{
			return resource == p_other.resource && transform == p_other.transform;
		}
	};

	mutable uint64_t containment_source_id{ 0 };
	mutable bool containment_dirty{ true };
	mutable std::vector<ContainmentPart> containment_parts;
	mutable AkGeometryFaceGroups containment_faces;
	mutable AABB containment_bounds;

	Ref<WwiseAuxBus> aux_bus;
	float reverb_level{ 1.0f };
	float transmission_loss{ 1.0f };
	NodePath associated_geometry{};
	Ref<WwiseEvent> room_tone_event;
	float aux_send_level_to_self{ 0.0f };
	bool keep_registered{ false };
	float room_priority{ 100.0f };
	AkUtils::AkRoomDistanceBehavior distance_behavior{ (
			AkUtils::AkRoomDistanceBehavior)AkRoomDistanceBehavior_Default };
	bool room_registered{ false };
	bool room_sync_pending{ true };
	bool reverb_zone_sync_pending{ true };
	bool reverb_zone_registered{ false };
	ObjectID registered_reverb_zone_parent;
	ObjectID resolved_reverb_zone_parent;
	bool geometry_sync_pending{ false };
	bool room_tone_started{ false };
	uint64_t watched_source_id{ 0 };
	uint64_t watched_geometry_id{ 0 };
	Transform3D watched_source_transform;
	std::vector<ContainmentPart> watched_parts;
	std::vector<std::pair<uint64_t, StringName>> source_connections;
	bool enable_reverb_zone{ false };
	NodePath parent_room{};
	float transition_region_width{ 1.0f };

	AkRoom3D* get_parent_room_node() const;
	AkGeometry3D* get_room_geometry() const;
	Node3D* get_containment_source() const;
	std::vector<ContainmentPart> get_containment_parts(Node3D* p_source) const;
	void watch_containment_source();
	void connect_containment_source(Node3D* p_source, AkGeometry3D* p_geometry);
	void disconnect_containment_source();
	void queue_containment_check();
	void on_volume_bounds_changed();
	void on_geometry_refreshed();
	bool needs_containment_poll() const;
	bool has_unresolved_containment_source() const;
	void update_containment_inputs(Node3D* p_source, const std::vector<ContainmentPart>& p_parts) const;
	bool update_containment_cache(Node3D* p_source) const;
	void invalidate_containment_cache();
	void clear_containment_cache() const;
	bool is_a_parent_of(const AkRoom3D* p_room) const;
	void request_wwise_sync(bool p_room, bool p_reverb_zone, bool p_reset_retry = true);
	AkRoom3D* get_valid_reverb_zone_parent() const;
	bool update_reverb_zone_parent_path();
	std::optional<AABB> get_portal_query_bounds() const;
	RoomSync sync_wwise_room();
	ReverbZoneSync sync_wwise_reverb_zone(std::vector<uint64_t>& r_dependencies);
	const AkRoom3D* get_registered_reverb_zone_parent() const;

public:
	virtual PackedStringArray _get_configuration_warnings() const override;
	virtual void _enter_tree() override;
	virtual void _exit_tree() override;

	bool has_effect_on_location(const Vector3& p_world_point) const;
	bool is_available_for_portal() const;
	const AkRoom3D* get_wwise_root_after_reverb_zone_change(
			const AkRoom3D* p_reverb_zone, const AkRoom3D* p_parent) const;
	AkRoom3D* get_root_room() const;
	Vector3 get_room_world_center() const;
	String get_room_display_name() const;

	void set_aux_bus(const Ref<WwiseAuxBus>& aux_bus);
	Ref<WwiseAuxBus> get_aux_bus() const;

	void set_reverb_level(float reverb_level);
	float get_reverb_level() const;

	void set_transmission_loss(float transmission_loss);
	float get_transmission_loss() const;

	void set_associated_geometry(const NodePath& associated_geometry);
	NodePath get_associated_geometry() const;

	void set_room_tone_event(const Ref<WwiseEvent>& p_room_tone_event);
	Ref<WwiseEvent> get_room_tone_event() const;

	void set_aux_send_level_to_self(float p_aux_send_level_to_self);
	float get_aux_send_level_to_self() const;

	void set_keep_registered(bool keep_registered);
	bool get_keep_registered() const;

	void set_room_priority(float p_room_priority);
	float get_room_priority() const;

	void set_distance_behavior(AkUtils::AkRoomDistanceBehavior p_distance_behavior);
	AkUtils::AkRoomDistanceBehavior get_distance_behavior() const;

	void set_enable_reverb_zone(bool p_enable);
	bool get_enable_reverb_zone() const;

	void set_parent_room(const NodePath& p_parent_room);
	NodePath get_parent_room() const;

	void set_transition_region_width(float p_width);
	float get_transition_region_width() const;

	// note (afama): ClassDB::add_property requires a getter even for category-only entries.
	// This dummy getter allows their headings to appear in the Inspector (workaround).
	Variant _dummy_category_getter() const { return Variant(); }
};
