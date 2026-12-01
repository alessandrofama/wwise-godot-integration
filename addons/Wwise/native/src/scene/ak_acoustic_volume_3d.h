#pragma once

#include <array>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

using namespace godot;

class AkGeometry3D;
class AkRoom3D;

struct AkAcousticVolumeFace
{
	PackedVector3Array vertices;
	PackedVector3Array edges;
	Vector3 normal;
	Vector3 center;
};

class AkAcousticVolume3D : public Node3D
{
	GDCLASS(AkAcousticVolume3D, Node3D)

private:
	Vector3 box_size{ 2.0f, 2.0f, 2.0f };
	Vector3 box_center{};

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	AkAcousticVolume3D();
	virtual PackedStringArray _get_configuration_warnings() const override;
	void set_box_size(const Vector3& p_size);
	Vector3 get_box_size() const;
	void set_box_center(const Vector3& p_center);
	Vector3 get_box_center() const;
	void set_box_state(const Transform3D& p_transform, const Vector3& p_size, const Vector3& p_center);
	AkGeometry3D* get_geometry_child() const;
	AkRoom3D* get_room_child() const;
	std::array<AkAcousticVolumeFace, 6> get_faces() const;
	PackedStringArray get_face_names() const;
};
