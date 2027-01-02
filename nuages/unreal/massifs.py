#!/usr/bin/env python3
"""Ce que les vrais massifs apprennent au generateur. Le relief vient du LiDAR HD de l'IGN (licence ouverte), 6 km autour de chaque sommet, un point tous les 4 m.

  python3 nuages/unreal/massifs.py dossier [nom lat lon roche ...]      telecharge les massifs dans dossier et mesure leurs pentes, leurs aretes et leurs eboulis ; on peut en ajouter, en France
  python3 nuages/unreal/massifs.py --regle roche dossier sol.bin      part du reglage du jeu et cherche, en trois minutes, le reglage de Taillant (Sol.h) dont les montagnes ressemblent a la moyenne des massifs de cette roche
  python3 nuages/unreal/massifs.py --grand dossier sol.bin      compare les grandes formes du jeu, a 33 m sur 39 km, a douze massifs du monde (Copernicus DEM GLO-30) : douze lieux de la planete, cinq minutes
  python3 nuages/unreal/massifs.py --test
Besoin de numpy et scipy ; rasterio pour telecharger, g++ pour regler. Le jeu n'a pas besoin de ce fichier."""
import json, os, re, subprocess, sys
import numpy as np
from scipy import ndimage as nd
ICI = os.path.dirname(os.path.abspath(__file__))
L={'perdiguere':(42.705,.502,'granite'),'neouvielle':(42.845,.130,'granite'),'argentiere':(45.90,6.93,'granite'),'bavella':(41.81,9.21,'granite'),'carlit':(42.57,1.93,'granite'),'balaitous':(42.845,-.285,'granite'),'ailefroide':(44.885,6.37,'granite'),'estrop':(44.285,6.505,'gres'),'pelat':(44.265,6.70,'gres'),'crolles':(45.315,5.86,'calcaire'),'thabor':(45.11,6.56,'gres'),'casse':(45.66,6.80,'schiste'),'meije':(45.005,6.32,'granite'),
'gavarnie':(42.705,-.01,'calcaire'),'veymont':(44.87,5.52,'calcaire'),'aravis':(45.93,6.47,'calcaire'),'obiou':(44.775,5.84,'calcaire'),'montcalm':(42.675,1.40,'schiste'),'queyras':(44.70,6.95,'schiste'),'ossau':(42.843,-.438,'lave'),'cantal':(45.11,2.68,'lave'),'sancy':(45.53,2.81,'lave'),'cinto':(42.38,8.945,'lave')}
CODES={'granite':0,'lave':5,'calcaire':23,'gres':18,'schiste':14}      # le code de Sol.h
WMS="https://data.geopf.fr/wms-r/wms?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap&LAYERS=IGNF_LIDAR-HD_MNT_ELEVATION.ELEVATIONGRIDCOVERAGE.LAMB93&STYLES=&CRS=EPSG:2154&WIDTH=1536&HEIGHT=1536&FORMAT=image/geotiff"
def va(d,n):
    import rasterio; from rasterio.warp import transform
    la,lo,_=L[n]; f=f'{d}/{n}.tif'
    if not os.path.exists(f):
        (x,),(y,)=transform("EPSG:4326","EPSG:2154",[lo],[la]); x,y=round(x),round(y); subprocess.run(["curl","-sf","--retry","3","-m","100","-o",f,f"{WMS}&BBOX={x-3072},{y-3072},{x+3072},{y+3072}"])
    try: a=rasterio.open(f).read(1).astype('f4')
    except Exception: return None
    a[(a<-50)|(a>4900)]=np.nan; return a if np.isfinite(a).mean()>.3 else None
NOMS='p25 p50 p75 p90 p97 raide reste8 reste30 reste60 crete creux eboulis groupe8 groupe30 vif'.split()
def mesure(h,d=4.):
    """Ce que la pierre fait de ses versants : seulement la ou le terrain, vu a 120 m, penche de 22 a 50 degres."""
    h=h.astype('f4'); ok=np.isfinite(h); h=np.where(ok,h,0); ok=nd.uniform_filter((~ok).astype('f4'),81)<1e-4
    G={s:nd.gaussian_filter(h,s) for s in (1.5,2,6,8,15)}
    def p(g): y,x=np.gradient(g,d); return np.degrees(np.arctan(np.hypot(x,y)))
    a=p(h); g=p(G[15]); ok&=(nd.maximum_filter(a,3)>1)&(g>22)&(g<50); lap=nd.laplace(G[1.5])/d**2; b=p(G[6]); eb=(b>24)&(b<38)&(np.sqrt(np.maximum(nd.uniform_filter((h-G[2])**2,9),0))<.45)
    def groupe(r,w): v=np.sqrt(np.maximum(nd.uniform_filter(r*r,w),0))[ok]; return np.percentile(v,90)/max(np.percentile(v,25),1e-6)      # la pierre est-elle groupee en parois, ou pareille partout ?
    haut=(G[8]<G[2]-6)&ok; vif=-1e3*np.percentile(nd.laplace(G[2])[haut]/d**2,25) if haut.sum()>50 else 0      # les aretes sont-elles vives ?
    return np.array([*np.percentile(a[ok],(25,50,75,90,97)),100*(a[ok]>55).mean(),(h-G[2])[ok].std(),(G[2]-G[8])[ok].std(),(G[8]-G[15])[ok].std(),100*(lap[ok]<-.05).mean(),100*(lap[ok]>.05).mean(),100*eb[ok].mean(),groupe(h-G[2],25),groupe(G[2]-G[8],41),vif]),ok.mean()
def dit(n,m): print(f"{n:12s}",' '.join('%s %4.1f'%(q[:6],x) for q,x in zip(NOMS,m[0])),'sur %2.0f%%'%(100*m[1]),flush=True)
def apprend(d,plus=()):
    from concurrent.futures import ThreadPoolExecutor
    for n,la,lo,r in zip(*[iter(plus)]*4): assert r in CODES,r; L[n]=(float(la),float(lo),r)
    os.makedirs(d,exist_ok=True); V={}
    with ThreadPoolExecutor(4) as e: R=dict(zip(L,e.map(lambda n:va(d,n),L)))
    for n in L:
        if R[n] is None: print(n,': pas de LiDAR ici'); continue
        m=mesure(R[n]); dit(L[n][2][:3]+' '+n[:8],m); V.setdefault(L[n][2],[]).append(m[0])
    json.dump({k:[list(np.mean(v,0)),list(np.std(v,0))] for k,v in V.items()},open(d+'/cibles.json','w'))
    for k,v in V.items(): dit('= '+k,(np.mean(v,0),1))
def actuel(nom):
    """Le reglage du jeu, d'ou part la recherche."""
    t=open(ICI+'/Nuages/Source/Nuages/Sol.h').read().split('Taillant T[6] = {')[1].split(';')[0].replace('f',''); return np.array([[float(v) for v in l.split(',')] for l in re.findall(r'{([^{}]*)}',t)][['granite','lave','calcaire','gres','','schiste'].index(nom)])
def regle(nom,d,sol):
    from concurrent.futures import ThreadPoolExecutor
    C=json.load(open(d+'/cibles.json')); cible=np.array(C[nom][0]); ecart=np.maximum(np.mean([c[1] for c in C.values()],0),.06*cible); subprocess.run(['g++','-O3','-march=native','-ffast-math','-fopenmp','-std=c++20',ICI+'/essais/regle.cpp','-o',d+'/regle'],check=True)
    P=subprocess.Popen([d+'/regle',str(CODES[nom]),d+'/sol.brut',sol],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True); W=np.ones(15); W[:2]=.5; W[9:12]=.7; Q=ThreadPoolExecutor(4)
    def note(u): P.stdin.write(' '.join('%g'%v for v in np.exp(u))+'\n'); P.stdin.flush(); assert P.stdout.readline(); m=np.mean(list(Q.map(lambda a:mesure(a)[0],np.fromfile(d+'/sol.brut','f4').reshape(-1,1100,1100))),0); return np.sqrt(W)*np.clip((m-cible)/ecart,-5,5),m
    bas,haut=np.log([.45,15,3,2500,.5,1000,1.6,.05,.3,.4]),np.log([.9,100,50,10000,1.5,10000,2.3,.4,1.,.9]); u0=np.log(actuel(nom)); r0,m0=note(u0); essais=[(float(r0@r0),u0,m0)]; print('%.2f'%essais[0][0],flush=True); J=np.zeros((15,10))
    for k in range(10): p=.2 if u0[k]+.2<haut[k] else -.2; J[:,k]=(note(u0+p*(np.arange(10)==k))[0]-r0)/p      # ce que fait chaque reglage
    for t in (1.,.5):      # Gauss-Newton, sans s'eloigner de plus d'un tiers ou presque : de bons chiffres peuvent cacher une montagne fausse, a regarder avant d'adopter
        u=np.clip(u0-t*np.linalg.solve(J.T@J+8*np.eye(10),J.T@r0),bas,haut); r,m=note(u); essais.append((float(r@r),u,m)); print('%.2f'%essais[-1][0],flush=True)
    _,u,m=min(essais,key=lambda a:a[0]); P.stdin.close(); print(nom,'{',', '.join(q+'f' if '.' in q else q+'.f' for q in ('%.3g'%v if v<100 else '%.0f'%v for v in np.exp(u))),'}'); print(' '.join('%s %.1f/%.1f'%z for z in zip(NOMS,m,cible)),'(calcule / vrai)')
MONDE={'perdiguere':(42.70,.50),'montblanc':(45.88,6.95),'ecrins':(44.92,6.32),'corse':(42.35,8.98),'khumbu':(27.90,86.85),'tatras':(49.19,20.08),'sierra':(37.10,-118.60),'karwendel':(47.42,11.45),'bernina':(46.40,9.90),'zagros':(32.60,49.90),'taurus':(37.80,35.15),'andes':(-10.30,-76.90)}
BANDES=(.25,.5,1,2,4,8,16,40)
def loin(d,n,N=1200,p=32.55):
    import math,rasterio; from rasterio.transform import from_origin; from rasterio.warp import Resampling,reproject
    f=f'{d}/monde-{n}.npy'
    if os.path.exists(f): return np.load(f)
    la,lo=MONDE[n]; o=np.full((N,N),np.nan,'f4'); e=.25/math.cos(math.radians(la))
    for y in {math.floor(la-.25),math.floor(la+.25)}:
        for x in {math.floor(lo-e),math.floor(lo+e)}:
            a=f"Copernicus_DSM_COG_10_{'N' if y>=0 else 'S'}{abs(y):02d}_00_{'E' if x>=0 else 'W'}{abs(x):03d}_00_DEM"; q=np.full((N,N),np.nan,'f4')
            with rasterio.open(f"/vsicurl/https://copernicus-dem-30m.s3.amazonaws.com/{a}/{a}.tif") as s: reproject(rasterio.band(s,1),q,dst_transform=from_origin(-N*p/2,N*p/2,p,p),dst_crs=f"+proj=laea +lat_0={la} +lon_0={lo} +datum=WGS84 +units=m",resampling=Resampling.bilinear,dst_nodata=np.nan)
            o=np.where(np.isnan(o),q,o)
    assert np.isfinite(o).all(),n; np.save(f,o); return o
def formes(h,p=32.55):
    """Un carre de 39 km : pentes mediane et raide (degres), part presque plate (%), denivelee dans 2, 5 et 10 km, puis hauteur (ecart-type, m) des formes de chaque largeur de BANDES (km)."""
    h=h.astype('f8'); N=len(h); y,x=np.gradient(h,p); s=np.degrees(np.arctan(np.hypot(x,y))); r=[np.median(s),np.percentile(s,90),100*(s<5).mean()]
    for k in (2,5,10): m=int(k*500/p); a=nd.maximum_filter(h[::2,::2],m)-nd.minimum_filter(h[::2,::2],m); r.append(np.median(a[m//2:-m//2,m//2:-m//2]))
    y,x=np.mgrid[:N,:N]/N-.5; A=np.c_[x.ravel(),y.ravel(),np.ones(N*N)]; w=np.outer(np.hanning(N),np.hanning(N)); g=(h-(A@np.linalg.lstsq(A[::37],h.ravel()[::37],rcond=None)[0]).reshape(N,N))*w; F=np.abs(np.fft.rfft2(g))**2; F[:,1:-1]*=2; l=1e-3/np.maximum(np.hypot(np.fft.rfftfreq(N,p)[None],np.fft.fftfreq(N,p)[:,None]),1e-9)
    return np.array(r+[np.sqrt(F[(l>=a)&(l<b)].sum()/N**4/(w**2).mean()) for a,b in zip(BANDES,BANDES[1:])])
def grand(d,sol):
    from concurrent.futures import ThreadPoolExecutor
    os.makedirs(d,exist_ok=True); subprocess.run(['g++','-O3','-march=native','-ffast-math','-fopenmp','-std=c++20',ICI+'/essais/grand.cpp','-o',d+'/grand'],check=True); subprocess.run([d+'/grand',sol,d+'/grand.brut'],check=True)
    with ThreadPoolExecutor(4) as e: V=np.array(list(e.map(lambda n:formes(loin(d,n)),MONDE))); J=np.array(list(e.map(formes,np.fromfile(d+'/grand.brut','f4').reshape(-1,1200,1200))))
    for n,v,j in zip(['pente','raide','plat %','2 km','5 km','10 km']+['%g-%g km'%q for q in zip(BANDES,BANDES[1:])],np.median(V,0),np.median(J,0)): print('%-10s vrai %5.0f   jeu %5.0f   %+4.0f %%'%(n,v,j,100*(j/v-1)))
def essaie():      # un versant lisse de 35 degres est un eboulis ; casse par des bosses, non
    y,x=np.mgrid[:500,:500]*4.; h=x*np.tan(np.radians(35)); m,_=mesure(h); assert np.allclose(m[:5],35,atol=.1) and m[5]==0 and m[11]>99,m; m,_=mesure(h+6*np.sin(x/5)*np.sin(y/5)); assert m[11]<1 and m[9]>5 and m[4]>45,m
    y,x=np.mgrid[:1200,:1200]*32.55; f=formes(100*np.sin(2*np.pi*x/6000)); assert np.argmax(f[6:])==4 and abs(f[10]-70.7)<4 and abs(f[3]-120)<10 and abs(f[5]-200)<2 and 2<f[0]<6,f; print("Tout est bon.")
if __name__=='__main__':
    a=sys.argv[1:]
    if a==['--test']: essaie()
    elif a[:1]==['--grand'] and len(a)==3: grand(a[1],a[2])
    elif a[:1]==['--regle'] and len(a)==4 and a[1] in CODES: regle(a[1],a[2],a[3])
    elif a and a[0][0]!='-' and len(a)%4==1: apprend(a[0],a[1:])
    else: sys.exit(__doc__)
