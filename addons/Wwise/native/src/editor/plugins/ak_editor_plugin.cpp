#include "ak_editor_plugin.h"
#include "scene/ak_acoustic_volume_3d.h"
#include "scene/ak_acoustics_manager.h"
#include "scene/ak_geometry_3d.h"
#include "scene/ak_portal_3d.h"
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_selection.hpp>

void AkEditorPlugin::_on_editor_selection_changed()
{
	std::unordered_set<uint64_t> selected_nodes;

	if (editor_selection)
	{
		const TypedArray<Node> selection = editor_selection->get_selected_nodes();
		for (int i = 0; i < selection.size(); ++i)
		{
			Object* node = selection[i];
			if (Object::cast_to<AkAcousticVolume3D>(node) || Object::cast_to<AkGeometry3D>(node) ||
					Object::cast_to<AkPortal3D>(node))
			{
				selected_nodes.insert(node->get_instance_id());
			}
		}
	}

	const auto refresh_changed_nodes = [&](const auto& p_selection, const auto& p_other_selection)
	{
		for (uint64_t id : p_selection)
		{
			if (p_other_selection.contains(id))
			{
				continue;
			}

			Object* node = ObjectDB::get_instance(id);

			if (auto* geometry = Object::cast_to<AkGeometry3D>(node))
			{
				if (auto* volume = AkAcousticVolume3DGizmoPlugin::get_geometry_volume(geometry))
				{
					volume->update_gizmos();
					geometry->update_gizmos();
				}
			}
			else if (auto* volume = Object::cast_to<AkAcousticVolume3D>(node))
			{
				const AkGeometry3D* geometry = volume->get_geometry_child();

				if (!geometry || !p_selection.contains(geometry->get_instance_id()) ||
						!p_other_selection.contains(geometry->get_instance_id()))
				{
					volume->update_gizmos();
				}
			}
			else if (auto* portal = Object::cast_to<AkPortal3D>(node))
			{
				portal->update_gizmos();
			}
		}
	};

	refresh_changed_nodes(selected_gizmo_nodes, selected_nodes);
	refresh_changed_nodes(selected_nodes, selected_gizmo_nodes);
	selected_gizmo_nodes.swap(selected_nodes);
}

void AkEditorPlugin::_enter_tree()
{
	AkAcousticsManager::install(this);

	EditorInterface* editor = EditorInterface::get_singleton();
	editor_selection = editor ? editor->get_selection() : nullptr;

	if (!ProjectSettings::get_singleton()->has_setting("autoload/WwiseRuntimeManager"))
	{
		add_autoload_singleton("WwiseRuntimeManager", "res://addons/Wwise/runtime/wwise_runtime_manager.gd");
	}

	gizmo_plugin.instantiate();
	add_node_3d_gizmo_plugin(gizmo_plugin);

	acoustic_volume_gizmo_plugin.instantiate();
	acoustic_volume_gizmo_plugin->set_undo_redo_manager(get_undo_redo());
	add_node_3d_gizmo_plugin(acoustic_volume_gizmo_plugin);

	portal_gizmo_plugin.instantiate();
	portal_gizmo_plugin->set_undo_redo_manager(get_undo_redo());
	add_node_3d_gizmo_plugin(portal_gizmo_plugin);

	export_plugin.instantiate();
	add_export_plugin(export_plugin);

	android_export_plugin.instantiate();
	add_export_plugin(android_export_plugin);

	inspector_plugin.instantiate();
	add_inspector_plugin(inspector_plugin);

	geometry_inspector_plugin.instantiate();
	add_inspector_plugin(geometry_inspector_plugin);

	const Callable selection_changed_callback = callable_mp(this, &AkEditorPlugin::_on_editor_selection_changed);
	if (editor_selection && !editor_selection->is_connected("selection_changed", selection_changed_callback))
	{
		editor_selection->connect("selection_changed", selection_changed_callback);
	}
	_on_editor_selection_changed();
}

void AkEditorPlugin::_exit_tree()
{
	const Callable selection_changed_callback = callable_mp(this, &AkEditorPlugin::_on_editor_selection_changed);

	if (editor_selection && editor_selection->is_connected("selection_changed", selection_changed_callback))
	{
		editor_selection->disconnect("selection_changed", selection_changed_callback);
	}

	editor_selection = nullptr;
	selected_gizmo_nodes.clear();

	remove_inspector_plugin(inspector_plugin);
	remove_inspector_plugin(geometry_inspector_plugin);
	remove_export_plugin(export_plugin);
	remove_export_plugin(android_export_plugin);
	remove_node_3d_gizmo_plugin(gizmo_plugin);
	remove_node_3d_gizmo_plugin(acoustic_volume_gizmo_plugin);
	remove_node_3d_gizmo_plugin(portal_gizmo_plugin);
	portal_gizmo_plugin.unref();
	remove_autoload_singleton("WwiseRuntimeManager");
}
