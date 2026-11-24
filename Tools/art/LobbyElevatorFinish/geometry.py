"""Approved lobby C, authored parts in the existing game's centimetre frame.
Scene shell is preview-only; production exports contain furniture/fixtures only.
"""
import bpy, math, json, random
from pathlib import Path
from mathutils import Vector
O=Path(__file__).resolve().parent
random.seed(31)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
scene=bpy.context.scene;scene.unit_settings.system='METRIC'
scene.render.engine='CYCLES';scene.cycles.samples=24;scene.cycles.use_denoising=True
scene.render.resolution_x=1600;scene.render.resolution_y=1000;scene.render.resolution_percentage=100
scene.world.color=(.045,.045,.045)
scene.view_settings.view_transform='AgX'
M={}; assets={}; manifest=[]

def mat(key,c,rough=.5,metal=0,kind=None,emit=0):
 m=bpy.data.materials.new('M_Lobby_'+key);m.use_nodes=True;m.diffuse_color=(*c,1)
 n=m.node_tree.nodes;l=m.node_tree.links;p=n.get('Principled BSDF')
 p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=rough;p.inputs['Metallic'].default_value=metal
 if emit:p.inputs['Emission Color'].default_value=(*c,1);p.inputs['Emission Strength'].default_value=emit
 if kind:
  coord=n.new('ShaderNodeTexCoord');mapping=n.new('ShaderNodeVectorMath');mapping.operation='MULTIPLY';l.new(coord.outputs['UV'],mapping.inputs[0])
  mapping.inputs[1].default_value={'wood':(35,1.4,1),'stone':(14,14,14),'metal':(2,250,1),'plaster':(95,95,95),'felt':(220,220,220),'paper':(150,150,150)}[kind]
  noise=n.new('ShaderNodeTexNoise');noise.inputs['Scale'].default_value=2.8;noise.inputs['Detail'].default_value=3.5;noise.inputs['Roughness'].default_value=.7;l.new(mapping.outputs[0],noise.inputs['Vector'])
  ramp=n.new('ShaderNodeValToRGB');ramp.color_ramp.elements[0].position=.15;ramp.color_ramp.elements[0].color=(*[v*.62 for v in c],1);ramp.color_ramp.elements[1].position=.85;ramp.color_ramp.elements[1].color=(*[min(1,v*1.3) for v in c],1)
  l.new(noise.outputs['Fac'],ramp.inputs[0]);l.new(ramp.outputs['Color'],p.inputs['Base Color'])
  bump=n.new('ShaderNodeBump');bump.inputs['Strength'].default_value=.16;bump.inputs['Distance'].default_value=.001 if kind!='plaster' else .002;l.new(noise.outputs['Fac'],bump.inputs['Height']);l.new(bump.outputs['Normal'],p.inputs['Normal'])
 M[key]=m;return m

mat('Walnut',(.18,.092,.042),.42,kind='wood')
mat('Stone',(.19,.155,.11),.31,kind='stone')
mat('Paint',(.25,.275,.25),.5,kind='metal')
mat('Dark',(.022,.025,.024),.68)
mat('Steel',(.29,.29,.265),.35,.78,'metal')
mat('Felt',(.035,.072,.054),.89,kind='felt')
mat('Paper',(.71,.66,.53),.8,kind='paper')
mat('Glass',(.025,.036,.034),.16,.2)
mat('Lamp',(.83,.70,.47),.3,emit=3)
mat('Wall',(.34,.30,.24),.82,kind='plaster')
mat('Floor',(.105,.09,.074),.29,kind='stone')
mat('Ceiling',(.26,.245,.21),.9,kind='plaster')

def uv_mesh(o):
 uv=o.data.uv_layers.new(name='UVMap') if not o.data.uv_layers else o.data.uv_layers[0]
 for poly in o.data.polygons:
  axis=max(range(3),key=lambda a:abs(poly.normal[a]))
  for i in poly.loop_indices:
   v=o.data.vertices[o.data.loops[i].vertex_index].co
   uv.data[i].uv=((v.y,v.z) if axis==0 else ((v.x,v.z) if axis==1 else (v.x,v.y)))

def box(parts,key,bounds,bevel=.2):
 x0,x1,y0,y1,z0,z1=bounds
 bpy.ops.mesh.primitive_cube_add(size=1,location=((x0+x1)/200,-(y0+y1)/200,(z0+z1)/200))
 o=bpy.context.object;o.scale=((x1-x0)/100,(y1-y0)/100,(z1-z0)/100);bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
 o.data.materials.append(M[key])
 if bevel:
  mod=o.modifiers.new('Manufactured edge radius','BEVEL');mod.width=bevel/100;mod.segments=2;mod.limit_method='ANGLE';bpy.ops.object.modifier_apply(modifier=mod.name)
 uv_mesh(o);parts.append(o);return o

def cyl(parts,key,loc,radius,depth,axis='X',verts=12):
 bpy.ops.mesh.primitive_cylinder_add(vertices=verts,radius=radius/100,depth=depth/100,location=(loc[0]/100,-loc[1]/100,loc[2]/100))
 o=bpy.context.object
 if axis=='X':o.rotation_euler[1]=math.pi/2
 elif axis=='Y':o.rotation_euler[0]=math.pi/2
 bpy.ops.object.transform_apply(location=False,rotation=True,scale=True);o.data.materials.append(M[key]);uv_mesh(o);parts.append(o);return o

def finish(name,parts,expected,notes):
 bpy.ops.object.select_all(action='DESELECT')
 for p in parts:p.select_set(True)
 bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join();o=bpy.context.object;o.name=name
 scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
 # Weld only coincident vertices, preserve all visible material seams.
 bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.mesh.remove_doubles(threshold=.00001);bpy.ops.object.mode_set(mode='OBJECT')
 o.data.calc_loop_triangles()
 slots=[m.name for m in o.data.materials];assert len(slots)<=3,(name,slots)
 assets[name]=o
 bpy.ops.export_scene.fbx(filepath=str(O/'fbx'/f'{name}.fbx'),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False,path_mode='AUTO')
 manifest.append({'name':name,'bounds_cm':[round(v*100,3) for v in o.dimensions],'target_cm':expected,'triangles':len(o.data.loop_triangles),'material_slots':slots,'origin':'local floor centre unless wall-mounted','notes':notes})
 return o

