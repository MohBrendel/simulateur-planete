"""Textures de roche tirées des photos : morceaux choisis, ombres retirées, cousus en carreaux de 2048 px sans raccord, avec relief, normale et rugosité.
python3 matieres.py [nom ...]
python3 matieres.py perdiguere dossier : le granite des photos du Perdiguère, rangé dans photos-perdiguere.zip, que sols.py préfère à photos.zip (jamais dans le dépôt)"""
import cv2,glob,sys,os,json,zipfile,numpy as np
from PIL import Image,ImageOps
U='/mnt/user-data/uploads/';N,PAS,REC=2048,128,72;TP=PAS+REC
# nom : morceaux (photo, x0 y0 x1 y1 en fraction), pixels par mètre de la photo, albédo moyen visé, réduction des ombres
M={'RhyoliteParoi':([('c8f472b3',.24,.40,.50,.74),('c8f472b3',.50,.40,.78,.62),('c8f472b3',.14,.60,.62,.80),('c8f472b3',.55,.62,.80,.80)],300,(.165,.138,.108),.62),
'RhyoliteLichen':([('9d929a9e',.60,.84,1.,1.),('9d929a9e',.90,.36,1.,.66),('9d929a9e',.44,.86,.80,1.)],430,(.180,.170,.125),.62),
'RhyoliteEboulis':([('a8891cc3',.36,.64,.88,.98),('a8891cc3',.05,.62,.42,.95)],110,(.255,.208,.165),.7),
'Granite':([('c927cfb8',.63,.775,.95,.905),('eace9e1d',.35,.47,.52,.57),('c927cfb8',.37,.31,.53,.52)],420,(.345,.328,.290),.8),
'GranitePatine':([('eace9e1d',.16,.50,.38,.68),('eace9e1d',.34,.62,.58,.76),('c927cfb8',.36,.30,.54,.54)],420,(.215,.192,.145),.7),
'GraniteEboulis':([('1dda9c84',.04,.66,.56,.88),('1dda9c84',.50,.74,.80,.90)],70,(.315,.285,.245),.75),
'CorneenneParoi':([('6ec60ded',.66,.73,.815,.845)],260,(.190,.115,.072),.65),
'CorneenneEboulis':([('f62ce17f',.50,.78,.80,.95),('76b4a95a',.60,.84,.93,.97)],90,(.225,.140,.090),.7)}
# les mêmes carreaux, pris au Perdiguère ; en plus : de combien réduire la photo pour garder les mêmes pixels par mètre (estimé à l'oeil)
PERDIGUERE={'Granite':([('047',.04,.56,.96,.97),('076',.03,.60,.55,.72)],420,(.345,.335,.310),.8,.7),
'GranitePatine':([('076',.04,.14,.72,.52),('046',.20,.62,.66,.95)],420,(.215,.198,.168),.7,1.),
'GraniteEboulis':([('014',.60,.56,.92,.84),('042',.02,.82,.85,.99)],70,(.315,.295,.260),.75,.4)}
lin=lambda c:np.where(c<=.04045,c/12.92,((c+.055)/1.055)**2.4).astype('f4');srgb=lambda c:np.where(c<=.0031308,c*12.92,1.055*np.maximum(c,1e-6)**(1/2.4)-.055)
G=lambda a,s:cv2.GaussianBlur(a,(0,0),s,borderType=cv2.BORDER_REFLECT)
GW=lambda a,s:cv2.GaussianBlur(cv2.copyMakeBorder(a,256,256,256,256,cv2.BORDER_WRAP),(0,0),s)[256:-256,256:-256]
def morceau(k,a,b,c,d,cible,ombre,reduit=1.):
    i=np.asarray(ImageOps.exif_transpose(Image.open(glob.glob(U+k+'*')[0])).convert('RGB'));h,w=i.shape[:2];i=lin(i[int(b*h):int(d*h),int(a*w):int(c*w)]/255.);e=max(reduit,(TP+60)/min(i.shape[:2]))
    if e!=1:i=cv2.resize(i,None,fx=e,fy=e,interpolation=cv2.INTER_CUBIC if e>1 else cv2.INTER_AREA)
    i=np.maximum(i,1e-4);l=i@np.array([.2126,.7152,.0722],'f4');g=G(l,min(l.shape)*.09);r=l/g # lumière générale retirée
    r2=np.clip(r,.02,4)**ombre;i=i/l[...,None]*r2[...,None] # ombres des fissures adoucies
    for q in range(3):i[...,q]*=cible[q]/np.median(i[...,q])
    return np.clip(i,.004,.9).astype('f4')
def coupe(e): # chemin de moindre écart, de haut en bas ; masque = 1 à droite du chemin
    c=e.copy()
    for y in range(1,len(c)):p=np.pad(c[y-1],1,constant_values=1e9);c[y]+=np.minimum(np.minimum(p[:-2],p[1:-1]),p[2:])
    m=np.ones_like(e);x=int(c[-1].argmin())
    for y in range(len(c)-1,-1,-1):
        m[y,:x]=0
        if y:a=max(0,x-1);x=a+int(c[y-1,a:x+2].argmin())
    return m
def couds(src,g):
    T=np.zeros((N,N,3),'f4');F=np.zeros((N,N),bool);lo=[np.log(s) for s in src];used=[];tot=sum(s.shape[0]*s.shape[1] for s in src)
    for j in range(N//PAS):
        for i in range(N//PAS):
            Y=(np.arange(TP)+j*PAS)%N;X=(np.arange(TP)+i*PAS)%N;d=T[np.ix_(Y,X)];f=F[np.ix_(Y,X)];best=[]
            for k,s in enumerate(lo):
                hh,ww=s.shape[0]-TP,s.shape[1]-TP
                for _ in range(max(12,int(360*s.shape[0]*s.shape[1]/tot))):
                    y,x=g.integers(0,hh+1),g.integers(0,ww+1);p=s[y:y+TP:4,x:x+TP:4];ff=f[::4,::4];e=((p-np.log(np.maximum(d[::4,::4],1e-4)))**2).sum(-1)[ff].mean() if ff.any() else 0
                    e+=sum(.09*(1-max(abs(u[1]-y),abs(u[2]-x))/110)*(3 if max(min(abs(u[3]-j),16-abs(u[3]-j)),min(abs(u[4]-i),16-abs(u[4]-i)))<5 else 1) for u in used if u[0]==k and max(abs(u[1]-y),abs(u[2]-x))<110);best.append((e+1e-4*g.random(),k,y,x))
            best.sort();_,k,y,x=best[int(g.integers(0,3))];used.append((k,y,x,j,i));p=src[k][y:y+TP,x:x+TP];er=((np.log(p)-np.log(np.maximum(d,1e-4)))**2).sum(-1);m=np.ones((TP,TP),'f4')
            if f[TP//2,:REC].all():m[:,:REC]*=coupe(er[:,:REC])
            if f[TP//2,-REC:].all():m[:,-REC:]*=coupe(er[:,::-1][:,:REC])[:,::-1]
            if f[:REC,TP//2].all():m[:REC]*=coupe(er[:REC].T).T
            if f[-REC:,TP//2].all():m[-REC:]*=coupe(er[::-1][:REC].T).T[::-1]
            m=cv2.GaussianBlur(m,(0,0),2.2);m=np.where(f,m,1)[...,None];T[np.ix_(Y,X)]=d*(1-m)+p*m;F[np.ix_(Y,X)]=True
    return T
def main():
    os.makedirs('mat',exist_ok=True);I=json.load(open('mat/tailles.json')) if os.path.exists('mat/tailles.json') else {}
    for nom in NOMS or M:
        zs,ppm,cible,om,*reduit=M[nom];g=np.random.default_rng(3);src=[morceau(*z,cible,om,*reduit) for z in zs];src=[v for s in src for v in(s,s[:,::-1].copy())];T=couds(src,g)
        lb=GW(T@np.array([.2126,.7152,.0722],'f4'),170);T/=(lb/lb.mean())[...,None]**.8 # pas de grande tache qui trahirait la répétition
        for q in range(3):T[...,q]*=cible[q]/T[...,q].mean()
        l=np.log(np.maximum(T@np.array([.2126,.7152,.0722],'f4'),1e-3));H=np.zeros_like(l);a=GW(l,1.)
        for s,w in((2,.10),(4,.16),(8,.26),(16,.40),(32,.6),(64,.75)):b=GW(l,s);H+=w*(a-b);a=b # creux = sombre, à chaque échelle
        lo,hi=np.quantile(H,[.004,.996]);H=np.clip((H-lo)/(hi-lo),0,1)
        cv2.imwrite(f'mat/{nom}_Couleur.png',(srgb(np.clip(T,0,1))[...,::-1]*255).round().astype('u1'));cv2.imwrite(f'mat/{nom}_Hauteur.png',(H*65535).astype('u2'))
        I[nom]=dict(metres=N/ppm,moyenne=[float(x) for x in cible]);print(nom,N/ppm,'m',flush=True)
    json.dump(I,open('mat/tailles.json','w'),indent=1)
if __name__=='__main__':
    # contrôle : les bords opposés d'un carreau se ressemblent autant que deux colonnes voisines
    NOMS=sys.argv[1:]
    if NOMS[:1]==['perdiguere']:U,M,NOMS=NOMS[1]+'/',PERDIGUERE,list(PERDIGUERE)
    main()
    for f in glob.glob('mat/*_Couleur.png'):t=cv2.imread(f).astype('f4');b=abs(t[:,0]-t[:,-1]).mean();v=abs(t[:,1000]-t[:,1001]).mean();assert b<v*1.8,(f,b,v)
    if M is PERDIGUERE:
        with zipfile.ZipFile('photos-perdiguere.zip','w') as z:
            for nom in NOMS:
                for k in('Couleur','Hauteur'):i=cv2.imread(f'mat/{nom}_{k}.png');ok,o=cv2.imencode('.jpg',i,[cv2.IMWRITE_JPEG_QUALITY,92]);assert ok;z.writestr(f'{nom}_{k}.jpg',o.tobytes())
