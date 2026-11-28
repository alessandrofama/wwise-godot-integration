#pragma once

#include "core/types/wwise_acoustic_texture.h"
#include <godot_cpp/classes/resource.hpp>

using namespace godot;

class WwiseAcousticSurface : public Resource
{
	GDCLASS(WwiseAcousticSurface, Resource);

protected:
	static void _bind_methods();

private:
	bool enable_surface{ true };
	Ref<WwiseAcousticTexture> acoustic_texture;
	float transmission_loss{ 1.0f };

public:
	void set_enable_surface(bool p_enable);
	bool get_enable_surface() const;
	void set_acoustic_texture(const Ref<WwiseAcousticTexture>& p_acoustic_texture);
	Ref<WwiseAcousticTexture> get_acoustic_texture() const;
	void set_transmission_loss(float p_transmission_loss);
	float get_transmission_loss() const;
	Ref<WwiseAcousticSurface> duplicate_surface() const;
};
