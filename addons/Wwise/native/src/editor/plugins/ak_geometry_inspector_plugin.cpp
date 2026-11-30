#include "ak_geometry_inspector_plugin.h"
#include "editor/properties/ak_geometry_surfaces_editor_property.h"
#include "scene/ak_geometry.h"

bool AkGeometryInspectorPlugin::_can_handle(Object* p_object) const
{
	return Object::cast_to<AkGeometry>(p_object) != nullptr;
}

bool AkGeometryInspectorPlugin::_parse_property(Object* p_object, Variant::Type, const String& p_name, PropertyHint,
		const String&, BitField<PropertyUsageFlags>, bool)
{
	AkGeometry* geometry = Object::cast_to<AkGeometry>(p_object);
	if (!geometry)
	{
		return false;
	}

	if (p_name == "surfaces")
	{
		add_property_editor(p_name, memnew(AkGeometrySurfacesEditorProperty));
		return true;
	}

	return false;
}
