extends Node

@onready var mmi: MultiMeshInstance3D = $MultiMeshInstance3D

func _ready() -> void:
	var mm := mmi.multimesh
	mm.instance_count = 3
	mm.set_instance_transform(0, Transform3D(Basis.IDENTITY, Vector3(0.5, 0.5, 0.5)))
	mm.set_instance_transform(1, Transform3D(Basis.IDENTITY, Vector3(1.5, 0.5, 0.5)))
	mm.set_instance_transform(2, Transform3D(Basis.IDENTITY, Vector3(0.5, 1.5, 0.5)))

	var palette := VoxelPalette.new()
	palette.set_size(2)
	palette.set_color(0, Color.RED)
	palette.set_color(1, Color.BLUE)

	var data := VoxelData.new()
	data.set_palette(palette)
	data.set_size(Vector3i(4, 4, 4))
	data.set_layer_count(1)
	data.set_voxel(0, Vector3i(0, 0, 0), 0)
	data.set_voxel(0, Vector3i(1, 0, 0), 1)
	data.set_voxel(0, Vector3i(0, 1, 0), 0)

	var mesh := VoxelMesh.new()
	mesh.set_palette(palette)
	mesh.set_voxel_data(data)

	var mesh_instance := MeshInstance3D.new()
	mesh_instance.mesh = mesh
	add_child(mesh_instance)
