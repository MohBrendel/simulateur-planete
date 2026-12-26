import bpy,json,glob,numpy as np
from PIL import Image
for S in(__import__('sys').argv[1:] or ('Calcaire','Cinto','Neouvielle','Perdiguere','Glacier')):
    U=f'ue/{S}/';g=json.load(open(U+'Terrain/reglages.json'));L=g['Parois']['limites_cm'];p=g['Proche'];H=np.array(Image.open(U+'Terrain/Proche_hauteur.png')).astype(float);Z=p['position_cm'][2]+(H-32768)/128*p['echelle_z'];assert len(glob.glob(U+'Parois/*.fbx'))==len(L)
    m=sum(np.array(Image.open(f)).astype(int) for f in glob.glob(U+'Terrain/Proche_masque_*.png'));assert abs(m-255).max()<=4
    ce=[];nt=0
    for nom,l in L.items():
        bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.fbx(filepath=U+f'Parois/{nom}.fbx');o=bpy.context.object or bpy.data.objects[0];me=o.data;v=np.empty(len(me.vertices)*3,'f4');me.vertices.foreach_get('co',v);v=(np.c_[v.reshape(-1,3),np.ones(len(v)//3)]@np.array(o.matrix_world).T)[:,:3]*100;v[:,1]*=-1
        assert np.abs(np.r_[v.min(0),v.max(0)]-l).max()<3,(nom,v.min(0),v.max(0),l);assert me.color_attributes and len(me.uv_layers)==3;nt+=len(me.polygons)
        w=v+np.array(g['Parois']['position_cm']);i=((w[:,0]-p['position_cm'][0])/100).round().astype(int);j=((w[:,1]-p['position_cm'][1])/100).round().astype(int);ce.append(w[:,2]-Z[j,i])
    ce=np.concatenate(ce)/100;print(S,len(L),'dalles',nt,'triangles ; paroi au-dessus du terrain :',round((ce>-.7).mean()*100,1),'% ; écart médian',round(np.median(ce),1),'m ; blocs',sum(1 for _ in open(U+'blocs.csv'))-1)
