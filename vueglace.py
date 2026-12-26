# carte de contrôle : relief, glace, neige, crevasses, lacs ; python3 vueglace.py outN image
import numpy as np,cv2,sys
O=sys.argv[1]+'/'
def L(p,k):f=np.fromfile(O+p,'f4');n=int(f[0]);return [f[4+q*n*n:4+(q+1)*n*n].reshape(n,n) for q in k],f[1:4],n
(h,w),(d,x0,y0),n=L('lointain.bin',(0,7));(E,H,NS,SR,DB,tr),_,_=L('glace.bin',(0,1,2,3,4,9));(sn,),_,_=L('neige_lointain.bin',(0,))
g=E>h;z=np.where(g,np.maximum(E,h),h);gy,gx=np.gradient(z,d);s=np.clip((.55+(-gx*.6-gy*.6+0)/np.sqrt(1+gx*gx+gy*gy)*-.75),0,1)
c=np.stack([s*.50,s*.55,s*.60],-1);c[sn>0]=np.stack([s,s*.98,s*.97],-1)[sn>0];i=np.stack([.35+s*.65,.25+s*.65,.15+s*.6],-1);b=np.stack([.45+s*.55]*3,-1);c[g]=np.where((NS>0)[...,None],b,i)[g];m=(DB>.35)&g&(NS<0);c[m]*=.55;c[(SR>.2)&g]*=[.9,.6,1];L_=w>-1e8;L_&=~(E>w);c[L_]=np.where((tr>.12)[...,None],(.9,.85,.45),(.45,.2,.05))[L_]
im=(np.clip(c,0,1)*255).astype('u1');q,_,_=L('relief.bin',(0,));k=np.fromfile(O+'relief.bin','f4',4);p=lambda X,Y:(int((X-x0)/d),int((Y-y0)/d));cv2.rectangle(im,p(k[2],k[3]),p(k[2]+k[0],k[3]+k[0]),(0,0,255),1);k=np.fromfile(O+'moyen.bin','f4',4);cv2.rectangle(im,p(k[2],k[3]),p(k[2]+k[0]*4,k[3]+k[0]*4),(0,200,255),1)
cv2.imwrite(sys.argv[2],im);print('glace %.1f %%, épaisseur max %.0f, cadre x0 %.0f y0 %.0f'%(g.mean()*100,H.max(),x0,y0))
