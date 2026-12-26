"""Vue oblique d'un zoom polaire : python3 pole3d.py cx cy (après ./poles zone, puis carte.py cx cy) -> fin/Pole cote glacee.png"""
import warnings;warnings.filterwarnings('ignore')
import bpy,numpy as np,cv2,math
from mathutils import Vector
n=600;B,S,G,F,V,Q=np.fromfile('out/pole_zone.bin','f4').reshape(6,n,n);h=np.where(G>0,S,np.maximum(B,0));N=1800;h=np.maximum(cv2.resize(h,(N,N),interpolation=cv2.INTER_CUBIC),0);ex=14/2e3 # relief exagéré quatorze fois ; 1 unité = 2 km
g=cv2.resize((G>0).astype('f4'),(N,N))>.5;rg=np.random.default_rng(2);nz=cv2.GaussianBlur(rg.normal(0,1,(N,N)).astype('f4'),(0,0),1.6);yy,xx=np.mgrid[0:N,0:N].astype('f4');fz=lambda s:(lambda b:b/b.std())(cv2.GaussianBlur(rg.normal(0,1,(N,N)).astype('f4'),(0,0),s))
def bord(a,l=cv2.INTER_LINEAR):return cv2.remap(cv2.resize(a.astype('f4'),(N,N),interpolation=l),xx+2.2*fz(3)+3*fz(11),yy+2.2*fz(3)+3*fz(11),cv2.INTER_LINEAR)
# front : une falaise franche, haute de 35 à 60 m, découpée ; devant elle, des icebergs tabulaires de la même épaisseur
g=bord(G>0)>.5;mer_=cv2.resize(((G<=0)&(B<0)).astype('f4'),(N,N))>.5;h=np.where(g,np.maximum(h,38+10*fz(9)),np.where(mer_,0,h))
pr=np.clip(cv2.GaussianBlur(g.astype('f4'),(0,0),26)*2.6,0,1)*(~g)*mer_
for _ in range(900):
    i,j=rg.integers(20,N-20,2)
    if rg.random()<pr[j,i]*.9:t=rg.uniform(1.2,2.6) if rg.random()<.85 else rg.uniform(4,9);p=cv2.boxPoints(((float(i),float(j)),(t*2.2,t*1.3),float(rg.uniform(0,180))));m_=np.zeros((N,N),'u1');cv2.fillConvexPoly(m_,p.astype('i4'),1);q=(m_>0)&~g&mer_;h[q]=rg.uniform(28,46);g|=q
h=h+np.where(g,3,np.where(h>5,60,0))*nz
bpy.ops.wm.read_factory_settings(use_empty=True);S_=bpy.context.scene;D=bpy.data;q=n/N;y,x=np.mgrid[0:N,0:N];v=np.stack([x*q-n/2,-(y*q-n/2),h*ex],-1).reshape(-1,3).astype('f4');k=(y[:-1,:-1]*N+x[:-1,:-1]).ravel();f=np.stack([k,k+N,k+N+1,k+1],-1).astype('i4')
m=D.meshes.new('m');m.vertices.add(len(v));m.vertices.foreach_set('co',v.ravel());m.loops.add(f.size);m.loops.foreach_set('vertex_index',f.ravel());m.polygons.add(len(f));m.polygons.foreach_set('loop_start',np.arange(0,f.size,4,dtype='i4'));m.update(calc_edges=True);m.polygons.foreach_set('use_smooth',np.ones(len(f),bool))
u=m.uv_layers.new(name='UV');u.data.foreach_set('uv',np.stack([(x.ravel()[f.ravel()]+.5)/N,1-(y.ravel()[f.ravel()]+.5)/N],-1).astype('f4').ravel());o=D.objects.new('m',m);S_.collection.objects.link(o)
M=D.materials.new('m');M.use_nodes=True;t=M.node_tree;b=t.nodes['Principled BSDF'];i=t.nodes.new('ShaderNodeTexImage');z_=cv2.resize(cv2.imread('/tmp/zone.png'),(N,N),interpolation=cv2.INTER_CUBIC).astype('f4')
ic_=cv2.resize((G>0).astype('f4'),(N,N))>.5;z_[g&~ic_]=(244,238,228);cu=(cv2.erode(g.astype('u1'),np.ones((3,3)))==0)&g&(h<140);z_[cu]=(205,172,120);cv2.imwrite('/tmp/zone3d.png',np.clip(z_,0,255).astype('u1'));i.image=D.images.load('/tmp/zone3d.png');t.links.new(i.outputs[0],b.inputs['Base Color']);b.inputs['Roughness'].default_value=.75;m.materials.append(M)
if hasattr(M.cycles,'emission_sampling'):M.cycles.emission_sampling='NONE'
# brume : la distance bleuit
cd=t.nodes.new('ShaderNodeCameraData');r=t.nodes.new('ShaderNodeMapRange');r.inputs[1].default_value=120;r.inputs[2].default_value=700;r.inputs[4].default_value=.6;t.links.new(cd.outputs['View Distance'],r.inputs[0]);e=t.nodes.new('ShaderNodeEmission');e.inputs[0].default_value=(.50,.66,.88,1);e.inputs[1].default_value=1.0;mx=t.nodes.new('ShaderNodeMixShader');t.links.new(r.outputs[0],mx.inputs[0]);t.links.new(b.outputs[0],mx.inputs[1]);t.links.new(e.outputs[0],mx.inputs[2]);t.links.new(mx.outputs[0],t.nodes['Material Output'].inputs[0])
w=D.worlds.new('w');S_.world=w;w.use_nodes=True;w.node_tree.nodes['Background'].inputs[0].default_value=(.46,.64,.92,1);w.node_tree.nodes['Background'].inputs[1].default_value=.75
l=D.lights.new('s','SUN');l.energy=7.5;l.angle=.01;l.color=(1,.93,.84);lo=D.objects.new('s',l);lo.rotation_euler=Vector((-.25,-.85,-.36)).to_track_quat('-Z','Y').to_euler();S_.collection.objects.link(lo)
c=D.cameras.new('c');c.lens=28;c.clip_end=5000;co=D.objects.new('c',c);co.location=(50,6,7);co.rotation_euler=(Vector((104,-50,3.2))-co.location).to_track_quat('-Z','Y').to_euler();S_.collection.objects.link(co);S_.camera=co
S_.render.engine='CYCLES';S_.cycles.samples=48;S_.cycles.use_denoising=True;S_.cycles.max_bounces=3;S_.render.resolution_x=1400;S_.render.resolution_y=850;S_.view_settings.view_transform='AgX';S_.view_settings.look='AgX - Medium High Contrast';S_.view_settings.exposure=.1;S_.render.filepath=__import__('os').path.abspath('fin/Pole cote glacee.png');bpy.ops.render.render(write_still=True)
