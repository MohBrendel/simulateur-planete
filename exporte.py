import warnings;warnings.filterwarnings('ignore')
import bpy,numpy as np,os,json,sys,subprocess,shutil
from PIL import Image
import unicodedata
from couleurs import *
# exporte.py site x y : terrain, parois en 3D (400 m de côté autour de x y) et blocs d'un site
SN=int(sys.argv[1]);SITE=0 if SN==5 else min(SN,3);zx,zy=float(sys.argv[2]),float(sys.argv[3]);ZD=200;O=['out/','out1/','out2/','out3/','out4/','out5/'][SN];NS=['Calcaire','Cinto','Neouvielle','Perdiguere','Glacier','Ordessa'][SN];U=f'ue/{NS}/'
shutil.rmtree(U,ignore_errors=True);os.makedirs(U+'Terrain');os.makedirs(U+'Parois');os.makedirs('ue/Roches',exist_ok=True)
sm=lambda a,b,x:(lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
def ecrit(nom,h,dx,x0,y0,masques):
    n=h.shape[0];lo,hi=float(h.min()),float(h.max());u=np.clip((h-lo)/(hi-lo)*65535,0,65535).round().astype('<u2');Image.fromarray(u).save(U+f'Terrain/{nom}_hauteur.png');assert np.array_equal(np.array(Image.open(U+f'Terrain/{nom}_hauteur.png')).astype('u2'),u)
    s=np.stack(list(masques.values()));s=s/np.maximum(s.sum(0),1e-6)
    for k,m in zip(masques,s):Image.fromarray((m*255).round().astype('u1')).save(U+f'Terrain/{nom}_masque_{k}.png')
    # Unreal : 65536 niveaux = 512 unités d'échelle ; le niveau 32768 est à l'altitude de l'acteur
    r=(hi-lo)*100;return dict(taille=n,echelle_xy=dx*100,echelle_z=round(r/512*65536/65535,6),position_cm=[round(x0*100,1),round(y0*100,1),round((lo+(hi-lo)*32768/65535)*100,1)],altitude_m=[round(lo,2),round(hi,2)])
def lis(f,k):
    n,dx,x0,y0=np.fromfile(f,'f4',4);n=int(n);return n,dx,x0,y0,[np.fromfile(f,'f4',n*n).reshape(n,n) for _ in range(k)]
np_=np.fromfile(O+'pile.bin','i4',1)[0];F=np.fromfile(O+'pile.bin','f4',np_,offset=4);Un=np.fromfile(O+'pile.bin','u1',np_,offset=4+4*np_)
ascii_=lambda t:unicodedata.normalize('NFD',t).encode('ascii','ignore').decode()
def masques(h,sed,dep,dx):
    gy,gx=np.gradient(h,dx);p=np.hypot(gx,gy);nz=1/np.sqrt(1+p*p);i=np.clip((dep/.25).astype(int),0,np_-1);eb=sm(.05,.35,sed)*sm(.5,.72,nz);u=Un[i];
    v,k=np.unique(u,return_counts=True);v=[a for a,b in zip(v,k) if b>.004*u.size];M={ascii_(NOMS[a]):(1-eb)*(u==a) for a in v};r=1-eb-sum(M.values());M[ascii_(NOMS[v[int(np.argmax([(u==a).sum() for a in v]))]])]+=np.maximum(r,0);M['Eboulis']=eb;return M
n,dx,x0,y0,(h,sed,tr,Q,dep,fr,src,lac)=lis(open(O+'relief.bin','rb'),8);N=1009;i0,j0=[int(np.clip(v-504,0,n-N)) for v in(zx-x0,zy-y0)];c=lambda a:a[j0:j0+N,i0:i0+N];I={}
# sous les parois en 3D, le terrain s'abaisse pour ne pas les traverser
g_=h.astype('f4')
for _ in range(14):
    k_=g_.copy();k_[1:-1,1:-1]=.5*g_[1:-1,1:-1]+.125*(g_[1:-1,:-2]+g_[1:-1,2:]+g_[:-2,1:-1]+g_[2:,1:-1]);g_=k_
gy,gx=np.gradient(g_);p=np.hypot(gx,gy);yy,xx=np.mgrid[0:n,0:n];bz=ZD-np.maximum(abs(xx+x0-zx),abs(yy+y0-zy));w_=(1 if SITE else sm(1.3,1.6,p))*sm(5,12,bz);h3=h-w_*7*np.sqrt(1+np.minimum(p,4)**2)
I['Proche']=ecrit('Proche',c(h3),1.,x0+i0,y0+j0,masques(c(h),c(sed),c(dep),1.))
uz=np.clip((dep/.25).astype(int),0,np_-1);CT=melange(base(Un[uz].ravel().astype(int),dep.ravel(),sed.ravel()),etale(src,sed,1,True),np.tile(np.arange(n),n),np.repeat(np.arange(n),n),sed.ravel()).reshape(n,n,3);CT=np.clip(c(CT),0,1);Image.fromarray((255*np.where(CT<=.0031308,CT*12.92,1.055*CT**(1/2.4)-.055)).round().astype('u1')).save(U+'Terrain/Proche_couleur.png')
n2,d2,ax,ay,(h2,dp2)=lis(open(O+'c1.bin','rb'),2);k=8;h2=h2.copy();X=ax+np.arange(n2)*d2;Y=ay+np.arange(n2)*d2
# le grand terrain passe sous le terrain proche, sans le percer
XX,YY=np.meshgrid(X,Y);b=np.minimum.reduce([XX-(x0+i0),x0+i0+N-1-XX,YY-(y0+j0),y0+j0+N-1-YY]);h2=np.where(b>6,h2-120*sm(6,40,b),h2)
c2=lambda a:a[k:k+N,k:k+N];I['Large']=ecrit('Large',c2(h2),4.,ax+k*4,ay+k*4,masques(c2(h2),0*c2(h2),c2(dp2),4.))
bpy.ops.wm.read_factory_settings(use_empty=True)
def fbx(o,f,**k):bpy.ops.object.select_all(action='DESELECT');o.select_set(True);bpy.context.view_layer.objects.active=o;bpy.ops.export_scene.fbx(filepath=os.path.abspath(f),use_selection=True,mesh_smooth_type='OFF',add_leaf_bones=False,bake_anim=False,object_types={'MESH'},**k)
def uvc(v,q,e):a=np.abs(np.cross(v[q[:,1]]-v[q[:,0]],v[q[:,2]]-v[q[:,0]])).argmax(1);A=np.array([[1,2],[0,2],[0,1]])[a];return np.take_along_axis(v[q],np.repeat(A[:,None,:],3,1),2)/e
# parois : un maillage unique, coupé en dalles de 100 m ; les normales du tout sont gardées, donc pas de raccord visible
subprocess.run(['./paroi',str(SN),'zone',str(zx),str(zy),str(ZD),sys.argv[4] if len(sys.argv)>4 else '1.0','/tmp/zone.bin'],check=True)
f=open('/tmp/zone.bin','rb');nv,nt=np.fromfile(f,'i4',2);v=np.fromfile(f,'f4',nv*3).reshape(-1,3);T=np.fromfile(f,'i4',nt*3).reshape(-1,3);A=np.fromfile(f,'f4',nv*14).reshape(-1,14)
v-=np.array([zx,zy,0],'f4');z0=round(float(v[:,2].min()));v[:,2]-=z0
u=A[:,4].astype(int);TE=etale(src,sed,1,True);RL=rouille(u,A[:,1],proportion(src,sed,1),v[:,0]+zx-x0,v[:,1]+zy-y0);C=melange(base(u,A[:,0],A[:,1]),TE,v[:,0]+zx-x0,v[:,1]+zy-y0,A[:,1])
def vers(C,w,c):return C+(np.asarray(c,'f4')-C)*w[:,None]
C=C*(.35+.65*A[:,2:3]);C=vers(C,.55*A[:,3],(.34,.215,.12));C=C*(1+.35*A[:,7:8]*np.array([1.2,.9,.4],'f4'))*(1+.12*A[:,6:7]);C=np.clip(vers(C,.45*A[:,8],(.075,.072,.07)),0,1) # joints, zone broyée, tafoni, poli, ruissellement
# veines : distance au plan divisée par la demi-épaisseur, par coin ; dedans si |valeur| < 1, quelle que soit la taille du triangle
ar=np.maximum(np.linalg.norm(v[T[:,0]]-v[T[:,1]],axis=1),np.linalg.norm(v[T[:,1]]-v[T[:,2]],axis=1))*1.6;VE=[]
for a in(9,11):e=A[:,a][T];k_=(np.ptp(e,axis=1)>ar)|(A[:,a+1][T].min(1)<.002);e=e/np.maximum(A[:,a+1][T].mean(1),.008)[:,None];e[k_]=1000;VE.append(e)
fn=np.cross(v[T[:,1]]-v[T[:,0]],v[T[:,2]]-v[T[:,0]]);vn=np.stack([np.bincount(T.ravel(),np.repeat(fn[:,a],3),nv) for a in range(3)],-1);vn/=np.maximum(1e-9,np.linalg.norm(vn,axis=1))[:,None]
if vn[:,2].mean()<0:vn=-vn;T=T[:,::-1].copy();VE=[e[:,::-1] for e in VE]
ce=v[T].mean(1);di=np.clip(((ce[:,:2]+ZD)//100).astype(int),0,3);D_=di[:,1]*4+di[:,0];tot=0;dal={}
for t in range(16):
    q=T[D_==t];ve=[e[D_==t][:,::-1] for e in VE]
    if len(q)<200:continue
    ids,q=np.unique(q,return_inverse=True);q=q.reshape(-1,3)[:,::-1];V=v[ids]*np.array([1,-1,1],'f4');nn=vn[ids]*np.array([1,-1,1]);m=bpy.data.meshes.new(f'SM_Paroi_{NS}_{t:02d}');m.vertices.add(len(V));m.vertices.foreach_set('co',V.ravel());m.loops.add(q.size);m.loops.foreach_set('vertex_index',q.ravel().astype('i4'));m.polygons.add(len(q));m.polygons.foreach_set('loop_start',np.arange(0,q.size,3,dtype='i4'));m.update(calc_edges=True);m.polygons.foreach_set('use_smooth',np.ones(len(q),bool))
    m.uv_layers.new(name='UV').data.foreach_set('uv',uvc(V,q,6.4).astype('f4').ravel());[m.uv_layers.new(name=f'Veine{a+1}').data.foreach_set('uv',np.stack([e,0*e],-1).astype('f4').ravel()) for a,e in enumerate(ve)];m.color_attributes.new('Couleur','BYTE_COLOR','CORNER').data.foreach_set('color',np.concatenate([C[ids],1-RL[ids][:,None]],1)[q.ravel()].astype('f4').ravel());m.normals_split_custom_set_from_vertices(nn)
    o=bpy.data.objects.new(m.name,m);bpy.context.scene.collection.objects.link(o);fbx(o,U+f'Parois/{m.name}.fbx',colors_type='LINEAR');tot+=len(q);B_=v[ids]*100;dal[m.name]=[round(float(x)) for x in (*B_.min(0),*B_.max(0))];bpy.data.objects.remove(o);bpy.data.meshes.remove(m)
# lacs : une nappe par cuvette, à son niveau, qui déborde un peu sous les rives
if (lac>-1e8).any():
    m4=n//4*4;W=lac[:m4,:m4].reshape(m4//4,4,m4//4,4).max((1,3))
    for _ in range(2):P_=np.pad(W,1,constant_values=-1e9);W=np.where(W>-1e8,W,np.max([P_[1:-1,:-2],P_[1:-1,2:],P_[:-2,1:-1],P_[2:,1:-1]],0))
    j,i=np.nonzero(W>-1e8);z=W[j,i]-z0;X=x0+i*4-zx;Y=-(y0+j*4-zy);V=np.stack([np.stack([X+a,Y-b,z],-1) for a,b in((0,0),(0,4),(4,4),(4,0))],1).reshape(-1,3);m=bpy.data.meshes.new('SM_Lacs');m.from_pydata(V.tolist(),[],np.arange(len(V)).reshape(-1,4).tolist());m.uv_layers.new(name='UV').data.foreach_set('uv',(V[:,:2]/8).astype('f4').ravel());o=bpy.data.objects.new('SM_Lacs',m);bpy.context.scene.collection.objects.link(o);fbx(o,U+'SM_Lacs.fbx');bpy.data.objects.remove(o);print('lacs',len(j)*16/1e4,'ha')
def exporte_glace():
    global I
    q_=np.fromfile(O+'glace.bin','f4',4);tr=np.fromfile(O+'glace.bin','f4',1024*1024,offset=16+9*4*1024*1024).reshape(1024,1024);j,i=np.nonzero(lac>-1e8)
    if len(i):I['farine_glaciaire']=round(float(tr[((y0+j-q_[3])/16).round().astype(int),((x0+i-q_[2])/16).round().astype(int)].max()),2)
    # glacier et neige : 16 dalles. Couleur des sommets : R neige, G profondeur dans la crevasse, B pierres en surface, A bandes de la glace
    gc_=[float(v) for v in sys.argv[5].split(',')] if len(sys.argv)>5 else [zx,zy,900,1.2];subprocess.run(['./glace','zone',O,*map(str,gc_),'/tmp/zglace.bin'],check=True);f=open('/tmp/zglace.bin','rb');nv,nt=np.fromfile(f,'i4',2)
    if nt<500:return print('ni glace ni neige dans ce carré')
    v=np.fromfile(f,'f4',nv*3).reshape(-1,3);T=np.fromfile(f,'i4',nt*3).reshape(-1,3);A=np.fromfile(f,'f4',nv*9).reshape(-1,9);f.close();os.makedirs(U+'Glace')
    # volume fermé : le dessous de la glace suit le fond, la tranche relie les deux
    gl_=A[:,1]>.5;Tg=T[gl_[T].all(1)];ids,q=np.unique(Tg,return_inverse=True);q=q.reshape(-1,3);e=np.concatenate([q[:,[0,1]],q[:,[1,2]],q[:,[2,0]]]);cl_=e.astype('i8')@np.array([len(ids),1]);inv=e[:,::-1].astype('i8')@np.array([len(ids),1]);bo_=e[~np.isin(cl_,inv)];vb=v[ids].copy();por=A[ids,6]<=0;vb[:,2]-=np.maximum(A[ids,6],0)+1;ba=len(v)
    Tb=q[:,::-1]+ba;Ts=np.concatenate([np.stack([ids[bo_[:,1]],ids[bo_[:,0]],bo_[:,0]+ba],-1),np.stack([ids[bo_[:,1]],bo_[:,0]+ba,bo_[:,1]+ba],-1)]);v=np.concatenate([v,vb]);A=np.concatenate([A,A[ids]]);T=np.concatenate([T,Tb,Ts]).astype('i4');nv=len(v)
    v-=np.array([zx,zy,z0],'f4');fn=np.cross(v[T[:,1]]-v[T[:,0]],v[T[:,2]]-v[T[:,0]]);vn=np.stack([np.bincount(T.ravel(),np.repeat(fn[:,a],3),nv) for a in range(3)],-1);vn/=np.maximum(1e-9,np.linalg.norm(vn,axis=1))[:,None]
    if vn[:ba,2].mean()<0:vn=-vn;T=T[:,::-1].copy()
    C=np.clip(np.stack([A[:,0]/2.2,A[:,2]/12,A[:,3],A[:,4]*.5+.5],-1),0,1);l=gc_[2];ce=v[T].mean(1)+[zx-gc_[0]+l/2,zy-gc_[1]+l/2,0];di=np.clip((ce[:,:2]/(l/4)).astype(int),0,3);D_=di[:,1]*4+di[:,0];tot=0;dal={}
    for t in range(16):
        q=T[D_==t]
        if len(q)<200:continue
        ids,q=np.unique(q,return_inverse=True);q=q.reshape(-1,3)[:,::-1];V=v[ids]*np.array([1,-1,1],'f4');m=bpy.data.meshes.new(f'SM_Glace_{NS}_{t:02d}');m.vertices.add(len(V));m.vertices.foreach_set('co',V.ravel());m.loops.add(q.size);m.loops.foreach_set('vertex_index',q.ravel().astype('i4'));m.polygons.add(len(q));m.polygons.foreach_set('loop_start',np.arange(0,q.size,3,dtype='i4'));m.update(calc_edges=True);m.polygons.foreach_set('use_smooth',np.ones(len(q),bool))
        m.uv_layers.new(name='UV').data.foreach_set('uv',uvc(V,q,6.4).astype('f4').ravel());m.color_attributes.new('Couleur','BYTE_COLOR','CORNER').data.foreach_set('color',C[ids][q.ravel()].astype('f4').ravel());m.normals_split_custom_set_from_vertices((vn[ids]*np.array([1,-1,1])).tolist())
        o=bpy.data.objects.new(m.name,m);bpy.context.scene.collection.objects.link(o);fbx(o,U+f'Glace/{m.name}.fbx',colors_type='LINEAR');tot+=len(q);B_=v[ids]*100;dal[m.name]=[round(float(x)) for x in (*B_.min(0),*B_.max(0))];bpy.data.objects.remove(o);bpy.data.meshes.remove(m)
    I['Glace']=dict(position_cm=[zx*100,zy*100,z0*100],triangles=tot,limites_cm=dal);shutil.copy(O+'crevasses.csv',U+'Glace/crevasses.csv')
if os.path.exists(O+'glace.bin'):exporte_glace()
if SITE:
    TM=json.load(open('mat/tailles.json'));k_='RhyoliteParoi' if SITE==1 else 'GranitePatine';I['matiere']={a:dict(texture=b,metres=TM[b]['metres'],moyenne=TM[b]['moyenne']) for a,b in(('roche',k_),('rouille',k_ if SITE==1 else 'CorneenneParoi'),('eboulis','RhyoliteEboulis' if SITE==1 else 'GraniteEboulis'))}
I['Parois']=dict(position_cm=[zx*100,zy*100,z0*100],triangles=tot,limites_cm=dal)
# 24 roches pour Nanite : FBX, centimètres réels (rayon 1 m), UV cubiques
for r in range(32):
    if os.path.exists(f'ue/Roches/SM_Roche_{r:02d}.fbx'):continue
    T=open(f'out/roche{r}.obj').read().split('\n');v=np.array([l[2:].split() for l in T if l[:2]=='v '],'f4');q=np.array([l[2:].split() for l in T if l[:2]=='f '],'i4')-1;m=bpy.data.meshes.new(f'SM_Roche_{r:02d}');m.from_pydata(v,[],q);m.polygons.foreach_set('use_smooth',np.ones(len(q),bool));o=bpy.data.objects.new(m.name,m);bpy.context.scene.collection.objects.link(o)
    nn=np.cross(v[q[:,1]]-v[q[:,0]],v[q[:,2]]-v[q[:,0]]);a=np.abs(nn).argmax(1);A=np.array([[1,2],[0,2],[0,1]])[a];uv=np.take_along_axis(v[q],np.repeat(A[:,None,:],3,1),2)/2;m.uv_layers.new(name='UV');m.uv_layers[0].data.foreach_set('uv',uv.astype('f4').ravel())
    fbx(o,f'ue/Roches/{m.name}.fbx')
# instances : position (cm), quaternion, échelle. Axe Y retourné, car Unreal est main gauche
R=np.concatenate([np.fromfile(O+f'blocs_{q}.bin','f4').reshape(-1,10) for q in 'abcd' if os.path.exists(O+f'blocs_{q}.bin')]);w=(R[:,0]>x0+i0+2)&(R[:,0]<x0+i0+N-3)&(R[:,1]>y0+j0+2)&(R[:,1]<y0+j0+N-3)&(R[:,3]>.10);R=R[w];R=R[np.argsort(-R[:,3])][:250000]
if SITE: # les dalles du carré central sont en relief : les blocs y sont reposés
    d_=ZD-np.maximum(abs(R[:,0]-zx),abs(R[:,1]-zy))>8;R[d_].astype('f4').tofile('/tmp/pose.bin');subprocess.run(['./paroi',str(SN),'pose','/tmp/pose.bin'],check=True);R[d_]=np.fromfile('/tmp/pose.bin','f4').reshape(-1,10);R=R[R[:,3]>0]
ub=origine(src,sed,R[:,0]-x0,R[:,1]-y0)
# repère d'Unreal : x est, y sud, z haut (main gauche). Normale (nx,ny,nz) déjà dans ce repère.
nx,ny,nz=R[:,4],R[:,5],R[:,6];an=np.arccos(np.clip(nz,-1,1));ax_=np.stack([-ny,nx,0*nx],-1);ax_/=np.maximum(1e-6,np.linalg.norm(ax_,axis=1))[:,None];q1=np.concatenate([ax_*np.sin(an/2)[:,None],np.cos(an/2)[:,None]],1);t=R[:,7];z=np.sin(t/2);wq=np.cos(t/2)
q=np.stack([q1[:,0]*wq+q1[:,1]*z,q1[:,1]*wq-q1[:,0]*z,q1[:,2]*wq+q1[:,3]*z,q1[:,3]*wq-q1[:,2]*z],-1)
# contrôle : l'axe z du bloc doit retomber sur la normale
zx=2*(q[:,0]*q[:,2]+q[:,1]*q[:,3]);zy=2*(q[:,1]*q[:,2]-q[:,0]*q[:,3]);zz=1-2*(q[:,0]**2+q[:,1]**2);e=np.abs(np.stack([zx-nx,zy-ny,zz-nz])).max();print('écart de normale',e);assert e<1e-3
np.savetxt(U+'blocs.csv',np.column_stack([R[:,8],R[:,0]*100,R[:,1]*100,R[:,2]*100,q,R[:,3],ub]),delimiter=',',fmt=['%d','%.1f','%.1f','%.1f','%.4f','%.4f','%.4f','%.4f','%.3f','%d'],header='roche,x,y,z,qx,qy,qz,qw,echelle,matiere',comments='')
I['couleurs']={str(a):dict(nom=NOMS[a],masque=ascii_(NOMS[a]),lineaire=[round(float(x),4) for x in LUT[a]]) for a in np.unique(src.astype(int))}
I=json.loads(json.dumps(I,default=float));json.dump(I,open(U+'Terrain/reglages.json','w'),indent=1);print(json.dumps(I),len(R),'instances')
