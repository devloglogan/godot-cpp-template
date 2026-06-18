#ifndef VOXEL_MESH_H
#define VOXEL_MESH_H

#include "voxel_data.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/templates/vector.hpp>

using namespace godot;

class VoxelMesh : public ArrayMesh {
	GDCLASS(VoxelMesh, ArrayMesh);

public:
    enum {
        MAX_PALETTES = 16, // Arbitrary amount.
    };

private:
    bool use_fast_mesh = false;

    bool mesh_dirty = false;
    Ref<ImageTexture> element_data_texture;
    Ref<VoxelData> voxel_data;
    int64_t optimize_task_id = -1;
    bool finished_optimizing = false;

    void _queue_update_mesh();
    void _update_mesh();
    void _optimize_mesh_threaded();
    Array _optimize_mesh();
    void _set_optimized_mesh(Array p_arrays); // needs to be a deferred call

    bool palette_dirty = false;
    Ref<VoxelPalette> palette;
    Ref<ImageTexture> color_texture;
    Ref<ImageTexture> palette_texture;

    void _queue_update_palette();
    void _update_palette();

    void _init_elements_material();
    void _init_optimized_material();

	mutable bool elements_shader_set = false;
    mutable bool optimized_shader_set = false;
    Ref<ShaderMaterial> material;

public:
    void set_use_fast_mesh(bool p_use_fast_mesh); // Note: fast mesh does not support bones, only for fast editing.
    bool is_using_fast_mesh() const;

    void set_voxel_data(Ref<VoxelData> p_voxel_data);
    Ref<VoxelData> get_voxel_data() const;

	void set_palette(const Ref<VoxelPalette> &p_palette);
	Ref<VoxelPalette> get_palette() const;

    VoxelMesh();

protected:
	static void _bind_methods();
};

#endif // VOXEL_MESH_H
