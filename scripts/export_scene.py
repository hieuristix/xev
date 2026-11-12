#!/usr/bin/env python3
import os, subprocess, sys
from pathlib import Path

BLENDER_BINARY = ""

try:
    import bpy, bmesh
except ImportError:
    if len(sys.argv) < 2:
        sys.exit(f"Usage: {sys.argv[0]} <input.blend> [output.xbscene]")
    out = sys.argv[2] if len(sys.argv) > 2 else "0.xbscene"
    out = out if out.endswith(".xbscene") else f"{out}.xbscene"
    env = os.environ.copy()
    env["PYTHONPATH"] = f"{Path(__file__).resolve().parent.parent / 'build/tool/binder'}:{env.get('PYTHONPATH', '')}"
    subprocess.run([str(BLENDER_BINARY), "-b", sys.argv[1], "--python", __file__, "--", out], env=env, check=True)
    sys.exit(0)

import xev

out_path = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "0.xbscene"
scene = xev.Scene()
depsgraph = bpy.context.evaluated_depsgraph_get()

mat_lookup = {m.name: i for i, m in enumerate(bpy.data.materials)}
for m in bpy.data.materials:
    scene.add_blender_material(m)

for obj in bpy.context.scene.objects:
    if obj.type == "MESH":
        eval_obj = obj.evaluated_get(depsgraph)
        mesh = eval_obj.to_mesh()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bm.to_mesh(mesh)
        bm.free()
        mesh.calc_loop_triangles()

        mat_id = mat_lookup.get(obj.material_slots[0].material.name, 0) if obj.material_slots and obj.material_slots[0].material else 0
        scene.add_blender_mesh(obj, mesh, mat_id)
        eval_obj.to_mesh_clear()
    elif obj.type == "LIGHT":
        scene.add_blender_light(obj)
    elif obj.type == "CAMERA":
        scene.add_blender_camera(obj, bpy.context.scene)
    elif obj.type == "EMPTY":
        scene.add_blender_empty(obj)

scene.save_bin(out_path)
print(f"[xev] Saved '{out_path}'")
