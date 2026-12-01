#pragma once

#include <array>
#include <godot_cpp/classes/editor_node3d_gizmo_plugin.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <unordered_map>

namespace godot
{
class EditorUndoRedoManager;
}

using namespace godot;

class AkPortal3D;
class AkRoom3D;

class AkPortal3DGizmoPlugin : public EditorNode3DGizmoPlugin
{
	GDCLASS(AkPortal3DGizmoPlugin, EditorNode3DGizmoPlugin);

protected:
	static void _bind_methods() {}

private:
	struct HandleDrag
	{
		ObjectID portal_id;
		int32_t handle_id = -1;
		Vector3 size;
		Vector3 center;
		Transform3D transform;
		Transform3D world_transform;
		Vector3 plane_point;
		real_t pointer_start = 0;
		bool has_pointer_start = false;
	};

	HandleDrag drag;
	EditorUndoRedoManager* undo_redo = nullptr;
	std::unordered_map<uint64_t, std::array<ObjectID, 4>> portal_labels;
	void update_portal_labels(AkPortal3D* p_portal, AkRoom3D* p_front_room, AkRoom3D* p_back_room);
	void hide_portal_labels(uint64_t p_portal_id);
	void remove_portal_labels(uint64_t p_portal_id);

public:
	AkPortal3DGizmoPlugin();
	~AkPortal3DGizmoPlugin();
	void set_undo_redo_manager(EditorUndoRedoManager* p_undo_redo);

	bool _has_gizmo(Node3D* p_node) const override;
	String _get_gizmo_name() const override;
	int32_t _get_priority() const override;
	void _redraw(const Ref<EditorNode3DGizmo>& p_gizmo) override;
	String _get_handle_name(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_id, bool p_secondary) const override;
	Variant _get_handle_value(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_id, bool p_secondary) const override;
	void _begin_handle_action(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_id, bool p_secondary) override;
	void _set_handle(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_id, bool p_secondary, Camera3D* p_camera,
			const Vector2& p_screen_pos) override;
	void _commit_handle(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_id, bool p_secondary, const Variant& p_restore,
			bool p_cancel) override;
};
