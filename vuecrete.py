# points de vue sur les crêtes : beaucoup de paroi raide visible, ligne de crête accidentée, éclairage de côté
import numpy as np,sys
O=sys.argv[1];hau=float(sys.argv[2]);d=np.fromfile(O+'moyen.bin','f4');n=int(d[0]);D=d[1];X0,Y0=d[2:4];F=d[4:].reshape(8,n,n);h=np.where(F[7]>-1e8,F[7],F[0]);q=np.fromfile(O+'relief.bin','f4',4);gy,gx=np.gradient(F[0],D);sl=np.hypot(gx,gy);r=np.random.default_rng(2);L=[]
t=np.arange(12,1100,4.)
for _ in range(4000):
    x=r.uniform(q[2]+60,q[2]+q[0]-60);y=r.uniform(q[3]+60,q[3]+q[0]-60);i=(x-X0)/D;j=(y-Y0)/D
    if sl[int(j),int(i)]>.8 or F[7][int(j),int(i)]>-1e8:continue
    z=h[int(j),int(i)]+hau;a=r.uniform(0,6.283);an=a+np.linspace(-.6,.6,25)[:,None];px=i+np.cos(an)*t/D;py=j+np.sin(an)*t/D;ok=(px>1)&(px<n-2)&(py>1)&(py<n-2);pi=np.clip(px,0,n-1).astype(int);pj=np.clip(py,0,n-1).astype(int)
    e=np.where(ok,(h[pj,pi]-z)/t,-9);m=np.maximum.accumulate(e,1);v=np.diff(m,axis=1,prepend=-9);v[:,0]=0;v=np.clip(v,0,.3)
    dans=(X0+pi*D>q[2]+10)&(X0+pi*D<q[2]+q[0]-10)&(Y0+pj*D>q[3]+10)&(Y0+pj*D<q[3]+q[0]-10)
    raide=(v*(sl[pj,pi]>1.15)*(t>70)*dans).sum(1);top=e.max(1)
    if top.max()>.62 or e[:,:12].max()>.12:continue
    vis=v*dans*(sl[pj,pi]>.8);lum=[]
    for co in(-85,-60,60,85):
        S_=np.arctan2(-np.cos(a),np.sin(a))+np.radians(co);sx,sy=np.sin(S_),-np.cos(S_);lum.append(((vis*(-gx[pj,pi]*sx-gy[pj,pi]*sy+.58>.25)).sum()/(vis.sum()+1e-6),co))
    lu=max(lum);L.append((lu[0]**2*raide.mean()*(1+8*np.abs(np.diff(top,2)).mean())*min(1,(.02+top.std())*12),x,y,x+np.cos(a)*300,y+np.sin(a)*300,top.mean(),top.max(),(v*(F[7][pj,pi]>-1e8)).sum(),lu[1],len(set(F[6][pj,pi][vis>0].astype(int))-{14,15})))
L.sort(reverse=True);G=[]
for l in L:
    if all(np.hypot(l[1]-g[1],l[2]-g[2])>120 for g in G):G.append(l)
    if len(G)==6:break
for g in G:print(*[f'{x:.0f}' for x in g[1:5]],'| horizon %.2f max %.2f eau %.2f note %.3f'%(g[5],g[6],g[7],g[0]),'soleil',g[8],'roches',g[9])
