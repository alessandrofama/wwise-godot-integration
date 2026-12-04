#include "ak_portal_3d_gizmo_plugin.h"
#include "ak_acoustics_draw_utils.h"
#include "scene/ak_portal_3d.h"
#include "scene/ak_room_3d.h"
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/editor_selection.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/label3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/text_line.hpp>
#include <godot_cpp/classes/theme_db.hpp>
#include <godot_cpp/classes/undo_redo.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/plane.hpp>

namespace
{
constexpr float LABEL_PIXEL_SIZE = 0.0025f;
constexpr int LABEL_FONT_SIZE = 32;
constexpr int LABEL_OUTLINE_SIZE = 4;
constexpr real_t MIN_PORTAL_RESIZE_SIZE = 0.1;

enum PortalCorner
{
	FRU,
	FRD,
	FLU,
	FLD,
	BRU,
	BRD,
	BLU,
	BLD,
	RU,
	RD,
	LU,
	LD
};
using PortalCorners = std::array<Vector3, 12>;
using PortalRing = std::array<PortalCorner, 4>;
constexpr PortalRing FRONT_RING{ FRU, FRD, FLD, FLU };
constexpr PortalRing BACK_RING{ BRU, BRD, BLD, BLU };
constexpr PortalRing MIDDLE_RING{ RU, RD, LD, LU };

Ref<StandardMaterial3D> make_portal_material(const Color& p_color)
{
	Ref<StandardMaterial3D> material;
	material.instantiate();

	material->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
	material->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
	material->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
	material->set_albedo(p_color);

	return material;
}

void add_portal_segment(PackedVector3Array& r_lines, const Vector3& p_start, const Vector3& p_end)
{
	r_lines.push_back(p_start);
	r_lines.push_back(p_end);
}

PackedVector3Array make_portal_half_outline(const PortalCorners& p_corners, const PortalRing& p_face)
{
	PackedVector3Array lines;

	for (int i = 0; i < 4; ++i)
	{
		add_portal_segment(lines, p_corners[p_face[i]], p_corners[p_face[(i + 1) % 4]]);
		add_portal_segment(lines, p_corners[p_face[i]], p_corners[MIDDLE_RING[i]]);
	}

	return lines;
}

Ref<ArrayMesh> make_portal_tunnel(const PortalCorners& p_corners, const PortalRing& p_face)
{
	PackedVector3Array vertices;

	for (int i = 0; i < 4; ++i)
	{
		const int next = (i + 1) % 4;
		const Vector3& a = p_corners[p_face[i]];
		const Vector3& b = p_corners[p_face[next]];
		const Vector3& c = p_corners[MIDDLE_RING[next]];
		const Vector3& d = p_corners[MIDDLE_RING[i]];
		vertices.push_back(a);
		vertices.push_back(b);
		vertices.push_back(c);
		vertices.push_back(a);
		vertices.push_back(c);
		vertices.push_back(d);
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

void AkPortal3DGizmoPlugin::update_portal_labels(AkPortal3D* p_portal, AkRoom3D* p_front_room, AkRoom3D* p_back_room)
{
	const uint64_t portal_id = p_portal->get_instance_id();
	const Transform3D world = p_portal->get_global_transform();
	const real_t determinant = world.basis.determinant();

	if (!world.is_finite() || determinant == 0)
	{
		hide_portal_labels(portal_id);
		return;
	}

	auto [entry, inserted] = portal_labels.try_emplace(portal_id);

	if (inserted)
	{
		p_portal->connect("tree_exiting",
				callable_mp(this, &AkPortal3DGizmoPlugin::remove_portal_labels).bind(portal_id),
				Object::CONNECT_ONE_SHOT);
		p_portal->connect(
				"visibility_changed", callable_mp(this, &AkPortal3DGizmoPlugin::hide_portal_labels).bind(portal_id));
	}

	const bool upside_down = world.basis.get_column(1).y < 0;
	const bool reflected = determinant < 0;
	const auto centers = p_portal->get_box_face_centers();
	const Vector3 up(0, p_portal->get_box_size().y * 0.5f, 0);
	const Vector3 anchors[] = { centers[5] + up, centers[4] - up };
	AkRoom3D* rooms[] = { p_front_room, p_back_room };
	const Ref<Font> font = ThemeDB::get_singleton()->get_fallback_font();

	for (int side = 0; side < 2; ++side)
	{
		const String name = rooms[side] ? rooms[side]->get_room_display_name() : String("Outdoors");
		real_t pixel_size = LABEL_PIXEL_SIZE;

		if (!name.is_empty())
		{
			Ref<TextLine> line;
			line.instantiate();
			line->add_string(name, font, LABEL_FONT_SIZE);
			const real_t pixels = line->get_line_width() + 2 * LABEL_OUTLINE_SIZE;
			pixel_size = Math::min(pixel_size, p_portal->get_box_size().x / pixels);
		}

		for (int facing = 0; facing < 2; ++facing)
		{
			ObjectID& label_id = entry->second[side * 2 + facing];
			auto* label = Object::cast_to<Label3D>(ObjectDB::get_instance(label_id));
			if (!label)
			{
				label = memnew(Label3D);
				label->set_draw_flag(Label3D::FLAG_DISABLE_DEPTH_TEST, true);
				label->set_draw_flag(Label3D::FLAG_DOUBLE_SIDED, false);
				label->set_font(font);
				label->set_font_size(LABEL_FONT_SIZE);
				label->set_outline_size(LABEL_OUTLINE_SIZE);
				p_portal->get_viewport()->add_child(label, false, Node::INTERNAL_MODE_BACK);
				label_id = ObjectID(label->get_instance_id());
			}

			const bool face_back = facing == 1;
			const real_t x = (face_back ^ upside_down ^ reflected) ? 1 : -1;
			const real_t y = upside_down ? -1 : 1;
			const real_t z = face_back ? 1 : -1;
			const Basis basis(Vector3(x, 0, 0), Vector3(0, y, 0), Vector3(0, 0, z));
			label->set_global_transform(Transform3D(world.basis * basis, world.xform(anchors[side])));
			label->set_vertical_alignment(
					(side == 0) ^ upside_down ? VERTICAL_ALIGNMENT_TOP : VERTICAL_ALIGNMENT_BOTTOM);
			label->set_text(name);
			label->set_pixel_size(pixel_size);
			label->set_visible(!name.is_empty());
		}
	}
}

AkPortal3DGizmoPlugin::AkPortal3DGizmoPlugin() { create_handle_material("portal_resize_handles"); }

AkPortal3DGizmoPlugin::~AkPortal3DGizmoPlugin()
{
	while (!portal_labels.empty())
	{
		remove_portal_labels(portal_labels.begin()->first);
	}
}

void AkPortal3DGizmoPlugin::remove_portal_labels(uint64_t p_portal_id)
{
	auto entry = portal_labels.find(p_portal_id);

	if (entry == portal_labels.end())
	{
		return;
	}

	for (const ObjectID& id : entry->second)
	{
		if (Label3D* label = Object::cast_to<Label3D>(ObjectDB::get_instance(id)))
		{
			label->hide();
			label->queue_free();
		}
	}

	if (auto* portal = Object::cast_to<AkPortal3D>(ObjectDB::get_instance(p_portal_id)))
	{
		portal->disconnect(
				"visibility_changed", callable_mp(this, &AkPortal3DGizmoPlugin::hide_portal_labels).bind(p_portal_id));
	}

	portal_labels.erase(entry);
}

void AkPortal3DGizmoPlugin::set_undo_redo_manager(EditorUndoRedoManager* p_undo_redo) { undo_redo = p_undo_redo; }

void AkPortal3DGizmoPlugin::hide_portal_labels(uint64_t p_portal_id)
{
	const auto entry = portal_labels.find(p_portal_id);

	if (entry == portal_labels.end())
	{
		return;
	}

	for (const ObjectID& id : entry->second)
	{
		if (auto* label = Object::cast_to<Label3D>(ObjectDB::get_instance(id)))
		{
			label->hide();
		}
	}
}

bool AkPortal3DGizmoPlugin::_has_gizmo(Node3D* p_node) const { return Object::cast_to<AkPortal3D>(p_node) != nullptr; }
String AkPortal3DGizmoPlugin::_get_gizmo_name() const { return "AkPortal3D"; }
int32_t AkPortal3DGizmoPlugin::_get_priority() const { return -1; }

void AkPortal3DGizmoPlugin::_redraw(const Ref<EditorNode3DGizmo>& p_gizmo)
{
	using namespace AkAcousticsDrawUtils;
	p_gizmo->clear();
	AkPortal3D* portal = Object::cast_to<AkPortal3D>(p_gizmo->get_node_3d());

	if (!portal)
	{
		return;
	}

	const bool valid = portal->is_portal_placement_valid();
	AkRoom3D* front_room = portal->get_front_room();
	AkRoom3D* back_room = portal->get_back_room();
	const Color accent = portal_connected_color();
	const Color outline = valid ? accent : portal_invalid_outline_color();
	const Color front_color = valid && !front_room ? portal_disconnected_color() : outline;
	const Color back_color = valid && !back_room ? portal_disconnected_color() : outline;
	const PortalCorners corners = portal->get_box_corners();
	const auto centers = portal->get_box_face_centers();
	const Vector3& front_center = centers[5];
	const Vector3& back_center = centers[4];

	PackedVector3Array front = make_portal_half_outline(corners, FRONT_RING);
	PackedVector3Array back = make_portal_half_outline(corners, BACK_RING);
	PackedVector3Array middle;

	for (int i = 0; i < 4; ++i)
	{
		add_portal_segment(middle, corners[MIDDLE_RING[i]], corners[MIDDLE_RING[(i + 1) % 4]]);
	}

	if (portal->get_initial_state() == AkUtils::PORTAL_STATE_CLOSED)
	{
		add_portal_segment(front, corners[FRU], corners[BRD]);
		add_portal_segment(back, corners[FLD], corners[BLU]);
	}

	PackedVector3Array connections;
	const Transform3D world = portal->get_global_transform();

	if (world.is_finite() && world.basis.determinant() != 0)
	{
		const Transform3D inverse = world.affine_inverse();

		if (front_room)
		{
			add_portal_segment(connections, front_center, inverse.xform(front_room->get_room_world_center()));
		}
		if (back_room)
		{
			add_portal_segment(connections, back_center, inverse.xform(back_room->get_room_world_center()));
		}
	}

	EditorInterface* editor = EditorInterface::get_singleton();
	EditorSelection* selection = editor ? editor->get_selection() : nullptr;
	const bool selected = selection && selection->get_selected_nodes().has(portal);

	if (selected)
	{
		add_portal_segment(middle, back_center, front_center);
	}

	const Ref<StandardMaterial3D> outline_material = make_portal_material(outline);
	p_gizmo->add_lines(front, front_color == outline ? outline_material : make_portal_material(front_color));
	p_gizmo->add_lines(back, back_color == outline ? outline_material : make_portal_material(back_color));
	p_gizmo->add_lines(middle, outline_material);

	if (!connections.is_empty())
	{
		p_gizmo->add_lines(connections, outline_material);
	}

	PackedVector3Array collision = front;
	collision.append_array(back);
	collision.append_array(middle);
	collision.append_array(connections);
	p_gizmo->add_collision_segments(collision);

	if (!selected)
	{
		hide_portal_labels(portal->get_instance_id());
		return;
	}

	Color front_fill = valid ? front_color : portal_invalid_fill_color();
	Color back_fill = valid ? back_color : portal_invalid_fill_color();
	front_fill.a = back_fill.a = PORTAL_FILL_ALPHA;

	p_gizmo->add_mesh(make_portal_tunnel(corners, FRONT_RING), make_portal_material(front_fill));
	p_gizmo->add_mesh(make_portal_tunnel(corners, BACK_RING), make_portal_material(back_fill));

	PackedVector3Array handles;
	PackedInt32Array ids;

	for (int i = 0; i < 6; ++i)
	{
		handles.push_back(centers[i]);
		ids.push_back(i);
	}

	p_gizmo->add_handles(handles, get_material("portal_resize_handles", p_gizmo), ids);

	update_portal_labels(portal, front_room, back_room);
}

String AkPortal3DGizmoPlugin::_get_handle_name(const Ref<EditorNode3DGizmo>&, int32_t p_id, bool) const
{
	static const char* names[] = { "Resize +X", "Resize -X", "Resize +Y", "Resize -Y", "Resize +Z", "Resize -Z" };
	return p_id >= 0 && p_id < 6 ? String(names[p_id]) : String();
}

Variant AkPortal3DGizmoPlugin::_get_handle_value(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t, bool) const
{
	Dictionary value;

	if (AkPortal3D* portal = Object::cast_to<AkPortal3D>(p_gizmo->get_node_3d()))
	{
		value["transform"] = portal->get_transform();
		value["size"] = portal->get_box_size();
		value["center"] = portal->get_box_center();
	}

	return value;
}

void AkPortal3DGizmoPlugin::_begin_handle_action(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_id, bool)
{
	AkPortal3D* portal = Object::cast_to<AkPortal3D>(p_gizmo->get_node_3d());

	drag = {};
	if (portal && p_id >= 0 && p_id < 6)
	{
		drag.portal_id = ObjectID(portal->get_instance_id());
		drag.handle_id = p_id;
		drag.size = portal->get_box_size();
		drag.center = portal->get_box_center();
		drag.transform = portal->get_transform();
		drag.world_transform = portal->get_global_transform();
		drag.plane_point = drag.world_transform.xform(portal->get_box_face_centers()[p_id]);
	}
}

void AkPortal3DGizmoPlugin::_set_handle(const Ref<EditorNode3DGizmo>& p_gizmo, int32_t p_id, bool p_secondary,
		Camera3D* p_camera, const Vector2& p_screen_pos)
{
	AkPortal3D* portal = Object::cast_to<AkPortal3D>(p_gizmo->get_node_3d());

	if (!portal || !p_camera || p_id < 0 || p_id >= 6)
	{
		return;
	}

	if (drag.portal_id != ObjectID(portal->get_instance_id()) || drag.handle_id != p_id)
	{
		_begin_handle_action(p_gizmo, p_id, p_secondary);
	}

	if (!drag.world_transform.is_finite() || drag.world_transform.basis.determinant() == 0)
	{
		return;
	}

	const Plane plane(p_camera->get_global_basis().get_column(2).normalized(), drag.plane_point);
	Vector3 intersection;
	if (!plane.intersects_ray(
				p_camera->project_ray_origin(p_screen_pos), p_camera->project_ray_normal(p_screen_pos), &intersection))
	{
		return;
	}

	const int axis = p_id / 2;
	const real_t point = drag.world_transform.affine_inverse().xform(intersection)[axis];

	if (!drag.has_pointer_start)
	{
		drag.pointer_start = point;
		drag.has_pointer_start = true;
		return;
	}

	const real_t sign = p_id % 2 == 0 ? 1 : -1;
	Vector3 size = drag.size;
	size[axis] = Math::max(MIN_PORTAL_RESIZE_SIZE, drag.size[axis] + sign * (point - drag.pointer_start));
	Vector3 shift = drag.center;
	shift[axis] += sign * (size[axis] - drag.size[axis]) * real_t(0.5);
	Transform3D transform = drag.transform;
	transform.set_origin(drag.transform.xform(shift));
	portal->set_box_state(transform, size, Vector3());
}

void AkPortal3DGizmoPlugin::_commit_handle(
		const Ref<EditorNode3DGizmo>& p_gizmo, int32_t, bool, const Variant& p_restore, bool p_cancel)
{
	drag = {};
	AkPortal3D* portal = Object::cast_to<AkPortal3D>(p_gizmo->get_node_3d());

	if (!portal || p_restore.get_type() != Variant::DICTIONARY)
	{
		return;
	}

	const Dictionary restore = p_restore;

	if (!restore.has("transform") || !restore.has("size") || !restore.has("center"))
	{
		return;
	}

	const Transform3D old_transform = restore["transform"];
	const Vector3 old_size = restore["size"];
	const Vector3 old_center = restore["center"];

	if (p_cancel)
	{
		portal->set_box_state(old_transform, old_size, old_center);
	}
	else if (undo_redo &&
			(!old_transform.is_equal_approx(portal->get_transform()) ||
					!old_size.is_equal_approx(portal->get_box_size()) ||
					!old_center.is_equal_approx(portal->get_box_center())))
	{
		undo_redo->create_action("Resize AkPortal3D", UndoRedo::MERGE_DISABLE, portal);
		undo_redo->add_do_method(
				portal, "set_box_state", portal->get_transform(), portal->get_box_size(), portal->get_box_center());
		undo_redo->add_undo_method(portal, "set_box_state", old_transform, old_size, old_center);
		undo_redo->commit_action(false);
	}
}
