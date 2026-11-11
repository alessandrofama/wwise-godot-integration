#pragma once

#include <godot_cpp/variant/color.hpp>

namespace AkAcousticsDrawUtils
{
constexpr float EDGE_WORLD_WIDTH_METERS = 0.01f;
constexpr float OUTLINE_THINNESS = 0.2f;
constexpr float OUTLINE_THICKNESS = 1.0f;
constexpr float DIFFRACTION_THICKNESS = 2.5f;

inline const godot::Color& diffraction_edge_color()
{
	static const godot::Color color(0.0f, 0.09f, 0.27f, 1.0f);
	return color;
}

inline const godot::Color& volume_outline_color()
{
	static const godot::Color color(0.01f, 0.35f, 0.96f, 1.0f);
	return color;
}
} //namespace AkAcousticsDrawUtils
