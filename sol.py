"""Le sol de la planète entière à 5 km, pour la visite : python3 sol.py [sortie] (après ./planete 8, ./terre et ./poles). Lance ./meso pour chaque plaque qui a des terres, puis les réunit dans out/sol.bin, lu par Sol.h."""
import numpy as np,subprocess,sys,os,re
from scipy.ndimage import map_coordinates,uniform_filter
W,H=8192,4096;R=6371.;SO=np.dtype([('sol','u1'),('cote','u1'),('ep','u2'),('fal','u2'),('l',[('r','u1'),('a','u1'),('e','u2')],8)])
T=np.memmap('out/terre.bin','f4','r').reshape(9,2160,4320);la=np.pi/2-(np.arange(H)+.5)/H*np.pi;lo=(np.arange(W)+.5)/W*2*np.pi-np.pi
v=(np.arange(H)+.5)*2160/H-.5;u=(np.arange(W)+.5)*4320/W-.5
def lit(a,o=1):b=np.pad(a,((3,3),(0,0)),'edge');b=np.pad(b,((0,0),(3,3)),'wrap');return map_coordinates(b,np.meshgrid(v+3,u+3,indexing='ij'),order=o,mode='nearest').astype('f4')
haut=lit(T[0]);lac=lit(T[1],0);debit=lit(T[2],0);c0=np.fromfile('out/couches.bin',SO).reshape(2160,4320);j0,i0=np.rint(v).astype(int).clip(0,2159),np.rint(u).astype(int)%4320
roche=c0['l']['r'][...,0][j0][:,i0];sol=c0['sol'][j0][:,i0];ep=np.minimum(c0['ep'][j0][:,i0]//10,255).astype('u1');glace=np.zeros((H,W),bool);pa=np.rint(T[6]).astype(int)
som=np.zeros((H,W),'f4');poids=som.copy();mieux=som.copy()
for n,terres in re.findall(r'plaque (\d+) .*dont ([\d.]+)',subprocess.run(['./meso'],capture_output=True,text=True).stdout):
    if float(terres)<.05:continue
    f=f'out/meso_{n}.bin'
    if not os.path.exists(f) or os.path.getmtime(f)<max(os.path.getmtime('out/terre.bin'),os.path.getmtime('meso')):subprocess.run(['./meso',n],check=True)
    N,dx,a0,o0=np.fromfile(f,'f4',4);N=int(N);a0,o0=np.radians(a0),np.radians(o0);M=np.memmap(f,'f4','r',16).reshape(16,N,N);S=np.fromfile(f'out/meso_{n}_sol.bin',SO).reshape(N,N)
    p=lit(uniform_filter((pa==int(n)).astype('f4'),9,mode=('nearest','wrap')));jj,ii=np.nonzero(p>.02);p=p[jj,ii] # les plaques voisines se fondent sur une quarantaine de km
    A,O=la[jj],lo[ii]-o0;c=np.arccos(np.clip(np.sin(a0)*np.sin(A)+np.cos(a0)*np.cos(A)*np.cos(O),-1,1));k=R*c/np.maximum(np.sin(c),1e-6)/dx;x=k*np.cos(A)*np.sin(O)+N/2-.5;y=N/2-.5-k*(np.cos(a0)*np.sin(A)-np.sin(a0)*np.cos(A)*np.cos(O))
    b=(x>1)&(y>1)&(x<N-2)&(y<N-2);jj,ii,p,x,y=jj[b],ii[b],p[b],x[b],y[b];som[jj,ii]+=p*map_coordinates(M[0],(y,x),order=1);poids[jj,ii]+=p
    b=p>mieux[jj,ii];jj,ii,p,x,y=jj[b],ii[b],p[b],np.rint(x[b]).astype(int),np.rint(y[b]).astype(int);mieux[jj,ii]=p;s=S[y,x];lac[jj,ii]=M[1][y,x];debit[jj,ii]=M[2][y,x];roche[jj,ii]=s['l']['r'][:,0];sol[jj,ii]=s['sol'];ep[jj,ii]=np.minimum(s['ep']//10,255);glace[jj,ii]=M[5][y,x]>5;print('plaque',n,len(jj),flush=True)
q=np.clip(poids*3,0,1);haut=haut*(1-q)+q*som/np.maximum(poids,1e-6)
for s,nom in enumerate(('nord','sud')): # hors des plaques calculées : la calotte des pôles
    P=np.fromfile(f'out/pole_{nom}.bin','f4').reshape(6,1200,1200);A=np.abs(la);t=(np.pi/2-A)*R/10;j=np.nonzero((la<0 if s else la>0)&(A>.62))[0];xy=[599.5+t[j,None]*g(lo)[None] for g in(np.sin,np.cos)];xy=[z.clip(0,1199) for z in xy];e=map_coordinates(P[2],xy,order=1);z=map_coordinates(P[1],xy,order=1);fl=map_coordinates(P[3],xy,order=1)>.5
    b=(e>60)&(q[j]<1);haut[j]=np.where(b,np.where(fl,np.maximum(z,20),z),haut[j]);glace[j]|=b
eau=np.where((lac>-1e8)&(haut>0)&~glace,np.clip(lac-haut,1,255),0);sol[glace]=254 # 254 : glace
with open(sys.argv[1] if len(sys.argv)>1 else 'out/sol.bin','wb') as f:
    f.write(b'SOL1');np.array([W,H,2048,1024],'i4').tofile(f);np.rint(haut*2).clip(-32000,32000).astype('i2').tofile(f)
    for a in(eau.astype('u1'),roche,sol,ep,np.clip(np.log10(np.maximum(debit/3.156e7,1))*50,0,255).astype('u1')):a.tofile(f)
    m=lambda a:lit(a)[::4,::4];m(T[5]).clip(-60,60).astype('i1').tofile(f);np.clip(np.log10(np.maximum(m(T[4]),.01))*50+100,0,255).astype('u1').tofile(f)
    z=np.maximum(haut,0);g=lambda a:uniform_filter(a,5,mode=('nearest','wrap'));np.clip(np.sqrt(np.maximum(g(z*z)-g(z)**2,0))/4,0,255).astype('u1')[::4,::4].tofile(f) # rudesse : écart d'altitude sur 25 km, en 4 m
    import carte_terre as t;h2,l2,q2,p2,r2,t2=[lit(T[k],o)[::2,::2] for k,o in((0,1),(1,0),(2,0),(3,1),(4,0),(5,1))];c=t.couleurs(np.maximum(h2,1),l2*0-1e9,q2*0,p2,r2,t2);c=np.where(glace[::2,::2,None],[238,242,247],c);c.astype('u1').tofile(f) # teinte du sol, la même que celle du globe
    np.fromfile('out/vent.bin','f4').tofile(f)
print('terres %.1f %%, sommet %.0f m, glace %.1f %%'%(100*np.average((haut>0).mean(1),weights=np.cos(la)),haut.max(),100*np.average(glace.mean(1),weights=np.cos(la))))
