import bpy, math, os
from mathutils import Vector, Matrix

OUT = os.path.dirname(os.path.abspath(__file__))
os.makedirs(os.path.join(OUT, 'models'), exist_ok=True)
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)

def material(name, color, metallic=0.0, roughness=0.5, emission=0.0):
    m=bpy.data.materials.new(name); m.diffuse_color=(*color,1); m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF'); p.inputs['Base Color'].default_value=(*color,1)
    p.inputs['Metallic'].default_value=metallic; p.inputs['Roughness'].default_value=roughness
    if emission: p.inputs['Emission Color'].default_value=(*color,1); p.inputs['Emission Strength'].default_value=emission
    return m
steel=material('M_F10_Steel',(.085,.09,.085),.7,.48)
rubber=material('M_F10_Rubber',(.025,.027,.026),.05,.85)
cord=material('M_F10_Cord',(.14,.145,.135),.02,.78)
yellow=material('M_F10_WorkYellow',(.45,.30,.045),.12,.53)
glass=material('M_F10_Lens',(.75,.70,.55),.05,.28,0.35)
metal=material('M_F10_Hardware',(.27,.28,.26),.78,.36)
orange=material('M_F10_ReelOrange',(.48,.19,.035),.08,.58)
white=material('M_F10_PlugPale',(.76,.75,.68),.0,.55)

def finish(obj,name,mat,bevel=0.0):
    obj.name=name; obj.data.materials.append(mat)
    if bevel:
        mod=obj.modifiers.new('Edge highlights','BEVEL'); mod.width=bevel; mod.segments=2
        bpy.context.view_layer.objects.active=obj; bpy.ops.object.modifier_apply(modifier=mod.name)
    return obj
def box(name,loc,dims,mat,bevel=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc); o=bpy.context.object; o.dimensions=dims
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True); return finish(o,name,mat,bevel)
def cyl(name,loc,radius,depth,mat,axis='Z',vertices=20):
    rot={'Z':(0,0,0),'X':(0,math.pi/2,0),'Y':(math.pi/2,0,0)}[axis]
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices,radius=radius,depth=depth,location=loc,rotation=rot)
    return finish(bpy.context.object,name,mat)
def rod(name,a,b,r,mat,vertices=12):
    a,b=Vector(a),Vector(b); d=b-a
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices,radius=r,depth=d.length,location=(a+b)/2)
    o=bpy.context.object; o.rotation_euler=d.to_track_quat('Z','Y').to_euler(); return finish(o,name,mat)
def path(name,points,r,mat):
    cu=bpy.data.curves.new(name,'CURVE'); cu.dimensions='3D'; cu.resolution_u=16; cu.bevel_depth=r; cu.bevel_resolution=2
    s=cu.splines.new('BEZIER'); s.bezier_points.add(len(points)-1)
    for b,p in zip(s.bezier_points,points): b.co=p; b.handle_left_type='AUTO'; b.handle_right_type='AUTO'
    o=bpy.data.objects.new(name,cu); bpy.context.collection.objects.link(o); o.data.materials.append(mat)
    bpy.context.view_layer.objects.active=o; o.select_set(True); bpy.ops.object.convert(target='MESH'); o.select_set(False); return o
def gather_export(name, objects):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects: obj.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.object.join(); obj=bpy.context.object; obj.name=name
    bpy.context.scene.cursor.location=(0,0,0); bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT,'models',name+'.fbx'),use_selection=True,object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_ALL',add_leaf_bones=False)
    obj.select_set(False); return obj

# Ground pivot; head pivot exactly 118 cm above the ground.
stand=[]
stand.append(cyl('Telescopic lower pole',(0,0,.51),.015,1.02,steel))
stand.append(cyl('Telescopic upper pole',(0,0,1.04),.011,.28,steel))
for z in (.30,.70,.93): stand.append(cyl('Collar',(0,0,z),.020,.027,steel))
for a in (0,2*math.pi/3,4*math.pi/3):
    p=(.22*math.cos(a),.22*math.sin(a),.025)
    stand.append(rod('Splayed tube',(.0,.0,.44),p,.0125,steel))
    stand.append(rod('Support strut',(0,0,.25),(.14*math.cos(a),.14*math.sin(a),.16),.005,steel))
    stand.append(cyl('Rubber foot',p,.019,.025,rubber))
for y in (-.105,.105):
    stand.append(box('Yoke side',(0,y,1.18),(.024,.014,.12),steel,.003))
stand.append(box('Yoke crossbar',(0,0,1.125),(.024,.22,.018),steel,.003))
for y in (-.113,.113): stand.append(cyl('Pivot screw',(0,y,1.18),.014,.012,steel,'Y'))
stand_obj=gather_export('SM_WorkLampStand',stand)

head=[]
head.append(box('Housing',(-.015,0,0),(.13,.24,.18),yellow,.009))
head.append(box('Black lens seal',(.052,0,0),(.010,.215,.155),metal,.002))
head.append(box('Lens',(.058,0,0),(.006,.198,.138),glass,.001))
for y in (-.105,.105): head.append(box('Front side rim',(.063,y,0),(.012,.009,.17),metal,.002))
for z in (-.078,.078): head.append(box('Front horizontal rim',(.063,0,z),(.012,.215,.009),metal,.002))
for y in (-.072,-.036,0,.036,.072): head.append(box('Safety cage vertical',(.071,y,0),(.006,.003,.14),metal,.001))
for z in (-.045,0,.045): head.append(box('Safety cage horizontal',(.071,0,z),(.006,.19,.003),metal,.001))
for y in (-.085,-.055,-.025,.005,.035,.065,.095): head.append(box('Rear cooling rib',(-.088,y,0),(.018,.005,.15),metal,.001))
for y in (-.123,.123): head.append(cyl('Hinge',(-.01,y,-.015),.016,.010,metal,'Y'))
head_obj=gather_export('SM_WorkLampHead',head)

# Reel axle is horizontal Y; origin bottom centre; two dark socket recesses visible on +Y face.
reel=[]
def lathe(name, profile, mat, segments=64):
    # Revolve (axial position, radius) around the horizontal Y axle.  Smooth
    # cylinder walls and round the molded transitions without flat facets.
    verts=[]; faces=[]
    for y,r in profile:
        for i in range(segments):
            a=2*math.pi*i/segments
            verts.append((r*math.cos(a),y,.14+r*math.sin(a)))
    for j in range(len(profile)-1):
        for i in range(segments):
            n=(i+1)%segments; faces.append((j*segments+i,j*segments+n,(j+1)*segments+n,(j+1)*segments+i))
    me=bpy.data.meshes.new(name); me.from_pydata(verts,[],faces); me.update()
    ob=bpy.data.objects.new(name,me); bpy.context.collection.objects.link(ob); ob.data.materials.append(mat)
    for p in me.polygons: p.use_smooth=True
    return ob

# A stack of tightly wound cable loops with subtle rounded grooves rather than
# one faceted black cylinder; the radial cross section is continuous geometry.
# Separate interlocking rings give the cable visible seams, without a flat
# striped texture pretending to be a single cylinder.
for i in range(14):
    y=-.084+i*.013
    reel.append(lathe('Wound cable turn',[(y-.0065,.085),(y,.092),(y+.0065,.085)],rubber,20))

# Rounded moulded flanges with a raised outer lip and shallow inset face.
front=[(-.124,.0001),(-.124,.050),(-.120,.065),(-.119,.108),(-.124,.119),(-.121,.129),(-.111,.131),(-.099,.120),(-.099,.091)]
back=[(-y,r) for y,r in reversed(front)]
reel.append(lathe('Front moulded flange',front,orange,32))
reel.append(lathe('Rear moulded flange',back,orange,32))

# Socket on the front face: dark gasket, inset light socket and two dark pin
# openings; the connected plug still sits at the same documented location.
reel.append(cyl('Pale socket rim',(0,-.126,.14),.047,.004,white,'Y',32))
reel.append(cyl('Dark recessed socket',(0,-.129,.14),.041,.004,rubber,'Y',32))
for x in (-.010,.010):
    reel.append(cyl('Recessed socket opening',(x,-.132,.14),.0048,.002,rubber,'Y',20))
for a in (0,2*math.pi/3,4*math.pi/3):
    x=.075*math.cos(a); z=.14+.075*math.sin(a)
    reel.append(cyl('Flange fixing screw',(x,-.1225,z),.0035,.002,rubber,'Y',12))

# Coherent welded frame: two feet, paired uprights, crossbar and carry grip.
# Everything is connected; no isolated rods or floating struts.
for y in (-.14,.14):
    reel.append(rod('Steel base foot',(-.145,y,.015),(.145,y,.015),.0085,rubber,8))
    reel.append(rod('Handle upright',(-.095,y,.015),(-.095,y,.265),.0085,rubber,8))
    if y > 0: reel.append(rod('Rear frame brace',(.10,y,.015),(-.095,y,.23),.006,rubber,8))
reel.append(rod('Carry crossbar',(-.095,-.14,.265),(-.095,.14,.265),.009,rubber,8))
reel.append(rod('Soft carry grip',(-.095,-.050,.265),(-.095,.050,.265),.014,rubber,20))
# Turn the outlet face toward +X, so it can be inspected from the walking path.
turn = Matrix.Rotation(math.pi/2, 4, 'Z')
bpy.context.view_layer.update()
for obj in reel: obj.matrix_world = turn @ obj.matrix_world
reel_obj=gather_export('SM_CableReel',reel)

# Cable meshes: origin at their corresponding starting point, to allow placement independently.
plugged=[path('Connected rubber cable',[(.170,.45,.14),(.20,.43,.07),(.20,.35,.009),(.12,.22,.009),(.04,.08,.009),(0,0,.012)],.006,cord)]
plugged.append(box('Plug inserted in reel',(.143,.45,.14),(.040,.040,.035),white,.006))
plugged.append(cyl('Plug strain relief',(.170,.45,.14),.007,.015,cord,'X'))
plugged_obj=gather_export('SM_LampCable',plugged)
loose=[path('Intact disconnected cable',[(0,0,.012),(.08,.025,.009),(.13,.075,.009),(.12,.13,.012)],.006,cord)]
loose.append(cyl('Plug strain relief',(.12,.138,.015),.007,.014,cord,'Y'))
loose.append(box('Pale unplugged plug',(.12,.162,.018),(.038,.048,.036),white,.007))
for x in (.110,.130): loose.append(rod('Plug pin',(x,.186,.018),(x,.210,.018),.003,metal))
loose_obj=gather_export('SM_LampCableLoose',loose)

# Preview composition is deliberately separate from exported assets.
head_obj.location=(0,0,1.18); reel_obj.location=(0,.45,0); plugged_obj.location=(0,0,0)
plugged_obj.hide_render=True
loose_obj.location=(0,0,0)
floor=box('Preview floor',(0,0,-.03),(4,4,.05),material('PreviewFloor',(.18,.18,.17),0,.8),.01)
world=bpy.context.scene.world; world.color=(.10,.10,.10)
def point_area(name,loc,power,size):
    data=bpy.data.lights.new(name,'AREA'); data.energy=power; data.shape='DISK'; data.size=size
    obj=bpy.data.objects.new(name,data); bpy.context.collection.objects.link(obj); obj.location=loc
    obj.rotation_euler=(Vector((0,-.1,.55))-obj.location).to_track_quat('-Z','Y').to_euler()
point_area('Large softbox',(2,-2,3),450,3); point_area('Rim',(-2,1,2),320,2)
cam_data=bpy.data.cameras.new('Preview'); cam=bpy.data.objects.new('Preview',cam_data); bpy.context.collection.objects.link(cam)
cam.location=(2.3,2.6,1.65); cam.rotation_euler=(Vector((0,.22,.48))-cam.location).to_track_quat('-Z','Y').to_euler(); cam_data.type='ORTHO'; cam_data.ortho_scale=1.85
scene=bpy.context.scene; scene.camera=cam; scene.render.engine='CYCLES'; scene.cycles.samples=24
scene.render.resolution_x=1100; scene.render.resolution_y=900; scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'; scene.render.image_settings.file_format='PNG'; scene.render.filepath=os.path.join(OUT,'lamp_preview.png')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT,'Floor10_WorkLamp.blend'))
bpy.ops.render.render(write_still=True)
# Matching closeups make socket state and the intact lead reviewable.
cam.location=(1.25,1.35,.85); cam.rotation_euler=(Vector((0,.28,.12))-cam.location).to_track_quat('-Z','Y').to_euler(); cam_data.ortho_scale=.95
scene.render.filepath=os.path.join(OUT,'plug_unplugged.png'); bpy.ops.render.render(write_still=True)
loose_obj.hide_render=True; plugged_obj.hide_render=False
scene.render.filepath=os.path.join(OUT,'plug_connected.png'); bpy.ops.render.render(write_still=True)
