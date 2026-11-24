# Single worn canvas shoe, -X is the toe. Same original footprint and pair spacing.
mat('ShoeCanvas',(.21,.225,.21),.88,0,450)
mat('ShoeSole',(.37,.355,.31),.79,0,380)
p=[]
def shoe_mesh(verts,faces,material):
 me=bpy.data.meshes.new('shoe');me.from_pydata([(x/100,-y/100,z/100) for x,y,z in verts],[],faces);me.update()
 ob=bpy.data.objects.new('shoe',me);bpy.context.collection.objects.link(ob);ob.data.materials.append(M[material]);uv(ob);p.append(ob)
 # Reflection from design coordinates reverses winding.
 import bmesh
 bm=bmesh.new();bm.from_mesh(me);bmesh.ops.recalc_face_normals(bm,faces=bm.faces);bm.to_mesh(me);bm.free()
 for f in me.polygons:f.use_smooth=True
 return ob
vs=[];fs=[];N=48
for z,scale in [(0.2,.94),(.6,1),(1.8,1),(2.3,.97)]:
 for i in range(N):
  a=math.tau*i/N;x=13.3*math.cos(a);width=4.5*(.84 if x>3 else 1)
  vs.append((x*scale,width*math.sin(a)*scale,z))
for j in range(3):
 for i in range(N):fs.append((j*N+i,j*N+(i+1)%N,(j+1)*N+(i+1)%N,(j+1)*N+i))
fs.extend([tuple(reversed(range(N))),tuple(range(N*3,N*4))]);shoe_mesh(vs,fs,'ShoeSole')
sections=[(-12.8,.6,3),(-11,3.3,4.5),(-7,4.2,5.5),(-3,4.15,6.5),(1,3.9,8),(5,3.55,9.7),(9,3.25,10),(12,2,8.5),(12.6,.3,5)]
vs=[];fs=[];K=16
for x,width,top in sections:
 for i in range(K+1):
  a=math.pi*i/K;vs.append((x,width*math.cos(a),2.15+(top-2.15)*math.sin(a)**.55))
for j in range(len(sections)-1):
 for i in range(K):a=j*(K+1)+i;fs.append((a,a+1,a+K+2,a+K+1))
shoe_mesh(vs,fs,'ShoeCanvas')
# Recessed dark collar and rolled fabric rim at the heel. No logo.
bpy.ops.mesh.primitive_uv_sphere_add(segments=28,ring_count=12,radius=1,location=(.078,0,.096))
ob=bpy.context.object;ob.scale=(.033,.023,.008);bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);ob.data.materials.append(M['Dark']);uv(ob);p.append(ob)
pts=[(7.8+3.3*math.cos(a),2.3*math.sin(a),9.9) for a in [i*math.tau/32 for i in range(33)]];curve(p,'ShoeCanvas',pts,.25,2)
# Curved toe-cap seam, eyelets and laces follow the vamp instead of floating above it.
curve(p,'ShoeSole',[(-8.8,-3.7,3),(-9.5,-2.7,4.2),(-10,0,4.8),(-9.5,2.7,4.2),(-8.8,3.7,3)],.08,1)
for i in range(5):
 x=-3.5+i*1.7;z=6.35+i*.55
 for y in [-1.7,1.7]:cyl(p,'Metal',(x,y,z),.22,.12,'Z',16)
 curve(p,'ShoeSole',[(x,-1.7,z+.1),(x+.5,0,z+.6),(x+.8,1.7,z+.35)],.095,1)
 curve(p,'ShoeSole',[(x,1.7,z+.1),(x+.5,0,z+.63),(x+.8,-1.7,z+.35)],.095,1)
curve(p,'ShoeSole',[(4,-1,9),(3.4,-1.8,9.5),(2.7,-.6,9.6),(4,0,9.2),(2.9,1.9,9.6),(4.1,1.6,9.6),(4,0,9.2)],.09,1)
finish('SM_F2_Shoe',p)
