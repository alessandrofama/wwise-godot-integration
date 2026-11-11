#include "wwise_acoustic_surface.h"
#include <godot_cpp/core/math.hpp>

void WwiseAcousticSurface::_bind_methods()
{
	ClassDB::bind_method(D_METHOD("set_enable_surface", "enable_surface"), &WwiseAcousticSurface::set_enable_surface);
	ClassDB::bind_method(D_METHOD("get_enable_surface"), &WwiseAcousticSurface::get_enable_surface);
	ClassDB::bind_method(
			D_METHOD("set_acoustic_texture", "acoustic_texture"), &WwiseAcousticSurface::set_acoustic_texture);
	ClassDB::bind_method(D_METHOD("get_acoustic_texture"), &WwiseAcousticSurface::get_acoustic_texture);
	ClassDB::bind_method(
			D_METHOD("set_transmission_loss", "transmission_loss"), &WwiseAcousticSurface::set_transmission_loss);
	ClassDB::bind_method(D_METHOD("get_transmission_loss"), &WwiseAcousticSurface::get_transmission_loss);

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enable_surface"), "set_enable_surface", "get_enable_surface");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "acoustic_texture", PROPERTY_HINT_RESOURCE_TYPE, "WwiseAcousticTexture"),
			"set_acoustic_texture", "get_acoustic_texture");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "transmission_loss", PROPERTY_HINT_RANGE, "0,1,0.01"),
			"set_transmission_loss", "get_transmission_loss");
}

void WwiseAcousticSurface::set_enable_surface(bool p_enable)
{
	if (enable_surface != p_enable)
	{
		enable_surface = p_enable;
		emit_changed();
	}
}

bool WwiseAcousticSurface::get_enable_surface() const { return enable_surface; }

void WwiseAcousticSurface::set_acoustic_texture(const Ref<WwiseAcousticTexture>& p_acoustic_texture)
{
	if (acoustic_texture != p_acoustic_texture)
	{
		acoustic_texture = p_acoustic_texture;
		emit_changed();
	}
}

Ref<WwiseAcousticTexture> WwiseAcousticSurface::get_acoustic_texture() const { return acoustic_texture; }

void WwiseAcousticSurface::set_transmission_loss(float p_transmission_loss)
{
	float clamped = Math::clamp(p_transmission_loss, 0.0f, 1.0f);
	if (transmission_loss != clamped)
	{
		transmission_loss = clamped;
		emit_changed();
	}
}

float WwiseAcousticSurface::get_transmission_loss() const { return transmission_loss; }

Ref<WwiseAcousticSurface> WwiseAcousticSurface::duplicate_surface() const
{
	Ref<WwiseAcousticSurface> copy;
	copy.instantiate();
	copy->set_enable_surface(enable_surface);
	copy->set_acoustic_texture(acoustic_texture);
	copy->set_transmission_loss(transmission_loss);
	copy->set_local_to_scene(is_local_to_scene());
	return copy;
}
