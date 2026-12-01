#include "ak_geometry_3d.h"
#include "ak_acoustic_volume_3d.h"
#include "core/types/wwise_acoustic_surface.h"
#include "core/wwise_gdextension.h"
#include "core/wwise_logger.h"
#include "scene/ak_geometry_source.h"
#include <godot_cpp/classes/collision_object3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/core/object.hpp>
#include <limits>

void AkGeometry3D::_bind_methods()
{
	ClassDB::bind_method(D_METHOD("set_is_static", "is_static"), &AkGeometry3D::set_is_static);
	ClassDB::bind_method(D_METHOD("get_is_static"), &AkGeometry3D::get_is_static);
	ClassDB::bind_method(
			D_METHOD("set_enable_diffraction", "enable_diffraction"), &AkGeometry3D::set_enable_diffraction);
	ClassDB::bind_method(D_METHOD("get_enable_diffraction"), &AkGeometry3D::get_enable_diffraction);
	ClassDB::bind_method(D_METHOD("set_enable_diffraction_on_boundary_edges", "enable_diffraction_on_boundary_edges"),
			&AkGeometry3D::set_enable_diffraction_on_boundary_edges);
	ClassDB::bind_method(D_METHOD("get_enable_diffraction_on_boundary_edges"),
			&AkGeometry3D::get_enable_diffraction_on_boundary_edges);
	ClassDB::bind_method(D_METHOD("set_is_solid", "is_solid"), &AkGeometry3D::set_is_solid);
	ClassDB::bind_method(D_METHOD("get_is_solid"), &AkGeometry3D::get_is_solid);
	ClassDB::bind_method(
			D_METHOD("set_bypass_portal_subtraction", "bypass"), &AkGeometry3D::set_bypass_portal_subtraction);
	ClassDB::bind_method(D_METHOD("get_bypass_portal_subtraction"), &AkGeometry3D::get_bypass_portal_subtraction);
	ClassDB::bind_method(D_METHOD("set_surfaces", "surfaces"), &AkGeometry3D::set_surfaces);
	ClassDB::bind_method(D_METHOD("get_surfaces"), &AkGeometry3D::get_surfaces);
	ClassDB::bind_method(D_METHOD("set_use_for_reflections_and_diffraction", "enabled"),
			&AkGeometry3D::set_use_for_reflections_and_diffraction);
	ClassDB::bind_method(D_METHOD("get_use_for_reflections_and_diffraction"),
			&AkGeometry3D::get_use_for_reflections_and_diffraction);
	ClassDB::bind_method(D_METHOD("_on_geometry_source_changed"), &AkGeometry3D::_on_geometry_source_changed);
	ADD_SIGNAL(MethodInfo("_acoustic_source_changed"));
	ADD_SIGNAL(MethodInfo("_acoustic_geometry_refreshed"));
#if defined(TOOLS_ENABLED)
	ClassDB::bind_method(D_METHOD("_flush_editor_wwise_refresh"), &AkGeometry3D::_flush_editor_wwise_refresh);
#endif

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_static", PROPERTY_HINT_NONE), "set_is_static", "get_is_static");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_for_reflections_and_diffraction"),
			"set_use_for_reflections_and_diffraction", "get_use_for_reflections_and_diffraction");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_diffraction", PROPERTY_HINT_NONE), "set_enable_diffraction",
			"get_enable_diffraction");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_diffraction_on_boundary_edges", PROPERTY_HINT_NONE),
			"set_enable_diffraction_on_boundary_edges", "get_enable_diffraction_on_boundary_edges");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_solid"), "set_is_solid", "get_is_solid");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "bypass_portal_subtraction"), "set_bypass_portal_subtraction",
			"get_bypass_portal_subtraction");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "surfaces", PROPERTY_HINT_ARRAY_TYPE, "WwiseAcousticSurface"),
			"set_surfaces", "get_surfaces");
}

void AkGeometry3D::_validate_property(PropertyInfo& p_property) const
{
	if (use_for_reflections_and_diffraction)
	{
		return;
	}

	if (p_property.name == StringName("enable_diffraction") ||
			p_property.name == StringName("enable_diffraction_on_boundary_edges"))
	{
		p_property.usage |= PROPERTY_USAGE_READ_ONLY;
	}
}

void AkGeometry3D::_notification(int p_what)
{
	switch (p_what)
	{
		case NOTIFICATION_POST_ENTER_TREE:
		{
			ensure_face_surfaces();
			connect_geometry_sources();
#if defined(TOOLS_ENABLED)
			if (OS::get_singleton()->has_feature("editor"))
			{
				update_gizmos();
				if (Wwise::get_singleton()->is_initialized())
				{
					set_notify_transform(true);
					sync_wwise_geometry();
				}

				break;
			}
#endif
			update_acoustic_transform_notifications();
			sync_wwise_geometry();
			break;
		}

		case NOTIFICATION_EXIT_TREE:
		{
#if defined(TOOLS_ENABLED)
			wwise_refresh_pending = false;
			has_synced_transform = false;
#endif
			disconnect_geometry_sources();
#if defined(TOOLS_ENABLED)
			if (OS::get_singleton()->has_feature("editor"))
			{
				if (is_wwise_geometry_set && Wwise::get_singleton()->is_initialized())
				{
					remove_wwise_geometry();
				}
				else if (is_wwise_geometry_set)
				{
					is_wwise_geometry_set = false;
					is_wwise_geometry_instance_set = false;
				}

				break;
			}
#endif
			remove_wwise_geometry();
			break;
		}

		case NOTIFICATION_TRANSFORM_CHANGED:
		{
			emit_signal("_acoustic_source_changed");
#if defined(TOOLS_ENABLED)
			if (OS::get_singleton()->has_feature("editor"))
			{
				update_gizmos();
				if (AkAcousticVolume3D* volume = get_volume_parent())
				{
					volume->update_gizmos();
				}

				Node3D* parent_3d = Object::cast_to<Node3D>(get_parent());
				if (parent_3d && is_wwise_geometry_set &&
						(!has_synced_transform ||
								!last_synced_global_transform.is_equal_approx(parent_3d->get_global_transform())))
				{
					Transform3D transform = parent_3d->get_global_transform();
					if (call_wwise_set_geometry_instance(transform))
					{
						last_synced_global_transform = transform;
						has_synced_transform = true;
					}
				}

				break;
			}
#endif
			Node3D* parent_3d = Object::cast_to<Node3D>(get_parent());
			if (!is_static && parent_3d && is_wwise_geometry_set)
			{
				call_wwise_set_geometry_instance(parent_3d->get_global_transform());
			}

			break;
		}

		case NOTIFICATION_PATH_RENAMED:
		{
			emit_signal("_acoustic_source_changed");
			break;
		}

		case NOTIFICATION_PARENTED:
		{
			ensure_face_surfaces();
			connect_geometry_sources();
			notify_property_list_changed();
			break;
		}

		case NOTIFICATION_UNPARENTED:
		{
			disconnect_geometry_sources();
#if defined(TOOLS_ENABLED)
			if (OS::get_singleton()->has_feature("editor") && !Wwise::get_singleton()->is_initialized())
			{
				is_wwise_geometry_set = false;
				is_wwise_geometry_instance_set = false;
			}
			else
			{
				remove_wwise_geometry();
			}
#else
			remove_wwise_geometry();
#endif
			notify_property_list_changed();
			break;
		}
	}
}

AkGeometry3D::SyncResult AkGeometry3D::sync_wwise_geometry()
{
	Wwise* soundengine = Wwise::get_singleton();
	if (!soundengine || !soundengine->is_initialized())
	{
		is_wwise_geometry_set = false;
		is_wwise_geometry_instance_set = false;
		return SyncResult::RETRY;
	}

	Node* parent_node = get_parent();
	if (!parent_node)
	{
		WwiseLogger::error_format("AkGeometry3D '%s' has no parent.", get_path());
		return SyncResult::WAIT_FOR_CHANGE;
	}

	Node3D* parent_3d = Object::cast_to<Node3D>(parent_node);
	if (!parent_3d)
	{
		WwiseLogger::error_format("AkGeometry3D '%s' parent must be a Node3D.", get_path());
		return SyncResult::WAIT_FOR_CHANGE;
	}

	AkGeometryFaceGroups source;
	if (!collect_face_groups(parent_node, source))
	{
		remove_wwise_geometry();
		return SyncResult::WAIT_FOR_CHANGE;
	}

	PackedVector3Array vertices{};
	PackedInt32Array triangles{};
	PackedInt32Array triangle_surface_indices{};

	if (!to_wwise_arrays(source, vertices, triangles, triangle_surface_indices))
	{
		remove_wwise_geometry();
		return SyncResult::WAIT_FOR_CHANGE;
	}

	if (vertices.size() > static_cast<int64_t>(std::numeric_limits<AkVertIdx>::max()) ||
			triangles.size() / 3 > static_cast<int64_t>(std::numeric_limits<AkTriIdx>::max()) ||
			source.names.size() > static_cast<int64_t>(std::numeric_limits<AkSurfIdx>::max()))
	{
		WwiseLogger::error_format("AkGeometry3D '%s' exceeds Wwise's geometry limits.", get_path());
		remove_wwise_geometry();
		return is_wwise_geometry_set ? SyncResult::RETRY : SyncResult::WAIT_FOR_CHANGE;
	}

	bool set_ok = call_wwise_set_geometry(vertices, triangles, triangle_surface_indices, source.names);
	if (!set_ok)
	{
		return SyncResult::RETRY;
	}

	bool instance_ok = call_wwise_set_geometry_instance(parent_3d->get_global_transform());
	if (instance_ok)
	{
#if defined(TOOLS_ENABLED)
		last_synced_global_transform = parent_3d->get_global_transform();
		has_synced_transform = true;
#endif
	}

	return instance_ok ? SyncResult::SUCCESS : SyncResult::RETRY;
}

bool AkGeometry3D::call_wwise_set_geometry(const PackedVector3Array& p_vertices, const PackedInt32Array& p_triangles,
		const PackedInt32Array& p_triangle_surface_indices, const PackedStringArray& p_surface_names)
{
	Wwise* soundengine = Wwise::get_singleton();

	bool reflectors_enabled = use_for_reflections_and_diffraction;
	Array active_surfaces;
	for (int i = 0; i < p_surface_names.size(); ++i)
	{
		active_surfaces.push_back(i < surfaces.size() ? surfaces[i] : Variant());
	}

	bool result = soundengine->set_geometry(p_vertices, p_triangles, active_surfaces, p_triangle_surface_indices, this,
			reflectors_enabled ? enable_diffraction : false,
			reflectors_enabled ? enable_diffraction_on_boundary_edges : false);

	is_wwise_geometry_set = is_wwise_geometry_set || result;

	if (!result)
	{
		WwiseLogger::error_format("AkGeometry3D '%s' failed to set Wwise geometry set.", get_path());
	}

	return result;
}

bool AkGeometry3D::call_wwise_set_geometry_instance(const Transform3D& p_transform)
{
	Wwise* soundengine = Wwise::get_singleton();

	if (!is_wwise_geometry_set || !geometry_instance_object)
	{
		return false;
	}

	bool use_for_reflect_diffract = use_for_reflections_and_diffraction;

	bool result = soundengine->set_geometry_instance(
			this, p_transform, use_for_reflect_diffract, is_solid, bypass_portal_subtraction, geometry_instance_object);
	is_wwise_geometry_instance_set = is_wwise_geometry_instance_set || result;

	if (!result)
	{
		WwiseLogger::error_format("AkGeometry3D '%s' failed to set Wwise geometry instance.", get_path());
	}

	return result;
}

void AkGeometry3D::call_wwise_remove_geometry_set()
{
	if (!is_wwise_geometry_set)
	{
		return;
	}

	Wwise* soundengine = Wwise::get_singleton();
	if (!soundengine || !soundengine->is_initialized())
	{
		is_wwise_geometry_set = false;
		is_wwise_geometry_instance_set = false;
		return;
	}

	if (soundengine->remove_geometry(this))
	{
		is_wwise_geometry_set = false;
		is_wwise_geometry_instance_set = false;
	}
	else
	{
		WwiseLogger::error_format("AkGeometry3D '%s' failed to remove Wwise geometry set.", get_name());
	}
}

void AkGeometry3D::remove_wwise_geometry()
{
#if defined(TOOLS_ENABLED)
	has_synced_transform = false;
#endif
	call_wwise_remove_geometry_set();
}

#if defined(TOOLS_ENABLED)
void AkGeometry3D::queue_editor_wwise_refresh()
{
	Wwise* soundengine = Wwise::get_singleton();
	if (!soundengine || !soundengine->is_initialized())
	{
		return;
	}

	if (!wwise_refresh_pending)
	{
		wwise_refresh_pending = true;
		call_deferred("_flush_editor_wwise_refresh");
	}
}

void AkGeometry3D::_flush_editor_wwise_refresh()
{
	if (!wwise_refresh_pending)
	{
		return;
	}

	wwise_refresh_pending = false;

	if (!is_inside_tree() || !OS::get_singleton()->has_feature("editor"))
	{
		return;
	}

	Wwise* soundengine = Wwise::get_singleton();
	if (!soundengine || !soundengine->is_initialized())
	{
		return;
	}

	refresh_wwise_geometry();
}

#endif

PackedStringArray AkGeometry3D::_get_configuration_warnings() const
{
	PackedStringArray result;

	Node* parent_node = get_parent();
	AkAcousticVolume3D* volume_parent = Object::cast_to<AkAcousticVolume3D>(parent_node);
	MeshInstance3D* mesh_parent = Object::cast_to<MeshInstance3D>(parent_node);
	CollisionObject3D* collision_object_parent = Object::cast_to<CollisionObject3D>(parent_node);
	CollisionShape3D* collision_shape_parent = Object::cast_to<CollisionShape3D>(parent_node);

	if (!volume_parent && !mesh_parent && !collision_object_parent && !collision_shape_parent)
	{
		result.push_back("AkGeometry3D must be a child of AkAcousticVolume3D, MeshInstance3D, CollisionShape3D, or "
						 "CollisionObject3D.");
	}

	PackedStringArray group_names = get_face_group_names(parent_node);
	int64_t group_count = group_names.size();
	if (surfaces.size() > group_count)
	{
		result.push_back(String("AkGeometry3D retains ") + itos(surfaces.size() - group_count) +
				" extra surface entries; Wwise ignores them while their face groups are absent.");
	}

	if (mesh_parent || collision_object_parent || collision_shape_parent || volume_parent)
	{
		AkGeometryFaceGroups groups;
		if (!collect_face_groups(parent_node, groups, false))
		{
			result.push_back("AkGeometry3D source has no usable triangle or shape data.");
		}
	}

	return result;
}

AkGeometry3D::AkGeometry3D() { geometry_instance_object = memnew(Object); }

bool AkGeometry3D::_property_can_revert(const StringName& p_name) const
{
	if (p_name != StringName("surfaces"))
	{
		return false;
	}

	int64_t group_count = get_face_group_names(get_parent()).size();
	if (surfaces.size() != group_count)
	{
		return true;
	}

	for (int i = 0; i < surfaces.size(); ++i)
	{
		Ref<WwiseAcousticSurface> surface = surfaces[i];
		if (surface.is_null() || !surface->get_enable_surface() || surface->get_acoustic_texture().is_valid() ||
				Math::abs(surface->get_transmission_loss() - 1.0f) > 0.00001f)
		{
			return true;
		}
	}

	return false;
}

bool AkGeometry3D::_property_get_revert(const StringName& p_name, Variant& r_property) const
{
	if (p_name != StringName("surfaces"))
	{
		return false;
	}

	r_property = Array();
	return true;
}

AkGeometry3D::~AkGeometry3D()
{
	if (geometry_instance_object)
	{
		memdelete(geometry_instance_object);
		geometry_instance_object = nullptr;
	}
}

void AkGeometry3D::set_is_static(bool p_is_static)
{
	is_static = p_is_static;
	update_acoustic_transform_notifications();
}

void AkGeometry3D::update_acoustic_transform_notifications()
{
	set_notify_transform(!is_static || !get_signal_connection_list("_acoustic_source_changed").is_empty()
#if defined(TOOLS_ENABLED)
			|| (OS::get_singleton()->has_feature("editor") && Wwise::get_singleton()->is_initialized())
#endif
	);
}

bool AkGeometry3D::get_is_static() const { return is_static; }

void AkGeometry3D::set_enable_diffraction(bool p_enable_diffraction)
{
	if (enable_diffraction != p_enable_diffraction)
	{
		enable_diffraction = p_enable_diffraction;
		refresh_geometry();
	}
}

bool AkGeometry3D::get_enable_diffraction() const { return enable_diffraction; }

void AkGeometry3D::set_enable_diffraction_on_boundary_edges(bool p_enable_diffraction_on_boundary_edges)
{
	if (enable_diffraction_on_boundary_edges != p_enable_diffraction_on_boundary_edges)
	{
		enable_diffraction_on_boundary_edges = p_enable_diffraction_on_boundary_edges;
		refresh_geometry();
	}
}

bool AkGeometry3D::get_enable_diffraction_on_boundary_edges() const { return enable_diffraction_on_boundary_edges; }

void AkGeometry3D::set_bypass_portal_subtraction(bool p_bypass)
{
	if (bypass_portal_subtraction != p_bypass)
	{
		bypass_portal_subtraction = p_bypass;
		refresh_geometry();
	}
}

bool AkGeometry3D::get_bypass_portal_subtraction() const { return bypass_portal_subtraction; }

void AkGeometry3D::set_is_solid(bool p_is_solid)
{
	if (is_solid != p_is_solid)
	{
		is_solid = p_is_solid;
		refresh_geometry();
	}
}

bool AkGeometry3D::get_is_solid() const { return is_solid; }

AkAcousticVolume3D* AkGeometry3D::get_volume_parent() const
{
	return Object::cast_to<AkAcousticVolume3D>(get_parent());
}

void AkGeometry3D::set_surfaces(const Array& p_surfaces)
{
	Array updated;

	for (int i = 0; i < p_surfaces.size(); ++i)
	{
		updated.push_back(p_surfaces[i]);
	}

	surfaces.clear();

	for (int i = 0; i < updated.size(); ++i)
	{
		surfaces.push_back(updated[i]);
	}

	ensure_face_surfaces();

	connect_geometry_sources();
	notify_property_list_changed();
	refresh_geometry();
}

Array AkGeometry3D::get_surfaces() const
{
	Array result;

	for (int i = 0; i < surfaces.size(); ++i)
	{
		result.push_back(surfaces[i]);
	}

	return result;
}

void AkGeometry3D::ensure_face_surfaces()
{
	int64_t group_count = get_face_group_names(get_parent()).size();
	int64_t surface_count = MAX(surfaces.size(), group_count);
	Array ensured;

	for (int64_t i = 0; i < surface_count; ++i)
	{
		Ref<WwiseAcousticSurface> surface;

		if (i < surfaces.size())
		{
			surface = surfaces[i];
		}

		bool already_used = false;

		for (int previous = 0; previous < ensured.size(); ++previous)
		{
			Ref<WwiseAcousticSurface> previous_surface = ensured[previous];
			if (previous_surface == surface)
			{
				already_used = true;
				break;
			}
		}

		if (surface.is_null() || already_used || !surface->is_local_to_scene())
		{
			if (surface.is_valid())
			{
				surface = surface->duplicate_surface();
			}
			else
			{
				surface.instantiate();
			}
		}

		surface->set_local_to_scene(true);
		ensured.push_back(surface);
	}

	surfaces.clear();

	for (int i = 0; i < ensured.size(); ++i)
	{
		surfaces.push_back(ensured[i]);
	}

	notify_property_list_changed();
}

void AkGeometry3D::set_use_for_reflections_and_diffraction(bool p_enabled)
{
	if (use_for_reflections_and_diffraction != p_enabled)
	{
		use_for_reflections_and_diffraction = p_enabled;
		notify_property_list_changed();
		refresh_geometry();
	}
}

bool AkGeometry3D::get_use_for_reflections_and_diffraction() const { return use_for_reflections_and_diffraction; }

AkGeometry3D::SyncResult AkGeometry3D::register_wwise_geometry() { return sync_wwise_geometry(); }

const Object* AkGeometry3D::get_registered_geometry_instance() const
{
	return is_wwise_geometry_instance_set ? geometry_instance_object : nullptr;
}

void AkGeometry3D::connect_geometry_sources()
{
	disconnect_geometry_sources();
	Callable callback = callable_mp(this, &AkGeometry3D::_on_geometry_source_changed);
	Node* parent = get_parent();

	if (parent)
	{
		connected_parent_id = parent->get_instance_id();
		if (!parent->is_connected("child_order_changed", callback))
		{
			parent->connect("child_order_changed", callback);
		}
	}

	auto connect_node_signal = [&](Node* node, const StringName& signal, const Callable& signal_callback)
	{
		if (node && node->has_signal(signal) && !node->is_connected(signal, signal_callback))
		{
			node->connect(signal, signal_callback);
			connected_node_signals.push_back({ node->get_instance_id(), signal });
		}
	};

	auto connect_resource = [&](const Ref<Resource>& resource)
	{
		if (resource.is_valid() && !resource->is_connected("changed", callback))
		{
			resource->connect("changed", callback);
			connected_sources.push_back(resource);
		}
	};

	if (Object::cast_to<AkAcousticVolume3D>(parent))
	{
		connect_node_signal(parent, "box_changed", callback);
	}
	else if (Object::cast_to<CollisionObject3D>(parent))
	{
		for (int i = 0; i < parent->get_child_count(); ++i)
		{
			CollisionShape3D* collision_shape = Object::cast_to<CollisionShape3D>(parent->get_child(i));
			if (collision_shape)
			{
				connect_resource(collision_shape->get_shape());
				connect_node_signal(collision_shape, "renamed", callback);
			}
		}
	}
	else if (auto* collision_shape = Object::cast_to<CollisionShape3D>(parent))
	{
		connect_resource(collision_shape->get_shape());
	}

	if (MeshInstance3D* mesh_instance = Object::cast_to<MeshInstance3D>(parent))
	{
		connect_node_signal(mesh_instance, "mesh_changed", callback);
		Ref<Mesh> mesh = mesh_instance->get_mesh();
		connect_resource(mesh);

		if (mesh.is_valid())
		{
			for (int i = 0; i < mesh->get_surface_count(); ++i)
			{
				connect_resource(mesh->surface_get_material(i));
			}
		}
	}

	for (int i = 0; i < surfaces.size(); ++i)
	{
		Ref<WwiseAcousticSurface> surface = surfaces[i];
		connect_resource(surface);
	}
}

void AkGeometry3D::disconnect_geometry_sources()
{
	Callable callback = callable_mp(this, &AkGeometry3D::_on_geometry_source_changed);

	Node* connected_parent = Object::cast_to<Node>(ObjectDB::get_instance(connected_parent_id));
	if (connected_parent && connected_parent->is_connected("child_order_changed", callback))
	{
		connected_parent->disconnect("child_order_changed", callback);
	}

	connected_parent_id = 0;
	for (const std::pair<uint64_t, StringName>& connection : connected_node_signals)
	{
		Node* node = Object::cast_to<Node>(ObjectDB::get_instance(connection.first));
		if (node && node->is_connected(connection.second, callback))
		{
			node->disconnect(connection.second, callback);
		}
	}

	connected_node_signals.clear();

	for (Ref<Resource>& source : connected_sources)
	{
		if (source.is_valid() && source->is_connected("changed", callback))
		{
			source->disconnect("changed", callback);
		}
	}

	connected_sources.clear();
}

void AkGeometry3D::_on_geometry_source_changed()
{
	ensure_face_surfaces();
	connect_geometry_sources();
	notify_property_list_changed();
	refresh_geometry();
}

void AkGeometry3D::refresh_geometry()
{
	if (!is_inside_tree())
	{
		return;
	}

#if defined(TOOLS_ENABLED)
	if (OS::get_singleton()->has_feature("editor"))
	{
		update_gizmos();

		if (AkAcousticVolume3D* volume = get_volume_parent())
		{
			volume->update_gizmos();
		}

		queue_editor_wwise_refresh();
		return;
	}
#endif

	refresh_wwise_geometry();
}

void AkGeometry3D::refresh_wwise_geometry()
{
	if (sync_wwise_geometry() == SyncResult::SUCCESS)
	{
		emit_signal("_acoustic_geometry_refreshed");
	}
}
