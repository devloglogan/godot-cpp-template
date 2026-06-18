#include "voxel_mesh.h"

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/mutex.hpp>
#include <godot_cpp/classes/surface_tool.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>

#include <stdio.h>

#define OGT_VOXEL_MESHIFY_IMPLEMENTATION
#include "includes/ogt_voxel_meshify.h"

void VoxelMesh::_init_elements_material() {
	static bool elements_initialized = false;
	static Ref<Shader> elements_shader;
	static Mutex *elements_shader_mutex = memnew(Mutex);

	// Initialize a static copy of the shader as it will be shared by all instances.
	if (!elements_initialized) {
		elements_shader_mutex->lock();
		elements_shader.instantiate();

		elements_shader->set_code(R"(
shader_type spatial;
render_mode cull_disabled, skip_vertex_transform;

uniform sampler2D data_texture : hint_default_black;
uniform sampler2D palette_texture : hint_default_black;
uniform sampler2D color_texture : hint_default_black;
uniform uint image_width;

varying float metallic;
varying float roughness;
varying float emission;
varying float type; // TODO make this a flat int once ALPHA 15 is released

void vertex() {
	uint VID = uint(VERTEX_ID);
	uint inst = (VID >> uint(3));

	uint local = VID % uint(8);
	if ( local ==uint(7) || local == uint(7) || local == uint(7)) {
		VID = uint(0);
	}
	vec2 data = texelFetch(data_texture, ivec2(int(inst % image_width), int(inst / image_width)), 0).rg;
	uvec2 datau = floatBitsToUint(data);

	uint u_x = datau.x & uint(2047); // 11 bits
	uint u_y = (datau.x & uint(2095104)) >> uint(11); // 10 bits
	uint u_z = (datau.x & (uint(2047) << uint(21))) >> uint(21); // 11 bits
	vec3 local_position = vec3(float(u_x), float(u_y), float(u_z));
	vec3 world_position = (MODEL_MATRIX * vec4(local_position, 1.0)).xyz;
	vec3 local_camera_pos = INV_VIEW_MATRIX[3].xyz - world_position;

	COLOR = texelFetch(color_texture, ivec2(int(datau.y), 0), 0);
	if (!OUTPUT_IS_SRGB) {
		COLOR.rgb = mix(pow((COLOR.rgb + vec3(0.055)) * (1.0 / (1.0 + 0.055)), vec3(2.4)), COLOR.rgb * (1.0 / 12.92), lessThan(COLOR.rgb, vec3(0.04045)));
	}

	vec4 palette = texelFetch(palette_texture, ivec2(int(datau.y), 0), 0);
	roughness = palette.x;
	metallic = palette.y;
	emission = palette.z * 16.0;
	type = palette.w * 16.0;

	//Optimization from https://twitter.com/andrei_drexler/status/1322637191399571456?s=20&t=NcsXrDZMU27dDhlr1O3UuQ
	VID ^= 7u;
	uvec3 xyz = uvec3(VID, VID >> 2u, VID >> 1u) & uvec3(1);
	xyz ^= floatBitsToUint(local_camera_pos) >> uvec3(31);

	/*
	// Original from https://twitter.com/SebAaltonen/status/1322594445548802050
	uvec3 xyz = uvec3(VID & uint(0x1), (VID & uint(0x2)) >> 1u, (VID & uint(0x4)) >> 2u);
	if (local_camera_pos.x > 0.0) {
	xyz.x = 1u - xyz.x;
	}
	if (local_camera_pos.y > 0.0) {
		xyz.y = 1u - xyz.y;
	}
	if (local_camera_pos.z > 0.0) {
	xyz.z = 1u - xyz.z;
	}
	*/

	VERTEX = (VIEW_MATRIX * vec4(vec3(xyz) + world_position, 1.0)).xyz;
}

void fragment() {
	ALBEDO = COLOR.rgb;
	METALLIC = metallic;
	ROUGHNESS = roughness;
	EMISSION = emission * COLOR.rgb;
	NORMAL = normalize(cross(dFdy(VERTEX), dFdx(VERTEX)));
})");

		elements_initialized = true;
		elements_shader_mutex->unlock();
	}


	if (!elements_shader_set) {
		material->set_shader(elements_shader);
		elements_shader_set = true;
		optimized_shader_set = false;
	}
}

void VoxelMesh::_init_optimized_material() {
	static bool optimized_initialized = false;
	static Ref<Shader> optimized_shader;
	static Mutex *optimized_shader_mutex = memnew(Mutex);

	// Initialize a static copy of the shader as it will be shared by all instances.
	optimized_shader_mutex->lock();
	if (!optimized_initialized) {

		optimized_shader.instantiate();

		optimized_shader->set_code(R"(
shader_type spatial;

uniform sampler2D palette_texture : hint_default_black;

varying vec4 RME;

void vertex() {
	if (!OUTPUT_IS_SRGB) {
		COLOR.rgb = mix(pow((COLOR.rgb + vec3(0.055)) * (1.0 / (1.0 + 0.055)), vec3(2.4)), COLOR.rgb * (1.0 / 12.92), lessThan(COLOR.rgb, vec3(0.04045)));
	}

	RME = textureLod(palette_texture, UV, 0);
	RME.z *= 16.0;
	RME.w *= 16.0;
}

void fragment() {
	ALBEDO = COLOR.rgb;
	METALLIC = RME.y;
	ROUGHNESS = RME.x;
	if (RME.w > 0.5 && RME.w < 1.5) {
		// MATERIAL_LIGHT
		EMISSION = RME.z * ALBEDO;
	}
})");

		optimized_initialized = true;
	}
	optimized_shader_mutex->unlock();

	if (!optimized_shader_set) {
		material->set_shader(optimized_shader);
		optimized_shader_set = true;
		elements_shader_set = false;
	}
}

void VoxelMesh::_queue_update_mesh() {
	if (!mesh_dirty) {
		mesh_dirty = true;
		call_deferred("_update_mesh");
	}
}

// Called deferred every time VoxelData changes
void VoxelMesh::_update_mesh() {
	if (!mesh_dirty) {
		return;
	}

	if (!use_fast_mesh) {
		_set_optimized_mesh(_optimize_mesh());
		return;
	}

	// If there is a pending optimization, wait for it before continuing
	if (optimize_task_id > 0 && !WorkerThreadPool::get_singleton()->is_task_completed(optimize_task_id)) {
		WorkerThreadPool::get_singleton()->wait_for_task_completion(optimize_task_id);
	}

	// Initialize one copy of the shader on first call, on subsequent calls just set the shader
	_init_elements_material();

	mesh_dirty = false;
	// Clear everything.
	clear_surfaces();
	clear_blend_shapes();

	if (!voxel_data.is_valid()) {
		return;
	}

	// Copy the palette that was stored and generate the palette texture
	set_palette(voxel_data->get_palette());

	for (int layer = 0; layer < voxel_data->get_layer_count(); layer++) {
		const std::map<Vector3i, int> &map = *voxel_data->get_voxel_map(layer);
		if (map.empty()) {
			continue;
		}

		int image_width = (map.size() / 4096) + 1;

		// Fill a 3D array with voxel data so we can cull voxels that are never visible.
		Vector3i mesh_AABB_size = voxel_data->get_size() + Vector3i(1, 1, 1);
		size_t size = mesh_AABB_size.x * mesh_AABB_size.y * mesh_AABB_size.z * sizeof(uint8_t);
		uint8_t* voxels = (uint8_t*) std::malloc(size);
		memset(voxels, 0, size);
		for (std::map<Vector3i, int>::const_iterator it = map.begin(); it != map.end(); it++){
			Vector3i pos = it->first;
			uint32_t index = pos.x + (pos.y * mesh_AABB_size.x) + (pos.z * mesh_AABB_size.x * mesh_AABB_size.y);
			voxels[index] = it->second + 1;
		}

		// Data for image.
		int index = 0;
		PackedByteArray data;
		data.resize(2 * 4 * image_width * 4096);
		uint8_t *dataw = data.ptrw();

		const int32_t k_stride_x = 1;
		const int32_t k_stride_y = mesh_AABB_size.x;
		const int32_t k_stride_z = mesh_AABB_size.x * mesh_AABB_size.y;
		const int32_t k_max_x = mesh_AABB_size.x - 1;
		const int32_t k_max_y = mesh_AABB_size.y - 1;
		const int32_t k_max_z = mesh_AABB_size.z - 1;

		const uint8_t* current_voxel = voxels;

		// Run through all the voxels and cull those that will not be visible (e.g. if surrounded on all 6 sides)
		for (uint32_t k = 0; k < mesh_AABB_size.z; k++) {
			for (uint32_t j = 0; j < mesh_AABB_size.y; j++) {
				for (uint32_t i = 0; i < mesh_AABB_size.x; i++, current_voxel++) {
					// current voxel slot is empty? skip it.
					if (current_voxel[0] == 0) {continue;}

					// determine which faces we need to generate
					uint32_t neg_x = ((i == 0)       || (current_voxel[-k_stride_x] == 0));
					uint32_t pos_x = ((i == k_max_x) || (current_voxel[ k_stride_x] == 0));
					uint32_t neg_y = ((j == 0)       || (current_voxel[-k_stride_y] == 0));
					uint32_t pos_y = ((j == k_max_y) || (current_voxel[ k_stride_y] == 0));
					uint32_t neg_z = ((k == 0)       || (current_voxel[-k_stride_z] == 0));
					uint32_t pos_z = ((k == k_max_z) || (current_voxel[ k_stride_z] == 0));

					// count the number of faces. skip if zero.
					const uint32_t exposed_face = (neg_x + pos_x + neg_y + pos_y + neg_z + pos_z);
					if (!exposed_face) {
						continue;
					}

					uint32_t pos = i | (j << 11) | (k << 21);
					memcpy(&dataw[index * 8], &pos, sizeof(uint32_t));
					uint8_t palette_index = current_voxel[0] - 1;
					memcpy(&dataw[index * 8 + 4], &palette_index, sizeof(uint8_t));
					index++;
				}
			}
		}

		// Only create a new texture if it needs to be larger or smaller than the old one, otherwise just update data.
		Ref<Image> element_data_image = Image::create_from_data(image_width, 4096, false, Image::FORMAT_RGF, data);
		if (element_data_texture->get_width() != image_width) {
			element_data_texture = ImageTexture::create_from_image(element_data_image);
		} else {
			element_data_texture->update(element_data_image);
		}

		material->set_shader_parameter("data_texture", element_data_texture);
		material->set_shader_parameter("image_width", image_width);
		material->set_shader_parameter("color_texture", color_texture);
		material->set_shader_parameter("palette_texture", palette_texture);

		// Store one global index array on CPU so we don't have to regenerate this with each change.
		// Grows larger but never shrinks, this can be a hog on Memory once you have a mesh with millions of voxels,
		// So best to only store the single copy
		static uint64_t max_voxel_indices = 0;
		static PackedInt32Array static_indices;
		static Mutex *index_array_mutex = memnew(Mutex);

		index_array_mutex->lock();
		if (index > max_voxel_indices) {

			// Create instance buffer
			// Index Buffer from Seb Aaltonen: https://twitter.com/SebAaltonen/status/1322819025047605248/photo/2

			const uint32_t num_cube_indices = 3 * 2 * 3; //3 faces, 2 tris per face, 3 verts per tri
			const uint32_t num_cube_vertices = 8;
			const uint32_t cube_indices[num_cube_indices] = {
				0, 3, 2, 3, 0, 1,
				5, 1, 0, 5, 0, 4,
				0, 4, 6, 0, 6, 2,
			};

			const uint32_t total_cube_indices = index * num_cube_indices;
			static_indices.resize(total_cube_indices);
			for (uint32_t i = 0; i < total_cube_indices; i++) {
				uint32_t cube = i / num_cube_indices;
				uint32_t cube_local = i % num_cube_indices;
				static_indices[i] = int32_t(cube_indices[cube_local] + cube * num_cube_vertices);
			}
			max_voxel_indices = index;
		}
		index_array_mutex->unlock();

		// Just take the indices you need for this mesh.
		PackedInt32Array indices = static_indices.slice(0, index * 18);
		Array arrays;
		arrays.resize(Mesh::ARRAY_MAX);
		arrays[Mesh::ARRAY_INDEX] = indices;

		// Filling the index array and setting the new surface is the slowest part of this function (for a medium complexity object it can be over 75% of the time)
		// It can be reduced to a trivial amount if we expose the ability to:
		//    1) do partial updates of the index buffer and/or
		//    2) allow specifying how many triangles to draw
		// For now, the elements (quick) update is not a massive bottleneck, so we can look into this later
		add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays, Array(), Dictionary(), 1<<28);

		surface_set_material(get_surface_count() - 1, material);
		set_custom_aabb(AABB(Vector3(0.0, 0.0, 0.0), voxel_data->get_size()));

		std::free(voxels);
	}

	optimize_task_id =  WorkerThreadPool::get_singleton()->add_task(Callable(this, "_optimize_mesh_threaded"));
}

// Called from a thread so the expensive work can be done in the background
void VoxelMesh::_optimize_mesh_threaded() {
	Array per_layer_arrays = _optimize_mesh();
	call_deferred("_set_optimized_mesh", per_layer_arrays);
}

Array VoxelMesh::_optimize_mesh() {

	if (!voxel_data.is_valid()) {
		return Array();
	}

	Array per_layer_arrays;
	for (int layer = 0; layer < voxel_data->get_layer_count(); layer++) {
		const std::map<Vector3i, int> &map = *voxel_data->get_voxel_map(layer);
		if (map.empty()) {
			continue;
		}

		ERR_FAIL_COND_V_MSG(voxel_data->get_palette().is_null(), Array(), "All VoxelData's must have a palette assigned to generate an optimized mesh.");
		ERR_FAIL_COND_V_MSG(voxel_data->get_palette()->get_size() > 255, Array(), "Cannot generate a mesh for a voxel model with a palette size > 256");

		// Create the palette
		ogt_mesh_rgba color_palette[256];
		for (int i = 0; i < voxel_data->get_palette()->get_size(); i++) {
			int shifted_index = i + 1;
			Color color = voxel_data->get_palette()->get_color(i);
			color_palette[shifted_index].r = uint8_t(color.r * 255.0);
			color_palette[shifted_index].g = uint8_t(color.g * 255.0);
			color_palette[shifted_index].b = uint8_t(color.b * 255.0);
			color_palette[shifted_index].a = uint8_t(color.a * 255.0);
		}

		// Voxels array.
		Vector3i size_for_ogt = voxel_data->get_size() + Vector3i(1, 1, 1);
		size_for_ogt = Vector3i(size_for_ogt.z, size_for_ogt.x, size_for_ogt.y); // Z -> X, X -> Y, Y -> Z (Godot to MagicaVoxel)
		size_t size = size_for_ogt.x * size_for_ogt.y * size_for_ogt.z * sizeof(uint8_t);
		uint8_t* voxels = (uint8_t*) std::malloc(size);
		memset(voxels, 0, size);

		for (std::map<Vector3i, int>::const_iterator it = map.begin(); it != map.end(); it++){
			Vector3i pos = it->first;
			uint32_t index = pos.z + (pos.x * size_for_ogt.x) + (pos.y * size_for_ogt.x * size_for_ogt.y); // Z -> X, X -> Y, Y -> Z (Godot to MagicaVoxel)
			voxels[index] = it->second + 1;
		}

		ogt_voxel_meshify_context ctx = {nullptr, nullptr, nullptr}; // Default context if fine.
		ogt_mesh* generated_mesh = ogt_mesh_from_paletted_voxels_polygon(&ctx, voxels, size_for_ogt.x, size_for_ogt.y, size_for_ogt.z, color_palette);
		if (generated_mesh->vertex_count == 0) {
			return Array();
		}

		// Transform into arrays.
		SurfaceTool *st = memnew(SurfaceTool());
		st->begin(Mesh::PRIMITIVE_TRIANGLES);
		for (int index_index = generated_mesh->index_count-1; index_index >= 0; index_index--)  {
			st->add_index(generated_mesh->indices[index_index]);
		}

		PackedInt32Array bones;
		bones.append(layer);
		PackedFloat32Array weight;
		weight.append(1.0);

		for (int vertex_index = 0; vertex_index<generated_mesh->vertex_count; vertex_index++)  {
			const ogt_mesh_vertex &mesh_vertex = generated_mesh->vertices[vertex_index];
			Color color = Color(double(mesh_vertex.color.r) / 255.0, double(mesh_vertex.color.g) / 255.0, double(mesh_vertex.color.b) / 255.0, double(mesh_vertex.color.a) / 255.0);
			st->set_uv(Vector2((double(mesh_vertex.palette_index)-0.5) / 256.0, 0.5)); // Subtract 1.0 to convert from MagicaVoxel index to our index and add 0.5 to center
			st->set_normal(Vector3(mesh_vertex.normal.y, mesh_vertex.normal.z, mesh_vertex.normal.x)); // Y -> X, Z -> Y and X -> Z (MagicaVoxel to Godot)
			st->set_color(color);
			st->set_bones(bones);
			st->set_weights(weight);
			st->add_vertex((Vector3(mesh_vertex.pos.y, mesh_vertex.pos.z, mesh_vertex.pos.x) - voxel_data->get_pivot()) * voxel_data->get_scale()); // Y -> X, Z -> Y and X -> Z (MagicaVoxel to Godot)
		}

		// Get Arrays for creating mesh
		per_layer_arrays.push_back(st->commit_to_arrays());
		memdelete(st);

		// Free
		std::free(voxels);
	}

	// Defer call to setting new surface
	return per_layer_arrays;
}

// Called defered so we don't have threading issues
void VoxelMesh::_set_optimized_mesh(Array p_arrays) {

	clear_surfaces();
	for (int i = 0; i < p_arrays.size(); i++) {
		add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, p_arrays[i]);
		surface_set_material(get_surface_count() - 1, material);
	}
	_init_optimized_material();
}

void VoxelMesh::set_voxel_data(Ref<VoxelData> p_voxel_data) {
	if (voxel_data.is_valid()) {
		voxel_data->disconnect("changed", Callable(this, "_queue_update_mesh"));
	}
    voxel_data = p_voxel_data;

	if (voxel_data.is_valid()) {
		voxel_data->connect("changed", Callable(this, "_queue_update_mesh"));
		_queue_update_mesh();
	}
}

Ref<VoxelData> VoxelMesh::get_voxel_data() const {
    return voxel_data;
}

void VoxelMesh::_queue_update_palette() {
	if (!palette_dirty) {
		palette_dirty = true;
		call_deferred("_update_palette");
	}
}

void VoxelMesh::_update_palette() {
	if (!palette_dirty || palette.is_null()) {
		return;
	}
	Ref<Image> temp_image = Image::create(palette->get_size(), 1, false, Image::FORMAT_RGBA8);
	Ref<Image> temp_image2 = Image::create(palette->get_size(), 1, false, Image::FORMAT_RGBA8);

	// Could optimize with create_from_data, but probably unnecessary.
	for (int p = 0; p < palette->get_size(); p++) {
		Color color = palette->get_color(p);
		temp_image->set_pixel(p, 0, color);

		float roughness = palette->get_roughness(p);
		float metallic = palette->get_metalness(p);
		float intensity = palette->get_intensity(p) / 16.0;
		float type = float(int(palette->get_type(p)))/16.0;
		temp_image2->set_pixel(p, 0, Color(roughness, metallic, intensity, type));
	}

	color_texture = ImageTexture::create_from_image(temp_image);
	palette_texture = ImageTexture::create_from_image(temp_image2);
	palette_dirty = false;

	if (optimized_shader_set) {
		material->set_shader_parameter("palette_texture", palette_texture);
	} else if (elements_shader_set) {
		material->set_shader_parameter("color_texture", color_texture);
		material->set_shader_parameter("palette_texture", palette_texture);
	}
}

void VoxelMesh::set_palette(const Ref<VoxelPalette> &p_palette) {
	if (palette.is_valid()) {
		palette->disconnect("changed", Callable(this, "_queue_update_palette"));
	}

	palette = p_palette;

	if (palette.is_valid()) {
		palette->connect("changed", Callable(this, "_queue_update_palette"));
		_queue_update_palette();
	}

}

Ref<VoxelPalette> VoxelMesh::get_palette() const {

	return palette;
}

void VoxelMesh::set_use_fast_mesh(bool p_use_fast_mesh) {
	use_fast_mesh = p_use_fast_mesh;
}

bool VoxelMesh::is_using_fast_mesh() const {
	return use_fast_mesh;
}

void VoxelMesh::_bind_methods() {
	ClassDB::bind_method(D_METHOD("_queue_update_mesh"), &VoxelMesh::_queue_update_mesh);
	ClassDB::bind_method(D_METHOD("_update_mesh"), &VoxelMesh::_update_mesh);
	ClassDB::bind_method(D_METHOD("_optimize_mesh_threaded"), &VoxelMesh::_optimize_mesh_threaded);
	ClassDB::bind_method(D_METHOD("_set_optimized_mesh", "arrays"), &VoxelMesh::_set_optimized_mesh);


	ClassDB::bind_method(D_METHOD("_queue_update_palette"), &VoxelMesh::_queue_update_palette);
	ClassDB::bind_method(D_METHOD("_update_palette"), &VoxelMesh::_update_palette);

	ClassDB::bind_method(D_METHOD("set_voxel_data", "voxel_data"), &VoxelMesh::set_voxel_data);
	ClassDB::bind_method(D_METHOD("get_voxel_data"), &VoxelMesh::get_voxel_data);

	ClassDB::bind_method(D_METHOD("set_palette", "palette"), &VoxelMesh::set_palette);
	ClassDB::bind_method(D_METHOD("get_palette"), &VoxelMesh::get_palette);

	ClassDB::bind_method(D_METHOD("set_use_fast_mesh", "use_fast_mesh"), &VoxelMesh::set_use_fast_mesh);
	ClassDB::bind_method(D_METHOD("is_using_fast_mesh"), &VoxelMesh::is_using_fast_mesh);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "voxel_data", PROPERTY_HINT_RESOURCE_TYPE, "VoxelData"), "set_voxel_data", "get_voxel_data");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "palette", PROPERTY_HINT_RESOURCE_TYPE, "VoxelPalette"), "set_palette", "get_palette");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "use_fast_mesh"), "set_use_fast_mesh", "is_using_fast_mesh");
}

VoxelMesh::VoxelMesh() {
	material.instantiate();
	element_data_texture.instantiate();
}
