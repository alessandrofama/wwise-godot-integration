#pragma once

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/theme.hpp>
#include <godot_cpp/variant/color.hpp>

namespace AkAcousticsDrawUtils
{
constexpr float EDGE_WORLD_WIDTH_METERS = 0.01f;
constexpr float OUTLINE_THINNESS = 0.2f;
constexpr float OUTLINE_THICKNESS = 1.0f;
constexpr float DIFFRACTION_THICKNESS = 2.5f;
constexpr float PORTAL_OUTLINE_THICKNESS = 5.0f;
constexpr float PORTAL_ROOM_CONNECTION_THICKNESS = 3.0f;
constexpr float PORTAL_FILL_ALPHA = 0.35f;
constexpr float PORTAL_INVALID_OUTLINE_ALPHA = 0.85f;
constexpr float PORTAL_PREVIEW_COLOR_MULTIPLIER = 1.3f;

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

inline godot::Color portal_connected_color()
{
	if (auto* editor = godot::EditorInterface::get_singleton())
	{
		const godot::Ref<godot::Theme> theme = editor->get_editor_theme();

		if (theme.is_valid() && theme->has_color("accent_color", "Editor"))
		{
			return theme->get_color("accent_color", "Editor");
		}
	}
	return volume_outline_color();
}

inline godot::Color portal_disconnected_color() { return godot::Color(0.5f, 0.5f, 0.5f, PORTAL_FILL_ALPHA); }

inline godot::Color portal_invalid_fill_color() { return godot::Color(1.0f, 0.0f, 0.0f, PORTAL_FILL_ALPHA); }

inline godot::Color portal_invalid_outline_color()
{
	return godot::Color(1.0f, 0.0f, 0.0f, PORTAL_INVALID_OUTLINE_ALPHA);
}

inline godot::Color portal_preview_color()
{
	godot::Color color = portal_connected_color() * PORTAL_PREVIEW_COLOR_MULTIPLIER;
	color.a = 1.0f;
	return color;
}

} //namespace AkAcousticsDrawUtils
