import bpy, math
from pathlib import Path

out = Path(r'C:/Users/c9606/Documents/Codex/2026-10-28/a/floor6_1130')
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system = 'METRIC'
verts, faces, indices = [], [], []
for z0, sag, slope, phase in [(1.55, .055, -.022, 0), (1.08, .075, .014, 1), (.63, .035, -.028, 0)]:
    length, segments, width = 1.24, 28, .055
    def centre(y): return z0 - sag * (1 - (2*y/length)**2) + slope * (2*y/length)
    for i in range(segments):
        y0 = -length*.5 + length*i/segments
        y1 = -length*.5 + length*(i+1)/segments
        def pt(y, z): return (.015 + .004*math.sin(y*3), y, z)
        a,b,c,d = y0-.018,y1-.018,y1+.018,y0+.018
        offset = len(verts)
        verts.extend([pt(a,centre(a)-width*.5), pt(b,centre(b)-width*.5), pt(c,centre(c)+width*.5), pt(d,centre(d)+width*.5)])
        faces.append((offset,offset+1,offset+2,offset+3))
        indices.append((i+phase)%2)
mesh=bpy.data.meshes.new('F6 safety tape only')
mesh.from_pydata(verts,[],faces); mesh.update()
ob=bpy.data.objects.new('SM_F6_LiftSeal',mesh); bpy.context.collection.objects.link(ob)
for name,color in [('M_F4_TapeYellow',(.53,.37,.05,1)),('M_F4_TapeDark',(.048,.044,.033,1))]:
    m=bpy.data.materials.new(name); m.diffuse_color=color; m.use_nodes=True
    m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=color
    m.node_tree.nodes.get('Principled BSDF').inputs['Roughness'].default_value=.88
    ob.data.materials.append(m)
for face,idx in zip(mesh.polygons,indices): face.material_index=idx
uv=mesh.uv_layers.new(name='UVMap')
for loop in mesh.loops:
    v=mesh.vertices[loop.vertex_index].co
    uv.data[loop.index].uv=(v.y/1.3+.5,v.z/2.2)
bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); bpy.context.view_layer.objects.active=ob
bpy.ops.export_scene.fbx(filepath=str(out/'SM_F6_LiftSeal.fbx'),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
print('F6_SEAL_OK', len(mesh.polygons), len(mesh.materials))
