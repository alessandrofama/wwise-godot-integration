#pragma once

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/array.hpp>
#include <utility>
#include <vector>

using namespace godot;

class AkAcousticVolume3D;

class AkGeometry3D : public Node3D
{
	GDCLASS(AkGeometry3D, Node3D);

public:
	enum class SyncResult
	{
		SUCCESS,
		RETRY,
		WAIT_FOR_CHANGE,
	};

protected:
	static void _bind_methods();
	void _notification(int p_what);
	void _validate_property(PropertyInfo& p_property) const;
	bool _property_can_revert(const StringName& p_name) const;
	bool _property_get_revert(const StringName& p_name, Variant& r_property) const;

private:
	bool is_static{ true };
	bool enable_diffraction{ true };
	bool enable_diffraction_on_boundary_edges{};
	bool bypass_portal_subtraction{};
	bool is_solid{};
	Array surfaces;
	bool use_for_reflections_and_diffraction{ true };
	std::vector<Ref<Resource>> connected_sources;
	std::vector<std::pair<uint64_t, StringName>> connected_node_signals;
	uint64_t connected_parent_id{};

	bool is_wwise_geometry_set{ false };
	bool is_wwise_geometry_instance_set{ false };

#if defined(TOOLS_ENABLED)
	bool wwise_refresh_pending = false;
	bool has_synced_transform = false;
	Transform3D last_synced_global_transform;
#endif

	SyncResult sync_wwise_geometry();
	void refresh_wwise_geometry();
	bool call_wwise_set_geometry(const PackedVector3Array& p_vertices, const PackedInt32Array& p_triangles,
			const PackedInt32Array& p_triangle_surface_indices, const PackedStringArray& p_surface_names);
	bool call_wwise_set_geometry_instance(const Transform3D& p_transform);
	void connect_geometry_sources();
	void disconnect_geometry_sources();
	void _on_geometry_source_changed();
	void refresh_geometry();
	void call_wwise_remove_geometry_set();
	void remove_wwise_geometry();

#if defined(TOOLS_ENABLED)
	void queue_editor_wwise_refresh();
	void _flush_editor_wwise_refresh();
#endif

public:
	Object* geometry_instance_object{ nullptr };

	virtual PackedStringArray _get_configuration_warnings() const override;

	AkGeometry3D();
	~AkGeometry3D();

	void set_is_static(bool p_is_static);
	bool get_is_static() const;

	void set_enable_diffraction(bool p_enable_diffraction);
	bool get_enable_diffraction() const;

	void set_enable_diffraction_on_boundary_edges(bool p_enable_diffraction_on_boundary_edges);
	bool get_enable_diffraction_on_boundary_edges() const;

	void set_bypass_portal_subtraction(bool p_bypass);
	bool get_bypass_portal_subtraction() const;

	void set_is_solid(bool p_is_solid);
	bool get_is_solid() const;

	AkAcousticVolume3D* get_volume_parent() const;

	void set_surfaces(const Array& p_surfaces);
	Array get_surfaces() const;

	void ensure_face_surfaces();

	void set_use_for_reflections_and_diffraction(bool p_enabled);
	bool get_use_for_reflections_and_diffraction() const;

	SyncResult register_wwise_geometry();
	const Object* get_registered_geometry_instance() const;
	void update_acoustic_transform_notifications();
};
