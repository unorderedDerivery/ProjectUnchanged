"""Authored construction details in UE centimetres; no paid generation."""
import bpy, math, random, json
from pathlib import Path
from mathutils import Vector
O=Path(__file__).resolve().parent
(O/'fbx').mkdir(exist_ok=True)
random.seed(73)
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
S=bpy.context.scene;S.unit_settings.system='METRIC'
S.render.engine='CYCLES';S.cycles.samples=24;S.cycles.use_denoising=True
S.render.resolution_x=1400;S.render.resolution_y=1100;S.render.resolution_percentage=100
S.world.color=(.12,.12,.12);S.view_settings.view_transform='AgX'
M={};specs=[];assets={};manifest=[]
def mat(k,c,r,metal=0,texture=None,emit=0):
 m=bpy.data.materials.new('M_Lobby_'+k+'_E');m.use_nodes=True;m.diffuse_color=(*c,1)
 p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=r;p.inputs['Metallic'].default_value=metal
 if emit:p.inputs['Emission Color'].default_value=(*c,1);p.inputs['Emission Strength'].default_value=emit
 if texture:
  n=m.node_tree.nodes.new('ShaderNodeTexNoise');n.inputs['Scale'].default_value=texture;n.inputs['Detail'].default_value=2
  ramp=m.node_tree.nodes.new('ShaderNodeValToRGB');ramp.color_ramp.elements[0].color=(*[v*.8 for v in c],1);ramp.color_ramp.elements[1].color=(*[v*1.08 for v in c],1)
  m.node_tree.links.new(n.outputs['Fac'],ramp.inputs[0]);m.node_tree.links.new(ramp.outputs[0],p.inputs['Base Color'])
  b=m.node_tree.nodes.new('ShaderNodeBump');b.inputs['Strength'].default_value=.14;b.inputs['Distance'].default_value=.00025
  m.node_tree.links.new(n.outputs['Fac'],b.inputs['Height']);m.node_tree.links.new(b.outputs[0],p.inputs['Normal'])
 M[k]=m;specs.append(dict(name=m.name,color=c,roughness=r,metallic=metal,texture_scale=texture,emission=emit))
mat('Skirting',(.105,.112,.106),.49,texture=160)
mat('Joint',(.075,.078,.071),.83)
mat('CeilingTrim',(.58,.565,.51),.83,texture=190)
mat('Enamel',(.33,.365,.35),.48,texture=250)
mat('Steel',(.40,.43,.42),.28,.8,texture=340)
mat('Rubber',(.022,.027,.025),.83)
mat('Ivory',(.66,.64,.56),.57)
mat('Tube',(.76,.79,.73),.32,emit=.8)
mat('Cotton',(.48,.46,.37),.97,texture=380)
mat('Blue',(.035,.075,.10),.71)
mat('Bristle',(.12,.13,.10),.94)
mat('Cloth',(.23,.28,.25),.94,texture=250)
def uv(o):
 u=o.data.uv_layers.new(name='UVMap') if not o.data.uv_layers else o.data.uv_layers[0]
 for f in o.data.polygons:
  a=max(range(3),key=lambda a:abs(f.normal[a]))
  for i in f.loop_indices:
   v=o.data.vertices[o.data.loops[i].vertex_index].co
   u.data[i].uv=(v.y,v.z) if a==0 else ((v.x,v.z) if a==1 else(v.x,v.y))
def box(p,k,b,bevel=.15):
 x0,x1,y0,y1,z0,z1=b
 bpy.ops.mesh.primitive_cube_add(size=1,location=((x0+x1)/200,-(y0+y1)/200,(z0+z1)/200));o=bpy.context.object;o.scale=((x1-x0)/100,(y1-y0)/100,(z1-z0)/100)
 bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);o.data.materials.append(M[k])
 if bevel:
  m=o.modifiers.new('Rolled and eased edges','BEVEL');m.width=bevel/100;m.segments=3;bpy.ops.object.modifier_apply(modifier=m.name)
 uv(o);p.append(o);return o
def cyl(p,k,l,r,d,axis='Z',verts=32):
 bpy.ops.mesh.primitive_cylinder_add(vertices=verts,radius=r/100,depth=d/100,location=(l[0]/100,-l[1]/100,l[2]/100));o=bpy.context.object
 if axis=='X':o.rotation_euler[1]=math.pi/2
 if axis=='Y':o.rotation_euler[0]=math.pi/2
 bpy.ops.object.transform_apply(location=False,rotation=True,scale=True);o.data.materials.append(M[k])
 for f in o.data.polygons:f.use_smooth=len(f.vertices)==4
 uv(o);p.append(o);return o
def curve(p,k,points,r=.2,res=3):
 c=bpy.data.curves.new('formed','CURVE');c.dimensions='3D';c.resolution_u=6;c.bevel_depth=r/100;c.bevel_resolution=res
 sp=c.splines.new('BEZIER');sp.bezier_points.add(len(points)-1)
 for bp,q in zip(sp.bezier_points,points):bp.co=(q[0]/100,-q[1]/100,q[2]/100);bp.handle_left_type='AUTO';bp.handle_right_type='AUTO'
 o=bpy.data.objects.new('formed',c);bpy.context.collection.objects.link(o);o.data.materials.append(M[k]);bpy.context.view_layer.objects.active=o;o.select_set(True);bpy.ops.object.convert(target='MESH');o=bpy.context.object;o.select_set(False);uv(o);p.append(o);return o
def lathe(p,k,profile,centre=(0,0),n=64):
 v=[];f=[]
 for r,z in profile:
  for i in range(n):a=math.tau*i/n;v.append(((centre[0]+r*math.cos(a))/100,-(centre[1]+r*math.sin(a))/100,z/100))
 for j in range(len(profile)-1):
  for i in range(n):a=j*n+i;b=j*n+(i+1)%n;f.append((a+n,b+n,b,a))
 me=bpy.data.meshes.new('spun');me.from_pydata(v,[],f);me.update();o=bpy.data.objects.new('spun',me);bpy.context.collection.objects.link(o);o.data.materials.append(M[k])
 for face in me.polygons:face.use_smooth=True
 uv(o);p.append(o);return o
def finish(n,p,collision=False):
 bpy.ops.object.select_all(action='DESELECT')
 for o in p:o.select_set(True)
 bpy.context.view_layer.objects.active=p[0];bpy.ops.object.join();o=bpy.context.object;o.name=n;S.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
 # Weighted corner normals preserve broad planar surfaces next to small roundovers.
 o.data.calc_loop_triangles();assets[n]=o
 bpy.ops.export_scene.fbx(filepath=str(O/'fbx'/(n+'.fbx')),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
 manifest.append(dict(name=n,bounds_cm=[round(x*100,3) for x in o.dimensions],triangles=len(o.data.loop_triangles),materials=[m.name for m in o.data.materials],collision=collision))
 return o

# Exact perimeter, split at the entrance, stairs, office door and elevator recess.
# Each segment is a finish slab, with 2mm joints and a small manufactured chamfer.
walls=[('X',0,1400,500,-1),('X',0,210,-500,1),('X',390,1400,-500,1),
 ('Y',-500,-120,0,1),('Y',120,500,0,1),('X',0,210,-120,-1),('X',0,210,120,1),
 ('Y',-500,195,1400,-1),('Y',305,400,1400,-1),('Y',400,500,1380,-1),('X',1380,1400,400,-1),
 ('Y',-500,-160,930,-1),('Y',-500,-180,950,1),
 ('X',930,1100,-160,1),('X',1210,1400,-160,1),('X',950,1100,-180,-1),('X',1210,1400,-180,-1)]
p=[]
for axis,a,b,pos,side in walls:
 count=math.ceil((b-a)/60);step=(b-a)/count
 for i in range(count):
  lo=a+i*step+.12;hi=a+(i+1)*step-.12;depth=sorted([pos,pos+side*1.8])
  bounds=(lo,hi,*depth,.25,12.25) if axis=='X' else (*depth,lo,hi,.25,12.25)
  box(p,'Skirting',bounds,.15)
 # Fine top caulk line, not another painted stripe.
 d=sorted([pos+side*.05,pos+side*.4])
 box(p,'Joint',(a,b,*d,12.24,12.48) if axis=='X' else (*d,a,b,12.24,12.48),.06)
finish('SM_LobbySkirting_E',p)

# Plain ceiling/wall junction trim: no decorative cornice or office tile grid.
p=[]
for axis,a,b,pos,side in walls:
 d=sorted([pos,pos+side*2.4]);box(p,'CeilingTrim',(a,b,*d,231.8,235) if axis=='X' else (*d,a,b,231.8,235),.18)
# The head of a door remains solid wall: the ceiling junction continues over it.
for b in [(210,390,-500,-497.6,231.8,235),(1397.6,1400,195,305,231.8,235),
          (1100,1210,-160,-157.6,231.8,235),(1100,1210,-182.4,-180,231.8,235),
          (210,212.4,-120,120,231.8,235)]:box(p,'CeilingTrim',b,.18)
finish('SM_LobbyCeilingTrim_E',p)

# Real folded tray, ballast cover, end sockets, clips and two frosted tubes.
p=[]
box(p,'Ivory',(-62,62,-9,9,-1.3,0),.25)
box(p,'Ivory',(-61,61,-8.3,8.3,-2.6,-1.1),.25)
for y in [-8.5,8.5]:box(p,'Ivory',(-61,61,y-.35,y+.35,-4,-1),.18)
for x in [-61,61]:box(p,'Ivory',(x-.35,x+.35,-8.3,8.3,-4,-1),.18)
box(p,'Ivory',(-54,54,-1.6,1.6,-3.5,-2.2),.22)
for y in [-4.6,4.6]:
 cyl(p,'Tube',(0,y,-4.9),1.25,112,'X',32)
 for x in [-56.5,56.5]:
  cyl(p,'Steel',(x,y,-4.9),1.29,1.3,'X',32)
  box(p,'Ivory',(x-1.7,x+1.7,y-1.8,y+1.8,-6.4,-2.5),.45)
for x in [-49,49]:cyl(p,'Steel',(x,0,-3.6),.32,.18,'Z',16)
finish('SM_LobbyFluorescent_E',p)

# A shallow office-only utility cupboard; manufactured steel shell and open service bay.
p=[]
box(p,'Enamel',(0,1.0,-32,32,4,174),.2)
for y in [-32,32]:box(p,'Enamel',(0,35,y-.5,y+.5,4,174),.24)
for z in [4,173]:box(p,'Enamel',(0,35,-32,32,z,z+1),.22)
box(p,'Rubber',(2,33,-30,30,0,4),.4)
for y in [-30.5,30.5]:box(p,'Enamel',(33,35,y-.9,y+.9,5,173),.18)
# Narrow closed compartment on left; tall hanging bay on right. Folded seams, recessed handle, vents.
box(p,'Enamel',(33.6,34.5,-30,-11,5.8,171.8),.3)
box(p,'Rubber',(34.6,34.75,-16.4,-13.7,85,99),.5)
curve(p,'Steel',[(35,-15,87),(37,-15,89),(37,-15,96),(35,-15,98)],.48)
for z in [18,21,24,148,151,154]:box(p,'Rubber',(34.53,34.59,-27,-17,z,z+.5),.08)
box(p,'Enamel',(2,34,-10.6,-9.6,5,173),.16)
box(p,'Enamel',(2,33,-9,30,148,149),.16)
# Shelf brackets and screw heads.
for y in [-6,27]:
 box(p,'Steel',(1.2,3,y-.9,y+.9,136,148),.12);box(p,'Steel',(1.2,23,y-.9,y+.9,146.6,147.8),.12)
 cyl(p,'Steel',(2.1,y,140),.32,.15,'X',12)
box(p,'Steel',(1,3,-6,28,136,141),.2)
for y in [1,20]:
 curve(p,'Steel',[(2,y,139),(8,y,139),(10,y,137),(8,y,135)],.42)
 cyl(p,'Rubber',(8.6,y,136.8),1.2,2,'Y',24)
# Mop head connected to its shaft; supple, hanging cotton loops instead of rigid blocks.
cyl(p,'Steel',(12,1,88),.72,100,'Z',28)
cyl(p,'Blue',(12,1,132),1.04,16,'Z',28)
cyl(p,'Blue',(12,1,139.8),1.15,.7,'Z',28)
cyl(p,'Blue',(12,1,37),1.35,5,'Z',28)
box(p,'Blue',(9.4,14.6,-6,8,33.7,36.2),.7)
for i in range(66):
 y=random.uniform(-5.1,7.1);x=random.uniform(10,14)
 z=random.uniform(8.6,13.5);bend=random.uniform(-2.5,2.5)
 curve(p,'Cotton',[(x,y,34),(x+.9,y+bend*.35,28),(x+1.1+random.uniform(-1,1),y+bend,18),(x+1.8,y+bend,z),(x+2.5,y+bend*.7,z+1),(x+2.2,y+.6,29),(x+.6,y+.4,34)],random.uniform(.14,.21),1)
# Broom with rounded socket, thin shaft and densely packed tapering bristles.
cyl(p,'Steel',(11,21,91),.65,97,'Z',24);cyl(p,'Blue',(11,21,134),.87,11,'Z',24)
box(p,'Blue',(8.7,13.5,13,29,39,43),.65);cyl(p,'Blue',(11,21,44),1.1,4,'Z',24)
for i in range(82):
 y=13.6+(i%28)*.55;x=9.3+(i//28)*1.3
 curve(p,'Bristle',[(x,y,39.3),(x+.5,y,34),(x+1,y+(y-21)*.12,28+random.uniform(-.6,.6))],.07,0)
# Shallow removable galvanized drip tray, visibly hollow with rolled perimeter.
box(p,'Steel',(5,31,-7,29,5.3,5.8),.18)
for y in [-7,29]:box(p,'Steel',(5,31,y-.35,y+.35,5.5,7.4),.25)
for x in [5,31]:box(p,'Steel',(x-.35,x+.35,-7,29,5.5,7.4),.25)
# Two folded cloths with a rolled fold and stitched edges, not stacked cubes.
for j in range(2):
 z=149.6+j*2.3
 box(p,'Cloth',(8,29,-3,24,z,z+1.5),.7)
 curve(p,'Cloth',[(29,-2,z+.6),(29,8,z+.75),(29,23,z+.6)],.75,3)
 for y in [-2,23]:curve(p,'Cotton',[(9,y,z+1.45),(19,y,z+1.45),(27,y,z+1.45)],.045,0)
finish('SM_OfficeCleaningCupboard_E',p,True)

# Formed round pedal bin: tapered body, rolled mouth, crowned lid, hinge and foot pedal.
p=[]
lathe(p,'Enamel',[(11.8,2),(12.5,2.3),(12.8,3),(13.7,32.5),(13.8,33.2),(13.6,33.7),(13.2,33.8),(13,33.2),(12.9,32.6),(12,3.2),(0,3.2)])
lathe(p,'Rubber',[(11.6,.3),(12.4,.3),(12.8,.8),(12.8,2.5),(12.5,3),(11.6,3)])
lathe(p,'Steel',[(13.7,33),(14.1,33.4),(14.2,33.8),(14.1,34.1),(13.8,34.2),(13.5,33.8)])
lathe(p,'Enamel',[(0,36),(8,35.9),(12.7,35.2),(14.1,34.5),(14.5,34),(14.5,33.3),(14.3,33.1),(13.7,33.2),(13.5,34),(0,35.1)])
box(p,'Rubber',(11.5,17.5,-4,4,1,2.5),.7)
box(p,'Steel',(11.7,17.1,-3.6,3.6,2.4,2.7),.4)
for y in [-2,-1,0,1,2]:box(p,'Rubber',(12.4,16.5,y-.12,y+.12,2.7,2.85),.08)
box(p,'Enamel',(-15,-12,-3.1,3.1,29,35),.6);cyl(p,'Steel',(-14.5,0,34),.8,7,'Y',24)
curve(p,'Steel',[(-12,0,3),(-13.7,0,20),(-13.7,0,30)],.3)
finish('SM_OfficePedalBin_E',p,True)

# Close the 21cm-wide gaps between elevator frame piers and existing side walls.
# Jamb cladding uses the same painted wall family, leaving the moving aperture untouched.
p=[]
for side in [-1,1]:
 a,b=sorted([side*99,side*120]);box(p,'CeilingTrim',(209.7,211,a,b,0,235),.15)
finish('SM_LobbyLiftReturns_E',p)

(O/'materials.json').write_text(json.dumps(specs,indent=2))
(O/'manifest.json').write_text(json.dumps({'assets':manifest},indent=2))
# Editable source and honest studio preview of the constructed objects.
for n,o in assets.items():o.hide_render=True
cup=assets['SM_OfficeCleaningCupboard_E'];bn=assets['SM_OfficePedalBin_E'];lamp=assets['SM_LobbyFluorescent_E']
for o in [cup,bn,lamp]:o.hide_render=False
bn.location=(.60,-.52,0);lamp.location=(.30,-.15,1.98)
floor=[];box(floor,'CeilingTrim',(-40,110,-100,80,-5,-1),.1)
def aim(o,target):o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
for loc,power,size in [((2.5,-3,4),450,3),((-2,1,3),250,2),((.5,2,2.8),200,2)]:
 bpy.ops.object.light_add(type='AREA',location=loc);l=bpy.context.object;l.data.energy=power;l.data.shape='DISK';l.data.size=size;aim(l,(.25,0,.9))
bpy.ops.object.camera_add(location=(3.65,-2.15,2.05));cam=bpy.context.object;aim(cam,(.32,-.12,1.01));cam.data.lens=47;S.camera=cam
bpy.ops.wm.save_as_mainfile(filepath=str(O/'LobbyFinish_E.blend'))
S.render.filepath=str(O/'constructed_assets.png');bpy.ops.render.render(write_still=True)
print('FINISH_AUTHORED',len(manifest),sum(x['triangles'] for x in manifest),flush=True)
