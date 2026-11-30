import bpy, math
from pathlib import Path
from mathutils import Vector
HERE=Path(__file__).resolve().parent
OUT=HERE/'models'; OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system='METRIC'
bpy.context.preferences.filepaths.save_version=0
def mat(name,color,metal=0,rough=.8):
 m=bpy.data.materials.new(name);m.use_nodes=True;m.diffuse_color=(*color,1);bs=m.node_tree.nodes.get('Principled BSDF');bs.inputs['Base Color'].default_value=(*color,1);bs.inputs['Metallic'].default_value=metal;bs.inputs['Roughness'].default_value=rough;return m
steel=mat('M_Stair_Steel',(.22,.225,.21),.72,.48)
rubber=mat('M_Stair_NosingDark',(.065,.066,.06),0,.83)
concrete=mat('M_Stair_Underside',(.28,.28,.255),0,.94)
def cube(name,loc,size,material,bevel=0):
 bpy.ops.mesh.primitive_cube_add(size=1,location=loc);o=bpy.context.object;o.name=name;o.dimensions=size;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);o.data.materials.append(material)
 if bevel:
  mod=o.modifiers.new('Edge rounding','BEVEL');mod.width=bevel;mod.segments=2;bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier=mod.name)
 return o
def cylinder_between(name,a,b,r,material):
 a,b=Vector(a),Vector(b);d=b-a;bpy.ops.mesh.primitive_cylinder_add(vertices=16,radius=r,depth=d.length,location=(a+b)*.5);o=bpy.context.object;o.name=name;o.rotation_euler=d.to_track_quat('Z','Y').to_euler();o.data.materials.append(material)
 for face in o.data.polygons: face.use_smooth=True
 return o
def finish(name,parts):
 bpy.ops.object.select_all(action='DESELECT')
 for o in parts:o.select_set(True)
 bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join();obj=bpy.context.object;obj.name=name
 bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR');bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
 bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
 return obj
# Wall plane y=0, handrail in +Y, x runs up the 280 cm flight, z=0 at its foot.
p=[cylinder_between('Continuous round handrail',(0,.065,.95),(2.8,.065,2.65),.018,steel)]
for x in [.22,1.4,2.58]:
 z=.95+x*1.7/2.8
 p.append(cube('Wall fixing plate',(x,.008,z-.05),(.075,.016,.10),steel,.003))
 p.append(cylinder_between('Handrail bracket',(x,.015,z-.05),(x,.065,z-.015),.012,steel))
rail=finish('SM_Stair_WallRailFlight',p)
p=[cylinder_between('Landing handrail',(0,.065,.95),(2.90,.065,.95),.018,steel)]
for x in [.18,.82,1.45,2.08,2.72]:
 p.append(cube('Landing fixing plate',(x,.008,.90),(.075,.016,.10),steel,.003))
 p.append(cylinder_between('Landing handrail bracket',(x,.015,.90),(x,.065,.935),.012,steel))
landing=finish('SM_Stair_WallRailLanding',p)
# 135 cm tread edge; three inlaid rubber lines sit in the metal nosing.
p=[cube('Brushed metal edge',(0,0,.002),(1.29,.048,.004),steel,.001)]
for y in [-.015,0,.015]:p.append(cube('Anti slip rubber',(0,y,.0045),(1.24,.005,.001),rubber,.0003))
nosing=finish('SM_Stair_Nosing135',p)
# Slab at 17 cm rise / 28 cm tread, upper plane coincides with the lowest point of the sawtooth.
v=[(0,-.675,-.17),(0,.675,-.17),(2.8,.675,1.53),(2.8,-.675,1.53),(0,-.675,-.34),(0,.675,-.34),(2.8,.675,1.36),(2.8,-.675,1.36)]
faces=[(0,1,2,3),(7,6,5,4),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)]
faces=[tuple(reversed(face)) for face in faces]  # underside must face out when viewed from below
mesh=bpy.data.meshes.new('Smooth stair slab');mesh.from_pydata(v,[],faces);mesh.update();obj=bpy.data.objects.new('Sloped stair underside',mesh);bpy.context.collection.objects.link(obj);mesh.materials.append(concrete)
slab=finish('SM_Stair_Underside280', [obj])
# Render only: 10 representative steps and wall to show scale and mounting.
rail.location=(0,0,0);landing.location=(0,7,0);nosing.location=(0,3,0);slab.location=(0,.675,0)
wall=mat('Preview plaster',(.50,.48,.43),0,.92);stone=mat('Preview steps',(.28,.29,.27),0,.88)
cube('Preview wall',(1.4,-.095,1.7),(3.4,.19,3.4),wall)
for i in range(10):
 cube('Preview stair',(i*.28+.14,.67,(i+1)*.17-.17),(.28,1.35,.34),stone)
 o=nosing.copy();o.data=nosing.data; bpy.context.collection.objects.link(o);o.location=(i*.28+.018,.67,(i+1)*.17+.002);o.rotation_euler.z=math.pi/2
bpy.ops.object.light_add(type='AREA',location=(.7,2.5,3.3));bpy.context.object.data.energy=450;bpy.context.object.data.size=3
bpy.ops.object.camera_add(location=(-1.7,4.8,2.9));cam=bpy.context.object;cam.rotation_euler=(Vector((1.25,.25,1.35))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=4.8
scene=bpy.context.scene;scene.camera=cam;scene.render.engine='CYCLES';scene.cycles.samples=16;scene.render.threads_mode='FIXED';scene.render.threads=2;scene.render.resolution_x=1100;scene.render.resolution_y=700;scene.render.resolution_percentage=100;scene.render.filepath=str(HERE/'stairs_preview.png');bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'StairParts.blend'));bpy.ops.render.render(write_still=True)
