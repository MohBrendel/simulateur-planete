"""Couleurs communes au rendu et à l'export : table des roches, teinte de chaque banc, mélange de l'éboulis."""
import numpy as np,cv2
T_=[l.strip().split(',') for l in open('out/roches.csv')];NOMS=[t[0] for t in T_];LUT=np.array([t[1:4] for t in T_],'f4');LIT=np.array([t[4] for t in T_],'f4')
def base(u,d,sed=0):
    l=np.where(np.asarray(sed)>.1,0,LIT[u]);b=LUT[u];g=np.random.default_rng(4).random((4096,2)).astype('f4');q=np.floor(d/np.maximum(l,.1)).astype('i8')%4096;r=np.where((l>0)[:,None],g[q],.5)
    return b*(.80+.40*r[:,:1])*np.where((r[:,1:]>.8)&(np.asarray(u)!=20)[:,None],np.array([1.14,.98,.80],'f4'),1)
ROUILLE=(10,17) # schiste, cornéenne
def _flou(v,m,dx):
    # moyenne des pierres venues des environs, éboulis seulement : 26 m, et une part de plus loin (80 m)
    r=0
    for s,p in((26,.6),(80,.4)):
        k=max(.6,s/dx);z=min(1,4/k);t=lambda a:cv2.resize(cv2.GaussianBlur(cv2.resize(a,None,fx=z,fy=z,interpolation=cv2.INTER_AREA),(0,0),k*z),a.shape[1::-1],interpolation=cv2.INTER_CUBIC)
        w=np.maximum(t(m),0);a=t(v*(m if v.ndim==2 else m[...,None]));r=r+p*a/np.maximum(w,1e-4)[(...,)+(None,)*(v.ndim-2)]
    return r
def etale(src,sed,dx,tout=False):
    """Couleur de l'éboulis : les pierres de roches voisines s'y mélangent, sans frontière. tout=False laisse de côté les roches rouillées, posées à part par proportion()."""
    u=np.clip(src,0,len(LUT)-1).astype(int);t=LUT[u].astype('f4');m=((sed>.08)+1e-3).astype('f4');q=_flou(t,m,dx)
    if not tout:n=~np.isin(u,ROUILLE);q2=_flou(t,m*n+1e-6,dx);w=np.clip(_flou(n.astype('f4'),m,dx)*20,0,1)[...,None];q=q2*w+q*(1-w)
    return np.clip(q,.02,1)*np.array([1.17,1.04,.97],'f4') # cassure fraîche : plus claire et plus rose que la patine
def proportion(src,sed,dx):return np.clip(_flou(np.isin(src.astype(int),ROUILLE).astype('f4'),((sed>.08)+1e-3).astype('f4'),dx),0,1)
def rouille(u,sed,P,i,j):
    """Part de pierres rouillées : franche dans la roche en place, graduelle dans l'éboulis."""
    n=len(P);w=np.clip((sed-.05)/.15,0,1);return np.isin(u,ROUILLE)*(1-w)+w*P[np.clip(j,0,n-1).round().astype(int),np.clip(i,0,n-1).round().astype(int)]
def origine(src,sed,x,y):
    """Roche d'un bloc : prise au hasard autour de lui, plus loin dans l'éboulis que sur la roche en place."""
    n=len(src);g=np.random.default_rng(7).normal(0,1,(2,len(x)));k=lambda v:np.clip(v,0,n-1).round().astype(int);s=np.where(sed[k(y),k(x)]>.2,20,2.5);return src[k(y+g[0]*s),k(x+g[1]*s)].astype(int)
def melange(b,t,i,j,sed):
    n=len(t);w=np.clip((sed-.05)/.15,0,1)[:,None];return b*(1-w)+w*t[np.clip(j,0,n-1).round().astype(int),np.clip(i,0,n-1).round().astype(int)]
