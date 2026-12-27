# Carte des roches et coupe du sous-sol, d'après out/terre.bin et out/couches.bin
#   python3 carte_couches.py [sortie.png] [lat lon0 lon1]   coupe le long d'une latitude (par défaut : la plus haute chaîne, 1 800 km)
import re,sys,numpy as np,matplotlib;matplotlib.use('Agg');import matplotlib.pyplot as plt
from matplotlib.patches import Patch
from pathlib import Path
H,W=2160,4320
POINT=np.dtype([('sol','u1'),('cote','u1'),('ep','<u2'),('fal','<u2'),('l',[('r','u1'),('a','u1'),('e','<u2')],8)])
NOMS=re.findall(r'^ \{"([^"]+)"',(Path(__file__).parent/'roches.hpp').read_text(),re.M)
# couleurs de carte géologique (on doit distinguer les roches) ; les vraies couleurs, pour les textures, sont dans roches.hpp
TEINTE=dict(zip(NOMS,'#e8615a #d98880 #7d3c98 #1e8449 #f1948a #c0398b #6c3483 #8e5aa8 #e59ac4 #f5b7d6 #f7dc6f #e6a5a0 #4e7d5b #c9a0a0 #8a94a8 #aed6f1 #e0a840 #f0c878 #a08c5a #c8813c #9aa77a #b9c99a #a9b890 #5dade2 #7fb3d5 #a9dfef #d7bde2 #f5eef8 #f9f3b0 #fdebb0 #f3e3a8 #cfd8c0 #dfe6cf #cbbfae #b8d8c8 #fff6c8 #6e5a3c #d98f5a #b5532e #303030 #b03a2e'.split()))
VRAIE=np.array([[int(v) for v in re.findall(r'\{(\d+),(\d+),(\d+)\}',l)[1]] for l in (Path(__file__).parent/'roches.hpp').read_text().splitlines() if l.startswith(' {"')],'f4') # couleur patinée
def lis(d='out'):return np.fromfile(f'{d}/terre.bin','f4',H*W).reshape(H,W),np.fromfile(f'{d}/couches.bin',POINT).reshape(H,W)
def surface(k):
    sol=(k['ep']>20)&(k['sol']<len(NOMS));return np.where(sol,k['sol'],k['l']['r'][...,0]) # un sol de moins de 2 m laisse voir la roche
if __name__=='__main__':
    a=sys.argv[1:];out=a[0] if a else 'out/couches.png';z,k=lis();pal=np.array([matplotlib.colors.to_rgb(TEINTE[n]) for n in NOMS]);s=surface(k);t=z>0
    gy,gx=np.gradient(z);om=np.clip(1+.0011*(gx+gy),.55,1.3)[...,None]
    im=np.where(t[...,None],np.clip(pal[s]*om,0,1),np.where(z[...,None]>-200,[.80,.88,.93],[.66,.77,.86]))
    if len(a)>3:la,x0,x1=map(float,a[1:4])
    else:
        c=z.copy();c[:360]=c[-360:]=0;b=c.reshape(H//40,40,W//40,40).mean((1,3));y,x=np.unravel_index(b.argmax(),b.shape);la=90-(y*40+20.5)/12;d=8.1/np.cos(np.radians(la));x0=(x*40+20)/12-180-d;x1=x0+2*d
    y=int((90-la)*12);xs=np.arange(int((x0+180)*12),int((x1+180)*12));km=(xs-xs[0])*9.27*np.cos(np.radians(la));cz,ck=z[y,xs%W],k[y,xs%W];prof=5000
    f,(p,q)=plt.subplots(2,1,figsize=(18,14.5),height_ratios=[9,4.3],layout='constrained');p.imshow(im,extent=(-180,180,-90,90),interpolation='antialiased');p.plot([x0,x1],[la,la],'k',lw=2);p.set_axis_off();p.set_title('Les roches et les sols à la surface (trait noir : la coupe du bas)',fontsize=16,loc='left')
    # coupe : on remplit une image, colonne par colonne
    top=max(cz.max(),0)+400;bas=cz.min()-prof;n=900;zz=np.linspace(top,bas,n);C=np.ones((n,len(xs),3));vu=np.zeros(len(NOMS))
    for i in range(len(xs)):
        g=cz[i]-zz;e=np.cumsum(ck['l']['e'][i].astype(float));l=np.minimum(np.searchsorted(e,np.maximum(g,0),side='right'),7);C[:,i]=pal[ck['l']['r'][i][l]];vu+=np.bincount(ck['l']['r'][i][l][(g>0)&(g<prof)],minlength=len(NOMS));C[g<0,i]=[.72,.84,.92] if cz[i]<=0 else 1;C[(g<0)&(zz>0),i]=1;C[g>prof,i]=1
    q.imshow(C,extent=(0,km[-1],bas,top),aspect='auto',interpolation='nearest');q.plot(km,cz,'k',lw=1.2);q.set_xlabel('km');q.set_ylabel('altitude (m)');q.set_title(f'Coupe des 5 premiers kilomètres du sous-sol (hauteurs étirées environ {km[-1]*1e3/(top-bas)*4.0/17:.0f} fois)',fontsize=14,loc='left')
    for v in('top','right'):q.spines[v].set_visible(False)
    c=np.cos(np.radians(90-(np.arange(H)+.5)/12))[:,None]*t;w=np.bincount(s.ravel(),c.ravel(),len(NOMS))/c.sum();o=[i for i in np.argsort(-w-vu/vu.sum()) if w[i]>.004 or vu[i]>vu.sum()*.01]
    f.legend(handles=[Patch(fc=TEINTE[NOMS[i]],ec='#555',label=f'{NOMS[i]} {100*w[i]:.0f} %' if w[i]>.005 else NOMS[i]) for i in o],loc='outside lower center',ncol=9,fontsize=11,frameon=False);f.savefig(out,dpi=100)
    assert all(ck['l']['r'].ravel()<len(NOMS)),'type inconnu dans couches.bin'
