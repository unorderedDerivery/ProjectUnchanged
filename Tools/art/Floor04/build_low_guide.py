import bpy, math, json
from pathlib import Path
O=Path(r'C:/Users/c9606/Desktop/unreal/ProjectUnchanged/Tools/art/Floor04')
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
bpy.context.preferences.filepaths.save_version=0
bpy.context.scene.unit_settings.system='METRIC'
def mat(name):
 m=bpy.data.materials.new(name);m.use_nodes=True;return m
frame=mat('M_F4_GuideHousing'); glass=mat('M_F4_GuideGlass'); screw=frame
objs=[]
def box(name,center,dims,material,bevel):
 bpy.ops.mesh.primitive_cube_add(size=1,location=center);o=bpy.context.object;o.name=name;o.dimensions=dims;bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);o.data.materials.append(material)
 if bevel:
  mod=o.modifiers.new('Soft manufactured edges','BEVEL');mod.width=bevel;mod.segments=3;bpy.context.view_layer.objects.active=o;bpy.ops.object.modifier_apply(modifier=mod.name)
 objs.append(o);return o
def bolt(y):
 bpy.ops.mesh.primitive_cylinder_add(vertices=20,radius=.004,depth=.002,location=(.022,y,0),rotation=(0,math.pi/2,0));o=bpy.context.object;o.data.materials.append(screw);objs.append(o)
# Wall contact at local X=0; 18 x 9 cm painted metal face with inset translucent cover.
box('Backplate',(0.008,0,0),(.016,.18,.09),frame,.003)
box('Raised bezel',(.017,0,0),(.004,.145,.062),frame,.002)
box('Frosted diffuser',(.020,0,0),(.002,.122,.043),glass,.001)
bolt(-.079);bolt(.079)
bpy.ops.object.select_all(action='DESELECT')
for o in objs:o.select_set(True)
bpy.context.view_layer.objects.active=objs[0];bpy.ops.object.join();o=bpy.context.object;o.name='SM_F4_LowGuide'
bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
bpy.ops.wm.save_as_mainfile(filepath=str(O/'Floor04_LowGuide.blend'))
bpy.ops.export_scene.fbx(filepath=str(O/'fbx/SM_F4_LowGuide.fbx'),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
print('F4_MODEL',json.dumps({'dimensions_cm':[round(v*100,2) for v in o.dimensions],'materials':[m.name for m in o.data.materials]}))
