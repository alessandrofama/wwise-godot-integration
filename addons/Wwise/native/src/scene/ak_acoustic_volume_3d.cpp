#include "ak_acoustic_volume_3d.h"
#include "ak_geometry_3d.h"
#include "ak_room_3d.h"
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/scene_tree.hpp>

namespace
{
constexpr real_t ACOUSTIC_VOLUME_MIN_BOX_SIZE = real_t(0.001);

Vector3 clamp_box_size(const Vector3& p_size)
{
	return Vector3(MAX(p_size.x, ACOUSTIC_VOLUME_MIN_BOX_SIZE), MAX(p_size.y, ACOUSTIC_VOLUME_MIN_BOX_SIZE),
			MAX(p_size.z, ACOUSTIC_VOLUME_MIN_BOX_SIZE));
}

} //namespace

void AkAcousticVolume3D::_bind_methods()
{
	ClassDB::bind_method(D_METHOD("set_box_size", "box_size"), &AkAcousticVolume3D::set_box_size);
	ClassDB::bind_method(D_METHOD("get_box_size"), &AkAcousticVolume3D::get_box_size);
	ClassDB::bind_method(D_METHOD("set_box_center", "box_center"), &AkAcousticVolume3D::set_box_center);
	ClassDB::bind_method(D_METHOD("get_box_center"), &AkAcousticVolume3D::get_box_center);
	ClassDB::bind_method(
			D_METHOD("set_box_state", "transform", "box_size", "box_center"), &AkAcousticVolume3D::set_box_state);
	ADD_SIGNAL(MethodInfo("box_changed"));
	ADD_SIGNAL(MethodInfo("_acoustic_source_changed"));
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "box_size", PROPERTY_HINT_NONE), "set_box_size", "get_box_size");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "box_center", PROPERTY_HINT_NONE), "set_box_center", "get_box_center");
}

AkAcousticVolume3D::AkAcousticVolume3D() { set_notify_transform(true); }

void AkAcousticVolume3D::set_box_size(const Vector3& p_size)
{
	Vector3 size = clamp_box_size(p_size);
	if (box_size != size)
	{
		box_size = size;
		emit_signal("box_changed");
		update_gizmos();
		update_configuration_warnings();
	}
}

Vector3 AkAcousticVolume3D::get_box_size() const { return box_size; }

void AkAcousticVolume3D::set_box_center(const Vector3& p_center)
{
	if (box_center != p_center)
	{
		box_center = p_center;
		emit_signal("box_changed");
		update_gizmos();
		update_configuration_warnings();
	}
}

Vector3 AkAcousticVolume3D::get_box_center() const { return box_center; }

void AkAcousticVolume3D::set_box_state(const Transform3D& p_transform, const Vector3& p_size, const Vector3& p_center)
{
	Vector3 size = clamp_box_size(p_size);
	bool bounds_changed = box_size != size || box_center != p_center;
	bool transform_changed = get_transform() != p_transform;
	if (transform_changed)
	{
		set_transform(p_transform);
	}

	box_size = size;
	box_center = p_center;
	if (bounds_changed)
	{
		emit_signal("box_changed");
	}

	if (bounds_changed || transform_changed)
	{
		update_gizmos();
		update_configuration_warnings();
	}
}

AkGeometry3D* AkAcousticVolume3D::get_geometry_child() const
{
	for (int child_index = 0; child_index < get_child_count(); ++child_index)
	{
		if (AkGeometry3D* geometry = Object::cast_to<AkGeometry3D>(get_child(child_index)))
		{
			return geometry;
		}
	}

	return nullptr;
}

AkRoom3D* AkAcousticVolume3D::get_room_child() const
{
	for (int child_index = 0; child_index < get_child_count(); ++child_index)
	{
		if (AkRoom3D* room = Object::cast_to<AkRoom3D>(get_child(child_index)))
		{
			return room;
		}
	}

	return nullptr;
}

namespace
{
void refresh_associated_geometry(AkAcousticVolume3D* volume)
{
	AkGeometry3D* geometry = volume->get_geometry_child();
	AkRoom3D* room = volume->get_room_child();
	if (geometry && room)
	{
		room->set_associated_geometry(room->get_path_to(geometry));
	}
	else if (room)
	{
		room->set_associated_geometry(NodePath());
	}
}

} //namespace

void AkAcousticVolume3D::_notification(int p_what)
{
	bool is_editor = Engine::get_singleton()->is_editor_hint();

	if (p_what == NOTIFICATION_TRANSFORM_CHANGED && is_inside_tree())
	{
		emit_signal("_acoustic_source_changed");
	}

	if (p_what == NOTIFICATION_CHILD_ORDER_CHANGED)
	{
		refresh_associated_geometry(this);
#if defined(TOOLS_ENABLED)
		if (is_editor)
		{
			update_gizmos();

			for (int i = 0; i < get_child_count(); ++i)
			{
				if (auto* geometry = Object::cast_to<AkGeometry3D>(get_child(i)))
				{
					geometry->update_gizmos();
				}
			}
		}
#endif
	}

#if defined(TOOLS_ENABLED)
	switch (p_what)
	{
		case NOTIFICATION_ENTER_TREE:
		{
			if (is_editor)
			{
				Node* scene_root = get_tree()->get_edited_scene_root();
				Node* owner_node = scene_root ? scene_root : this;

				AkGeometry3D* geometry = get_geometry_child();
				AkRoom3D* room = get_room_child();
				String new_parent_name = get_name();

				if (!geometry)
				{
					geometry = memnew(AkGeometry3D);
					geometry->set_name(new_parent_name + "_AkGeometry");
					add_child(geometry);
					geometry->set_owner(owner_node);
				}

				if (!room)
				{
					room = memnew(AkRoom3D);
					room->set_name(new_parent_name + "_AkRoom");
					add_child(room);
					room->set_owner(owner_node);
				}

				if (geometry)
				{
					geometry->ensure_face_surfaces();
				}

				refresh_associated_geometry(this);
			}
			break;
		}
		case Node::NOTIFICATION_PATH_RENAMED:
		{
			if (is_editor)
			{
				String new_parent_name = get_name();

				if (AkGeometry3D* geometry = get_geometry_child())
				{
					geometry->set_name(new_parent_name + "_AkGeometry");
				}

				if (AkRoom3D* room = get_room_child())
				{
					room->set_name(new_parent_name + "_AkRoom");
				}

				refresh_associated_geometry(this);
			}
			break;
		}
	}
#endif
}

PackedStringArray AkAcousticVolume3D::_get_configuration_warnings() const
{
	PackedStringArray warnings;
	AkGeometry3D* geometry = get_geometry_child();
	AkRoom3D* room = get_room_child();

	if (!(box_size.x >= ACOUSTIC_VOLUME_MIN_BOX_SIZE && box_size.y >= ACOUSTIC_VOLUME_MIN_BOX_SIZE &&
				box_size.z >= ACOUSTIC_VOLUME_MIN_BOX_SIZE))
	{
		warnings.push_back("AkAcousticVolume3D box_size dimensions must be at least 0.001.");
	}

	if (!geometry)
	{
		warnings.push_back("AkAcousticVolume3D requires an AkGeometry3D child.");
	}

	if (!room)
	{
		warnings.push_back("AkAcousticVolume3D requires an AkRoom3D child.");
	}

	return warnings;
}

PackedStringArray AkAcousticVolume3D::get_face_names() const
{
	PackedStringArray names;
	names.push_back("+X");
	names.push_back("-X");
	names.push_back("+Y");
	names.push_back("-Y");
	names.push_back("+Z");
	names.push_back("-Z");
	return names;
}

std::array<AkAcousticVolumeFace, 6> AkAcousticVolume3D::get_faces() const
{
	std::array<AkAcousticVolumeFace, 6> faces{};
	Vector3 half_size = box_size * 0.5f;
	const float x = half_size.x;
	const float y = half_size.y;
	const float z = half_size.z;
	const Vector3 local_vertices[6][4] = {
		{ Vector3(x, -y, -z), Vector3(x, y, -z), Vector3(x, y, z), Vector3(x, -y, z) },
		{ Vector3(-x, -y, z), Vector3(-x, y, z), Vector3(-x, y, -z), Vector3(-x, -y, -z) },
		{ Vector3(-x, y, z), Vector3(x, y, z), Vector3(x, y, -z), Vector3(-x, y, -z) },
		{ Vector3(-x, -y, -z), Vector3(x, -y, -z), Vector3(x, -y, z), Vector3(-x, -y, z) },
		{ Vector3(-x, -y, z), Vector3(x, -y, z), Vector3(x, y, z), Vector3(-x, y, z) },
		{ Vector3(-x, -y, -z), Vector3(-x, y, -z), Vector3(x, y, -z), Vector3(x, -y, -z) },
	};
	const Vector3 local_normals[6] = { Vector3(1, 0, 0), Vector3(-1, 0, 0), Vector3(0, 1, 0), Vector3(0, -1, 0),
		Vector3(0, 0, 1), Vector3(0, 0, -1) };

	for (int face_index = 0; face_index < 6; ++face_index)
	{
		AkAcousticVolumeFace& face = faces[face_index];
		face.vertices.resize(4);
		face.normal = local_normals[face_index];

		for (int vertex_index = 0; vertex_index < 4; ++vertex_index)
		{
			Vector3 vertex = box_center + local_vertices[face_index][vertex_index];
			face.vertices[vertex_index] = vertex;
			face.center += vertex * 0.25f;
		}

		face.edges.resize(8);

		for (int edge_index = 0; edge_index < 4; ++edge_index)
		{
			face.edges[edge_index * 2] = face.vertices[edge_index];
			face.edges[edge_index * 2 + 1] = face.vertices[(edge_index + 1) % 4];
		}
	}

	return faces;
}
