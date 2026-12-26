"""Remet les textures dans mat/ : python3 textures_reprise.py dossier_des_images"""
import cv2,glob,os,shutil,sys
os.makedirs('mat',exist_ok=True);n=0
for f in glob.glob(os.path.join(sys.argv[1],'**','*'),recursive=True):
    b=os.path.basename(f)
    if b.endswith('_Couleur.jpg'):assert cv2.imwrite('mat/'+b[:-4]+'.png',cv2.imread(f)),b
    elif b.endswith('_Hauteur.png') or b=='tailles.json':shutil.copy(f,'mat/'+b)
    else:continue
    n+=1
print(n,'fichiers sur 17')
