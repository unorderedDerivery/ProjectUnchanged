import bpy, math, random, json
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / 'models'
OUT.mkdir(parents=True, exist_ok=True)
random.seed(78)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.preferences.filepaths.save_version = 0

def material(name, color, metallic=0.0, rough=.8):
    m = bpy.data.materials.new(name); m.diffuse_color = (*color,1); m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*color,1)
    p.inputs['Metallic'].default_value=metallic
    p.inputs['Roughness'].default_value=rough
    return m

metal=material('M_F78_AgedMetal',(.21,.215,.19),.7,.58)
dark=material('M_F78_DarkFittings',(.075,.073,.06),.55,.66)
glass=material('M_F78_Diffuser',(.65,.62,.51),0,.45)
mortar=material('M_F78_Mortar',(.24,.22,.19),0,.95)
bricks=[material('M_F78_Brick_%02d'%i,c,0,.87) for i,c in enumerate([(.28,.13,.085),(.32,.15,.10),(.25,.115,.075),(.31,.17,.115),(.23,.105,.075)])]

# A shared scanned clay texture gives the brickwork pores and a dry, aged surface.
# These Blender nodes are a preview; the accompanying image must be imported and
# wired as a material in Unreal, since FBX does not carry this node graph.
brick_image=bpy.data.images.load(str(ROOT/'textures'/'T_F78_Brick.png'),check_existing=True)
brick_image.pack()
for m in bricks:
    nt=m.node_tree; bs=nt.nodes.get('Principled BSDF')
    tex=nt.nodes.new('ShaderNodeTexImage');tex.image=brick_image
    mix=nt.nodes.new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.inputs[0].default_value=.45
    mix.inputs[2].default_value=bs.inputs['Base Color'].default_value
    nt.links.new(tex.outputs['Color'],mix.inputs[1]);nt.links.new(mix.outputs[0],bs.inputs['Base Color'])
    noise=nt.nodes.new('ShaderNodeTexNoise');noise.inputs['Scale'].default_value=85
    bump=nt.nodes.new('ShaderNodeBump');bump.inputs['Strength'].default_value=.18;bump.inputs['Distance'].default_value=.0015
    nt.links.new(noise.outputs['Fac'],bump.inputs['Height']);nt.links.new(bump.outputs['Normal'],bs.inputs['Normal'])

def cube(name, loc, size, mat, bevel=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc); o=bpy.context.object; o.name=name
    o.dimensions=size; bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    o.data.materials.append(mat)
    if bevel:
        mod=o.modifiers.new('Worn edges','BEVEL'); mod.width=bevel; mod.segments=2
        bpy.context.view_layer.objects.active=o; bpy.ops.object.modifier_apply(modifier=mod.name)
    return o

def cylinder(name,loc,radius,depth,mat,rotation=(0,0,0),vertices=16):
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices,radius=radius,depth=depth,location=loc,rotation=rotation)
    o=bpy.context.object; o.name=name; o.data.materials.append(mat)
    for f in o.data.polygons: f.use_smooth=True
    return o

def uv_sphere(name,loc,scale,mat):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32,ring_count=16,location=loc); o=bpy.context.object; o.name=name
    o.scale=scale; bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    o.data.materials.append(mat)
    for f in o.data.polygons: f.use_smooth=True
    return o

def curve_path(name, points, rad, mat):
    c=bpy.data.curves.new(name,'CURVE');c.dimensions='3D';c.resolution_u=2;c.bevel_depth=rad;c.bevel_resolution=2
    s=c.splines.new('POLY');s.points.add(len(points)-1)
    for p,co in zip(s.points,points):p.co=(*co,1)
    ob=bpy.data.objects.new(name,c);bpy.context.collection.objects.link(ob);ob.data.materials.append(mat)
    bpy.ops.object.select_all(action='DESELECT');ob.select_set(True);bpy.context.view_layer.objects.active=ob
    bpy.ops.object.convert(target='MESH');return bpy.context.object

def finish(name, parts):
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:o.select_set(True)
    bpy.context.view_layer.objects.active=parts[0];bpy.ops.object.join()
    ob=bpy.context.object;ob.name=name
    bpy.context.scene.cursor.location=(0,0,0);bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,apply_scale_options='FBX_SCALE_ALL',axis_forward='X',axis_up='Z',bake_space_transform=True,mesh_smooth_type='FACE',add_leaf_bones=False)
    return ob

# Paired conduits use a wall-referenced origin: the rear fixing plane is Y=0.
p=[]
for z in [-.035,.035]:
    p.append(cylinder('Conduit', (0,-.032,z), .011, 2.0, metal,(0,math.pi/2,0),20))
    for x in [-.75,0,.75]:
        p.append(cube('Fixing foot',(x,-.006,z),(.05,.012,.037),metal,.002))
        p.append(cylinder('Pipe clamp',(x,-.032,z),.015,.014,dark,(0,math.pi/2,0),20))
        for dz in [-.014,.014]:
            p.append(cylinder('Fixing screw',(x,-.013,z+dz),.003,.002,dark,(math.pi/2,0,0),8))
conduit=finish('SM_F78_Conduit200',p)

# Low-profile oval bulkhead: metal back, frosted diffuser and a proper wire cage.
p=[]
p.append(uv_sphere('Back plate',(0,-.014,0),(.150,.014,.085),dark))
p.append(uv_sphere('Light lens',(0,-.036,0),(.123,.026,.065),glass))
for x in [-.06,0,.06]:
    pts=[]
    for j in range(25):
        t=math.pi*j/24
        pts.append((x,-.038-.025*math.sin(t),.069*math.cos(t)))
    p.append(curve_path('Cage cross',pts,.0027,metal))
for z in [-.032,.032]:
    pts=[]
    for j in range(33):
        t=math.pi*j/32
        pts.append((.129*math.cos(t),-.038-.024*math.sin(t),z))
    p.append(curve_path('Cage horizontal',pts,.0027,metal))
for x in [-.135,.135]:p.append(uv_sphere('Mount bolt',(x,-.021,0),(.004,.003,.004),metal))
lamp=finish('SM_F78_BulkheadLight',p)

# Bricked-up 8F doorway, geometry in metres, lower centre origin.
p=[cube('Recessed mortar backing',(0,.006,1.05),(1.10,.04,2.10),mortar,.001)]
# Dry hand-laid masonry: keep load-bearing courses readable, but vary brick
# length, joint width, edges, and relief within restrained real-world tolerances.
zbase=.012; row=0
while zbase < 2.065:
    brick_h=min(random.uniform(.052,.064),2.068-zbase)
    if brick_h < .025: break
    x=-.548-(.08 if row%2 else 0)-random.uniform(0,.025)
    while x<.548:
        length=random.uniform(.165,.225)
        gap=random.uniform(.004,.011)
        left=max(-.518,x+gap/2);right=min(.518,x+length-gap/2)
        if right-left>.025:
            brick=cube('Individual brick',((left+right)/2,-.016+random.uniform(-.003,.003),zbase+brick_h/2+random.uniform(-.001,.001)),(right-left,.027,brick_h-random.uniform(.001,.003)),random.choice(bricks),random.uniform(.001,.0025))
            brick.rotation_euler.y=random.uniform(-.004,.004)
            p.append(brick)
        x+=length
    zbase+=brick_h+random.uniform(.005,.010);row+=1
# A narrow surviving metal door jamb makes this read as a sealed opening.
for x in [-.535,.535]:
    p.append(cube('Old metal door jamb',(x,-.032,1.05),(.03,.035,2.10),dark,.002))
p.append(cube('Old metal door lintel',(0,-.032,2.085),(1.10,.035,.03),dark,.002))
bricked=finish('SM_F78_BrickedDoor_V2',p)

# Save a named asset file with visible examples; all FBXs were exported at their own origin.
conduit.location=(-1.05,0,1.83)
lamp.location=(.25,0,1.65)
bricked.location=(1.22,0,0)
for ob in (conduit,lamp,bricked):ob.hide_render=False
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Floor78_Assets_V2.blend'))

# Non-exported studio context, readable at realistic scale.
wall=material('Preview_wall',(.34,.32,.27),0,.9)
wall_low=material('Preview_wall_lower',(.10,.14,.12),0,.9)
floor=material('Preview_floor',(.16,.15,.13),0,.95)
cube('PREVIEW upper wall',(0,.10,1.65),(4.8,.20,1.10),wall)
cube('PREVIEW lower wall',(0,.10,.55),(4.8,.20,1.10),wall_low)
cube('PREVIEW floor',(0,-1.2,-.035),(4.8,2.8,.07),floor)
def area(name,loc,power,size,target):
    bpy.ops.object.light_add(type='AREA',location=loc);o=bpy.context.object;o.name=name;o.data.energy=power;o.data.shape='DISK';o.data.size=size;o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
area('Soft key',(0,-2.7,3.2),110,3.0,(0,0,1.1))
area('Rim fill',(2.3,-1.5,2.4),32,2.0,(.5,0,1.1))
bpy.ops.object.camera_add(location=(0,-5.4,1.7));cam=bpy.context.object
cam.rotation_euler=(Vector((0,0,1.1))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=4.9;bpy.context.scene.camera=cam
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=24
scene.render.resolution_x=1600;scene.render.resolution_y=900;scene.render.resolution_percentage=100
scene.world.color=(.07,.07,.07);scene.render.image_settings.file_format='PNG';scene.render.filepath=str(ROOT/'preview'/'assets_studio_v2.png')
bpy.ops.render.render(write_still=True)
manifest=[]
for ob in (conduit,lamp,bricked):
    manifest.append({'asset':ob.name,'dimensions_cm':[round(v*100,2) for v in ob.dimensions],'vertices':len(ob.data.vertices),'material_slots':[s.material.name for s in ob.material_slots]})
(ROOT/'models'/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
print('F78_ASSETS_OK')
