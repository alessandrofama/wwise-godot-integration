#pragma once

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/editor_property.hpp>
#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/classes/spin_box.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <vector>

using namespace godot;

class AkWwiseInspectorPicker;
class AkWwiseTreeItem;

class AkGeometry3DSurfacesEditorProperty : public EditorProperty
{
	GDCLASS(AkGeometry3DSurfacesEditorProperty, EditorProperty);

protected:
	static void _bind_methods();
	void _notification(int p_what);

private:
	VBoxContainer* root{ nullptr };
	GridContainer* face_grid{ nullptr };
	CheckBox* all_enabled{ nullptr };
	Button* all_texture{ nullptr };
	Button* all_loss_mixed{ nullptr };
	SpinBox* all_loss{ nullptr };
	std::vector<CheckBox*> face_enabled;
	std::vector<Button*> face_texture;
	std::vector<SpinBox*> face_loss;
	PackedStringArray group_names;
	AkWwiseInspectorPicker* picker{ nullptr };
	bool updating{};
	bool all_loss_editing{};

	PackedStringArray _get_face_group_names();
	void _rebuild_rows(const PackedStringArray& p_names);
	void _open_texture_picker(int p_face_index);
	void _on_texture_selected(const AkWwiseTreeItem* p_item, int p_face_index);
	void _on_picker_closed();
	void _close_picker();
	void _on_all_loss_mixed_pressed();
	void _on_enable_toggled(bool p_enabled, int p_face_index);
	void _on_loss_changed(double p_loss, int p_face_index);
	void _set_surface_values(int p_face_index, const StringName& p_property, const Variant& p_value);
	Array _get_surfaces();

public:
	virtual void _update_property() override;
};
