import bpy, math, json
from pathlib import Path
from mathutils import Vector
HERE=Path(__file__).resolve().parent
LIB=HERE/'geometry.py'
if not LIB.exists():LIB=HERE.parents[1]/'lobby_ux/lobby/build_lobby.py'
exec(compile(LIB.read_text(encoding='utf-8').split('# Counter:')[0],str(LIB),'exec'))
O=HERE
(O/'fbx').mkdir(exist_ok=True)
manifest=[]
def finish(name,parts,collision=False):
 bpy.ops.object.select_all(action='DESELECT')
 for p in parts:p.select_set(True)
 bpy.context.view_layer.objects.active=parts[0]
 if len(parts)>1:bpy.ops.object.join()
 obj=bpy.context.object;obj.name=name
 scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
 hull=None
 if collision:
  vs=[v.co for v in obj.data.vertices];lo=Vector([min(v[a] for v in vs) for a in range(3)]);hi=Vector([max(v[a] for v in vs) for a in range(3)])
  bpy.ops.mesh.primitive_cube_add(size=1,location=(lo+hi)/2);hull=bpy.context.object;hull.name='UCX_'+name+'_00';hull.scale=hi-lo
  bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
  bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);hull.select_set(True);bpy.context.view_layer.objects.active=obj
 bpy.ops.export_scene.fbx(filepath=str(O/'fbx'/f'{name}.fbx'),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
 if hull:bpy.data.objects.remove(hull,do_unlink=True)
 obj.data.calc_loop_triangles()
 manifest.append(dict(name=name,materials=[m.name for m in obj.data.materials],bounds_cm=[round(x*100,3) for x in obj.dimensions],triangles=len(obj.data.loop_triangles),collision=collision))
 return obj

# Reuse the finished car exactly; only assign the actual floor faces their own material.
source_blend=HERE/'source_car.blend'
if not source_blend.exists():source_blend=HERE.parents[1]/'lobby_ux/detail/Lobby_C_Detail.blend'
with bpy.data.libraries.load(str(source_blend),link=False) as (source,target):
 target.objects=['SM_LiftCar_D']
car=target.objects[0];scene.collection.objects.link(car);car.location=(0,0,0)
for i,material in enumerate(car.data.materials):
 if material.name.endswith('.001'):
  original=bpy.data.materials.get(material.name[:-4])
  if original:car.data.materials[i]=original
  else:material.name=material.name[:-4]
floor=mat('LiftFloor_E',(.22,.225,.21),.63)
car.data.materials.append(floor);floor_index=len(car.data.materials)-1
count=0
for poly in car.data.polygons:
 if all(-.00001<=car.data.vertices[v].co.z<=.0051 for v in poly.vertices):
  poly.material_index=floor_index;count+=1
assert count>6,count
finish('SM_LiftCar_D',[car])

mat('LiftCallSteel_E',(.29,.305,.29),.42,.8,kind='metal')
mat('LiftCallFace_E',(.075,.083,.078),.46,.15)
mat('LiftCallGlass_E',(.009,.014,.012),.29,.1)
mat('LiftCallGlow_E',(.36,.30,.20),.5,emit=.2)
mat('LiftCallMark_E',(.59,.61,.56),.5,.4)
p=[]
box(p,'LiftCallGlass_E',(0,1.5,-7.4,7.4,0,58),.45)
box(p,'LiftCallSteel_E',(1.1,2.8,-7,7,.6,57.4),.45)
box(p,'LiftCallGlass_E',(2.81,2.92,-5.8,5.8,40,54),.35)
for z in [3,55]:
 for y in [-5.7,5.7]:
  cyl(p,'LiftCallSteel_E',(2.86,y,z),.27,.12,'X',16)
  box(p,'LiftCallGlass_E',(2.93,2.95,y-.18,y+.18,z-.035,z+.035),0)
finish('SM_LiftHallPanel_E',p)
for up in [True,False]:
 p=[]
 cyl(p,'LiftCallSteel_E',(.3,0,2.45),3.7,.6,'X',48)
 cyl(p,'LiftCallGlow_E',(.66,0,2.45),3.35,.17,'X',48)
 cyl(p,'LiftCallFace_E',(.8,0,2.45),2.93,.24,'X',48)
 # A thick, pressed triangle mark, not a text glyph or a luminous square.
 ztip,zbase=(4,1.4) if up else (.9,3.5)
 coords=[(.94,-1.35,zbase),(.94,1.35,zbase),(.94,0,ztip)]
 if up:coords.reverse()
 mesh=bpy.data.meshes.new('Call arrow');mesh.from_pydata([(x/100,-y/100,z/100) for x,y,z in coords],[],[(0,1,2)]);mesh.update()
 obj=bpy.data.objects.new('Call arrow',mesh);scene.collection.objects.link(obj);obj.data.materials.append(M['LiftCallMark_E']);p.append(obj)
 finish('SM_LiftCallUp_E' if up else 'SM_LiftCallDown_E',p,True)
(O/'manifest.json').write_text(json.dumps(manifest,indent=2))
for i,obj in enumerate([o for o in scene.objects if o.type=='MESH']):obj.location.y+=i*3
bpy.ops.wm.save_as_mainfile(filepath=str(O/'Elevator_Finish.blend'))
print('ELEVATOR_ASSETS',count,'floor faces',[(a['name'],a['triangles']) for a in manifest])
