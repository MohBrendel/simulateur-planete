# matières photo -> Unreal : couleur (sRGB), normale DirectX, ORH (creux, rugosité, hauteur)
import cv2,json,numpy as np
TM=json.load(open('mat/tailles.json'))
RE=dict(RhyoliteParoi=.26,RhyoliteLichen=.10,RhyoliteEboulis=.42,Granite=.05,GranitePatine=.08,GraniteEboulis=.55,CorneenneParoi=.16,CorneenneEboulis=.4) # relief vrai, en mètres
for k,t in TM.items():
    h=cv2.imread(f'mat/{k}_Hauteur.png',-1).astype('f4')/65535;px=t['metres']/h.shape[0];z=cv2.GaussianBlur(np.tile(h,(3,3)) if 0 else cv2.copyMakeBorder(h,64,64,64,64,cv2.BORDER_WRAP),(0,0),1)*RE[k]/px
    gx=(np.roll(z,-1,1)-np.roll(z,1,1))/2;gy=(np.roll(z,-1,0)-np.roll(z,1,0))/2;l=np.sqrt(gx*gx+gy*gy+1);n=np.stack([1/l,-gy/l,-gx/l],-1)[64:-64,64:-64] # BVR : z, y vers le bas (DirectX), x
    cv2.imwrite(f'ue/Textures/T_{k}_Normale.png',np.clip(n*127.5+128,0,255).astype('u1'));f=cv2.GaussianBlur(cv2.copyMakeBorder(h,64,64,64,64,cv2.BORDER_WRAP),(0,0),18)[64:-64,64:-64]
    cv2.imwrite(f'ue/Textures/T_{k}_ORH.png',(np.clip(np.stack([h,.96-.22*h,1-np.clip((f-h)*1.8,0,.75)],-1),0,1)*255).astype('u1'));cv2.imwrite(f'ue/Textures/T_{k}_Couleur.jpg',cv2.imread(f'mat/{k}_Couleur.png'),[cv2.IMWRITE_JPEG_QUALITY,95])
    assert n[...,0].min()>0 and abs(np.linalg.norm(n,axis=2)-1).max()<1e-3
