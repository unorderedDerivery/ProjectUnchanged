import bpy, math, random, json
from pathlib import Path
from mathutils import Vector
ROOT=Path(r'C:/Users/c9606/Documents/Codex/2026-10-28/a/floor78_1130')
source=(ROOT/'build_assets.py').read_text(encoding='utf-8')
exec(source.split('# Paired conduits')[0])
OUT=ROOT/'rework_1201'/'models'; OUT.mkdir(parents=True,exist_ok=True)
random.seed(781201)
wood=material('M_F78_WornWood',(.24,.19,.135),0,.88)
ply=material('M_F78_PlywoodEdge',(.30,.25,.18),0,.92)
cement=material('M_F78_DryConcrete',(.27,.27,.245),0,.96)
cement2=material('M_F78_DryConcreteVar',(.23,.23,.21),0,.96)
red=material('M_F78_AlarmRedV2',(.48,.015,.012),0,.82)
silver=material('M_F78_NailSilver',(.56,.57,.55),.8,.46)
blue=material('M_F78_BluePilotLens',(.035,.15,.36),0,.3)
amber=material('M_F78_AmberLampLens',(.65,.30,.075),0,.45)
steel=material('M_F78_LiftSteelV2',(.24,.255,.25),.63,.68)
sheet=material('M_F78_SheetMetalV2',(.19,.20,.19),.62,.78)
rust=material('M_F78_SheetRustV2',(.21,.115,.072),.25,.87)

# Floor 7's usable height is 220cm; the 140cm-wide frame stops at 219cm
# while leaving the existing 210cm-high doors and safety tape unobstructed.
p=[]
for x in [-.635,.635]:
    p.append(cube('Lift jamb',(x,-.012,1.06),(.13,.085,2.12),steel,.002))
    p.append(cube('Jamb inset edge',(x+(.062 if x<0 else -.062),-.057,1.06),(.006,.008,2.12),dark,.001))
p.append(cube('Lintel',(0,-.012,2.155),(1.4,.085,.07),steel,.002))
p.append(cube('Display recess',(0,-.059,2.158),(.25,.008,.040),dark,.001))
p.append(cube('Sill',(0,-.018,.008),(1.11,.10,.016),steel,.001))
frame=finish('SM_F78_LiftFrame_V2',p)

# Deep red enamel, dark backing and an independent blue pilot lens.
p=[cylinder('Bell backing',(0,-.012,0),.10,.024,dark,(math.pi/2,0,0),40),
   uv_sphere('Red enamel gong',(0,-.035,0),(.095,.025,.095),red),
   cylinder('Center screw',(0,-.061,0),.006,.004,silver,(math.pi/2,0,0),16),
   cube('Pilot mounting',(0,-.017,.125),(.050,.033,.040),dark,.002),
   uv_sphere('Blue pilot lens',(0,-.036,.128),(.018,.014,.018),blue)]
bell=finish('SM_F78_AlarmBellBlue_V2',p)

# An exposed L bracket rises above the shade and joins a broad wall plate.
p=[cube('Wall plate',(0,-.011,.055),(.12,.022,.16),dark,.003)]
for x in [-.042,.042]:
 for z in [0.0,.11]:p.append(cylinder('Mount bolt',(x,-.024,z),.004,.004,silver,(math.pi/2,0,0),12))
p.append(cube('Horizontal support',(0,-.133,.119),(.035,.235,.035),metal,.003))
p.append(cube('Downturned support',(0,-.235,.083),(.035,.035,.085),metal,.003))
bpy.ops.mesh.primitive_cone_add(vertices=48,radius1=.15,radius2=.052,depth=.105,location=(0,-.22,-.045))
shade=bpy.context.object;shade.name='Sodium lamp shade';shade.data.materials.append(dark);p.append(shade)
p.append(uv_sphere('Amber diffuser',(0,-.22,-.102),(.112,.112,.025),amber))
lamp=finish('SM_F78_SodiumWallLamp_V2',p)

# Separate visible block pallet, flat plywood and ribbed sheet stock.
p=[]
for y in [-.78,0,.78]:p.append(cube('Pallet bearer',(0,y,.045),(1.90,.09,.09),wood,.003))
for x in [-.84,-.56,-.28,0,.28,.56,.84]:p.append(cube('Pallet plank',(x,0,.105),(.22,1.90,.03),wood,.003))
for row in range(3):
 for ix in range(2):
  for iy in range(3):
   if row==2 and ix==1 and iy==2:continue
   cx=-.66+ix*.405;cy=-.62+iy*.21;z=.12+row*.20
   m=cement if (ix+iy+row)%2 else cement2
   p.append(cube('Block front',(cx,cy-.087,z+.095),(.385,.022,.19),m,.002))
   p.append(cube('Block rear',(cx,cy+.087,z+.095),(.385,.022,.19),m,.002))
   for dx in [-.181,0,.181]:p.append(cube('Block web',(cx+dx,cy,z+.095),(.022,.152,.19),m,.002))
for i in range(5):
 p.append(cube('Plywood stack',(.45,-.35,.13+i*.019),(.80,.95,.016),ply,.001))
for x in [.15,.74]:p.append(cube('Bundle band',(x,-.35,.23),(.025,.96,.008),dark,.001))
# Vertical corrugated panels at the back, sloping slightly without hiding blocks.
for j in range(3):
 verts=[]; faces=[]; nx=40; nz=8
 for iz in range(nz+1):
  z=.13+iz*(.97/nz)
  for ix in range(nx+1):
   x=-.87+j*.57+ix*(.54/nx)
   y=.65+(z-.13)*.20+j*.014+.012*math.sin(ix*math.pi/2)
   verts.append((x,y,z))
 for iz in range(nz):
  for ix in range(nx):
   a=iz*(nx+1)+ix;faces.append((a,a+1,a+nx+2,a+nx+1))
 me=bpy.data.meshes.new('Ribbed galvanized sheet');me.from_pydata(verts,[],faces);me.update()
 ob=bpy.data.objects.new('Corrugated metal sheet',me);bpy.context.collection.objects.link(ob);me.materials.append(sheet);me.materials.append(rust)
 for poly in me.polygons:poly.material_index=1 if random.random()<.06 else 0
 so=ob.modifiers.new('Sheet thickness','SOLIDIFY');so.thickness=.003;bpy.context.view_layer.objects.active=ob;bpy.ops.object.modifier_apply(modifier=so.name);p.append(ob)
heap=finish('SM_F78_MaterialPile_V2',p)

objects=[frame,bell,lamp,heap]
manifest=[{'name':o.name,'bounds_cm':[round(v*100,2) for v in o.dimensions],'slots':[s.material.name for s in o.material_slots]} for o in objects]
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
frame.location=(-2.2,0,0);bell.location=(-.85,0,1.48);lamp.location=(.15,0,1.65);heap.location=(1.45,-1.0,0)
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Floor78_RequestedFixes.blend'))
wall=material('Preview_wall',(.30,.29,.265),0,.93);floor=material('Preview_floor',(.15,.145,.13),0,.95)
cube('Preview wall',(0,.1,1.1),(6.5,.2,2.2),wall);cube('Preview floor',(0,-1,-.04),(6.5,3,.08),floor)
def area(loc,power,size,target):
 bpy.ops.object.light_add(type='AREA',location=loc);o=bpy.context.object;o.data.energy=power;o.data.size=size;o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
area((0,-4,3.5),300,4,(0,0,.9))
bpy.ops.object.camera_add(location=(3,-8,2.8));cam=bpy.context.object;cam.rotation_euler=(Vector((0,0,.9))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=6.5
scene=bpy.context.scene;scene.camera=cam;scene.render.engine='CYCLES';scene.cycles.samples=16;scene.render.threads_mode='FIXED';scene.render.threads=2
scene.render.resolution_x=1400;scene.render.resolution_y=800;scene.render.resolution_percentage=100
scene.render.filepath=str(ROOT/'rework_1201'/'preview.png');bpy.ops.render.render(write_still=True)
print('F78_REQUESTED_FIXES_OK',json.dumps(manifest))
