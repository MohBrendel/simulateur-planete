"""Du niveau méso au massif : python3 point.py plaque i j -> out6/site.txt (couches, plis, failles, altitude, rivières, climat). Sans i j : propose des points."""
import numpy as np,sys,csv,os
N=sys.argv[1];f=open(f'out/meso_{N}.bin','rb');n,dx,la0,lo0=np.fromfile(f,'f4',4);n=int(n);h,lac,Q,pl,ro,ic,pq,cv,rc,ax,ay,am,ci,db,cra=np.fromfile(f,'f4').reshape(16,n,n)[:15];R=6371.;a0,o0=np.radians(la0),np.radians(lo0)
def lieu(i,j):
    x,y=(i+.5-n/2)*dx,(n/2-j-.5)*dx;r=np.hypot(x,y)+1e-6;c=r/R;return np.arcsin(np.cos(c)*np.sin(a0)+y*np.sin(c)*np.cos(a0)/r),o0+np.arctan2(x*np.sin(c),r*np.cos(a0)*np.cos(c)-y*np.sin(a0)*np.sin(c))
if len(sys.argv)<4:
    jj,ii=np.mgrid[0:n,0:n];la=np.degrees(lieu(ii,jj)[0]);ok=(h>250)&(ic<5)&(ii>60)&(jj>60)&(ii<n-60)&(jj<n-60);rel=np.abs(am)
    for nom,s in(('faille coulissante',ok*(db<14)*(np.abs(ci)>2)*(cv>-1)*(ro<5)*(ro>0)*(h>900)*(np.abs(ci)*rel)),('chaine plissee',ok*(db>60)*np.isin(ro,(1,2,4))*(h>1200)*rel),('craton, roches vertes',ok*(cra>.8)*(ro==11)*(np.abs(la)>38)*(np.abs(la)+h*.02)),('arc volcanique',ok*(ro==10)*(cv>2)*h)):
        s=s.copy();print(nom,end=' : ')
        for _ in range(4):
            j,i=np.unravel_index(s.argmax(),s.shape)
            if s[j,i]<=0:break
            print((int(i),int(j)),'lat %.0f alt %.0f coulissage %.1f cm/an, bord à %.0f km'%(la[j,i],h[j,i],ci[j,i],db[j,i]),end=' | ');s[max(0,j-60):j+60,max(0,i-60):i+60]=0
        print()
    sys.exit()
i0,j0=int(sys.argv[2]),int(sys.argv[3]);la,lo=lieu(i0,j0);p=np.array([np.cos(la)*np.cos(lo),np.cos(la)*np.sin(lo),np.sin(la)])
J=list(csv.DictReader(open('out/journal.csv')));L=np.radians(np.array([(float(r['lat']),float(r['lon'])) for r in J]));V=np.stack([np.cos(L[:,0])*np.cos(L[:,1]),np.cos(L[:,0])*np.sin(L[:,1]),np.sin(L[:,0])],-1);r=J[int((V@p).argmax())]
GRES,ANDE,CALC,MARN,SOCL,RHYO,GRAN,TUFV,DOLO,CONG,SCHI,GNEI,QUAR,MARB,BASA,MICR,GRAB,CORN,GMAR,GDOL,CBLA,DLIT,VERT,LAVE,SCOR,CEND=range(26)
g=np.random.default_rng(i0*7919+j0);S=ro[j0,i0];C=float(cra[j0,i0]);Am=float(am[j0-3:j0+4,i0-3:i0+4].max());M=h[j0-4:j0+5,i0-4:i0+5].astype(float)
couches=[(q.split(':')[0],float(q.split(':')[2])) for q in r['journal'].split('|')][::-1] # de haut en bas
sed=sum(e for k,e in couches if k not in('Socle','Andésite','Basalte'));typ=1 if S==10 else 3 if S in(0,9,11) or sed<250 else 0
def detail(k,e): # une couche de la planète devient plusieurs bancs réels ; à l'échelle d'un massif, 900 m au plus
    e=min(e,900)
    if k=='Calcaire de plateforme':return [(CALC,.34*e),(DOLO,.16*e),(MARN,.05*e),(CBLA,.45*e)]
    if k=='Marne':return [(MARN,.55*e),(DLIT,.12*e),(MARN,.33*e)]
    if k=='Grès continental':return [(GRES,.45*e),(CONG,.15*e),(GMAR,.40*e)]
    if k=='Flysch':m=max(3,int(e/45));return [q for _ in range(m) for q in((GMAR if g.random()<.4 else GRES,.55*e/m),(MARN,.45*e/m))]
    if k=='Molasse':return [(CONG,.35*e),(GRES,.25*e),(MARN,.20*e),(CONG,.20*e)]
    if k=='Évaporites':return [(MARN,.5*e),(DLIT,.5*e)]
    if k=='Houille':return [(GRES,.5*e),(SCHI,.5*e)]
    if k=='Dépôt de mer profonde':return [(SCHI,e)]
    if k in('Andésite','Basalte'):return [(ANDE,.6*e),(TUFV,.4*e)]
    return []
if typ==0:P=[q for k,e in couches for q in detail(k,e) if q[1]>4]+[(SCHI,300),(GNEI,2500)]
elif typ==1: # volcan : coulées, cendres et scories en alternance sur 2 600 m, puis le vieux pays dessous
    P=[(TUFV,6)];e=6
    while e<2600:
        k=[ANDE,TUFV,ANDE,SCOR,ANDE,TUFV][len(P)%6];q=min(2600-e,{ANDE:g.uniform(9,46),TUFV:g.uniform(5,26),SCOR:g.uniform(3,12)}[k]);P.append((k,q));e+=q
    P+=[(GNEI,300),(GRAN,2500)]
elif C>.35:P=[(GNEI,150),(GRAB,60),(GNEI,120),(VERT,150 if S==11 else 26),(QUAR,22),(VERT,90 if S==11 else 0),(GNEI,210),(GRAB,90),(SCHI,30),(GNEI,240),(GRAB,160),(GNEI,2500)] # craton : gneiss, granites, ceintures de roches vertes
else:P=[(GRAB,330),(CORN,55),(GRAB,95),(GNEI,120),(MARB,30),(CORN,45),(SCHI,25),(GNEI,140),(GRAB,210),(CORN,55),(GRAB,330),(GNEI,2300)]
P=[q for q in P if q[1]>0];l=np.hypot(ax[j0,i0],ay[j0,i0]);A=np.arctan2(-ay[j0,i0],ax[j0,i0]) if l>.05 else g.uniform(0,3) # y du massif vers le sud
# failles coulissantes : direction du bord de plaque, sens et vitesse ; la principale, et ses sœurs plus faibles
F=[];c=float(ci[j0,i0]);d=float(db[j0,i0]);gx=db[j0,i0+3]-db[j0,i0-3];gy=db[j0+3,i0]-db[j0-3,i0];gl=np.hypot(gx,gy)+1e-6
if abs(c)>.8 and d<110:
    a=np.arctan2(-gy,-gx);q=np.exp(-d/35) # normale vers l'autre plaque ; le côté d>0 est de l'autre côté : il glisse en sens inverse
    F=[(a,(d*1000 if d<14 else 2600)*(d>6),-np.sign(c)*min(4200,abs(c)*900*q+500),55*q+15),(a+.12,-3300,-np.sign(c)*700,14),(a-.16,3900,-np.sign(c)*450,9)]
Tm=27-50*abs(np.sin(la))**3;nei=(Tm+5)/.0062-250*pl[j0,i0]
riv=[] # rivières qui entrent dans le cadre de 32 km
for j in range(j0-6,j0+7):
    for i in range(i0-6,i0+7):
        k=int(rc[j,i]);b,a_=divmod(k,n);dedans=lambda i,j:max(abs(i-i0),abs(j-j0))<=2
        if not dedans(i,j) and dedans(a_,b) and Q[j,i]>3e7:riv.append(((a_-i0)*5000.,(b-j0)*5000.,float(Q[j,i])))
os.makedirs('out6',exist_ok=True)
with open('out6/site.txt','w') as o:
    print(typ,(i0*31+j0*17)%900+60,M.max()+(260 if typ==0 else 450),A,min(1.,Am/900),C,np.clip(pl[j0,i0],.1,4),nei,Am,file=o);print(len(P),*[f'{k} {e:.1f}' for k,e in P],file=o);print(len(F),*[f'{a} {b} {c_} {e}' for a,b,c_,e in F],file=o);print(*M.round(1).ravel(),file=o);print(len(riv),*[f'{x} {y} {q}' for x,y,q in riv],file=o)
    if typ==1:
        zb=float(np.percentile(M,35));H0=float(np.clip(1.8*(M.max()-zb),1600,2800));R0=4100*(H0/1800)**.6; # une maille de 5 km moyenne le cône : son sommet dépasse de 1,8 fois ce que le méso en montre
        rc=g.uniform(1500,1900);gy_,gx_=np.gradient(M);br=float(np.arctan2(-gy_[4,4],-gx_[4,4])+g.uniform(-.5,.5)) # la brèche s'ouvre vers le bas du pays
        x1,y1=g.uniform(-250,250,2);H1=g.uniform(880,1080);sc=[]
        for _ in range(int(g.integers(6,10))): # cônes de scories : sur la fissure, dans le sens du serrage
            d_=g.uniform(2300,6500)*g.choice([-1,1]);w=g.normal(0,650);sc.append((d_*np.cos(A)-w*np.sin(A),d_*np.sin(A)+w*np.cos(A),g.uniform(60,190)))
        sc.append((x1+2050*np.cos(br+.45),y1+2050*np.sin(br+.45),110.)) # un cône tout récent au pied
        print(zb,H0,R0,rc,br,x1,y1,H1,H1*1.75,g.uniform(210,300),g.uniform(130,190),len(sc),*[f'{a} {b} {c_}' for a,b,c_ in sc],file=o);print('volcan : base %.0f m, ancien sommet %.0f m, jeune sommet vers %.0f m, %d cônes de scories'%(zb,zb+H0,zb+H0*np.exp(-1.5*rc/R0)-540+H1,len(sc)))
print('type',('sédiments','volcans','','cristallin')[typ],'| lat %.1f lon %.1f'%(np.degrees(la),np.degrees(lo)),'| altitude %.0f à %.0f m | plis %.2f, sens %.0f°, craton %.2f | failles coulissantes %d%s | pluie %.1f m, neiges à %.0f m | rivières %d'%(M.min(),M.max(),min(1,Am/900),np.degrees(A),C,len(F),', décalage %.0f m'%F[0][2] if F else '',pl[j0,i0],nei,len(riv)));print('couches :',r['journal'])
