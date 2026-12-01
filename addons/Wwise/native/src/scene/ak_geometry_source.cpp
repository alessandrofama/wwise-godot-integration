#include "ak_geometry_source.h"

#include "core/wwise_logger.h"
#include "scene/ak_acoustic_volume_3d.h"
#include <algorithm>
#include <array>
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/capsule_mesh.hpp>
#include <godot_cpp/classes/capsule_shape3d.hpp>
#include <godot_cpp/classes/collision_object3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/convex_polygon_shape3d.hpp>
#include <godot_cpp/classes/cylinder_mesh.hpp>
#include <godot_cpp/classes/cylinder_shape3d.hpp>
#include <godot_cpp/classes/geometry3d.hpp>
#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/primitive_mesh.hpp>
#include <godot_cpp/classes/shape3d.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/sphere_shape3d.hpp>
#include <godot_cpp/templates/hash_set.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <limits>
#include <map>
#include <utility>

namespace
{
bool vertex_indices_fit(int64_t p_vertex_offset, int64_t p_vertex_count)
{
	return p_vertex_offset >= 0 && p_vertex_count > 0 && p_vertex_offset <= std::numeric_limits<int32_t>::max() &&
			p_vertex_count - 1 <= std::numeric_limits<int32_t>::max() - p_vertex_offset;
}

String mesh_surface_name(const Ref<Mesh>& mesh, int surface_index)
{
	Ref<Material> material = mesh->surface_get_material(surface_index);
	if (material.is_valid() && !material->get_name().is_empty())
	{
		return material->get_name();
	}

	return String("Surface ") + itos(surface_index + 1);
}

Ref<Mesh> mesh_from_convex_points(const PackedVector3Array& p_points)
{
	PackedVector3Array points;
	HashSet<Vector3> seen;

	for (int64_t i = 0; i < p_points.size(); ++i)
	{
		const Vector3& point = p_points[i];
		if (!seen.has(point))
		{
			seen.insert(point);
			points.push_back(point);
		}
	}

	if (points.size() < 4)
	{
		return {};
	}

	const PackedInt32Array tetrahedra = Geometry3D::get_singleton()->tetrahedralize_delaunay(points);
	std::map<std::array<int32_t, 3>, std::array<int32_t, 3>> boundary;

	for (int64_t i = 0; i + 3 < tetrahedra.size(); i += 4)
	{
		const Vector3& origin = points[tetrahedra[i]];
		const Vector3 edge_a = points[tetrahedra[i + 1]] - origin;
		const Vector3 edge_b = points[tetrahedra[i + 2]] - origin;
		const Vector3 edge_c = points[tetrahedra[i + 3]] - origin;

		if (edge_a.cross(edge_b).dot(edge_c) == 0)
		{
			continue;
		}

		for (int face = 0; face < 4; ++face)
		{
			std::array<int32_t, 3> triangle{
				tetrahedra[i + (face + 1) % 4],
				tetrahedra[i + (face + 2) % 4],
				tetrahedra[i + (face + 3) % 4],
			};
			auto key = triangle;
			std::sort(key.begin(), key.end());

			if (boundary.erase(key) != 0)
			{
				continue;
			}

			const Vector3& a = points[triangle[0]];
			const Vector3 normal = (points[triangle[1]] - a).cross(points[triangle[2]] - a);

			if (normal.dot(points[tetrahedra[i + face]] - a) < 0)
			{
				std::swap(triangle[1], triangle[2]);
			}

			boundary.emplace(key, triangle);
		}
	}

	if (boundary.empty())
	{
		return {};
	}

	PackedInt32Array indices;

	for (const auto& entry : boundary)
	{
		for (int32_t index : entry.second)
		{
			indices.push_back(index);
		}
	}

	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = points;
	arrays[Mesh::ARRAY_INDEX] = indices;
	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);

	return mesh;
}

Ref<Mesh> mesh_from_collision_shape(const Ref<Shape3D>& shape)
{
	if (BoxShape3D* box = Object::cast_to<BoxShape3D>(shape.ptr()))
	{
		Ref<BoxMesh> mesh;
		mesh.instantiate();
		mesh->set_size(box->get_size());
		return mesh;
	}

	if (CylinderShape3D* cylinder = Object::cast_to<CylinderShape3D>(shape.ptr()))
	{
		Ref<CylinderMesh> mesh;
		mesh.instantiate();
		mesh->set_radial_segments(16);
		mesh->set_rings(1);
		mesh->set_bottom_radius(cylinder->get_radius());
		mesh->set_top_radius(cylinder->get_radius());
		mesh->set_height(cylinder->get_height());
		return mesh;
	}

	if (CapsuleShape3D* capsule = Object::cast_to<CapsuleShape3D>(shape.ptr()))
	{
		Ref<CapsuleMesh> mesh;
		mesh.instantiate();
		mesh->set_radial_segments(16);
		mesh->set_rings(8);
		mesh->set_radius(capsule->get_radius());
		mesh->set_height(capsule->get_height());
		return mesh;
	}

	if (SphereShape3D* sphere = Object::cast_to<SphereShape3D>(shape.ptr()))
	{
		Ref<SphereMesh> mesh;
		mesh.instantiate();
		mesh->set_radial_segments(16);
		mesh->set_rings(8);
		mesh->set_radius(sphere->get_radius());
		mesh->set_height(sphere->get_radius() * 2.0f);
		return mesh;
	}

	if (ConcavePolygonShape3D* concave = Object::cast_to<ConcavePolygonShape3D>(shape.ptr()))
	{
		PackedVector3Array faces = concave->get_faces();
		if (faces.is_empty() || faces.size() % 3 != 0)
		{
			return Ref<Mesh>();
		}

		Ref<ArrayMesh> mesh;
		mesh.instantiate();
		Array arrays;
		arrays.resize(Mesh::ArrayType::ARRAY_MAX);
		arrays[Mesh::ArrayType::ARRAY_VERTEX] = faces;
		mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
		return mesh;
	}

	if (ConvexPolygonShape3D* convex = Object::cast_to<ConvexPolygonShape3D>(shape.ptr()))
	{
		return mesh_from_convex_points(convex->get_points());
	}

	return Ref<Mesh>();
}

bool append_mesh_surface(const Ref<Mesh>& mesh, int surface_index, Mesh::PrimitiveType primitive_type,
		const Transform3D& transform, int group_index, AkGeometryFaceGroups& out)
{
	Array surface_arrays = mesh->surface_get_arrays(surface_index);
	if (surface_arrays.size() <= Mesh::ARRAY_VERTEX)
	{
		return false;
	}

	Variant vertex_array = surface_arrays[Mesh::ARRAY_VERTEX];
	if (vertex_array.get_type() != Variant::PACKED_VECTOR3_ARRAY)
	{
		return false;
	}

	PackedVector3Array vertices = vertex_array;
	if (vertices.is_empty())
	{
		return false;
	}

	PackedInt32Array indices;
	bool indexed = false;

	if (surface_arrays.size() > Mesh::ARRAY_INDEX)
	{
		Variant index_array = surface_arrays[Mesh::ARRAY_INDEX];

		if (index_array.get_type() == Variant::PACKED_INT32_ARRAY)
		{
			indices = index_array;
			indexed = !indices.is_empty();
		}
		else if (index_array.get_type() != Variant::NIL)
		{
			return false;
		}
	}

	int64_t element_count = indexed ? indices.size() : vertices.size();

	if (primitive_type == Mesh::PRIMITIVE_TRIANGLES && (element_count < 3 || element_count % 3 != 0))
	{
		return false;
	}

	if (primitive_type == Mesh::PRIMITIVE_TRIANGLE_STRIP && element_count < 3)
	{
		return false;
	}

	if (primitive_type != Mesh::PRIMITIVE_TRIANGLES && primitive_type != Mesh::PRIMITIVE_TRIANGLE_STRIP)
	{
		return false;
	}

	if (indexed)
	{
		for (int i = 0; i < indices.size(); ++i)
		{
			if (indices[i] < 0 || indices[i] >= vertices.size())
			{
				return false;
			}
		}
	}

	int64_t vertex_offset = out.vertices.size();

	if (!vertex_indices_fit(vertex_offset, vertices.size()))
	{
		return false;
	}

	for (int vertex_index = 0; vertex_index < vertices.size(); ++vertex_index)
	{
		out.vertices.push_back(transform.xform(vertices[vertex_index]));
	}

	int64_t triangle_count = primitive_type == Mesh::PRIMITIVE_TRIANGLES ? element_count / 3 : element_count - 2;
	const bool mirrored = transform.basis.determinant() < 0;

	for (int64_t triangle_index = 0; triangle_index < triangle_count; ++triangle_index)
	{
		int64_t element_index = primitive_type == Mesh::PRIMITIVE_TRIANGLES ? triangle_index * 3 : triangle_index;
		int64_t point0 = indexed ? indices[element_index] : element_index;
		int64_t point1 = indexed ? indices[element_index + 1] : element_index + 1;
		int64_t point2 = indexed ? indices[element_index + 2] : element_index + 2;

		if (mirrored != (primitive_type == Mesh::PRIMITIVE_TRIANGLE_STRIP && triangle_index % 2 != 0))
		{
			std::swap(point0, point1);
		}

		out.triangles.push_back(static_cast<int32_t>(point0 + vertex_offset));
		out.triangles.push_back(static_cast<int32_t>(point1 + vertex_offset));
		out.triangles.push_back(static_cast<int32_t>(point2 + vertex_offset));
		out.triangle_groups.push_back(group_index);
	}

	return true;
}

bool collect_volume_faces(AkAcousticVolume3D* volume, AkGeometryFaceGroups& out)
{
	out.names = volume->get_face_names();
	std::array<AkAcousticVolumeFace, 6> faces = volume->get_faces();

	for (int face_index = 0; face_index < static_cast<int>(faces.size()); ++face_index)
	{
		const PackedVector3Array& face_vertices = faces[face_index].vertices;
		int64_t vertex_offset = out.vertices.size();

		if (!vertex_indices_fit(vertex_offset, face_vertices.size()))
		{
			return false;
		}

		for (int vertex_index = 0; vertex_index < face_vertices.size(); ++vertex_index)
		{
			out.vertices.push_back(face_vertices[vertex_index]);
		}

		for (int vertex_index = 1; vertex_index + 1 < face_vertices.size(); ++vertex_index)
		{
			out.triangles.push_back(static_cast<int32_t>(vertex_offset));
			out.triangles.push_back(static_cast<int32_t>(vertex_offset + vertex_index));
			out.triangles.push_back(static_cast<int32_t>(vertex_offset + vertex_index + 1));
			out.triangle_groups.push_back(face_index);
		}
	}

	return out.valid();
}

bool collect_mesh_surfaces(MeshInstance3D* mesh_instance, AkGeometryFaceGroups& out, bool p_report_errors)
{
	Ref<Mesh> mesh = mesh_instance->get_mesh();

	if (mesh.is_null())
	{
		return false;
	}

	for (int surface_index = 0; surface_index < mesh->get_surface_count(); ++surface_index)
	{
		out.names.push_back(mesh_surface_name(mesh, surface_index));
	}

	Transform3D transform;

	for (int surface_index = 0; surface_index < mesh->get_surface_count(); ++surface_index)
	{
		Mesh::PrimitiveType primitive_type;

		if (ArrayMesh* array_mesh = Object::cast_to<ArrayMesh>(mesh.ptr()))
		{
			primitive_type = array_mesh->surface_get_primitive_type(surface_index);
		}
		else if (Object::cast_to<PrimitiveMesh>(mesh.ptr()))
		{
			primitive_type = Mesh::PRIMITIVE_TRIANGLES;
		}
		else
		{
			break;
		}

		if (primitive_type != Mesh::PRIMITIVE_TRIANGLES && primitive_type != Mesh::PRIMITIVE_TRIANGLE_STRIP)
		{
			continue;
		}

		if (!append_mesh_surface(mesh, surface_index, primitive_type, transform, surface_index, out))
		{
			if (p_report_errors &&
					(primitive_type == Mesh::PRIMITIVE_TRIANGLES || primitive_type == Mesh::PRIMITIVE_TRIANGLE_STRIP))
			{
				WwiseLogger::warning_format("AkGeometry3D could not read triangle surface %d from mesh '%s'.",
						surface_index, mesh->get_name());
			}
		}
	}

	if (!out.valid())
	{
		PackedVector3Array faces = mesh->get_faces();

		if (!faces.is_empty() && faces.size() % 3 == 0)
		{
			out.names.clear();
			out.names.push_back("Mesh");
			out.vertices = faces;
			out.triangles.resize(faces.size());
			out.triangle_groups.resize(faces.size() / 3);

			for (int i = 0; i < faces.size(); ++i)
			{
				out.triangles[i] = i;
			}

			out.triangle_groups.fill(0);
		}
	}

	if (!out.valid())
	{
		if (p_report_errors)
		{
			WwiseLogger::error_format(
					"MeshInstance3D '%s' has no usable triangle surfaces for AkGeometry3D.", mesh_instance->get_path());
		}

		return false;
	}

	return true;
}

void append_collision_shape(CollisionShape3D* collision_shape, const Transform3D& transform, AkGeometryFaceGroups& out,
		bool p_report_errors)
{
	const int group_index = out.names.size();
	String group_name = collision_shape->get_name();

	if (group_name.is_empty())
	{
		group_name = String("Collision Shape ") + itos(group_index + 1);
	}

	out.names.push_back(group_name);

	if (collision_shape->is_disabled())
	{
		return;
	}

	Ref<Shape3D> shape = collision_shape->get_shape();

	if (shape.is_valid())
	{
		Ref<Mesh> mesh = mesh_from_collision_shape(shape);
		const int64_t triangle_count_before = out.triangles.size();
		if (mesh.is_valid())
		{
			for (int surface_index = 0; surface_index < mesh->get_surface_count(); ++surface_index)
			{
				append_mesh_surface(mesh, surface_index, Mesh::PRIMITIVE_TRIANGLES, transform, group_index, out);
			}
		}

		if (p_report_errors && out.triangles.size() == triangle_count_before)
		{
			WwiseLogger::warning_format("AkGeometry3D could not read usable shape data from CollisionShape3D '%s'.",
					collision_shape->get_path());
		}
	}
	else if (p_report_errors)
	{
		WwiseLogger::warning_format(
				"AkGeometry3D found no shape resource on CollisionShape3D '%s'.", collision_shape->get_path());
	}
}

bool collect_collision_shapes(CollisionObject3D* collision_object, AkGeometryFaceGroups& out, bool p_report_errors)
{
	for (int i = 0; i < collision_object->get_child_count(); ++i)
	{
		if (auto* shape = Object::cast_to<CollisionShape3D>(collision_object->get_child(i)))
		{
			append_collision_shape(shape, shape->get_transform(), out, p_report_errors);
		}
	}

	return out.valid();
}

} //namespace

bool AkGeometryFaceGroups::valid() const
{
	if (vertices.is_empty() || triangles.is_empty() || triangles.size() % 3 != 0 ||
			triangle_groups.size() != triangles.size() / 3)
	{
		return false;
	}

	for (int i = 0; i < triangle_groups.size(); ++i)
	{
		if (triangle_groups[i] < 0 || triangle_groups[i] >= names.size())
		{
			return false;
		}
	}

	for (int i = 0; i < triangles.size(); ++i)
	{
		if (triangles[i] < 0 || triangles[i] >= vertices.size())
		{
			return false;
		}
	}

	return true;
}

PackedStringArray get_face_group_names(Node* parent)
{
	AkGeometryFaceGroups source;
	collect_face_groups(parent, source, false);
	return source.names;
}

bool collect_face_groups(Node* parent, AkGeometryFaceGroups& out, bool p_report_errors)
{
	out = AkGeometryFaceGroups();

	if (AkAcousticVolume3D* volume = Object::cast_to<AkAcousticVolume3D>(parent))
	{
		return collect_volume_faces(volume, out);
	}

	if (MeshInstance3D* mesh_instance = Object::cast_to<MeshInstance3D>(parent))
	{
		return collect_mesh_surfaces(mesh_instance, out, p_report_errors);
	}

	if (CollisionObject3D* collision_object = Object::cast_to<CollisionObject3D>(parent))
	{
		return collect_collision_shapes(collision_object, out, p_report_errors);
	}

	if (auto* shape = Object::cast_to<CollisionShape3D>(parent))
	{
		append_collision_shape(shape, Transform3D(), out, p_report_errors);
		return out.valid();
	}

	return false;
}

bool to_wwise_arrays(const AkGeometryFaceGroups& source, PackedVector3Array& out_vertices,
		PackedInt32Array& out_triangles, PackedInt32Array& out_triangle_groups)
{
	if (!source.valid())
	{
		out_vertices.clear();
		out_triangles.clear();
		out_triangle_groups.clear();
		return false;
	}

	out_vertices.resize(source.vertices.size());
	for (int vertex_index = 0; vertex_index < source.vertices.size(); ++vertex_index)
	{
		const Vector3& vertex = source.vertices[vertex_index];
		out_vertices[vertex_index] = Vector3(vertex.x, vertex.y, -vertex.z);
	}

	out_triangles.resize(source.triangles.size());
	for (int triangle_index = 0; triangle_index < source.triangles.size() / 3; ++triangle_index)
	{
		out_triangles[triangle_index * 3] = source.triangles[triangle_index * 3];
		out_triangles[triangle_index * 3 + 1] = source.triangles[triangle_index * 3 + 2];
		out_triangles[triangle_index * 3 + 2] = source.triangles[triangle_index * 3 + 1];
	}

	out_triangle_groups = source.triangle_groups;
	return true;
}
