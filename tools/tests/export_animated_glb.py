"""Run with Blender --background --factory-startup --python ... -- OUTPUT.glb."""

import sys
from importlib import import_module
from pathlib import Path

try:
    bpy = import_module('bpy')
except ModuleNotFoundError as exc:
    raise SystemExit('Run this exporter with Blender --background --python, not system Python.') from exc

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.frame_start, scene.frame_end = 1, 49
scene.render.fps = 24
bpy.ops.object.armature_add(enter_editmode=True)
rig = bpy.context.object
root = rig.data.edit_bones[0]
root.name = 'Root'
tip = rig.data.edit_bones.new('Tip')
tip.head, tip.tail = (0, 0, 1), (0, 0, 2)
tip.parent = root
bpy.ops.object.mode_set(mode='OBJECT')
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 1.5))
mesh = bpy.context.object
mesh.parent = rig
mesh.modifiers.new('Skin', 'ARMATURE').object = rig
mesh.vertex_groups.new(name='Tip').add(list(range(len(mesh.data.vertices))), 1, 'REPLACE')
material = bpy.data.materials.new('Orange')
material.use_nodes = True
material.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (1, 0.25, 0.02, 1)
mesh.data.materials.append(material)
for frame, x in ((1, 0), (25, 1.25), (49, 0)):
    bone = rig.pose.bones['Tip']
    bone.location.x = x
    bone.keyframe_insert(data_path='location', frame=frame)
scene.frame_set(1)
bpy.ops.export_scene.gltf(filepath=str(Path(sys.argv[-1]).resolve()), export_format='GLB',
                          export_animations=True, export_skins=True, export_force_sampling=True)
