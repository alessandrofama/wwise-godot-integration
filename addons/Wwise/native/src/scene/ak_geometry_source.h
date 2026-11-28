#pragma once

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

using namespace godot;

struct AkGeometryFaceGroups
{
	PackedStringArray names;
	PackedVector3Array vertices;
	PackedInt32Array triangles;
	PackedInt32Array triangle_groups;

	bool valid() const;
};

PackedStringArray get_face_group_names(Node* parent);
bool collect_face_groups(Node* parent, AkGeometryFaceGroups& out, bool p_report_errors = true);
bool to_wwise_arrays(const AkGeometryFaceGroups& source, PackedVector3Array& out_vertices,
		PackedInt32Array& out_triangles, PackedInt32Array& out_triangle_groups);
