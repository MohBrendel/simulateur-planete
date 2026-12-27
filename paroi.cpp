// ÉTAPE 4 : du relief à 1 m au vrai maillage 3D. Les triangles sont coupés jusqu'à la taille voulue, mesurée dans l'espace
// (une paroi verticale reçoit donc autant de détail qu'un replat), puis poussés selon la normale : blocs, dièdres, toits, écailles.
//   paroi site cam x y z k lmin fichier tx ty   détail selon la distance à l'appareil photo, large hors du champ
//   paroi site pose fichier                 remet des blocs (10 réels chacun) sur la surface en relief
//   paroi site zone x y demi l fichier      détail constant, parois seulement (pour Unreal)
#include "geo.hpp"
#include <unordered_map>
#include <chrono>
struct P3{F x,y,z;};static int n;static F X0,Y0,DX=1;static VF H_,S_,G_,NX,NY,Q_,SRC,EB;static int ng;static F gx0,gy0;static VF GL;
static F bl(const VF&a,F x,F y){x=cl((x-X0)/DX,0,n-1.01f);y=cl((y-Y0)/DX,0,n-1.01f);int i=x,j=y;F u=x-i,v=y-j;size_t k=j*(size_t)n+i;return(a[k]*(1-u)+a[k+1]*u)*(1-v)+(a[k+n]*(1-u)+a[k+n+1]*u)*v;}
// Sur une falaise haute d'une maille, l'éboulis du pied ne remonte pas le long du mur : hauteur de p.z au-dessus du pied, 0 sur sol normal ; s corrigé
static F pied(F x,F y,F z,F&s){int i=cl((x-X0)/DX,0,n-1.01f),j=cl((y-Y0)/DX,0,n-1.01f);size_t k=j*(size_t)n+i;const size_t q[4]={k,k+1,k+n,k+n+1};F a=1e9,b=-1e9,m=1e9;for(size_t c:q){a=min(a,H_[c]);b=max(b,H_[c]);m=min(m,S_[c]);}if(b-a<2.5f*DX)return 0;if(z>a+.8f)s=m;return max(0.f,z-a);}
static F h1(int a,int b){return hs(a,b,SD+500);}
// Une famille de fractures : des tranches de largeur inégale, elles-mêmes recoupées 3 fois (gros, moyen, petit, éclat).
struct Tr{int id[4];F bord,c;int niv;}; // bord : distance au plan le plus proche ; c : centre de la plus petite tranche
static Tr tranche(F u,F pas,int k,int nm){Tr r;F w=u/pas;int i=floorf(w);auto lim=[&](int q){return q+.36f*(h1(q,k)*2-1);};if(w<lim(i))i--;else if(w>=lim(i+1))i++;F a=lim(i)*pas,b=lim(i+1)*pas;int id=i*1000003+k*7177;r.id[0]=id;r.niv=0;for(int q=1;q<4;q++){if(q<nm&&!(q>1&&hs(id,q,SD+555)<(SITE?.22f:.25f))){F c1=a+(b-a)*(.2f+.22f*hs(id,1,SD+556)),c2=a+(b-a)*(.56f+.24f*hs(id,2,SD+556));int z=u<c1?0:u<c2?1:2;if(z==0)b=c1;else if(z==1){a=c1;b=c2;}else a=c2;id=id*31+z*17+q;}r.id[q]=id;}r.bord=min(u-a,b-u);r.c=.5f*(a+b);return r;}
struct Rel{F r,fis;};
// Pans de paroi : des secteurs d'une cinquantaine de mètres, chacun avec ses fractures orientées comme le versant (à un écart près)
struct Pan{F x,y,a;};static vector<Pan> PA;static int np_;static const F TP=48;
static void pans(){np_=n*DX/TP+3;PA.resize(np_*np_);for(int j=0;j<np_;j++)for(int i=0;i<np_;i++){F x=X0+(i-1+.15f+.7f*hs(i,j,SD+540))*TP,y=Y0+(j-1+.15f+.7f*hs(i,j,SD+541))*TP,sx=0,sy=0;for(int b=-4;b<=4;b++)for(int a=-4;a<=4;a++){sx+=bl(NX,x+a*6,y+b*6);sy+=bl(NY,x+a*6,y+b*6);}F e=(hs(i,j,SD+542)-.5f)*(SITE?1.3f:.6f);PA[j*np_+i]={x,y,atan2f(sy,sx)+e};}}
static int panDe(F x,F y){int i=floorf((x-X0)/TP)+1,j=floorf((y-Y0)/TP)+1,m=0;F d=1e18;for(int b=max(0,j-1);b<=min(np_-1,j+1);b++)for(int a=max(0,i-1);a<=min(np_-1,i+1);a++){const Pan&p=PA[b*np_+a];F q=(p.x-x)*(p.x-x)+(p.y-y)*(p.y-y);if(q<d){d=q;m=b*np_+a;}}return m;}
static F nz3(F x,F y,F z,int s,int o){return .5f*(fb(x+z*.37f,y-z*.61f,s,o)+fb(y+z*.83f,z+x*.21f,s+7,o));}
// base du maillage : relief lissé dans les parois, et partout sur la roche nue du massif 3 (les marches d'un mètre du calcul y feraient des palissades)
static F base_(F x,F y){F g=hypotf(bl(NX,x,y),bl(NY,x,y)),w=sm(.9f,1.5f,g);if(alpin())w=max(w,1-sm(.05f,.4f,bl(S_,x,y)));return mix(bl(H_,x,y),bl(G_,x,y),(ORD?1:.85f)*w);}
static F prf(F x,F y,F z){F g=hypotf(bl(NX,x,y),bl(NY,x,y));return(bl(G_,x,y)-z)/sqrtf(1+g*g);} // profondeur sous la surface lissée
// Paroi = empilement de blocs entiers. Un bloc tient si son centre est assez enfoui, avec une part de hasard à chaque taille.
// On avance depuis l'air vers la roche : le premier bloc en place donne la surface. Dièdres, toits et vires en sortent tout seuls.
static Rel relief_(F x,F y,F z,F d,F nx,F ny,F nzz,F sus,int nm,const Roche&ro,int pn,F poli){static const F pe[2][2]={{.16f,-.10f},{.32f,-.24f}},p0[3]={24,27,20};const F fa=ro.am*(1-.75f*poli),am[4]={1.4f*fa,.85f*fa,.30f*fa,.13f*fa},pas[3]={p0[0]*ro.bloc,p0[1]*ro.bloc,p0[2]*ro.bloc*(1-.45f*ro.feu)};const int S=SITE>0;const F zo=sm(-.2f,.25f,nz3(x/45,y/45,z/45,SD+530,3)),am_[4]={1,.75f+.25f*zo,.4f+.6f*zo,.4f+.6f*zo};
 F wx=1.3f*nz3(x/30,y/30,z/30,SD+510,2)+.10f*nz3(x/2.3f,y/2.3f,z/2.3f,SD+511,2),wy=1.3f*nz3(x/30+9,y/30,z/30,SD+520,2)+.10f*nz3(x/2.3f+5,y/2.3f,z/2.3f,SD+511,2);
 F an[2]={PA[pn].a,PA[pn].a+1.5708f+.5f*(hs(pn,1,SD+543)-.5f)};if(ORD){an[0]=.45f;an[1]=1.9f;} // fractures régionales, les mêmes d'un bout à l'autre de la paroi
 F gd[3];{const F e=.6f;gd[0]=(prof(x+e,y,z)-d)/e;gd[1]=(prof(x,y+e,z)-d)/e;gd[2]=(prof(x,y,z+e)-d)/e;for(F&q:gd)q=cl(q,-1.5f,1.5f);if(fabsf(gd[2])<.35f)gd[2]=gd[2]<0?-.35f:.35f;}
 F M[3][3]={{cosf(an[0]),sinf(an[0]),pe[S][0]},{cosf(an[1]),sinf(an[1]),pe[S][1]},{gd[0],gd[1],gd[2]}},I[3][3];
 F D=M[0][0]*(M[1][1]*M[2][2]-M[1][2]*M[2][1])-M[0][1]*(M[1][0]*M[2][2]-M[1][2]*M[2][0])+M[0][2]*(M[1][0]*M[2][1]-M[1][1]*M[2][0]);if(fabsf(D)<.15f)D=D<0?-.15f:.15f;
 for(int a=0;a<3;a++)for(int b=0;b<3;b++){int a1=(b+1)%3,a2=(b+2)%3,b1=(a+1)%3,b2=(a+2)%3;I[a][b]=(M[a1][b1]*M[a2][b2]-M[a1][b2]*M[a2][b1])/D;}
 F u0[3]={(x+wx)*M[0][0]+(y+wy)*M[0][1]+z*M[0][2],(x+wx)*M[1][0]+(y+wy)*M[1][1]+z*M[1][2],d},du[3];for(int a=0;a<3;a++)du[a]=M[a][0]*nx+M[a][1]*ny+M[a][2]*nzz;
 F bo=0;auto tient_=[&](F t){Tr T[3];F e[3];for(int a=0;a<3;a++){F u=u0[a]+du[a]*t;T[a]=tranche(u,pas[a],a+3*pn*(a<2),nm);e[a]=T[a].c-u;}F cx=x+nx*t+I[0][0]*e[0]+I[0][1]*e[1]+I[0][2]*e[2],cy=y+ny*t+I[1][0]*e[0]+I[1][1]*e[1]+I[1][2]*e[2],cz=z+nzz*t+I[2][0]*e[0]+I[2][1]*e[1]+I[2][2]*e[2];
  F f=prf(cx,cy,cz)+sus+5.f*nz3(cx/52,cy/52,cz/70,SD+531,2)+1.7f*nz3(cx/15,cy/15,cz/22,SD+532,2);for(int q=0;q<nm;q++)f+=am[q]*am_[q]*(hs(T[0].id[q]*3+T[1].id[q]*7,T[2].id[q],SD+550+q)*2-1);
  {F fm=0;for(int b=-2;b<=2;b++)fm+=dur(u0[2]+du[2]*t+e[2]+b*.4f);fm/=5;f-=(1-sm(.45f,.85f,fm))*3.2f;}
  F b[3]={T[0].bord,T[1].bord,T[2].bord};sort(b,b+3);bo=b[1];return f>0;};
 const F L=9;const F X_=x,Y_=y,Z_=z,U_[3]={u0[0],u0[1],u0[2]};F gh=hypotf(nx,ny)+1e-4f,tx=-ny/gh,ty=nx/gh,bx=-ty*nzz,by=tx*nzz,bz=ty*nx-tx*ny;F th[3],bh=0; // médiane de trois visées proches : pas de lame plus mince que le demi-mètre
 for(int v=2;v>=0;v--){F o=v?(v==1?1.f:-1.f)*(.34f+.5f*ro.arr):0,ox=o*(tx+bx),oy=o*(ty+by),oz=o*bz;x=X_+ox;y=Y_+oy;z=Z_+oz;for(int a=0;a<3;a++)u0[a]=U_[a]+M[a][0]*ox+M[a][1]*oy+M[a][2]*oz;F t=L,pasr=.4f;while(t>-L&&!tient_(t))t-=pasr;F a=t,b=t+pasr;for(int q=0;q<5;q++){F m=.5f*(a+b);if(tient_(m))a=m;else b=m;}tient_(a-.02f);th[v]=a;bh=bo;}F a=max(min(th[0],th[1]),min(max(th[0],th[1]),th[2]));F ar=max(ro.arr,poli);a=mix(a,(th[0]+th[1]+th[2])/3,ar);F li=prf(X_,Y_,Z_)+sus+5.f*nz3(X_/52,Y_/52,Z_/70,SD+531,2)+1.7f*nz3(X_/15,Y_/15,Z_/22,SD+532,2),ta=mix(1.25f,.35f,zo)*ro.bloc,e_=a-li;bool su=fabsf(a-th[0])<.3f;a=li+(e_>0?1:-1)*sm(.9f*ta,1.08f*ta,fabsf(e_))*e_;F cr=su?1-sm(.01f,.10f,bh):0;if(su)a-=ro.arr*(1-poli)*.42f*expf(-bh/.38f);return{a-cr*.05f*(1-poli),1-.5f*cr};}
// Roche massive (rhyolite, granite, filons) : pas de lits, elle casse en facettes planes. À chaque échelle, la surface est
// l'enveloppe de pyramides obliques ; là où deux facettes se rejoignent en creux passe une fissure.
static F facette(F u,F v,F L,int s,F&joint,F al=1.7f){u/=L;v/=L*al;int i=floorf(u),j=floorf(v);F m1=-9,m2=-9;for(int b=-2;b<3;b++)for(int a=-2;a<3;a++){int I=i+a,J=j+b;F x=u-(I+.15f+.7f*hs(I,J,s)),y=v-(J+.15f+.7f*hs(I,J,s+1)),t=1.1f*(hs(I,J,s+2)-.5f),c=1-t*t*.5f;F X=x*c+y*t,Y=y*c-x*t;
  F h=.55f*hs(I,J,s+3)+.9f*(hs(I,J,s+4)-.5f)*X+.9f*(hs(I,J,s+5)-.5f)*Y-max(fabsf(X)*mix(.5f,1.7f,hs(I,J,s+6)),fabsf(Y)*mix(.4f,1.5f,hs(I,J,s+7)));if(h>m1){m2=m1;m1=h;}else m2=max(m2,h);}joint=(m1-m2)*L;return m1+.05f;}
static bool massive(int u){return u==RHYO||u==GRAN||u==ANDE||u==TUFV||u==BASA||u==MICR||u==GNEI||u==MARB||u==CONG||u==GRAB||u==DIOR||u==GABB||u==IGNI||u==AMPH||u==BASP||(alpin()&&u!=MARN);}
// Niche creusée : toit franc, fond arrondi. Rend la profondeur (0 à 1) ; u le long de la paroi, v en hauteur
static F niche(F u,F v,F L,F al,F prob,int s){u/=L;v/=L*al;int i=floorf(u),j=floorf(v);F m=0;for(int b=-1;b<2;b++)for(int a=-1;a<2;a++){if(hs(i+a,j+b,s)>prob)continue;F du=(u-(i+a+.5f+.5f*(hs(i+a,j+b,s+1)-.5f)))/.42f,dv=(v-(j+b+.5f+.5f*(hs(i+a,j+b,s+2)-.5f)))/.46f;dv*=dv>0?1.7f:.8f;F q=du*du+dv*dv;if(q<1)m=max(m,sqrtf(1-q)*mix(.4f,1,hs(i+a,j+b,s+3)));}return m;}
// Veines : distance signée au plan de la veine la plus proche et demi-épaisseur. Serrées près des failles et des filons, rares ailleurs.
struct Ve{F d,w;};
static Ve veine(F u,F pas,F t1,F t2,F dens,int s){F v=u/pas;int i=floorf(v);Ve b{9,0};F m=1e9;for(int q=i-1;q<=i+1;q++){F h=hs(q,1,s);if(h>dens)continue;F c=(q+.5f+.8f*(hs(q,2,s)-.5f))*pas,w=mix(.006f,.10f,powf(hs(q,3,s),3))*(.25f+1.3f*vn(t1/6+q*7.f,t2/6,s+5)-.35f*vn(t1/1.1f,t2/1.1f+q,s+6));if(w<.003f)continue;F d=u-c;if(fabsf(d)-w<m){m=fabsf(d)-w;b={d,w};}}return b;}
// Dalle de lapiaz : fentes de dissolution le long de deux familles de fractures, blocs aux épaules arrondies, rigoles dans la pente,
// cuvettes à fond plat, bancs en marches basses. Rend le creux (m) ; som : 1 au fond d'une fente.
static F lapiaz(F x,F y,F z,F d,F tr,F g,F&som){som=0;F ep=0;const F wx=.55f*fb(x/4.5f,y/4.5f,SD+940,3),wy=.55f*fb(x/4.5f+9,y/4.5f,SD+941,3);
 static const F an[4]={.35f,1.75f,.52f,1.58f},pa[4]={2.6f,4.3f,.95f,1.5f},la[4]={.24f,.20f,.045f,.045f},pr[4]={2.6f,2.2f,.35f,.35f};
 for(int f=0;f<4;f++){F c=cosf(an[f]),s=sinf(an[f]),u=((x+wx)*c+(y+wy)*s)/pa[f],v=-x*s+y*c;for(int q=floorf(u)-1;q<=floorf(u)+1;q++){F h=hs(q,f,SD+942),o=sm(-.18f,.22f,fb(v/(pa[f]*2.6f),q*5.1f,SD+943+f,3));if(o<=0)continue;F w=la[f]*mix(.12f,1,h*h)*o,e=fabsf(u-(q+.5f+.8f*(hs(q,f,SD+947)-.5f)))*pa[f],k=1-sm(w*.75f,w*1.1f+.03f,e);som=max(som,k*min(1.f,w/.05f));ep=max(ep,k*pr[f]*mix(.35f,1,hs(q,f,SD+948))*o+.75f*min(.3f,w*1.5f)*expf(-max(0.f,e-w)/.22f));}}
 F l=tr+.10f*nz3(x/1.3f,y/1.3f,z/1.3f,SD+950,2),a=l/.34f,b=l/1.1f+.4f*fb(x/6,y/6,SD+951,2);auto cr=[](F t){t=fabsf(2*(t-floorf(t))-1);return 1-t*t;}; // rigoles rondes, crêtes vives
 F zo=sm(.05f,.35f,g)*sm(-.15f,.2f,fb(x/11,y/11,SD+952,3));ep+=zo*(.055f*cr(a)+.14f*cr(b));
 ep+=.16f*sm(.05f,.45f,niche(x+wx,y+wy,2.3f,1,.20f,SD+955));
 F m=d/1.15f+.35f*fb(x/9,y/9,SD+957,2),t=m-floorf(m);ep-=.42f*sm(.02f,.20f,g)*(sm(0,.12f,t)-t);return ep-.05f*nz3(x/.5f,y/.5f,z/.5f,SD+958,3);}
// Lits en façade : chaque banc avance ou recule un peu, un joint creux le sépare du suivant, des cassures verticales le coupent en blocs.
// Trois épaisseurs. Le passage d'un bloc à l'autre est étalé sur la taille du maillage, sinon le bord s'effiloche en peigne.
static F lits(F x,F y,F z,F d,F se){F r=0;static const F L[3]={6.5f,1.7f,.42f},A[3]={1.0f,.48f,.15f};for(int k=0;k<3;k++){const F l=L[k],fo=1-sm(.18f,.45f,se/l);if(fo<=0)break;
  F m=d/l+.9f*fb(d/(l*5),k*9.f,SD+970,2)+.10f*nz3(x/(l*5),y/(l*5),z/(l*5),SD+971+k,2);int i=floorf(m);F t=m-i,la=max(.05f*l,1.5f*se)/l;
  auto banc=[&](int i){F w=l*mix(1.3f,3.6f,hs(i,k,SD+980)),v=0,j=9;for(int f=0;f<2;f++){F a=f?1.9f:.45f,u=(x*cosf(a)+y*sinf(a)+.25f*l*nz3(x/(l*2),y/(l*2),z/(l*2),SD+982+k,2))/w+hs(i,f,SD+981);int q=floorf(u);F s=u-q,lb=max(.04f*l,.9f*se)/w,b=min(s,1-s),n=hs(i*7+k,q,SD+979+f),n2=hs(i*7+k,s<.5f?q-1:q+1,SD+979+f);v+=.36f*(mix(.5f*(n+n2),n,sm(0,lb,b))-.5f);j=min(j,b*w);}return .5f*(hs(i,k,SD+978)-.5f)+v-.30f*(1-sm(.02f*l,.05f*l+.9f*se,j));};
  F v=banc(i),bo=min(t,1-t);if(bo<la)v=mix(.5f*(v+banc(t<.5f?i-1:i+1)),v,sm(0,la,bo));
  r+=fo*A[k]*(.35f+.65f*sm(-.25f,.15f,nz3(x/(l*7),y/(l*7),z/(l*4),SD+975+k,2)))*(v-.45f*(1-sm(0,la+.03f,bo)));}return r;}
struct So{F x,y,z;};
static vector<So> V;static vector<array<int,3>> T;
int main(int c,char**v){const bool pose=c>3&&string(v[2])=="pose";if(c<8&&!pose){puts("voir en tête du fichier");return 1;}init(atoi(v[1]));litCadre();bool cam=v[2][0]=='c',fond=string(v[2])=="camfond",loin=fond||string(v[2])=="camloin";string O=dossier();FILE*f=fopen((O+(fond?"lointain.bin":loin?"moyen.bin":"relief.bin")).c_str(),"rb");F hd[4];if(!f||fread(hd,4,4,f)!=4)return 1;n=hd[0];DX=hd[1];X0=hd[2];Y0=hd[3];size_t N=n*(size_t)n;H_.resize(N);S_.resize(N);if(!fread(H_.data(),4,N,f)||!fread(S_.data(),4,N,f))return 1;Q_.resize(N);if(!fread(Q_.data(),4,N,f)||!fread(Q_.data(),4,N,f))return 1;for(F&q:Q_)q=log10f(max(1.f,q));fseek(f,16+6*4*N,SEEK_SET);SRC.resize(N);if(fread(SRC.data(),4,N,f)!=N)return 1;fclose(f);
 f=fopen((O+"fond.bin").c_str(),"rb");if(!f||fread(hd,4,4,f)!=4)return 1;ng=hd[0];gx0=hd[2];gy0=hd[3];GL.resize(ng*(size_t)ng);if(!fread(GL.data(),4,GL.size(),f)||!fread(GL.data(),4,GL.size(),f))return 1;fclose(f);
 // normale lissée sur quelques mètres : le relief est poussé dans une direction qui ne tremble pas
 G_=H_;VF t(N);for(int k=0;k<(DX>1?2:14);k++){for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){size_t i=y*(size_t)n+x;t[i]=.5f*G_[i]+.125f*(G_[i-1]+G_[i+1]+G_[i-n]+G_[i+n]);}for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++)G_[y*(size_t)n+x]=t[y*(size_t)n+x];}
 NX.assign(N,0);NY.assign(N,0);for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){size_t i=y*(size_t)n+x;NX[i]=(G_[i+1]-G_[i-1])*.5f/DX;NY[i]=(G_[i+n]-G_[i-n])*.5f/DX;}
 F cx=pose?0:atof(v[3]),cy=pose?0:atof(v[4]),cz=cam?atof(v[5]):0,k=cam?atof(v[6]):0,lm=pose?.5f:cam?atof(v[7]):atof(v[6]),de=cam||pose?1e9:atof(v[5]);const char*nom=v[pose?3:cam?8:7];const bool plein=alpin();VF BL;F vx=0,vy=0;if(cam&&c>10){vx=atof(v[9])-cx;vy=atof(v[10])-cy;F l=hypotf(vx,vy);vx/=l;vy/=l;}
 // distance à l'éboulis le plus proche, en mètres : la roche y rejoint le sol sans marche
 EB.assign(N,99);for(size_t i=0;i<N;i++)if(S_[i]>.2f)EB[i]=0;for(int s=0;s<2;s++)for(int b=1;b<n-1;b++)for(int a=1;a<n-1;a++){int y=s?n-1-b:b,x=s?n-1-a:a,q=s?1:-1;size_t i=y*(size_t)n+x;EB[i]=min({EB[i],EB[i+q]+DX,EB[i+q*n]+DX,EB[i+q*n+1]+1.41f*DX,EB[i+q*n-1]+1.41f*DX});}
 // vue lointaine : on laisse vide le carré déjà couvert à 1 m, avec un léger recouvrement plus bas
 F ax=1e9,ay=1e9,bx=-1e9,by=-1e9;if(loin){f=fopen((O+(fond?"moyen.bin":"relief.bin")).c_str(),"rb");F q[4];if(!f||fread(q,4,4,f)!=4)return 1;fclose(f);ax=q[2]+4;ay=q[3]+4;bx=q[2]+q[0]*q[1]-5*q[1];by=q[3]+q[0]*q[1]-5*q[1];}auto creux=[&](F x,F y){return x>ax&&y>ay&&x<bx&&y<by?(fond?22.f:6.f):0.f;};
 // grille de départ : 1 m, ou 2 m au loin
 vector<int> id(N,-1);auto som=[&](int x,int y){size_t i=y*(size_t)n+x;if(id[i]<0){id[i]=V.size();F g=hypotf(NX[i],NY[i]);V.push_back({X0+x*DX,Y0+y*DX,-creux(X0+x*DX,Y0+y*DX)+base_(X0+x*DX,Y0+y*DX)});}return id[i];};
 if(pose){f=fopen(nom,"rb");if(!f)return 1;fseek(f,0,SEEK_END);BL.resize(ftell(f)/4);rewind(f);if(fread(BL.data(),4,BL.size(),f)!=BL.size())return 1;fclose(f);for(size_t i=0;i<BL.size();i+=10){F x=BL[i],y=BL[i+1],g=hypotf(bl(NX,x,y),bl(NY,x,y));V.push_back({x,y,base_(x,y)});}}
 else for(int y=2;y<n-3;y++)for(int x=2;x<n-3;x++){if(X0+x*DX>ax+3*DX&&Y0+y*DX>ay+3*DX&&X0+x*DX<bx-4*DX&&Y0+y*DX<by-4*DX)continue;if(fabsf(X0+x*DX-cx)>de||fabsf(Y0+y*DX-cy)>de)continue;if(!cam&&!plein){size_t i=y*(size_t)n+x;F m=0;for(int b=-3;b<=4;b++)for(int a=-3;a<=4;a++){int q=min(n-1,max(0,y+b))*n+min(n-1,max(0,x+a));m=max(m,hypotf(NX[q],NY[q]));}if(m<1.15f)continue;}
  int a=som(x,y),b=som(x+1,y),d=som(x+1,y+1),e=som(x,y+1);if((x+y)&1){T.push_back({a,b,e});T.push_back({b,d,e});}else{T.push_back({a,b,d});T.push_back({a,d,e});}}
 // horizon vu de l'appareil : ce qui est derrière une crête reste en maille large
 const int AZ=2048,DI=1200;const F PH=DX>9?13.f:DX>1?3.6f:1.3f;VF HO;if(cam){HO.assign(AZ*DI,-9);
  #pragma omp parallel for
  for(int a=0;a<AZ;a++){F t=(a+.5f)*6.2831853f/AZ,c_=cosf(t),s_=sinf(t),m=-9;for(int d=0;d<DI;d++){F x=cx+c_*(d+3)*PH,y=cy+s_*(d+3)*PH;HO[a*DI+d]=m;if(x>X0&&y>Y0&&x<X0+(n-1)*DX&&y<Y0+(n-1)*DX)m=max(m,(bl(G_,x,y)-6-cz)/((d+3)*PH));}}}
 auto cache=[&](const So&p){F dx=p.x-cx,dy=p.y-cy,d=hypotf(dx,dy);int a=int((atan2f(dy,dx)/6.2831853f+1)*AZ)%AZ,b=min(DI-1,max(0,int(d/PH)-3));return d>12&&(p.z+6-cz)/d<HO[a*DI+b];};
 auto seuil=[&](const So&p){if(!cam)return lm;F d=sqrtf((p.x-cx)*(p.x-cx)+(p.y-cy)*(p.y-cy)+(p.z-cz)*(p.z-cz));F w=1;if(vx||vy){F e=hypotf(p.x-cx,p.y-cy)+1e-3f;if(d>4&&((p.x-cx)*vx+(p.y-cy)*vy)/e<(d<45?.30f:.74f))w=11;else if(d>25){F gx=bl(NX,p.x,p.y),gy=bl(NY,p.x,p.y);if((gx*(p.x-cx)+gy*(p.y-cy)-(p.z-cz))/d/sqrtf(1+gx*gx+gy*gy)<-.25f||cache(p))w=9;}}return max(lm,d*k*w);};
 // coupe des arêtes trop longues ; le milieu est partagé par les deux triangles, donc aucune fente
 auto couper=[&](auto trop){size_t cap=1024;while(cap<T.size()*3)cap*=2;vector<uint64_t> K(cap,~0ull);vector<int> I(cap);size_t nv0=V.size();vector<uint8_t> fl(T.size());
  #pragma omp parallel for
  for(size_t i=0;i<T.size();i++){auto&t=T[i];fl[i]=trop(t[0],t[1])|trop(t[1],t[2])<<1|trop(t[2],t[0])<<2;}
  auto mi=[&](int a,int b,bool c)->int{if(!c)return -1;const So p=V[a],q=V[b];So m{(p.x+q.x)/2,(p.y+q.y)/2,(p.z+q.z)/2};uint64_t key=a<b?(uint64_t)a<<32|b:(uint64_t)b<<32|a;size_t q_=(key*0x9E3779B97F4A7C15ull>>20)&(cap-1);while(K[q_]!=~0ull&&K[q_]!=key)q_=(q_+1)&(cap-1);if(K[q_]!=key){K[q_]=key;I[q_]=V.size();V.push_back(m);}return I[q_];};
  vector<array<int,3>> R;R.reserve(T.size()*2);for(size_t i=0;i<T.size();i++){auto&t=T[i];if(!fl[i]){R.push_back(t);continue;}int a=t[0],b=t[1],d=t[2],e=mi(a,b,fl[i]&1),g=mi(b,d,fl[i]&2),h=mi(d,a,fl[i]&4),c=(e>=0)+(g>=0)+(h>=0);if(c==3){R.push_back({a,e,h});R.push_back({e,b,g});R.push_back({h,g,d});R.push_back({e,g,h});continue;}
   while(c==1?e<0:h>=0){int q=a;a=b;b=d;d=q;q=e;e=g;g=h;h=q;} // un seul : arête ab ; deux : ab et bd
   if(c==1){R.push_back({a,e,d});R.push_back({e,b,d});}else{R.push_back({e,b,g});R.push_back({a,e,g});R.push_back({a,g,d});}}
  T.swap(R);return V.size()!=nv0;};
 for(int it=0;it<9;it++)if(!couper([&](int a,int b){const So p=V[a],q=V[b];F l=sqrtf((p.x-q.x)*(p.x-q.x)+(p.y-q.y)*(p.y-q.y)+(p.z-q.z)*(p.z-q.z));return l>seuil({(p.x+q.x)/2,(p.y+q.y)/2,(p.z+q.z)/2})*1.35f;}))break;
 pans(); // déplacement, puis recoupe des arêtes étirées par un ressaut : les bords des blocs restent nets
const int NA=14;VF A;vector<So> W;size_t fait=0;
 for(int it=0;it<3;it++){size_t nv=V.size();A.resize(nv*NA);W.resize(nv);
 #pragma omp parallel for schedule(dynamic,20000)
 for(long i=fait;i<(long)nv;i++){const So p=V[i];F gx=bl(NX,p.x,p.y),gy=bl(NY,p.x,p.y),g=hypotf(gx,gy),l=1/sqrtf(1+g*g),nx=-gx*l,ny=-gy*l,nz=l;F s=bl(S_,p.x,p.y);const F hp=ORD?pied(p.x,p.y,p.z,s):0,d=prof(p.x,p.y,p.z);F br=1-sm(0,4,dfaille);int q=idx(d);int u=q<0?0:unite[min(q,(int)unite.size()-1)];F fo=dur(d);int uf=0;F df=filon(p.x,p.y,p.z,uf);if(df<0){u=uf;fo=RO[u].f0;}const Roche&ro=RO[u];const bool ga=(u==GRAB||u==RHYO)||alpin()||(PT&&massive(u));const F gb=alpin()?1.25f:ro.bloc;const int pn=panDe(p.x,p.y);const F ca_=cosf(PA[pn].a),sa_=sinf(PA[pn].a),uu=-p.x*sa_+p.y*ca_;
  F gu=cl((p.x-gx0)/16,0,ng-1.01f),gv=cl((p.y-gy0)/16,0,ng-1.01f);int gi=gu,gj=gv;gu-=gi;gv-=gj;const F*gl=&GL[gj*(size_t)ng+gi];F glace=(gl[0]*(1-gu)+gl[1]*gu)*(1-gv)+(gl[ng]*(1-gu)+gl[ng+1]*gu)*gv;F poli=sm(-15,25,glace-p.z+25*fb(p.x/90,p.y/90,SD+600,3))*(ro.dure?.85f:0)*(1-br),taf=0,eau=sm(2.6f,3.9f,bl(Q_,p.x,p.y))*sm(.5f,1.1f,g);
  F gh=hypotf(nx,ny)+1e-5f;
  F raide=((u==GRAB||u==RHYO)||(alpin()&&df<0)?1:sm(.45f,.75f,g))*(1-sm(.08f,.35f,s)*sm(1.2f,.92f,g)),R=0,fis=1;
  if(raide>0){
   if(ro.dure){F sus=-2.2f*br-(ORD?0:4.f)*niche(uu,p.z,44,1.25f,.28f,SD+560)-(ORD?0:1.6f)*niche(uu,p.z,17,1.25f,.28f,SD+570); // zone broyée en retrait, puis niches d'écroulement
    if(df<0)sus+=uf==MICR?.9f:-1.3f; // filon tendre en couloir, filon dur en arête
    F se=seuil(p);Rel e;
    if(massive(u)){const Roche&rr=SITE==1?RO[RHYO]:ro;const F pl=1-sm(.35f,.75f,g),ni=sm(.8f,1.4f,g),us=ga?.25f:1,du_=ga?1.45f:1,tr=ga?1.9f:1;auto casse=[&](F uu,F vv){Rel e;F li=prf(p.x,p.y,p.z)-2.2f*br-ni*(4.f*niche(uu,p.z,44,1.25f,.28f,SD+560)+1.6f*niche(uu,p.z,17,1.25f,.28f,SD+570))+(uf==MICR?.8f:uf==BASA?-1.3f:0)*sm(1.1f,-.9f,df)+5.f*nz3(p.x/52,p.y/52,p.z/70,SD+531,2),wu=(ga?.15f:.5f)*nz3(p.x/12,p.y/12,p.z/12,SD+533,2),U=uu+wu+.22f*vv,V=vv+wu-.12f*uu,rug=rr.am*(1-.6f*us*poli),zo=sm(-.25f,.25f,nz3(p.x/40,p.y/40,p.z/40,SD+530,3)),fin=ga?.75f+.35f*zo:(1-.75f*rr.arr)*(.35f+.65f*zo),j1,j2,j3,j4=9;
     const F al=ga?2.9f:1.7f,pe=ga?.12f:.3f;F r1=facette(U,V,23*gb,SD+700,j1,al),r2=facette(U-pe*V,V,8.5f*gb,SD+710,j2,al),rh=SITE==1,r3=facette(U+(rh>0?.08f:.4f)*V,V,3.1f*rr.bloc,SD+720,j3,rh>0?.62f:1.7f),r4=se<.7f?facette(U-(rh>0?.05f:.2f)*V,V,1.15f*rr.bloc,SD+730,j4,rh>0?.6f:1.7f):0;
     const F hc=rh>0?sm(1.3f,2.4f,g):0,li_=1-.62f*hc;e.r=li*(1-.9f*pl)+rug*(6.5f*(1-.65f*pl)*(1-.45f*hc)*r1+3.f*(.5f+.5f*zo)*r2*du_*li_+1.15f*tr*fin*r3*li_+.50f*tr*fin*r4*li_);if(ga&&se<.30f){F j5,j6=9,c5=facette(U+.5f*V,V+.3f*U,.40f,SD+740,j5,rh>0?.65f:1.4f),c6=se<.12f?facette(U-.6f*V,V+.2f*U,.15f,SD+750,j6,1.3f):0;e.r+=(.20f*c5+.07f*c6)*(.35f+.65f*fin);j4=min(j4,j5);}if(rh>0){F k=fabsf(fb(U/11,V/85,SD+760,3)),k2=fabsf(fb(U/3.6f+7,V/34,SD+761,2)),h=sm(1.6f,2.8f,g);e.r+=h*(1.6f*min(k,.45f)-2.6f*(1-sm(0,.09f,k))-.7f*(1-sm(0,.08f,k2)));
      // cannelures : piliers arrondis presque continus de haut en bas, séparés par des rainures étroites
      auto pil=[&](F l,F lon,int s){F q=U/l+.55f*fb(U/(l*2.6f),V/lon,s,2),f=fabsf(q-floorf(q)-.5f)*2;return sqrtf(max(0.f,1-f*f*.98f))-.68f;};e.r+=hc*(1-pl)*(1.9f*pil(6.2f,70,SD+762)+.62f*pil(1.9f,38,SD+764));}if(ga)e.r-=.10f*(1-sm(.0f,.035f,j3))+.05f*(1-sm(0,.02f,j4));F fe=(1-sm(.02f,.5f,j1))+.8f*(1-sm(.02f,.3f,j2))+.45f*fin*(1-sm(.01f,.14f,j3));fe=min(1.f,fe)*(1-us*poli);e.r-=(ga?.75f:.45f)*fe*rr.am+rr.arr*(1-poli)*.6f*expf(-min(j1,j2)/.6f);e.fis=1-.6f*fe;return e;};F w=sm(.36f,.64f,ny*ny/(gh*gh));if(pl<1){if(w<=0)e=casse(p.y,p.z);else if(w>=1)e=casse(p.x+500,p.z);else{Rel a=casse(p.y,p.z),b=casse(p.x+500,p.z);e={mix(a.r,b.r,w),mix(a.fis,b.fis,w)};}}if(pl>0){Rel a=casse(p.x*.8f+p.y*.6f,p.y*.8f-p.x*.6f);a.r*=.55f;e=pl<1?Rel{mix(e.r,a.r,pl),mix(e.fis,a.fis,pl)}:a;}} // repéré sur l'axe le plus parallèle à la paroi, avec un fondu : pas de secteur, pas de déchirure
    
    else e=relief_(p.x,p.y,p.z,d,nx,ny,nz,sus,se<.7f?4:se<2.f?3:2,ro,ORD?0:pn,poli);if(ORD)e.r*=.55f;R=e.r+(1-.7f*poli)*(ga?.45f:1)*(.22f*(SITE==1?1-.6f*sm(1.3f,2.4f,gh):1)*nz3(p.x/4,p.y/4,p.z/4,SD+580,4)+.05f*nz3(p.x/.7f,p.y/.7f,p.z/.7f,SD+585,3));fis=e.fis;
    if((SITE==1||ro.taf>0)&&poli<.8f){F zt=(SITE==1?RO[RHYO].taf:ro.taf)*sm(SITE==1?.02f:-.05f,SITE==1?.22f:.3f,nz3(p.x/26,p.y/26,p.z/16,SD+610,3))*sm(1.0f,1.6f,g)*(1-poli);if(zt>0){F a=niche(uu,p.z,3.1f,.8f,.6f,SD+620),b=niche(uu+.7f,p.z,.62f,.8f,.7f,SD+630);taf=zt*max(a,.6f*b);R-=zt*(1.15f*a+.16f*b*(1+a));}} // tafoni : parois abritées du poli, jamais sur les pentes douces
    if(ORD||VOL)R+=(VOL?.7f:1)*mix(.25f,1,sm(.35f,.85f,fabsf(prof(p.x,p.y,p.z+.6f)-d)/.6f))*lits(p.x,p.y,p.z,d,se);if(ro.lap>0){F zl=(ORD?.4f:1)*ro.lap*sm(-.1f,.25f,nz3(p.x/19,p.y/19,p.z/30,SD+640,3))*sm(4.5f,2.2f,g);F k=uu+.10f*nz3(p.x/1.7f,p.y/1.7f,p.z/3.5f,SD+645,2),x1=k/.46f,x2=k/1.35f;R-=zl*(.075f*(1-fabsf(2*(x1-floorf(x1))-1))+.17f*powf(1-fabsf(2*(x2-floorf(x2))-1),2));} // rigoles dans le sens de la pente, crêtes vives
    if(ro.feu>0){F x1=d/.42f+.3f*fb(p.x/3,p.y/3,SD+650,2),x2=d/.13f;R+=ro.feu*(1-poli)*(.13f*(x1-floorf(x1)-.5f)+.03f*(x2-floorf(x2)-.5f));} // feuillets en marches
    R-=eau*.35f;R*=raide;taf*=raide;fis=mix(1,fis,raide);}
   else {F x1=uu/3.4f+.7f*nz3(p.x/9,p.y/9,p.z/20,SD+655,3);R=raide*(.8f*nz3(p.x/5,p.y/5,p.z/5,SD+572,5)+.5f*fb(d*1.9f,p.x*.05f,SD+591,3)-1.2f*br-.55f*fabsf(sinf(x1*3.14159f)));}} // marne : ravines
  else if(s<.3f)R=(.25f-.15f*poli)*nz3(p.x/3,p.y/3,p.z/3,SD+592,3);
  if(ORD&&ro.lap>.9f&&s<.12f){F so,zk=(1-sm(.75f,1.2f,g))*(1-sm(.02f,.12f,s));if(zk>0){R-=zk*lapiaz(p.x,p.y,p.z,d,uu,g,so);fis=min(fis,1-zk*so);poli=max(poli,.75f*zk);}}
  {F li=.30f+.85f*bl(EB,p.x,p.y)*(ORD?sqrtf(1+g*g):1)+.6f*hp;if(u!=MARN)R=li*tanhf(R/li);}
  // pas de déplacement au bord de la zone : le maillage reste collé au terrain
  if(!cam&&!pose){F w=(plein?1:sm(1.15f,1.45f,g))*sm(0,6,de-max(fabsf(p.x-cx),fabsf(p.y-cy)));R=R*w-.6f*(1-w);}
  W[i]={p.x+nx*R,p.y+ny*R,p.z+nz*R};F*a=&A[i*NA];a[0]=d;a[1]=s;a[2]=fis;a[3]=br;a[4]=s>.12f?SRC[(size_t)min(n-1L,lroundf((p.y-Y0)/DX))*n+min(n-1L,lroundf((p.x-X0)/DX))]:u;a[5]=fo;a[6]=poli;a[7]=taf;a[8]=eau;F prox=max(br,1-sm(0,14,df)),zv=sm(.0f,.35f,nz3(p.x/40,p.y/40,p.z/40,SD+660,2)),dens=cl(.10f+.30f*zv+.6f*prox,0,.95f);
   Ve v1=veine(p.x*.82f+p.y*.42f+p.z*.38f+.35f*nz3(p.x/4,p.y/4,p.z/4,SD+670,3),1.5f,uu,p.z,dens,SD+680),v2=ro.feu>.3f||u==MARN?veine(d+.12f*nz3(p.x/2,p.y/2,p.z/2,SD+675,2),1.1f,uu,p.z,dens,SD+690):veine(-p.x*.35f+p.y*.72f-p.z*.6f+.35f*nz3(p.x/5,p.y/5,p.z/5,SD+676,3),2.6f,uu,p.z,dens*.8f,SD+690);a[9]=v1.d;a[10]=v1.w;a[11]=v2.d;a[12]=v2.w;if(s>.06f)a[10]=a[12]=0;a[13]=df;}
  fait=nv;if(it==2)break;couper([&](int a,int b){auto lo=[&](const So&p,const So&q){return sqrtf((p.x-q.x)*(p.x-q.x)+(p.y-q.y)*(p.y-q.y)+(p.z-q.z)*(p.z-q.z));};F h=seuil(V[a]);return lo(W[a],W[b])>h*2.5f&&lo(V[a],V[b])>h*.24f;});}
 if(pose){for(size_t i=0;i<V.size();i++){BL[i*10]+=W[i].x-V[i].x;BL[i*10+1]+=W[i].y-V[i].y;BL[i*10+2]+=W[i].z-bl(H_,V[i].x,V[i].y);if(hypotf(bl(NX,V[i].x,V[i].y),bl(NY,V[i].x,V[i].y))>1.1f&&BL[i*10+8]<24)BL[i*10+3]=0; // trop raide une fois la crête amincie : pas de bloc
   }f=fopen(nom,"wb");fwrite(BL.data(),4,BL.size(),f);fclose(f);return 0;}
 // triangles retournés par le relief : leurs sommets reviennent vers la moyenne de leurs voisins jusqu'à se redéplier
 {auto nor=[](const So&a,const So&b,const So&c){F ux=b.x-a.x,uy=b.y-a.y,uz=b.z-a.z,vx=c.x-a.x,vy=c.y-a.y,vz=c.z-a.z;return So{uy*vz-uz*vy,uz*vx-ux*vz,ux*vy-uy*vx};};size_t n0=0,n1=0;vector<array<int,3>> Q=T;for(int it=0;it<60;it++){vector<uint8_t> m(V.size());size_t k=0;
   for(auto&t:Q){So a=nor(V[t[0]],V[t[1]],V[t[2]]),b=nor(W[t[0]],W[t[1]],W[t[2]]);F la=sqrtf(a.x*a.x+a.y*a.y+a.z*a.z),lb=sqrtf(b.x*b.x+b.y*b.y+b.z*b.z);if(a.x*b.x+a.y*b.y+a.z*b.z<-.05f*la*lb){k++;for(int i:t)m[i]=1;}}
   if(!it)n0=k;n1=k;if(!k)break;
   if(!it){auto v=m;for(int e=0;e<16;e++){auto w=v;for(auto&t:T)if(w[t[0]]|w[t[1]]|w[t[2]])v[t[0]]=v[t[1]]=v[t[2]]=1;}Q.clear();for(auto&t:T)if(v[t[0]]|v[t[1]]|v[t[2]])Q.push_back(t);} // la suite ne regarde que le voisinage des plis
   for(int e=0;e<it/12;e++){auto m0=m;for(auto&t:Q)if(m0[t[0]]|m0[t[1]]|m0[t[2]])for(int i:t)m[i]=1;}vector<array<F,4>> s(V.size(),{0,0,0,0});for(auto&t:Q)for(int i=0;i<3;i++)if(m[t[i]])for(int j=1;j<3;j++){const So&q=W[t[(i+j)%3]];auto&z=s[t[i]];z[0]+=q.x;z[1]+=q.y;z[2]+=q.z;z[3]++;}
   for(size_t i=0;i<V.size();i++)if(m[i]&&s[i][3]>0){W[i].x=mix(W[i].x,s[i][0]/s[i][3],.7f);W[i].y=mix(W[i].y,s[i][1]/s[i][3],.7f);W[i].z=mix(W[i].z,s[i][2]/s[i][3],.7f);}}
  printf("triangles retournés : %zu, puis %zu\n",n0,n1);}
 V.swap(W);size_t nv=V.size();
 f=fopen(nom,"wb");int m[2]={(int)nv,(int)T.size()};fwrite(m,4,2,f);fwrite(V.data(),12,nv,f);fwrite(T.data(),12,T.size(),f);fwrite(A.data(),4*NA,nv,f);fclose(f);printf("%s : %.2f M sommets, %.2f M triangles\n",nom,nv/1e6,T.size()/1e6);}
