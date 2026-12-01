#pragma once

#include "editor/plugins/ak_acoustic_volume_3d_gizmo_plugin.h"
#include "editor/plugins/ak_android_export_plugin.h"
#include "editor/plugins/ak_editor_export_plugin.h"
#include "editor/plugins/ak_event_3d_gizmo_plugin.h"
#include "editor/plugins/ak_geometry_3d_inspector_plugin.h"
#include "editor/plugins/ak_portal_3d_gizmo_plugin.h"
#include "editor/plugins/ak_wwise_editor_inspector_plugin.h"
#include <godot_cpp/classes/editor_plugin.hpp>
#include <unordered_set>

namespace godot
{
class EditorSelection;
}

using namespace godot;

class AkEditorPlugin : public EditorPlugin
{
	GDCLASS(AkEditorPlugin, EditorPlugin);

protected:
	static void _bind_methods() {}

private:
	Ref<AkEvent3DGizmoPlugin> gizmo_plugin;
	Ref<AkAcousticVolume3DGizmoPlugin> acoustic_volume_gizmo_plugin;
	Ref<AkPortal3DGizmoPlugin> portal_gizmo_plugin;
	Ref<AkEditorExportPlugin> export_plugin;
	Ref<AkAndroidExportPlugin> android_export_plugin;
	Ref<AkWwiseEditorInspectorPlugin> inspector_plugin;
	Ref<AkGeometry3DInspectorPlugin> geometry_inspector_plugin;
	EditorSelection* editor_selection = nullptr;
	std::unordered_set<uint64_t> selected_gizmo_nodes;

	void _on_editor_selection_changed();

public:
	virtual void _enter_tree() override;
	virtual void _exit_tree() override;
};
