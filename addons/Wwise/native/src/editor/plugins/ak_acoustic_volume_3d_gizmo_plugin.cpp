#include "ak_acoustic_volume_3d_gizmo_plugin.h"
#include "core/types/wwise_acoustic_surface.h"
#include "scene/ak_acoustic_volume_3d.h"
#include "scene/ak_geometry_3d.h"
#include <array>
#include <cmath>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_selection.hpp>
#include <godot_cpp/classes/label3d.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/undo_redo.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/plane.hpp>
#include <limits>

namespace
{
constexpr float ACOUSTIC_VOLUME_LABEL_PIXEL_SIZE = 0.0025f;
constexpr float ACOUSTIC_VOLUME_LABEL_WIDTH = 850.0f;

constexpr real_t MIN_BOX_SIZE = real_t(0.001);

Vector3 axis_vector(int p_axis)
{
	Vector3 axis;
	axis[p_axis] = 1.0;
	return axis;
}

Dictionary make_handle_value(AkAcousticVolume3D* p_volume)
{
	Dictionary value;
	if (p_volume)
	{
		value["box_size"] = p_volume->get_box_size();
		value["box_center"] = p_volume->get_box_center();
		value["volume_transform"] = p_volume->get_transform();
	}

	return value;
}

bool restore_handle_value(AkAcousticVolume3D* p_volume, const Variant& p_value)
{
	if (!p_volume || p_value.get_type() != Variant::DICTIONARY)
	{
		return false;
	}

	Dictionary value = p_value;
	if (!value.has("box_size") || !value.has("box_center") || !value.has("volume_transform"))
	{
		return false;
	}

	p_volume->set_box_state(value["volume_transform"], value["box_size"], value["box_center"]);
	return true;
}

bool is_node_selected(Node* p_node)
{
	EditorSelection* selection = EditorInterface::get_singleton()->get_selection();
	if (!selection)
	{
		return false;
	}

	TypedArray<Node> selected_nodes = selection->get_selected_nodes();
	for (int i = 0; i < selected_nodes.size(); ++i)
	{
		Object* selected_object = selected_nodes[i];
		Node* selected_node = Object::cast_to<Node>(selected_object);
		if (selected_node == p_node)
		{
			return true;
		}
	}

	return false;
}

AkGeometry3D* find_geometry(AkAcousticVolume3D* p_volume)
{
	return p_volume ? p_volume->get_geometry_child() : nullptr;
}

AkAcousticVolume3D* find_volume(Node3D* p_node)
{
	if (AkAcousticVolume3D* volume = Object::cast_to<AkAcousticVolume3D>(p_node))
	{
		return volume;
	}

	AkGeometry3D* geometry = Object::cast_to<AkGeometry3D>(p_node);
	return geometry ? AkAcousticVolume3DGizmoPlugin::get_geometry_volume(geometry) : nullptr;
}

Ref<WwiseAcousticSurface> surface_at(AkGeometry3D* p_geometry, int p_index)
{
	if (!p_geometry)
	{
		return Ref<WwiseAcousticSurface>();
	}

	Array surfaces = p_geometry->get_surfaces();
	if (p_index < 0 || p_index >= surfaces.size())
	{
		return Ref<WwiseAcousticSurface>();
	}

	return surfaces[p_index];
}

String face_label_text(const Ref<WwiseAcousticSurface>& p_surface, bool p_reflectors_enabled)
{
	String text = "";
	if (p_surface.is_valid() && p_surface->get_acoustic_texture().is_valid())
	{
		text = p_surface->get_acoustic_texture()->get_name();
	}

	if (text.is_empty())
	{
		text = "None";
	}

	if (p_reflectors_enabled && p_surface.is_valid())
	{
		text += "\n" + String::num(p_surface->get_transmission_loss(), 2);
	}

	return text;
}

void add_labels(AkAcousticVolume3D* p_volume, const std::array<AkAcousticVolumeFace, 6>& p_faces,
		AkGeometry3D* p_geometry, bool p_reflectors_enabled, bool p_selected)
{
	const Vector3 local_view_up(0, 1, 0);
	for (int face_index = 0; face_index < 6; ++face_index)
	{
		String label_name = "__AkAcousticVolumeFaceLabel" + String::num_int64(face_index);
		String back_label_name = label_name + "Back";
		Label3D* label = Object::cast_to<Label3D>(p_volume->get_node_or_null(NodePath(label_name)));
		Label3D* back_label = Object::cast_to<Label3D>(p_volume->get_node_or_null(NodePath(back_label_name)));
		auto create_label = [p_volume](const String& p_name) -> Label3D*
		{
			Label3D* new_label = memnew(Label3D);
			new_label->set_name(p_name);
			p_volume->add_child(new_label, false, Node::INTERNAL_MODE_BACK);
			new_label->set_owner(nullptr);
			new_label->set_billboard_mode(BaseMaterial3D::BILLBOARD_DISABLED);
			new_label->set_draw_flag(Label3D::FLAG_DOUBLE_SIDED, false);
			new_label->set_draw_flag(Label3D::FLAG_DISABLE_DEPTH_TEST, true);
			new_label->set_font_size(32);
			return new_label;
		};
		if (!label)
		{
			label = create_label(label_name);
		}

		if (!back_label)
		{
			back_label = create_label(back_label_name);
		}

		label->set_draw_flag(Label3D::FLAG_DOUBLE_SIDED, false);
		back_label->set_draw_flag(Label3D::FLAG_DOUBLE_SIDED, false);
		label->set_outline_size(0);
		back_label->set_outline_size(0);
		label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
		label->set_vertical_alignment(VERTICAL_ALIGNMENT_BOTTOM);
		back_label->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_LEFT);
		back_label->set_vertical_alignment(VERTICAL_ALIGNMENT_BOTTOM);
		label->set_visible(p_selected);
		back_label->set_visible(p_selected);
		if (!p_selected)
		{
			continue;
		}

		const AkAcousticVolumeFace& face = p_faces[face_index];
		Vector3 y_axis = local_view_up - face.normal * local_view_up.dot(face.normal);
		if (y_axis.length_squared() < 0.0001f)
		{
			y_axis = face.vertices[1] - face.vertices[0];
		}

		y_axis.normalize();
		Vector3 z_axis = face.normal.normalized();
		Vector3 x_axis = y_axis.cross(z_axis).normalized();
		y_axis = z_axis.cross(x_axis).normalized();
		float rightmost = -std::numeric_limits<float>::infinity();
		float lowest = std::numeric_limits<float>::infinity();
		for (int vertex = 0; vertex < face.vertices.size(); ++vertex)
		{
			Vector3 point = face.vertices[vertex];
			float horizontal_position = point.dot(x_axis);
			float vertical_position = point.dot(y_axis);
			rightmost = Math::max(rightmost, horizontal_position);
			lowest = Math::min(lowest, vertical_position);
		}

		Vector3 anchor = face.center + x_axis * (rightmost - face.center.dot(x_axis)) +
				y_axis * (lowest - face.center.dot(y_axis));
		Vector3 edge_a = face.vertices[1] - face.vertices[0];
		Vector3 edge_b = face.vertices[2] - face.vertices[1];
		float face_width = Math::max(std::fabs(edge_a.dot(x_axis)), std::fabs(edge_b.dot(x_axis)));
		float face_height = Math::max(std::fabs(edge_a.dot(y_axis)), std::fabs(edge_b.dot(y_axis)));
		String text = face_label_text(surface_at(p_geometry, face_index), p_reflectors_enabled);
		label->set_width(ACOUSTIC_VOLUME_LABEL_WIDTH);
		label->set_pixel_size(ACOUSTIC_VOLUME_LABEL_PIXEL_SIZE);
		label->set_text(text);
		back_label->set_width(ACOUSTIC_VOLUME_LABEL_WIDTH);
		back_label->set_pixel_size(ACOUSTIC_VOLUME_LABEL_PIXEL_SIZE);
		back_label->set_text(text);
		float horizontal_inset = Math::min(face_width * 0.1f, 0.12f);
		float vertical_inset = Math::min(face_height * 0.1f, 0.12f);
		Vector3 label_position = anchor - x_axis * horizontal_inset + y_axis * vertical_inset;
		label->set_transform(Transform3D(Basis(x_axis, y_axis, z_axis), label_position + z_axis * 0.002f));
		back_label->set_transform(Transform3D(Basis(-x_axis, y_axis, -z_axis), label_position - z_axis * 0.002f));
	}
}

PackedVector3Array make_box_outline(const Vector3& p_center, const Vector3& p_size, const Transform3D& p_transform)
{
	PackedVector3Array lines;
	Vector3 half_size = p_size * real_t(0.5);
	for (int corner = 0; corner < 8; ++corner)
	{
		Vector3 point(p_center.x + ((corner & 1) ? half_size.x : -half_size.x),
				p_center.y + ((corner & 2) ? half_size.y : -half_size.y),
				p_center.z + ((corner & 4) ? half_size.z : -half_size.z));
		for (int axis = 0; axis < 3; ++axis)
		{
			int bit = 1 << axis;
			if ((corner & bit) == 0)
			{
				Vector3 other = point;
				other[axis] += p_size[axis];
				lines.push_back(p_transform.xform(point));
				lines.push_back(p_transform.xform(other));
			}
		}
	}

	return lines;
}

Ref<ArrayMesh> make_box_face_mesh(const std::array<AkAcousticVolumeFace, 6>& p_faces, const Transform3D& p_transform)
{
	PackedVector3Array vertices;
	for (const AkAcousticVolumeFace& face : p_faces)
	{
		if (face.vertices.size() != 4)
		{
			return Ref<ArrayMesh>();
		}

		Vector3 v0 = p_transform.xform(face.vertices[0]);
		Vector3 v1 = p_transform.xform(face.vertices[1]);
		Vector3 v2 = p_transform.xform(face.vertices[2]);
		Vector3 v3 = p_transform.xform(face.vertices[3]);
		vertices.push_back(v0);
		vertices.push_back(v1);
		vertices.push_back(v2);
		vertices.push_back(v0);
		vertices.push_back(v2);
		vertices.push_back(v3);
	}

	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = vertices;
	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
	return mesh;
}

} //namespace

AkAcousticVolume3DGizmoPlugin::AkAcousticVolume3DGizmoPlugin()
{
	create_handle_material("volume_resize_handles");
	create_material("volume_outline", Color(0.45f, 0.75f, 1.0f));
	create_material("volume_fill", Color(0.3f, 0.65f, 0.95f, 0.28f));
}

void AkAcousticVolume3DGizmoPlugin::set_undo_redo_manager(EditorUndoRedoManager* p_undo_redo)
{
	undo_redo = p_undo_redo;
}

AkAcousticVolume3D* AkAcousticVolume3DGizmoPlugin::get_geometry_volume(AkGeometry3D* p_geometry)
{
	auto* volume = Object::cast_to<AkAcousticVolume3D>(p_geometry->get_parent());
	return volume && volume->get_geometry_child() == p_geometry ? volume : nullptr;
}

bool AkAcousticVolume3DGizmoPlugin::_has_gizmo(Node3D* p_node) const
{
	return Object::cast_to<AkAcousticVolume3D>(p_node) ||
			(Object::cast_to<AkGeometry3D>(p_node) && Object::cast_to<AkAcousticVolume3D>(p_node->get_parent()));
}

String AkAcousticVolume3DGizmoPlugin::_get_gizmo_name() const { return "AkAcousticVolume3D"; }

int32_t AkAcousticVolume3DGizmoPlugin::_get_priority() const { return -1; }

void AkAcousticVolume3DGizmoPlugin::_redraw(const Ref<EditorNode3DGizmo>& p_gizmo)
{
	p_gizmo->clear();
	Node3D* gizmo_node = p_gizmo->get_node_3d();
	AkAcousticVolume3D* volume = find_volume(gizmo_node);
	if (!volume)
	{
		return;
	}

	AkGeometry3D* geometry = find_geometry(volume);
	bool volume_selected = is_node_selected(volume);
	bool geometry_selected = geometry && is_node_selected(geometry);
	bool draw_box = gizmo_node == volume ? !geometry_selected : geometry_selected;
	if (!draw_box)
	{
		return;
	}

	std::array<AkAcousticVolumeFace, 6> faces = volume->get_faces();
	if (faces[0].vertices.size() != 4)
	{
		return;
	}

	Transform3D volume_to_gizmo = gizmo_node->get_global_transform().affine_inverse() * volume->get_global_transform();
	bool reflectors_enabled = geometry && geometry->get_use_for_reflections_and_diffraction();

	add_labels(volume, faces, geometry, reflectors_enabled, volume_selected || geometry_selected);

	PackedVector3Array outline = make_box_outline(volume->get_box_center(), volume->get_box_size(), volume_to_gizmo);
	p_gizmo->add_lines(outline, get_material("volume_outline", p_gizmo));
	p_gizmo->add_collision_segments(outline);
	Ref<ArrayMesh> face_mesh = make_box_face_mesh(faces, volume_to_gizmo);
	if (face_mesh.is_valid())
	{
		p_gizmo->add_mesh(face_mesh, get_material("volume_fill", p_gizmo));
	}

	PackedVector3Array handles;
	PackedInt32Array handle_ids;
	for (int handle_id = 0; handle_id < 6; ++handle_id)
	{
		handles.push_back(volume_to_gizmo.xform(faces[handle_id].center));
		handle_ids.push_back(handle_id);
	}

	p_gizmo->add_handles(handles, get_material("volume_resize_handles", p_gizmo), handle_ids);
}

String AkAcousticVolume3DGizmoPlugin::_get_handle_name(const Ref<EditorNode3DGizmo>&, int32_t p_handle_id, bool) const
{
	static const char* names[6] = { "Resize +X", "Resize -X", "Resize +Y", "Resize -Y", "Resize +Z", "Resize -Z" };
	if (p_handle_id < 0 || p_handle_id >= 6)
	{
		return String();
	}

	return String(names[p_handle_id]);
}

Variant AkAcousticVolume3DGizmoPlugin::_get_handle_value(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t, bool) const
{
	AkAcousticVolume3D* volume = find_volume(p_gizmo->get_node_3d());
	return make_handle_value(volume);
}

void AkAcousticVolume3DGizmoPlugin::_begin_handle_action(
		const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_handle_id, bool)
{
	if (p_handle_id < 0 || p_handle_id >= 6)
	{
		return;
	}

	AkAcousticVolume3D* volume = find_volume(p_gizmo->get_node_3d());
	if (!volume)
	{
		return;
	}

	int axis = p_handle_id / 2;
	real_t sign = p_handle_id % 2 == 0 ? real_t(1.0) : real_t(-1.0);
	Vector3 size = volume->get_box_size();
	HandleDragState state;
	state.handle_id = p_handle_id;
	state.initial_size = size;
	state.initial_center = volume->get_box_center();
	state.initial_volume_transform = volume->get_transform();
	state.initial_volume_global_transform = volume->get_global_transform();
	state.plane_point_global = volume->get_global_transform().xform(
			state.initial_center + axis_vector(axis) * (sign * size[axis] * real_t(0.5)));
	active_handle_drags[volume->get_instance_id()] = state;
}

void AkAcousticVolume3DGizmoPlugin::_set_handle(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_handle_id,
		bool p_secondary, Camera3D* p_camera, const Vector2& p_screen_pos)
{
	if (p_handle_id < 0 || p_handle_id >= 6 || !p_camera)
	{
		return;
	}

	AkAcousticVolume3D* volume = find_volume(p_gizmo->get_node_3d());
	if (!volume)
	{
		return;
	}

	uint64_t volume_id = volume->get_instance_id();
	auto drag = active_handle_drags.find(volume_id);
	if (drag == active_handle_drags.end() || drag->second.handle_id != p_handle_id)
	{
		_begin_handle_action(p_gizmo, p_handle_id, p_secondary);
		drag = active_handle_drags.find(volume_id);
		if (drag == active_handle_drags.end())
		{
			return;
		}
	}

	HandleDragState& state = drag->second;

	Vector3 ray_origin = p_camera->project_ray_origin(p_screen_pos);
	Vector3 ray_direction = p_camera->project_ray_normal(p_screen_pos);
	Vector3 camera_normal = p_camera->get_global_transform().get_basis().get_column(2).normalized();
	Plane drag_plane(camera_normal, state.plane_point_global);
	Vector3 world_point;
	if (!drag_plane.intersects_ray(ray_origin, ray_direction, &world_point))
	{
		return;
	}

	Vector3 volume_local_point = state.initial_volume_global_transform.affine_inverse().xform(world_point);
	int axis = p_handle_id / 2;
	real_t sign = p_handle_id % 2 == 0 ? real_t(1.0) : real_t(-1.0);
	real_t pointer_axis = volume_local_point[axis];
	if (!state.has_pointer_start)
	{
		state.pointer_start_axis = pointer_axis;
		state.has_pointer_start = true;
		return;
	}

	Vector3 new_size = state.initial_size;
	real_t old_axis_size = state.initial_size[axis];
	real_t new_axis_size = Math::max(MIN_BOX_SIZE, old_axis_size + sign * (pointer_axis - state.pointer_start_axis));
	new_size[axis] = new_axis_size;
	Vector3 local_origin_shift =
			state.initial_center + axis_vector(axis) * (sign * (new_axis_size - old_axis_size) * real_t(0.5));
	Transform3D new_volume_transform = state.initial_volume_transform;
	new_volume_transform.set_origin(state.initial_volume_transform.xform(local_origin_shift));
	volume->set_box_state(new_volume_transform, new_size, Vector3());

	if (AkGeometry3D* geometry = find_geometry(volume))
	{
		geometry->update_gizmos();
	}
}

void AkAcousticVolume3DGizmoPlugin::_commit_handle(
		const Ref<EditorNode3DGizmo>& p_gizmo, int32_t, bool, const Variant& p_restore, bool p_cancel)
{
	AkAcousticVolume3D* volume = find_volume(p_gizmo->get_node_3d());
	if (!volume)
	{
		return;
	}

	if (p_cancel)
	{
		restore_handle_value(volume, p_restore);
	}
	else if (undo_redo && p_restore.get_type() == Variant::DICTIONARY)
	{
		Dictionary restore = p_restore;
		if (restore.has("box_size") && restore.has("box_center") && restore.has("volume_transform"))
		{
			Vector3 old_size = restore["box_size"];
			Vector3 old_center = restore["box_center"];
			Transform3D old_volume_transform = restore["volume_transform"];
			Vector3 new_size = volume->get_box_size();
			Vector3 new_center = volume->get_box_center();
			Transform3D new_volume_transform = volume->get_transform();
			if (!old_size.is_equal_approx(new_size) || !old_center.is_equal_approx(new_center) ||
					!old_volume_transform.is_equal_approx(new_volume_transform))
			{
				undo_redo->create_action("Resize Acoustic Volume", UndoRedo::MERGE_DISABLE, volume);
				undo_redo->add_do_method(volume, "set_box_state", new_volume_transform, new_size, new_center);
				undo_redo->add_undo_method(volume, "set_box_state", old_volume_transform, old_size, old_center);
				if (AkGeometry3D* geometry = find_geometry(volume))
				{
					undo_redo->add_do_method(geometry, "update_gizmos");
					undo_redo->add_undo_method(geometry, "update_gizmos");
				}

				undo_redo->commit_action();
			}
		}
	}

	active_handle_drags.erase(volume->get_instance_id());
	volume->update_gizmos();

	if (AkGeometry3D* geometry = find_geometry(volume))
	{
		geometry->update_gizmos();
	}

	volume->update_configuration_warnings();
}
