#pragma once

#include <godot_cpp/classes/editor_node3d_gizmo_plugin.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <unordered_map>

using namespace godot;

class AkAcousticVolume3D;
class AkGeometry3D;

class AkAcousticVolume3DGizmoPlugin : public EditorNode3DGizmoPlugin
{
	GDCLASS(AkAcousticVolume3DGizmoPlugin, EditorNode3DGizmoPlugin);

protected:
	static void _bind_methods() {}

private:
	struct HandleDragState
	{
		int32_t handle_id = -1;
		Vector3 initial_size;
		Vector3 initial_center;
		Transform3D initial_volume_transform;
		Transform3D initial_volume_global_transform;
		Vector3 plane_point_global;
		real_t pointer_start_axis = 0.0;
		bool has_pointer_start = false;
	};

	std::unordered_map<uint64_t, HandleDragState> active_handle_drags;
	EditorUndoRedoManager* undo_redo = nullptr;

public:
	AkAcousticVolume3DGizmoPlugin();
	static AkAcousticVolume3D* get_geometry_volume(AkGeometry3D* p_geometry);
	void set_undo_redo_manager(EditorUndoRedoManager* p_undo_redo);
	virtual bool _has_gizmo(Node3D* p_node) const override;
	virtual String _get_gizmo_name() const override;
	virtual int32_t _get_priority() const override;
	virtual void _redraw(const Ref<EditorNode3DGizmo>& p_gizmo) override;
	virtual String _get_handle_name(
			const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_handle_id, bool p_secondary) const override;
	virtual Variant _get_handle_value(
			const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_handle_id, bool p_secondary) const override;
	virtual void _begin_handle_action(
			const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_handle_id, bool p_secondary) override;
	virtual void _set_handle(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_handle_id, bool p_secondary,
			Camera3D* p_camera, const Vector2& p_screen_pos) override;
	virtual void _commit_handle(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_handle_id, bool p_secondary,
			const Variant& p_restore, bool p_cancel) override;
};
