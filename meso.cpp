// ÉTAPE 1 ter : le niveau méso, une plaque à la fois, à 5 km. Entre la planète (45 km) et le massif (32 km de côté).
//   ./meso plaque  -> out/meso_N.bin ; ./meso sans rien : liste des plaques
// Les bords de plaque disent quoi construire : fosse et volcans, chaîne plissée, fossé d'effondrement, dorsale. Puis la pluie, les fleuves et l'érosion.
#include "geo.hpp"
#include <queue>
static const int PW=1440,PH=720,NC=12;static VF PL;static const F RT=6371,PI_=3.14159265f;enum{SOC,CAL,MAR,GRE,FLY,MOL,EVA,HOU,PEL,BAS,AND};
static F lit(int c,F la,F lo){F x=(lo+PI_)/(2*PI_)*PW-.5f,y=cl((PI_/2-la)/PI_*PH-.5f,0,PH-1.001f);int i=floorf(x),j=y;x-=i;y-=j;auto a=[&](int i,int j){return PL[(j*(size_t)PW+((i%PW)+PW)%PW)*NC+c];};return(a(i,j)*(1-x)+a(i+1,j)*x)*(1-y)+(a(i,j+1)*(1-x)+a(i+1,j+1)*x)*y;}
static F pres(int c,F la,F lo){int i=floorf((lo+PI_)/(2*PI_)*PW),j=cl((PI_/2-la)/PI_*PH,0,PH-1);return PL[(j*(size_t)PW+((i%PW)+PW)%PW)*NC+c];}
static void flou(VF&v,int n,int R){if(R<1)return;VF t(v.size());for(int k=0;k<2;k++)for(int ax=0;ax<2;ax++){const int p=ax?n:1,q=ax?1:n;
 #pragma omp parallel for
 for(int j=0;j<n;j++){double s=0;auto at=[&](int i){return v[(size_t)j*q+(size_t)min(n-1,max(0,i))*p];};for(int i=-R;i<=R;i++)s+=at(i);for(int i=0;i<n;i++){t[(size_t)j*q+(size_t)i*p]=s/(2*R+1);s+=at(i+R+1)-at(i-R);}}v.swap(t);}}
struct V3{F x,y,z;};static F dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static F n3(V3 p,F l,int s,int o){F k=RT/l;return .5f*(fb(p.x*k+p.z*k*.37f+50,p.y*k-p.z*k*.61f+50,s,o)+fb(p.y*k+p.z*k*.83f+90,p.z*k+p.x*k*.21f+90,s+7,o));} // bruit porté par la sphère, longueur l en km : le même d'une plaque à l'autre
int main(int ac,char**av){PL.resize(PW*(size_t)PH*NC);{FILE*f=fopen("out/planete.bin","rb");if(!f||fread(PL.data(),4,PL.size(),f)!=PL.size()){puts("out/planete.bin illisible : lancer ./planete");return 1;}fclose(f);}
 // cadre : centré sur les terres de la plaque
 int id=ac>1?atoi(av[1]):-1;V3 c0{0,0,0};auto sph=[](F la,F lo){return V3{cosf(la)*cosf(lo),cosf(la)*sinf(lo),sinf(la)};};
 if(id<0){double t[128]={},s[128]={};for(int j=0;j<PH;j++)for(int i=0;i<PW;i++){const F*r=&PL[(j*(size_t)PW+i)*NC];int p=r[2];F w=cosf(PI_/2-(j+.5f)/PH*PI_);s[p&127]+=w;if(r[0]>0)t[p&127]+=w;}for(int p=0;p<128;p++)if(s[p]>0)printf("plaque %d : %.0f millions de km2, dont %.0f de terres\n",p,s[p]*510/(PW*(double)PH*2/PI_),t[p]*510/(PW*(double)PH*2/PI_));return 0;}
 for(int j=0;j<PH;j++)for(int i=0;i<PW;i++){const F*r=&PL[(j*(size_t)PW+i)*NC];if((int)r[2]!=id||r[0]<0)continue;F la=PI_/2-(j+.5f)/PH*PI_;V3 p=sph(la,(i+.5f)/PW*2*PI_-PI_);c0.x+=p.x*cosf(la);c0.y+=p.y*cosf(la);c0.z+=p.z*cosf(la);}
 F l0=sqrtf(dot(c0,c0));if(l0<1e-3f){puts("cette plaque n'a pas de terres");return 1;}F la0=asinf(c0.z/l0),lo0=atan2f(c0.y,c0.x);vector<F> ds;for(int j=0;j<PH;j+=2)for(int i=0;i<PW;i+=2){const F*r=&PL[(j*(size_t)PW+i)*NC];if((int)r[2]!=id||r[0]<0)continue;F la=PI_/2-(j+.5f)/PH*PI_;if(hs(i,j,3)<cosf(la))ds.push_back(acosf(cl(dot(sph(la,(i+.5f)/PW*2*PI_-PI_),sph(la0,lo0)),-1,1)));}sort(ds.begin(),ds.end());
 const F dx=5;const int n=min(2600,max(1000,int(2*ds[ds.size()*.97f]*RT/dx)+160));const size_t N=n*(size_t)n;printf("plaque %d, centre %.0f %.0f, %d x %d km\n",id,la0*57.3f,lo0*57.3f,int(n*dx),int(n*dx));fflush(stdout);
 VF LA(N),LO(N),Z(N),H(N),PLI(N),ORO(N),CX(N),CY(N),AG(N),EX(N),EY(N);vector<V3> S(N);vector<uint8_t> pl(N),ro(N);
 #pragma omp parallel for
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;F x=(i+.5f-n*.5f)*dx,y=(n*.5f-j-.5f)*dx,r=hypotf(x,y)+1e-3f,c=min(3.1f,r/RT);LA[k]=asinf(cl(cosf(c)*sinf(la0)+y*sinf(c)*cosf(la0)/r,-1,1));LO[k]=remainderf(lo0+atan2f(x*sinf(c),r*cosf(la0)*cosf(c)-y*sinf(la0)*sinf(c)),2*PI_);S[k]=sph(LA[k],LO[k]);}
 // champs de la planète, au contour déformé : les limites ne suivent pas les cases de 45 km
 #pragma omp parallel for
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;V3 p=S[k];F w1=n3(p,190,1100,3),w2=n3(p,190,1120,3),la=cl(LA[k]+w1*.0085f,-1.569f,1.569f),lo=LO[k]+w2*.0085f/max(.05f,cosf(LA[k]));
  Z[k]=lit(0,la,lo);AG[k]=pres(1,la,lo);PLI[k]=lit(4,la,lo);ORO[k]=pres(5,la,lo);pl[k]=pres(2,la,lo);ro[k]=pres(9,cl(la+n3(p,60,1130,4)*.006f,-1.569f,1.569f),lo);
  size_t a=j*(size_t)n+min(n-1,i+1),b=max(0,j-1)*(size_t)n+i;V3 E{-sinf(LO[k]),cosf(LO[k]),0};V3 X{S[a].x-p.x,S[a].y-p.y,S[a].z-p.z},Y{S[b].x-p.x,S[b].y-p.y,S[b].z-p.z};F ex=dot(E,X),ey=dot(E,Y),l=hypotf(ex,ey)+1e-9f;EX[k]=ex/l;EY[k]=ey/l; // direction de l'est sur la carte
  F e=lit(7,la,lo),nn=lit(8,la,lo);CX[k]=e*EX[k]-nn*EY[k];CY[k]=e*EY[k]+nn*EX[k];}
 for(size_t k=0;k<N;k+=n)EX[k+n-1]=EX[k+n-2],EY[k+n-1]=EY[k+n-2];for(int i=0;i<n;i++)EX[i]=EX[i+n],EY[i]=EY[i+n];flou(Z,n,4);flou(CX,n,10);flou(CY,n,10);
 // miettes de plaque laissées par la grille de la planète : rendues à leur voisine
 {vector<uint8_t> vu(N);vector<int> L;for(size_t s0=0;s0<N;s0++){if(vu[s0])continue;const int p=pl[s0];L={(int)s0};vu[s0]=1;int c[256]={};bool bord=false;for(size_t q=0;q<L.size();q++){int k=L[q],i=k%n,j=k/n;if(i<1||j<1||i>n-2||j>n-2){bord=true;continue;}for(int e:{1,-1,n,-n}){int o=k+e;if(pl[o]!=p)c[pl[o]]++;else if(!vu[o]){vu[o]=1;L.push_back(o);}}}if(L.size()<6000&&!(bord&&L.size()>1500)){int q=max_element(c,c+256)-c;if(c[q])for(int k:L)pl[k]=q;}}}
 // limites de plaque : sens du mouvement relatif, nature des deux bords
 struct Bo{int i,j;F nx,ny,conv,cis;int q;bool co,cq;F ap,aq;};vector<Bo> BO;vector<int> src(N,-1);auto vit=[&](size_t k,F&vx,F&vy){F e=pres(10,LA[k],LO[k]),nn=pres(11,LA[k],LO[k]);vx=e*EX[k]-nn*EY[k];vy=e*EY[k]+nn*EX[k];};
 for(int j=14;j<n-14;j++)for(int i=14;i<n-14;i++){size_t k=j*(size_t)n+i;int p=pl[k];if(pl[k+1]==p&&pl[k-1]==p&&pl[k+n]==p&&pl[k-n]==p)continue;F gx=0,gy=0;int cnt[256]={};for(int b=-12;b<=12;b+=3)for(int a=-12;a<=12;a+=3){int o=pl[k+b*n+a];if(o!=p){gx+=a;gy-=b;cnt[o]++;}}F l=hypotf(gx,gy);if(l<1)continue;gx/=l;gy/=l;int q=max_element(cnt,cnt+256)-cnt;auto k2=[&](F d){return k+(size_t)lroundf(-gy*d)*n+lroundf(gx*d);};size_t A=k2(-12),B=k2(12);if(pl[B]==p)continue;F vx,vy,ux,uy;vit(A,vx,vy);vit(B,ux,uy);src[k]=BO.size();BO.push_back({i,j,gx,gy,(vx-ux)*gx+(vy-uy)*gy,-(vx-ux)*gy+(vy-uy)*gx,q,AG[A]<0,AG[B]<0,AG[A],AG[B]});}
 {VF D(N,1e9f);for(size_t k=0;k<N;k++)if(src[k]>=0)D[k]=0;for(int t=0;t<2;t++)for(int s=0;s<2;s++)for(size_t z=0;z<N;z++){size_t k=s?N-1-z:z;int i=k%n,j=k/n;if(i<1||j<1||i>n-2||j>n-2)continue;for(int e:{s?1:-1,s?n:-n,s?n+1:-n-1,s?n-1:-n+1}){int o=src[k+e];if(o<0||pl[k]==BO[o].q)continue;F d=hypotf(i-BO[o].i,j-BO[o].j);if(d<D[k]){D[k]=d;src[k]=o;}}}
  VF&d=D;for(F&v:d)v*=dx;H.swap(D);}
 VF&DB=H;VF CV(N);for(size_t k=0;k<N;k++)CV[k]=src[k]<0?0:BO[src[k]].conv;flou(CV,n,5);
 // coulissage (cis > 0 : la plaque glisse vers (-ny, nx)) et normale au bord, lissée entre mailles de même plaque
 VF CI(N),NX(N),NY(N);for(size_t k=0;k<N;k++)if(src[k]>=0){const Bo&b=BO[src[k]];CI[k]=b.cis;NX[k]=b.nx;NY[k]=b.ny;}flou(CI,n,8);
 {VF a=NX,b=NY;flou(a,n,14);flou(b,n,14);for(size_t k=0;k<N;k++){F l=hypotf(a[k],b[k]);if(l>.5f&&a[k]*NX[k]+b[k]*NY[k]>.3f*l){NX[k]=a[k]/l;NY[k]=b[k]/l;}}}
 // cratons : cœurs de continent jamais replissés, loin des bords, rabotés depuis des centaines de millions d'années
 VF CRA(N);for(size_t k=0;k<N;k++)CRA[k]=AG[k]<0&&PLI[k]<1.6f&&(ORO[k]<0||ORO[k]>140)?sm(180,480,DB[k]):0;flou(CRA,n,16);for(size_t k=0;k<N;k++)CRA[k]=AG[k]<0?sm(.45f,.80f,CRA[k]):0;
 // --- charpente : amplitude et direction des plis, puis chaque forme à sa place
 VF AM(N),AX(N),AY(N),VO(N),RI(N),h(N);
 #pragma omp parallel for
 for(size_t k=0;k<N;k++){const Bo*b=src[k]<0?nullptr:&BO[src[k]];F d=DB[k],cv=CV[k],jeune=ORO[k]>=0?expf(-ORO[k]/110):0;bool co=AG[k]<0;F se=sm(1.f,4.f,cv);AX[k]=CX[k];AY[k]=CY[k];F act=0;
  if(b&&d<700){F w=se*sm(650,250,d);// serrage : à mi-chemin entre la normale au bord et le mouvement ; 45° quand la faille ne fait que coulisser, d'où des plis en biais
   F v=hypotf(cv,CI[k])+1e-3f,bx=NX[k]*(v+max(0.f,cv))-NY[k]*CI[k],by=NY[k]*(v+max(0.f,cv))+NX[k]*CI[k],bl=hypotf(bx,by)+1e-3f;const F cz=co?sm(1.f,3.5f,fabsf(CI[k]))*sm(420,120,d):0;w=max(w,cz);AX[k]=mix(AX[k],bx/bl,w);AY[k]=mix(AY[k],by/bl,w);act=.62f*cz;bool dessus=co?(!b->cq):(!b->cq&&AG[k]<b->aq);
   if(co&&b->cq)act=max(act,se*sm(520,140,d));else if(dessus&&co)act=max(act,se*sm(420,160,d)*sm(10,80,d));
   if(dessus)VO[k]=se*expf(-powf((d-190)/48,2))*(co?1:.75f); // arc : à la verticale de la plaque qui plonge
   if(co)RI[k]=sm(-.6f,-2.5f,cv)*sm(260,30,d);}
  F z=max(0.f,Z[k]);AM[k]=co?((18+30*sm(80,500,z))+.38f*z)*(.24f+.76f*max(max(jeune,act),.32f*sm(.5f,8,PLI[k])))+260*act:0;AM[k]*=1-.80f*CRA[k];if(!co&&b&&cv<-.3f&&d<2600){AX[k]=NX[k];AY[k]=NY[k];}}
 // plis : un grain de 20 km étiré en travers du serrage donne des crêtes parallèles, jamais des coordonnées qui se brouillent
 VF G1(N),G2(N),R1(N),R2(N);
 #pragma omp parallel for
 for(size_t k=0;k<N;k++){G1[k]=n3(S[k],46,1200,3);G2[k]=n3(S[k],21,1210,2);}
 #pragma omp parallel for schedule(dynamic,8)
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;if(AM[k]<20){R1[k]=G1[k];R2[k]=G2[k];continue;}F a=G1[k],b=G2[k];int m=1;for(int s=-1;s<=1;s+=2){F x=i,y=j,px=0,py=0;for(int t=0;t<22;t++){size_t q=(size_t)y*n+(size_t)x;F l=hypotf(AX[q],AY[q]);if(l<.15f)break;F ux=-AY[q]/l*s,uy=-AX[q]/l*s;if(t&&ux*px+uy*py<0){ux=-ux;uy=-uy;}px=ux;py=uy;x+=ux;y+=uy;if(x<0||y<0||x>n-1||y>n-1)break;size_t w=(size_t)y*n+(size_t)x;a+=G1[w];b+=G2[w];m++;}}R1[k]=a/powf(m,.62f);R2[k]=b/powf(m,.62f);}
 // cassures océaniques : la dorsale est découpée en tronçons décalés ; leurs cicatrices filent dans le sens de l'écartement
 VF FZ(N);
 #pragma omp parallel for schedule(dynamic,8)
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;if(AG[k]<0||CV[k]>-.3f||DB[k]>2600)continue;F a=G1[k];int m=1;for(int s=-1;s<=1;s+=2){F x=i,y=j;for(int t=0;t<60;t++){size_t q=(size_t)y*n+(size_t)x;F l=hypotf(NX[q],NY[q]);if(l<.3f)break;F e=NX[q]*NX[k]+NY[q]*NY[k]<0?-1:1;x+=s*e*NX[q]/l;y-=s*e*NY[q]/l;if(x<0||y<0||x>n-1||y>n-1)break;a+=G1[(size_t)y*n+(size_t)x];m++;}}FZ[k]=a/powf(m,.62f);}
 // DÉPLACEMENTS : de part et d'autre d'une faille qui coulisse, le pays a glissé. Plis, roches et relief sont décalés, et entraînés près de la faille.
 {VF dxx(N),dyy(N);for(size_t k=0;k<N;k++){const F c=CI[k];if(DB[k]>900||fabsf(c)<.4f)continue;F g=cl(c*42,-260,260)*.5f*expf(-DB[k]/150)/dx;dxx[k]=-NY[k]*g;dyy[k]=NX[k]*g;} // en mailles, sur 8 millions d'années environ
  flou(dxx,n,2);flou(dyy,n,2);auto dep=[&](VF&v){const VF o=v;
   #pragma omp parallel for
   for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;if(dxx[k]==0&&dyy[k]==0)continue;F x=cl(i-dxx[k],0,n-1.01f),y=cl(j+dyy[k],0,n-1.01f);int a=x,b=y;x-=a;y-=b;const F*q=&o[b*(size_t)n+a];v[k]=(q[0]*(1-x)+q[1]*x)*(1-y)+(q[n]*(1-x)+q[n+1]*x)*y;}};
  dep(R1);dep(R2);const VF z0=Z;dep(Z);for(size_t k=0;k<N;k++)if((AG[k]<0)!=(Z[k]>-1200))Z[k]=z0[k];
  const vector<uint8_t> r0=ro;for(size_t k=0;k<N;k++){int i=k%n,j=k/n,a=cl(lroundf(i-dxx[k]),0,n-1),b=cl(lroundf(j+dyy[k]),0,n-1);size_t q=b*(size_t)n+a;if(AG[q]<0&&AG[k]<0)ro[k]=r0[q];}}
 // charge des chaînes : la plaque plie devant elles, d'où les bassins d'avant-pays
 VF LO1(N);for(size_t k=0;k<N;k++)LO1[k]=max(0.f,Z[k]-900)*(AG[k]<0);VF LO2=LO1;flou(LO1,n,34);
 #pragma omp parallel for schedule(dynamic,8)
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;const V3 p=S[k];const Bo*b=src[k]<0?nullptr:&BO[src[k]];F d=DB[k],cv=CV[k],z=Z[k];
  if(AG[k]<0){
   if(CRA[k]>0){F v=mix(z,260+.28f*z+170*n3(p,900,1400,3),.75f*CRA[k]);z=z>40?max(40.f,v):z; // vieille surface d'aplanissement, à peine gondolée
    F cv_=n3(p,150,1410,4),ov=fabsf(n3(p,95,1411,3)+.35f*R1[k]);if((ro[k]==SOC||ro[k]==GRE)&&CRA[k]>.35f&&ov<.055f+.05f*cv_)ro[k]=11;if(ro[k]==11)z+=70*CRA[k]; // ceintures de roches vertes, en arcs entre des dômes de gneiss
    const F L=260;int I=floorf(i/L),J=floorf(j/L);for(int b_=-1;b_<2;b_++)for(int a=-1;a<2;a++)if(hs(I+a,J+b_,1420)<.40f){F R=mix(18,75,powf(hs(I+a,J+b_,1421),2.2f)),q=hypotf(i-(I+a+hs(I+a,J+b_,1422))*L,j-(J+b_+hs(I+a,J+b_,1423))*L)*dx/R;if(q<1.7f)z+=CRA[k]*(170*expf(-powf((q-1)/.16f,2))-210*sm(1,.55f,q)+120*expf(-powf(q/.16f,2)));}} // cratères d'impact : seuls ces pays les gardent
   F q=.5f+.9f*sm(-.25f,.3f,n3(p,420,1221,3)),po=n3(p,170,1222,3);z+=AM[k]*(q*(2.3f*R1[k]+.9f*po)+(1.75f-q)*1.15f*R2[k])+(9+45*sm(60,700,fabsf(z))+.04f*fabsf(z))*n3(p,130,1220,6);z=z>0?z+14*sm(0,60,z):z;z-=.40f*max(0.f,LO1[k]-LO2[k])*sm(-200,100,Z[k]);
   if(RI[k]>0){F t=d+26*n3(p,90,1230,4);z+=RI[k]*(750*expf(-powf((t-75)/38,2))-(1150+.45f*max(0.f,z))*sm(48,30,t)+230*sinf(t/7.5f)*sm(150,60,t));} // épaules soulevées, fossé, blocs basculés
  }else{F a=AG[k];z+=(130+1.1f*min(140.f,a))*.7f*R2[k]*1.6f+90*n3(p,60,1240,5)*(1+a/90);z+=190*n3({p.x+a*.0011f,p.y,p.z},12,1245,2)*sm(120,10,a); z+=340*FZ[k]*sm(2600,1500,d)-900*max(0.f,fabsf(FZ[k])-.95f)*sm(2600,1500,d); // collines abyssales, cassures
   F m=n3(p,85,1250,2);z+=2300*powf(max(0.f,m-.47f)/.3f,1.3f);}
  if(b&&AG[k]<0){const F c=sm(.8f,4.f,fabsf(CI[k]));if(c>0){const F al=n3(p,120,1430,3); // faille coulissante : couloir broyé, bassins en losange, et deux failles sœurs
     z-=c*(420+520*max(0.f,al)*3)*expf(-powf(d/9,2));z+=c*300*max(0.f,-al)*3*expf(-powf((d-16)/9,2));for(F e:{38.f,82.f}){F t=d+14*n3(p,260,1431+(int)e,2)-e;z-=c*260*expf(-powf(t/5.5f,2))*sm(-.12f,.15f,n3(p,300,1440+(int)e,2));}}}
  if(b){F s=sm(1.f,4.f,cv);if(s>0&&!(b->co&&b->cq)){z-=s*2900*expf(-powf(d/38,2))*(AG[k]<0?.55f:1);}}
  // volcans : un tous les 60 km environ sur l'arc, isolés sur les points chauds
  F vo=max(VO[k],AG[k]<0&&ro[k]==BAS?.55f:0.f);if(vo>.05f){const F L=11;int I=floorf(i/L),J=floorf(j/L);for(int v=-1;v<2;v++)for(int u=-1;u<2;u++){if(hs(I+u,J+v,1260)>.62f*vo+.12f)continue;F r=hypotf(i-(I+u+.15f+.7f*hs(I+u,J+v,1261))*L,j-(J+v+.15f+.7f*hs(I+u,J+v,1262))*L)*dx,hv=mix(700,3100,powf(hs(I+u,J+v,1263),1.6f)),R=mix(13,27,hs(I+u,J+v,1264));z+=vo*hv*expf(-r/R*1.5f)*(r<60);if(r<R*.8f)ro[k]=AND;}if(VO[k]>.3f)z+=450*VO[k]*(1+n3(p,70,1265,4));}
  if(z>4600)z=4600+3400*tanhf((z-4600)/5200); // au-delà, la croûte s'étale sous son poids
  h[k]=z;}
 // --- climat : vents par ceintures, humidité prise à l'océan, pluie sur les versants au vent, désert derrière
 const int f=4,m=n/f;VF hc(m*m),ra(m*m),mo(m*m,.5f),wx(m*m),wy(m*m),tp(m*m),bd(m*m);
 for(int j=0;j<m;j++)for(int i=0;i<m;i++){size_t k=(j*f+f/2)*(size_t)n+i*f+f/2;F a=0;for(int v=0;v<f;v++)for(int u=0;u<f;u++)a+=max(0.f,h[(j*f+v)*(size_t)n+i*f+u]);int c=j*m+i;hc[c]=a/(f*f);F la=fabsf(LA[k])*57.3f,sg=LA[k]<0?-1:1,ve=la<30?-1:la<62?1:-.7f,vn_=(la<30?-.45f:la<62?.35f:-.3f)*sg;wx[c]=ve*EX[k]-vn_*EY[k];wy[c]=ve*EY[k]+vn_*EX[k];tp[c]=cl(27-50*powf(fabsf(sinf(LA[k])),3)-.0062f*hc[c],-45,28);bd[c]=.16f+1.1f*expf(-powf(la/13,2))+.75f*expf(-powf((la-50)/14,2));}
 {VF t(m*m);for(int it=0;it<260;it++){
  #pragma omp parallel for
  for(int j=1;j<m-1;j++)for(int i=1;i<m-1;i++){int c=j*m+i;F x=cl(i-wx[c],0,m-1.01f),y=cl(j+wy[c],0,m-1.01f);int a=x,b=y;x-=a;y-=b;const F*q=&mo[b*m+a];F M=(q[0]*(1-x)+q[1]*x)*(1-y)+(q[m]*(1-x)+q[m+1]*x)*y,sat=expf(.045f*(tp[c]-20));if(hc[c]<1)M+=(sat-M)*.10f;F mont=max(0.f,(hc[c+1]-hc[c-1])*.5f*wx[c]-(hc[c+m]-hc[c-m])*.5f*wy[c]);F P=min(M*.6f,M*(.020f*bd[c]+.00050f*mont)+max(0.f,M-sat)*.5f);t[c]=M-P;ra[c]=P;}
  t.swap(mo);}flou(ra,m,2);for(F&v:ra)v=cl(v*105,.02f,7);} // m par an
 auto plu=[&](int i,int j){F x=cl((i+.5f)/f-.5f,0,m-1.01f),y=cl((j+.5f)/f-.5f,0,m-1.01f);int a=x,b=y;x-=a;y-=b;const F*q=&ra[b*m+a];return(q[0]*(1-x)+q[1]*x)*(1-y)+(q[m]*(1-x)+q[m+1]*x)*y;};VF PU(N);
 #pragma omp parallel for
 for(int j=0;j<n;j++)for(int i=0;i<n;i++)PU[j*(size_t)n+i]=plu(i,j);
 // --- fleuves et érosion : 5 millions d'années ; la chaîne remonte à mesure qu'on l'allège
 {vector<uint8_t> vu(N);vector<int> L;for(int c=0;c<2;c++)for(size_t s0=0;s0<N;s0++){auto ok=[&](size_t k){return (h[k]>0)==!c&&fabsf(h[k])<220&&AG[k]<0;};if(vu[s0]||!ok(s0))continue;L={(int)s0};vu[s0]=1;bool gros=false;for(size_t q=0;q<L.size();q++){int k=L[q],i=k%n,j=k/n;if(i<1||j<1||i>n-2||j>n-2){gros=true;continue;}for(int e:{1,-1,n,-n}){int o=k+e;if((h[o]>0)==!c&&!ok(o))gros=true;if(!vu[o]&&ok(o)){vu[o]=1;L.push_back(o);}}}if(!gros&&L.size()<(c?260:90))for(int k:L)h[k]=c?6:-14;}} // miettes d'îles et de lagunes : une plaine basse est lisse
 const VF h1=h;VF fi(N),Q(N);vector<int> rec(N),ord;const int DX_[8]={1,1,0,-1,-1,-1,0,1},DY_[8]={0,1,1,1,0,-1,-1,-1};const F KR[12]={.55f,.75f,1.9f,1.f,1.6f,1.5f,2.2f,1.5f,1.6f,.8f,.9f,.45f};
 auto coule=[&](int tour){ord.clear();vector<uint8_t> vu(N);priority_queue<pair<F,int>,vector<pair<F,int>>,greater<>> T;for(size_t k=0;k<N;k++){int i=k%n,j=k/n;if(h[k]<=0||i<1||j<1||i>n-2||j>n-2){vu[k]=1;fi[k]=h[k];rec[k]=k;bool bord=false;if(i>0&&j>0&&i<n-1&&j<n-1)for(int e=0;e<8;e++)bord|=h[k+DX_[e]+DY_[e]*n]>0;if(bord)T.push({max(h[k],0.f),(int)k});}}
  while(!T.empty()){auto[z,k]=T.top();T.pop();if(rec[k]!=k)ord.push_back(k);int i=k%n,j=k/n;if(i<1||j<1||i>n-2||j>n-2)continue;for(int e=0;e<8;e++){int o=k+DX_[e]+DY_[e]*n;if(vu[o])continue;vu[o]=1;rec[o]=k;fi[o]=max(h[o],z+.02f);T.push({fi[o],o});}}
  #pragma omp parallel for
  for(size_t z=0;z<ord.size();z++){int k=ord[z];F b=0;int r=rec[k];for(int e=0;e<8;e++){int o=k+DX_[e]+DY_[e]*n;F s=(fi[k]-max(0.f,fi[o]))/(e&1?1.414f:1)*(.72f+.56f*hs(k,e,tour));if(s>b&&fi[o]<fi[k]){b=s;r=o;}}rec[k]=r;}
  for(size_t k=0;k<N;k++)Q[k]=0;for(size_t z=ord.size();z--;){int k=ord[z];Q[k]+=PU[k]*dx*dx*1e6f;if(rec[k]!=k)Q[rec[k]]+=Q[k];}};
 const int TT=26;for(int t=0;t<TT;t++){coule(t);for(int k:ord){int r=rec[k];F L=dx*1e3f*((abs(k-r)==1||abs(k-r)==n)?1:1.414f),E=4.5e-6f*KR[ro[k]]*2e5f*sqrtf(Q[k])/L,hr=max(0.f,h[r]);if(fi[k]>h[k])h[k]=mix(h[k],fi[k],.55f);h[k]=(h[k]+E*hr)/(1+E);h[k]=min(max(h[k],hr+.05f),hr+.15f*L);}
  {const VF o=h;
   #pragma omp parallel for
   for(int j=1;j<n-1;j++)for(int i=1;i<n-1;i++){size_t k=j*(size_t)n+i;if(o[k]>0)h[k]+=.24f*(.25f*(max(0.f,o[k-1])+max(0.f,o[k+1])+max(0.f,o[k-n])+max(0.f,o[k+n]))-o[k]);}} // versants : sans ce fluage, un ravin toutes les deux mailles
  if(t<TT-3){VF e(N);for(size_t k=0;k<N;k++)e[k]=h1[k]>0?max(0.f,h1[k]-h[k]):0;flou(e,n,7);for(size_t k=0;k<N;k++)if(h1[k]>150)h[k]=min(h[k]+.80f*e[k]*sm(150,700,h1[k]),max(h1[k],0.f)*1.18f+250);}}
 // deltas : les grands fleuves bâtissent des éventails sur la mer peu profonde
 coule(999);{VF a=h;for(int k:ord){int r=rec[k];if(h[r]>0||Q[k]<2.5e11f||h[r]<-900)continue;int R=min(26.f,3.2f*powf(Q[k]/2.5e11f,.36f)+2);int i0=r%n,j0=r/n;for(int v=-R;v<=R;v++)for(int u=-R;u<=R;u++){int i=i0+u,j=j0+v;if(i<1||j<1||i>n-2||j>n-2)continue;size_t c=j*(size_t)n+i;F d=hypotf(u,v)/R*(1+.7f*n3(S[c],34,1300,4));if(d<1&&h[c]<=0&&h[c]>-1200)a[c]=max(a[c],mix(9,-40,d*d*1.25f));}}h=a;}
 // lacs : fossés d'effondrement et anciens pays de glace ; en climat sec, il n'en reste que du sel
 VF LAC(N,-1e9f);{const VF hs0=h;for(size_t k=0;k<N;k++)if(h[k]>4){F gl=sm(48,60,fabsf(LA[k])*57.3f)*sm(1200,400,h[k]);h[k]-=gl*75*max(0.f,n3(S[k],38,1310,4)-.16f)*4+RI[k]*420*max(0.f,n3(S[k],110,1320,3)+.10f)*sm(45,25,DB[k]);h[k]=max(h[k],2.f);}coule(1000);for(size_t k=0;k<N;k++)if(h[k]>0&&fi[k]-h[k]>7)LAC[k]=fi[k];}
 // glace : calottes des pôles, et glaciers de montagne au-dessus de la limite des neiges
 VF IC(N);for(int s=0;s<2;s++){VF g(6*1440000);FILE*f_=fopen(s?"out/pole_sud.bin":"out/pole_nord.bin","rb");if(!f_||fread(g.data(),4,g.size(),f_)!=g.size()){puts("pôles absents : lancer ./poles");return 1;}fclose(f_);
  #pragma omp parallel for
  for(size_t k=0;k<N;k++){F la=s?-LA[k]:LA[k];if(la<.62f)continue;F t=(PI_/2-la)*RT/10,x=cl(600+t*cosf(LO[k])-.5f,0,1198),y=cl(600+t*sinf(LO[k])-.5f,0,1198);int a=x,b=y;x-=a;y-=b;auto q=[&](int c){const F*p=&g[(c*1200+b)*(size_t)1200+a];return(p[0]*(1-x)+p[1]*x)*(1-y)+(p[1200]*(1-x)+p[1201]*x)*y;};F e=q(2);if(e>60){IC[k]=e;h[k]=max(q(1),q(3)>.5f?20.f:q(1));LAC[k]=-1e9f;}}}
 for(size_t k=0;k<N;k++)if(IC[k]==0&&h[k]>0){F la=fabsf(sinf(LA[k])),nei=(27-50*la*la*la+5)/.0062f-250*PU[k];IC[k]=max(0.f,h[k]+250*n3(S[k],16,1330,3)-nei)*.15f;}
 for(F v:h)if(!isfinite(v)){puts("altitude invalide");return 1;}
 double te=0,am=0;F ma=0;for(size_t k=0;k<N;k++){te+=h[k]>0;ma=max(ma,h[k]);am=max(am,(double)Q[k]);}printf("terres %.1f millions de km2, sommet %.0f m, plus grand fleuve %.0f m3/s, %zu limites\n",te*25/1e6,ma,am*.45/3.156e7,BO.size());
 coule(1001);VF RC(rec.begin(),rec.end());VF P_(N),R_(N);for(size_t k=0;k<N;k++){P_[k]=pl[k];R_[k]=ro[k];}FILE*o=fopen(("out/meso_"+to_string(id)+".bin").c_str(),"wb");F hd[4]={(F)n,dx,la0*57.29578f,lo0*57.29578f};fwrite(hd,4,4,o);for(VF*q:{&h,&LAC,&Q,&PU,&R_,&IC,&P_,&CV,&RC,&AX,&AY,&AM,&CI,&DB,&CRA})fwrite(q->data(),4,N,o);fclose(o);
}
