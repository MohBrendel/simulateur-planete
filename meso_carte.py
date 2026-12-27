"""Carte d'une plaque : python3 meso_carte.py N [x0 y0 côté] -> fin/Plaque N.png et fin/Plaque N roches.png ; avec un cadre (en mailles de 5 km), un détail agrandi."""
import numpy as np,cv2,sys
from carte_couches import POINT,NOMS,TEINTE,VRAIE,surface
N=sys.argv[1];f=open(f'out/meso_{N}.bin','rb');n,dx,la0,lo0=np.fromfile(f,'f4',4);n=int(n);h,lac,Q,pl,ro,ic,pq,cv,rc,ax,ay,am,ci,db,cra=np.fromfile(f,'f4').reshape(16,n,n)[:15];sol=np.fromfile(f'out/meso_{N}_sol.bin',POINT).reshape(n,n);E=1;cad=[int(v) for v in sys.argv[2:5]];n0=n;q0=Q*.45/3.156e7;x0=y0=0
if cad:
    a,b,c=cad;x0,y0=a,b;s=np.s_[b:b+c,a:a+c];h,lac,Q,pl,ro,ic,pq,cv=[v[s] for v in(h,lac,Q,pl,ro,ic,pq,cv)];sol=sol[s];E=max(1,round(1500/c));n=c
fl=lambda a,s:cv2.GaussianBlur(a,(0,0),s)
def rampe(v,xs,cs):cs=np.array(cs,float);return np.stack([np.interp(v,xs,cs[:,k]) for k in range(3)],-1)
g=np.random.default_rng(4);up=lambda a,k=cv2.INTER_CUBIC:a if E==1 else cv2.resize(a,None,fx=E,fy=E,interpolation=k)
terre=h>0;H=up(h.astype('f4'));T=up(terre.astype('f4'),cv2.INTER_LINEAR)>.5;H=np.where(T,np.maximum(H,1),np.minimum(H,-1))
br=fl(g.normal(0,1,H.shape).astype('f4'),1.2*E);br/=br.std();b2=fl(g.normal(0,1,H.shape).astype('f4'),6*E);b2/=b2.std()
# roche en surface, limites fondues ; pays sec plus clair et plus roux, pays humide plus sombre ; aucun végétal
vue=surface(sol);C=VRAIE[vue]*np.where((sol['sol']==37)|(sol['ep']>20),1,.97)[...,None];C=np.stack([up(fl(C[...,k].astype('f4'),1.0)) for k in range(3)],-1);P=up(fl(pl.astype('f4'),3));sec=np.clip(1-P/.55,0,1)[...,None];hum=np.clip((P-.8)/1.6,0,1)[...,None]
C=C*(1-.35*sec)+np.array([214,182,136])*.35*sec;C=C*(1-.30*hum)
C=C*(1+.05*br+.05*b2)[...,None];ha=np.clip((H-2600)/2200,0,1)[...,None];C=C*(1-.35*ha)+np.array([150,146,142])*.35*ha
mer=rampe(H,[-8000,-5500,-4000,-2500,-900,-150,0],[(8,16,40),(14,34,70),(20,50,92),(30,72,116),(48,104,142),(96,152,170),(136,184,186)])
I=up(ic.astype('f4'),cv2.INTER_LINEAR);gl=np.clip(I/35,0,1)[...,None];C=C*(1-gl)+np.array([232,238,244])*gl
def ombre(z,k,az=(-1,-1)):y,x=np.gradient(z);return (az[0]*x+az[1]*y)/k
rel=fl(H,.45*E)+25*br*np.clip(H/900,0,1)*(I<5);so=np.clip(1+ombre(rel,330/E**.8)*.62+ombre(fl(H,5*E),150/E**.6)*.25,.32,1.42);sm=np.clip(1+ombre(H,900/E**.8)*.7,.55,1.35)
im=np.where(T[...,None],C*so[...,None],mer*sm[...,None])
# fleuves : largeur selon le débit, épaissis sur la carte pour rester visibles
vus=(ic<5)&terre
q_=q0[y0:y0+n,x0:x0+n];j,i=np.nonzero((q_>(40 if E>1 else 120))&vus);o=np.argsort(q_[j,i]);j,i=j[o],i[o];rr=rc[y0:y0+n,x0:x0+n][j,i].astype(int);d=g.uniform(-.38,.38,(2,n0*n0)).astype('f4') # chaque point du fleuve est un peu décalé : méandres, pas d'escalier
k0=(j+y0)*n0+i+x0;pt=lambda k:np.stack([(k%n0-x0+.5+d[0][k])*E,(k//n0-y0+.5+d[1][k])*E],-1);A=pt(k0);B=pt(rr);ep=np.clip((q_[j,i]/1500)**.42,.25,3.4)*(E*.42 if E>1 else .95);cal8=np.zeros((n*E,n*E),'u1')
for (xa,ya),(xb,yb),w,f_ in zip(A,B,ep,np.clip(ep,.35,1)):cv2.line(cal8,(int(xa*16),int(ya*16)),(int(xb*16),int(yb*16)),int(255*f_),max(1,int(round(w))),cv2.LINE_AA,4)
cal=cal8.astype('f4')/255
cal=(cal*T)[...,None];im=im*(1-cal)+np.array([26,74,116])*cal
L=up((lac>-1e8).astype('f4'),cv2.INTER_LINEAR);L=np.clip((L-.4)*5,0,1)[...,None]*T[...,None];sel=np.clip(1-P/.33,0,1)[...,None];im=im*(1-L)+L*(np.array([52,112,142])*(1-sel)+np.array([226,218,202])*sel)
co=T^(cv2.erode(T.astype('u1'),np.ones((3,3)))>0);im[co]*=.80
if not cad: # limites de plaque : rouge qui se serre, jaune qui s'écarte, blanc qui coulisse
    q=cv2.medianBlur(pq.astype('u1'),5);b=((q!=np.roll(q,1,1))|(q!=np.roll(q,1,0)));b[0]=b[:,0]=0;b=cv2.dilate(b.astype('u1'),np.ones((2,2)))>0;v=fl(cv.astype('f4'),4);im[b]=np.where((v>1)[...,None],(235,60,40),np.where((v<-1)[...,None],(250,205,60),(240,240,240)))[b]
if not cad: # carte de structure : ce que le mouvement des plaques impose
    st=np.full((n,n,3),(214,206,186),float);z=lambda m,k:st.__setitem__(m,np.array(k,float));z((am>140)&terre,(196,140,96));z((am>420)&terre,(168,84,62));st=st*(1-.8*cra[...,None])+np.array([132,128,168])*.8*cra[...,None];z((ro==11)&terre,(74,120,86));z((ro==10)&terre&(cra<.3),(120,40,60));z(ic>30,(238,242,246))
    st=np.where(terre[...,None],st*so[...,None]**.55,mer*.55*sm[...,None]+42);w4=fl(cv.astype('f4'),4);st[b]=np.where((w4>1.5)[...,None],(230,40,40),np.where((w4<-1.5)[...,None],(250,205,60),(250,250,250)))[b];st=np.clip(st,0,255).astype('u1').copy()
    for y in range(30,n-30,26): # axes des plis
        for x in range(30,n-30,26):
            l=np.hypot(ax[y,x],ay[y,x])
            if terre[y,x] and am[y,x]>140 and l>.2 and ic[y,x]<5:u,w=-ay[y,x]/l*9,-ax[y,x]/l*9;cv2.line(st,(int(x-u),int(y-w)),(int(x+u),int(y+w)),(60,20,10),2,cv2.LINE_AA)
    ys,xs=np.nonzero(b);pris=[]
    for t in np.random.default_rng(1).permutation(len(ys)): # flèches : sens du coulissage de chaque bord
        x,y=xs[t],ys[t]
        if min(x,y)<40 or max(x,y)>n-40 or abs(ci[y,x])<1.5 or any((x-u)**2+(y-w)**2<120**2 for u,w in pris):continue
        A=np.linspace(0,2*np.pi,24,endpoint=False);U=(x+14*np.cos(A)).astype(int);V=(y-14*np.sin(A)).astype(int);me=pq[V,U]==pq[y,x]
        if me.all() or not me.any():continue
        pris.append((x,y))
        for s_ in(me,~me): # n pointe vers l'autre plaque ; la plaque glisse vers (-ny, nx) si cis > 0
            m=np.array([np.cos(A[s_]).mean(),np.sin(A[s_]).mean()]);m/=np.hypot(*m)+1e-6;u,w=int(x+13*m[0]),int(y-13*m[1]);g_=np.sign(ci[w,u]);tx,ty=m[1]*g_,-m[0]*g_;cv2.arrowedLine(st,(int(u-20*tx),int(w+20*ty)),(int(u+20*tx),int(w-20*ty)),(255,255,255),3,cv2.LINE_AA,tipLength=.35)
    x=24
    for t,k in(('Craton',(159,144,172)),('Roches vertes',(74,120,86)),('Plis faibles',(196,140,96)),('Chaine plissee',(168,84,62)),('Volcans',(120,40,60)),('Glace',(238,242,246)),('Serrage',(230,40,40)),('Ecartement',(250,205,60)),('Coulissage',(250,250,250))):cv2.rectangle(st,(x,n-46),(x+26,n-22),k,-1);cv2.putText(st,t,(x+34,n-27),0,.65,(255,255,255),2,cv2.LINE_AA);x+=62+12*len(t)
    cv2.imwrite(f'fin/Plaque {N} structure.png',st[...,::-1])
TE=np.array([[int(TEINTE[k][i:i+2],16) for i in(1,3,5)] for k in NOMS],float)[vue];TE=np.stack([up(TE[...,k].astype('f4'),cv2.INTER_NEAREST) for k in range(3)],-1);TE=TE*(1-gl)+np.array([240,244,248])*gl;TE=np.where(T[...,None],TE*np.clip(so,.45,1.25)[...,None],np.where(H[...,None]>-200,(204,224,237),(168,196,219)))
nom=f'fin/Plaque {N}'+(' detail '+'-'.join(map(str,cad)) if cad else '')+'.png';cv2.imwrite(nom,np.clip(im,0,255)[...,::-1].astype('u1'));cv2.imwrite(nom[:-4]+' roches.png',np.clip(TE,0,255)[...,::-1].astype('u1'));print(nom,'pentes',np.quantile(np.hypot(*np.gradient(h))[terre]/5,[.5,.9,.99]).round(1),'m/km ; pluie',np.quantile(pl[terre],[.1,.5,.9]).round(2),'; altitude',np.quantile(h[terre],[.1,.5,.9,.99]).round())
