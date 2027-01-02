#!/usr/bin/env python3
"""Ce que les vrais massifs apprennent au generateur. Le relief vient du LiDAR HD de l'IGN (licence ouverte), 6 km autour de chaque sommet, un point tous les 4 m.

  python3 nuages/unreal/massifs.py dossier [nom lat lon roche ...]      telecharge les massifs dans dossier et mesure leurs pentes, leurs aretes et leurs eboulis ; on peut en ajouter, en France
  python3 nuages/unreal/massifs.py --regle roche dossier sol.bin [secondes]      cherche le reglage de Taillant (Sol.h) dont les montagnes ressemblent a la moyenne des massifs de cette roche
  python3 nuages/unreal/massifs.py --test
Besoin de numpy et scipy ; rasterio pour telecharger, g++ pour regler. Le jeu n'a pas besoin de ce fichier."""
import json, os, subprocess, sys, time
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
NOMS='p25 p50 p75 p90 p97 raide reste8 reste30 reste60 crete creux eboulis'.split()
def mesure(h,d=4.):
    """Ce que la pierre fait de ses versants : seulement la ou le terrain, vu a 120 m, penche de 22 a 50 degres."""
    h=h.astype('f4'); ok=np.isfinite(h); h=np.where(ok,h,0); ok=nd.uniform_filter((~ok).astype('f4'),81)<1e-4
    G={s:nd.gaussian_filter(h,s) for s in (1.5,2,6,8,15)}
    def p(g): y,x=np.gradient(g,d); return np.degrees(np.arctan(np.hypot(x,y)))
    a=p(h); g=p(G[15]); ok&=(nd.maximum_filter(a,3)>1)&(g>22)&(g<50); lap=nd.laplace(G[1.5])/d**2; b=p(G[6]); eb=(b>24)&(b<38)&(np.sqrt(np.maximum(nd.uniform_filter((h-G[2])**2,9),0))<.45)
    return np.array([*np.percentile(a[ok],(25,50,75,90,97)),100*(a[ok]>55).mean(),(h-G[2])[ok].std(),(G[2]-G[8])[ok].std(),(G[8]-G[15])[ok].std(),100*(lap[ok]<-.05).mean(),100*(lap[ok]>.05).mean(),100*eb[ok].mean()]),ok.mean()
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
def regle(nom,d,sol,temps=150.):
    C=json.load(open(d+'/cibles.json')); cible=np.array(C[nom][0]); ecart=np.maximum(np.mean([c[1] for c in C.values()],0),.06*cible); subprocess.run(['g++','-O3','-march=native','-ffast-math','-fopenmp','-std=c++20',ICI+'/essais/regle.cpp','-o',d+'/regle'],check=True)
    P=subprocess.Popen([d+'/regle',str(CODES[nom]),d+'/sol.brut',sol],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True); W=np.ones(12); W[9:]=.7
    def note(x): P.stdin.write(' '.join('%g'%v for v in x)+'\n'); P.stdin.flush(); assert P.stdout.readline(); m=np.mean([mesure(a)[0] for a in np.fromfile(d+'/sol.brut','f4').reshape(2,1100,1100)],0); return float((W*np.minimum(((m-cible)/ecart)**2,25)).mean()),m
    bas,haut=np.array([.3,3,0,40,200,.3,300,.8,.03,.2,.2]),np.array([1.,80,70,180,6000,1.9,8000,2.5,1.,1.6,1.]); x=np.array([.6,22,22,90,2200,1.5,1500,1.3,.2,.85,.55]); g=np.random.default_rng(1); n,m=note(x); t=time.time(); e=.35
    while time.time()-t<temps:      # au hasard, de plus en plus pres du meilleur
        y=x.copy(); q=g.random(11)<.4; y[q]*=np.exp(e*g.normal(size=q.sum())); y=np.clip(y,bas,haut); a,b=note(y); e=min(.5,e*1.15) if a<n else max(.1,e*.96)
        if a<n: n,m,x=a,b,y; print('%.2f'%n,flush=True)
    P.stdin.close(); print(nom,'{',', '.join('%.4gf'%v if '.' in '%.4g'%v else '%.4g.f'%v for v in x),'}'); print(' '.join('%s %.1f/%.1f'%z for z in zip(NOMS,m,cible)),'(calcule / vrai)')
def essaie():      # un versant lisse de 35 degres est un eboulis ; casse par des bosses, non
    y,x=np.mgrid[:500,:500]*4.; h=x*np.tan(np.radians(35)); m,_=mesure(h); assert np.allclose(m[:5],35,atol=.1) and m[5]==0 and m[11]>99,m; m,_=mesure(h+6*np.sin(x/5)*np.sin(y/5)); assert m[11]<1 and m[9]>5 and m[4]>45,m; print("Tout est bon.")
if __name__=='__main__':
    a=sys.argv[1:]
    if a==['--test']: essaie()
    elif a[:1]==['--regle'] and len(a) in (4,5) and a[1] in CODES: regle(a[1],a[2],a[3],*map(float,a[4:]))
    elif a and a[0][0]!='-' and len(a)%4==1: apprend(a[0],a[1:])
    else: sys.exit(__doc__)
