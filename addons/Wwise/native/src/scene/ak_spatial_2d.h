#pragma once

#include <godot_cpp/classes/node2d.hpp>

using namespace godot;

class AkSpatial2D : public Node2D
{
	GDCLASS(AkSpatial2D, Node2D);

protected:
	static void _bind_methods()
	{
		ClassDB::bind_method(D_METHOD("set_plane_offset", "plane_offset"), &AkSpatial2D::set_plane_offset);
		ClassDB::bind_method(D_METHOD("get_plane_offset"), &AkSpatial2D::get_plane_offset);
		ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "plane_offset"), "set_plane_offset", "get_plane_offset");
	}

private:
	real_t plane_offset{ 0 };

public:
	void set_plane_offset(real_t p_plane_offset) { plane_offset = p_plane_offset; }
	real_t get_plane_offset() const { return plane_offset; }
};
