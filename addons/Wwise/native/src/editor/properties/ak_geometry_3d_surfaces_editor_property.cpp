#include "ak_geometry_3d_surfaces_editor_property.h"

#include "core/types/wwise_acoustic_surface.h"
#include "editor/ak_wwise_inspector_picker.h"
#include "editor/properties/ak_wwise_editor_property_acoustic_texture.h"
#include "scene/ak_geometry_3d.h"
#include "scene/ak_geometry_source.h"
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/h_separator.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/variant/color.hpp>

void AkGeometry3DSurfacesEditorProperty::_bind_methods()
{
	ClassDB::bind_method(
			D_METHOD("_open_texture_picker", "face_index"), &AkGeometry3DSurfacesEditorProperty::_open_texture_picker);
	ClassDB::bind_method(D_METHOD("_on_texture_selected", "item", "face_index"),
			&AkGeometry3DSurfacesEditorProperty::_on_texture_selected);
	ClassDB::bind_method(D_METHOD("_on_picker_closed"), &AkGeometry3DSurfacesEditorProperty::_on_picker_closed);
	ClassDB::bind_method(
			D_METHOD("_on_all_loss_mixed_pressed"), &AkGeometry3DSurfacesEditorProperty::_on_all_loss_mixed_pressed);
	ClassDB::bind_method(D_METHOD("_on_enable_toggled", "enabled", "face_index"),
			&AkGeometry3DSurfacesEditorProperty::_on_enable_toggled);
	ClassDB::bind_method(
			D_METHOD("_on_loss_changed", "loss", "face_index"), &AkGeometry3DSurfacesEditorProperty::_on_loss_changed);
}

void AkGeometry3DSurfacesEditorProperty::_notification(int p_what)
{
	if (p_what == NOTIFICATION_EXIT_TREE)
	{
		_close_picker();
		return;
	}

	if (p_what != NOTIFICATION_ENTER_TREE || root)
	{
		return;
	}

	set_label("Surfaces");
	MarginContainer* margins = memnew(MarginContainer);
	const auto ed_scale = EditorInterface::get_singleton()->get_editor_scale();
	margins->add_theme_constant_override("margin_top", static_cast<int32_t>(Math::round(4 * ed_scale)));
	margins->add_theme_constant_override("margin_bottom", static_cast<int32_t>(Math::round(4 * ed_scale)));
	margins->add_theme_constant_override("margin_left", static_cast<int32_t>(Math::round(4 * ed_scale)));
	margins->add_theme_constant_override("margin_right", static_cast<int32_t>(Math::round(4 * ed_scale)));
	add_child(margins);
	root = memnew(VBoxContainer);
	root->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	margins->add_child(root);
	_rebuild_rows(_get_face_group_names());
	set_bottom_editor(margins);
}

PackedStringArray AkGeometry3DSurfacesEditorProperty::_get_face_group_names()
{
	AkGeometry3D* geometry = Object::cast_to<AkGeometry3D>(get_edited_object());
	return geometry ? get_face_group_names(geometry->get_parent()) : PackedStringArray();
}

void AkGeometry3DSurfacesEditorProperty::_rebuild_rows(const PackedStringArray& p_names)
{
	if (!root)
	{
		return;
	}

	if (face_grid)
	{
		root->remove_child(face_grid);
		memdelete(face_grid);
	}

	group_names = p_names;
	face_enabled.clear();
	face_texture.clear();
	face_loss.clear();

	face_grid = memnew(GridContainer);
	face_grid->set_columns(4);
	face_grid->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	root->add_child(face_grid);
	const char* column_names[4] = { "Surface", "Enabled", "Texture", "TL" };

	for (int i = 0; i < 4; ++i)
	{
		Label* column = memnew(Label);
		column->set_text(column_names[i]);
		face_grid->add_child(column);
	}

	Label* all_label = memnew(Label);
	all_label->set_text("All Surfaces");
	face_grid->add_child(all_label);
	all_enabled = memnew(CheckBox);
	all_enabled->connect(
			"toggled", callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_on_enable_toggled).bind(-1));
	face_grid->add_child(all_enabled);
	all_texture = memnew(Button);
	all_texture->set_clip_text(true);
	all_texture->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	AkWwiseEditorPropertyAcousticTexture::update_button(all_texture, Ref<WwiseAcousticTexture>());
	all_texture->connect(
			"pressed", callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_open_texture_picker).bind(-1));
	face_grid->add_child(all_texture);
	HBoxContainer* all_loss_container = memnew(HBoxContainer);
	all_loss_container->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	all_loss_mixed = memnew(Button);
	all_loss_mixed->set_text("Mixed");
	all_loss_mixed->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	all_loss_mixed->set_tooltip_text("Click to set the same transmission loss on all surfaces");
	all_loss_mixed->connect(
			"pressed", callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_on_all_loss_mixed_pressed));
	all_loss_container->add_child(all_loss_mixed);
	all_loss = memnew(SpinBox);
	all_loss->hide();
	all_loss->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	all_loss->set_focus_mode(Control::FOCUS_ALL);
	all_loss->set_min(0.0);
	all_loss->set_max(1.0);
	all_loss->set_step(0.01);
	all_loss->set_tooltip_text("Set Transmission Loss for all surfaces (0 to 1)");
	all_loss->connect(
			"value_changed", callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_on_loss_changed).bind(-1));
	all_loss_container->add_child(all_loss);
	face_grid->add_child(all_loss_container);

	for (int i = 0; i < 4; ++i)
	{
		face_grid->add_child(memnew(HSeparator));
	}

	for (int i = 0; i < group_names.size(); ++i)
	{
		Label* heading = memnew(Label);
		heading->set_text(group_names[i]);
		face_grid->add_child(heading);

		CheckBox* enabled = memnew(CheckBox);
		enabled->set_tooltip_text("Enable Surface");
		enabled->connect("toggled", callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_on_enable_toggled).bind(i));
		face_grid->add_child(enabled);
		face_enabled.push_back(enabled);

		Button* texture = memnew(Button);
		texture->set_clip_text(true);
		texture->set_h_size_flags(Control::SIZE_EXPAND_FILL);
		AkWwiseEditorPropertyAcousticTexture::update_button(texture, Ref<WwiseAcousticTexture>());
		texture->connect(
				"pressed", callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_open_texture_picker).bind(i));
		face_grid->add_child(texture);
		face_texture.push_back(texture);

		SpinBox* loss = memnew(SpinBox);
		loss->set_min(0.0);
		loss->set_max(1.0);
		loss->set_step(0.01);
		loss->set_tooltip_text("Transmission Loss (0 to 1)");
		loss->connect(
				"value_changed", callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_on_loss_changed).bind(i));
		face_grid->add_child(loss);
		face_loss.push_back(loss);
	}
}

Array AkGeometry3DSurfacesEditorProperty::_get_surfaces()
{
	if (!get_edited_object())
	{
		return Array();
	}

	Variant value = get_edited_object()->get("surfaces");
	Array result;

	if (value.get_type() != Variant::ARRAY)
	{
		return result;
	}

	Array source = value;

	for (int i = 0; i < source.size(); ++i)
	{
		result.push_back(source[i]);
	}

	return result;
}

void AkGeometry3DSurfacesEditorProperty::_update_property()
{
	if (!root || !get_edited_object())
	{
		return;
	}

	PackedStringArray current_names = _get_face_group_names();
	bool names_changed = current_names.size() != group_names.size();

	for (int i = 0; !names_changed && i < current_names.size(); ++i)
	{
		names_changed = current_names[i] != group_names[i];
	}

	if (names_changed)
	{
		_rebuild_rows(current_names);
	}

	Array surfaces = _get_surfaces();

	if (surfaces.size() < static_cast<int64_t>(face_enabled.size()))
	{
		return;
	}

	updating = true;

	Ref<WwiseAcousticSurface> first;

	for (int i = 0; i < static_cast<int>(face_enabled.size()); ++i)
	{
		first = surfaces[i];
		if (first.is_valid())
		{
			break;
		}
	}

	if (first.is_null())
	{
		updating = false;
		return;
	}

	bool texture_mixed = false;
	bool loss_mixed = false;
	bool all_surfaces_enabled = true;
	bool any_surface_enabled = false;
	Ref<WwiseAcousticTexture> first_texture = first->get_acoustic_texture();
	float first_loss = first->get_transmission_loss();

	for (int i = 0; i < static_cast<int>(face_enabled.size()); ++i)
	{
		Ref<WwiseAcousticSurface> surface = surfaces[i];

		if (surface.is_null())
		{
			continue;
		}

		Ref<WwiseAcousticTexture> texture = surface->get_acoustic_texture();
		face_enabled[i]->set_pressed(surface->get_enable_surface());
		AkWwiseEditorPropertyAcousticTexture::update_button(face_texture[i], texture);
		face_loss[i]->set_value(surface->get_transmission_loss());
		face_loss[i]->set_editable(surface->get_enable_surface());
		face_loss[i]->set_modulate(
				surface->get_enable_surface() ? Color(1.0f, 1.0f, 1.0f, 1.0f) : Color(0.65f, 0.65f, 0.65f, 1.0f));
		all_surfaces_enabled &= surface->get_enable_surface();
		any_surface_enabled |= surface->get_enable_surface();
		texture_mixed |= texture != first_texture;
		loss_mixed |= Math::abs(surface->get_transmission_loss() - first_loss) > 0.00001f;
	}

	all_enabled->set_pressed(all_surfaces_enabled);
	AkWwiseEditorPropertyAcousticTexture::update_button(all_texture, first_texture, texture_mixed);
	all_loss->set_value(first_loss);
	all_loss->set_editable(any_surface_enabled);
	all_loss->set_modulate(any_surface_enabled ? Color(1.0f, 1.0f, 1.0f, 1.0f) : Color(0.65f, 0.65f, 0.65f, 1.0f));
	all_loss_mixed->set_disabled(!any_surface_enabled);
	all_loss_mixed->set_modulate(
			any_surface_enabled ? Color(1.0f, 1.0f, 1.0f, 1.0f) : Color(0.65f, 0.65f, 0.65f, 1.0f));

	if (!loss_mixed)
	{
		all_loss_editing = false;
	}

	all_loss_mixed->set_visible(loss_mixed && !all_loss_editing);
	all_loss->set_visible(!loss_mixed || all_loss_editing);
	updating = false;
}

void AkGeometry3DSurfacesEditorProperty::_open_texture_picker(int p_face_index)
{
	if (p_face_index >= static_cast<int>(face_texture.size()))
	{
		return;
	}

	_close_picker();
	picker = memnew(AkWwiseInspectorPicker);
	add_child(picker);
	picker->tree->connect("ws_wwise_property_activated",
			callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_on_texture_selected).bind(p_face_index));
	picker->connect("canceled", callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_on_picker_closed));
	picker->connect("close_requested", callable_mp(this, &AkGeometry3DSurfacesEditorProperty::_on_picker_closed));
	picker->open(WwiseObjectType::AcousticTexture, get_global_mouse_position());
}

void AkGeometry3DSurfacesEditorProperty::_on_texture_selected(const AkWwiseTreeItem* p_item, int p_face_index)
{
	if (!picker)
	{
		return;
	}

	if (!p_item)
	{
		_close_picker();
		return;
	}

	Ref<WwiseAcousticTexture> texture = AkWwiseEditorPropertyAcousticTexture::create_reference(p_item);
	if (p_face_index >= static_cast<int>(face_texture.size()))
	{
		_close_picker();
		return;
	}

	_set_surface_values(p_face_index, "acoustic_texture", texture);
	_close_picker();
}

void AkGeometry3DSurfacesEditorProperty::_on_picker_closed() { _close_picker(); }

void AkGeometry3DSurfacesEditorProperty::_close_picker()
{
	if (!picker)
	{
		return;
	}

	AkWwiseInspectorPicker* closing_picker = picker;
	picker = nullptr;
	closing_picker->close();
}

void AkGeometry3DSurfacesEditorProperty::_on_enable_toggled(bool p_enabled, int p_face_index)
{
	if (updating)
	{
		return;
	}

	_set_surface_values(p_face_index, "enable_surface", p_enabled);
}

void AkGeometry3DSurfacesEditorProperty::_on_all_loss_mixed_pressed()
{
	all_loss_editing = true;
	all_loss_mixed->hide();
	all_loss->show();
	all_loss->grab_focus();
}

void AkGeometry3DSurfacesEditorProperty::_on_loss_changed(double p_loss, int p_face_index)
{
	if (updating)
	{
		return;
	}

	_set_surface_values(p_face_index, "transmission_loss", p_loss);
}

void AkGeometry3DSurfacesEditorProperty::_set_surface_values(
		int p_face_index, const StringName& p_property, const Variant& p_value)
{
	Array updated = _get_surfaces();
	if (p_face_index < -1 || p_face_index >= static_cast<int>(face_enabled.size()) ||
			updated.size() < static_cast<int64_t>(face_enabled.size()))
	{
		return;
	}

	for (int i = 0; i < static_cast<int>(face_enabled.size()); ++i)
	{
		if (p_face_index >= 0 && p_face_index != i)
		{
			continue;
		}

		Ref<WwiseAcousticSurface> surface = updated[i];
		if (surface.is_valid())
		{
			Ref<WwiseAcousticSurface> copy = surface->duplicate_surface();
			copy->set_local_to_scene(true);
			copy->set(p_property, p_value);
			updated[i] = copy;
		}
	}

	emit_changed(get_edited_property(), updated);
}
