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

