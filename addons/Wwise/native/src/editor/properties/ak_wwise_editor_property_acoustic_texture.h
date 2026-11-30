#pragma once

#include "core/types/wwise_acoustic_texture.h"
#include "core/wwise_object_type.h"
#include "editor/ak_editor_utils.h"
#include "editor/properties/ak_wwise_editor_property.h"
#include <godot_cpp/classes/button.hpp>

using namespace godot;

class AkWwiseEditorPropertyAcousticTexture : public AkWwiseEditorProperty
{
	GDCLASS(AkWwiseEditorPropertyAcousticTexture, AkWwiseEditorProperty);

protected:
	static void _bind_methods();

public:
	static Ref<WwiseAcousticTexture> create_reference(const AkWwiseTreeItem* p_item);
	static void update_button(Button* p_button, const Ref<WwiseAcousticTexture>& p_texture, bool p_mixed = false);
	virtual String get_button_placeholder_text() const override;
	virtual WwiseObjectType get_wwise_object_type() const override;
	virtual void set_wwise_reference(const AkWwiseTreeItem* p_item) override;
};
