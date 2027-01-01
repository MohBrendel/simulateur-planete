// ÉTAPE 1 ter : une plaque à la fois, à 5 km. Entre la planète (10 km) et le massif (32 km de côté).
//   ./meso plaque  -> out/meso_N.bin ; ./meso sans rien : liste des plaques
//   ./meso zone latitude longitude -> out/meso_zone.bin : 2600 km de côté, à 1 km
// Tout vient de ./terre : côtes, chaînes, climat, lacs, fleuves. Ici on ajoute ce qui est trop fin pour 10 km : petits plis, couloirs de failles, ravins, côte découpée, et les couches du sol que les plis et les vallées mettent à nu.
//   out/meso_N_sol.bin : le sol de chaque maille, même format que out/couches.bin. En moyenne sur 30 km, l'altitude reste celle de la planète.
#include "geo.hpp"
#include "roches.hpp"
#include <queue>
static const int PW=4320,PH=2160;static const F RT=6371,PI_=3.14159265f;
enum{Z_,LA_,Q_,PU_,RO_,TP_,PL_,AG_,LI_,PE,PN,PA,SER,COU,DIS,CR,RU_,FER,GL,NF};static VF T; // les 9 champs de terre.bin, puis les 10 de structure.bin
static size_t idx(int i,int j){return cl(j,0,PH-1)*(size_t)PW+((i%PW)+PW)%PW;}
static F pres(int c,F la,F lo){return T[c*(size_t)PW*PH+idx(floorf((lo+PI_)/(2*PI_)*PW),(PI_/2-la)/PI_*PH)];}
template<class G>static F mele(F la,F lo,G g){F x=(lo+PI_)/(2*PI_)*PW-.5f,y=cl((PI_/2-la)/PI_*PH-.5f,0,PH-1.001f);int i=floorf(x),j=y;x-=i;y-=j;return(g(idx(i,j))*(1-x)+g(idx(i+1,j))*x)*(1-y)+(g(idx(i,j+1))*(1-x)+g(idx(i+1,j+1))*x)*y;}
static F lit(int c,F la,F lo){const F*p=&T[c*(size_t)PW*PH];const F x=(lo+PI_)/(2*PI_)*PW-.5f,y=cl((PI_/2-la)/PI_*PH-.5f,0,PH-1.f);const int i=floorf(x+.5f),j=floorf(y+.5f);const F u=x-i,v=y-j,a[3]={.5f*(.5f-u)*(.5f-u),.75f-u*u,.5f*(.5f+u)*(.5f+u)},b[3]={.5f*(.5f-v)*(.5f-v),.75f-v*v,.5f*(.5f+v)*(.5f+v)};F s=0;for(int m=0;m<3;m++)for(int l=0;l<3;l++)s+=a[l]*b[m]*p[idx(i+l-1,j+m-1)];return s;} // courbe douce : une lecture en ligne droite laissait voir la grille de 10 km
struct Li{uint8_t r,a;uint16_t e;};struct Pt{uint8_t sol,cote;uint16_t ep,fal;Li l[8];};static_assert(sizeof(Pt)==38);static vector<Pt> CO; // out/couches.bin
static void flou(VF&v,int n,int R){if(R<1)return;VF t(v.size());for(int k=0;k<2;k++)for(int ax=0;ax<2;ax++){const int p=ax?n:1,q=ax?1:n;
 #pragma omp parallel for
 for(int j=0;j<n;j++){double s=0;auto at=[&](int i){return v[(size_t)j*q+(size_t)min(n-1,max(0,i))*p];};for(int i=-R;i<=R;i++)s+=at(i);for(int i=0;i<n;i++){t[(size_t)j*q+(size_t)i*p]=s/(2*R+1);s+=at(i+R+1)-at(i-R);}}v.swap(t);}}
struct V3{F x,y,z;};static F dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static F n3(V3 p,F l,int s,int o){F k=RT/l;return .5f*(fb(p.x*k+p.z*k*.37f+50,p.y*k-p.z*k*.61f+50,s,o)+fb(p.y*k+p.z*k*.83f+90,p.z*k+p.x*k*.21f+90,s+7,o));} // bruit porté par la sphère, longueur l en km : le même d'une plaque à l'autre
int main(int ac,char**av){T.resize((size_t)PW*PH*NF);for(int b=0;b<2;b++){FILE*f=fopen(b?"out/structure.bin":"out/terre.bin","rb");const size_t m=(size_t)PW*PH*(b?10:9);if(!f||fread(&T[b?(size_t)PW*PH*9:0],4,m,f)!=m){puts("out/terre.bin ou out/structure.bin illisible : lancer ./terre");return 1;}fclose(f);}
 CO.resize((size_t)PW*PH);{FILE*f=fopen("out/couches.bin","rb");if(!f||fread(CO.data(),sizeof(Pt),CO.size(),f)!=CO.size()){puts("out/couches.bin illisible : lancer ./terre");return 1;}fclose(f);}
 // découpe de la côte : la roche dure et les fjords ont des dents, les plages et les deltas sont lisses
 VF RG((size_t)PW*PH,1);
 #pragma omp parallel for
 for(int j=0;j<PH;j++)for(int i=0;i<PW;i++){F s=.4f,w=.4f;for(int b=-3;b<4;b++)for(int a=-3;a<4;a++){static const F D[7]={0,1.9f,1.1f,.9f,1.1f,2.2f,1.3f};const int c=CO[idx(i+a,j+b)].cote;if(c){s+=D[c];w++;}}RG[idx(i,j)]=s/w;}
 // cadre : centré sur les terres de la plaque
 const bool zone=ac>3&&!strcmp(av[1],"zone");int id=zone?999:ac>1?atoi(av[1]):-1;V3 c0{0,0,0};auto sph=[](F la,F lo){return V3{cosf(la)*cosf(lo),cosf(la)*sinf(lo),sinf(la)};};
 double t_[256]={},s_[256]={};vector<V3> mes;for(int j=1;j<PH;j+=3)for(int i=1;i<PW;i+=3){const size_t k=idx(i,j),m=(size_t)PW*PH;const F la=PI_/2-(j+.5f)/PH*PI_,w=cosf(la);const int p=(int)T[PL_*m+k]&255;s_[p]+=w;if(T[k]<=0)continue;t_[p]+=w;if(p!=id)continue;const V3 q=sph(la,(i+.5f)/PW*2*PI_-PI_);c0.x+=q.x*w;c0.y+=q.y*w;c0.z+=q.z*w;if(hs(i,j,3)<w)mes.push_back(q);}
 if(id<0){const double u=510/(1440*720*2/PI_);for(int p=0;p<256;p++)if(s_[p]>0)printf("plaque %d : %.0f millions de km2, dont %.1f de terres\n",p,s_[p]*u,t_[p]*u);return 0;}
 if(zone)c0=sph(atof(av[2])/57.29578f,atof(av[3])/57.29578f);F l0=sqrtf(dot(c0,c0));if(l0<1e-3f){puts("cette plaque n'a pas de terres");return 1;}const F la0=asinf(c0.z/l0),lo0=atan2f(c0.y,c0.x);vector<F> ds;for(V3 q:mes)ds.push_back(acosf(cl(dot(q,sph(la0,lo0)),-1,1)));sort(ds.begin(),ds.end());
 const F dx=zone?1:5;const int f5=5/dx,n=zone?2600:min(2600,max(1000,int(2*ds[ds.size()*.97f]*RT/dx)+160)); // f5 : les largeurs ci-dessous sont comptées en mailles de 5 km
 const size_t N=n*(size_t)n;printf("plaque %d, centre %.0f %.0f, %d x %d km\n",id,la0*57.3f,lo0*57.3f,int(n*dx),int(n*dx));fflush(stdout);
 VF LA(N),LO(N),h(N),z0(N),EX(N),EY(N),AX(N),AY(N),AM(N),CV(N),CI(N),DB(N),CRA(N),PU(N),RU(N),TP(N),LG(N),LAC(N,-1e9f);vector<V3> S(N);VF SE(N);vector<int> JC(N);vector<uint8_t> pl(N),ro(N),PU_TS(N),VE(N);
 #pragma omp parallel for
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;F x=(i+.5f-n*.5f)*dx,y=(n*.5f-j-.5f)*dx,r=hypotf(x,y)+1e-3f,c=min(3.1f,r/RT);LA[k]=asinf(cl(cosf(c)*sinf(la0)+y*sinf(c)*cosf(la0)/r,-1,1));LO[k]=remainderf(lo0+atan2f(x*sinf(c),r*cosf(la0)*cosf(c)-y*sinf(la0)*sinf(c)),2*PI_);S[k]=sph(LA[k],LO[k]);}
 // lecture de la planète, au contour déformé de quelques km : la côte à 5 km a plus de dents que celle à 10 km
 #pragma omp parallel for
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;const V3 p=S[k];const F rg=RG[idx(floorf((LO[k]+PI_)/(2*PI_)*PW),(PI_/2-LA[k])/PI_*PH)],ma=.0030f*rg;const int oc=dx<2?6:4;const F la=cl(LA[k]+n3(p,42,1100,oc)*ma,-1.569f,1.569f),lo=LO[k]+n3(p,42,1120,oc)*ma/max(.05f,cosf(LA[k]));
  z0[k]=lit(Z_,la,lo);if(fabsf(z0[k])<150)z0[k]+=75*rg*(1-fabsf(z0[k])/150)*n3(p,30,1140,oc-1);pl[k]=pres(PL_,la,lo);ro[k]=pres(RO_,la,lo);{const F l2=cl(LA[k]+n3(p,30,1130,oc)*.003f,-1.569f,1.569f),o2=LO[k]+n3(p,30,1135,oc)*.003f/max(.05f,cosf(LA[k]));JC[k]=idx(floorf((o2+PI_)/(2*PI_)*PW),(PI_/2-l2)/PI_*PH);const Pt&c=CO[JC[k]];if(c.sol==ALLUVIONS)SE[k]=min(400.f,c.ep*.1f);}AM[k]=lit(PA,la,lo);CV[k]=lit(SER,la,lo);CI[k]=lit(COU,la,lo);DB[k]=lit(DIS,la,lo);CRA[k]=lit(CR,la,lo);PU[k]=lit(PU_,la,lo);RU[k]=lit(RU_,la,lo);TP[k]=lit(TP_,la,lo);LG[k]=lit(GL,la,lo);
  const F*L=&T[LA_*(size_t)PW*PH];if(mele(la,lo,[&](size_t q){return(F)(L[q]>-1e8f);})>.5f){F x=(lo+PI_)/(2*PI_)*PW-.5f,y=(PI_/2-la)/PI_*PH-.5f;int a=floorf(x),b=floorf(y);for(int e=0;e<4;e++)LAC[k]=max(LAC[k],L[idx(a+(e&1),b+(e>>1))]);PU_TS[k]=pres(FER,la,lo)>0;}
  size_t a=j*(size_t)n+min(n-1,i+1),b=max(0,j-1)*(size_t)n+i;V3 E{-sinf(LO[k]),cosf(LO[k]),0};V3 X{S[a].x-p.x,S[a].y-p.y,S[a].z-p.z},Y{S[b].x-p.x,S[b].y-p.y,S[b].z-p.z};F ex=dot(E,X),ey=dot(E,Y),l=hypotf(ex,ey)+1e-9f;EX[k]=ex/l;EY[k]=ey/l;} // direction de l'est sur la carte
 for(size_t k=0;k<N;k+=n)EX[k+n-1]=EX[k+n-2],EY[k+n-1]=EY[k+n-2];for(int i=0;i<n;i++)EX[i]=EX[i+n],EY[i]=EY[i+n];
 // sens des plis. Un axe n'a pas de sens : on lisse l'angle double, sinon deux flèches opposées s'annulent.
 for(size_t k=0;k<N;k++){const F e=pres(PE,LA[k],LO[k]),q=pres(PN,LA[k],LO[k]),x=e*EX[k]-q*EY[k],y=e*EY[k]+q*EX[k];AX[k]=x*x-y*y;AY[k]=2*x*y;}flou(AX,n,4*f5);flou(AY,n,4*f5);for(size_t k=0;k<N;k++){const F a=.5f*atan2f(AY[k],AX[k]);AX[k]=cosf(a);AY[k]=sinf(a);}
 // --- détail : crêtes de 21 et 11 km étirées en travers du serrage ; les plis plus larges sont déjà dans la carte à 10 km
 VF G1(N),G2(N),R1(N),R2(N);
 #pragma omp parallel for
 for(size_t k=0;k<N;k++){G1[k]=n3(S[k],30,1200,2);G2[k]=n3(S[k],17,1210,2);}
 #pragma omp parallel for schedule(dynamic,8)
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;if(AM[k]<20||z0[k]<=0){R1[k]=R2[k]=0;continue;}F a=G1[k],b=G2[k];int m=1;for(int s=-1;s<=1;s+=2){F x=i+.5f,y=j+.5f,px=0,py=0;for(int t=0;t<9*f5;t++){size_t q=(size_t)y*n+(size_t)x;F ux=-AY[q]*s,uy=-AX[q]*s;if(t&&ux*px+uy*py<0){ux=-ux;uy=-uy;}px=ux;py=uy;x+=ux;y+=uy;if(x<0||y<0||x>n-1||y>n-1)break;size_t w=(size_t)y*n+(size_t)x;a+=G1[w];b+=G2[w];m++;}}const F m5=(m+f5-1.f)/f5;a/=f5;b/=f5;R1[k]=a/powf(m5,.62f);R2[k]=b/powf(m5,.62f);}
 VF PL_I(N);
 #pragma omp parallel for schedule(dynamic,8)
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;const V3 p=S[k];F z=z0[k];const F d=DB[k];
  if(z>0){const F q=.55f+.9f*sm(-.25f,.3f,n3(p,420,1221,3));PL_I[k]=min(AM[k],1500.f)*(.25f+1.1f*sm(-.35f,.35f,n3(p,190,1222,3)))*(q*1.5f*R1[k]+(1.75f-q)*.9f*R2[k]);z+=PL_I[k]+(6+.075f*min(z,3000.f))*n3(p,44,1220,4)*2;
   const Ro s0=(Ro)CO[JC[k]].l[0].r;if((s0==GNEISS||s0==GRANITE||s0==QUARTZITE)&&CRA[k]>.35f&&fabsf(n3(p,95,1411,3)+.35f*R1[k])<.055f+.05f*n3(p,150,1410,4)){VE[k]=1;z+=70*CRA[k];} // ceintures de roches vertes, en arcs entre des dômes de gneiss
   const F c=sm(.8f,4.f,fabsf(CI[k]));if(c>0&&d<130){const F al=n3(p,120,1430,3); // faille coulissante : couloir broyé, bassins en losange, et deux failles sœurs
    z-=c*(300+420*max(0.f,al)*3)*expf(-powf(d/8,2));z+=c*240*max(0.f,-al)*3*expf(-powf((d-16)/9,2));for(F e:{38.f,82.f}){F t=d+14*n3(p,260,1431+(int)e,2)-e;z-=c*200*expf(-powf(t/5.5f,2))*sm(-.12f,.15f,n3(p,300,1440+(int)e,2));}}
   if(LG[k]>.5f)z-=70*max(0.f,n3(p,24,1310,3)-.10f)*3*sm(1200,500,z); // roche raclée : une foule de petits lacs
   z=max(z,1.5f);if(LAC[k]>-1e8f)z=min(z,LAC[k]-2);
  }else z=min(-1.f,z+(z<-2500?55:8)*n3(p,26,1240,3)*2);
  h[k]=z;}
 // --- fleuves et ravins : 2 millions d'années de plus, en gardant l'altitude moyenne de la planète
 // puits : la mer, le bord du cadre, et les lacs sans issue (l'eau s'y évapore)
 VF fi(N),Q(N);vector<int> rec(N),ord;const int DX_[8]={1,1,0,-1,-1,-1,0,1},DY_[8]={0,1,1,1,0,-1,-1,-1};F mer=0;auto puits=[&](size_t k){return h[k]<=mer||(LAC[k]>-1e8f&&PU_TS[k]);};
 {const F*q=&T[Q_*(size_t)PW*PH];for(size_t k=0;k<N;k++)if(h[k]>12){const F u=mele(LA[k],LO[k],[&](size_t a){return q[a];});if(u>250)h[k]=max(4.f,h[k]-14*log10f(u/250)-6);}} // le lit des fleuves de la planète, pour que ceux d'ici les suivent
 // chaque point est décalé au hasard dans sa maille : sur une grille régulière, les vallées s'alignent toutes nord-sud ou est-ouest
 VF JX(N),JY(N);for(size_t k=0;k<N;k++){JX[k]=.8f*(hs(k%n,k/n,1500)-.5f);JY[k]=.8f*(hs(k%n,k/n,1501)-.5f);}auto pas=[&](size_t k,size_t o){return hypotf(int(o%n)-int(k%n)+JX[o]-JX[k],int(o/n)-int(k/n)+JY[o]-JY[k])+.15f;};
 auto coule=[&](int tour){ord.clear();vector<uint8_t> vu(N);priority_queue<pair<F,int>,vector<pair<F,int>>,greater<>> T;for(size_t k=0;k<N;k++){int i=k%n,j=k/n;if(puits(k)||i<1||j<1||i>n-2||j>n-2){vu[k]=1;fi[k]=h[k];rec[k]=k;bool bord=false;if(i>0&&j>0&&i<n-1&&j<n-1)for(int e=0;e<8;e++)bord|=!puits(k+DX_[e]+DY_[e]*n);if(bord)T.push({max(h[k],mer),(int)k});}}
  while(!T.empty()){auto[z,k]=T.top();T.pop();if(rec[k]!=k)ord.push_back(k);int i=k%n,j=k/n;if(i<1||j<1||i>n-2||j>n-2)continue;for(int e=0;e<8;e++){int o=k+DX_[e]+DY_[e]*n;if(vu[o])continue;vu[o]=1;rec[o]=k;fi[o]=max(h[o],z+.02f);T.push({fi[o],o});}}
  #pragma omp parallel for
  for(size_t z=0;z<ord.size();z++){int k=ord[z];if(fi[k]-h[k]>1)continue;F b=0;int r=rec[k];for(int e=0;e<8;e++){int o=k+DX_[e]+DY_[e]*n;F s=(fi[k]-max(mer,fi[o]))/pas(k,o)*(.85f+.3f*hs(k,e,tour));if(s>b&&fi[o]<fi[k]){b=s;r=o;}}rec[k]=r;}
  for(size_t k=0;k<N;k++)Q[k]=0;for(size_t z=ord.size();z--;){int k=ord[z];Q[k]+=RU[k]*dx*dx*1e6f;if(rec[k]!=k)Q[rec[k]]+=Q[k];}};
 // les couches : la pile de la planète, bombée par les petits plis et les dômes ; une maille montre la couche qui est à sa hauteur
 VF ZS=z0,BO(N),KE(N),qs(N),AD(N);vector<int> SR(N);flou(ZS,n,3*f5);vector<uint8_t> RX(N);
 #pragma omp parallel for
 for(size_t k=0;k<N;k++)BO[k]=1.5f*PL_I[k]+(140+.05f*max(0.f,ZS[k]))*(n3(S[k],150,1450,3)*2+.15f);
 auto prof=[&](size_t k){return h[k]<=0?0:cl(ZS[k]+BO[k]-h[k]+SE[k],0,6000);};
 auto couche=[&](size_t k,F&d){const Pt&c=CO[JC[k]];int i=0;while(i<7&&d>=c.l[i].e)d-=c.l[i++].e;return i;};
 // une bande de roche se suit le long du pli : chaque maille prend la roche la plus fréquente sur 7 mailles dans ce sens
 auto affleure=[&]{
  #pragma omp parallel for
  for(size_t k=0;k<N;k++){F d=prof(k);const int i=couche(k,d);RX[k]=VE[k]?AMPHIBOLITE:CO[JC[k]].l[i].r;}
  const vector<uint8_t> a=RX;
  #pragma omp parallel for
  for(size_t k=0;k<N;k++){const int i=k%n,j=k/n;const bool pli=AM[k]>60;const F ux=pli?-AY[k]:1,uy=pli?-AX[k]:0;uint8_t v[NROCHE]={};int m=0;SR[k]=k;if(h[k]<=0)continue;for(int b=pli?0:-1;b<(pli?1:2);b++)for(int e=pli?-4*f5:-1;e<=(pli?4*f5:1);e++){const int x=cl(i+lroundf(e*ux),0,n-1),y=cl(j+lroundf(e*uy)+b,0,n-1);const size_t o=y*(size_t)n+x;if(h[o]>0&&++v[a[o]]>m){m=v[a[o]];SR[k]=o;}}RX[k]=a[SR[k]];
   const Couche&q=COUCHE[RX[k]];KE[k]=.62f*powf(q.use,1.3f)*(q.dissout?mix(.5f,q.famille==1?2.f:4.f,sm(.15f,1,PU[k])):1);}};
 const int TT=14;for(int t=0;t<TT;t++){mer=t<TT-4?0:-90; // derniers pas à mer basse : elle remonte ensuite dans les vallées
  if(t%3==0)affleure();coule(t);fill(qs.begin(),qs.end(),0.f);fill(AD.begin(),AD.end(),1.f);
  for(int k:ord){int r=rec[k];if(LAC[k]>-1e8f)continue;const F a=h[k]; // un ravin ne commence qu'avec quelques mailles d'eau, sinon les versants se hachent selon la grille
   F L=dx*1e3f*pas(k,r),E=2.2e-6f*(SE[k]>15?1.6f:KE[k])*2e5f*sqrtf(Q[k])/L*mix(.3f,1,sm(60,900,z0[k])),hr=max(mer,h[r]);E*=.12f+.88f*sm(1.5f,7,Q[k]/(RU[k]*dx*dx*1e6f+1)/f5);if(mer<0&&(a<0||SE[k]>15))E*=.15f;if(fi[k]>h[k]&&LG[k]<.3f)h[k]=mix(h[k],fi[k],.55f);h[k]=(h[k]+E*hr)/(1+E);h[k]=min(max(h[k],hr+.05f),hr+.15f*L);const F u=max(0.f,a-h[k]);qs[k]=u;SE[k]=max(0.f,SE[k]-u);}
  for(size_t z=ord.size();z--;){const int k=ord[z],r=rec[k];if(LAC[k]>-1e8f)qs[k]=0;else{const F d=min({.8f*qs[k]/AD[k]*sm(.006f,.0008f,(h[k]-max(mer,h[r]))/(dx*1e3f)),25.f,qs[k]});if(h[k]>0){h[k]+=d;SE[k]+=d;}qs[k]-=d;}qs[r]+=qs[k];AD[r]+=AD[k];} // la boue se pose où la pente tombe : fonds de vallée, éventails, plaines
  {const VF o=h;
   #pragma omp parallel for
   for(int j=1;j<n-1;j++)for(int i=1;i<n-1;i++){size_t k=j*(size_t)n+i;if(o[k]>0&&LAC[k]<-1e8f)h[k]+=(Q[k]<8*RU[k]*dx*dx*1e6f?.45f:.12f)*(.25f*(max(0.f,o[k-1])+max(0.f,o[k+1])+max(0.f,o[k-n])+max(0.f,o[k+n]))-o[k]);}} // versants : sans ce fluage, un ravin toutes les deux mailles
  {VF e(N);for(size_t k=0;k<N;k++)e[k]=z0[k]>0?z0[k]-h[k]:0;flou(e,n,2*f5);for(size_t k=0;k<N;k++)if(z0[k]>0&&LAC[k]<-1e8f)h[k]=max(1.5f,h[k]+.7f*e[k]);}}
 mer=0;coule(999);for(size_t k=0;k<N;k++)if(h[k]<=0&&h[k]>-90&&z0[k]>0)h[k]=min(h[k],-6.f);
 // fjords : la glace a creusé les vallées qui descendaient à la mer
 {VF ra(N);for(int j=1;j<n-1;j++)for(int i=1;i<n-1;i++){const size_t k=j*(size_t)n+i;for(int e=0;e<8;e++)ra[k]=max(ra[k],h[k+DX_[e]+DY_[e]*n]-h[k]);}flou(ra,n,2*f5);for(int k:ord)if(LAC[k]<-1e8f&&h[k]<700&&TP[k]<9)h[k]-=sm(9,5,TP[k])*sm(60,260,ra[k])*sm(1.5e8f,3e9f,Q[k])*420;}
 // cratères d'impact : seuls les vieux pays tranquilles les gardent
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){size_t k=j*(size_t)n+i;if(CRA[k]<.3f||h[k]<=0||LAC[k]>-1e8f)continue;const F L=1500/dx;int I=floorf(i/L),J=floorf(j/L);for(int b=-1;b<2;b++)for(int a=-1;a<2;a++)if(hs(I+a,J+b,1420+id)<.35f){const F R=mix(9,45,powf(hs(I+a,J+b,1421+id),2.6f)),q=hypotf(i-(I+a+hs(I+a,J+b,1422+id))*L,j-(J+b+hs(I+a,J+b,1423+id))*L)*dx/R;if(q<1.7f)h[k]=max(2.f,h[k]+CRA[k]*(120*expf(-powf((q-1)/.16f,2))-150*sm(1,.55f,q)+80*expf(-powf(q/.16f,2))));}}
 for(int t=0;t<2;t++){const VF o=h;for(int j=1;j<n-1;j++)for(int i=1;i<n-1;i++){const size_t k=j*(size_t)n+i;if(o[k]>0&&LAC[k]<-1e8f){const F s=.25f*(max(0.f,o[k-1])+max(0.f,o[k+1])+max(0.f,o[k-n])+max(0.f,o[k+n]))-o[k];h[k]=max(1.f,o[k]+.45f*s*sm(45,8,fabsf(s)));}}} // plaines : sans ce lissage on y voit la grille
 coule(1000);for(size_t k=0;k<N;k++)if(LAC[k]<-1e8f&&fi[k]-h[k]>5&&h[k]>0){if(LG[k]>.3f||CRA[k]>.5f)LAC[k]=fi[k];else h[k]=fi[k];}
 for(size_t k=0;k<N;k++)if(LAC[k]>-1e8f)h[k]=min(h[k],LAC[k]-1); // un lac de la planète garde son niveau
 // glace : calottes des pôles, et glaciers de montagne au-dessus de la limite des neiges
 VF IC(N);for(int s=0;s<2;s++){VF g(6*1440000);FILE*f_=fopen(s?"out/pole_sud.bin":"out/pole_nord.bin","rb");if(!f_&&zone&&*max_element(LA.begin(),LA.end(),[](F a,F b){return fabsf(a)<fabsf(b);})<.62f&&*min_element(LA.begin(),LA.end())>-.62f)continue; // loin des pôles, pas besoin d'eux
  if(!f_||fread(g.data(),4,g.size(),f_)!=g.size()){puts("pôles absents : lancer ./poles");return 1;}fclose(f_);
  #pragma omp parallel for
  for(size_t k=0;k<N;k++){F la=s?-LA[k]:LA[k];if(la<.62f)continue;F t=(PI_/2-la)*RT/10,x=cl(600+t*cosf(LO[k])-.5f,0,1198),y=cl(600+t*sinf(LO[k])-.5f,0,1198);int a=x,b=y;x-=a;y-=b;auto q=[&](int c){const F*p=&g[(c*1200+b)*(size_t)1200+a];return(p[0]*(1-x)+p[1]*x)*(1-y)+(p[1200]*(1-x)+p[1201]*x)*y;};F e=q(2);if(e>60){IC[k]=e;h[k]=max(q(1),q(3)>.5f?20.f:q(1));LAC[k]=-1e9f;}}}
 for(size_t k=0;k<N;k++)if(IC[k]==0&&h[k]>0){F nei=(TP[k]+6)/.0062f-200*min(PU[k],5.f);IC[k]=max(0.f,h[k]+250*n3(S[k],16,1330,3)-nei)*.15f;}
 for(F v:h)if(!isfinite(v)){puts("altitude invalide");return 1;}
 // accord avec la planète : même trait de côte, même altitude moyenne sur 30 km. En pleine mer (moins de 100 000 km2 de terres), trois îlots ne disent rien
 {double a=0,b=0,c=0,ta=0,e=0,m=0;VF u=h,w=z0;for(F&v:u)v=max(v,0.f);for(F&v:w)v=max(v,0.f);flou(u,n,3*f5);flou(w,n,3*f5);F fm=0;for(size_t k=0;k<N;k++){const F r=pres(Z_,LA[k],LO[k]);a+=h[k]>0&&r>0;b+=h[k]>0||r>0;c+=(h[k]>0)!=(r>0);ta+=h[k]>0;if(h[k]>0&&IC[k]<5){e+=fabsf(u[k]-w[k]);m++;}fm=max(fm,Q[k]);}
  printf("terres %.1f millions de km2, sommet %.0f m, plus grand fleuve %.0f m3/s\naccord avec la planète : côtes communes à %.1f %%, écart moyen d'altitude %.0f m sur 30 km\n",ta*dx*dx/1e6,*max_element(h.begin(),h.end()),fm/3.156e7,100*a/b,e/m);if(a/b<.9&&ta*dx*dx>1e5){puts("la plaque ne suit pas la planète");return 1;}}
 coule(1001);affleure();
 // le sol : couverture de la planète, sauf là où la pente la chasse ; alluvions et éboulis d'ici ; nature de la côte
 vector<Pt> SO(N);
 #pragma omp parallel for
 for(int j=0;j<n;j++)for(int i=0;i<n;i++){const size_t k=j*(size_t)n+i;const Pt&c=CO[JC[k]];Pt&s=SO[k];s=c;s.fal=0;s.cote=0;F pe=0;bool eau=false;for(int e=0;e<8;e++){const size_t o=cl(j+DY_[e],0,n-1)*(size_t)n+cl(i+DX_[e],0,n-1);pe=max(pe,fabsf(max(0.f,h[o])-h[k]));eau|=h[o]<=0;}pe*=f5;
  if(h[k]<=0){s.sol=h[k]<-200?ARGILE_LAC:SABLES_COTE;s.ep=max<int>(s.ep,50);continue;}
  F d=prof(SR[k]);const int a=couche(SR[k],d);for(int b=0;b<8;b++)s.l[b]=CO[JC[SR[k]]].l[min(7,a+b)];if(s.l[0].e<65535)s.l[0].e=max(1.f,s.l[0].e-d);if(VE[SR[k]])s.l[0]={AMPHIBOLITE,255,65535};const Couche&q=COUCHE[s.l[0].r];
  auto met=[&](int r,F e){s.sol=r;s.ep=min(65535.f,e*10);};const bool meuble=s.sol<NROCHE&&s.sol!=ROCHE_POURRIE&&s.sol!=LATERITE;
  if(LAC[k]>-1e8f)met(ARGILE_LAC,20);else if(SE[k]>8)met(ALLUVIONS,SE[k]);else if(pe>420)met(EBOULIS,3);else if(meuble&&(s.sol==ALLUVIONS||s.sol==SEL_GEMME||pe>(s.sol==LOESS||s.sol==MORAINE?260:110)))met(ROCHE_POURRIE,PU[k]<.2f?0:1);
  if(eau){int t=0;for(int b=-1;b<2;b++)for(int l=-1;l<2;l++){const int u=CO[idx(JC[k]%PW+l,JC[k]/PW+b)].cote;if(u==4||(!t&&u))t=u;}const F lim=q.falaise?35:55;s.cote=t==4&&h[k]<25?4:TP[k]<8&&pe>220?5:h[k]>lim&&SE[k]<8?(q.falaise?1:2):t==6?6:3;if(s.cote<3)s.fal=min(q.falaise==2?500.f:q.falaise?150.f:50.f,.25f*h[k]);if(s.cote==3)met(SABLES_COTE,8);}}
 for(size_t k=0;k<N;k++)ro[k]=SO[k].sol==ALLUVIONS||SO[k].sol==DUNES?12:SO[k].sol==SEL_GEMME?13:COUCHE[SO[k].l[0].r].famille;
 {FILE*f=fopen(("out/meso_"+(zone?string("zone"):to_string(id))+"_sol.bin").c_str(),"wb");if(!f||fwrite(SO.data(),sizeof(Pt),N,f)!=N){puts("écriture impossible : out/meso_sol");return 1;}fclose(f);}
 VF RC(rec.begin(),rec.end());VF P_(N),R_(N);for(size_t k=0;k<N;k++){P_[k]=pl[k];R_[k]=ro[k];}FILE*o=fopen(("out/meso_"+(zone?string("zone"):to_string(id))+".bin").c_str(),"wb");F hd[4]={(F)n,dx,la0*57.29578f,lo0*57.29578f};bool ok=o&&fwrite(hd,4,4,o)==4;for(VF*q:{&h,&LAC,&Q,&PU,&R_,&IC,&P_,&CV,&RC,&AX,&AY,&AM,&CI,&DB,&CRA,&TP})ok=ok&&fwrite(q->data(),4,N,o)==N;if(!ok){puts("écriture impossible : out/meso");return 1;}fclose(o);
}
