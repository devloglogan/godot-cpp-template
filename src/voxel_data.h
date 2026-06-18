#ifndef VOXEL_DATA_H
#define VOXEL_DATA_H

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/vector3i.hpp>
#include <godot_cpp/variant/array.hpp>

#include <voxel_palette.h>

#include <map>

using namespace godot;

class VoxelData : public Resource {
	GDCLASS(VoxelData, Resource)

private:
    // Pivot and scale
    Vector3 pivot;
    Vector3 scale = Vector3(1.0, 1.0, 1.0);

    struct Layer {
        StringName bone_id;
        std::map<Vector3i, int> map;
    };
    std::vector<Layer> layers;

    Vector3i size;

    Ref<VoxelPalette> palette;

public:
    // Pivot.
    void set_pivot(Vector3 p_pivot);
    Vector3 get_pivot() const;

    // Scale.
    void set_scale(Vector3 p_scale);
    Vector3 get_scale() const;

    // Palette.
    void set_palette(Ref<VoxelPalette> p_palette);
    Ref<VoxelPalette> get_palette() const;

    // Voxel model size.    
    void set_size(Vector3i p_size);
    Vector3i get_size() const;

    // Layers.
    void set_layer_count(int p_layers_size);
    int get_layer_count() const;
    void clear_layer(int p_layers_size);
    void set_layer_bone_id(int p_layer_index, StringName p_layer_id);
    StringName get_layer_bone_id(int p_layer_index) const;

    // Voxels editing.
    void set_voxel(int p_layer_index, Vector3i p_position, int p_palette_index); // p_palette_index = -1 erases the voxel.
    void paint_voxel(int p_layer_index, Vector3i p_position, int p_palette_index); // Only set the voxel if it already exists.
    void remove_voxel(int p_layer_index, Vector3i p_position);
    int get_voxel(int p_layer_index, Vector3i p_position); // return -1 for empty

    void set_voxels_with_array(int p_layer_index, PackedVector3Array p_array, int p_palette_index, bool p_replace = true,  Vector3i p_offset = Vector3i());
    void paint_voxels_with_array(int p_layer_index, PackedVector3Array p_array, int p_palette_index,  Vector3i p_offset = Vector3i());
    void remove_voxels_with_array(int p_layer_index, PackedVector3Array p_array, Vector3i p_offset = Vector3i());

    PackedVector3Array get_voxel_positions(int p_layer_index);

    PackedVector3Array raycast_voxel(int p_layer_index, Vector3 origin, Vector3 direction); // Array returns voxel index for new voxel and normal of collision

    PackedVector3Array get_voxels_with_palette_index(int p_layer_index, int p_index) const;

    // Not exposed.
    const std::map<Vector3i, int> * get_voxel_map(int p_layer_index) const;

    // Dynamic properties.
    bool _set(const StringName &p_name, const Variant &p_value);
    bool _get(const StringName &p_name, Variant &r_ret) const;
    void _get_property_list(List<PropertyInfo> *p_list) const;

    // Data as arrays
    void _set_layer_voxels_from_array(int p_layer_index, PackedInt32Array p_array);
    PackedInt32Array _get_layer_voxels_as_array(int p_layer_index) const;

protected:
	static void _bind_methods();
};

#endif // VOXEL_DATA_H
