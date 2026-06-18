#include "voxel_palette.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void VoxelPalette::set_size(int p_size) {
    ERR_FAIL_COND_MSG(p_size > 255, "Palette must be 255 elements or less");
	materials.resize(p_size);
}

int VoxelPalette::get_size() const {
	return materials.size();
}

void VoxelPalette::set_metalness(int p_index, float p_metalness) {
	ERR_FAIL_INDEX(p_index, materials.size());
	materials.write[p_index].metalness = p_metalness;
	emit_changed();
}

float VoxelPalette::get_metalness(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, materials.size(), 0.0);
	return materials[p_index].metalness;
}

void VoxelPalette::set_roughness(int p_index, float p_roughness) {
	ERR_FAIL_INDEX(p_index, materials.size());
	materials.write[p_index].roughness = p_roughness;
	emit_changed();
}

float VoxelPalette::get_roughness(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, materials.size(), 0.0);
	return materials[p_index].roughness;
}

void VoxelPalette::set_intensity(int p_index, float p_intensity) {
	ERR_FAIL_INDEX(p_index, materials.size());
	materials.write[p_index].intensity = p_intensity;
	emit_changed();
}

float VoxelPalette::get_intensity(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, materials.size(), 0.0);
	return materials[p_index].intensity;
}

void VoxelPalette::set_color(int p_index, Color p_color) {
	ERR_FAIL_INDEX(p_index, materials.size());
	materials.write[p_index].color = p_color;
	emit_changed();
}

Color VoxelPalette::get_color(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, materials.size(), Color());
	return materials[p_index].color;
}

void VoxelPalette::set_type(int p_index, MaterialType p_type) {
    ERR_FAIL_INDEX(p_index, materials.size());
	materials.write[p_index].type = p_type;
	emit_changed();
}

VoxelPalette::MaterialType VoxelPalette::get_type(int p_index) const {
    ERR_FAIL_INDEX_V(p_index, materials.size(), MaterialType::DEFAULT);
	return materials[p_index].type;
}

// Palette as array.
void VoxelPalette::set_from_array(Array p_array) {
	ERR_FAIL_COND(p_array.size() % 5 != 0);
	materials.resize(p_array.size() / 5);
	for (int i = 0; i < materials.size(); i++) {
		materials.write[i].metalness = p_array[i * 5];
		materials.write[i].roughness = p_array[i * 5 + 1];
		materials.write[i].intensity = p_array[i * 5 + 2];
		materials.write[i].color = p_array[i * 5 + 3];
        materials.write[i].type = MaterialType(int(p_array[i * 5 + 4]));
	}
}

Array VoxelPalette::get_as_array() {
	Array output;
	output.resize(materials.size() * 5);
	for (int i = 0; i < materials.size(); i++) {
		output[i * 5] = materials[i].metalness;
		output[i * 5 + 1] = materials[i].roughness;
		output[i * 5 + 2] = materials[i].intensity;
		output[i * 5 + 3] = materials[i].color;
        output[i * 5 + 4] = materials[i].type;
	}
	return output;
}

void VoxelPalette::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_from_array", "data"), &VoxelPalette::set_from_array);
	ClassDB::bind_method(D_METHOD("get_as_array"), &VoxelPalette::get_as_array);

	ClassDB::bind_method(D_METHOD("set_size"), &VoxelPalette::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &VoxelPalette::get_size);

	ClassDB::bind_method(D_METHOD("set_metalness", "palette_index", "metalness"), &VoxelPalette::set_metalness);
	ClassDB::bind_method(D_METHOD("set_roughness", "palette_index", "roughness"), &VoxelPalette::set_roughness);
	ClassDB::bind_method(D_METHOD("set_intensity", "palette_index", "intensity"), &VoxelPalette::set_intensity);
	ClassDB::bind_method(D_METHOD("set_color", "palette_index", "color"), &VoxelPalette::set_color);
	ClassDB::bind_method(D_METHOD("set_type", "palette_index", "type"), &VoxelPalette::set_type);

	ClassDB::bind_method(D_METHOD("get_metalness", "palette_index"), &VoxelPalette::get_metalness);
	ClassDB::bind_method(D_METHOD("get_roughness", "palette_index"), &VoxelPalette::get_roughness);
	ClassDB::bind_method(D_METHOD("get_intensity", "palette_index"), &VoxelPalette::get_intensity);
	ClassDB::bind_method(D_METHOD("get_color", "palette_index"), &VoxelPalette::get_color);
	ClassDB::bind_method(D_METHOD("get_type", "palette_index"), &VoxelPalette::get_type);

	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "_materials"), "set_from_array", "get_as_array");

	BIND_ENUM_CONSTANT(DEFAULT);
	BIND_ENUM_CONSTANT(LIGHT);
	BIND_ENUM_CONSTANT(GLASS);
	BIND_ENUM_CONSTANT(WATER);
	BIND_ENUM_CONSTANT(LEAF);
	BIND_ENUM_CONSTANT(SMOKE);
	BIND_ENUM_CONSTANT(AIR);
	BIND_ENUM_CONSTANT(MaterialType::MAX);
}

VoxelPalette::VoxelPalette() {
	materials.resize(255);
}