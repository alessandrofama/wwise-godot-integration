#include "ak_editor_plugin.h"
#include "scene/ak_acoustic_volume.h"
#include "scene/ak_geometry.h"
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_selection.hpp>
#include <unordered_set>

void AkEditorPlugin::_bind_methods()
{
	ClassDB::bind_method(D_METHOD("_on_editor_selection_changed"), &AkEditorPlugin::_on_editor_selection_changed);
}

void AkEditorPlugin::_on_editor_selection_changed()
{
	std::unordered_set<uint64_t> next_volumes;

	if (editor_selection)
	{
		TypedArray<Node> selected_nodes = editor_selection->get_selected_nodes();
		for (int i = 0; i < selected_nodes.size(); ++i)
		{
			Node* node = Object::cast_to<Node>(selected_nodes[i]);
			if (!node)
			{
				continue;
			}

			if (Object::cast_to<AkAcousticVolume>(node))
			{
				next_volumes.insert(node->get_instance_id());
			}
			else if (Object::cast_to<AkGeometry>(node))
			{
				if (AkAcousticVolume* parent = Object::cast_to<AkAcousticVolume>(node->get_parent()))
				{
					next_volumes.insert(parent->get_instance_id());
				}
			}
		}
	}

	auto refresh_volume = [](uint64_t p_id)
	{
		if (AkAcousticVolume* volume = Object::cast_to<AkAcousticVolume>(ObjectDB::get_instance(p_id)))
		{
			volume->update_gizmos();
			if (AkGeometry* geometry = volume->get_geometry_child())
			{
				geometry->update_gizmos();
			}
		}
	};

	for (uint64_t id : acoustic_volume_selection)
	{
		refresh_volume(id);
	}

	for (uint64_t id : next_volumes)
	{
		if (!acoustic_volume_selection.count(id))
		{
			refresh_volume(id);
		}
	}

	acoustic_volume_selection.swap(next_volumes);
}

void AkEditorPlugin::_enter_tree()
{
	EditorInterface* editor = EditorInterface::get_singleton();
	editor_selection = editor ? editor->get_selection() : nullptr;
	Callable selection_changed_callback(this, "_on_editor_selection_changed");
	if (editor_selection && !editor_selection->is_connected("selection_changed", selection_changed_callback))
	{
		editor_selection->connect("selection_changed", selection_changed_callback);
	}

	if (!ProjectSettings::get_singleton()->has_setting("autoload/WwiseRuntimeManager"))
	{
		add_autoload_singleton("WwiseRuntimeManager", "res://addons/Wwise/runtime/wwise_runtime_manager.gd");
	}

	gizmo_plugin.instantiate();
	add_node_3d_gizmo_plugin(gizmo_plugin);

	acoustic_volume_gizmo_plugin.instantiate();
	acoustic_volume_gizmo_plugin->set_undo_redo_manager(get_undo_redo());
	add_node_3d_gizmo_plugin(acoustic_volume_gizmo_plugin);

	export_plugin.instantiate();
	add_export_plugin(export_plugin);

	android_export_plugin.instantiate();
	add_export_plugin(android_export_plugin);

	inspector_plugin.instantiate();
	add_inspector_plugin(inspector_plugin);

	geometry_inspector_plugin.instantiate();
	add_inspector_plugin(geometry_inspector_plugin);

	_on_editor_selection_changed();
}

void AkEditorPlugin::_exit_tree()
{
	Callable selection_changed_callback(this, "_on_editor_selection_changed");
	if (editor_selection && editor_selection->is_connected("selection_changed", selection_changed_callback))
	{
		editor_selection->disconnect("selection_changed", selection_changed_callback);
	}

	editor_selection = nullptr;

	remove_inspector_plugin(inspector_plugin);
	remove_inspector_plugin(geometry_inspector_plugin);
	remove_export_plugin(export_plugin);
	remove_export_plugin(android_export_plugin);
	remove_node_3d_gizmo_plugin(gizmo_plugin);
	remove_node_3d_gizmo_plugin(acoustic_volume_gizmo_plugin);
	remove_autoload_singleton("WwiseRuntimeManager");
}
