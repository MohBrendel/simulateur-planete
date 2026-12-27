"""Du niveau méso au massif : python3 point.py plaque i j -> out6/site.txt (couches, plis, failles, altitude, rivières, climat, sol meuble). Sans i j : propose des points. plaque : un numéro, ou « zone »."""
import numpy as np,sys,re
N=sys.argv[1];f=open(f'out/meso_{N}.bin','rb');n,dx,la0,lo0=np.fromfile(f,'f4',4);n=int(n);h,lac,Q,pl,ro,ic,pq,cv,rc,ax,ay,am,ci,db,cra,tp=np.fromfile(f,'f4').reshape(16,n,n);R=6371.;a0,o0=np.radians(la0),np.radians(lo0);K=round(5/dx) # mailles pour 5 km
SO=np.fromfile(f'out/meso_{N}_sol.bin',np.dtype([('sol','u1'),('cote','u1'),('ep','u2'),('fal','u2'),('l',[('r','u1'),('a','u1'),('e','u2')],8)])).reshape(n,n) # âge en 2 Ma (255 : socle), épaisseurs : sol en dm, couches en m (65535 : sans fond)
def lieu(i,j):
    x,y=(i+.5-n/2)*dx,(n/2-j-.5)*dx;r=np.hypot(x,y)+1e-6;c=r/R;return np.arcsin(np.cos(c)*np.sin(a0)+y*np.sin(c)*np.cos(a0)/r),o0+np.arctan2(x*np.sin(c),r*np.cos(a0)*np.cos(c)-y*np.sin(a0)*np.sin(c))
NOM=re.findall(r'^ \{"([^"]+)"',open('roches.hpp').read(),re.M);C_={k:i for i,k in enumerate(NOM)} # roches de la planète
if len(sys.argv)<4:
    jj,ii=np.mgrid[0:n,0:n];la=np.degrees(lieu(ii,jj)[0]);m_=12*K;ok=(h>250)&(ic<5)&(ii>m_)&(jj>m_)&(ii<n-m_)&(jj<n-m_);rel=np.abs(am)
    haut=SO['l']['r'][...,0];age=SO['l']['a'][...,0];sol=SO['sol'];est=lambda *k:np.isin(haut,[C_[q] for q in k])
    for nom,s in(('faille coulissante',ok*(db<14)*(np.abs(ci)>2)*(h>900)*(np.abs(ci)*rel)),('chaine plissee',ok*(db>60)*(age<255)*(h>1200)*rel),('socle, roches vertes',ok*(cra>.8)*est('Amphibolite')*(np.abs(la)+h*.02)),('arc volcanique',ok*est('Andésite','Tuf','Ignimbrite','Rhyolite')*(age<=10)*(cv>2)*h),
      ('plateau de basalte',ok*est('Basalte')*(SO['l']['e'][...,0]>400)*(am<400)*h),('calcaire, craie',ok*est('Calcaire','Dolomie','Craie')*(am<500)*h),('granite',ok*est('Granite','Diorite')*h),('dunes',ok*(sol==C_['Dunes'])*SO['ep']),('lœss',ok*(sol==C_['Loess'])*rel),('moraine',ok*(sol==C_['Moraine'])*rel)):
        s=s.copy();print(nom,end=' : ')
        for _ in range(4):
            j,i=np.unravel_index(s.argmax(),s.shape)
            if s[j,i]<=0:break
            print((int(i),int(j)),'lat %.0f alt %.0f coulissage %.1f cm/an, bord à %.0f km'%(la[j,i],h[j,i],ci[j,i],db[j,i]),end=' | ');s[max(0,j-60*K):j+60*K,max(0,i-60*K):i+60*K]=0
        print()
    sys.exit()
i0,j0=int(sys.argv[2]),int(sys.argv[3]);la,lo=lieu(i0,j0)
RO=re.findall(r'^ \{"([^"]+)",',open('geo.hpp').read(),re.M);assert len(RO)==50,'table des roches de geo.hpp illisible';G_={k:i for i,k in enumerate(RO)} # roches du massif
g=np.random.default_rng(i0*7919+j0);C=float(cra[j0,i0]);v=lambda a,r:a[j0-r*K:j0+r*K+1,i0-r*K:i0+r*K+1];Am=float(v(am,3).max())
M=np.array([[h[j0+b*K-K//2:j0+b*K+K//2+1,i0+a*K-K//2:i0+a*K+K//2+1].mean() for a in range(-4,5)] for b in range(-4,5)],float)
# la pile : celle du point, prise là où elle est la moins usée dans les 40 km ; les vallées y descendent
ici=SO['l'][j0,i0];Z=v(h,4);V=v(SO['l'],4);meme=((V['r']==ici['r'][0])&(V['a']==ici['a'][0])&(V['e']>0)).any(-1)&(Z>0);jj,ii=np.unravel_index(np.where(meme,Z,-1e9).argmax(),Z.shape);ztop=float(Z[jj,ii])
L=[(NOM[r],int(a),float(e)) for r,a,e in V[jj,ii] if e>0]
L=L[:next((k+1 for k,q in enumerate(L) if q[2]>=65535),len(L))]
def alterne(e,pas,*q): # bancs alternés : (roche, part)
    m=max(1,round(e/pas));return [(k,p_*e/m) for _ in range(m) for k,p_ in q]
def detail(k,e): # une couche de la planète devient ses vrais bancs
    if k=='Calcaire':return alterne(e,420,('Calcaire',.40),('Marne',.05),('Calcaire blanc',.45),('Dolomie litée',.10))
    if k=='Dolomie':return alterne(e,360,('Dolomie',.75),('Dolomie litée',.25))
    if k=='Couches mêlées':return alterne(e,160,('Grauwacke',.40),('Schiste',.35),('Marne',.25))
    if k=='Grauwacke':return alterne(e,140,('Grauwacke',.75),('Schiste',.25))
    if k=='Andésite':return alterne(e,130,('Andésite',.70),('Tuf',.30))
    if k=='Basalte bulleux':return [('Scories',e)]
    return [({'Grès dur':'Grès','Argilite':'Schiste','Basalte':'Basalte en coulées'}.get(k,k),e)]
def socle(k,e): # sous les couches datées : ce qu'un massif montre de la racine d'une vieille chaîne
    if k=='Granite':q=[('Granite alpin',330),('Cornéenne',55),('Granite alpin',95),('Gneiss',120),('Marbre',30),('Cornéenne',45),('Schiste',25),('Gneiss',140),('Granite alpin',540),('Cornéenne',55),('Granite alpin',330)]
    elif k=='Diorite':q=[('Diorite',260),('Gabbro',90),('Diorite',180),('Granite alpin',120),('Diorite',300)]
    elif k=='Gneiss':q=[('Gneiss',150),('Granite alpin',60),('Gneiss',120),('Amphibolite',26),('Quartzite',22),('Gneiss',210),('Granite alpin',90),('Micaschiste',60),('Gneiss',240)]
    elif k=='Amphibolite':q=[('Roche verte',150),('Quartzite',22),('Amphibolite',120),('Roche verte',90),('Serpentinite',40),('Gneiss',210)]
    elif k=='Micaschiste':q=[('Micaschiste',170),('Quartzite',18),('Micaschiste',120),('Gneiss',80),('Marbre',24)]
    elif k=='Ardoise':q=[('Ardoise',190),('Quartzite',30),('Ardoise',140),('Schiste',50)]
    else:q=[(k if k in G_ else 'Gneiss',300)]
    e=min(e,2600);o=[]
    while e>0:
        for a,b in q:o.append((a,min(b,e)));e-=b;
        if e<=0:break
    return [z for z in o if z[1]>0]
P=[];prof=0;cou=0
for k,a,e in L:
    if prof>4200:break
    e=min(e,4300-prof) if a<255 else min(e,2600);P+=detail(k,e) if a<255 else socle(k,e);prof+=e;cou+=e*(a<255)
P+=[(P[-1][0],2500)]
volc=lambda k:k in('Andésite','Tuf','Ignimbrite','Rhyolite')
typ=1 if volc(NOM[ici['r'][0]]) and ici['a'][0]<=10 and cv[j0,i0]>2 else 3 if cou<250 else 0
if typ==1: # volcan : coulées, cendres et scories en alternance sur 2 600 m, puis le vieux pays dessous
    P=[('Tuf',6)];e=6
    while e<2600:
        k=['Andésite','Tuf','Andésite','Scories','Andésite','Tuf'][len(P)%6];q=min(2600-e,{'Andésite':g.uniform(9,46),'Tuf':g.uniform(5,26),'Scories':g.uniform(3,12)}[k]);P.append((k,q));e+=q
    P+=[('Gneiss',300),('Granite',2500)]
P=[(G_[k],e) for k,e in P if e>0];l=np.hypot(ax[j0,i0],ay[j0,i0]);A=np.arctan2(-ay[j0,i0],ax[j0,i0]) if l>.05 else g.uniform(0,3) # y du massif vers le sud
# failles coulissantes : direction du bord de plaque, sens et vitesse ; la principale, et ses sœurs plus faibles
F=[];c=float(ci[j0,i0]);d=float(db[j0,i0]);gx=db[j0,i0+3*K]-db[j0,i0-3*K];gy=db[j0+3*K,i0]-db[j0-3*K,i0];gl=np.hypot(gx,gy)+1e-6
if abs(c)>.8 and d<110:
    a=np.arctan2(-gy,-gx);q=np.exp(-d/35) # normale vers l'autre plaque ; le côté d>0 est de l'autre côté : il glisse en sens inverse
    F=[(a,(d*1000 if d<14 else 2600)*(d>6),-np.sign(c)*min(4200,abs(c)*900*q+500),55*q+15),(a+.12,-3300,-np.sign(c)*700,14),(a-.16,3900,-np.sign(c)*450,9)]
nei=(float(tp[j0,i0])+5)/.0062-250*pl[j0,i0]
riv=[] # rivières qui entrent dans le cadre de 32 km
for j in range(j0-6*K,j0+6*K+1):
    for i in range(i0-6*K,i0+6*K+1):
        k=int(rc[j,i]);b,a_=divmod(k,n);dedans=lambda i,j:max(abs(i-i0),abs(j-j0))<=2.5*K
        if not dedans(i,j) and dedans(a_,b) and Q[j,i]>3e7:riv.append((float((a_-i0)*dx*1e3),float((b-j0)*dx*1e3),float(Q[j,i])))
with open('out6/site.txt','w') as o:
    print(typ,(i0*31+j0*17)%900+60,max(ztop,M.max())+(60+200*min(1.,Am/900) if typ==0 else 300),A,min(1.,Am/900),C,np.clip(pl[j0,i0],.1,4),nei,Am,file=o);print(len(P),*[f'{k} {e:.1f}' for k,e in P],file=o);print(len(F),*[f'{a} {b} {c_} {e}' for a,b,c_,e in F],file=o);print(*M.round(1).ravel(),file=o);print(len(riv),*[f'{x} {y} {q}' for x,y,q in riv],file=o)
    if typ==1:
        zb=float(np.percentile(M,35));H0=float(np.clip(1.8*(M.max()-zb),1600,2800));R0=4100*(H0/1800)**.6; # une maille de 5 km moyenne le cône : son sommet dépasse de 1,8 fois ce que le méso en montre
        rc=g.uniform(1500,1900);gy_,gx_=np.gradient(M);br=float(np.arctan2(-gy_[4,4],-gx_[4,4])+g.uniform(-.5,.5)) # la brèche s'ouvre vers le bas du pays
        x1,y1=g.uniform(-250,250,2);H1=g.uniform(880,1080);sc=[]
        for _ in range(int(g.integers(6,10))): # cônes de scories : sur la fissure, dans le sens du serrage
            d_=g.uniform(2300,6500)*g.choice([-1,1]);w=g.normal(0,650);sc.append((d_*np.cos(A)-w*np.sin(A),d_*np.sin(A)+w*np.cos(A),g.uniform(60,190)))
        sc.append((x1+2050*np.cos(br+.45),y1+2050*np.sin(br+.45),110.)) # un cône tout récent au pied
        print(zb,H0,R0,rc,br,x1,y1,H1,H1*1.75,g.uniform(210,300),g.uniform(130,190),len(sc),*[f'{a} {b} {c_}' for a,b,c_ in sc],file=o);print('volcan : base %.0f m, ancien sommet %.0f m, jeune sommet vers %.0f m, %d cônes de scories'%(zb,zb+H0,zb+H0*np.exp(-1.5*rc/R0)-540+H1,len(sc)))
    s=SO[j0,i0];sm_=NOM[s['sol']] if s['sol']<len(NOM) else '';so={'Sables glaciaires':'Sables','Sables côtiers':'Sables'}.get(sm_,sm_)
    # vent des deux saisons, tourné dans les axes du massif (x : colonnes, y : lignes de la carte de la plaque)
    ve=np.fromfile('out/vent.bin','f4').reshape(360,720,4)[min(359,int((90-np.degrees(la))*2)),int((np.degrees(lo)+180)*2)%720];axe=[(lambda q:np.array([(q[1]-lo+np.pi)%(2*np.pi)-np.pi,q[0]-la])*[np.cos(la),1])(lieu(i0+a_,j0+b_)) for a_,b_ in((1,0),(0,1))];axe=[q/np.hypot(*q) for q in axe]
    ve=[float(w@q) for w in(ve[:2],ve[2:]) for q in axe];cst=np.hypot(ve[0]+ve[2],ve[1]+ve[3])/2
    print(G_[so] if so in RO[41:] else -1,min(90.,s['ep']*.1),*ve,file=o)
print('type',('sédiments','volcans','','cristallin')[typ],'| lat %.1f lon %.1f'%(np.degrees(la),np.degrees(lo)),'| altitude %.0f à %.0f m | plis %.2f, sens %.0f°, craton %.2f | failles coulissantes %d%s | pluie %.1f m, neiges à %.0f m | rivières %d'%(M.min(),M.max(),min(1,Am/900),np.degrees(A),C,len(F),', décalage %.0f m'%F[0][2] if F else '',pl[j0,i0],nei,len(riv)))
print('sol :',sm_ or 'aucun','%.1f m'%(s['ep']*.1),'| vent constant à %.0f %%'%(100*cst),'| couches :',' | '.join(f'{k} {e:.0f} m' if e<65535 else k for k,a,e in L))
