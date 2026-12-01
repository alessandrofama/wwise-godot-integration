#include "ak_geometry_3d_inspector_plugin.h"
#include "editor/properties/ak_geometry_3d_surfaces_editor_property.h"
#include "scene/ak_geometry_3d.h"

bool AkGeometry3DInspectorPlugin::_can_handle(Object* p_object) const
{
	return Object::cast_to<AkGeometry3D>(p_object) != nullptr;
}

bool AkGeometry3DInspectorPlugin::_parse_property(Object* p_object, Variant::Type, const String& p_name, PropertyHint,
		const String&, BitField<PropertyUsageFlags>, bool)
{
	AkGeometry3D* geometry = Object::cast_to<AkGeometry3D>(p_object);
	if (!geometry)
	{
		return false;
	}

	if (p_name == "surfaces")
	{
		add_property_editor(p_name, memnew(AkGeometry3DSurfacesEditorProperty));
		return true;
	}

	return false;
}
