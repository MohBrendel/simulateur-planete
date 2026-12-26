"""Points de vue d'où l'on voit le plus de relief : python3 vuepoint.py outN [part de distance min] -> à passer à capture.sh (cx cy tx ty)"""
import numpy as np,sys
f=open(sys.argv[1]+'/relief.bin','rb');n,dx,x0,y0=np.fromfile(f,'f4',4);n=int(n);h,sed=[np.fromfile(f,'f4',n*n).reshape(n,n) for _ in(0,1)];gy,gx=np.gradient(h);p=np.hypot(gx,gy);R=[]
def vis(cx,cy):
    cz=h[cy,cx]+3;b=[];D=[]
    for a in range(0,360,6):
        t=np.radians(a);d=np.arange(5,1300,4);X=(cx+np.cos(t)*d).astype(int);Y=(cy+np.sin(t)*d).astype(int);k=(X>2)&(Y>2)&(X<n-3)&(Y<n-3);d=d[k];e=(h[Y[k],X[k]]-cz)/d;m=np.maximum.accumulate(e);new=np.minimum(np.diff(m,prepend=m[:1]),.15);w=(d>130)*np.sqrt(np.minimum(d,700)/700);b.append((new*w).sum());D.append((new*w*d).sum()/max(1e-6,(new*w).sum()))
    b=np.array(b);s=sum(np.roll(b,q) for q in range(-5,6));i=int(s.argmax());return s[i],i*6,D[i]
for cy in range(40,n-40,32):
    for cx in range(40,n-40,32):
        if p[cy-3:cy+4,cx-3:cx+4].mean()<.75:R.append((*vis(cx,cy),cx,cy))
R.sort(reverse=True);S=[]
for r in R:
    if all(np.hypot(r[3]-q[3],r[4]-q[4])>150 for q in S):S.append(r)
    if len(S)>8:break
for s,a,d,cx,cy in S:t=np.radians(a);d=max(d,150);tx,ty=int(np.clip(cx+np.cos(t)*d,3,n-4)),int(np.clip(cy+np.sin(t)*d,3,n-4));print('%.1f  %.0f %.0f %.0f %.0f  image %d,%d -> %d,%d  altitude %.0f -> %.0f'%(s,x0+cx,y0+cy,x0+tx,y0+ty,cx,cy,tx,ty,h[cy,cx],h[ty,tx]))
