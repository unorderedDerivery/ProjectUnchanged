import bpy, math, random, json
from pathlib import Path
from mathutils import Vector
HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
exec((HERE/'base_builder.py').read_text(encoding='utf-8').split('# Paired conduits')[0])
OUT=HERE/'models';OUT.mkdir(parents=True,exist_ok=True);random.seed(782)
wood=material('M_F78_WornWood',(.24,.19,.135),0,.90)
sheet=material('M_F78_Door_Rust_V2',(.25,.23,.20),.25,.87)
for mat,path in [(wood,ROOT/'textures'/'T_F78_Plywood.png'),(sheet,ROOT/'Rework_H5_H7'/'T_F78_DoorRust.png')]:
 img=bpy.data.images.load(str(path),check_existing=True);img.pack();n=mat.node_tree.nodes.new('ShaderNodeTexImage');n.image=img;mat.node_tree.links.new(n.outputs['Color'],mat.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
nail=material('M_F78_NailSilver',(.35,.35,.32),.75,.6)
parts=[cube('Weathered plywood',(0,-.011,0),(.86,.022,.98),wood,.001)]
for x in [-.35,.35]:
 for z in [-.40,.40]:parts.append(uv_sphere('Fastener',(x,-.024,z),(.006,.003,.006),nail))
ply=finish('SM_F78_WallPlywoodPatch',parts)
verts=[];faces=[];nx=54;nz=12
for iz in range(nz+1):
 z=-.43+iz*(.86/nz)
 for ix in range(nx+1):
  x=-.39+ix*(.78/nx); y=-.013-.008*math.cos(ix*math.pi/3)
  verts.append((x,y,z))
for iz in range(nz):
 for ix in range(nx):
  a=iz*(nx+1)+ix;faces.append((a,a+1,a+nx+2,a+nx+1))
me=bpy.data.meshes.new('Corrugated patch');me.from_pydata(verts,[],faces);me.update()
o=bpy.data.objects.new('Oxidised corrugated sheet',me);bpy.context.collection.objects.link(o);me.materials.append(sheet)
uv=me.uv_layers.new(name='UVMap')
for poly in me.polygons:
 for li in poly.loop_indices:
  idx=me.loops[li].vertex_index;uv.data[li].uv=((idx%(nx+1))/nx,(idx//(nx+1))/nz)
so=o.modifiers.new('Metal thickness','SOLIDIFY');so.thickness=.002;bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier=so.name)
parts=[o]
for x in [-.31,.31]:
 for z in [-.36,.36]:parts.append(uv_sphere('Rusted screw',(x,-.025,z),(.005,.003,.005),nail))
metalpatch=finish('SM_F78_WallCorrugatedPatch',parts)
ply.location=(-.6,0,1.2);metalpatch.location=(.6,0,1.2)
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Floor78_WallPatches.blend'))
wall=material('Preview_wall',(.24,.24,.22),0,.95)
cube('Preview wall',(0,.08,1.15),(3.2,.16,2.3),wall)
bpy.ops.object.light_add(type='AREA',location=(-.5,-3,2.8));lamp=bpy.context.object;lamp.data.energy=140;lamp.data.size=3;lamp.rotation_euler=(Vector((0,0,1.1))-lamp.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(0,-4,1.55));cam=bpy.context.object;cam.rotation_euler=(Vector((0,0,1.15))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=3.0
scene=bpy.context.scene;scene.camera=cam;scene.render.engine='CYCLES';scene.cycles.samples=16;scene.render.threads_mode='FIXED';scene.render.threads=2
scene.render.resolution_x=1000;scene.render.resolution_y=700;scene.render.resolution_percentage=100;scene.render.filepath=str(HERE/'patches_preview.png');bpy.ops.render.render(write_still=True)
