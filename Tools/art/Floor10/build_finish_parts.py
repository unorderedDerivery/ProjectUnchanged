import bpy,math
from pathlib import Path
root=Path(__file__).resolve().parent;out=root/'models';out.mkdir(exist_ok=True)
def clear():bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
def material(n):return bpy.data.materials.get(n) or bpy.data.materials.new(n)
def export(name):
    bpy.ops.object.select_all(action='SELECT');meshes=[o for o in bpy.context.scene.objects if o.type=='MESH']
    bpy.context.view_layer.objects.active=meshes[0]
    if len(meshes)>1:bpy.ops.object.join()
    obj=bpy.context.object;obj.name=name;bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_ALL',add_leaf_bones=False)

# PVC skirting with a shaped top and a softly projecting toe, 200 x 8 cm.
clear();profile=[(0,0),(.012,0),(.012,.054),(.011,.064),(.007,.074),(.003,.08),(0,.08)]
verts=[(x,y,z) for y in (-1,1) for x,z in profile];n=len(profile)
faces=[]
for i in range(n):j=(i+1)%n;faces.append((i,j,n+j,n+i))
faces.extend([tuple(reversed(range(n))),tuple(range(n,2*n))])
mesh=bpy.data.meshes.new('Shaped PVC profile');mesh.from_pydata(verts,[],faces);mesh.update();o=bpy.data.objects.new('Skirting',mesh);bpy.context.collection.objects.link(o);o.data.materials.append(material('M_F2_Skirting'));export('SM_F10_Baseboard200')

# White foam L corner cover with two pale paper-tape strips; pivot is bottom
# of the inside corner, so the strip can be mirrored for left/right edges.
clear()
def box(n,at,size,mat):
    bpy.ops.mesh.primitive_cube_add(size=1,location=at);o=bpy.context.object;o.name=n;o.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);o.data.materials.append(material(mat));return o
box('Foam side A',(.002,.015,.5),(.004,.03,1),'M_F10_PlugPale')
box('Foam side B',(.015,.002,.5),(.03,.004,1),'M_F10_PlugPale')
for z in (.20,.80):
    box('Tape side A',(.0045,.015,z),(.001,.03,.026),'M_F2_PaperEdge')
    box('Tape side B',(.015,.0045,z),(.03,.001,.026),'M_F2_PaperEdge')
export('SM_F10_CornerGuard')
