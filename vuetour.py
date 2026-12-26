# points de vue sur les tours : une saillie qui se découpe sur le ciel, à 50-260 m, éclairée de côté
import numpy as np,sys
d=np.fromfile(sys.argv[1]+'relief.bin','f4');n=int(d[0]);x0,y0=d[2:4];h=d[4:4+n*n].reshape(n,n);gy,gx=np.gradient(h);sl=np.hypot(gx,gy);r=np.random.default_rng(3);L=[]
from scipy.ndimage import uniform_filter,maximum_filter
p=h-uniform_filter(h,121);pk=np.argwhere((h==maximum_filter(h,41))&(p>16));pk=pk[(pk.min(1)>60)&(pk.max(1)<n-60)]
for y,x in pk:
    for _ in range(60):
        a=r.uniform(0,6.283);D=r.uniform(130,420);X=int(x-np.cos(a)*D);Y=int(y-np.sin(a)*D)
        if not(30<X<n-30 and 30<Y<n-30) or sl[Y,X]>.8:continue
        z=h[Y,X]+4;el=(h[y,x]-z)/D
        if not -.05<el<.6:continue
        t=np.linspace(.04,.96,60);ln=h[(Y+(y-Y)*t).astype(int),(X+(x-X)*t).astype(int)];
        if ((ln-z)/(t*D)).max()>el-.02 or ((ln-z)/(t*D))[:20].max()>.2:continue
        s=np.arange(D+8,900,5);px=X+np.cos(a)*s;py=Y+np.sin(a)*s;o=(px>0)&(px<n-1)&(py>0)&(py<n-1);der=((h[py[o].astype(int),px[o].astype(int)]-z)/s[o]).max() if o.any() else -1
        # largeur visible : hauteur qui tombe à 20 m de part et d'autre
        c=[h[int(np.clip(y+k*45*np.cos(a),0,n-1)),int(np.clip(x-k*45*np.sin(a),0,n-1))] for k in(-1,1)];sai=min(h[y,x]-c[0],h[y,x]-c[1])
        L.append((min(1,(el-der)*6)*sai/D,X+x0,Y+y0,x+x0,y+y0,h[y,x]-h[Y,X],D,sai,60 if (_%2) else -60))
L.sort(reverse=True);G=[]
for l in L:
    if all(np.hypot(l[3]-g[3],l[4]-g[4])>50 for g in G):G.append(l)
    if len(G)==8:break
for g in G:print(*[f'{v:.0f}' for v in g[1:5]],'| dessus %.0f dist %.0f saillie %.0f note %.2f'%(g[5],g[6],g[7],g[0]))
