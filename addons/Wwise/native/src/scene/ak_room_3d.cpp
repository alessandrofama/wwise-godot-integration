#include "ak_room_3d.h"
#include "ak_acoustic_volume_3d.h"
#include "ak_acoustics_manager.h"
#include "ak_geometry_3d.h"
#include "ak_portal_3d.h"
#include <cmath>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/capsule_shape3d.hpp>
#include <godot_cpp/classes/collision_object3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/cylinder_shape3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/sphere_shape3d.hpp>
#include <godot_cpp/core/math.hpp>
#include <utility>

namespace
{
constexpr real_t ROOM_BOUNDARY_EPSILON = real_t(0.0001);

bool inside_room_box(const Vector3& p_offset, const Vector3& p_half_size)
{
	const Vector3 offset = p_offset.abs();
	return offset.x <= p_half_size.x + ROOM_BOUNDARY_EPSILON && offset.y <= p_half_size.y + ROOM_BOUNDARY_EPSILON &&
			offset.z <= p_half_size.z + ROOM_BOUNDARY_EPSILON;
}

bool is_on_room_triangle(const Vector3& a, const Vector3& b, const Vector3& c)
{
	const Vector3 normal = (b - a).cross(c - a);
	const real_t normal_squared = normal.length_squared();
	const real_t plane_offset = a.dot(normal);
	constexpr real_t epsilon_squared = ROOM_BOUNDARY_EPSILON * ROOM_BOUNDARY_EPSILON;

	if (normal_squared == 0 || plane_offset * plane_offset > epsilon_squared * normal_squared)
	{
		return false;
	}

	if (a.cross(b).dot(normal) >= 0 && b.cross(c).dot(normal) >= 0 && c.cross(a).dot(normal) >= 0)
	{
		return true;
	}

	const auto near_edge = [epsilon_squared](const Vector3& start, const Vector3& end)
	{
		const Vector3 edge = end - start;
		const real_t t = Math::clamp(-start.dot(edge) / edge.length_squared(), real_t(0), real_t(1));
		return (start + edge * t).length_squared() <= epsilon_squared;
	};

	return near_edge(a, b) || near_edge(b, c) || near_edge(c, a);
}

bool inside_room_triangles(const Vector3& p_point, const AkGeometryFaceGroups& p_faces)
{
	double solid_angle = 0;
	for (int64_t i = 0; i < p_faces.triangles.size(); i += 3)
	{
		const Vector3 a = p_faces.vertices[p_faces.triangles[i]] - p_point;
		const Vector3 b = p_faces.vertices[p_faces.triangles[i + 1]] - p_point;
		const Vector3 c = p_faces.vertices[p_faces.triangles[i + 2]] - p_point;

		if (is_on_room_triangle(a, b, c))
		{
			return true;
		}

		const double la = a.length(), lb = b.length(), lc = c.length();
		const double numerator = a.dot(b.cross(c));

		if (numerator != 0)
		{
			const double denominator = la * lb * lc + a.dot(b) * lc + b.dot(c) * la + c.dot(a) * lb;
			solid_angle += 2.0 * std::atan2(numerator, denominator);
		}
	}
	return std::abs(solid_angle) >= 2.0 * Math_PI;
}

AABB room_triangle_bounds(const AkGeometryFaceGroups& p_faces, const Transform3D& p_transform = Transform3D())
{
	AABB bounds(p_transform.xform(p_faces.vertices[p_faces.triangles[0]]), Vector3());
	for (int64_t i = 1; i < p_faces.triangles.size(); ++i)
	{
		bounds.expand_to(p_transform.xform(p_faces.vertices[p_faces.triangles[i]]));
	}
	return bounds;
}
} //namespace

void AkRoom3D::_bind_methods()
{
	ClassDB::bind_method(D_METHOD("set_aux_bus", "aux_bus"), &AkRoom3D::set_aux_bus);
	ClassDB::bind_method(D_METHOD("get_aux_bus"), &AkRoom3D::get_aux_bus);
	ClassDB::bind_method(D_METHOD("set_reverb_level", "reverb_level"), &AkRoom3D::set_reverb_level);
	ClassDB::bind_method(D_METHOD("get_reverb_level"), &AkRoom3D::get_reverb_level);
	ClassDB::bind_method(D_METHOD("set_transmission_loss", "transmission_loss"), &AkRoom3D::set_transmission_loss);
	ClassDB::bind_method(D_METHOD("get_transmission_loss"), &AkRoom3D::get_transmission_loss);
	ClassDB::bind_method(
			D_METHOD("set_associated_geometry", "associated_geometry"), &AkRoom3D::set_associated_geometry);
	ClassDB::bind_method(D_METHOD("get_associated_geometry"), &AkRoom3D::get_associated_geometry);
	ClassDB::bind_method(D_METHOD("set_room_tone_event", "room_tone_event"), &AkRoom3D::set_room_tone_event);
	ClassDB::bind_method(D_METHOD("get_room_tone_event"), &AkRoom3D::get_room_tone_event);
	ClassDB::bind_method(
			D_METHOD("set_aux_send_level_to_self", "aux_send_level_to_self"), &AkRoom3D::set_aux_send_level_to_self);
	ClassDB::bind_method(D_METHOD("get_aux_send_level_to_self"), &AkRoom3D::get_aux_send_level_to_self);
	ClassDB::bind_method(D_METHOD("set_keep_registered", "keep_registered"), &AkRoom3D::set_keep_registered);
	ClassDB::bind_method(D_METHOD("get_keep_registered"), &AkRoom3D::get_keep_registered);
	ClassDB::bind_method(D_METHOD("set_room_priority", "room_priority"), &AkRoom3D::set_room_priority);
	ClassDB::bind_method(D_METHOD("get_room_priority"), &AkRoom3D::get_room_priority);
	ClassDB::bind_method(D_METHOD("set_distance_behavior", "distance_behavior"), &AkRoom3D::set_distance_behavior);
	ClassDB::bind_method(D_METHOD("get_distance_behavior"), &AkRoom3D::get_distance_behavior);
	ClassDB::bind_method(D_METHOD("set_enable_reverb_zone", "enable_reverb_zone"), &AkRoom3D::set_enable_reverb_zone);
	ClassDB::bind_method(D_METHOD("get_enable_reverb_zone"), &AkRoom3D::get_enable_reverb_zone);
	ClassDB::bind_method(D_METHOD("set_parent_room", "parent_room"), &AkRoom3D::set_parent_room);
	ClassDB::bind_method(D_METHOD("get_parent_room"), &AkRoom3D::get_parent_room);
	ClassDB::bind_method(
			D_METHOD("set_transition_region_width", "transition_region_width"), &AkRoom3D::set_transition_region_width);
	ClassDB::bind_method(D_METHOD("get_transition_region_width"), &AkRoom3D::get_transition_region_width);
	ClassDB::bind_method(D_METHOD("has_effect_on_location", "world_point"), &AkRoom3D::has_effect_on_location);
	ClassDB::bind_method(D_METHOD("get_root_room"), &AkRoom3D::get_root_room);
	ClassDB::bind_method(D_METHOD("get_room_world_center"), &AkRoom3D::get_room_world_center);
	ClassDB::bind_method(D_METHOD("get_room_display_name"), &AkRoom3D::get_room_display_name);
	ClassDB::bind_method(D_METHOD("_dummy_category_getter"), &AkRoom3D::_dummy_category_getter);

	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "transmission_loss", PROPERTY_HINT_RANGE, "0,1,0.01"),
			"set_transmission_loss", "get_transmission_loss");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "distance_behavior", PROPERTY_HINT_ENUM, "Substract,Exclude"),
			"set_distance_behavior", "get_distance_behavior");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "room_priority", PROPERTY_HINT_NONE), "set_room_priority",
			"get_room_priority");
	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "associated_geometry", PROPERTY_HINT_NODE_PATH_VALID_TYPES,
						 "AkGeometry3D"),
			"set_associated_geometry", "get_associated_geometry");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "keep_registered", PROPERTY_HINT_NONE), "set_keep_registered",
			"get_keep_registered");
	ClassDB::add_property(get_class_static(),
			PropertyInfo(Variant::NIL, "Room Reverb", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_CATEGORY), "",
			"_dummy_category_getter");
	ADD_PROPERTY(
			PropertyInfo(Variant::OBJECT, "aux_bus", PROPERTY_HINT_NONE, "WwiseAuxBus"), "set_aux_bus", "get_aux_bus");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "reverb_level", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_reverb_level",
			"get_reverb_level");
	ClassDB::add_property(get_class_static(),
			PropertyInfo(Variant::NIL, "Room Tone", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_CATEGORY), "",
			"_dummy_category_getter");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "room_tone_event", PROPERTY_HINT_NONE, "WwiseEvent"),
			"set_room_tone_event", "get_room_tone_event");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "aux_send_level_to_self", PROPERTY_HINT_RANGE, "0,1,0.01"),
			"set_aux_send_level_to_self", "get_aux_send_level_to_self");
	ClassDB::add_property(get_class_static(),
			PropertyInfo(Variant::NIL, "Reverb Zone", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_CATEGORY), "",
			"_dummy_category_getter");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_reverb_zone", PROPERTY_HINT_NONE), "set_enable_reverb_zone",
			"get_enable_reverb_zone");
	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "parent_room", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "AkRoom3D"),
			"set_parent_room", "get_parent_room");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "transition_region_width", PROPERTY_HINT_NONE),
			"set_transition_region_width", "get_transition_region_width");
}

void AkRoom3D::_validate_property(PropertyInfo& p_property) const
{
	if (!enable_reverb_zone &&
			(p_property.name == StringName("parent_room") || p_property.name == StringName("transition_region_width")))
	{
		p_property.usage &= ~PROPERTY_USAGE_EDITOR;
	}
}

PackedStringArray AkRoom3D::_get_configuration_warnings() const
{
	PackedStringArray warnings;

	if (!enable_reverb_zone)
	{
		return warnings;
	}

	if (transition_region_width < 0.0f)
	{
		warnings.push_back("Transition region width cannot be negative. It will be clamped to 0 at runtime.");
	}

	if (parent_room.is_empty() || !is_inside_tree())
	{
		return warnings;
	}

	AkRoom3D* parent_room_node = get_parent_room_node();

	if (parent_room_node == this)
	{
		warnings.push_back("A Room cannot be its own parent. Wwise will use the 'Outdoors' room at runtime.");
	}
	else
	{
		if (is_a_parent_of(parent_room_node))
		{
			warnings.push_back("Parent Room creates or contains a circular dependency. "
							   "Wwise will use the 'Outdoors' room at runtime.");
		}
	}

	return warnings;
}

void AkRoom3D::_enter_tree()
{
	set_notify_transform(true);
	room_sync_pending = true;
	reverb_zone_sync_pending = true;
	AkAcousticsManager::register_room(this);
}

void AkRoom3D::_notification(int p_what)
{
	if (!is_inside_tree())
	{
		return;
	}

	if (p_what == NOTIFICATION_TRANSFORM_CHANGED)
	{
		request_wwise_sync(true, false, false);
	}
	else if (p_what == NOTIFICATION_PATH_RENAMED)
	{
		request_wwise_sync(true, false);
		queue_containment_check();
		AkAcousticsManager::notify_room_paths_changed(get_tree());
	}
}

void AkRoom3D::request_wwise_sync(bool p_room, bool p_reverb_zone, bool p_reset_retry)
{
	room_sync_pending |= p_room;
	reverb_zone_sync_pending |= p_reverb_zone;

	if (is_inside_tree())
	{
		AkAcousticsManager::queue_room(this, p_reset_retry);
		AkAcousticsManager::notify_room_changed(this);
	}
}

bool AkRoom3D::is_available_for_portal() const
{
	if (Engine::get_singleton()->is_editor_hint())
	{
		return true;
	}

	const AkRoom3D* room = this;
	HashSet<uint64_t> visited;

	while (room)
	{
		if (!room->room_registered || room->room_sync_pending || room->reverb_zone_sync_pending)
		{
			return false;
		}

		if (!room->enable_reverb_zone || visited.has(room->get_instance_id()))
		{
			break;
		}

		visited.insert(room->get_instance_id());
		room = room->get_parent_room_node();
	}

	return true;
}

AkRoom3D::RoomSync AkRoom3D::sync_wwise_room()
{
	if (!room_sync_pending)
	{
		return RoomSync::SUCCESS;
	}

	Wwise* soundengine = Wwise::get_singleton();

	AkGeometry3D* geometry = get_room_geometry();
	const Object* instance = nullptr;

	if (geometry || !associated_geometry.is_empty())
	{
		if (!geometry || !geometry->is_inside_tree())
		{
			return RoomSync::WAIT_FOR_CHANGE;
		}

		if (geometry_sync_pending || !geometry->get_registered_geometry_instance())
		{
			const AkGeometry3D::SyncResult result = geometry->register_wwise_geometry();

			if (result == AkGeometry3D::SyncResult::WAIT_FOR_CHANGE)
			{
				return RoomSync::WAIT_FOR_CHANGE;
			}

			if (result == AkGeometry3D::SyncResult::RETRY)
			{
				return RoomSync::RETRY;
			}
		}

		instance = geometry->get_registered_geometry_instance();

		if (!instance)
		{
			return RoomSync::RETRY;
		}
	}

	geometry_sync_pending = false;

	const Transform3D transform = get_global_transform().orthonormalized();
	const unsigned int bus = aux_bus.is_valid() ? aux_bus->get_id() : AK_INVALID_AUX_ID;
	if (!soundengine->set_room(this, bus, reverb_level, transmission_loss, transform.basis.get_column(2),
				transform.basis.get_column(1), room_tone_event.is_valid() || keep_registered, instance,
				aux_send_level_to_self, room_priority, distance_behavior))
	{
		return RoomSync::RETRY;
	}

	room_registered = true;
	room_sync_pending = false;
	AkAcousticsManager::notify_room_changed(this);

	return RoomSync::SUCCESS;
}

AkRoom3D::ReverbZoneSync AkRoom3D::sync_wwise_reverb_zone(std::vector<uint64_t>& r_dependencies)
{
	if (!reverb_zone_sync_pending && (room_tone_started || room_tone_event.is_null()))
	{
		return ReverbZoneSync::DONE;
	}

	Wwise* soundengine = Wwise::get_singleton();

	if (reverb_zone_sync_pending)
	{
		AkRoom3D* parent = get_valid_reverb_zone_parent();
		if (enable_reverb_zone && parent && (!parent->room_registered || parent->room_sync_pending))
		{
			r_dependencies.push_back(parent->get_instance_id());
			return ReverbZoneSync::WAITING;
		}

		const ObjectID parent_id = parent ? ObjectID(parent->get_instance_id()) : ObjectID();

		if (enable_reverb_zone && (!reverb_zone_registered || parent_id != registered_reverb_zone_parent))
		{
			for (const AkRoom3D* ancestor = parent; ancestor; ancestor = ancestor->get_registered_reverb_zone_parent())
			{
				if (ancestor == this)
				{
					return ReverbZoneSync::WAITING;
				}

				r_dependencies.push_back(ancestor->get_instance_id());
			}

			if (!AkPortal3D::remove_portals_conflicting_with_reverb_zone(this, parent))
			{
				return ReverbZoneSync::FAILED;
			}
		}
		const bool ok = enable_reverb_zone
				? soundengine->set_reverb_zone(this, parent, Math::max(0.0f, transition_region_width))
				: (!reverb_zone_registered || soundengine->remove_reverb_zone(this));

		if (!ok)
		{
			return ReverbZoneSync::FAILED;
		}

		reverb_zone_registered = enable_reverb_zone;
		registered_reverb_zone_parent = enable_reverb_zone ? parent_id : ObjectID();
		reverb_zone_sync_pending = false;

		AkAcousticsManager::notify_room_changed(this);
	}

	if (!room_tone_started && room_tone_event.is_valid())
	{
		room_tone_started = true;
		room_tone_event->post(this);
	}

	return ReverbZoneSync::DONE;
}

void AkRoom3D::_exit_tree()
{
	AkAcousticsManager::unregister_room(this);
	disconnect_containment_source();
	clear_containment_cache();
	watched_source_id = 0;
	watched_geometry_id = 0;
	watched_parts.clear();

	Wwise* soundengine = Wwise::get_singleton();

	if (room_registered && soundengine && soundengine->is_initialized())
	{
		if (reverb_zone_registered)
		{
			soundengine->remove_reverb_zone(this);
		}

		if (room_tone_started && room_tone_event.is_valid())
		{
			room_tone_event->stop(this);
		}

		soundengine->remove_room(this);
	}

	room_registered = false;
	reverb_zone_registered = false;
	registered_reverb_zone_parent = ObjectID();
	resolved_reverb_zone_parent = ObjectID();
	room_tone_started = false;
}

const AkRoom3D* AkRoom3D::get_registered_reverb_zone_parent() const
{
	const AkRoom3D* parent = reverb_zone_registered
			? Object::cast_to<AkRoom3D>(ObjectDB::get_instance(registered_reverb_zone_parent))
			: nullptr;
	return parent && parent->is_inside_tree() && parent->room_registered ? parent : nullptr;
}

const AkRoom3D* AkRoom3D::get_wwise_root_after_reverb_zone_change(
		const AkRoom3D* p_reverb_zone, const AkRoom3D* p_parent) const
{
	const AkRoom3D* room = this;

	while (room)
	{
		if (room == p_reverb_zone)
		{
			room = p_parent;
		}
		else if (room->reverb_zone_registered)
		{
			room = room->get_registered_reverb_zone_parent();
		}
		else
		{
			return room;
		}
	}

	return nullptr;
}

void AkRoom3D::set_aux_bus(const Ref<WwiseAuxBus>& p_aux_bus)
{
	aux_bus = p_aux_bus;
	request_wwise_sync(true, false);

#if defined(TOOLS_ENABLED)
	notify_property_list_changed();
	if (is_inside_tree())
	{
		update_configuration_warnings();
	}
#endif
}

Ref<WwiseAuxBus> AkRoom3D::get_aux_bus() const { return aux_bus; }

void AkRoom3D::set_reverb_level(float p_reverb_level)
{
	reverb_level = Math::clamp(p_reverb_level, 0.0f, 1.0f);
	request_wwise_sync(true, false);
}

float AkRoom3D::get_reverb_level() const { return reverb_level; }

void AkRoom3D::set_transmission_loss(float p_transmission_loss)
{
	transmission_loss = Math::clamp(p_transmission_loss, 0.0f, 1.0f);
	request_wwise_sync(true, false);
}

float AkRoom3D::get_transmission_loss() const { return transmission_loss; }

void AkRoom3D::set_associated_geometry(const NodePath& p_associated_geometry)
{
	if (associated_geometry != p_associated_geometry)
	{
		associated_geometry = p_associated_geometry;
		clear_containment_cache();
		queue_containment_check();
		request_wwise_sync(true, false, true);
	}
}

NodePath AkRoom3D::get_associated_geometry() const { return associated_geometry; }

void AkRoom3D::set_room_tone_event(const Ref<WwiseEvent>& p_room_tone_event)
{
	room_tone_event = p_room_tone_event;
	request_wwise_sync(true, false);

#if defined(TOOLS_ENABLED)
	set_keep_registered(room_tone_event.is_valid());
	notify_property_list_changed();
#endif
}

Ref<WwiseEvent> AkRoom3D::get_room_tone_event() const { return room_tone_event; }

void AkRoom3D::set_aux_send_level_to_self(float p_aux_send_level_to_self)
{
	aux_send_level_to_self = Math::clamp(p_aux_send_level_to_self, 0.0f, 1.0f);
	request_wwise_sync(true, false);
}

float AkRoom3D::get_aux_send_level_to_self() const { return aux_send_level_to_self; }

void AkRoom3D::set_keep_registered(bool p_keep_registered)
{
	keep_registered = p_keep_registered;
	request_wwise_sync(true, false);
}

bool AkRoom3D::get_keep_registered() const { return keep_registered; }

void AkRoom3D::set_room_priority(float p_room_priority)
{
	if (room_priority != p_room_priority)
	{
		room_priority = p_room_priority;
		request_wwise_sync(true, false);
	}
}

float AkRoom3D::get_room_priority() const { return room_priority; }

void AkRoom3D::set_distance_behavior(AkUtils::AkRoomDistanceBehavior p_distance_behavior)
{
	distance_behavior = p_distance_behavior;
	request_wwise_sync(true, false);
}

AkUtils::AkRoomDistanceBehavior AkRoom3D::get_distance_behavior() const { return distance_behavior; }

void AkRoom3D::set_enable_reverb_zone(bool p_enable)
{
	if (enable_reverb_zone == p_enable)
	{
		return;
	}
	enable_reverb_zone = p_enable;

#if defined(TOOLS_ENABLED)
	notify_property_list_changed();
#endif

	if (is_inside_tree())
	{
		update_reverb_zone_parent_path();
	}
	request_wwise_sync(false, true);

	if (is_inside_tree())
	{
#if defined(TOOLS_ENABLED)
		update_configuration_warnings();
#endif
	}
}

bool AkRoom3D::get_enable_reverb_zone() const { return enable_reverb_zone; }

void AkRoom3D::set_parent_room(const NodePath& p_parent_room)
{
	if (parent_room == p_parent_room)
	{
		return;
	}

	parent_room = p_parent_room;

	if (is_inside_tree())
	{
		update_reverb_zone_parent_path();
	}

	request_wwise_sync(false, true);

	if (is_inside_tree())
	{
#if defined(TOOLS_ENABLED)
		update_configuration_warnings();
#endif
	}
}

NodePath AkRoom3D::get_parent_room() const { return parent_room; }

void AkRoom3D::set_transition_region_width(float p_width)
{
	transition_region_width = p_width;
	request_wwise_sync(false, true);

#if defined(TOOLS_ENABLED)
	if (is_inside_tree())
	{
		update_configuration_warnings();
	}
#endif
}

float AkRoom3D::get_transition_region_width() const { return transition_region_width; }

AkRoom3D* AkRoom3D::get_parent_room_node() const
{
	return parent_room.is_empty() ? nullptr : Object::cast_to<AkRoom3D>(get_node_or_null(parent_room));
}

AkRoom3D* AkRoom3D::get_valid_reverb_zone_parent() const
{
	AkRoom3D* parent = get_parent_room_node();
	return parent && parent->is_inside_tree() && parent != this && !is_a_parent_of(parent) ? parent : nullptr;
}

bool AkRoom3D::update_reverb_zone_parent_path()
{
	const AkRoom3D* resolved = get_parent_room_node();
	const ObjectID resolved_id = resolved ? ObjectID(resolved->get_instance_id()) : ObjectID();
	const bool changed = std::exchange(resolved_reverb_zone_parent, resolved_id) != resolved_id;

	if (changed || Engine::get_singleton()->is_editor_hint())
	{
		return changed;
	}

	const AkRoom3D* parent = get_valid_reverb_zone_parent();

	return (parent ? ObjectID(parent->get_instance_id()) : ObjectID()) != registered_reverb_zone_parent;
}

AkGeometry3D* AkRoom3D::get_room_geometry() const
{
	if (auto* volume = Object::cast_to<AkAcousticVolume3D>(get_parent()))
	{
		return volume->get_geometry_child();
	}

	return associated_geometry.is_empty() ? nullptr
										  : Object::cast_to<AkGeometry3D>(get_node_or_null(associated_geometry));
}

Node3D* AkRoom3D::get_containment_source() const
{
	if (auto* volume = Object::cast_to<AkAcousticVolume3D>(get_parent()))
	{
		return volume;
	}

	if (auto* geometry = get_room_geometry(); geometry && geometry->is_inside_tree())
	{
		return Object::cast_to<Node3D>(geometry->get_parent());
	}

	return nullptr;
}

std::vector<AkRoom3D::ContainmentPart> AkRoom3D::get_containment_parts(Node3D* p_source) const
{
	std::vector<ContainmentPart> parts;
	const auto add_shape = [&parts](CollisionShape3D* shape, const Transform3D& transform)
	{
		if (!shape->is_disabled() && shape->get_shape().is_valid())
		{
			parts.push_back({ shape->get_shape(), transform });
		}
	};

	if (auto* mesh = Object::cast_to<MeshInstance3D>(p_source))
	{
		if (mesh->get_mesh().is_valid())
		{
			parts.push_back({ mesh->get_mesh(), Transform3D() });
		}
	}
	else if (auto* body = Object::cast_to<CollisionObject3D>(p_source))
	{
		for (int i = 0; i < body->get_child_count(); ++i)
		{
			if (auto* shape = Object::cast_to<CollisionShape3D>(body->get_child(i)))
			{
				add_shape(shape, shape->get_transform());
			}
		}
	}
	else if (auto* shape = Object::cast_to<CollisionShape3D>(p_source))
	{
		add_shape(shape, Transform3D());
	}

	return parts;
}

void AkRoom3D::watch_containment_source()
{
	Node3D* source = get_containment_source();
	AkGeometry3D* geometry = get_room_geometry();

	if (geometry && !geometry->is_inside_tree())
	{
		geometry = nullptr;
	}

	const uint64_t source_id = source ? source->get_instance_id() : 0;
	const uint64_t geometry_id = geometry ? geometry->get_instance_id() : 0;

	if (source_id != watched_source_id || geometry_id != watched_geometry_id)
	{
		disconnect_containment_source();
		connect_containment_source(source, geometry);
	}

	const Transform3D transform = source ? source->get_global_transform() : Transform3D();
	auto parts = get_containment_parts(source);
	const bool geometry_changed =
			source_id != watched_source_id || geometry_id != watched_geometry_id || parts != watched_parts;

	if (geometry_changed || transform != watched_source_transform)
	{
		const bool had_source = watched_source_id != 0;
		watched_source_id = source_id;
		watched_geometry_id = geometry_id;
		watched_source_transform = transform;
		watched_parts = std::move(parts);

		if (source)
		{
			update_containment_inputs(source, watched_parts);
		}
		else
		{
			clear_containment_cache();
		}

		geometry_sync_pending |= had_source && geometry_id != 0;
		request_wwise_sync(true, false, geometry_changed);
	}
}

void AkRoom3D::connect_containment_source(Node3D* p_source, AkGeometry3D* p_geometry)
{
	const auto connect = [this](Node* p_node, const StringName& p_signal, const Callable& p_callback)
	{
		if (p_node->has_signal(p_signal) && p_node->connect(p_signal, p_callback) == OK)
		{
			source_connections.emplace_back(p_node->get_instance_id(), p_signal);
		}
	};

	const Callable check = callable_mp(this, &AkRoom3D::queue_containment_check);

	if (auto* volume = Object::cast_to<AkAcousticVolume3D>(p_source))
	{
		connect(volume, "box_changed", callable_mp(this, &AkRoom3D::on_volume_bounds_changed));
		connect(volume, "child_order_changed", check);
		connect(volume, "_acoustic_source_changed", check);
	}
	else if (auto* mesh = Object::cast_to<MeshInstance3D>(p_source))
	{
		connect(mesh, "mesh_changed", check);
	}
	else if (auto* body = Object::cast_to<CollisionObject3D>(p_source))
	{
		connect(body, "child_order_changed", check);
	}

	if (p_geometry)
	{
		connect(p_geometry, "tree_exited", check);
		connect(p_geometry, "_acoustic_source_changed", check);
		connect(p_geometry, "_acoustic_geometry_refreshed", callable_mp(this, &AkRoom3D::on_geometry_refreshed));
		p_geometry->update_acoustic_transform_notifications();
	}
}

void AkRoom3D::disconnect_containment_source()
{
	for (const auto& [id, signal] : source_connections)
	{
		if (auto* node = ObjectDB::get_instance(id))
		{
			Callable callback = callable_mp(this, &AkRoom3D::queue_containment_check);

			if (signal == StringName("box_changed"))
			{
				callback = callable_mp(this, &AkRoom3D::on_volume_bounds_changed);
			}
			else if (signal == StringName("_acoustic_geometry_refreshed"))
			{
				callback = callable_mp(this, &AkRoom3D::on_geometry_refreshed);
			}

			node->disconnect(signal, callback);

			if (signal == StringName("_acoustic_source_changed"))
			{
				if (auto* geometry = Object::cast_to<AkGeometry3D>(node))
				{
					geometry->update_acoustic_transform_notifications();
				}
			}
		}
	}
	source_connections.clear();
}

void AkRoom3D::queue_containment_check()
{
	if (is_inside_tree())
	{
		AkAcousticsManager::queue_source(this);
	}
}

void AkRoom3D::on_volume_bounds_changed() { request_wwise_sync(true, false, true); }

void AkRoom3D::on_geometry_refreshed()
{
	if (room_sync_pending)
	{
		request_wwise_sync(true, false);
	}
}

bool AkRoom3D::needs_containment_poll() const
{
	Object* source = ObjectDB::get_instance(watched_source_id);

	return Object::cast_to<CollisionObject3D>(source) || Object::cast_to<CollisionShape3D>(source) ||
			(Object::cast_to<MeshInstance3D>(source) && !source->has_signal("mesh_changed"));
}

bool AkRoom3D::has_unresolved_containment_source() const
{
	return watched_geometry_id == 0 && !associated_geometry.is_empty();
}

void AkRoom3D::update_containment_inputs(Node3D* p_source, const std::vector<ContainmentPart>& p_parts) const
{
	if (containment_source_id != p_source->get_instance_id() || containment_parts != p_parts)
	{
		clear_containment_cache();
		containment_source_id = p_source->get_instance_id();
		containment_parts = p_parts;

		const Callable callback = callable_mp(const_cast<AkRoom3D*>(this), &AkRoom3D::invalidate_containment_cache);

		for (const auto& part : containment_parts)
		{
			if (!part.resource->is_connected("changed", callback))
			{
				part.resource->connect("changed", callback);
			}
		}
	}
}

bool AkRoom3D::update_containment_cache(Node3D* p_source) const
{
	update_containment_inputs(p_source, get_containment_parts(p_source));

	if (containment_dirty)
	{
		containment_dirty = false;
		if (collect_face_groups(p_source, containment_faces, false))
		{
			containment_bounds = room_triangle_bounds(containment_faces);
		}
		else
		{
			containment_faces = {};
		}
	}

	return !containment_faces.triangles.is_empty();
}

void AkRoom3D::invalidate_containment_cache()
{
	containment_dirty = true;
	geometry_sync_pending = true;
	request_wwise_sync(true, false, true);
}

void AkRoom3D::clear_containment_cache() const
{
	const Callable callback = callable_mp(const_cast<AkRoom3D*>(this), &AkRoom3D::invalidate_containment_cache);

	for (const auto& part : containment_parts)
	{
		if (part.resource->is_connected("changed", callback))
		{
			part.resource->disconnect("changed", callback);
		}
	}

	containment_parts.clear();
	containment_faces = {};
	containment_source_id = 0;
	containment_dirty = true;
}

std::optional<AABB> AkRoom3D::get_portal_query_bounds() const
{
	Node3D* source = get_containment_source();

	if (!source)
	{
		return std::nullopt;
	}

	const Transform3D transform = source->get_global_transform();

	if (!transform.is_finite() || transform.basis.determinant() == 0)
	{
		return std::nullopt;
	}

	const auto world_bounds = [&transform](const AABB& bounds)
	{ return transform.xform(bounds.grow(ROOM_BOUNDARY_EPSILON)); };

	if (auto* volume = Object::cast_to<AkAcousticVolume3D>(source))
	{
		const Vector3 size = volume->get_box_size();
		return world_bounds(AABB(volume->get_box_center() - size * 0.5, size));
	}

	if (auto* collision = Object::cast_to<CollisionShape3D>(source))
	{
		if (collision->is_disabled())
		{
			return std::nullopt;
		}

		const Ref<Shape3D> shape = collision->get_shape();
		Vector3 half_size;

		if (const auto* box = Object::cast_to<BoxShape3D>(shape.ptr()))
		{
			half_size = box->get_size() * 0.5;
		}
		else if (const auto* sphere = Object::cast_to<SphereShape3D>(shape.ptr()))
		{
			const real_t radius = sphere->get_radius();
			half_size = Vector3(radius, radius, radius);
		}
		else if (const auto* capsule = Object::cast_to<CapsuleShape3D>(shape.ptr()))
		{
			const real_t radius = capsule->get_radius();
			half_size = Vector3(radius, MAX(radius, capsule->get_height() * real_t(0.5)), radius);
		}
		else if (const auto* cylinder = Object::cast_to<CylinderShape3D>(shape.ptr()))
		{
			const real_t radius = cylinder->get_radius();
			half_size = Vector3(radius, cylinder->get_height() * 0.5, radius);
		}

		if (half_size != Vector3())
		{
			return world_bounds(AABB(-half_size, half_size * 2));
		}
	}

	if (update_containment_cache(source) && containment_bounds.has_volume())
	{
		return world_bounds(containment_bounds);
	}

	return std::nullopt;
}

bool AkRoom3D::has_effect_on_location(const Vector3& p_world_point) const
{
	if (!is_inside_tree())
	{
		return false;
	}

	Node3D* source = get_containment_source();

	if (!source)
	{
		return false;
	}

	const Transform3D transform = source->get_global_transform();

	if (transform.basis.determinant() == 0)
	{
		return false;
	}

	const Vector3 point = transform.affine_inverse().xform(p_world_point);

	if (auto* volume = Object::cast_to<AkAcousticVolume3D>(source))
	{
		return inside_room_box(point - volume->get_box_center(), volume->get_box_size() * 0.5);
	}

	if (auto* collision = Object::cast_to<CollisionShape3D>(source))
	{
		if (collision->is_disabled())
		{
			return false;
		}

		const Ref<Shape3D> shape = collision->get_shape();

		if (const auto* box = Object::cast_to<BoxShape3D>(shape.ptr()))
		{
			return inside_room_box(point, box->get_size() * 0.5);
		}

		if (const auto* sphere = Object::cast_to<SphereShape3D>(shape.ptr()))
		{
			const real_t radius = sphere->get_radius() + ROOM_BOUNDARY_EPSILON;
			return point.length_squared() <= radius * radius;
		}

		if (const auto* capsule = Object::cast_to<CapsuleShape3D>(shape.ptr()))
		{
			const real_t half_segment = MAX(real_t(0), capsule->get_height() * real_t(0.5) - capsule->get_radius());
			const real_t radius = capsule->get_radius() + ROOM_BOUNDARY_EPSILON;
			const Vector3 offset = point - Vector3(0, Math::clamp(point.y, -half_segment, half_segment), 0);
			return offset.length_squared() <= radius * radius;
		}

		if (const auto* cylinder = Object::cast_to<CylinderShape3D>(shape.ptr()))
		{
			const real_t radius = cylinder->get_radius() + ROOM_BOUNDARY_EPSILON;
			return Math::abs(point.y) <= cylinder->get_height() * 0.5 + ROOM_BOUNDARY_EPSILON &&
					point.x * point.x + point.z * point.z <= radius * radius;
		}
	}

	return update_containment_cache(source) && containment_bounds.has_volume() &&
			containment_bounds.grow(ROOM_BOUNDARY_EPSILON).has_point(point) &&
			inside_room_triangles(point, containment_faces);
}

AkRoom3D* AkRoom3D::get_root_room() const
{
	const AkRoom3D* room = this;
	HashSet<uint64_t> visited;

	while (room && room->enable_reverb_zone)
	{
		const uint64_t id = room->get_instance_id();
		if (visited.has(id))
		{
			return nullptr;
		}
		visited.insert(id);
		room = room->get_parent_room_node();
	}

	return const_cast<AkRoom3D*>(room);
}

Vector3 AkRoom3D::get_room_world_center() const
{
	if (!is_inside_tree())
	{
		return get_position();
	}

	if (Node3D* source = get_containment_source())
	{
		const Transform3D transform = source->get_global_transform();

		if (auto* volume = Object::cast_to<AkAcousticVolume3D>(source))
		{
			return transform.xform(volume->get_box_center());
		}

		if (update_containment_cache(source))
		{
			return room_triangle_bounds(containment_faces, transform).get_center();
		}
	}

	return get_global_position();
}

String AkRoom3D::get_room_display_name() const
{
	if (const auto* volume = Object::cast_to<AkAcousticVolume3D>(get_parent()))
	{
		return volume->get_name();
	}

	return get_name();
}

bool AkRoom3D::is_a_parent_of(const AkRoom3D* p_room) const
{
	HashSet<uint64_t> visited;
	while (p_room && p_room->enable_reverb_zone)
	{
		const uint64_t room_id = p_room->get_instance_id();
		if (visited.has(room_id))
		{
			return true;
		}

		visited.insert(room_id);
		p_room = p_room->get_parent_room_node();

		if (p_room && get_instance_id() == p_room->get_instance_id())
		{
			return true;
		}
	}

	return false;
}
