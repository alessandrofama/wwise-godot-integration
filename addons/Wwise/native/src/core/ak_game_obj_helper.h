#pragma once

#include "core/wwise_gdextension.h"
#include <godot_cpp/core/math.hpp>

class AkGameObjHelper
{
public:
	static bool register_game_obj(const Node* p_game_object)
	{
		return Wwise::get_singleton()->register_game_obj(p_game_object, p_game_object->get_name());
	}

	static bool unregister_game_obj(const Node* p_game_object)
	{
		return Wwise::get_singleton()->unregister_game_obj(p_game_object);
	}

	static void set_position(
			const Node2D* p_game_object, const real_t p_plane_offset, Transform2D& p_cached_transform,
			real_t& p_cached_plane_offset, bool& p_has_cached_transform)
	{
		const Transform2D current = p_game_object->get_global_transform();

		if (!p_has_cached_transform || !current.is_equal_approx(p_cached_transform) ||
				!Math::is_equal_approx(p_plane_offset, p_cached_plane_offset))
		{
			if (Wwise::get_singleton()->set_2d_position(p_game_object, current, p_plane_offset))
			{
				p_cached_transform = current;
				p_cached_plane_offset = p_plane_offset;
				p_has_cached_transform = true;
			}
		}
	}

	static void set_position(const Node3D* p_game_object, Transform3D& p_cached_transform, bool& p_has_cached_transform)
	{
		const Transform3D current = p_game_object->get_global_transform();

		if (!p_has_cached_transform || !current.is_equal_approx(p_cached_transform))
		{
			if (Wwise::get_singleton()->set_3d_position(p_game_object, current))
			{
				p_cached_transform = current;
				p_has_cached_transform = true;
			}
		}
	}
};
