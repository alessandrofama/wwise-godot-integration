#include "ak_wwise_editor_property_acoustic_texture.h"

void AkWwiseEditorPropertyAcousticTexture::_bind_methods() {}

String AkWwiseEditorPropertyAcousticTexture::get_button_placeholder_text() const
{
	return "Select Acoustic Texture...";
}

WwiseObjectType AkWwiseEditorPropertyAcousticTexture::get_wwise_object_type() const
{
	return WwiseObjectType::AcousticTexture;
}

Ref<WwiseAcousticTexture> AkWwiseEditorPropertyAcousticTexture::create_reference(const AkWwiseTreeItem* p_item)
{
	return WwiseBaseType::find_or_create_wwise_object<WwiseAcousticTexture>(
			p_item->get_object_type(), p_item->get_name(), p_item->get_guid());
}

void AkWwiseEditorPropertyAcousticTexture::update_button(
		Button* p_button, const Ref<WwiseAcousticTexture>& p_texture, bool p_mixed)
{
	if (!p_button)
	{
		return;
	}

	p_button->set_button_icon(AkEditorUtils::get_singleton()->get_editor_icon(WwiseObjectType::AcousticTexture));
	if (p_mixed)
	{
		p_button->set_text("Mixed");
	}
	else if (p_texture.is_valid())
	{
		p_button->set_text(p_texture->get_display_name());
	}
	else
	{
		p_button->set_text("Select Acoustic Texture...");
	}
}

void AkWwiseEditorPropertyAcousticTexture::set_wwise_reference(const AkWwiseTreeItem* p_item)
{
	Ref<WwiseAcousticTexture> reference = create_reference(p_item);
	emit_changed(get_edited_property(), reference);
}
