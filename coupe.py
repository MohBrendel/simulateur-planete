# ombrage rapide de la glace en vue oblique : python3 coupe.py fichier.bin cx cy cz tx ty tz image
import numpy as np,cv2,sys
f=open(sys.argv[1],'rb');nv,nt=np.fromfile(f,'i4',2);v=np.fromfile(f,'f4',nv*3).reshape(-1,3);T=np.fromfile(f,'i4',nt*3).reshape(-1,3);A=np.fromfile(f,'f4',nv*9).reshape(-1,9)
c=np.array([float(x) for x in sys.argv[2:5]]);t=np.array([float(x) for x in sys.argv[5:8]]);d=t-c;d/=np.linalg.norm(d);r=np.cross(d,[0,0,1]);r=-r/np.linalg.norm(r);u=np.cross(d,r);u=u if u[2]>0 else -u
P=v-c;z=P@d;x=P@r/z*900+640;y=430-P@u/z*900;Q=T[(z[T]>1).all(1)&(x[T].max(1)>0)&(x[T].min(1)<1280)&(y[T].max(1)>0)&(y[T].min(1)<860)];n=np.cross(v[Q[:,1]]-v[Q[:,0]],v[Q[:,2]]-v[Q[:,0]]);n/=np.linalg.norm(n,axis=1)[:,None]+1e-9
s=np.abs(n@np.array([.6,-.35,.72]))*.8+.15;a=A[Q].mean(1);co=np.stack([.95-.0*s,.93+0*s,.9+0*s],-1);co=np.where((a[:,1]>.5)[:,None],[.95,.85,.78],co);co=np.where((a[:,2]>.8)[:,None],[.9,.6,.3],co);co=np.where((a[:,3]>.4)[:,None],[.3,.36,.42],co);co=co*(1+.35*a[:,4:5]*(a[:,1:2]>.5));k=np.argsort(-z[Q].mean(1));im=np.zeros((860,1280,3),'u1')+90
p=np.stack([x,y],-1);p=(p*16).astype('i4')
for i in k:cv2.fillConvexPoly(im,p[Q[i]],tuple(float(q) for q in np.clip(co[i]*s[i]*255,0,255)),shift=4)
cv2.imwrite(sys.argv[8],im)
