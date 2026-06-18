#include "voxel_data.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/string.hpp>

using namespace godot;

void VoxelData::set_pivot(Vector3 p_pivot) {
	pivot = p_pivot;
	emit_changed();
}

Vector3 VoxelData::get_pivot() const {
	return pivot;
}

void VoxelData::set_scale(Vector3 p_scale) {
	scale = p_scale;
	emit_changed();
}

Vector3 VoxelData::get_scale() const {
	return scale;
}

void VoxelData::set_palette(Ref<VoxelPalette> p_palette) {
	palette = p_palette;
	emit_changed();
}

Ref<VoxelPalette> VoxelData::get_palette() const {
	return palette;
}

void VoxelData::set_size(Vector3i p_size) {
	ERR_FAIL_COND(p_size.x < 0 || p_size.y < 0 || p_size.z < 0);
	ERR_FAIL_COND(p_size.x >= 2048 || p_size.y >= 1024 || p_size.z >= 2048); // Required as quick render mode (in VoxelMesh) compresses position into 32 bits.

	// Remove all voxels from outside the new boundaries.
	for (int i=0; i<layers.size(); i++) {
		for(std::map<Vector3i, int>::iterator iter = layers[i].map.begin(); iter != layers[i].map.end();) {
			if (iter->first.x >= p_size.x || iter->first.y >= p_size.y || iter->first.z >= p_size.z) {
				iter = layers[i].map.erase(iter);
			} else {
				iter++;
			}
		}
	}

	size = p_size;
}

Vector3i VoxelData::get_size() const {
	return size;
}

void VoxelData::set_layer_count(int p_layer_count) {
	ERR_FAIL_COND(p_layer_count < 0);
	layers.resize(p_layer_count);
	notify_property_list_changed();
}

int VoxelData::get_layer_count() const {
	return layers.size();
}

void VoxelData::clear_layer(int p_layer_index) {
	ERR_FAIL_INDEX(p_layer_index, layers.size());
	layers[p_layer_index].map.clear();
}

void VoxelData::set_layer_bone_id(int p_layer_index, StringName p_bone_id) {
	ERR_FAIL_INDEX(p_layer_index, layers.size());
	layers[p_layer_index].bone_id = p_bone_id;
}

StringName VoxelData::get_layer_bone_id(int p_bone_index) const {
	ERR_FAIL_INDEX_V(p_bone_index, layers.size(), StringName());
	return layers[p_bone_index].bone_id;
}

void VoxelData::set_voxel(int p_layer_index, Vector3i p_position, int p_palette_index) {
	ERR_FAIL_INDEX(p_layer_index, layers.size());
	ERR_FAIL_COND(p_position.x < 0 || p_position.y < 0 || p_position.z < 0);
	ERR_FAIL_COND(p_position.x >= size.x || p_position.y >= size.y || p_position.z >= size.z);

	// Get the map of the given layer.
	std::map<Vector3i, int> &map = layers[p_layer_index].map;

	if (p_palette_index < 0) {
		map.erase(p_position);
	} else {
		ERR_FAIL_COND(!palette.is_valid());
		ERR_FAIL_INDEX(p_palette_index, palette->get_size());
		map[p_position] = p_palette_index;
	}

	emit_changed();
}

void VoxelData::paint_voxel(int p_layer_index, Vector3i p_position, int p_palette_index) {
	ERR_FAIL_INDEX(p_layer_index, layers.size());
	ERR_FAIL_COND(p_position.x < 0 || p_position.y < 0 || p_position.z < 0);
	ERR_FAIL_COND(p_position.x >= size.x || p_position.y >= size.y || p_position.z >= size.z);
	ERR_FAIL_COND(!palette.is_valid());
	ERR_FAIL_INDEX(p_palette_index, palette->get_size());

	// Get the map of the given layer.
	std::map<Vector3i, int> &map = layers[p_layer_index].map;
	std::map<Vector3i, int>::iterator iter = map.find(p_position);
	if (iter == map.end()) {
		return;
	}
	iter->second = p_palette_index;

	emit_changed();
}

void VoxelData::remove_voxel(int p_layer_index, Vector3i p_position) {
	ERR_FAIL_INDEX(p_layer_index, layers.size());
	ERR_FAIL_COND(p_position.x < 0 || p_position.y < 0 || p_position.z < 0);
	ERR_FAIL_COND(p_position.x >= size.x || p_position.y >= size.y || p_position.z >= size.z);

	std::map<Vector3i, int> &map = layers[p_layer_index].map;
	if (map.erase(p_position)) {
		emit_changed();
	}
}

int VoxelData::get_voxel(int p_layer_index, Vector3i p_position) {
	ERR_FAIL_INDEX_V(p_layer_index, layers.size(), -1);
	std::map<Vector3i, int> &map = layers[p_layer_index].map;
	std::map<godot::Vector3i, int>::iterator pos = map.find(p_position);
	if (pos == map.end()) {
		return -1;
	} else {
		return pos->second;
	}
}

void VoxelData::set_voxels_with_array(int p_layer_index, PackedVector3Array p_array, int p_palette_index, bool p_replace, Vector3i p_offset) {
	for (int i = 0; i < p_array.size(); i++) {
		Vector3i pos = Vector3i(p_array[i]) + p_offset;
		if (pos.x < 0 || pos.y < 0 || pos.z < 0 || pos.x >= size.x || pos.y >= size.y || pos.z >= size.z) {
			continue;
		}

		if (p_replace || get_voxel(p_layer_index, pos) == -1) {
			set_voxel(p_layer_index, pos, p_palette_index);
		}
	}
	emit_changed();
}

void VoxelData::paint_voxels_with_array(int p_layer_index, PackedVector3Array p_array, int p_palette_index, Vector3i p_offset) {
	for (int i = 0; i < p_array.size(); i++) {
		Vector3i pos = Vector3i(p_array[i]) + p_offset;
		if (pos.x < 0 || pos.y < 0 || pos.z < 0 || pos.x >= size.x || pos.y >= size.y || pos.z >= size.z) {
			continue;
		}
		paint_voxel(p_layer_index, pos, p_palette_index);
	}
	emit_changed();
}

void VoxelData::remove_voxels_with_array(int p_layer_index, PackedVector3Array p_array, Vector3i p_offset) {
	for (int i = 0; i < p_array.size(); i++) {
		Vector3i pos = Vector3i(p_array[i]) + p_offset;
		if (pos.x < 0 || pos.y < 0 || pos.z < 0 || pos.x >= size.x || pos.y >= size.y || pos.z >= size.z) {
			continue;
		}
		remove_voxel(p_layer_index, pos);
	}
	emit_changed();
}

float max(Vector3 v) { 
	return Math::max (Math::max(v.x, v.y), v.z); 
}

bool all_lessThan(Vector2 a, Vector2 b) {
	return a.x < b.x && a.y < b.y;
}

// Adapted from https://jcgt.org/published/0007/03/04/
// A Ray-Box Intersection Algorithm and Efficient Dynamic Voxel Rendering
// Alexander Majercik et. al.

bool intersect_box(Vector3 origin, Vector3 direction, Vector3 size, float &distance, Vector3 &normal, Vector3 _invRayDir) {
	float winding = (max((origin).abs() / size) < 1.0) ? -1.0 : 1.0;

	Vector3 sgn = -direction.sign();
	// Distance to plane
	Vector3 d = size * Vector3(winding, winding, winding) * sgn - origin;
	d *= _invRayDir;

#define TEST(U, V, W) (d.U >= 0.0) && all_lessThan((Vector2(origin.V, origin.W) + Vector2(direction.V, direction.W) * Vector2(d.U, d.U)).abs(), Vector2(size.V, size.W))

	bool test[3] = {TEST(x, y, z), TEST(y, z, x), TEST(z, x, y)};
	sgn = test[0] ? Vector3(sgn.x,0,0) : (test[1] ? Vector3(0,sgn.y,0) :
	Vector3(0,0,test[2] ? sgn.z:0));
# undef TEST

	distance = (sgn.x != 0) ? d.x : ((sgn.y != 0) ? d.y : d.z);
	normal = sgn;
	return (sgn.x != 0) || (sgn.y != 0) || (sgn.z != 0);
}

PackedVector3Array VoxelData::raycast_voxel(int p_layer_index, Vector3 origin, Vector3 direction) {
	Vector3i closest_hit = Vector3i(-1, -1, -1);
	float hit_min = 5000.0;
	Vector3 closest_normal = Vector3(-1.0, -1.0, -1.0);
	Vector3 inv_ray = Vector3(1.0, 1.0, 1.0) / direction;
	AABB bounds = AABB();

	if (p_layer_index >= layers.size()) {
		PackedVector3Array ret;
		ret.push_back(closest_hit);
		ret.push_back(closest_normal);
		ERR_FAIL_V_MSG(ret, "Unable to raycast in layer " + itos(p_layer_index) + " as it exceeds layer size of " + itos(layers.size()) + ".");
	}

	// To reduce the number of tests we make calculate intersection points with the bounding box
	// Then use those to craft an AABB that we use to early cull voxels
	{
		Vector3 normal;
		float dist;
		Vector3i BB = get_size() / Vector3i(2, 2, 2) + Vector3i(1, 1, 1);
		bool bb_hit = intersect_box(origin - Vector3(BB), direction, Vector3(BB), dist, normal, inv_ray);
		if (!bb_hit) { // Early out
			PackedVector3Array ret;
			ret.push_back(closest_hit);
			ret.push_back(closest_normal);
			return ret;
		} else {
			Vector3 hit_point = origin + direction * Vector3(dist, dist, dist);
			bb_hit = intersect_box(hit_point + direction - Vector3(BB), direction, Vector3(BB), dist, normal, inv_ray);

			if (!bb_hit) { // Early out
				PackedVector3Array ret;
				ret.push_back(closest_hit);
				ret.push_back(closest_normal);
				return ret;
			} else {
				Vector3 exit_point = hit_point + direction + direction * Vector3(dist, dist, dist);

				Vector3 min = Vector3(Math::min(hit_point.x, exit_point.x), Math::min(hit_point.y, exit_point.y), Math::min(hit_point.z, exit_point.z));
				bounds = AABB(min, (exit_point-hit_point).abs());
				bounds.size = Vector3(Math::max((double)bounds.size.x, 2.0), Math::max((double)bounds.size.y, 2.0), Math::max((double)bounds.size.z, 2.0)) + Vector3(1.0, 1.0, 1.0);
				bounds.position = bounds.position - Vector3(1.0, 1.0, 1.0);
			}
		}
	}

	origin = origin - Vector3(0.5, 0.5, 0.5); // Centers the voxels
	for (std::pair<Vector3i, int> p : layers[p_layer_index].map) {
		if (!bounds.has_point(Vector3(p.first))) {
			continue;
		}
		Vector3 normal;
		float min;
		bool hit = intersect_box(origin - Vector3(p.first), direction, Vector3(0.5, 0.5, 0.5), min, normal, inv_ray);
		if (hit) {
			if (min < hit_min) {
				hit_min = min;
				closest_normal = normal;
				closest_hit = p.first;
			}
		}
	}
	
	PackedVector3Array ret;
	ret.push_back(closest_hit);
	ret.push_back(closest_normal);
	return ret;
}

PackedVector3Array VoxelData::get_voxels_with_palette_index(int p_layer_index, int p_index) const {
	ERR_FAIL_INDEX_V(p_layer_index, layers.size(), PackedVector3Array());
	PackedVector3Array ret_array = PackedVector3Array();	 
	for (std::pair<Vector3i, int> kv : layers[p_layer_index].map) {
		if (kv.second == p_index) {
			ret_array.push_back(Vector3(float(kv.first.x), float(kv.first.y), float(kv.first.z)));
		}
	}
	return ret_array;
}

PackedVector3Array VoxelData::get_voxel_positions(int p_layer_index) {
	ERR_FAIL_INDEX_V(p_layer_index, layers.size(), PackedVector3Array());
	PackedVector3Array ret_array = PackedVector3Array();
	ret_array.resize(layers[p_layer_index].map.size());
	int count = 0;
	for (std::pair<Vector3i, int> kv : layers[p_layer_index].map) {
		ret_array[count] = Vector3(float(kv.first.x), float(kv.first.y), float(kv.first.z));
		count++;
	}
	return ret_array;
}

const std::map<Vector3i, int> * VoxelData::get_voxel_map(int p_layer_index) const {
	ERR_FAIL_INDEX_V(p_layer_index, layers.size(), nullptr);
	return &layers[p_layer_index].map;
}

// Dynamic properties.
bool VoxelData::_set(const StringName &p_name, const Variant &p_value) {
	String name = p_name;
	if (name.begins_with("layer/") && name.trim_prefix("layer/").is_valid_int()) {
		int layer_index = name.trim_prefix("layer/").to_int();
		ERR_FAIL_INDEX_V(layer_index, layers.size(), false);
		ERR_FAIL_COND_V(p_value.get_type() != Variant::PACKED_INT32_ARRAY, false);
		_set_layer_voxels_from_array(layer_index, p_value);
		return true;
	}
	return false;
}
bool VoxelData::_get(const StringName &p_name, Variant &r_ret) const {
	String name = p_name;
	if (name.begins_with("layer/") && name.trim_prefix("layer/").is_valid_int()) {
		int layer_index = name.trim_prefix("layer/").to_int();
		ERR_FAIL_INDEX_V(layer_index, layers.size(), false);
		r_ret = _get_layer_voxels_as_array(layer_index);
		return true;
	}
	return false;
}
void VoxelData::_get_property_list(List<PropertyInfo> *p_list) const {
	for (int i=0; i<layers.size(); i++) {
		Array format_args;
		format_args.push_back(i);
		p_list->push_back(PropertyInfo(Variant::PACKED_INT32_ARRAY, String("layer/{0}").format(format_args).utf8().get_data()));
	}
}

// Voxels layer as array.
void VoxelData::_set_layer_voxels_from_array(int p_layer_index, PackedInt32Array p_array) {
	ERR_FAIL_INDEX(p_layer_index, layers.size());
	ERR_FAIL_COND(p_array.size() % 4 != 0);

	clear_layer(p_layer_index);
	int voxel_count = p_array.size() / 4;
	for (int i=0; i<voxel_count; i++) {
		set_voxel(p_layer_index, Vector3i(p_array[i*4], p_array[i*4+1], p_array[i*4+2]), p_array[i*4+3]);
	}
}

PackedInt32Array VoxelData::_get_layer_voxels_as_array(int p_layer_index) const {
	ERR_FAIL_INDEX_V(p_layer_index, layers.size(), PackedInt32Array());
	PackedInt32Array output;
	output.resize(layers[p_layer_index].map.size() * 4);
	int count = 0;
	for (std::pair<Vector3i, int> kv : layers[p_layer_index].map) {
		output[count * 4] = kv.first.x;
		output[count * 4 + 1] = kv.first.y;
		output[count * 4 + 2] = kv.first.z;
		output[count * 4 + 3] = kv.second;
		count++;
	}
	return output;
}

void VoxelData::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_pivot", "pivot"), &VoxelData::set_pivot);
	ClassDB::bind_method(D_METHOD("get_pivot"), &VoxelData::get_pivot);

	ClassDB::bind_method(D_METHOD("set_scale", "scale"), &VoxelData::set_scale);
	ClassDB::bind_method(D_METHOD("get_scale"), &VoxelData::get_scale);

	ClassDB::bind_method(D_METHOD("set_palette", "palette"), &VoxelData::set_palette);
	ClassDB::bind_method(D_METHOD("get_palette"), &VoxelData::get_palette);

	ClassDB::bind_method(D_METHOD("set_size", "size"), &VoxelData::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &VoxelData::get_size);

	ClassDB::bind_method(D_METHOD("set_layer_count", "layer_count"), &VoxelData::set_layer_count);
	ClassDB::bind_method(D_METHOD("get_layer_count"), &VoxelData::get_layer_count);
	ClassDB::bind_method(D_METHOD("set_layer_bone_id", "layer_index", "layer_id"), &VoxelData::set_layer_bone_id);
	ClassDB::bind_method(D_METHOD("get_layer_bone_id", "layer_index"), &VoxelData::get_layer_bone_id);

	ClassDB::bind_method(D_METHOD("set_voxel", "layer_index", "position", "index"), &VoxelData::set_voxel);
	ClassDB::bind_method(D_METHOD("paint_voxel", "layer_index", "position", "index"), &VoxelData::paint_voxel);
	ClassDB::bind_method(D_METHOD("remove_voxel", "layer_index", "position"), &VoxelData::remove_voxel);
	ClassDB::bind_method(D_METHOD("get_voxel", "layer_index", "position"), &VoxelData::get_voxel);

    ClassDB::bind_method(D_METHOD("set_voxels_with_array", "layer_index", "array", "palette_index", "replace", "offset"), &VoxelData::set_voxels_with_array, DEFVAL(true), DEFVAL(Vector3i()));
    ClassDB::bind_method(D_METHOD("paint_voxels_with_array", "layer_index", "array", "palette_index", "offset"), &VoxelData::paint_voxels_with_array, DEFVAL(Vector3i()));
    ClassDB::bind_method(D_METHOD("remove_voxels_with_array", "layer_index", "array", "offset"), &VoxelData::remove_voxels_with_array);

	ClassDB::bind_method(D_METHOD("raycast_voxel", "layer_index", "origin", "direction"), &VoxelData::raycast_voxel);

	ClassDB::bind_method(D_METHOD("get_voxels_with_palette_index", "layer_index", "palette_index"), &VoxelData::get_voxels_with_palette_index);
	ClassDB::bind_method(D_METHOD("get_voxel_positions", "layer_index"), &VoxelData::get_voxel_positions);

	ClassDB::bind_method(D_METHOD("_set_layer_voxels_from_array", "layer_index", "data"), &VoxelData::_set_layer_voxels_from_array);
	ClassDB::bind_method(D_METHOD("_get_layer_voxels_as_array", "layer_index"), &VoxelData::_get_layer_voxels_as_array);

	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "pivot"), "set_pivot", "get_pivot");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "scale"), "set_scale", "get_scale");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3I, "size"), "set_size", "get_size");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "_layer_count"), "set_layer_count", "get_layer_count");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "palette", PROPERTY_HINT_RESOURCE_TYPE, "VoxelPalette"), "set_palette", "get_palette");
}
