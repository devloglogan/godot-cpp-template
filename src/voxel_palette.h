#ifndef VOXEL_H
#define VOXEL_H

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/vector3i.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/templates/vector.hpp>

#include <map>

using namespace godot;

class VoxelPalette : public Resource {
	GDCLASS(VoxelPalette, Resource)

public:
    enum MaterialType {
      DEFAULT = 0,
      LIGHT = 1,
      GLASS = 2,
      WATER = 3,
      LEAF = 4,
      SMOKE = 5,
      // 6-14 reserved
      AIR = 15,
      MAX = 16,
    };

private:

    struct VoxMaterial {
        Color color = Color(1.0, 1.0, 1.0);
        float metalness = 0.0;
        float roughness = 1.0;
        float intensity = 0.0;
        MaterialType type = DEFAULT;
    };

    Vector<VoxMaterial> materials;


public:

    void set_size(int p_size);
    int get_size() const;

    void set_metalness(int p_index, float p_metalness);
    float get_metalness(int p_index) const;
    void set_roughness(int p_index, float p_roughness);
    float get_roughness(int p_index) const;
    void set_intensity(int p_index, float p_intensity);
    float get_intensity(int p_index) const;
    void set_color(int p_index, Color p_color);
    Color get_color(int p_index) const;
    void set_type(int p_index, MaterialType p_type);
    MaterialType get_type(int p_index) const;

    void set_from_array(Array p_array);
    Array get_as_array();


    VoxelPalette();
protected:
	static void _bind_methods();


};

VARIANT_ENUM_CAST(VoxelPalette::MaterialType);

#endif // VOXEL_H
