// ÉTAPE 1 bis : la planète entière à 10 km, d'un seul tenant. Entre les plaques (45 km) et le niveau méso (5 km, une plaque à la fois).
//   ./terre  (après ./planete) -> out/terre.bin : 4320 x 2160 en latitude-longitude, 9 champs, et out/structure.bin pour meso, voir la fin
// Mesures suivies : rugosité H = 0,46 au fond des mers, 0,66 sur les continents, 0,77 sur les marges (Gagnon, Lovejoy, Schertzer 2006) ;
// côte = ligne de niveau de ce relief, de dimension 2/(1+H) (Sasaki 2006) ; plateau continental de 88 km côté calme, 31 km côté fosse (Harris 2014) ;
// sommets bornés par la limite des neiges (Egholm 2009) ; fleuves et soulèvement joués ensemble (Cordonnier 2016, Salles 2023).
#include "geo.hpp"
#include "roches.hpp"
#include "reglages.hpp"
#include <queue>
#include <chrono>
#include <unordered_set>
typedef double D;static const F RT=6371,PI_=3.14159265f;
struct V3{F x,y,z;V3 operator+(V3 b)const{return{x+b.x,y+b.y,z+b.z};}V3 operator-(V3 b)const{return{x-b.x,y-b.y,z-b.z};}V3 operator*(F k)const{return{x*k,y*k,z*k};}};
static F dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}static V3 cr(V3 a,V3 b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}static F len(V3 a){return sqrtf(dot(a,a));}static V3 nrm(V3 a){return a*(1/max(1e-12f,len(a)));}static V3 tang(V3 v,V3 p){return v-p*dot(v,p);}
// --- grille : cube projeté sur la sphère, à plusieurs finesses (K, K/2, K/4...)
const int K=1024,N=6*K*K;
static V3 dirc(int f,D i,D j,int k){D u=tan(((i+.5)/k*2-1)*M_PI/4),v=tan(((j+.5)/k*2-1)*M_PI/4),l=1/sqrt(1+u*u+v*v);F a=l,b=u*l,c=v*l;return f==0?V3{a,b,c}:f==1?V3{-a,b,c}:f==2?V3{b,a,c}:f==3?V3{b,-a,c}:f==4?V3{b,c,a}:V3{b,c,-a};}
static int cell(V3 p,int k=K){F ax=fabsf(p.x),ay=fabsf(p.y),az=fabsf(p.z),u,v,m;int f;if(ax>=ay&&ax>=az){f=p.x>0?0:1;m=ax;u=p.y;v=p.z;}else if(ay>=az){f=p.y>0?2:3;m=ay;u=p.x;v=p.z;}else{f=p.z>0?4:5;m=az;u=p.x;v=p.y;}
 const F q=4/PI_;int i=min(k-1,max(0,int((atanf(u/m)*q+1)*.5f*k))),j=min(k-1,max(0,int((atanf(v/m)*q+1)*.5f*k)));return(f*k+j)*k+i;}
static const int EX[8]={1,1,0,-1,-1,-1,0,1},EY[8]={0,1,1,1,0,-1,-1,-1}; // indices impairs : diagonales
struct Niv{int k,n;vector<int> v;};static vector<Niv> NV;static vector<V3> P;
static void grilles(){for(int k=K;k>=16;k/=2){Niv q{k,6*k*k,{}};q.v.resize(q.n*(size_t)8);
  #pragma omp parallel for
  for(int c=0;c<q.n;c++){int f=c/(k*k),j=c%(k*k)/k,i=c%k;bool in=i>0&&j>0&&i<k-1&&j<k-1;for(int e=0;e<8;e++)q.v[c*(size_t)8+e]=in?c+EX[e]+EY[e]*k:cell(dirc(f,i+EX[e],j+EY[e],k),k);}NV.push_back(move(q));}
 P.resize(N);
 #pragma omp parallel for
 for(int c=0;c<N;c++)P[c]=dirc(c/(K*K),c%K,c%(K*K)/K,K);}
static void lisse(VF&a,const Niv&g,int pas){VF t(a.size());for(int s=0;s<pas;s++){
 #pragma omp parallel for
 for(int c=0;c<g.n;c++){const int*o=&g.v[c*(size_t)8];t[c]=.25f*a[c]+.125f*(a[o[0]]+a[o[2]]+a[o[4]]+a[o[6]])+.0625f*(a[o[1]]+a[o[3]]+a[o[5]]+a[o[7]]);}a.swap(t);}}
static void flou(VF&a,F s){s/=9.8f;int L=0;while(s/(1<<L)>2.6f&&L+1<(int)NV.size())L++;F q=s/(1<<L);vector<VF> py;VF v=a;
 for(int l=0;l<L;l++){const int k=NV[l].k,h=k/2;VF w(6*h*h);
  #pragma omp parallel for
  for(int c=0;c<6*h*h;c++){int f=c/(h*h),j=c%(h*h)/h,i=c%h;size_t o=((size_t)f*k+2*j)*k+2*i;w[c]=.25f*(v[o]+v[o+1]+v[o+k]+v[o+k+1]);}v.swap(w);}
 lisse(v,NV[L],max(1,(int)lroundf(2*q*q)));
 for(int l=L-1;l>=0;l--){const int k=NV[l].k,h=k/2;VF w(6*k*k);
  #pragma omp parallel for
  for(int c=0;c<6*k*k;c++){int f=c/(k*k),j=c%(k*k)/k,i=c%k;w[c]=v[(f*h+j/2)*h+i/2];}v.swap(w);lisse(v,NV[l],2);}a.swap(v);}
static VF moyen(const VF&a,const VF&m,F s){VF u(N),w=m;for(int c=0;c<N;c++)u[c]=a[c]*m[c];flou(u,s);flou(w,s);for(int c=0;c<N;c++)u[c]=w[c]>1e-4f?u[c]/w[c]:a[c];return u;} // moyenne limitée aux mailles m
// --- bruit porté par la sphère, à gradient ; la rugosité H fixe l'amplitude de chaque longueur d'onde
static F gr(int h,F x,F y,F z){h&=15;F u=h<8?x:y,v=h<4?y:h==12||h==14?x:z;return((h&1)?-u:u)+((h&2)?-v:v);}
static int hh(int x,int y,int z,int s){uint32_t h=x*374761393u+y*668265263u+z*2246822519u+s*1274126177u;h=(h^h>>13)*1274126177u;return h^h>>16;}
static F per(V3 p,int s){int a=floorf(p.x),b=floorf(p.y),c=floorf(p.z);F x=p.x-a,y=p.y-b,z=p.z-c,u=x*x*x*(x*(x*6-15)+10),v=y*y*y*(y*(y*6-15)+10),w=z*z*z*(z*(z*6-15)+10);auto g=[&](int i,int j,int k){return gr(hh(a+i,b+j,c+k,s),x-i,y-j,z-k);};
 return mix(mix(mix(g(0,0,0),g(1,0,0),u),mix(g(0,1,0),g(1,1,0),u),v),mix(mix(g(0,0,1),g(1,0,1),u),mix(g(0,1,1),g(1,1,1),u),v),w);}
static F br(V3 p,F l,F H,int o,int s){F k=RT/l,a=1,t=0,q=powf(2,-H);for(int i=0;i<o;i++){t+=a*per(p*k+V3{7.3f*i,3.1f*i,5.7f*i},s+i);k*=2.03f;a*=q;}return t*1.8f;} // l : plus grande longueur d'onde, en km ; écart-type voisin de 0,5
static F alea(int c,int s){return(uint32_t)hh(c,c>>7,s,911)/4294967296.f;}
static F montre(){static auto t=chrono::steady_clock::now();return chrono::duration<F>(chrono::steady_clock::now()-t).count();}
int main(){montre();grilles();const int PW=1440,PH=720,NC=12;VF PL(PW*(size_t)PH*NC);{FILE*f=fopen("out/planete.bin","rb");if(!f||fread(PL.data(),4,PL.size(),f)!=PL.size()){puts("out/planete.bin illisible : lancer ./planete");return 1;}fclose(f);}
 const Niv&G=NV[0];auto vo=[&](int c,int e){return G.v[c*(size_t)8+e];};auto ou=[&](V3 p)->const F*{F la=asinf(cl(p.z,-1,1)),lo=atan2f(p.y,p.x);int x=min(PW-1,int((lo+PI_)/(2*PI_)*PW)),y=min(PH-1,int((PI_/2-la)/PI_*PH));return&PL[(y*(size_t)PW+max(0,x))*NC];};
 // ---- 1. Les champs de la planète, débarrassés de leurs cases de 45 km
 vector<int> JC(N);VF Z0(N),AG(N),TH(N),PI(N),OR(N),co(N);vector<uint8_t> pl(N),ro(N);vector<V3> A(N);
 #pragma omp parallel for
 for(int c=0;c<N;c++){V3 p=P[c],q=nrm(p+V3{br(p,620,.8f,6,1),br(p,620,.8f,6,11),br(p,620,.8f,6,21)}*(62/RT)),e=nrm(V3{-p.y,p.x,1e-9f}),n=cr(p,e);const F*r=ou(q);Z0[c]=r[0];AG[c]=max(0.f,r[1]);co[c]=r[1]<0;pl[c]=r[2];TH[c]=r[3];PI[c]=r[4];OR[c]=r[5];A[c]=e*r[7]+n*r[8];const F*s=ou(nrm(p+V3{br(p,160,.6f,5,31),br(p,160,.6f,5,41),br(p,160,.6f,5,51)}*(38/RT)));ro[c]=s[9];JC[c]=(s-PL.data())/NC;}const auto ro0=ro;
 // vitesse : une rotation par plaque, retrouvée par moindres carrés
 int id[128],np=0;vector<int> nom;for(int&i:id)i=-1;for(int c=0;c<N;c++)if(id[pl[c]]<0){id[pl[c]]=np++;nom.push_back(pl[c]);}vector<array<D,9>> S(np);vector<array<D,3>> B(np);for(auto&s:S)s.fill(0);for(auto&s:B)s.fill(0);
 for(int y=0;y<PH;y+=2)for(int x=0;x<PW;x+=2){const F*r=&PL[(y*(size_t)PW+x)*NC];int q=id[(int)r[2]];if(q<0)continue;F la=PI_/2-(y+.5f)/PH*PI_,lo=(x+.5f)/PW*2*PI_-PI_;V3 p{cosf(la)*cosf(lo),cosf(la)*sinf(lo),sinf(la)},e{-sinf(lo),cosf(lo),0},n=cr(p,e),v=e*r[10]+n*r[11],b=cr(p,v);D w=cosf(la);S[q][0]+=w*(1-p.x*p.x);S[q][1]-=w*p.x*p.y;S[q][2]-=w*p.x*p.z;S[q][4]+=w*(1-p.y*p.y);S[q][5]-=w*p.y*p.z;S[q][8]+=w*(1-p.z*p.z);B[q][0]+=w*b.x;B[q][1]+=w*b.y;B[q][2]+=w*b.z;}
 vector<V3> OM(np);for(int q=0;q<np;q++){auto&m=S[q];m[0]+=1e-6;m[4]+=1e-6;m[8]+=1e-6;auto&b=B[q];D a=m[0],d=m[4],f=m[8],u=m[1],v=m[2],w=m[5],t=a*(d*f-w*w)-u*(u*f-w*v)+v*(u*w-d*v);OM[q]={F((b[0]*(d*f-w*w)-u*(b[1]*f-w*b[2])+v*(b[1]*w-d*b[2]))/t),F((a*(b[1]*f-w*b[2])-b[0]*(u*f-w*v)+v*(u*b[2]-b[1]*v))/t),F((a*(d*b[2]-b[1]*w)-u*(u*b[2]-b[1]*v)+b[0]*(u*w-d*v))/t)};}
 // plaques et continents : contour lissé sur 40 km, puis redécoupé par un bruit fractal
 {VF m(N,-1);vector<uint8_t> w(N);for(int q=0;q<np;q++){VF t(N);for(int c=0;c<N;c++)t[c]=pl[c]==nom[q];flou(t,42);for(int c=0;c<N;c++)if(t[c]>m[c]){m[c]=t[c];w[c]=q;}}pl.swap(w);}
 VF C=co;flou(C,40);{
  #pragma omp parallel for
  for(int c=0;c<N;c++)co[c]=C[c]+.26f*br(P[c],420,.77f,6,61)>.5f;}
 // îlots de croûte trop petits pour compter
 auto taches=[&](auto dans,auto fin){vector<uint8_t> vu(N);vector<int> L;for(int s=0;s<N;s++){if(vu[s]||!dans(s))continue;L.assign(1,s);vu[s]=1;for(size_t q=0;q<L.size();q++)for(int e=0;e<8;e+=2){int o=vo(L[q],e);if(!vu[o]&&dans(o)){vu[o]=1;L.push_back(o);}}fin(L);}};
 {VF t=co;taches([&](int c){return t[c]>.5f;},[&](vector<int>&L){if(L.size()<260)for(int c:L)co[c]=0;});taches([&](int c){return t[c]<.5f;},[&](vector<int>&L){if(L.size()<1500)for(int c:L)co[c]=1;});}
 // miettes de plaque prises dans une autre : elles lui sont soudées
 {vector<uint8_t> vu(N);vector<int> L;for(int s=0;s<N;s++){if(vu[s])continue;L.assign(1,s);vu[s]=1;int au=-1;for(size_t q=0;q<L.size();q++)for(int e=0;e<8;e+=2){int o=vo(L[q],e);if(pl[o]!=pl[s])au=pl[o];else if(!vu[o]){vu[o]=1;L.push_back(o);}}if(L.size()<5000&&au>=0)for(int c:L)pl[c]=au;}}
 VF oc(N);for(int c=0;c<N;c++)oc[c]=1-co[c];
 VF VX;{VF m(N);for(int c=0;c<N;c++)m[c]=ou(P[c])[1]>=0;VF a=moyen(AG,m,70);VF b=moyen(AG,m,28);for(int c=0;c<N;c++)AG[c]=min(180.f,a[c]<25?b[c]:a[c]);for(F&v:m)v=1-v;for(F&v:Z0)v=max(v,-1500.f);Z0=moyen(Z0,m,48);PI=moyen(PI,m,55);VF j(N);VX=j;for(int c=0;c<N;c++)if(m[c]>0&&OR[c]>=0){j[c]=expf(-OR[c]/50);VX[c]=expf(-OR[c]/260);}OR=moyen(j,m,55);VX=moyen(VX,m,55);for(F&v:TH)v=max(v,7.f);m.assign(N,0);for(int c=0;c<N;c++)m[c]=ou(P[c])[1]>=0;TH=moyen(TH,m,20);}
 {VF x(N),y(N),z(N);for(int c=0;c<N;c++){x[c]=A[c].x;y[c]=A[c].y;z[c]=A[c].z;}flou(x,75);flou(y,75);flou(z,75);
  #pragma omp parallel for
  for(int c=0;c<N;c++){V3 a=tang({x[c],y[c],z[c]},P[c]),b=tang({br(P[c],3000,1,2,71),br(P[c],3000,1,2,73),br(P[c],3000,1,2,75)},P[c]);F l=len(a);A[c]=nrm(a*(1/max(l,.05f))*sm(.02f,.15f,l)+nrm(b)*(1-sm(.02f,.15f,l)));}} // sans plissement connu, un vieux grain régional
 printf("champs lissés, %d plaques (%.0f s)\n",np,montre());fflush(stdout);
 // ---- 2. Limites de plaque : fosse, dorsale, coulissage. À chaque maille, la plus proche de chaque sorte.
 struct Bo{int c,q;V3 n;F cv,cs;bool cp,cq;F ap,aq;bool sus;};vector<Bo> BO;VF Ap=AG,Zl=Z0;flou(Ap,160);flou(Zl,110);
 auto limites=[&]{BO.clear();vector<VF> I(np);for(int q=0;q<np;q++){I[q].resize(N);for(int c=0;c<N;c++)I[q][c]=pl[c]==q;flou(I[q],75);}
  for(int c=0;c<N;c++){int p=pl[c],q=-1;for(int e=0;e<8&&q<0;e++)if(pl[vo(c,e)]!=p)q=pl[vo(c,e)];if(q<0)continue;V3 g{0,0,0};for(int e=0;e<8;e++){int o=vo(c,e);g=g+(P[o]-P[c])*((I[q][o]-I[p][o])-(I[q][c]-I[p][c]));}g=tang(g,P[c]);if(len(g)<1e-9f)continue;g=nrm(g);V3 v=cr(OM[p],P[c])-cr(OM[q],P[c]);int a=cell(nrm(P[c]-g*(75/RT))),b=cell(nrm(P[c]+g*(75/RT)));BO.push_back({c,q,g,dot(v,g),dot(v,cr(P[c],g)),co[a]>.5f,co[b]>.5f,Ap[cell(nrm(P[c]-g*(150/RT)))],Ap[cell(nrm(P[c]+g*(150/RT)))],Zl[a]>=Zl[b]});}};limites();
 // arcs : une vieille plaque froide s'enfonce et sa fosse recule ; une plaque courbée comme une balle enfoncée plonge le long d'un cercle (Frank 1968). Derrière s'ouvre une mer jeune.
 {vector<V3> pris;vector<F> rp;int na=0;vector<int> tir(BO.size());for(size_t b=0;b<tir.size();b++)tir[b]=b;sort(tir.begin(),tir.end(),[&](int a,int b){return alea(BO[a].c,21)<alea(BO[b].c,21);});const vector<uint8_t> p0=pl;
  for(int k:tir){const Bo&b=BO[k];if(b.cq||b.cv<1.2f||b.aq<35||(b.cp?b.aq<80:b.ap>=b.aq))continue;const F R=mix(330,900,powf(alea(b.c,22),1.5f)),s=mix(.22f,.42f,alea(b.c,23))*R;const V3 o=nrm(P[b.c]-b.n*((R-s)/RT));bool libre=pl[cell(nrm(P[b.c]-b.n*(R/RT)))]==pl[b.c]&&pl[cell(nrm(P[b.c]-b.n*(1.6f*R/RT)))]==pl[b.c];for(size_t q=0;q<pris.size()&&libre;q++)libre=len(P[b.c]-pris[q])*RT>.80f*(R+rp[q]);if(!libre)continue;
   vector<int> L{b.c},pr;unordered_set<int> vu{b.c};for(size_t q=0;q<L.size();q++)for(int e=0;e<8;e+=2){int w=vo(L[q],e);F d=len(P[w]-o)*RT;if(d>R+60||!vu.insert(w).second)continue;L.push_back(w);if(p0[w]!=p0[b.c]){if(p0[w]!=b.q||co[w]>.5f){libre=false;}else if(d<R)pr.push_back(w);}}if(!libre||pr.size()<40)continue;
   pris.push_back(P[b.c]);rp.push_back(R);na++;for(int w:pr){pl[w]=p0[b.c];AG[w]=2+25*sm(0,.8f*s,fabsf(len(P[w]-o)*RT-(R-.45f*s)));TH[w]=min(TH[w],7.5f);}}
  printf("%d arcs\n",na);limites();}
 auto portee=[&](auto bon,F lim,vector<int>&sr,VF&d){sr.assign(N,-1);d.assign(N,1e9f);priority_queue<pair<F,int>,vector<pair<F,int>>,greater<>> T;for(size_t b=0;b<BO.size();b++)if(bon(BO[b])){d[BO[b].c]=0;sr[BO[b].c]=b;T.push({0,BO[b].c});}
  while(!T.empty()){auto[z,c]=T.top();T.pop();if(z>d[c]+1e-4f)continue;for(int e=0;e<8;e++){int o=vo(c,e);if(pl[o]!=pl[c])continue;F q=len(P[o]-P[BO[sr[c]].c])*RT;if(q<d[o]-.01f&&q<lim){d[o]=q;sr[o]=sr[c];T.push({q,o});}}}};
 vector<int> sF,sD,sC;VF dF,dD,dC;portee([](const Bo&b){return b.cv>.7f;},1500,sF,dF);portee([](const Bo&b){return b.cv<-.5f;},3500,sD,dD);portee([](const Bo&b){return fabsf(b.cs)>1.2f&&fabsf(b.cv)<fabsf(b.cs)*1.5f;},500,sC,dC);
 // distance signée au bord du continent (croûte), positive à l'intérieur
 VF BC(N,1e9f);vector<int> sB(N,-1);{auto&s=sB;priority_queue<pair<F,int>,vector<pair<F,int>>,greater<>> T;for(int c=0;c<N;c++)for(int e=0;e<8;e+=2)if(co[vo(c,e)]!=co[c]){BC[c]=0;s[c]=c;T.push({0,c});break;}
  while(!T.empty()){auto[z,c]=T.top();T.pop();if(z>BC[c]+1e-4f)continue;for(int e=0;e<8;e++){int o=vo(c,e);F q=len(P[o]-P[s[c]])*RT;if(q<BC[o]-.01f&&q<1600){BC[o]=q;s[o]=s[c];T.push({q,o});}}}for(int c=0;c<N;c++){BC[c]=min(BC[c],1600.f);if(co[c]<.5f)BC[c]=-BC[c];}}
 printf("limites : %zu mailles (%.0f s)\n",BO.size(),montre());fflush(stdout);
 // ---- 3. Serrage : direction des plis, jeunesse et force
 VF FO(N),DE(N);vector<uint8_t> des(N);
 #pragma omp parallel for
 for(int c=0;c<N;c++){if(sF[c]>=0){const Bo&b=BO[sF[c]];F se=sm(.7f,4.5f,b.cv);bool dessus=co[c]>.5f?!b.cq||b.sus:(!b.cq&&b.ap<b.aq);des[c]=dessus;F w=se*sm(620,220,dF[c]);FO[c]=se;V3 a=nrm(b.n*(max(b.cv,0.f)+hypotf(b.cv,b.cs))+cr(P[c],b.n)*b.cs);A[c]=nrm(A[c]*((dot(a,A[c])<0?-1:1)*(1-w))+tang(a,P[c])*w);}
  if(sC[c]>=0&&co[c]>.5f)DE[c]=sm(1.2f,4,fabsf(BO[sC[c]].cs))*sm(380,60,dC[c]);}
 // crêtes : un grain étiré en travers du serrage, sur 200 km de part et d'autre
 auto etire=[&](const VF&g,auto dir,F pas,int nb,auto bon){VF r=g;
  #pragma omp parallel for schedule(dynamic,4096)
  for(int c=0;c<N;c++){if(!bon(c))continue;F s=g[c],w=1;for(int k=-1;k<2;k+=2){V3 p=P[c],u=dir(c)*(F)k;for(int t=1;t<=nb;t++){p=nrm(p+u*(pas/RT));int o=cell(p);if(!bon(o))break;V3 v=dir(o);u=nrm(tang(dot(v,u)<0?v*-1:v,p));F q=1-.8f*t/nb;s+=q*g[o];w+=q;}}r[c]=s/powf(w,.60f);}return r;};
 VF G1(N),G2(N);
 #pragma omp parallel for
 for(int c=0;c<N;c++){G1[c]=br(P[c],78,.7f,3,101);G2[c]=br(P[c],38,.7f,2,111);}
 auto axe=[&](int c){return cr(P[c],A[c]);};auto terre=[&](int c){return co[c]>.5f;};VF R1=etire(G1,axe,11,16,terre),R2=etire(G2,axe,10,12,terre);
 VF FZ(N);{VF g(N);
  #pragma omp parallel for
  for(int c=0;c<N;c++)g[c]=br(P[c],420,.5f,4,121);auto dir=[&](int c){return sD[c]<0?A[c]:BO[sD[c]].n;};FZ=etire(g,dir,24,30,[&](int c){return co[c]<.5f&&sD[c]>=0;});for(F&v:FZ)v*=.45f;}
 VF AB(N);{
  #pragma omp parallel for
  for(int c=0;c<N;c++)AB[c]=br(P[c],60,.46f,3,131);AB=etire(AB,[&](int c){return sD[c]<0?A[c]:nrm(cr(P[c],BO[sD[c]].n));},10,8,[&](int c){return co[c]<.5f;});}
 printf("plis et cassures (%.0f s)\n",montre());fflush(stdout);
 // ---- 4. Relief de départ
 // force des chocs, fondue sur 70 km : sans cela la chaîne s'arrête net là où une autre limite devient la plus proche
 VF CS(N),CB(N),AS(N);for(int c=0;c<N;c++)if(sF[c]>=0){const Bo&b=BO[sF[c]];(b.cp&&b.cq?(des[c]?CS:CB):AS)[c]=FO[c]*(b.cq&&!b.cp?0:1);}flou(CS,70);flou(CB,70);flou(AS,70);
 // de même pour les marges : jeunesse de l'océan voisin et activité de la bordure, sinon une falaise droite court là où le bord le plus proche change
 VF JN(N),AC(N);for(int c=0;c<N;c++){if(sB[c]>=0)JN[c]=sm(60,18,Ap[sB[c]]);if(sF[c]>=0)AC[c]=sm(330,150,dF[c])*sm(.7f,2,BO[sF[c]].cv);}flou(JN,110);flou(AC,40);
 // une côte n'est pas partout aussi découpée : montagnes, vieux socles et pays de glace (Norvège, Chili) contre longues côtes basses et droites (Afrique)
 VF DC(N);for(int c=0;c<N;c++)DC[c]=cl(.35f+2*sm(.68f,.84f,fabsf(P[c].z))+.5f*max(OR[c],.7f*VX[c])*sm(.5f,5,PI[c])+.45f*br(P[c],2300,.6f,3,235),.12f,2.2f);
 VF h(N),PM(N);
 #pragma omp parallel for
 for(int c=0;c<N;c++){const V3 p=P[c];const Bo*f=sF[c]<0?nullptr:&BO[sF[c]];const F d=dF[c],se=FO[c];F z;
  if(co[c]<.5f){ // FOND DES MERS : s'enfonce en vieillissant (Parsons et Sclater 1977), dorsale en tronçons décalés
   F a=AG[c];if(sD[c]>=0){const Bo&b=BO[sD[c]];a=mix(a,min(a,dD[c]/(5*max(1.f,fabsf(b.cv)))+.2f),sm(420,120,dD[c]));a=fabsf(a*(pl[c]<b.q?1:-1)+3.4f*roundf(1.5f*FZ[c])/1.5f*sm(3300,1200,dD[c]));}
   z=a<70?-2550-345*sqrtf(a):-(6050-3000*expf(-a/62.8f));F b=-BC[c],sed=expf(-b/420);z=mix(z,max(z,-4300.f),.75f*sed)+900*expf(-b/130);const F rug=(1-.8f*sed)*(.55f+a/110);
   z+=rug*(75*AB[c]+230*br(p,900,.46f,8,141))+210*br(p,3200,.8f,3,151)+190*sm(.8f,1.3f,fabsf(FZ[c]))*sm(3300,1500,dD[c])*(FZ[c]>0?1:-1);
   if(a<9)z-=450*expf(-a*a/.7f)*sm(.8f,.2f,fabsf(z+2600)/1500);                        // fossé au sommet de la dorsale
   F e=max(0.f,TH[c]-7.6f);z+=3150*(1-expf(-e*.17f))*(.75f+.8f*br(p,110,.6f,4,161));if(e>0&&z>-1500)z=-1500+700*tanhf((z+1500)/1400); // plateaux et arcs éteints : refroidis, ils restent noyés ; les volcans actifs s'ajoutent plus bas
   F m=br(p,95,.5f,2,171)-.30f*sm(.35f,-.25f,br(p,2600,.7f,2,172));z=max(z,min(z+2300*powf(max(0.f,m-1.22f)/.30f,1.4f)*sm(0,30,a),-500.f)); // monts sous-marins : seuls les volcans actifs percent la surface
   if(f&&des[c]){z=mix(z,-3400.f,.5f*se*sm(600,150,d))+se*(1650+1100*br(p,170,.6f,3,165))*expf(-powf((d-185)/48,2));}
  }else{ // CONTINENT : épaisseur de croûte, bombements lents, puis chaînes
   F m=Z0[c]/1000,j=OR[c];z=(m<0?210*m:240*m+190*m*m*(.25f+.75f*max(j,sm(1,4,m))))+130*sm(120,420,BC[c]);z+=290*br(p,3400,.9f,4,181);
   if(f){F w=AS[c]*expf(-powf(max(0.f,fabsf(d-235)-55)/(110+60*se),2));z=max(z,min(z,0.f)+.3f*max(z,0.f)+2900*w);} // sous la mer rien à raboter : .3*z y relevait le fond d'un coup là où s'arrête la distance à la faille
   F plat=0;if(f){const F t=d+45*br(p,480,.7f,4,215),W=120+60*min(f->cv,6.f);{const F fin=sm(W+130,W,t);z=max(z,mix(z,CS[c]*(3000*sm(0,85,t)+1300*expf(-powf((t-75)/38,2))+900*expf(-powf((t-W)/45,2))),fin));plat=CS[c]*sm(90,150,t)*sm(W-20,W-90,t);}z=min(z,mix(z,max(250.f,.8f*CS[c]*z),.8f*CB[c]*sm(330,90,t)));} // large si le choc est rapide
   F force=(1-.8f*plat)*max({j*sm(.5f,6,PI[c]),f?se*sm(560,140,d)*(des[c]?1:.35f):0,.8f*DE[c],.14f*sm(1,10,PI[c])}),zz=max(0.f,z);
   z+=(50+.10f*zz)*force*(.60f*R1[c]+.38f*R2[c]+1.1f*br(p,120,.6f,5,217))+45*force*max(0.f,R1[c]);
   {const F u=VX[c]*(1-j)*sm(1.5f,7,PI[c]);z+=u*(260+170*R1[c]);} // vieille suture : une chaîne usée (Oural, Appalaches)               // rides parallèles
   z+=(150+.10f*zz)*(1-.7f*plat)*br(p,1300,.62f,9,191)*(1+.8f*br(p,2100,.7f,2,201));                    // rugosité générale, inégale d'un pays à l'autre
   if(sD[c]>=0&&dD[c]<330){const Bo&b=BO[sD[c]];if(b.cp){F r=sm(-.5f,-2.2f,b.cv),t=dD[c]+22*br(p,150,.7f,4,211);z+=r*(1050*expf(-powf((t-85)/45,2))-(1100+.5f*zz)*sm(52,30,t));}}
   if(d>600&&sB[c]>=0){const F jn=JN[c],s=BC[c]+50*br(p,260,.75f,6,219);z+=jn*sm(.2f,-.3f,br(p,2600,.8f,2,218))*750*sm(120,165,s)*expf(-max(0.f,s-165)/430);} // grand escarpement au bord d'un océan jeune, plateau penché vers l'intérieur
   PM[c]=min(1500.f,(50+.10f*zz)*(1.6f*force+.8f*VX[c]*sm(1.5f,7,PI[c])));
   // marge : talus, plateau continental, puis le pays ; largeur selon que la bordure est calme ou au-dessus d'une fosse
   F s=BC[c]+42*DC[c]*br(p,520,.77f,7,221),act=AC[c],W=mix(105.f,34.f,act)*(1+.9f*br(p,1500,.6f,3,231)),T=46;W=max(W,14.f);
   if(s<T+2.6f*W){F pf=s<T?mix(-2700.f,-150.f,sm(0,1,s/T)):mix(-150.f,-18.f,cl((s-T)/W,0,1)),t=sm(T+.35f*W,T+2.2f*W,s);z=mix(pf+cl(z,-150,1500)*.10f*sm(0,T,s),z,t)+190*DC[c]*t*(1-t)*4*br(p,420,.77f,8,241);}
  }
  if(f){F t=d;if(!des[c]){z-=se*3100*expf(-powf(t/42,2))*(co[c]<.5f?1:.35f);z+=se*330*expf(-powf((t-140)/55,2))*(co[c]<.5f);}else if(!(f->cp&&f->cq))z-=se*2300*expf(-powf(t/36,2));} // fosse et bombement qui la précède
  h[c]=z;}
 // volcans d'arc : alignés, un tous les 70 km environ ; un volcan de 10 km de rayon tient en une ou deux mailles
 {VF t(N);for(int c=0;c<N;c++){F w=0;if(sF[c]>=0&&des[c]&&!BO[sF[c]].cq)w=FO[c]*expf(-powf((dF[c]-190)/26,2))*(co[c]>.5f?.8f:1);if(w>.1f&&alea(c,5)<.030f*w){F g=mix(1100,4300,powf(alea(c,6),1.3f))*(co[c]>.5f?.75f:1);t[c]=max(t[c],g);ro[c]=10;for(int e=0;e<8;e++){int o=vo(c,e);t[o]=max(t[o],g*(e&1?.48f:.60f));ro[o]=10;}}}lisse(t,G,1);for(int c=0;c<N;c++)h[c]+=t[c]*(co[c]>.5f?1:1.25f);}
 // points chauds : cône neuf, qui s'use puis s'enfonce ; bombement large autour du volcan actif ; plateau de basalte à la naissance du panache
 vector<int> AT;{struct Pa{V3 p;F t,n,k;};vector<Pa> pa;if(FILE*f=fopen("out/panaches.bin","rb")){Pa q;while(fread(&q,4,6,f)==6)pa.push_back(q);fclose(f);
   for(size_t i=1,n=pa.size();i<n;i++){const Pa a=pa[i];for(size_t j=0;j<n;j++){const Pa&b=pa[j];if(b.k==a.k&&fabsf(b.t-a.t-2)<.1f&&len(a.p-b.p)*RT<330)for(int e=1;e<3;e++)pa.push_back({nrm(a.p+(b.p-a.p)*(e/3.f)),a.t+2*e/3.f,-1,a.k});}}} // la trace est notée tous les 2 Ma ; le panache perce plus souvent, un volcan tous les 50 km comme à Hawaii
  else{puts("out/panaches.bin illisible : lancer ./planete");return 1;}
  auto rond=[&](V3 o,F R,auto g){const int c0=cell(o);vector<int> L{c0};unordered_set<int> vu{c0};for(size_t q=0;q<L.size();q++){g(L[q],len(P[L[q]]-o)*RT);for(int e=0;e<8;e+=2){int w=vo(L[q],e);if(len(P[w]-o)*RT<R&&vu.insert(w).second)L.push_back(w);}}};int ni=0,nl=0;
  for(auto&q:pa){if(q.n>0){nl++;const F u=expf(-q.t/90);rond(q.p,800,[&](int c,F d){const F w=sm(1.05f,.6f,d/480+.45f*br(P[c],600,.7f,5,311));if(w<=0)return;if(co[c]>.5f){h[c]+=w*(250+650*u);if(w>.5f)ro[c]=9;}else h[c]=max(h[c],mix(h[c],min(-1500.f,h[c]+2900),w));});}
   if(q.t<3&&q.n>=0)rond(q.p,1000,[&](int c,F d){h[c]+=(co[c]>.5f?750:1000)*expf(-powf(d/420,2));});}
  sort(pa.begin(),pa.end(),[](const Pa&a,const Pa&b){return a.t>b.t;});
  for(auto&q:pa){const int s=q.k*997+q.t*13;if(q.t>90||alea(s,31)<.40f)continue;V3 o=nrm(q.p+V3{alea(s,32)-.5f,alea(s,33)-.5f,alea(s,34)-.5f}*(70/RT));const int c0=cell(o);const bool mer_=co[c0]<.5f;const F ne=1800+3200*powf(alea(s,35),1.6f),top=mer_?ne*expf(-q.t/3.5f)-160*sqrtf(q.t)-9*q.t:h[c0]+.6f*ne*expf(-q.t/7),R=mer_?34+22*alea(s,36):22;if(!mer_&&q.t>20)continue;ni++;
   rond(o,3*R,[&](int c,F d){const F z=mix(h[c],top,expf(-powf(d/R,1.6f)));if(z>h[c]){h[c]=z;if(d<R)ro[c]=9;}});if(mer_&&top<-60&&top>-1500&&fabsf(asinf(o.z))<.506f)AT.push_back(c0);} // un corail tropical tient la surface pendant que l'île s'enfonce
  printf("%d volcans de point chaud, %d plateaux de basalte\n",ni,nl);}
 // fossés avortés : la troisième branche d'une cassure entre dans le continent ; elle reste une longue plaine, ou la mer y entre et fait un golfe
 {vector<int> dep;for(int c=0;c<N;c++)if(co[c]>.5f&&BC[c]<12&&dF[c]>900&&Ap[c]<70)dep.push_back(c);sort(dep.begin(),dep.end(),[](int a,int b){return alea(a,41)<alea(b,41);});vector<int> ch;VF dR(N,1e9f);
  for(int c:dep){bool l=ch.size()<14;for(int o:ch)l&=len(P[o]-P[c])*RT>1700;if(!l)continue;V3 u{0,0,0};for(int e=0;e<8;e++){V3 p=P[c];for(int k=0;k<25;k++)p=nrm(p+(P[vo(c,e)]-P[c]));u=u+(p-P[c])*BC[cell(p)];}u=nrm(tang(u,P[c]));V3 p=P[c];vector<V3> tr;const F Lg=700+900*alea(c,42);for(F s=0;s<Lg;s+=8){u=nrm(tang(u+cr(p,u)*(.10f*br(p,300,.6f,3,321)),p));p=nrm(p+u*(8/RT));if(co[cell(p)]<.5f)break;tr.push_back(p);}if(tr.size()<50)continue;ch.push_back(c);for(auto&q:tr){const int o=cell(q);dR[o]=0;}}
  priority_queue<pair<F,int>,vector<pair<F,int>>,greater<>> T;for(int c=0;c<N;c++)if(dR[c]==0)T.push({0,c});while(!T.empty()){auto[z,c]=T.top();T.pop();if(z>dR[c])continue;for(int e=0;e<8;e++){int o=vo(c,e);F q=z+len(P[o]-P[c])*RT;if(q<dR[o]&&q<260){dR[o]=q;T.push({q,o});}}}
  for(int c=0;c<N;c++)if(dR[c]<260&&co[c]>.5f){const F w=sm(170,40,dR[c]+30*br(P[c],200,.7f,4,322));h[c]=mix(h[c],min(h[c],20-150*sm(-.1f,.15f,br(P[c],2600,.5f,2,323))+.12f*max(0.f,h[c])+min(.30f*BC[c],100+.12f*BC[c])),.9f*w);}printf("%zu fossés avortés\n",ch.size());}
 // bassins d'avant-pays : la plaque plie sous le poids de la chaîne
 {VF a(N);for(int c=0;c<N;c++)a[c]=max(0.f,h[c]-1000)*co[c];VF b=a;flou(b,170);flou(a,45);for(int c=0;c<N;c++)if(co[c]>.5f&&BC[c]>60)h[c]-=.55f*max(0.f,b[c]-a[c])*sm(1800,700,h[c]);}
 // niveau marin : sur Terre, 28 % de la croûte continentale est sous l'eau
 VF ar(N);double tot=0;for(int c=0;c<N;c++){int i=c%K,j=c%(K*K)/K;D u=tan(((i+.5)/K*2-1)*M_PI/4),v=tan(((j+.5)/K*2-1)*M_PI/4),r=1+u*u+v*v;ar[c]=(1+u*u)*(1+v*v)/pow(r,1.5)*pow(M_PI/2/K,2)*RT*RT;tot+=ar[c];}
 auto niveau=[&](F part){vector<pair<F,F>> q;double s=0,u=0;for(int c=0;c<N;c++)if(co[c]>.5f){q.push_back({h[c],ar[c]});s+=ar[c];}sort(q.begin(),q.end());F m=0;for(auto&e:q){m=e.first;u+=e.second;if(u>part*s)break;}for(F&v:h)v-=m;return m;};printf("mer relevée de %.0f m\n",niveau(F(.27+(regle("mer",28,3,75)-28)/100)));
 for(F&v:h)v-=850*expf(-powf((v-2500)/1100,2)); // hors calottes, 6 % des terres dépassent 2 000 m et 2 % 4 000 m (10 % avec la glace de l'Antarctique) : peu de pays entre les plaines et les grandes chaînes
 // ---- 5. Climat : vents par ceintures, humidité prise à la mer, pluie sur les versants au vent, désert derrière
 // ce que les réglages changent : chaleur, +1,8 degré par pour cent de soleil (GIEC AR6 : 0,76 degré par W/m2, pour 238 W/m2 absorbés) ; ceintures, plus serrées si la planète tourne plus vite (Held 2000 : largeur en racine du tour) ; inclinaison : ampleur des saisons, et écart entre équateur et pôles (North 1975)
 // shortcut: l'inclinaison ne change ni les glaces des pôles ni la durée des saisons, à revoir si l'on veut des axes très penchés
 const D INC=regle("incline",23.44,0,45);auto p2=[](D a){return 2-3*pow(sin(a/57.29578),2);};const F CHAUD=(regle("soleil",100,90,110)-100)*1.8,CEINT=sqrt(24/regle("tour",24,8,72)),PENCHE=INC/23.44,ECART=p2(INC)/p2(23.44),MOYEN=44*(ECART-1)/4.2f;
 const Niv&M=NV[2];const int km=M.k;VF hc(M.n),mo(M.n,.5f),ra(M.n),tp(M.n),bd(M.n);vector<int> am(M.n*(size_t)3);vector<V3> pc(M.n);VF mont(M.n);
 for(int c=0;c<M.n;c++){int f=c/(km*km),j=c%(km*km)/km,i=c%km;F s=0;for(int v=0;v<4;v++)for(int u=0;u<4;u++)s+=max(0.f,h[((size_t)f*K+4*j+v)*K+4*i+u]);hc[c]=s/16;mont[c]=hc[c]>1;pc[c]=dirc(f,i,j,km);}{VF a=mont;lisse(a,M,60);mont.swap(a);}
 // courants : la grande ronde des océans refroidit les côtes ouest des tropiques, réchauffe les côtes est, puis les côtes ouest au-delà de 45 degrés
 VF cou(M.n),pds(M.n);
 #pragma omp parallel for
 for(int c=0;c<M.n;c++){if(hc[c]>=1)continue;V3 p=pc[c];F dd[2]={4000,4000};for(int s=0;s<2;s++){V3 q=p;for(int k=1;k<100;k++){const F a=(s?1:-1)*k*40/(RT*max(.15f,sqrtf(1-p.z*p.z)));q={p.x*cosf(a)-p.y*sinf(a),p.x*sinf(a)+p.y*cosf(a),p.z};if(hc[cell(q,km)]>=1){dd[s]=k*40;break;}}}
  const F la=fabsf(asinf(p.z))*57.3f,est=expf(-dd[1]/600),ou_=expf(-dd[0]/600);pds[c]=1;cou[c]=-5.5f*est*expf(-powf((la-22)/11,2))+3.5f*ou_*expf(-powf((la-33)/11,2))+7*est*expf(-powf((la-58)/12,2))-4*ou_*expf(-powf((la-58)/10,2));}
 for(int k=0;k<9;k++){VF a=cou,b=pds;for(int c=0;c<M.n;c++)a[c]*=b[c];lisse(a,M,3);lisse(b,M,3);for(int c=0;c<M.n;c++)if(hc[c]>=1&&b[c]>1e-4f){cou[c]=a[c]/b[c];pds[c]=b[c];}}for(int c=0;c<M.n;c++)if(hc[c]>=1)cou[c]*=sm(0,.4f,pds[c]);
 VF an(M.n),sec_(M.n,1e9f),hum(M.n),VE(M.n*(size_t)4);for(int sai=-1;sai<2;sai+=2){fill(mo.begin(),mo.end(),.5f); // deux saisons : la ceinture de pluie suit le soleil, de 6 degrés sur mer et 15 sur terre, et l'alizé qui passe l'équateur tourne en mousson
 #pragma omp parallel for
 for(int c=0;c<M.n;c++){V3 p=pc[c],e=nrm(V3{-p.y,p.x,1e-9f}),n=cr(p,e);const F l0=asinf(p.z)*57.3f+5*br(p,5000,.8f,2,251),dec=sai*PENCHE*mix(6,15,mont[c]),l1=l0-dec*sm(45,15,fabsf(l0));F la=CEINT*fabsf(l1),sg=l1<0?-1:1,ve=la<28?-1:la<62?1:-.7f,vn_=(la<28?-.45f:la<62?.35f:-.3f)*sg;if(l1*l0<0&&fabsf(l0)<20)ve=.8f;V3 w=nrm(e*ve+n*vn_+(e*br(p,2500,.7f,3,261)+n*br(p,2500,.7f,3,271))*.5f);VE[c*(size_t)4+sai+1]=dot(w,e);VE[c*(size_t)4+sai+2]=dot(w,n);for(int k=0;k<3;k++)am[c*(size_t)3+k]=cell(nrm(p-w*((k+1)*(k>1?1.5f:1)*39/RT)),km);
  tp[c]=cl(27.5f-44*ECART*powf(fabsf(p.z),3.2f)-.0062f*hc[c]+cou[c]+MOYEN+CHAUD,-50+CHAUD,30+CHAUD);bd[c]=.10f+1.25f*expf(-powf(la/11,2))+.70f*expf(-powf((la-52)/15,2));}
 {VF t(M.n);for(int it=0;it<260;it++){
  #pragma omp parallel for
  for(int c=0;c<M.n;c++){const int a0=am[c*(size_t)3];F m=.7f*mo[a0]+.2f*mo[am[c*(size_t)3+1]]+.1f*mo[M.v[c*(size_t)8+(it*2)%8]],sat=expf(.045f*(tp[c]-20));if(hc[c]<1)m+=(sat-m)*.12f;F r=min(m*.6f,m*(.030f*bd[c]+.00055f*max(0.f,hc[c]-hc[a0]))+max(0.f,m-sat)*.5f);t[c]=m-r*(hc[c]<1?1:.62f);ra[c]=r;}t.swap(mo);}} // sur terre, une part de la pluie s'évapore et retombe plus loin
 for(int c=0;c<M.n;c++){an[c]+=.5f*ra[c];sec_[c]=min(sec_[c],ra[c]);hum[c]=max(hum[c],ra[c]);}}
 {const int w=720;VF o(w*(size_t)w/2*4);for(int j=0;j<w/2;j++)for(int i=0;i<w;i++){const F la=(90-(j+.5f)/2)/57.29578f,lo=((i+.5f)/2-180)/57.29578f;const int c=cell({cosf(la)*cosf(lo),cosf(la)*sinf(lo),sinf(la)},km);for(int k=0;k<4;k++)o[(j*(size_t)w+i)*4+k]=VE[c*(size_t)4+k];}
  FILE*f=fopen("out/vent.bin","wb");if(!f||fwrite(o.data(),4,o.size(),f)!=o.size()){puts("écriture impossible : out/vent.bin");return 1;}fclose(f);} // direction du vent aux deux saisons (est, nord, est, nord), tous les demi-degrés : les dunes en dépendent
 {double a=0,b=0;for(int c=0;c<M.n;c++)if(hc[c]>1){a++;b+=hum[c]>4*sec_[c]&&fabsf(pc[c].z)<.6f&&hum[c]*56>1;}printf("mousson : %.0f %% des terres\n",b/a*100);}ra.swap(an);lisse(ra,M,3);for(F&v:ra)v=cl(v*43,.012f,7);
 VF PU(N),TP(N);for(int c=0;c<N;c++){int f=c/(K*K),j=c%(K*K)/K,i=c%K,o=(f*km+j/4)*km+i/4;PU[c]=ra[o];TP[c]=tp[o]+.0062f*hc[o];}lisse(PU,G,8);lisse(TP,G,8); // TP : ramenée au niveau de la mer
 VF RU(N),EV(N);auto bilan=[&]{for(int c=0;c<N;c++){const F e=cl(.15f+.058f*(TP[c]-.0062f*max(0.f,h[c])),.12f,2);EV[c]=e;RU[c]=max(.05f*PU[c],PU[c]-PU[c]/sqrtf(1+PU[c]*PU[c]/(e*e)));}};bilan(); // ce qui s'écoule : pluie moins évaporation (Budyko)
 {double a=0,b=0;for(int c=0;c<N;c++)if(h[c]>0){a+=ar[c];b+=ar[c]*PU[c];}printf("climat : %.2f m de pluie par an sur les terres (%.0f s)\n",b/a,montre());};fflush(stdout);
 // ---- 5 bis. Les couches du sol : la colonne posée par l'histoire des plaques, plissée, puis mise à nu par ce que l'érosion enlève
 struct Ev{uint8_t k,a;float e;};struct Col{float use;int nl;Ev l[14];};vector<Col> CO(PW*(size_t)PH);{FILE*f=fopen("out/colonnes.bin","rb");if(!f||fread(CO.data(),sizeof(Col),CO.size(),f)!=CO.size()){puts("out/colonnes.bin illisible : relancer ./planete");return 1;}fclose(f);}
 // chaque case de 45 km a tiré sa propre histoire : on garde, dans un carré de 5 cases, la pile qui ressemble le plus aux autres, sinon la carte des roches n'est qu'un semis
 {struct Si{F v[24];};vector<Si> g(CO.size());for(size_t k=0;k<CO.size();k++){Si&s=g[k];s={};for(int i=1;i<CO[k].nl;i++)s.v[min<int>(CO[k].l[i].k,10)]+=min(CO[k].l[i].e,2.f);if(CO[k].nl>0)s.v[11+min<int>(CO[k].l[CO[k].nl-1].k,10)]=1;s.v[22]=CO[k].use*.1f;}
  const auto o=CO;
  #pragma omp parallel for schedule(dynamic,8)
  for(int y=0;y<PH;y++)for(int x=0;x<PW;x++){size_t v[25];int n=0;const size_t k=y*(size_t)PW+x;for(int b=-2;b<3;b++)for(int a=-2;a<3;a++){const size_t q=min(PH-1,max(0,y+b))*(size_t)PW+(x+a+PW)%PW;if((PL[q*NC+1]>=0)==(PL[k*NC+1]>=0))v[n++]=q;}F m=1e9f;size_t r=k;for(int a=0;a<n;a++){F s=0;for(int b=0;b<n;b++){const F*A=g[v[a]].v,*B=g[v[b]].v;F u=0;for(int c=0;c<24;c++)u+=fabsf(A[c]-B[c]);s+=u;}if(s<m){m=s;r=v[a];}}CO[k]=o[r];}}
 // chaque dépôt alterne des bancs : épaisseur d'un banc, puis les roches et leur part
 struct Ba{F ep;int n;struct{Ro r;F p;}m[5];};static const Ba BA[11]={{1000,1,{{GNEISS,1}}},{350,4,{{CALCAIRE,.52f},{DOLOMIE,.74f},{MARNES,.86f},{CRAIE,1}}},{300,4,{{ARGILITE,.42f},{MARNES,.72f},{CALCAIRE,.86f},{GRES_DUR,1}}},{400,3,{{GRES_TENDRE,.50f},{GRES_DUR,.76f},{ARGILITE,1}}},{250,2,{{GRAUWACKE,.56f},{ARGILITE,1}}},{500,3,{{CONGLOMERAT,.30f},{GRES_TENDRE,.74f},{MARNES,1}}},{200,3,{{GYPSE,.40f},{SEL_GEMME,.52f},{ARGILITE,1}}},{250,3,{{GRES_TENDRE,.42f},{ARGILITE,.86f},{CHARBON,1}}},{150,3,{{ARGILITE,.62f},{RADIOLARITE,.82f},{CRAIE,1}}},{200,2,{{BASALTE,.84f},{BASALTE_BUL,1}}},{400,4,{{ANDESITE,.52f},{TUF,.72f},{IGNIMBRITE,.86f},{RHYOLITE,1}}}};
 auto banc=[&](int k,int age,int n){const F u=alea(n*64+k*7+age/50*911,421);const Ba&b=BA[min(k,10)];int i=0;while(i<b.n-1&&u>b.m[i].p)i++;Ro r=b.m[i].r;if(k==10&&age>100&&r==ANDESITE)return DIORITE;return r==CRAIE&&age>150?CALCAIRE:r==GRES_TENDRE&&age>250?GRES_DUR:r;}; // en vieillissant, la craie et le grès durcissent ; un vieil arc est usé jusqu'à ses racines
 VF N1(N),PD(N),VO(N),EX_(N),KU(N);vector<uint8_t> RX(N);
 #pragma omp parallel for
 for(int c=0;c<N;c++)if(co[c]>.5f){N1[c]=br(P[c],420,.6f,4,401);const F v=max(OR[c],.6f*VX[c])*sm(.5f,6,PI[c]);PD[c]=2600*v*(.6f*R1[c]+.4f*R2[c])+(1-v)*(450*br(P[c],900,.6f,3,411)+120*R1[c]);} // voûtes et creux des plis, en mètres : une voûte met au jour les couches du dessous
 // sous les couches : le socle, plus cuit à mesure qu'on descend (ardoise, micaschiste, gneiss), avec ses granites
 auto socle=[&](int c,F d)->Ro{if(co[c]<.5f)return d<1800?BASALTE:GABBRO;const F v=max(OR[c],VX[c])*sm(.5f,4,PI[c]),n=N1[c],b=R2[c],g=d+CO[JC[c]].use*1000;
  if(v>.12f){if(fabsf(n+.25f*R1[c])<.012f*(1+OR[c]))return SERPENTINITE;if(n>.42f)return sF[c]>=0&&!BO[sF[c]].cq&&dF[c]<500?DIORITE:GRANITE;if(b>1.1f)return QUARTZITE;return g<7000?(b<-1?MARBRE:ARDOISE):g<15000?(b<-1.1f?AMPHIBOLITE:MICASCHISTE):GNEISS;} // ceinture de collision ; un filet de serpentine marque l'océan disparu
  return n>.18f?GRANITE:fabsf(n+.1f)<.025f?AMPHIBOLITE:n<-.38f?MICASCHISTE:b>1.25f?QUARTZITE:GNEISS;}; // vieux bouclier
 auto creuse=[&](int c,F d,auto f){d=max(0.f,d);if(d<VO[c]){if(!f(ro[c]==10?ANDESITE:BASALTE,VO[c]-d,0))return;d=0;}else d-=VO[c];const Col&q=CO[JC[c]];
  for(int i=q.nl-1;i>0;i--){const F e=q.l[i].e*1000;if(d>=e){d-=e;continue;}const F ep=BA[min<int>(q.l[i].k,10)].ep;while(d<e-.5f){const int n=d/ep;const F b=min(e,(n+1)*ep);if(!f(banc(q.l[i].k,q.l[i].a*2,n),max(1.f,b-d),q.l[i].a*2))return;d=b+.01f;}d=0;}
  while(f(socle(c,d),1000,255*2))d+=1000;}; // du haut vers le bas : roche, épaisseur restante, âge (Ma) ; f rend faux pour s'arrêter
 for(int c=0;c<N;c++)VO[c]=ro[c]!=ro0[c]?1200:0;
 auto affleure=[&]{
  #pragma omp parallel for
  for(int c=0;c<N;c++){creuse(c,EX_[c]+PD[c],[&](Ro r,F,int){RX[c]=r;return false;});const Couche&q=COUCHE[RX[c]];KU[c]=.6f*q.use*(q.dissout?mix(.5f,q.famille==1?2.f:4.f,sm(.15f,1,PU[c])):1);}}; // calcaire et sel : durs au désert, rongés sous la pluie
 // ---- 6. Fleuves et érosion, lente sur les vieux pays, cent fois plus rapide en montagne : la chaîne remonte à mesure qu'on l'allège ; les derniers pas se font mer basse (-120 m), puis la mer remonte dans les vallées
 VF h1=h,fi(N),Q(N),SE(N);vector<int> rec(N),ord;enum{ALLU=12,SEL};
 auto coule=[&](int tour,F mer){ord.clear();vector<uint8_t> vu(N);priority_queue<pair<F,int>,vector<pair<F,int>>,greater<>> T;for(int c=0;c<N;c++)if(h[c]<=mer){vu[c]=1;fi[c]=h[c];rec[c]=c;bool b=false;for(int e=0;e<8;e++)b|=h[vo(c,e)]>mer;if(b)T.push({mer,c});}
  while(!T.empty()){auto[z,c]=T.top();T.pop();if(rec[c]!=c)ord.push_back(c);for(int e=0;e<8;e++){int o=vo(c,e);if(vu[o])continue;vu[o]=1;rec[o]=c;fi[o]=max(h[o],z+.02f*(.3f+1.4f*alea(o,71)));T.push({fi[o],o});}}
  #pragma omp parallel for
  for(size_t q=0;q<ord.size();q++){int c=ord[q],r=rec[c];F b=0;for(int e=0;e<8;e++){int o=vo(c,e);F s=(fi[c]-max(mer,fi[o]))/(e&1?1.414f:1)*(.70f+.60f*alea(c*8+e,tour));if(s>b&&fi[o]<fi[c]){b=s;r=o;}}rec[c]=r;}
  fill(Q.begin(),Q.end(),0.f);for(size_t q=ord.size();q--;){int c=ord[q];Q[c]=max(0.f,Q[c]+(fi[c]-h[c]>3?PU[c]-EV[c]:RU[c])*ar[c]*1e6f);if(rec[c]!=c)Q[rec[c]]+=Q[c];}}; // un lac s'évapore : en pays sec il garde toute son eau et son seuil n'est pas entaillé
 VF qs(N),AD(N),lar(N),vol(N);vector<uint8_t> LC(N);vector<int> LK(N);
 auto perce=[&](F mer,auto lac){for(size_t q=ord.size();q--;){int c=ord[q];if(fi[c]<h[c]+1||RU[c]<.10f||lac(c))continue;bool creux=true;for(int e=0;e<8;e++)creux&=h[vo(c,e)]>=h[c];if(!creux)continue;const F bas=h[c];for(int r=rec[c],k=1;h[r]>bas-.02f*k&&h[r]>mer&&rec[r]!=r;r=rec[r],k++){qs[r]+=(h[r]-bas+.02f*k)*ar[r];h[r]=max(mer+.5f,bas-.02f*k);}}}; // en pays humide un fleuve a eu le temps de scier son seuil
 const F EROS=regle("erosion",1,0,4);const int TT=30;for(int t=0;t<TT;t++){const F mer=t>=TT-6?-120:0;if(t==TT-8)for(int c=0;c<N;c++)if(co[c]>.5f&&fabsf(h[c])<320){const F d=sm(320,90,fabsf(h[c]))*(130*DC[c]*br(P[c],300,.55f,7,285)+90*(.4f+DC[c])*br(P[c],70,.6f,3,286));h[c]+=d;h1[c]+=d;} // la côte reste découpée malgré les sédiments ; les fleuves retaillent ensuite leur lit
  if(t%7==0||t==TT-7)taches([&](int c){return h[c]<=60;},[&](vector<int>&L){if(L.size()<25000)for(int c:L){const F z=25+.25f*max(-300.f,h[c])+75;if(z>h[c]){SE[c]+=z-h[c];h1[c]=max(h1[c],z);h[c]=z;}}}); // mer enfermée dans un continent : les fleuves l'ont comblée depuis longtemps, il en reste une plaine basse
  coule(t,mer);fill(qs.begin(),qs.end(),0.f);
  if((t%3==0&&t<TT-6)||t==TT-7){perce(mer,[](int){return false;});auto s=qs;coule(t,mer);qs=s;}
  if(t%3==0)affleure();
  for(int c=0;c<N;c++)LC[c]=h[c]>mer&&fi[c]>h[c]+1; // à noter avant d'éroder : une vallée qu'on vient de creuser n'est pas un lac
  for(int c:ord){int r=rec[c];if(LC[c])continue;const F a=h[c];F L=len(P[c]-P[r])*RT*1e3f+1,E=5.5e-7f*EROS*(SE[c]>30?2.f:KU[c])*2e5f*expf(1.2f*cl(R2[c],-1.5f,1.5f))*sqrtf(Q[c])/L*(mer<0?.45f:1)*mix(mer<0?.45f:.10f,1,sm(350,1700,h1[c])),hr=max(mer,LC[r]?fi[r]:h[r]);h[c]=(h[c]+E*hr)/(1+E);h[c]=min(max(h[c],hr+.05f),hr+.11f*L);qs[c]+=max(0.f,a-h[c])*ar[c];if(h[c]<a)EX_[c]+=max(0.f,a-h[c]-SE[c]);SE[c]=max(0.f,SE[c]+h[c]-a);} // R2 : les bancs plissés plus fins que la maille, durs et tendres en bandes ; les vallées suivent les tendres, le long de la chaîne
  // ce que l'eau arrache se dépose : au fond des lacs, dans les plaines quand la pente tombe (Yuan 2019), le reste gagne la mer
  // un lac reçoit sa boue sur tout son fond, en proportion de la profondeur : déposée le long des trajets, elle dressait des digues droites
  copy(ar.begin(),ar.end(),AD.begin());fill(vol.begin(),vol.end(),0.f);for(int c:ord)if(LC[c]){LK[c]=LC[rec[c]]?LK[rec[c]]:c;vol[LK[c]]+=(fi[c]-h[c])*ar[c];}
  for(size_t q=ord.size();q--;){int c=ord[q],r=rec[c];if(LC[c]){if(LK[c]==c){const F d=min(qs[c],vol[c]);vol[c]=d/vol[c];qs[c]-=d;}qs[r]+=qs[c];AD[r]+=AD[c];if(h[r]<=mer)lar[r]+=qs[c]/ar[r];continue;}F d=min({.8f*qs[c]/AD[c]*sm(.004f,.0005f,(h[c]-max(mer,h[r]))/9800),30.f});h[c]+=d;SE[c]+=d;qs[c]=max(0.f,qs[c]-d*ar[c]);qs[r]+=qs[c];AD[r]+=AD[c];if(h[r]<=mer)lar[r]+=qs[c]/ar[r];}
  for(int c:ord)if(LC[c]){const F d=vol[LK[c]]*(fi[c]-h[c]);h[c]+=d;SE[c]+=d;}
  if(t%6==5)for(F s:{60.f,170.f,420.f}){for(int c=0;c<N;c++)if(h[c]>mer)lar[c]=0;double v=0,w=0;for(F x:lar)v+=x;flou(lar,s);for(int c=0;c<N;c++){if(h[c]>mer)lar[c]=0;w+=lar[c];}for(int c=0;c<N;c++)if(lar[c]>0){lar[c]*=v/max(w,1.);const F d=min(lar[c],max(0.f,mer-12-h[c])*.7f);h[c]+=d;SE[c]+=d;lar[c]-=d;}if(s>400)fill(lar.begin(),lar.end(),0.f);} // plateau continental, puis pied du talus
  {const VF o=h;
   #pragma omp parallel for
   for(int c=0;c<N;c++)if(o[c]>mer&&!LC[c]){F s=0;for(int e=0;e<8;e+=2)s+=max(mer,o[vo(c,e)]);h[c]+=.06f*(.25f*s-o[c]);}}
  if(t<TT-6){VF e(N);for(int c=0;c<N;c++)e[c]=h1[c]>0?max(0.f,h1[c]-h[c]):0;flou(e,60);for(int c=0;c<N;c++)if(h1[c]>150)h[c]=min(h[c]+.80f*e[c]*sm(150,800,h1[c]),h1[c]*1.12f+300);}}
 // glaciers des âges froids : ils surcreusent les vallées des côtes montagneuses (fjords) et rabotent les sommets loin au-dessus des neiges
 for(int c:ord){F fr=sm(9,1,TP[c]);if(fr<=0||h[c]>1400)continue;F raide=0;for(int e=0;e<8;e++)raide=max(raide,h[vo(c,e)]-h[c]);h[c]-=fr*sm(180,900,raide)*sm(4e9f,6e10f,Q[c])*620;}
 for(int c=0;c<N;c++){F nei=(TP[c]+4)/.0062f+1700;if(h[c]>nei)h[c]=nei+(h[c]-nei)*.38f;if(h[c]>6000)h[c]=6000+2600*tanhf((h[c]-6000)/3600);}
 // anciennes calottes : là où il faisait froid et neigeait. Le socle est encore enfoncé ; la glace a raclé où sa base fondait, protégé où elle était gelée
 // la glace coule du froid vers son bord : elle étire sillons, buttes et lacs dans ce sens
 VF ST(N);{VF g(N),e(N);
  #pragma omp parallel for
  for(int c=0;c<N;c++){g[c]=br(P[c],52,.6f,3,295);e[c]=co[c]>.5f?sm(9,5,TP[c]+3.5f*br(P[c],2600,.7f,4,331))*sm(.10f,.24f,PU[c]):0;}const VF m=e;flou(e,260);
  ST=etire(g,[&](int c){V3 u{0,0,0};for(int k=0;k<8;k++)u=u+(P[vo(c,k)]-P[c])*(e[c]-e[vo(c,k)]);return nrm(tang(u,P[c]));},9.8f,12,[&](int c){return m[c]>.05f;});}
 VF GL(N),CRA(N);for(int c=0;c<N;c++){const F T=TP[c]+3.5f*br(P[c],2600,.7f,4,331),gl=co[c]>.5f?sm(9,5,T)*sm(.10f,.24f,PU[c]):0;GL[c]=gl*sm(-19,-9,T);CRA[c]=co[c]>.5f?(1-min(1.f,1.3f*OR[c]))*(1-.7f*VX[c]*sm(1.5f,7,PI[c]))*sm(60,300,BC[c])*sm(500,900,min(dF[c],1e4f)):0;
  if(h[c]>1300||h[c]<-600)continue;h[c]+=GL[c]*sm(1300,700,h[c])*70*ST[c];const F bord=4*gl*(1-gl),bas=sm(1300,500,h[c]);h[c]+=bas*(-130*gl-GL[c]*140*max(0.f,br(P[c],120,.55f,5,291)-.30f)-bord*230*max(0.f,br(P[c],520,.6f,4,332)-.25f)+70*expf(-powf((T-9.3f)/.45f,2))*(1+br(P[c],90,.6f,3,333)));}
 niveau(.28f);
 affleure();for(int c=0;c<N;c++)ro[c]=COUCHE[RX[c]].famille;
 {vector<double> s(NROCHE);double w=0,u=0,k=0;for(int c=0;c<N;c++)if(h[c]>0){s[RX[c]]+=ar[c];w+=ar[c];u+=ar[c]*EX_[c];k+=ar[c]*KU[c];}printf("à nu (%% des terres) :");for(int r=0;r<NROCHE;r++)if(s[r]>.001*w)printf(" %s %.1f",COUCHE[r].nom,s[r]/w*100);printf("\nroche enlevée %.0f m, usure moyenne %.2f\n",u/w,k/w);}
 // vieux boucliers chauds : pitons et tables isolés ; calcaire : cuvettes, et buttes serrées sous les tropiques humides ; sable des plaines sèches
 vector<uint8_t> DU(N);{int np_=0;double sa=0,ka=0,te=0;for(int c=0;c<N;c++)if(h[c]>20){te+=ar[c];const F tl=TP[c]-.0062f*h[c];if(CRA[c]>.35f&&tl>17&&PU[c]<1.1f&&alea(c,61)<.004f*(1+br(P[c],900,.7f,3,341))){h[c]+=160+420*powf(alea(c,62),2);np_++;if(ro[c]==3)for(int e=0;e<8;e+=2)h[vo(c,e)]+=110;}
   if(ro[c]==1&&PU[c]>.35f){ka+=ar[c];h[c]=max(4.f,h[c]+(tl>19&&PU[c]>1.1f?60:28)*br(P[c],26,.5f,2,342));}
   if(PU[c]<.24f&&h[c]<1500){F pe=0;for(int e=0;e<8;e++)pe=max(pe,fabsf(h[vo(c,e)]-h[c]));if(pe<70&&br(P[c],700,.7f,4,343)>-.1f){DU[c]=1;SE[c]=max(SE[c],60.f);sa+=ar[c];}}}
  printf("%d pitons, karst %.0f %%, sable %.1f %%\n",np_,ka/te*100,sa/te*100);}
 // îles : la houle rase les bancs sans relief (sur Terre, une île de 2 000 km² sur trois seulement reste sous 150 m) ; les lagunes d'une maille ou deux n'ont pas de sens à 10 km
 taches([&](int c){return h[c]>0;},[&](vector<int>&L){if(L.size()<300){F t=0;for(int c:L)t=max(t,ro[c]==10||ro[c]==9?1e4f:h[c]);if(t<150&&alea(L[0],71)>(L.size()<4?.5f:.05f))for(int c:L)h[c]=-12-.1f*h[c];}});taches([&](int c){return h[c]<=0;},[&](vector<int>&L){if(L.size()<14)for(int c:L)h[c]=5;});
 // la houle du large redresse les côtes tendres (plages, cordons) ; la roche dure tient et reste en cap
 VF OU(N);{VF t(N),m(N);for(int c=0;c<N;c++){t[c]=h[c]>0;OU[c]=1-t[c];m[c]=t[c]*(SE[c]>20||KU[c]>1.5f);}flou(OU,250);flou(t,24);flou(m,24);double a=0;for(int c=0;c<N;c++)if(fabsf(h[c])<45&&OU[c]>.42f&&m[c]>.55f*t[c]&&ro[c]!=9&&ro[c]!=10){if(h[c]<=0&&t[c]>.54f){h[c]=3;SE[c]=max(SE[c],25.f);a+=ar[c];}else if(h[c]>0&&t[c]<.43f){h[c]=-10;a+=ar[c];}}printf("côtes redressées : %.2f M km2\n",a/1e6);}
 {int n=0;for(int c:AT)if(h[c]<0&&TP[c]>21){h[c]=3;ro[c]=1;RX[c]=CALCAIRE;n++;}printf("%d atolls\n",n);}
 coule(98,0);perce(0,[&](int c){return GL[c]>.1f||(sD[c]>=0&&dD[c]<300);});coule(99,0); // les retouches ci-dessus ont pu reboucher des sorties (lacs des glaces et des fossés gardés)
 // aire d'après le débit et la boue apportée (Syvitski et Saito 2007), boue d'après le bassin : taille, relief, chaleur (BQART) ; la houle l'emporte devant les fleuves faibles, et une mer profonde avale la boue. Vers le large : la houle étale le delta le long de la côte et le taille en pointe, une mer abritée le laisse faire des lobes
 vector<uint8_t> DL(N);{VF a=h,Ab(ar.begin(),ar.end()),hb=h;int n=0,g=0;double s=0;for(size_t q=ord.size();q--;){const int c=ord[q],r=rec[c];if(h[r]>0){Ab[r]+=Ab[c];hb[r]=max(hb[r],hb[c]);}}
  for(int c:ord){const int r=rec[c];const F qw=Q[c]/3.156e7f;if(h[r]>0||qw<300)continue;g++;if(h[r]<-400||alea(c,72)>1.25f-1.5f*OU[c]+.35f*log10f(qw/1000))continue;V3 large{0,0,0};for(int e=0;e<8;e++)large=large+(P[vo(r,e)]-P[r])*(OU[vo(r,e)]-OU[r]);large=nrm(tang(large,P[r]));
   const F fond=cl(-h[cell(nrm(P[r]+large*(45/RT)))],100,2500),qs_=.01f*powf(qw*.0316f,.31f)*sqrtf(Ab[c])*hb[c]*1e-3f*max(2.f,TP[c]-4),A_=min(1e5f,1.07f/fond*powf(qw,1.1f)*powf(max(qs_,1.f),.45f)),R=max(9.f,sqrtf(A_/PI_)*.9f);n++;DL[c]=1;
   vector<int> L{r};unordered_set<int> v{r};for(size_t q=0;q<L.size()&&L.size()<1500;q++){const int k=L[q];const V3 u=P[k]-P[r];const F av=dot(u,large)*RT,l=len(u-large*dot(u,large))*RT,d=mix(len(u)*RT,1.15f*max(0.f,av)+.55f*l,sm(.25f,.55f,OU[c]))/R*(1+.75f*br(P[k],70,.6f,3,281));if(d>=1)continue;if(h[k]<=0&&h[k]>-400){const F z=d<.82f?1+6*(1-d/.82f):-160*(d-.82f);if(z>a[k]){a[k]=z;if(z>0&&!DL[k])s+=ar[k];}}if(d<.82f)DL[k]=1;for(int e=0;e<8;e+=2){const int o=vo(k,e);if(v.insert(o).second)L.push_back(o);}}}
  for(int c=0;c<N;c++)if(DL[c]&&a[c]>0&&a[c]<60)SE[c]=max(SE[c],50.f);h=a;printf("deltas : %d des %d grands fleuves, %.2f M km2 gagnés sur la mer\n",n,g,s/1e6);}
 // lacs : cuvettes laissées par les glaces, fossés d'effondrement
 VF LA(N,-1e9f);for(int c=0;c<N;c++)if(h[c]>4&&GL[c]>.4f)h[c]=max(2.f,h[c]-GL[c]*sm(1300,400,h[c])*42*max(0.f,.5f*br(P[c],48,.4f,3,292)-.45f*ST[c]-.25f));bilan();coule(100,0);
 // un lac monte jusqu'où l'évaporation égale ce qui arrive ; s'il n'atteint pas son seuil, le bassin est fermé et le sel reste
 vector<uint8_t> FE(N);{vector<int> qui(N,-1);vector<vector<int>> LL;taches([&](int c){return h[c]>0&&fi[c]-h[c]>3;},[&](vector<int>&L){for(int c:L)qui[c]=LL.size();LL.push_back(L);});vector<double> W(LL.size());for(int c:ord)if(qui[c]<0&&qui[rec[c]]>=0)W[qui[rec[c]]]+=Q[c];
  for(size_t l=0;l<LL.size();l++){auto&L=LL[l];sort(L.begin(),L.end(),[&](int a,int b){return h[a]<h[b];});double s=0,e=0,pr=0;for(int c:L){s+=ar[c];e+=max(.02f,EV[c]-PU[c])*ar[c];pr=max(pr,double(fi[c]-h[c]));}e/=s;const double lim=W[l]/1e6/e;const bool froid=TP[L[0]]-.0062f*h[L[0]]<7;
   if(lim>=s){if((pr>140&&sD[L[0]]>=0&&dD[L[0]]<300)||(froid&&pr>22))for(int c:L)LA[c]=fi[c];else for(int c:L)h[c]=fi[c];}
   else if(pr<12||L.size()<4)for(int c:L)h[c]=fi[c];
   else{double u=0;F z=h[L[0]];for(int c:L){if((u+=ar[c])>lim)break;z=h[c]+.5f;}for(int c:L){FE[c]=1;if(h[c]<z)LA[c]=z;else if(h[c]<z+22&&PU[c]<.45f)ro[c]=SEL;}}}}
 for(int c=0;c<N;c++)if(h[c]>0&&SE[c]>40&&ro[c]!=SEL)ro[c]=ALLU;
 {vector<uint8_t> b(N);double a=0,s=0,m=0;for(int c:ord){b[c]=FE[c]||b[rec[c]];s+=ar[c];a+=b[c]*ar[c];m+=(SE[c]>40)*ar[c];}{vector<double> A(ar.begin(),ar.end());double m=0;for(size_t q=ord.size();q--;){m=max(m,A[ord[q]]);A[rec[ord[q]]]+=A[ord[q]];}printf("plus grand bassin %.1f M km2\n",m/1e6);}printf("bassins fermés %.0f %% des terres, alluvions %.0f %%\n",a/s*100,m/s*100);}
 for(F v:h)if(!isfinite(v)){puts("altitude invalide");return 1;}
 double te=0,al=0;F so=0,fo=0,fl=0;int nl=0;for(int c=0;c<N;c++){if(h[c]>0){te+=ar[c];al+=ar[c]*h[c];}so=max(so,h[c]);fo=min(fo,h[c]);fl=max(fl,Q[c]);nl+=LA[c]>-1e8f;}
 printf("terres %.1f %%, moyenne %.0f m, sommet %.0f m, fosse %.0f m, plus grand fleuve %.0f m3/s, lacs %.2f M km2 (%.0f s)\n",te/tot*100,al/te,so,fo,fl/3.156e7,nl*96e-6,montre());
 // sol meuble posé par-dessus, et nature de la côte
 VF EC(N),FA(N);vector<uint8_t> CV(N,255),CT(N);{
  #pragma omp parallel for
  for(int c=0;c<N;c++){if(h[c]<=0){CV[c]=co[c]>.5f&&h[c]>-200?SABLES_COTE:ARGILE_LAC;EC[c]=min(300.f,co[c]>.5f?20+SE[c]:2+2*AG[c]);continue;}
   F pe=0;bool mer=false;for(int e=0;e<8;e++){const int o=vo(c,e);pe=max(pe,fabsf(max(0.f,h[o])-h[c]));mer|=h[o]<=0;}const F tl=TP[c]-.0062f*h[c],T=TP[c]+3.5f*br(P[c],2600,.7f,4,331),gl=sm(9,5,T)*sm(.10f,.24f,PU[c]),la=fabsf(asinf(P[c].z))*57.3f,b=br(P[c],500,.65f,5,431);const Couche&q=COUCHE[RX[c]];auto met=[&](Ro r,F e){CV[c]=r;EC[c]=e;};
   if(mer){const F mur=q.falaise==2?500:q.falaise?150:50;CT[c]=DL[c]?4:gl>.4f&&pe>250?5:h[c]>(q.falaise?35:55)&&SE[c]<20?(q.falaise?1:2):OU[c]<.36f?6:3;if(CT[c]==1||CT[c]==2)FA[c]=min(mur,.22f*h[c]);} // 1 falaise dure, 2 falaise tendre, 3 plage, 4 delta, 5 fjord, 6 vasière
   if(LA[c]>-1e8f)met(ARGILE_LAC,5+min(200.f,SE[c]));else if(ro[c]==SEL)met(SEL_GEMME,10);else if(DU[c]&&TP[c]>8)met(DUNES,20+40*max(0.f,b+.5f));
   else if(DL[c]||SE[c]>40)met(ALLUVIONS,min(3000.f,SE[c]));else if(CT[c]==3)met(SABLES_COTE,12);else if(CT[c]==6)met(ARGILE_LAC,8);
   else if(pe<25&&((RU[c]>.22f&&tl<9)||RU[c]>1.3f)&&b>.15f)met(TOURBE,2.5f);
   else if(gl>.35f&&pe<500&&b>-.75f+.9f*CRA[c]*GL[c])met(MORAINE,CRA[c]>.4f?3:12+25*max(0.f,b+.4f));else if(T>7&&T<11.5f&&PU[c]>.15f&&pe<120&&b<-.25f)met(SABLES_GLACE,12);
   else if(la>28&&la<62&&PU[c]>.2f&&PU[c]<.8f&&pe<220&&b+.6f*sm(9,3,T-9)>.45f)met(LOESS,5+35*max(0.f,b));
   else if(tl>19&&PU[c]>.6f&&PU[c]<1.7f&&pe<70&&OR[c]<.2f&&b>.25f)met(LATERITE,3.5f);else if(tl>15&&PU[c]>.8f&&pe<200&&OR[c]<.4f)met(ROCHE_POURRIE,8+25*sm(200,30,pe)*sm(.8f,2,PU[c]));
   else if(pe>750)met(EBOULIS,4);else if(PU[c]>.2f&&pe<1500)met(ROCHE_POURRIE,1.2f*sm(1500,100,pe));}
  vector<double> s(256),k(8);double w=0,kt=0,v=0,x=0,z=0;for(int c=0;c<N;c++)if(h[c]>0){w+=ar[c];if(EC[c]>2)s[CV[c]]+=ar[c];if(CT[c]){kt++;k[CT[c]]++;}const Ro r=(Ro)RX[c];if(EC[c]>2&&CV[c]!=ROCHE_POURRIE&&CV[c]!=LATERITE)z+=ar[c];else(r==RHYOLITE||r==ANDESITE||r==BASALTE||r==BASALTE_BUL||r==IGNIMBRITE||r==TUF?v:r<QUARTZITE||(r>=GNEISS&&r<=MARBRE)?x:z)+=ar[c];}
  printf("sol meuble (%% des terres) :");for(int r=0;r<NROCHE;r++)if(s[r]>0)printf(" %s %.1f",COUCHE[r].nom,s[r]/w*100);printf("\nen tout : sédiments %.0f %%, volcans %.0f %%, cristallin %.0f %% (Terre 65-73, 6-9, 20-25)\ncôtes : falaise dure %.0f %%, tendre %.0f %%, plage %.0f %%, delta %.0f %%, fjord %.0f %%, vasière %.0f %%\n",z/w*100,v/w*100,x/w*100,k[1]/kt*100,k[2]/kt*100,k[3]/kt*100,k[4]/kt*100,k[5]/kt*100,k[6]/kt*100);}
 // sortie : latitude-longitude, 1/12 de degré (9 km). Altitude lue entre mailles ; le reste, maille la plus proche.
 const int H=2160,W=2*H;VF o(W*(size_t)H*9),o2(W*(size_t)H*10);
 #pragma omp parallel for
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){F la=PI_/2-(y+.5f)/H*PI_,lo=(x+.5f)/W*2*PI_-PI_;V3 p{cosf(la)*cosf(lo),cosf(la)*sinf(lo),sinf(la)};int c=cell(p);F s=0,w=0;for(int e=-1;e<8;e++){int q=e<0?c:vo(c,e);F d=len(P[q]-p)*RT/9.8f,g=max(0.f,1.25f-d);g*=g;s+=g*h[q];w+=g;}size_t k=y*(size_t)W+x,n=W*(size_t)H;const bool eau=h[c]<=0;F z=s/w;z=eau?min(z,-1.f):max(z,1.f);
  F v[9]={z,LA[c],Q[c]/3.156e7f,PU[c],(F)ro[c],TP[c],(F)nom[pl[c]],co[c]>.5f?-1:AG[c],0};if(sF[c]>=0&&dF[c]<9)v[8]=1;else if(sD[c]>=0&&dD[c]<9)v[8]=2;else if(sC[c]>=0&&dC[c]<9)v[8]=3;for(int f=0;f<9;f++)o[f*n+k]=v[f];
  const V3 E=nrm(V3{-p.y,p.x,1e-9f}),Nn=cr(p,E);const F u[10]={dot(A[c],E),dot(A[c],Nn),PM[c],sF[c]>=0?BO[sF[c]].cv*sm(700,60,dF[c]):0,sC[c]>=0?BO[sC[c]].cs:0,min(dC[c],2000.f),CRA[c],RU[c],(F)FE[c],GL[c]};for(int f=0;f<10;f++)o2[f*n+k]=u[f];}
 FILE*f=fopen("out/terre.bin","wb");if(!f||fwrite(o.data(),4,o.size(),f)!=o.size()){puts("écriture impossible : out/terre.bin");return 1;}fclose(f); // altitude, lac, débit (m3/s), pluie (m/an), roche, température au niveau de la mer, plaque, âge du fond (-1 : continent), limite (1 fosse 2 dorsale 3 coulissage)
 f=fopen("out/structure.bin","wb");if(!f||fwrite(o2.data(),4,o2.size(),f)!=o2.size()){puts("écriture impossible : out/structure.bin");return 1;}fclose(f); // pour meso : direction du serrage (est, nord), ampleur des plis (m), convergence et coulissage (cm/an), distance à la faille (km), vieux bouclier, écoulement (m/an), lac fermé, roche raclée par la glace
 // out/couches.bin, même grille : pour chaque point, sol meuble (type, 255 : roche nue), nature de la côte, épaisseur du sol (dm), hauteur de la falaise (m), puis 8 couches de haut en bas, la dernière étant le socle (type, âge/2 Ma, épaisseur en m ; 65535 : jusqu'au fond). Types : roches.hpp
 {struct Li{uint8_t r,a;uint16_t e;};struct Pt{uint8_t sol,cote;uint16_t ep,fal;Li l[8];};static_assert(sizeof(Pt)==38);vector<Pt> k(W*(size_t)H);
  #pragma omp parallel for
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){const F la=PI_/2-(y+.5f)/H*PI_,lo=(x+.5f)/W*2*PI_-PI_;const int c=cell({cosf(la)*cosf(lo),cosf(la)*sinf(lo),sinf(la)});Pt&q=k[y*(size_t)W+x];q={CV[c],CT[c],(uint16_t)min(65535.f,EC[c]*10),(uint16_t)FA[c],{}};int n=-1;
   creuse(c,EX_[c]+PD[c],[&](Ro r,F e,int a){const uint8_t g=min(a/2,255);if(n>=0&&q.l[n].r==r&&q.l[n].a==g){q.l[n].e=min(65000.f,q.l[n].e+e);return q.l[n].e<20000;}if(n==6&&a<510){q.l[6]={MELEES,g,(uint16_t)min(65000.f,q.l[6].e+e)};return true;}if(n==7)return false;q.l[++n]={(uint8_t)r,g,(uint16_t)min(65000.f,max(1.f,e))};return true;});q.l[n].e=65535;}
  f=fopen("out/couches.bin","wb");if(!f||fwrite(k.data(),sizeof(Pt),k.size(),f)!=k.size()){puts("écriture impossible : out/couches.bin");return 1;}fclose(f);}
 printf("total %.0f s\n",montre());}
