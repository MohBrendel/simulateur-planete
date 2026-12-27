import warnings;warnings.filterwarnings('ignore')
import subprocess,resource,gc,bpy,numpy as np,sys,math,json,os
a=dict(x.split('=') for x in sys.argv[1:]);W,H=int(a.get('w',960)),int(a.get('h',540));SPP=int(a.get('spp',48));SN=int(a.get('site',0));O=['out/','out1/','out2/','out3/','out4/','out5/','out6/'][SN];SITE=0 if SN==5 else int(open('out6/site.txt').read().split()[0]) if SN==6 else min(SN,3);BR=float(a.get('brume',22000))
bpy.ops.wm.read_factory_settings(use_empty=True);S=bpy.context.scene;D=bpy.data
f=open(O+'relief.bin','rb');n,dx,x0,y0=np.fromfile(f,'f4',4);n=int(n);h,sed,trav,Q,dep,fra=[np.fromfile(f,'f4',n*n).reshape(n,n) for _ in range(6)];src=np.fromfile(f,'f4',n*n).reshape(n,n)
cx,cy,tx,ty=[float(a[k]) for k in('cx','cy','tx','ty')];eye=float(a.get('eye',1.7));
def sol_(X,Y): # altitude du sol ou de la glace, à la grille la plus fine qui couvre le point
    for p in('relief','moyen','lointain'):
        try:q=np.fromfile(O+p+'.bin','f4',4)
        except FileNotFoundError:continue
        n_=int(q[0]);i,j=int((X-q[2])/q[1]),int((Y-q[3])/q[1])
        if 0<=i<n_-1 and 0<=j<n_-1:z=np.fromfile(O+p+'.bin','f4',1,offset=16+4*(j*n_+i))[0];break
    if os.path.exists(O+'glace.bin'):q=np.fromfile(O+'glace.bin','f4',4);z=max(z,np.fromfile(O+'glace.bin','f4',1,offset=16+4*(int((Y-q[3])/16)*1024+int((X-q[2])/16)))[0])
    return float(z)
cz=sol_(cx,cy)+eye;tz=sol_(tx,ty)+float(a.get('tz',0));cz=float(a.get('cza',cz));tz=float(a.get('tza',tz))
# --- matière
class N:
    def __init__(s,mat):
        if hasattr(mat.cycles,'emission_sampling'):mat.cycles.emission_sampling='NONE' # la brume est une émission vue de l'appareil seul : sans ceci, chaque triangle devient une lampe (8 Go)
        mat.use_nodes=True;s.t=mat.node_tree;s.t.nodes.clear()
    def n(s,ty,**k):
        o=s.t.nodes.new('ShaderNode'+ty);
        for p,v in k.items():setattr(o,p,v)
        return o
    def l(s,x,y):s.t.links.new(x,y)
    def val(s,x,sock):
        if isinstance(x,(int,float)):sock.default_value=x
        elif isinstance(x,tuple):sock.default_value=x if len(x)==len(sock.default_value) else (*x,1)
        else:s.l(x,sock)
    def m(s,op,x,y=0,z=0,clamp=False):
        o=s.n('Math',operation=op,use_clamp=clamp);
        for i,v in enumerate((x,y,z)):s.val(v,o.inputs[i])
        return o.outputs[0]
    def mix(s,t,x,y,mode='MIX'):
        o=s.n('Mix',data_type='RGBA',blend_type=mode);s.val(t,o.inputs[0]);s.val(x,o.inputs[6]);s.val(y,o.inputs[7]);return o.outputs[2]
    def st(s,x,a,b):
        o=s.n('MapRange',interpolation_type='SMOOTHSTEP');s.val(x,o.inputs[0]);o.inputs[1].default_value=a;o.inputs[2].default_value=b;return o.outputs[0]
    def sc(s,v,k,r=(0,0,0)):
        o=s.n('Mapping');s.l(v,o.inputs[0]);o.inputs['Scale'].default_value=k;o.inputs['Rotation'].default_value=r;return o.outputs[0]
    def no(s,v,sc,det=6,ro=.55,dist=0,lac=2.1):
        o=s.n('TexNoise');s.l(v,o.inputs['Vector']);o.inputs['Scale'].default_value=sc;o.inputs['Detail'].default_value=det;o.inputs['Roughness'].default_value=ro;o.inputs['Distortion'].default_value=dist;o.inputs['Lacunarity'].default_value=lac;return o.outputs[0]
    def vo(s,v,sc,feat='DISTANCE_TO_EDGE',rnd=1):
        o=s.n('TexVoronoi',feature=feat);s.l(v,o.inputs['Vector']);o.inputs['Scale'].default_value=sc;o.inputs['Randomness'].default_value=rnd;return o
    def at_i(s,k):return s.n('Attribute',attribute_name=k,attribute_type='INSTANCER').outputs['Fac']
    def at(s,k):return s.n('Attribute',attribute_name=k).outputs['Fac']
def voile(t,b,o):
    cd=t.n('CameraData');lp=t.n('LightPath');f=t.m('MULTIPLY',t.m('SUBTRACT',1,t.m('POWER',2.71828,t.m('DIVIDE',cd.outputs['View Distance'],-BR))),lp.outputs['Is Camera Ray']);em=t.n('Emission');em.inputs[0].default_value=(.42,.56,.80,1);em.inputs[1].default_value=float(a.get('voile',1.1));mx=t.n('MixShader');t.l(f,mx.inputs[0]);t.l(b.outputs[0],mx.inputs[1]);t.l(em.outputs[0],mx.inputs[2]);t.l(mx.outputs[0],o.inputs[0])
from couleurs import LUT,base,etale,proportion,rouille,origine,melange as mel_
TE=(etale(src,sed,1),proportion(src,sed,1))
def roche_mat(nom,bloc=False): # calcaire : matière dessinée, faute de photo
    M=D.materials.new(nom);t=N(M);g=t.n('NewGeometry');P=g.outputs['Position'];nz=t.n('SeparateXYZ');t.l(g.outputs['Normal'],nz.inputs[0]);nz=nz.outputs[2]
    if bloc:
        oi=t.n('ObjectInfo');rd=oi.outputs['Random'];rr=t.n('TexWhiteNoise',noise_dimensions='1D');t.l(rd,rr.inputs['W']);r2=rr.outputs['Value'];P=t.n('TexCoord').outputs['Object'];q=t.n('VectorMath',operation='SCALE');t.l(P,q.inputs[0]);t.l(t.at_i('ech_'),q.inputs['Scale']);b=t.n('VectorMath',operation='ADD');t.l(q.outputs[0],b.inputs[0]);t.l(oi.outputs['Location'],b.inputs[1]);P=b.outputs[0]
    n1=t.no(P,.13,4,.6);n2=t.no(P,.9,5,.62);n3=t.no(P,7,4,.65);n4=t.no(P,46,2,.7)
    if bloc:ai=t.n('Attribute',attribute_name='teinte',attribute_type='INSTANCER').outputs['Color'];col=t.mix(1,ai,t.mix(r2,(.8,.76,.72),(1.32,1.3,1.27)),'MULTIPLY');
    if bloc:col0=ai;col=t.mix(t.m('MULTIPLY',t.st(rd,.72,.95),.7),col,(.20,.175,.15))
    else:
        a_=t.n('Attribute',attribute_name='base');col=col0=a_.outputs['Color'];se=t.at('sed')
    va=t.mix(n1,(.72,.72,.74),(1.28,1.25,1.2));col=t.mix(1,col,va,'MULTIPLY');col=t.mix(1,col,t.mix(n2,(.74,.75,.77),(1.26,1.24,1.2)),'MULTIPLY');
    col=t.mix(.6,col,t.mix(n3,(.62,.62,.62),(1.38,1.38,1.36)),'MULTIPLY')
    if not bloc:
        # cassures fraîches, coulures d'eau, zone broyée rouillée
        fr=t.st(t.no(t.sc(P,(.045,.045,.03)),1,7,.6),.55,.66);col=t.mix(t.m('MULTIPLY',t.m('MULTIPLY',fr,t.st(nz,.8,.3)),.7),col,(.50,.37,.23))
        co=t.m('MULTIPLY',t.st(t.no(t.sc(P,(.30,.30,.014)),1,6,.65),.52,.63),t.st(nz,.7,.25));col=t.mix(t.m('MULTIPLY',co,.75),col,(.075,.072,.07));col=t.mix(t.m('MULTIPLY',t.at('br'),.55),col,(.34,.215,.12));col=t.mix(t.m('MULTIPLY',t.m('SUBTRACT',1,t.at('fis')),.65),col,(.05,.045,.04))
        sp=t.n('SeparateXYZ');t.l(t.n('Attribute',attribute_name='vd').outputs['Vector'],sp.inputs[0]);sw=t.n('SeparateXYZ');t.l(t.n('Attribute',attribute_name='vw').outputs['Vector'],sw.inputs[0])
        e1,e2=[t.m('SUBTRACT',t.m('ABSOLUTE',t.m('ADD',sp.outputs[q],t.m('MULTIPLY',t.m('SUBTRACT',n3,.5),.03))),sw.outputs[q]) for q in(0,1)];ve=t.m('MINIMUM',t.m('ADD',e1,t.m('MULTIPLY',t.m('LESS_THAN',sw.outputs[0],.002),9)),t.m('ADD',e2,t.m('MULTIPLY',t.m('LESS_THAN',sw.outputs[1],.002),9)))
        vi=t.st(ve,.004,-.004);col=t.mix(t.m('MULTIPLY',t.st(ve,.16,0),.4),col,(.30,.19,.11)) # auréole rouillée
        col=t.mix(t.m('MULTIPLY',t.at('taf'),.55),col,t.mix(1,col0,(1.5,1.35,1.1),'MULTIPLY'));col=t.mix(t.m('MULTIPLY',t.at('eau'),t.m('MULTIPLY',t.st(n2,.35,.6),.65)),col,(.075,.072,.07));pol=t.at('poli');col=t.mix(t.m('MULTIPLY',pol,.4),col,t.mix(1,col0,(1.2,1.2,1.22),'MULTIPLY'))
    if SN>=5 and not SITE and not bloc: # Ordessa : la pluie grise les faces exposées, l'abri et la cassure récente restent jaunes
        gp=t.m('MULTIPLY',t.st(t.m('ADD',t.no(t.sc(P,(.05,.05,.022)),1,6,.62),t.m('MULTIPLY',t.m('SUBTRACT',n2,.5),.35)),.40,.56),t.st(nz,-.25,.22));col=t.mix(t.m('MULTIPLY',gp,.72),col,t.mix(n3,(.215,.21,.195),(.37,.36,.335)))
    lf=0
    if SN>=5 and not SITE and not bloc: # lits et fissures plus fins que le maillage : dessinés dans l'espace des couches (x, y, profondeur géologique), donc parallèles aux bancs
        sx=t.n('SeparateXYZ');t.l(P,sx.inputs[0]);pd=t.m('ADD',t.at('prof'),t.m('MULTIPLY',t.m('SUBTRACT',n2,.5),.35));rv=t.st(nz,.80,.50)
        def cou(kx,kz):o=t.n('CombineXYZ');t.val(t.m('MULTIPLY',sx.outputs[0],kx),o.inputs[0]);t.val(t.m('MULTIPLY',sx.outputs[1],kx),o.inputs[1]);t.val(t.m('MULTIPLY',pd,kz),o.inputs[2]);return o.outputs[0]
        fe=t.no(cou(.10,1.1),1,8,.74);zc=t.m('ADD',.25,t.m('MULTIPLY',t.st(t.no(P,.07,3),.42,.60),.75))
        col=t.mix(rv,col,t.mix(1,col,t.mix(t.st(fe,.34,.66),(.62,.61,.60),(1.26,1.24,1.20)),'MULTIPLY'));lf=t.m('MULTIPLY',fe,.55)
        for kx,kz,la,pr in((.16,.42,.018,.30),(.55,1.3,.026,.11),(1.9,4.2,.035,.035)):
            v_=t.vo(cou(kx,kz),1);cr=t.m('MULTIPLY',t.st(t.m('ADD',v_.outputs[0],t.m('MULTIPLY',t.m('SUBTRACT',n3,.5),.03)),la,.002),zc);col=t.mix(t.m('MULTIPLY',t.m('MULTIPLY',cr,rv),.72),col,(.06,.055,.05))
            ce=t.vo(cou(kx,kz),1,'F1');cv=t.n('SeparateColor');t.l(ce.outputs['Color'],cv.inputs[0]);lf=t.m('ADD',lf,t.m('SUBTRACT',t.m('MULTIPLY',cv.outputs[0],pr*.8),t.m('MULTIPLY',cr,pr)))
        lf=t.m('MULTIPLY',lf,rv)
    # lichens : gris-vert sur les faces exposées, jaune-orangé par taches
    cli=(.15,.15,.135)
    li=t.m('MULTIPLY',t.st(t.no(P,3.1 if bloc else .8,9,.72),.50,.60),t.st(nz,-.1,.55));col=t.mix(t.m('MULTIPLY',li,.5),col,cli)
    lo=t.m('MULTIPLY',t.st(t.no(P,5.5 if bloc else 2.1,8,.75),.60,.67),t.st(nz,-.3,.4));col=t.mix(t.m('MULTIPLY',lo,.22),col,(.43,.24,.045))
    if bloc:vi=t.m('MULTIPLY',t.st(t.m('ABSOLUTE',t.m('SUBTRACT',t.no(P,.8,3,.5),.5)),.007,.002),t.m('LESS_THAN',rd,.2));col=t.mix(vi,col,(.60,.58,.54))
    else:col=t.mix(t.m('MULTIPLY',vi,.45 if SN>=5 else 1),col,t.mix(n3,(.52,.50,.46),(.70,.68,.64)))
    if not bloc:
        # gravier et sable : plusieurs calibres emboîtés
        eb=t.m('MULTIPLY',t.st(t.m('ADD',se,t.m('MULTIPLY',t.m('SUBTRACT',n2,.5),.5)),.05,.3),t.st(nz,.45,.68));v=t.vo(P,7,'F1');v2=t.vo(P,24,'F1');vc=t.n('SeparateColor');t.l(v.outputs['Color'],vc.inputs[0]);vd=t.n('SeparateColor');t.l(v2.outputs['Color'],vd.inputs[0]);gr=t.mix(t.m('ADD',t.m('MULTIPLY',vc.outputs[0],.5),t.m('MULTIPLY',vd.outputs[0],.5)),t.mix(1,col0,(.72,.70,.68),'MULTIPLY'),t.mix(1,col0,(1.45,1.43,1.4),'MULTIPLY'));v3=t.vo(P,1.25,'F1',1);ve3=t.n('SeparateColor');t.l(v3.outputs['Color'],ve3.inputs[0]);gr=t.mix(1,gr,t.mix(ve3.outputs[0],(.80,.78,.76),(1.20,1.19,1.17)),'MULTIPLY');gr=t.mix(t.m('MULTIPLY',t.st(v3.outputs['Distance'],.42,.72),.3),gr,(.06,.055,.05));gr=t.mix(t.m('MULTIPLY',t.st(n1,.45,.65),.4),gr,(.32,.27,.21));col=t.mix(eb,col,gr)
        so=t.m('MULTIPLY',t.st(nz,.74,.92),t.st(n2,.42,.6));col=t.mix(t.m('MULTIPLY',so,t.m('MULTIPLY',t.m('SUBTRACT',1,eb),t.m('SUBTRACT',.55,t.m('MULTIPLY',pol,.55)))),col,(.235,.205,.155))
        po=g.outputs['Pointiness'];col=t.mix(t.m('MULTIPLY',t.st(po,.51,.58),.45),col,t.mix(1,col0,(1.6,1.58,1.55),'MULTIPLY'));col=t.mix(t.m('MULTIPLY',t.st(po,.49,.42),.6),col,(.06,.055,.05))
        R=t.m('ADD',t.m('MULTIPLY',n2,.30),t.m('MULTIPLY',n3,.07));ec=t.vo(t.sc(P,(1.6,1.6,.9),(.3,.2,.4)),1,'DISTANCE_TO_EDGE');R=t.m('ADD',R,t.m('MULTIPLY',t.st(ec.outputs[0],0,.03),.006));E=t.m('ADD',t.m('ADD',t.m('MULTIPLY',v3.outputs['Distance'],-.40),t.m('MULTIPLY',v.outputs['Distance'],-.09)),t.m('ADD',t.m('MULTIPLY',v2.outputs['Distance'],-.03),t.m('MULTIPLY',n3,.05)));he=t.m('ADD',t.m('ADD',t.m('MULTIPLY',R,t.m('SUBTRACT',1,eb)),t.m('MULTIPLY',E,eb)),t.m('MULTIPLY',n4,.012))
        he=t.m('ADD',t.m('MULTIPLY',he,t.m('SUBTRACT',1,t.m('MULTIPLY',pol,.75))),t.m('MULTIPLY',vi,.02));he=t.m('ADD',he,t.m('MULTIPLY',lf,t.m('SUBTRACT',1,eb)))
        # sol fin : ni graviers ni fissures, de petites rides
        dx_=t.at('doux');col=t.mix(dx_,col,t.mix(1,col0,t.mix(n1,(.90,.89,.88),(1.10,1.10,1.10)),'MULTIPLY'));ri=t.no(t.sc(P,(7,1.1,1)),1,3,.5,.6);he=t.m('ADD',t.m('MULTIPLY',he,t.m('SUBTRACT',1,dx_)),t.m('MULTIPLY',t.m('ADD',t.m('MULTIPLY',ri,.05),t.m('MULTIPLY',n4,.004)),dx_))
    else:he=t.m('ADD',t.m('MULTIPLY',n3,.05),t.m('MULTIPLY',n4,.014))
    b=t.n('BsdfPrincipled');t.l(col,b.inputs['Base Color']);b.inputs['Roughness'].default_value=.88;b.inputs['Specular IOR Level'].default_value=.3;o=t.n('OutputMaterial');bu=t.n('Bump');t.l(he,bu.inputs['Height']);bu.inputs['Distance'].default_value=1;bu.inputs['Strength'].default_value=.9;t.l(bu.outputs[0],b.inputs['Normal'])
    voile(t,b,o);return M
# Matière tirée des photos : la couleur vient de la photo, la roche calculée ne fait que la nuancer. Projection sur trois axes, sans étirement.
TM=json.load(open('mat/tailles.json')) if os.path.exists('mat/tailles.json') else {}
def photo_mat(nom,bloc=False):
    M=D.materials.new(nom);t=N(M);g=t.n('NewGeometry');P=g.outputs['Position'];nz=t.n('SeparateXYZ');t.l(g.outputs['Normal'],nz.inputs[0]);nz=nz.outputs[2]
    if bloc:
        oi=t.n('ObjectInfo');rd=oi.outputs['Random'];q=t.n('VectorMath',operation='SCALE');t.l(t.n('TexCoord').outputs['Object'],q.inputs[0]);t.l(t.at_i('ech_'),q.inputs['Scale']);b=t.n('VectorMath',operation='ADD');t.l(q.outputs[0],b.inputs[0]);v3=t.n('VectorMath',operation='SCALE');t.l(oi.outputs['Location'],v3.inputs[0]);v3.inputs['Scale'].default_value=7.3;t.l(v3.outputs[0],b.inputs[1]);P=b.outputs[0]
        w2=t.n('TexWhiteNoise',noise_dimensions='1D');t.l(rd,w2.inputs['W']);r2=w2.outputs['Value']
    # projection : coordonnées légèrement ondulées, pour casser la répétition
    wa=t.n('TexNoise');t.l(P,wa.inputs[0]);wa.inputs['Scale'].default_value=.06;wa.inputs['Detail'].default_value=2;wv=t.n('VectorMath',operation='SCALE');t.l(wa.outputs[1],wv.inputs[0]);wv.inputs['Scale'].default_value=1.1;pw=t.n('VectorMath',operation='ADD');t.l(P,pw.inputs[0]);t.l(wv.outputs[0],pw.inputs[1]);pw=pw.outputs[0]
    I={}
    def im(n_,ech=1,h=False,dec=0):
        k=n_+('_Hauteur' if h else '_Couleur');I[k]=D.images.get(k+'.png') or D.images.load(os.path.abspath(f'mat/{k}.png'));
        if h:I[k].colorspace_settings.name='Non-Color'
        o=t.n('Mapping');t.l(pw if not bloc else P,o.inputs[0]);z=ech/TM[n_]['metres'];o.inputs['Scale'].default_value=(z,z,z);o.inputs['Location'].default_value=(dec,dec*1.7,dec*.6);x=t.n('TexImage',projection='BOX',projection_blend=.3,image=I[k]);t.l(o.outputs[0],x.inputs[0]);return x.outputs[0]
    n1=t.no(P,.10,4,.6);n2=t.no(P,.55,5,.62);n0=t.no(P,.022,4,.6)
    VOL=SN==6 and SITE==1;C=SITE==1;pr,li_,ebo=('RhyoliteParoi','RhyoliteLichen','RhyoliteEboulis') if C else ('Granite','GranitePatine','GraniteEboulis')
    # deux lectures de la même photo, retournées et décalées, fondues par grandes plages
    def deux(n_,ech=1):
        f=t.st(n1,.44,.56);return t.mix(f,im(n_,ech),im(n_,-ech*.83,dec=.37)),t.mix(f,im(n_,ech,True),im(n_,-ech*.83,True,.37))
    c,hh=deux(pr);am=.26 if C else .055
    c2,h2=deux(li_);e=t.m('ADD',nz,t.m('MULTIPLY',t.m('SUBTRACT',n2,.5),2.2));fl=t.st(e,.25,.85) if C else t.st(t.m('ADD',t.m('MULTIPLY',nz,-.25),t.m('MULTIPLY',n2,1.4)),.52,.78)
    if bloc and not C:fl=t.m('MULTIPLY',fl,t.m('GREATER_THAN',r2,.5))
    if bloc and C:fl=t.m('MULTIPLY',fl,t.m('GREATER_THAN',r2,.55))
    # la limite entre deux matières suit leur relief : l'une remplit les creux de l'autre
    fl=t.st(t.m('ADD',fl,t.m('MULTIPLY',t.m('SUBTRACT',h2,hh),.7)),.35,.65);c=t.mix(t.m('MULTIPLY',fl,.12 if VOL else .62) if C else fl,c,c2);hh=t.mix(t.m('MULTIPLY',fl,.35) if C else fl,hh,h2);am=t.m('SUBTRACT',am,t.m('MULTIPLY',fl,.13)) if C else am # le lichen teinte la roche, il ne la remplace pas
    if bloc:cb=t.n('Attribute',attribute_name='teinte',attribute_type='INSTANCER').outputs['Color'];ro=t.at_i('rouille')
    else:cb=t.n('Attribute',attribute_name='base').outputs['Color'];ro=t.at('rouille');gr=[t.n('SeparateColor') for _ in(0,1)];[t.l(t.vo(P,e,'F1').outputs['Color'],q.inputs[0]) for e,q in zip((3.2,.9),gr)];ro=t.st(t.m('SUBTRACT',t.m('MULTIPLY',ro,1.3),t.m('ADD',.15,t.m('ADD',t.m('MULTIPLY',gr[0].outputs[0],.6),t.m('MULTIPLY',gr[1].outputs[0],.4)))),-.10,.10)
    if not C:
        c3,h3=deux('CorneenneParoi');c=t.mix(ro,c,c3);hh=t.mix(ro,hh,h3)
    # nuance de la roche calculée (marbre, schiste, bancs), ramenée autour de 1
    ref=LUT[5] if C else LUT[16];nu=t.n('VectorMath',operation='DIVIDE');t.l(cb,nu.inputs[0]);nu.inputs[1].default_value=tuple(float(x) for x in ref);nu=nu.outputs[0]
    if not C:nu=t.mix(ro,t.mix(1,nu,(.88,.93,1.0),'MULTIPLY'),(1,1,1))
    c=t.mix(.75 if not C else .92 if VOL else .35,c,nu,'MULTIPLY') # volcan : la couleur suit la lave, la cendre ou les scories, la photo donne le grain
    if VOL:c=t.mix(1,c,(.97,.90,1.12),'MULTIPLY') # la photo du grain tire vers l'ocre, pas la lave
    if bloc:
        if C:c=t.mix(t.m('MULTIPLY',t.m('LESS_THAN',r2,.30),.55),c,t.mix(1,c,(1.15,1.45,1.55),'MULTIPLY'));c=t.mix(t.m('MULTIPLY',t.m('GREATER_THAN',r2,.82),.8),c,t.mix(1,c,(1.75,1.30,.95),'MULTIPLY'))
        c=t.mix(1,c,t.mix(rd,(1.05,1.03,1.0),(1.75,1.72,1.66)) if C else t.mix(rd,(.72,.71,.70),(1.18,1.17,1.15)),'MULTIPLY')
        he=t.m('MULTIPLY',hh,t.m('MULTIPLY',am,.55))
    else:
        se=t.at('sed');c4,h4=deux(ebo)
        if not C:
            c5,h5=deux('CorneenneEboulis');c4=t.mix(ro,c4,c5);h4=t.mix(ro,h4,h5)
        # traînées de tri dans la pente et patine grise : sans elles, l'éboulis lointain devient un aplat rose
        tn=t.no(t.sc(P,(.16,.16,.012)),1,6,.7);bl=t.no(P,.42,5,.75);c4=t.mix(1,c4,t.mix(t.st(t.m('ADD',t.m('MULTIPLY',tn,.65),t.m('MULTIPLY',bl,.35)),.36,.64),(.58,.63,.70) if C else (.80,.81,.84),(.98,1.02,1.06) if C else (1.14,1.13,1.10)),'MULTIPLY')
        c4=t.mix(.55 if not C else .95 if VOL else .25,c4,nu,'MULTIPLY') # l'éboulis garde un peu de la couleur de sa paroi
        eb=t.m('MULTIPLY',t.st(t.m('ADD',se,t.m('MULTIPLY',t.m('SUBTRACT',n2,.5),.4)),.04,.28),t.st(nz,.35,.6));eb=t.st(t.m('ADD',eb,t.m('MULTIPLY',t.m('SUBTRACT',h4,hh),.6)),.35,.65)
        # paroi : grandes nuances, coulures d'eau, fissures, zone broyée, abris rouges, poli
        c=t.mix(1,c,t.mix(n0,(.70,.71,.74),(1.32,1.28,1.22)),'MULTIPLY')
        co=t.m('MULTIPLY',t.st(t.no(t.sc(P,(.30,.30,.014)),1,6,.65),.52,.66),t.st(nz,.6,.15));c=t.mix(t.m('MULTIPLY',co,.6),c,t.mix(1,c,(.38,.38,.40),'MULTIPLY'));c=t.mix(t.m('MULTIPLY',t.at('eau'),t.m('MULTIPLY',t.st(n2,.35,.6),.6)),c,t.mix(1,c,(.35,.35,.37),'MULTIPLY'))
        c=t.mix(t.m('MULTIPLY',t.at('br'),.45),c,t.mix(1,c,(1.35,1.03,.76),'MULTIPLY'))
        ab=t.m('MULTIPLY',t.st(nz,.10,-.35),t.st(n1,.40,.58));c=t.mix(t.m('MULTIPLY',t.m('MAXIMUM',ab,t.at('taf')),.75),c,t.mix(1,c,(1.45,.97,.80) if C else (1.35,1.0,.66),'MULTIPLY'))
        po=g.outputs['Pointiness'];c=t.mix(t.m('MULTIPLY',t.st(po,.51,.58),.40),c,t.mix(1,c,(1.45,1.43,1.4),'MULTIPLY'));c=t.mix(t.m('MULTIPLY',t.st(po,.485,.42),.7),c,t.mix(1,c,(.28,.27,.27),'MULTIPLY'))
        sp=t.n('SeparateXYZ');t.l(t.n('Attribute',attribute_name='vd').outputs['Vector'],sp.inputs[0]);sw=t.n('SeparateXYZ');t.l(t.n('Attribute',attribute_name='vw').outputs['Vector'],sw.inputs[0])
        ve=t.m('MINIMUM',*[t.m('ADD',t.m('SUBTRACT',t.m('ABSOLUTE',t.m('ADD',sp.outputs[q],t.m('MULTIPLY',t.m('SUBTRACT',hh,.5),.05))),sw.outputs[q]),t.m('MULTIPLY',t.m('LESS_THAN',sw.outputs[q],.002),9)) for q in(0,1)])
        ve=t.m('ADD',ve,t.m('ADD',.014,t.m('MULTIPLY',t.st(t.no(P,.035,3),.62,.48),.12)));c=t.mix(t.m('MULTIPLY',t.st(ve,.004,-.006),.8),c,(.50,.48,.43))
        c=t.mix(eb,c,c4)
        # au loin, la photo de près devient invisible : une seconde lecture, sept fois plus grande, garde le contraste
        dv=t.n('CameraData').outputs['View Distance'];gm=im(pr if C else li_,.14);gm=t.mix(1,gm,tuple(1/x for x in TM[pr if C else li_]['moyenne']),'MULTIPLY');c=t.mix(t.m('MULTIPLY',t.m('MULTIPLY',t.st(dv,40,400),.7),t.m('SUBTRACT',1,t.m('MULTIPLY',eb,.6))),c,t.mix(1,c,gm,'MULTIPLY'))
        gh=im(pr if C else li_,.14,True);fac=0
        for ech,a_m in((.11,1.5),(.36,1.35),(1.3,.9)):
            Vm=t.sc(P,(ech,ech,ech*.42),(.12*ech,.2,.5));vf=t.vo(Vm,1,'F1');su=t.n('VectorMath',operation='SUBTRACT');t.l(Vm,su.inputs[0]);t.l(vf.outputs['Position'],su.inputs[1]);ce=t.n('VectorMath',operation='SUBTRACT');t.l(vf.outputs['Color'],ce.inputs[0]);ce.inputs[1].default_value=(.5,.5,.5);do=t.n('VectorMath',operation='DOT_PRODUCT');t.l(su.outputs[0],do.inputs[0]);t.l(ce.outputs[0],do.inputs[1]);fac=t.m('ADD',fac,t.m('MULTIPLY',do.outputs['Value'],2*a_m/ech))
        fac=t.m('MULTIPLY',t.m('MULTIPLY',fac,t.st(dv,15,140)),t.m('MULTIPLY',t.m('SUBTRACT',1,eb),.7));lo=t.m('MULTIPLY',gh,t.m('MULTIPLY',t.st(dv,40,400),1.1))
        he=t.m('ADD',t.m('ADD',t.m('MULTIPLY',t.m('MULTIPLY',hh,am),t.m('SUBTRACT',1,t.m('MULTIPLY',t.at('poli'),.4))),t.m('ADD',fac,lo)),0);he=t.m('ADD',t.m('MULTIPLY',he,t.m('SUBTRACT',1,eb)),t.m('MULTIPLY',t.m('MULTIPLY',h4,.42 if C else .55),eb))
    fin=t.no(P,60,3,.7);he=t.m('ADD',he,t.m('MULTIPLY',fin,.006));c=t.mix(1,c,t.mix(fin,(.86,.86,.86),(1.14,1.14,1.14)),'MULTIPLY')
    b=t.n('BsdfPrincipled');t.l(c,b.inputs['Base Color']);t.l(t.m('SUBTRACT',.96,t.m('MULTIPLY',hh,.22)),b.inputs['Roughness']);b.inputs['Specular IOR Level'].default_value=.35;o=t.n('OutputMaterial')
    bu=t.n('Bump');t.l(he,bu.inputs['Height']);bu.inputs['Distance'].default_value=1;bu.inputs['Strength'].default_value=1;t.l(bu.outputs[0],b.inputs['Normal'])
    voile(t,b,o);return M
if SITE and TM:roche_mat=photo_mat # sans les photos de mat/, matière dessinée partout
def couleur(m,b):
    c=np.ones((len(b),4),'f4');c[:,:3]=b;m.attributes.new('base','FLOAT_COLOR','POINT').data.foreach_set('color',c.ravel())
# le vrai maillage des parois, plus fin près de l'appareil ; à 1 m tout près, à 4 m au-delà
def maille(nom,mode,te,ox,oy,dx):
    fm=f'/tmp/paroi{SN}.bin';subprocess.run(['./paroi',str(SN),mode,*map(str,(cx,cy,cz,float(a.get('k',.0022)),float(a.get('lmin',.03)))),fm,str(tx),str(ty)],check=True)
    f=open(fm,'rb');nv,nt=np.fromfile(f,'i4',2);v=np.fromfile(f,'f4',nv*3).reshape(-1,3);T=np.fromfile(f,'i4',nt*3).reshape(-1,3);A=np.fromfile(f,'f4',nv*14).reshape(-1,14);f.close();os.remove(fm);v[:,1]*=-1;T[:]=T[:,::-1].copy()
    if GLA is not None: # la roche enfouie sous la glace ne se voit pas : on l'enlève
        gx=np.clip((v[:,0]-GLA[1])/16,0,1023).round().astype(int);gy=np.clip((-v[:,1]-GLA[2])/16,0,1023).round().astype(int);so_=GLA[3][gy,gx]>v[:,2]+9;T=T[~so_[T].all(1)];nt=len(T)
        p_=O+{'sol':'neige_relief','loin':'neige_moyen'}.get(nom,'')+'.bin'
        if os.path.exists(p_): # de même sous la neige épaisse, loin de ses bords
            import cv2
            ne_=np.fromfile(p_,'f4');k_=int(ne_[0]);ne_=ne_[4:].reshape(k_,k_);b_=cv2.erode(ne_,np.ones((5,5)));h_=np.fromfile(p_.replace('neige_',''),'f4',k_*k_,offset=16).reshape(k_,k_);i_=np.clip((v[:,0]-ox)/dx,0,k_-1).round().astype(int);j_=np.clip((-v[:,1]-oy)/dx,0,k_-1).round().astype(int);so_=(b_[j_,i_]>1.3)&(v[:,2]<h_[j_,i_]+ne_[j_,i_]-1.0);T=T[~so_[T].all(1)];nt=len(T)
    print('mailles',nom,nt/1e6)
    m=D.meshes.new(nom);m.vertices.add(nv);m.vertices.foreach_set('co',v.ravel());m.loops.add(nt*3);m.loops.foreach_set('vertex_index',T.ravel());m.polygons.add(nt);m.polygons.foreach_set('loop_start',np.arange(0,nt*3,3,dtype='i4'));m.update(calc_edges=True);m.polygons.foreach_set('use_smooth',np.ones(nt,bool))
    for q,z in((0,'prof'),(1,'sed'),(2,'fis'),(3,'br'),(6,'poli'),(7,'taf'),(8,'eau')):m.attributes.new(z,'FLOAT','POINT').data.foreach_set('value',A[:,q].copy())
    m.attributes.new('doux','FLOAT','POINT').data.foreach_set('value',((A[:,4]>=42)&(A[:,4]!=44)&(A[:,1]>.12)).astype('f4')) # sable, lœss et terre : codes de geo.hpp, moraine à part
    m.attributes.new('rouille','FLOAT','POINT').data.foreach_set('value',rouille(A[:,4].astype(int),A[:,1],te[1],(v[:,0]-ox)/dx,(-v[:,1]-oy)/dx).astype('f4'))
    couleur(m,mel_(base(A[:,4].astype(int),A[:,0],A[:,1]),te[0],(v[:,0]-ox)/dx,(-v[:,1]-oy)/dx,A[:,1]))
    # veines : distance signée par coin de triangle ; un triangle à cheval sur deux veines n'en porte aucune
    ar=np.maximum(np.linalg.norm(v[T[:,0]]-v[T[:,1]],axis=1),np.linalg.norm(v[T[:,1]]-v[T[:,2]],axis=1))*1.6;vd=np.zeros((nt,3,3),'f4')
    for q,c in((0,9),(1,11)):e=A[:,c][T];e[np.ptp(e,axis=1)>ar]=9;vd[:,:,q]=e
    m.attributes.new('vd','FLOAT_VECTOR','CORNER').data.foreach_set('vector',vd.ravel());m.attributes.new('vw','FLOAT_VECTOR','POINT').data.foreach_set('vector',np.stack([A[:,10],A[:,12],0*A[:,10]],-1).astype('f4').ravel())
    o=D.objects.new(nom,m);S.collection.objects.link(o);m.materials.append(mat_paroi)
# lac : une nappe plate par cuvette, turquoise au bord, bleu profond au large, transparente sur la rive
GLA=None
if os.path.exists(O+'glace.bin'):f=open(O+'glace.bin','rb');g_=np.fromfile(f,'f4',4);e_=np.fromfile(f,'f4',1024*1024).reshape(1024,1024);f.seek(16+12*4*1024*1024);e_=np.where(np.fromfile(f,'f4',1024*1024).reshape(1024,1024)>30,e_,-1e9);f.seek(16+9*4*1024*1024);GLA=(np.fromfile(f,'f4',1024*1024).reshape(1024,1024),g_[2],g_[3],e_);f.close()
def eau(nom,h,w,ox,oy,dx,trou=None):
    if not(w>-1e8).any():return
    W=w.copy()
    for _ in range(3):P=np.pad(W,1,constant_values=-1e9);V=np.max([P[1:-1,:-2],P[1:-1,2:],P[:-2,1:-1],P[2:,1:-1]],0);W=np.where(W>-1e8,W,V)
    ok=W>-1e8;q=ok[:-1,:-1]&ok[1:,:-1]&ok[1:,1:]&ok[:-1,1:]
    if trou is not None:
        yy,xx=np.mgrid[0:q.shape[0],0:q.shape[1]];q&=~((ox+xx*dx>trou[0])&(ox+xx*dx<trou[1])&(oy+yy*dx>trou[2])&(oy+yy*dx<trou[3]))
    j,i=np.nonzero(q);n_=h.shape[1];k=j*n_+i;Q=np.stack([k,k+n_,k+n_+1,k+1],-1);ids,Q=np.unique(Q,return_inverse=True);Q=Q.reshape(-1,4)
    v=np.stack([ox+ids%n_*dx,-(oy+ids//n_*dx),W.ravel()[ids]],-1).astype('f4');m=D.meshes.new(nom);m.from_pydata(v,[],Q)
    # farine glaciaire : un trouble par lac, le plus fort de l'eau qui y arrive
    tb=np.zeros(len(ids),'f4')
    if GLA is not None:
        import cv2
        gx=np.clip((v[:,0]-GLA[1])/16,0,1023).round().astype(int);gy=np.clip((-v[:,1]-GLA[2])/16,0,1023).round().astype(int);nc,lab=cv2.connectedComponents(ok.astype('u1'));la=lab.ravel()[ids];mx_=np.zeros(nc);np.maximum.at(mx_,la,GLA[0][gy,gx]);tb=mx_[la].astype('f4');print('trouble des lacs',np.round(np.sort(mx_[mx_>0])[-5:],2))
    m.attributes.new('farine','FLOAT','POINT').data.foreach_set('value',tb);m.attributes.new('prof','FLOAT','POINT').data.foreach_set('value',(W-h).ravel()[ids].astype('f4'))
    M=D.materials.new(nom);t=N(M);P=t.n('NewGeometry').outputs['Position'];p=t.at('prof');b=t.n('BsdfPrincipled');fa=t.at('farine');fo=t.st(fa,.02,.40);lait=t.mix(t.st(fa,.05,.75),(.040,.215,.285),(.215,.47,.575));pan=t.no(t.sc(P,(.012,.03,.03)),1,3);lait=t.mix(t.m('MULTIPLY',t.st(p,2.5,.1),.45),lait,(.36,.47,.48));lait=t.mix(1,lait,t.mix(pan,(.86,.90,.93),(1.12,1.09,1.06)),'MULTIPLY');t.l(t.mix(fo,t.mix(t.st(p,.3,5.5),(.034,.095,.080),(.002,.017,.036)),lait),b.inputs['Base Color']);b.inputs['Roughness'].default_value=.06;b.inputs['IOR'].default_value=1.33
    bu=t.n('Bump');t.l(t.m('ADD',t.m('MULTIPLY',t.no(P,1.1,3),.05),t.m('MULTIPLY',t.no(P,.22,2),.10)),bu.inputs['Height']);bu.inputs['Distance'].default_value=1;bu.inputs['Strength'].default_value=.35;t.l(bu.outputs[0],b.inputs['Normal'])
    tr=t.n('BsdfTransparent');mx=t.n('MixShader');t.l(t.m('MAXIMUM',t.m('ADD',.25,t.m('MULTIPLY',t.st(p,0,1.6),.75)),t.m('MULTIPLY',fo,t.st(p,-.05,.25))),mx.inputs[0]);t.l(tr.outputs[0],mx.inputs[1]);t.l(b.outputs[0],mx.inputs[2]);ou=t.n('OutputMaterial');t.l(mx.outputs[0],ou.inputs[0]);o=D.objects.new(nom,m);S.collection.objects.link(o);m.materials.append(M);print('eau',nom,len(Q)*dx*dx/1e4,'ha')
mat_paroi=roche_mat('paroi')
f=open(O+'moyen.bin','rb');nm,dm,mx0,my0=np.fromfile(f,'f4',4);nm=int(nm);MO=np.fromfile(f,'f4',nm*nm*8).reshape(8,nm,nm);f.close();maille('loin','camloin',(etale(MO[6],MO[1],dm),proportion(MO[6],MO[1],dm)),mx0,my0,dm);eau('lacs loin',MO[0],MO[7],mx0,my0,dm,(x0+8,x0+n-12,y0+8,y0+n-12));bx0,bx1,by0,by1=mx0+20,mx0+nm*dm-24,my0+20,my0+nm*dm-24;del MO
f=open(O+'relief.bin','rb');f.seek(16+7*4*n*n);eau('lacs',h,np.fromfile(f,'f4',n*n).reshape(n,n),x0,y0,1.)
# glace et neige : un seul maillage posé devant l'appareil
def glace_mat():
    M=D.materials.new('glace');t=N(M);g=t.n('NewGeometry');P=g.outputs['Position'];sx=t.n('SeparateXYZ');t.l(g.outputs['Normal'],sx.inputs[0]);nz=sx.outputs[2];ne,gl,cr,mo,st,sr=[t.at(k) for k in('neige','glace','creux','debris','stries','serac')]
    n1=t.no(P,.05,5,.6);n2=t.no(P,.9,5,.65);n3=t.no(P,9,4,.7);bu_=t.no(P,38,2,.6)
    # neige : blanche, un peu de poussière minérale concentrée dans les creux et sur les vieux névés
    sale=t.m('MULTIPLY',t.st(t.m('ADD',n1,t.m('MULTIPLY',t.m('SUBTRACT',n2,.5),.5)),.44,.68),t.st(ne,2.6,.3));nei=t.mix(t.m('MULTIPLY',sale,.62),(.80,.83,.86),(.47,.42,.36))
    # glace nue : croûte blanche pleine de bulles, bandes bleues, grains de poussière ; bleu franc dès qu'on descend
    ba=t.st(t.m('ADD',t.m('MULTIPLY',st,.9),t.m('MULTIPLY',t.m('SUBTRACT',n2,.5),.9)),-.35,.45);cv=t.n('CombineXYZ');t.l(t.m('MULTIPLY',t.at('travers'),.55),cv.inputs[0]);t.l(t.m('MULTIPLY',t.at('long'),.018),cv.inputs[1]);fil=t.no(cv.outputs[0],1,6,.68);ba=t.st(t.m('ADD',t.m('MULTIPLY',ba,.45),t.m('MULTIPLY',fil,.75)),.34,.76);ice=t.mix(ba,(.27,.315,.335),(.60,.645,.66));ice=t.mix(t.m('MULTIPLY',t.st(n3,.50,.66),t.m('ADD',.25,t.m('MULTIPLY',t.st(n1,.4,.62),.45))),ice,(.20,.185,.165))
    ra=t.st(nz,.80,.35);ice=t.mix(t.m('MULTIPLY',ra,.6),ice,(.30,.46,.55));blanc=t.mix(t.m('MULTIPLY',t.st(cr,.5,2.5),t.m('SUBTRACT',1,t.st(nz,.75,.93))),nei,(.40,.62,.74))
    bleu=t.mix(t.st(cr,1.2,13),(.16,.42,.60),(.012,.10,.22));co=t.mix(t.m('MAXIMUM',t.m('LESS_THAN',gl,.5),t.st(t.m('ADD',ne,t.m('MULTIPLY',t.m('SUBTRACT',n2,.5),.7)),.35,.75)),ice,blanc);co=t.mix(t.m('MULTIPLY',t.m('MULTIPLY',t.st(cr,.35,3.2),gl),t.m('SUBTRACT',1,t.m('MULTIPLY',t.st(nz,.75,.95),t.st(cr,9,4)))),co,bleu)
    # moraine sur la glace : les pierres de l'éboulis photographié
    k='GraniteEboulis';mp=t.n('Mapping');t.l(P,mp.inputs[0]);z=1/TM[k]['metres'];mp.inputs['Scale'].default_value=(z,z,z);ti=[t.n('TexImage',projection='BOX',projection_blend=.3,image=D.images.load(os.path.abspath(f'mat/{k}_{q}.png'),check_existing=True)) for q in('Couleur','Hauteur')];ti[1].image.colorspace_settings.name='Non-Color';[t.l(mp.outputs[0],q.inputs[0]) for q in ti]
    hp=ti[1].outputs[0];mf=t.st(t.m('ADD',mo,t.m('MULTIPLY',t.m('SUBTRACT',hp,.5),.8)),.30,.52);mf=t.m('MULTIPLY',mf,t.st(mo,.02,.15));co=t.mix(mf,co,t.mix(1,ti[0].outputs[0],(.62,.60,.58),'MULTIPLY'))
    he=t.m('ADD',t.m('ADD',t.m('MULTIPLY',n2,.10),t.m('MULTIPLY',n3,.022)),t.m('ADD',t.m('MULTIPLY',bu_,.004),t.m('MULTIPLY',t.m('MULTIPLY',hp,mf),.45)));fr=t.no(t.sc(P,(.8,.8,3.2)),1,6,.7);he=t.m('ADD',he,t.m('MULTIPLY',t.m('MULTIPLY',fr,ra),t.m('MULTIPLY',gl,.55)))
    b=t.n('BsdfPrincipled');t.l(co,b.inputs['Base Color']);t.l(t.m('SUBTRACT',.72,t.m('MULTIPLY',t.m('MULTIPLY',gl,t.st(ne,.7,.2)),.28)),b.inputs['Roughness']);b.inputs['Specular IOR Level'].default_value=.35;b.inputs['IOR'].default_value=1.31
    bu=t.n('Bump');t.l(he,bu.inputs['Height']);bu.inputs['Distance'].default_value=1;bu.inputs['Strength'].default_value=.8;t.l(bu.outputs[0],b.inputs['Normal']);voile(t,b,t.n('OutputMaterial'));return M
if GLA is not None:
    PI_=max(0,math.atan2(cz-tz,math.hypot(tx-cx,ty-cy))) # vue plongeante : les coins du bas s'ouvrent davantage
    fm=f'/tmp/glace{SN}.bin';subprocess.run(['./glace','vue',O,*map(str,(cx,cy,cz,tx,ty)),fm,str(min(120,math.degrees(math.atan2(18/float(a.get('lens',28)),max(.05,math.cos(PI_)-H/W*18/float(a.get('lens',28))*math.sin(PI_))))+3))],check=True);f=open(fm,'rb');nv,nt=np.fromfile(f,'i4',2);v=np.fromfile(f,'f4',nv*3).reshape(-1,3);T=np.fromfile(f,'i4',nt*3).reshape(-1,3);A=np.fromfile(f,'f4',nv*9).reshape(-1,9);A[:,6:8]=A[:,7:9];f.close();os.remove(fm);v[:,1]*=-1;m=D.meshes.new('glace')
    m.vertices.add(nv);m.vertices.foreach_set('co',v.ravel());m.loops.add(nt*3);m.loops.foreach_set('vertex_index',T.ravel());m.polygons.add(nt);m.polygons.foreach_set('loop_start',np.arange(0,nt*3,3,dtype='i4'));m.update(calc_edges=True);m.polygons.foreach_set('use_smooth',np.ones(nt,bool))
    if nt:
        z_=np.empty(nt*3,'f4');m.polygons.foreach_get('normal',z_)
        if z_[2::3].mean()<0:m.flip_normals()
    for q,z in enumerate(('neige','glace','creux','debris','stries','serac','travers','long')):m.attributes.new(z,'FLOAT','POINT').data.foreach_set('value',A[:,q].copy())
    ob=D.objects.new('glace',m);S.collection.objects.link(ob);m.materials.append(glace_mat());del v,T,A
maille('sol','cam',TE,x0,y0,1.);gc.collect()
# arrière-plan
f=open(O+'lointain.bin','rb');nf,df,fx0,fy0=np.fromfile(f,'f4',4);nf=int(nf);MO=np.fromfile(f,'f4',nf*nf*8).reshape(8,nf,nf);f.close();maille('fond','camfond',(etale(MO[6],MO[1],df),proportion(MO[6],MO[1],df)),fx0,fy0,df);eau('lacs fond',MO[0],MO[7],fx0,fy0,df,(bx0,bx1,by0,by1));del MO;gc.collect()
# --- blocs
if any(os.path.exists(O+f'blocs_{q}.bin') for q in 'abcd') and a.get('blocs','1')=='1':
    R=np.concatenate([np.fromfile(O+f'blocs_{q}.bin','f4').reshape(-1,10) for q in 'abcd' if os.path.exists(O+f'blocs_{q}.bin')]);R=R[(R[:,0]>x0+4)&(R[:,0]<x0+n-5)&(R[:,1]>y0+4)&(R[:,1]<y0+n-5)];dc=np.hypot(R[:,0]-cx,R[:,1]-cy);ux,uy=tx-cx,ty-cy;co_=((R[:,0]-cx)*ux+(R[:,1]-cy)*uy)/np.maximum(1e-6,dc*math.hypot(ux,uy));R=R[(R[:,3]*2>dc*.0016)&((dc<25)|(co_>.55))];R=R if GLA is None else R[GLA[3][np.clip((R[:,1]-GLA[2])/16,0,1023).round().astype(int),np.clip((R[:,0]-GLA[1])/16,0,1023).round().astype(int)]<R[:,2]+2];R=R if not os.path.exists(O+'neige_relief.bin') else R[R[:,2]+R[:,3]*.9>(lambda q,i,j:np.where(q[4+j*n+i]>0,h[j,i]+q[4+j*n+i],-1e9))(np.fromfile(O+'neige_relief.bin','f4'),np.clip(R[:,0]-x0,0,n-1).round().astype(int),np.clip(R[:,1]-y0,0,n-1).round().astype(int))];t_=R[:,3]/np.hypot(R[:,0]-cx,R[:,1]-cy);R=R if len(R)<330000 else R[t_>=np.partition(t_,-330000)[-330000]];fb_=f'/tmp/blocs{SN}.bin';R.tofile(fb_);subprocess.run(['./paroi',str(SN),'pose',fb_],check=True);R=np.fromfile(fb_,'f4').reshape(-1,10);R=R[R[:,3]>0];
    # bloc caché derrière une crête : la roche y est en maille large, il semblerait flotter
    ca_=np.zeros(len(R),bool)
    for q_ in np.linspace(.05,.97,60):
        X_=cx+(R[:,0]-cx)*q_;Y_=cy+(R[:,1]-cy)*q_;ok_=(X_>x0)&(X_<x0+n-1)&(Y_>y0)&(Y_<y0+n-1);ca_|=ok_&(h[np.clip(Y_-y0,0,n-1).astype(int),np.clip(X_-x0,0,n-1).astype(int)]>cz+(R[:,2]+.5-cz)*q_+.8)
    # de même au dos d'une crête, vue par la tranche
    gy_,gx_=np.gradient(h);bi=np.clip(R[:,0]-x0,0,n-1).astype(int);bj=np.clip(R[:,1]-y0,0,n-1).astype(int);dx_=R[:,0]-cx;dy_=R[:,1]-cy;di_=np.sqrt(dx_**2+dy_**2+(R[:,2]-cz)**2)
    ca_|=(di_>60)&((gx_[bj,bi]*dx_+gy_[bj,bi]*dy_-(R[:,2]-cz))/di_/np.sqrt(1+gx_[bj,bi]**2+gy_[bj,bi]**2)<-.12);R=R[~ca_];mb=roche_mat('bloc',True);dc=np.hypot(R[:,0]-cx,R[:,1]-cy);vl=math.hypot(tx-cx,ty-cy);co_=((R[:,0]-cx)*(tx-cx)+(R[:,1]-cy)*(ty-cy))/vl/(dc+1e-3);R=R[(R[:,3]*2>dc*.0013)&((dc<9)|(co_>.74))] # seulement ce que l'on voit
    col=D.collections.new('roches');noms=[]
    for i in range(32):
        L=open(f'out/roche{i}.obj').read().split('\n');v=np.array([l[2:].split() for l in L if l[:2]=='v '],'f4');q=np.array([l[2:].split() for l in L if l[:2]=='f '],'i4')-1;m=D.meshes.new(f'r{i}');m.from_pydata(v,[],q);m.polygons.foreach_set('use_smooth',np.ones(len(q),bool));m.materials.append(mb);ob=D.objects.new(f'r{i:02d}',m);col.objects.link(ob)
    for ob in col.objects:S.collection.objects.link(ob);ob.location=(0,0,-9999)
    pm=D.meshes.new('pts');pm.vertices.add(len(R));pm.vertices.foreach_set('co',np.stack([R[:,0],-R[:,1],R[:,2]],-1).astype('f4').ravel())
    # orientation : axe z du bloc sur la normale d'appui, puis tour au hasard
    nx_,ny_,nz_=R[:,4],-R[:,5],R[:,6];ax=np.stack([-ny_,nx_,np.zeros_like(nx_)],-1);an=np.arccos(np.clip(nz_,-1,1));ax/=np.maximum(1e-6,np.linalg.norm(ax,axis=1))[:,None];q1=np.concatenate([np.cos(an/2)[:,None],ax*np.sin(an/2)[:,None]],1);w=R[:,7];q2=np.stack([np.cos(w/2),0*w,0*w,np.sin(w/2)],-1)
    A,Bq=q1,q2;qq=np.stack([A[:,0]*Bq[:,0]-A[:,3]*Bq[:,3],A[:,1]*Bq[:,0]+A[:,2]*Bq[:,3],A[:,2]*Bq[:,0]-A[:,1]*Bq[:,3],A[:,0]*Bq[:,3]+A[:,3]*Bq[:,0]],-1).astype('f4')
    pm.attributes.new('rot','QUATERNION','POINT').data.foreach_set('value',qq.ravel());pm.attributes.new('ech','FLOAT','POINT').data.foreach_set('value',R[:,3].astype('f4'));pm.attributes.new('id_','INT','POINT').data.foreach_set('value',R[:,8].astype('i4'));ub=origine(src,sed,R[:,0]-x0,R[:,1]-y0);tc_=np.ones((len(R),4),'f4');tc_[:,:3]=LUT[ub];pm.attributes.new('teinte','FLOAT_COLOR','POINT').data.foreach_set('color',tc_.ravel());pm.attributes.new('rouille','FLOAT','POINT').data.foreach_set('value',np.isin(ub,(10,17)).astype('f4'));pm.attributes.new('ech_','FLOAT','POINT').data.foreach_set('value',R[:,3].astype('f4'));po=D.objects.new('pts',pm);S.collection.objects.link(po)
    ng=D.node_groups.new('g','GeometryNodeTree');ng.interface.new_socket('G',in_out='INPUT',socket_type='NodeSocketGeometry');ng.interface.new_socket('G',in_out='OUTPUT',socket_type='NodeSocketGeometry');I=ng.nodes.new('NodeGroupInput');Og=ng.nodes.new('NodeGroupOutput');ip=ng.nodes.new('GeometryNodeInstanceOnPoints');ci=ng.nodes.new('GeometryNodeCollectionInfo');ci.inputs[0].default_value=col;ci.inputs['Separate Children'].default_value=True;ci.inputs['Reset Children'].default_value=True;ip.inputs['Pick Instance'].default_value=True
    def na(k,ty):
        z=ng.nodes.new('GeometryNodeInputNamedAttribute');z.data_type=ty;z.inputs[0].default_value=k;return next(s for s in z.outputs if s.enabled)
    L=ng.links;L.new(I.outputs[0],ip.inputs['Points']);L.new(ci.outputs[0],ip.inputs['Instance']);L.new(na('id_','INT'),ip.inputs['Instance Index']);L.new(na('rot','QUATERNION'),ip.inputs['Rotation']);L.new(na('ech','FLOAT'),ip.inputs['Scale']);L.new(ip.outputs[0],Og.inputs[0]);po.modifiers.new('g','NODES').node_group=ng;print('blocs',len(R))
# --- lumière, ciel, brume, appareil photo
az_=math.degrees(math.atan2(cx-tx,ty-cy))+float(a.get('cote',50)) # soleil dans le dos, de côté
az,el=math.radians(float(a.get('az',az_))),math.radians(float(a.get('el',38)));wd=D.worlds.new('w');S.world=wd;t=N(wd);sk=t.n('TexSky');cit=[e.identifier for e in sk.bl_rna.properties['sky_type'].enum_items];sk.sky_type='MULTIPLE_SCATTERING' if 'MULTIPLE_SCATTERING' in cit else 'NISHITA';sk.sun_elevation=el;sk.sun_rotation=az;sk.sun_disc=True;sk.sun_intensity=.6;sk.altitude=1500
bg=t.n('Background');t.l(sk.outputs[0],bg.inputs[0]);bg.inputs[1].default_value=float(a.get('ciel',.12));ow=t.n('OutputWorld');t.l(bg.outputs[0],ow.inputs[0])
c=D.cameras.new('c');c.lens=float(a.get('lens',28));c.clip_end=60000;c.clip_start=.05;co=D.objects.new('c',c);S.collection.objects.link(co);S.camera=co;from mathutils import Vector
co.location=(cx,-cy,cz);co.rotation_euler=(Vector((tx,-ty,tz))-co.location).to_track_quat('-Z','Y').to_euler();print('camera',cx,cy,cz,'cible',tz)
S.render.engine='CYCLES';S.cycles.device='CPU';S.cycles.samples=SPP;S.cycles.use_adaptive_sampling=True;S.cycles.adaptive_threshold=.03;S.cycles.use_denoising=True;S.cycles.debug_use_compact_bvh=True;S.cycles.max_bounces=4;S.cycles.diffuse_bounces=2;S.render.resolution_x=W;S.render.resolution_y=H;S.render.threads_mode='AUTO'
S.view_settings.view_transform='AgX';S.view_settings.look='AgX - High Contrast';S.view_settings.exposure=float(a.get('exp',0))
S.render.image_settings.file_format='PNG';S.render.filepath=os.path.abspath(a.get('out','out/img.png'));R=h=sed=trav=Q=dep=fra=None;gc.collect();print('Ko avant',resource.getrusage(resource.RUSAGE_SELF).ru_maxrss//1000);bpy.ops.render.render(write_still=True)
print('Ko',resource.getrusage(resource.RUSAGE_SELF).ru_maxrss//1000)
