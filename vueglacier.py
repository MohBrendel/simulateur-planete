# points de vue au sol : python3 vueglacier.py outN lac|glace
import numpy as np,sys
O=sys.argv[1]+'/';M=sys.argv[2] # lac, glace ou neve
def L(p,ks):f=np.fromfile(O+p,'f4');n=int(f[0]);return [f[4+k*n*n:4+(k+1)*n*n].reshape(n,n) for k in ks],f[1],f[2],f[3],n
(h,w),d,x0,y0,n=L('moyen.bin',(0,7));(E,SR,NS,tr),gd,gx,gy,gn=L('glace.bin',(0,3,2,9))
Y,X=np.mgrid[0:n,0:n];gi=np.clip((x0+X*d-gx)/gd,0,gn-1).astype(int);gj=np.clip((y0+Y*d-gy)/gd,0,gn-1).astype(int)
e=E[gj,gi];ice=e>h;(sn,),_,_,_,_=L('neige_moyen.bin',(0,));lac=w>-1e8;H=np.maximum(np.where(lac,w,h),e);qy,qx=np.gradient(H,d);sl=np.hypot(qx,qy);v=np.where(ice,1.2+2.5*(SR[gj,gi]>.2),0)+np.where(lac,9*(M=='lac'),0)+np.where((sn>0)&~ice,8*(M=='neve'),0)
r=np.random.default_rng(3);q=np.fromfile(O+'relief.bin','f4',4);R=[];A=np.arange(0,360,4)*np.pi/180;t=np.geomspace(6/d,2600/d,150)
eye=float(sys.argv[3]) if len(sys.argv)>3 else 3
while len(R)<5000:
    i,j=r.integers(20,n-20,2)
    if M!='glace' and not(q[2]+30<x0+i*d<q[2]+q[0]-30 and q[3]+30<y0+j*d<q[3]+q[0]-30):continue
    if lac[j,i] or sl[j,i]>.8 or (M=='lac' and ice[j,i]) or (M=='glace' and lac[max(0,j-60):j+60,max(0,i-60):i+60].any()):continue
    z=H[j,i]+eye;x=i+np.cos(A)[:,None]*t;y=j+np.sin(A)[:,None]*t;o=(x>1)&(x<n-2)&(y>1)&(y<n-2);xi=np.clip(x,0,n-1).astype(int);yi=np.clip(y,0,n-1).astype(int)
    a=np.arctan((np.where(o,H[yi,xi],-9e3)-z)/(t*d));m=np.maximum.accumulate(np.pad(a,((0,0),(1,0)),constant_values=-1.2)[:,:-1],1);g=np.clip(a-m,0,.3)*(t*d>25)
    s=(g*v[yi,xi]).sum(1);lv=(g*lac[yi,xi]).sum(1);k=np.ones(17);f=np.convolve(np.pad(s,8,mode='wrap'),k,'valid');lf=np.convolve(np.pad(lv,8,mode='wrap'),k,'valid')
    pr=np.convolve(np.pad((a[:,:28].max(1)>-.05)*1.,8,mode='wrap'),k,'valid')/17;f=f*(1-.8*pr)
    if M=='lac':f=f*np.minimum(1,lf/.25)
    b=f.argmax();R.append((f[b],x0+i*d,y0+j*d,x0+i*d+500*np.cos(A[b]),y0+j*d+500*np.sin(A[b]),lf[b]))
R.sort(reverse=True);G=[]
for a in R:
    if all(np.hypot(a[1]-g[1],a[2]-g[2])>150 for g in G):G.append(a)
    if len(G)==7:break
for g in G:print('%.0f %.0f %.0f %.0f | note %.2f lac %.2f'%(*g[1:5],g[0],g[5]))
