#include "geo.hpp"
#include <chrono>
static F montre(){static auto t0=chrono::steady_clock::now();return chrono::duration<F>(chrono::steady_clock::now()-t0).count();}
// --- Grille
struct Gr{int n;F dx,x0,y0;VF h,sed,Q,trav;Gr(int n_,F d,F cx,F cy):n(n_),dx(d),x0(cx-n_*d/2),y0(cy-n_*d/2),h(n_*(size_t)n_),sed(h.size()),Q(h.size()),trav(h.size()){}};
static const int DXI[8]={1,1,0,-1,-1,-1,0,1},DYI[8]={0,1,1,1,0,-1,-1,-1};static const F LL[8]={1,1.41421356f,1,1.41421356f,1,1.41421356f,1,1.41421356f};
// Point de la plaque : chaque maille est décalée au hasard, sinon les vallées des pays plats s'alignent sur la grille
static F ecart(int i,int j,int n){auto jx=[&](int k,int s){return .8f*(hs(k%n,k/n,s)-.5f);};return hypotf(j%n-i%n+jx(j,1500)-jx(i,1500),j/n-i/n+jx(j,1501)-jx(i,1501))+.15f;}
struct Flux{int n;VF fill;vector<int> rec,ord;vector<uint8_t> vu;vector<pair<F,int>> tas;Flux(int n):n(n),fill(n*(size_t)n),rec(fill.size()),vu(fill.size()){ord.reserve(fill.size());}
 // Inondation par priorité avec bacs : les mailles sont ouvertes du plus bas au plus haut
 void go(const VF&z,int tour,F alea=.35){size_t N=fill.size();fill_n(vu.begin(),N,0);ord.clear();tas.clear();auto cmp=[](const pair<F,int>&a,const pair<F,int>&b){return a.first>b.first;};
  for(int i=0;i<n;i++)for(int j:{i,(n-1)*n+i,i*n,i*n+n-1})if(!vu[j]){vu[j]=1;fill[j]=z[j];rec[j]=j;tas.push_back({z[j],j});}make_heap(tas.begin(),tas.end(),cmp);
  while(!tas.empty()){pop_heap(tas.begin(),tas.end(),cmp);auto[zi,i]=tas.back();tas.pop_back();int x=i%n,y=i/n;if(rec[i]!=i)ord.push_back(i);for(int k=0;k<8;k++){int X=x+DXI[k],Y=y+DYI[k];if((unsigned)X>=(unsigned)n||(unsigned)Y>=(unsigned)n)continue;int j=Y*n+X;if(vu[j])continue;vu[j]=1;rec[j]=i;fill[j]=max(z[j],zi+1e-3f);tas.push_back({fill[j],j});push_heap(tas.begin(),tas.end(),cmp);}}
  #pragma omp parallel for
  for(size_t o=0;o<ord.size();o++){int i=ord[o],x=i%n,y=i/n;F b=0;int r=rec[i];for(int k=0;k<8;k++){int X=x+DXI[k],Y=y+DYI[k];if((unsigned)X>=(unsigned)n||(unsigned)Y>=(unsigned)n)continue;int j=Y*n+X;F s=PT?(fill[i]-fill[j])/ecart(i,j,n)*(1+.4f*alea*(2*hs(i,k,tour)-1)):(fill[i]-fill[j])/LL[k]*(1-alea+2*alea*hs(i,k,tour));if(s>b){b=s;r=j;}}rec[i]=r;}}};
static F ec(int i,int r,int n){int d=abs(i-r);return d==1||d==n?1:1.41421356f;}
static const F PMAX[5]={1.4f,4.f,9.f,.62f,5.f};
static F pente(F f){return f<.3f?mix(.38f,.62f,f/.3f):f<.65f?mix(.62f,1.7f,(f-.3f)/.35f):mix(1.7f,11.f,(f-.65f)/.35f);} // tangente de la pente que tient la roche
static F Kf(F f){return mix(1.f,.09f,sm(.05f,.95f,f));}
static VF inflow;
// Mémoire de la géologie, par maille : recalculée seulement quand le sol a bougé d'un tiers de maille. bru : bruit fixe de la pente limite.
static vector<Col> COL;static VF BRU;static const void*DE=nullptr;
static void memoire(const Gr&g){bool neuf=DE!=&g;if(neuf){COL.assign(g.h.size(),Col{-1e9f});BRU.resize(g.h.size());DE=&g;}F seuil=cl(.35f*g.dx,.5f,8);
 #pragma omp parallel for schedule(dynamic,16)
 for(int y=0;y<g.n;y++)for(int x=0;x<g.n;x++){size_t i=y*(size_t)g.n+x;F X=g.x0+x*g.dx,Y=g.y0+y*g.dx;if(neuf)BRU[i]=1+.38f*fb(X/(g.dx*7),Y/(g.dx*7),SD+95,3);if(fabsf(g.h[i]-COL[i].z)>seuil)COL[i]=colonne(X,Y,g.h[i],g.dx);}}
static void drain(Gr&g,Flux&f){fill(g.Q.begin(),g.Q.end(),0);F a=g.dx*g.dx;if(inflow.size()==g.Q.size())g.Q=inflow;for(size_t q=f.ord.size();q--;){int i=f.ord[q];g.Q[i]+=a;g.Q[f.rec[i]]+=g.Q[i];}}
static void pas(Gr&g,Flux&f,F dt,F K0,F up,F kd,int t,F Ac,bool fixe){int n=g.n;f.go(g.h,t);drain(g,f);memoire(g);
 for(int i:f.ord){int r=f.rec[i];if(!fixe)g.h[i]+=up;F&h=g.h[i];if(f.fill[i]>h)h=f.fill[i];F hr=g.h[r];if(h<=hr)continue;F L=(PT?ecart(i,r,n):ec(i,r,n))*g.dx,q=max(0.f,g.Q[i]-Ac);
  F s0=tient(COL[i],h-.4f*g.dx);F E=K0*Kf(s0)*dt*sqrtf(q)/L;F hn=(h+E*hr)/(1+E);h=hn;
  // pente limite envers tous les voisins plus bas : pas de facettes le long de la grille
  F p=pente(tient(COL[i],mix(hr,h,.35f)))*BRU[i];int X=i%n,Y=i/n;F m=1e9;for(int k=0;k<8;k++){int xx=X+DXI[k],yy=Y+DYI[k];if((unsigned)xx>=(unsigned)n||(unsigned)yy>=(unsigned)n)continue;int j=yy*n+xx;if(f.fill[j]<f.fill[i])m=min(m,g.h[j]+p*LL[k]*g.dx);}if(h>m)h=mix(h,m,.7f);}
 if(kd>0){static VF d;d.assign(g.h.size(),0);for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){int i=y*n+x;F gx=(g.h[i+1]-g.h[i-1])/(2*g.dx),gy=(g.h[i+n]-g.h[i-n])/(2*g.dx),S=hypotf(gx,gy);if(S>1.1f)continue;F l=(g.h[i-1]+g.h[i+1]+g.h[i-n]+g.h[i+n])*.25f-g.h[i];d[i]=min(.24f,kd/(1-min(.8f,S*S*.8f)))*l;}for(size_t i=0;i<d.size();i++)g.h[i]+=d[i];}}
static F cub(F a,F b,F c,F d,F t){return b+.5f*t*(c-a+t*(2*a-5*b+4*c-d+t*(3*(b-c)+d-a)));}
static F lire(const Gr&g,const VF&a,F x,F y){F X=cl((x-g.x0)/g.dx,1,g.n-2.01f),Y=cl((y-g.y0)/g.dx,1,g.n-2.01f);int i=X,j=Y;F u=X-i,v=Y-j,r[4];for(int k=0;k<4;k++){const F*p=&a[min(g.n-1,j-1+k)*(size_t)g.n+i-1];r[k]=cub(p[0],p[1],p[2],p[3],u);}return cub(r[0],r[1],r[2],r[3],v);}
// passe à la grille plus fine : interpolation, irrégularités à la nouvelle échelle, débits qui entrent par les bords
static void affine(const Gr&a,Flux&fa,Gr&b,F bruit){for(int y=0;y<b.n;y++)for(int x=0;x<b.n;x++){F X=b.x0+x*b.dx,Y=b.y0+y*b.dx;size_t i=y*(size_t)b.n+x;b.h[i]=lire(a,a.h,X,Y);F e=1.5f*a.dx;F g=hypotf(lire(a,a.h,X+e,Y)-lire(a,a.h,X-e,Y),lire(a,a.h,X,Y+e)-lire(a,a.h,X,Y-e))/(2*e);b.h[i]+=bruit*cl(g+.02f,0,1.2f)*(a.dx*1.1f*fb(X/(a.dx*3.5f),Y/(a.dx*3.5f),SD+40+(int)a.dx,4));}
 inflow.assign(b.h.size(),0);for(int i:fa.ord){int r=fa.rec[i];auto in=[&](int c,int&bx,int&by){bx=lroundf((a.x0+(c%a.n)*a.dx-b.x0)/b.dx);by=lroundf((a.y0+(c/a.n)*a.dx-b.y0)/b.dx);return bx>1&&by>1&&bx<b.n-2&&by<b.n-2;};int x,y,X,Y;if(in(i,x,y)||!in(r,X,Y)||a.Q[i]<4*a.dx*a.dx)continue;int R=ceilf(a.dx/b.dx),m=-1;for(int v=-R;v<=R;v++)for(int u=-R;u<=R;u++){int p=min(b.n-3,max(2,X+u)),q=min(b.n-3,max(2,Y+v));int j=q*b.n+p;if(m<0||b.h[j]<b.h[m])m=j;}inflow[m]+=a.Q[i];}}
static bool meuble(int u){return u>=ALLU;}static VF MRQ; // matière posée en surface, par maille : laves, cendres, sol meuble ; -1 : la roche
static void ombre(const Gr&g,const char*nom,int m){int s=max(1,g.n/m),w=g.n/s;vector<uint8_t> o(w*w*3);for(int y=1;y<w-1;y++)for(int x=1;x<w-1;x++){size_t i=y*s*(size_t)g.n+x*s;F gx=(g.h[i+1]-g.h[i-1])/(2*g.dx),gy=(g.h[i+g.n]-g.h[i-g.n])/(2*g.dx),l=1/sqrtf(1+gx*gx+gy*gy),sh=max(.08f,(.55f*gx+.45f*gy+.7f)*l);F X=g.x0+x*s*g.dx,Y=g.y0+y*s*g.dx;int k=idx(prof(X,Y,g.h[i]-g.sed[i]-1));F c[3]={150,140,125};if(k>=0&&k<(int)unite.size()){for(int e=0;e<3;e++)c[e]=330*sqrtf(RO[unite[k]].c[e])*(.75f+.3f*force_[k]);int uf=0;if(filon(X,Y,g.h[i],uf)<g.dx*.5f)for(int e=0;e<3;e++)c[e]=330*sqrtf(RO[uf].c[e]);}if(g.sed[i]>.4f){c[0]=175;c[1]=168;c[2]=150;}if(MRQ.size()==g.h.size()&&meuble(MRQ[i])&&g.sed[i]>.1f)for(int e=0;e<3;e++)c[e]=300*sqrtf(RO[(int)MRQ[i]].c[e]);for(int e=0;e<3;e++)o[(y*w+x)*3+e]=cl(c[e]*sh*1.25f,0,255);}
 FILE*f=fopen(nom,"wb");fprintf(f,"P6 %d %d 255\n",w,w);fwrite(o.data(),1,o.size(),f);fclose(f);}
static void stat(const Gr&g,const char*t){F a=1e9,b=-1e9;for(F v:g.h){a=min(a,v);b=max(b,v);}printf("%-14s %.0f à %.0f m   (%.0f s)\n",t,a,b,montre());fflush(stdout);}
static void garde(const char*n,Gr&g,VF&in){FILE*f=fopen(n,"wb");F h[4]={(F)g.n,g.dx,g.x0,g.y0};fwrite(h,4,4,f);fwrite(g.h.data(),4,g.h.size(),f);fwrite(in.data(),4,in.size(),f);fclose(f);}
static Gr reprend(const char*n,VF&in){FILE*f=fopen(n,"rb");F h[4];if(!f||fread(h,4,4,f)!=4){puts("étape précédente absente");exit(1);}Gr g(h[0],h[1],h[2]+h[0]*h[1]/2,h[3]+h[0]*h[1]/2);in.resize(g.h.size());if(fread(g.h.data(),4,g.h.size(),f)!=g.h.size()||fread(in.data(),4,in.size(),f)!=in.size())exit(1);fclose(f);return g;}
// Lacs : là où le glacier a surcreusé la roche. La profondeur est gardée à 16 m, puis recreusée dans les grilles fines.
static VF LK;static F lkx,lky;static F lac(F x,F y){if(LK.empty())return 0;x=cl((x-lkx)/16,1,1021.9f);y=cl((y-lky)/16,1,1021.9f);int i=x,j=y;F r[4];for(int k=0;k<4;k++){const F*p=&LK[(j-1+k)*1024+i-1];r[k]=cub(p[0],p[1],p[2],p[3],x-i);}return max(0.f,cub(r[0],r[1],r[2],r[3],y-j));}
// Composantes d'un seul tenant où ok(i) est vrai ; f reçoit la liste des mailles
template<class O,class Fn>static void taches(int n,O ok,Fn f){vector<uint8_t> vu(n*(size_t)n);vector<int> L;for(int s=0;s<n*n;s++){if(vu[s]||!ok(s))continue;L={s};vu[s]=1;for(size_t q=0;q<L.size();q++){int i=L[q],x=i%n,y=i/n;for(int k=0;k<8;k+=2){int X=x+DXI[k],Y=y+DYI[k];if((unsigned)X>=(unsigned)n||(unsigned)Y>=(unsigned)n)continue;int j=Y*n+X;if(!vu[j]&&ok(j)){vu[j]=1;L.push_back(j);}}}f(L);}}
static void litFond(VF&glace){FILE*f=fopen((dossier()+"fond.bin").c_str(),"rb");F h[4];const size_t N=1024*1024;glace.resize(N);LK.resize(N);if(!f||fread(h,4,4,f)!=4||fseek(f,4*N,SEEK_CUR)||fread(glace.data(),4,N,f)!=N||fread(LK.data(),4,N,f)!=N){puts("fond.bin illisible : relancer l'étape 0");exit(1);}fclose(f);lkx=h[2];lky=h[3];}
static VF niveau(Gr&g,Flux&f){VF w(g.h.size(),-1e9f);if(SITE<2)return w;const VF H0=g.h;VF P(g.h.size());
 #pragma omp parallel for
 for(int y=0;y<g.n;y++)for(int x=0;x<g.n;x++){F X=g.x0+x*g.dx,Y=g.y0+y*g.dx,p=lac(X,Y);P[y*(size_t)g.n+x]=p>.05f?p*(1+.35f*fb(X/45,Y/45,SD+800,3))+1.7f*fb(X/62,Y/62,SD+801,4):0;}
 // un niveau par cuvette : celui de ses rives basses ; le fond est creusé dessous, l'éboulis qui descend dans l'eau reste
 taches(g.n,[&](int i){return P[i]>.2f;},[&](vector<int>&L){if(L.size()*g.dx*g.dx<1500)return;VF q;for(int i:L)q.push_back(g.h[i]);nth_element(q.begin(),q.begin()+q.size()/4,q.end());F nv=q[q.size()/4];for(int i:L)if(g.sed[i]<2.5f)g.h[i]=min(g.h[i],nv-P[i]);});
 // la rive rejoint le fond en pente, sans marche verticale ; une vraie paroi au bord de l'eau garde sa raideur
 {const int n=g.n;for(int s=0;s<4;s++)for(int b=1;b<n-1;b++)for(int a=1;a<n-1;a++){int i=(s&2?n-1-b:b)*n+(s&1?n-1-a:a);for(int e=0;e<8;e++){int j=i+DXI[e]+DYI[e]*n;F L=LL[e]*g.dx,pm=max(.7f,(H0[i]-H0[j])/L);if(H0[j]-g.h[j]>.05f)g.h[i]=min(g.h[i],max(H0[i]-5,g.h[j]+pm*L));}}}
 f.go(g.h,8000,0);for(size_t i=0;i<w.size();i++){F X=g.x0+(i%g.n)*g.dx,Y=g.y0+(i/g.n)*g.dx;if(f.fill[i]-g.h[i]>.05f&&lac(X,Y)>.02f)w[i]=f.fill[i];}return w;}
// SOL MEUBLE du pays (alluvions, dunes, lœss, moraine, roche pourrie…) : il tapisse les pentes douces, la roche reste nue sur les raides.
// Il comble les creux et, sur les pentes, prend la place de la roche du dessus. Les dunes ont leur propre relief.
static VF GLC;static VF lisse_(const Gr&,F);
// DUNES : le vent des deux saisons et la réserve de sable décident du type (Wasson et Hyde 1983). Même sens toute l'année : barkhanes si le sable manque,
// dunes transversales s'il abonde. Deux sens : dunes longitudinales, étirées entre les deux. Sens opposés et beaucoup de sable : dunes en étoile.
// Rend la hauteur de sable (m) ; s : réserve, de 0 (sol nu) à 1 (tout est couvert). Les faces sous le vent sont à l'angle du sable, 32 degrés.
enum{BARK,TRANS,LONG_,ETOI};static int typeDune(){const F R=hypotf(PO.v[0]+PO.v[2],PO.v[1]+PO.v[3])*.5f;return R>.80f?TRANS:R>.35f||PO.ep<65?LONG_:ETOI;}
static F reserve(F X,F Y){return cl(PO.ep/75+.75f*fb(X/5200,Y/5200,SD+950,3),.04f,1);} // la réserve de sable varie sur quelques kilomètres
static F dune(F X,F Y,F s,F dx){const int ty=typeDune();F u0=PO.v[0]+PO.v[2],u1=PO.v[1]+PO.v[3];if(hypotf(u0,u1)<.05f){u0=-PO.v[1];u1=PO.v[0];}const F l=hypotf(u0,u1);u0/=l;u1/=l;const F a=X*u0+Y*u1,b=-X*u1+Y*u0,tr=.62f;F z=0;auto res=[&](F p,F o){return reserve(p*u0-o*u1,p*u1+o*u0);}; // a : sous le vent, b : en travers
 if(ty==TRANS){
  if(s>.35f){const F w=sm(.35f,.75f,s);for(int k=0;k<2;k++){const F L=k?52:mix(190,360,hs(SD,2,951)),H=.055f*L,c=1-H/tr/L;if(L<5*dx)continue;const F q=a/L+(k?.5f:.75f)*fb(b/(L*2.4f),a/(L*6),SD+953+k,3),f=q-floorf(q),mo=.25f+.75f*sm(-.4f,.2f,fb(b/(L*2.f),q*.9f,SD+957+k,2));z+=w*H*(k?.8f:1)*mo*(f<c?powf(f/c,1.3f):(1-f)/(1-c));}}
  // barkhanes : croissants séparés, les cornes sous le vent, là où le sable manque
  const F w=1-sm(.45f,.7f,s);if(w>0)for(int ec=0;ec<2;ec++){const F C=ec?120:330;const int I=floorf(a/C),J=floorf(b/C);for(int j=-1;j<2;j++)for(int i=-1;i<2;i++){const int p=I+i,o=J+j;if(hs(p,o,SD+960+ec)>.15f+1.1f*res((p+.5f)*C,(o+.5f)*C))continue;const F W=C*mix(.32f,.72f,hs(p,o,SD+962+ec)),H=.10f*W;if(W<8*dx)continue;const F x=(a-(p+.5f+.5f*(hs(p,o,SD+964+ec)-.5f))*C)/W,y=(b-(o+.5f+.5f*(hs(p,o,SD+966+ec)-.5f))*C)/W*(1+.12f*(hs(p,o,SD+968)-.5f)*x);
    F h=H*(1-powf(x/(x>0?1.f:.65f),2)-4*y*y);if(h<=0)continue;const F d=.5f-hypotf(x-.60f,y);if(d>0)h=min(h,max(0.f,h-tr*W*d));z=max(z,w*h);}}}
 else if(ty==LONG_){ // crêtes parallèles au vent moyen, droites sur des kilomètres, qui se rejoignent en fourche ; couloirs presque nus
  const F L=mix(320,620,hs(SD,3,951)),q=b/L+.75f*fb(a/(L*7),b/(L*1.6f),SD+970,3)+.05f*sinf(a/(L*.55f)+3*fb(a/2200,b/2200,SD+971,2)),f=q-floorf(q),H=.055f*L,D=H/.42f/L,e=fabsf(f-.5f),mo=.35f+.65f*sm(-.45f,.1f,fb(a/(L*4),floorf(q)*7.3f,SD+972,3));z=sm(.05f,.4f,s)*H*mo*max(0.f,1-powf(e/D,1.15f));}
 else{ // étoiles : une pyramide de sable, trois à cinq bras, une crête vive sur chacun
  const F C=950;const int I=floorf(a/C),J=floorf(b/C);for(int j=-1;j<2;j++)for(int i=-1;i<2;i++){const int p=I+i,o=J+j;if(hs(p,o,SD+980)>.35f+res((p+.5f)*C,(o+.5f)*C))continue;const F R=C*mix(.38f,.62f,hs(p,o,SD+981)),H=.16f*R,x=a-(p+.5f+.55f*(hs(p,o,SD+982)-.5f))*C,y=b-(o+.5f+.55f*(hs(p,o,SD+983)-.5f))*C,d=hypotf(x,y)/R;if(d>=1)continue;const int nb=3+3*hs(p,o,SD+984);
    const F t=atan2f(y,x)+1.1f*d*(hs(p,o,SD+985)-.5f)+.25f*fb(x/160,y/160,SD+986,2),g=6.2832f/nb,k=t/g+hs(p,o,SD+987),e=fabsf(k-floorf(k)-.5f)*g*d*R; // distance à la crête du bras
    z=max(z,min(H*powf(1-d,1.25f),max(0.f,H*powf(1-d,.85f)-.5f*e)));}
  z=max(z,s*2.5f*(1+fb(a/90,b/90,SD+988,3)));}
 return max(0.f,z);}

static void couverture(Gr&g){if(!PT)return;const int n=g.n,e=max(1,int(24/g.dx));if(MRQ.size()!=g.h.size())MRQ.assign(g.h.size(),-1);const F ep=max(.4f,PO.ep);const VF m=lisse_(g,350);
 // le dépôt comble d'abord les creux : quelques mètres d'alluvions, ou tout le sable et tout le limon du pays
 if(!VOL){const F T=PO.sol>=0&&PO.sol!=POUR&&PO.sol!=MORA&&PO.sol!=LATE?max(3.f,ep):3;for(size_t i=0;i<g.h.size();i++)g.h[i]+=.85f*cl(m[i]-g.h[i],0,PO.sol==DUNE?T*sm(.2f,.7f,reserve(g.x0+(i%n)*g.dx,g.y0+(i/n)*g.dx)):T)*(1-sm(0,.5f,lac(g.x0+(i%n)*g.dx,g.y0+(i/n)*g.dx)));}
 const VF h0=g.h;
 static const F PENTE[NRO-ALLU]={.07f,.42f,.34f,.45f,.05f,.10f,.06f,.55f,.45f}; // pente (tangente) au-delà de laquelle chaque sol s'en va
 #pragma omp parallel for schedule(dynamic,16)
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){const size_t i=y*(size_t)n+x;if(g.sed[i]>.15f||MRQ[i]>=0||(VOL&&jeune(g.x0+x*g.dx,g.y0+y*g.dx)))continue;auto H=[&](int a,int b){return h0[(size_t)min(n-1,max(0,b))*n+min(n-1,max(0,a))];};const F X=g.x0+x*g.dx,Y=g.y0+y*g.dx;if(lac(X,Y)>.02f)continue;
  const F p=hypotf(H(x+e,y)-H(x-e,y),H(x,y+e)-H(x,y-e))/(2*e*g.dx),b=fb(X/90,Y/90,SD+950,4),u=cl((X-lkx)/16,0,1022.f),v=cl((Y-lky)/16,0,1022.f),gl=GLC.empty()?0:GLC[(size_t)v*1024+(size_t)u];
  int c=-1;F t=0;auto met=[&](int k,F ep_){const F w=ep_*sm(PENTE[k-ALLU],.55f*PENTE[k-ALLU],p+.25f*PENTE[k-ALLU]*b);if(w>t){t=w;c=k;}};
  if(PO.sol>=0){const int r=idx(prof(X,Y,h0[i]-1));const bool ka=r>=0&&r<(int)unite.size()&&RO[unite[r]].lap>=.6f;if(!ka||b>.10f||PO.sol!=POUR)met(PO.sol,PO.sol==DUNE?ep:ep*(1+.6f*b));} // sur le calcaire, la terre ne reste que par poches
  if(gl>h0[i]+4&&b>-.12f)met(MORA,mix(1,9,sm(-.12f,.5f,b)));if(PO.sol!=DUNE&&h0[i]<m[i]-.2f)met(ALLU,max(3.f,ep));
  if(PO.sol==DUNE&&c==DUNE){const F s=reserve(X,Y),z=dune(X,Y,s,g.dx)*min(1.f,t/ep);t=min(t,z+ep*sm(.45f,.7f,s));g.h[i]+=z;} // là où le sable manque, la roche reste nue entre les dunes
  if(t<.25f)continue;g.sed[i]=t;MRQ[i]=c;
}}
// ÉBOULIS : les parois lâchent des pierres ; elles suivent la pente et s'arrêtent sous l'angle de repos. Les couloirs concentrent les chutes : cônes.
static void eboulis(Gr&d,Flux&fd){const int n=d.n;const F dx=d.dx,rep=tanf(36.f*M_PI/180),abo=SITE>=2?4.f:SITE==1?2.f:1;VF lache(d.h.size());
 #pragma omp parallel for schedule(dynamic,16)
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){size_t i=y*(size_t)n+x;F X=d.x0+x*dx,Y=d.y0+y*dx,f=dur(prof(X,Y,d.h[i]-1));lache[i]=abo*(f>.5f?1.f+3*frac(X,Y,d.h[i],dx):.25f);}
 for(int k=0;k<30;k++){fd.go(d.h,6000+k,.6f);VF fl(d.h.size());for(size_t z=fd.ord.size();z--;){int i=fd.ord[z],r=fd.rec[i];F L=ec(i,r,n)*dx,p=(d.h[i]-d.h[r])/L;
   if(d.sed[i]<.15f&&p>1.2f)fl[i]+=.9f*min(p,5.f)*lache[i];
   if(fl[i]>0){F place=d.h[r]+rep*L-d.h[i];if(p<rep&&place>0){F m=min({fl[i],place*.6f,1.6f*dx});d.sed[i]+=m;d.h[i]+=m;fl[i]-=m;}if(p<.30f)fl[i]*=.9f;if(r!=i)fl[r]+=fl[i];}}
   for(int s=0;s<4;s++)for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){int xx=s&1?n-1-x:x,yy=s&2?n-1-y:y,i=yy*n+xx;if(d.sed[i]<.02f)continue;F m=rep;int r=-1,kk=0;for(int e=0;e<8;e++){int j=i+DXI[e]+DYI[e]*n;F p=(d.h[i]-d.h[j])/(LL[e]*dx);if(p>m){m=p;r=j;kk=e;}}if(r<0)continue;F q=min(d.sed[i],(d.h[i]-d.h[r]-rep*LL[kk]*dx)*.45f);d.sed[i]-=q;d.h[i]-=q;d.sed[r]+=q;d.h[r]+=q;}}couverture(d);}
// VIRES : dans un versant, la roche dure se tient en falaise et la roche tendre recule en replat. On garde la pente moyenne du versant ;
// chaque couche y prend une largeur selon sa force (cotangente de sa pente), ce qui donne un profil en escalier.
static void vires(Gr&g){if(!ORD&&!VOL)return;const int m=force_.size(),L=130/DZ;static VF NV;if(NV.empty()){VF c(m),U(m);for(int i=0;i<m;i++){F f=0;for(int k=-2;k<=2;k++)f+=force_[min(m-1,max(0,i+k))]/5;c[i]=mix(1.5f,.12f,sm(.33f,.78f,f));}
  vector<double> S(m+1);for(int i=0;i<m;i++)S[i+1]=S[i]+c[i];double u=0;for(int i=0;i<m;i++){int a=max(0,i-L),b=min(m,i+L);u+=c[i]/((S[b]-S[a])/(b-a));U[i]=u*DZ;} // position dans le versant, à pente moyenne constante
  // la dérive lente est retirée : une couche ne s'éloigne pas de son altitude de plus de quelques dizaines de mètres
  VF D(m);for(int i=0;i<m;i++)D[i]=U[i]-i*DZ;vector<double> T(m+1);for(int i=0;i<m;i++)T[i+1]=T[i]+D[i];for(int i=0;i<m;i++){int a=max(0,i-2*L),b=min(m,i+2*L);U[i]-=(T[b]-T[a])/(b-a);if(i)U[i]=max(U[i],U[i-1]+1e-4f);}
  NV.resize(m);for(int i=0,j=0;i<m;i++){while(j<m-1&&U[j]<i*DZ)j++;NV[i]=j*DZ;}}
 const int n=g.n;const int e=max(1,int(24/g.dx));
 // les rainures d'une maille, tracées par le ruissellement dans la pente, deviendraient des tuyaux d'orgue sur la falaise : lissées à 6 m près
 {VF t=g.h;for(int k=0;k<int(130/(g.dx*g.dx))+1;k++){
  #pragma omp parallel for
  for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){size_t i=y*(size_t)n+x;const VF&h=g.h;F s=hypotf(h[i+1]-h[i-1],h[i+n]-h[i-n])/(2*g.dx);t[i]=h[i]+sm(.5f,.9f,s)*(.125f*(h[i-1]+h[i+1]+h[i-n]+h[i+n])-.5f*h[i]);}
  g.h.swap(t);}}
 const VF h0=g.h;
 #pragma omp parallel for schedule(dynamic,16)
 for(int y=e;y<n-e;y++)for(int x=e;x<n-e;x++){size_t i=y*(size_t)n+x;F p=hypotf(h0[i+e]-h0[i-e],h0[i+e*(size_t)n]-h0[i-e*(size_t)n])/(2*e*g.dx),w=sm(.45f,.95f,p);if(w<=0)continue;F d=prof(g.x0+x*g.dx,g.y0+y*g.dx,h0[i]);int k=d/DZ;if(k<0||k>=m-1)continue;F a=NV[k]+(d/DZ-k)*(NV[k+1]-NV[k]);g.h[i]+=w*(d-a);}}
// COULÉES : la lave suit la plus grande pente, s'étale et s'épaissit là où le terrain s'aplatit, puis fige. Gardées comme des lignes,
// elles sont redessinées à chaque échelle avec leur volume : talus raides, levées latérales, chenal en creux, rides arquées, front en lobe.
struct Cou{vector<array<F,4>> p;};static vector<Cou> COU;
static void pose(Gr&g,const Cou&c,const VF&hs_){const int n=g.n;const F dx=g.dx;F a0=1e9,b0=1e9,a1=-1e9,b1=-1e9;for(auto&q:c.p){a0=min(a0,q[0]-q[2]*1.2f);a1=max(a1,q[0]+q[2]*1.2f);b0=min(b0,q[1]-q[2]*1.2f);b1=max(b1,q[1]+q[2]*1.2f);}
 int i0=cl((a0-g.x0)/dx,1,n-2),i1=cl((a1-g.x0)/dx,1,n-2),j0=cl((b0-g.y0)/dx,1,n-2),j1=cl((b1-g.y0)/dx,1,n-2);if(i1<=i0||j1<=j0)return;const int w=i1-i0+1,m=j1-j0+1;VF Q(w*(size_t)m,9),S(Q.size()),T(Q.size());F s=0;
 for(size_t k=0;k+1<c.p.size();k++){auto&A=c.p[k];auto&B=c.p[k+1];F ux=B[0]-A[0],uy=B[1]-A[1],L=hypotf(ux,uy)+1e-3f,R=max(A[2],B[2])*1.15f;int x0=max(i0,(int)((min(A[0],B[0])-R-g.x0)/dx)),x1=min(i1,(int)((max(A[0],B[0])+R-g.x0)/dx)+1),y0=max(j0,(int)((min(A[1],B[1])-R-g.y0)/dx)),y1=min(j1,(int)((max(A[1],B[1])+R-g.y0)/dx)+1);
  for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){F X=g.x0+x*dx-A[0],Y=g.y0+y*dx-A[1],t=cl((X*ux+Y*uy)/(L*L),0,1),d=hypotf(X-t*ux,Y-t*uy),W=mix(A[2],B[2],t),q=d/W;size_t i=(y-j0)*(size_t)w+x-i0;if(q<Q[i]){Q[i]=q;S[i]=s+t*L;T[i]=mix(A[3],B[3],t);}}s+=L;}
 #pragma omp parallel for
 for(int y=j0;y<=j1;y++)for(int x=i0;x<=i1;x++){size_t i=(y-j0)*(size_t)w+x-i0,k=y*(size_t)n+x;F X=g.x0+x*dx,Y=g.y0+y*dx,q=Q[i]*(1+.38f*fb(X/48,Y/48,SD+520,6));if(q>=1||T[i]<=0)continue;F e=T[i],bo=sm(1,.80f,q),lev=.16f*expf(-powf((q-.74f)/.11f,2)),ch=-.24f*sm(.62f,.40f,q);
  F ri=e>9?.10f*sinf(6.2831853f*(S[i]+90*q*q+14*fb(X/40,Y/40,SD+521,2))/mix(14,46,min(1.f,e/40)))*sm(.72f,.45f,q):0,bl=.10f*fb(X/11,Y/11,SD+522,4)+.13f*fb(X/34,Y/34,SD+523,3);F t=e*bo*(.92f+lev+ch+(dx<9?ri+bl*1.5f:0));t=max(t,.3f);g.h[k]=mix(g.h[k],hs_[k],.85f*bo)+t;g.sed[k]=max(g.sed[k],t);if(t>1)MRQ[k]=LAVE;}}
static VF lisse_(const Gr&g,F ray){VF v=g.h,t(v.size());const int n=g.n,R=max(1,int(ray/g.dx));for(int ax=0;ax<2;ax++){const int p=ax?n:1,q=ax?1:n;
 #pragma omp parallel for
 for(int j=0;j<n;j++){double s=0;auto at=[&](int i){return v[(size_t)j*q+(size_t)min(n-1,max(0,i))*p];};for(int i=-R;i<=R;i++)s+=at(i);for(int i=0;i<n;i++){t[(size_t)j*q+(size_t)i*p]=s/(2*R+1);s+=at(i+R+1)-at(i-R);}}v.swap(t);}return v;}
// Le volcan jeune est posé après l'érosion : cône à peine raviné, cratère, puis scories et coulées
// posé avant les dernières érosions : c'est l'eau qui creuse ses ravines
static void cone(Gr&g){for(int y=0;y<g.n;y++)for(int x=0;x<g.n;x++){F X=g.x0+x*g.dx,Y=g.y0+y*g.dx,d=hypotf(X-VO.x1,Y-VO.y1),b=atan2f(Y-VO.y1,X-VO.x1)+.3f*fb(X/420,Y/420,SD+534,4),e=env1(X,Y)-120*sm(VO.R1*1.5f,VO.R1*2.4f,d)-15*sm(250,800,d)*(1-sm(0,.2f,fabsf(fb(5*cosf(b),5*sinf(b),SD+530,3))));if(d>VO.R1*2.4f||(hypotf(X,Y)>rcal(X,Y)*1.6f&&ouvre(X,Y)<.12f))continue;F&h=g.h[y*(size_t)g.n+x];F t=h-e;h=.5f*(h+e+sqrtf(t*t+400))-10*expf(-fabsf(t)/40);}}
static void volcan(Gr&g,bool trace){if(!VOL)return;const int n=g.n;const F dx=g.dx;MRQ.assign(g.h.size(),-1);vires(g);
 #pragma omp parallel for
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){size_t k=y*(size_t)n+x;F X=g.x0+x*dx,Y=g.y0+y*dx;if(jeune(X,Y)&&g.h[k]>env1(X,Y)-7){F a=atan2f(Y-VO.y1,X-VO.x1)+.30f*fb(X/420,Y/420,SD+534,4),m=fb(5*cosf(a)+X/900,5*sinf(a)+Y/900,SD+536,5);MRQ[k]=m>.26f?SCOR:m<-.18f?LAVE:CEND;g.sed[k]=max(g.sed[k],1.2f);} // peau de cendre et de scories, percée par les ravines
  // cratère : paroi à pic dans les couches, éboulis, fond plat ; le bord s'abaisse du côté de la brèche
  F cx=X-VO.x1,cy=Y-VO.y1,r=hypotf(cx,cy),a=atan2f(cy,cx),R=VO.r1*(1+.20f*fb(1.9f*cosf(a)+3,1.9f*sinf(a)+3,SD+531,6)+.05f*fb(14*cosf(a),14*sinf(a),SD+537,3));if(r<R*1.3f){if(r<R)MRQ[k]=-1,g.sed[k]=0;F q=r/R*(1+.10f*fb(X/28,Y/28,SD+538,3)),z1=env1(VO.x1+VO.r1,VO.y1),bord=z1+(16*fb(3*cosf(a),3*sinf(a),SD+532,3)-52*ouvre(cx,cy))*sm(.42f,.95f,q);
    F c=q<.42f?bord-VO.p1+5*fb(X/40,Y/40,SD+533,3):q<.74f?bord-VO.p1*mix(1.f,.60f,(q-.42f)/.32f):q<1?bord-VO.p1*.60f*(1-sm(.74f,1.f,q)):bord+(q-1)*R*-.45f;g.h[k]=q<1?c:min(g.h[k],max(c,g.h[k]-60));}}
 // cônes de scories : tas de lapilli à 32°, hauteur = 0,18 fois la base et cratère = 0,40 fois la base (Porter 1972, Wood 1980), cratère en coupe, souvent égueulé
 for(auto&c:VO.sc){F Rb=c.h/.62f,rt=Rb*.40f;int i0=cl((c.x-Rb*1.2f-g.x0)/dx,0,n-1),i1=cl((c.x+Rb*1.2f-g.x0)/dx,0,n-1),j0=cl((c.y-Rb*1.2f-g.y0)/dx,0,n-1),j1=cl((c.y+Rb*1.2f-g.y0)/dx,0,n-1);if(i1<=i0||j1<=j0)continue;F eg=6.28f*hs(c.x,c.y,SD+540);
  for(int y=j0;y<=j1;y++)for(int x=i0;x<=i1;x++){size_t k=y*(size_t)n+x;F X=g.x0+x*dx-c.x,Y=g.y0+y*dx-c.y,a=atan2f(Y,X),d=hypotf(X,Y)*(1+.10f*fb(1.6f*cosf(a)+c.h,1.6f*sinf(a),SD+541,3)),t=(Rb-max(d,rt))*.62f;if(t<=0)continue;if(d<rt)t*=1-.62f*(1-powf(d/rt,1.6f));F e=remainderf(a-eg,6.2831853f);if(d<rt*2.2f)t-=.50f*c.h*expf(-powf(e/.42f,2))*sm(rt*2.2f,rt*.8f,d);t=max(0.f,t+.9f*fb((X+c.x)/14,(Y+c.y)/14,SD+542,3)*sm(0,6,t));g.h[k]+=t;g.sed[k]+=t;if(t>.6f)MRQ[k]=SCOR;}}
 string nom=dossier()+"coulees.bin";if(trace){COU.clear();const int NB=13;for(int c=0;c<NB;c++){F x,y;if(c%4==0||VO.sc.empty()){F a=VO.br+(hs(c,1,SD+550)-.5f)*1.9f,R=VO.r1*(c%8?1.12f:2.2f);x=VO.x1+R*cosf(a);y=VO.y1+R*sinf(a);}else{auto&s=VO.sc[(c-1-c/4)%VO.sc.size()];F a=6.28f*hs(s.x,s.y,SD+540),R=s.h/.62f*.95f;x=s.x+R*cosf(a);y=s.y+R*sinf(a);}
   const F Lt=mix(2200,8000,hs(c,3,SD+550)),wo=mix(60,120,hs(c,4,SD+550));VF l=lisse_(g,60);size_t tr=0;F X0=x,Y0=y,DX=0,DY=0;for(int lob=0;lob<3;lob++){ // un chenal étroit en haut, puis le front se divise en lobes épais
   Cou co;F vx=DX,vy=DY,s=0,Lm=Lt;if(lob){auto&T=COU[tr].p;size_t i=T.size()*(lob==1?.70f:.82f);if(T.size()<70||i+4>=T.size())break;x=T[i][0];y=T[i][1];F ux=T[i+3][0]-x,uy=T[i+3][1]-y,v=hypotf(ux,uy)+1e-3f,k=lob==1?.8f:-.8f;vx=(ux*cosf(k)-uy*sinf(k))/v;vy=(ux*sinf(k)+uy*cosf(k))/v;s=.70f*Lt;}else{x=X0;y=Y0;}
   F zp=1e9;while(s<Lm){if(x<g.x0+80||y<g.y0+80||x>g.x0+(n-6)*dx||y>g.y0+(n-6)*dx)break;F e=40,gx=(lire(g,l,x+e,y)-lire(g,l,x-e,y))/(2*e),gy=(lire(g,l,x,y+e)-lire(g,l,x,y-e))/(2*e),p=hypotf(gx,gy)+1e-4f;F z=lire(g,l,x,y);if(p<.012f||z>zp+7)break;zp=min(zp,z);F er=.30f*fb(x/170,y/170,SD+551+c,3),in=lob?.86f:.62f;vx=in*vx-(1-in)*gx/p-er*gy/p;vy=in*vy-(1-in)*gy/p+er*gx/p;F v=hypotf(vx,vy)+1e-4f;vx/=v;vy/=v;F f=s/Lm,T=cl(3.2f/(p+.05f),8,42)*mix(.75f,1.15f,f),W=wo*mix(.50f,1.5f,f*f)*cl(.17f/(p+.06f),.6f,1.9f);co.p.push_back({x,y,W,T});x+=20*vx;y+=20*vy;s+=20;}
   if(co.p.size()<12)break;size_t m=co.p.size();for(size_t i=0;i<m;i++){F rs=(m-1-i)*20.f/max(30.f,co.p[m-1][2]);if(rs<1)co.p[i][2]*=sqrtf(max(.02f,1-powf(1-rs,2)));}if(lob)for(size_t i=0;i<9;i++){co.p[i][3]*=(i+1)*.1f;co.p[i][2]*=.5f+.05f*i;}for(int t=0;t<40;t++)for(size_t i=1;i+1<m;i++)for(int k=t<12?0:2;k<4;k++)co.p[i][k]=.5f*co.p[i][k]+.25f*(co.p[i-1][k]+co.p[i+1][k]);
   pose(g,co,l);if(!lob)tr=COU.size();COU.push_back(co);}}
  FILE*f=fopen(nom.c_str(),"wb");int m=COU.size();fwrite(&m,4,1,f);for(auto&c:COU){int k=c.p.size();fwrite(&k,4,1,f);fwrite(c.p.data(),16,k,f);}fclose(f);F L=0;for(auto&c:COU)L+=c.p.size()*.02f;printf("coulées : %d, %.0f km en tout\n",m,L);return;}
 if(COU.empty()){FILE*f=fopen(nom.c_str(),"rb");int m=0;if(!f||fread(&m,4,1,f)!=1){puts("coulees.bin absent : relancer l'étape 0");exit(1);}COU.resize(m);for(auto&c:COU){int k;if(fread(&k,4,1,f)!=1)exit(1);c.p.resize(k);if((int)fread(c.p.data(),16,k,f)!=k)exit(1);}fclose(f);}
 for(auto&c:COU){VF l=lisse_(g,40);pose(g,c,l);}}
// KARST : l'eau ne coule pas sur le calcaire, elle s'y enfonce par les fractures et les élargit. Couloirs, entonnoirs (dolines) et puits à neige,
// tous posés sur les mêmes fractures. Repéré en mètres vrais ; une grille ne reçoit que les formes plus larges que sa maille.
static void karst(Gr&g){if(!ORD)return;const int n=g.n;const F dx=g.dx;const VF h0=g.h;
 #pragma omp parallel for schedule(dynamic,16)
 for(int y=2;y<n-2;y++)for(int x=2;x<n-2;x++){size_t i=y*(size_t)n+x;const int e=max(1,int(8/dx));if(x<e||y<e||x>=n-e||y>=n-e||g.sed[i]>.3f)continue;F X=g.x0+x*dx,Y=g.y0+y*dx,p=hypotf(h0[i+e]-h0[i-e],h0[i+e*n]-h0[i-e*n])/(2*e*dx);if(p>1.1f)continue;
  int k=idx(prof(X,Y,h0[i]-1));if(k<0||k>=(int)unite.size()||RO[unite[k]].lap<.9f)continue;const F pl=1-sm(.5f,1.1f,p);F cr=0;
  // couloirs : deux familles de fractures élargies, larges de 1 à 5 m, qui s'ouvrent et se ferment
  for(int f=0;f<2;f++){const F a=f?1.75f:.35f,pas=f?31:23;F c=cosf(a),s=sinf(a),u=(X*c+Y*s+22*fb(X/190,Y/190,SD+900+f,2)+4*fb(X/38,Y/38,SD+906+f,3))/pas,v=-X*s+Y*c;for(int q=floorf(u)-1;q<=floorf(u)+1;q++){F w=mix(.4f,2.6f,powf(hs(q,f,SD+902),1.8f))*sm(-.12f,.25f,fb(v/45,q*3.7f,SD+904+f,2));if(w<.45f*dx)continue;F d=fabsf(u-(q+.5f+.7f*(hs(q,f,SD+903)-.5f)))*pas;cr=max(cr,(1-sm(w-.2f,w+.45f*dx+.25f,d))*mix(2.5f,11,hs(q,f,SD+905))*min(1.f,w/1.2f));}}
  // dolines : entonnoirs elliptiques, un peu allongés sur la fracture ; un puits à parois droites au fond d'une sur quatre
  for(int ec=0;ec<2;ec++){const F L=ec?58:190;int I=floorf(X/L),J=floorf(Y/L);for(int b=-1;b<2;b++)for(int a=-1;a<2;a++){if(hs(I+a,J+b,SD+910+ec)>(ec?.42f:.38f))continue;F X0=(I+a+.2f+.6f*hs(I+a,J+b,SD+912+ec))*L,Y0=(J+b+.2f+.6f*hs(I+a,J+b,SD+914+ec))*L,R=L*mix(.10f,.30f,hs(I+a,J+b,SD+916+ec)),ux=X-X0,uy=Y-Y0,t=hs(I+a,J+b,SD+918)<.5f?.35f:1.75f,p1=ux*cosf(t)+uy*sinf(t),p2=-ux*sinf(t)+uy*cosf(t),d=hypotf(p1*1.25f,p2*.8f)*(1+.28f*fb(X/(R*.7f),Y/(R*.7f),SD+920,3));if(R<2*dx)continue;
    if(d<R)cr=max(cr,R*.62f*powf(1-d/R,ec?.75f:1.15f));if(ec&&hs(I+a,J+b,SD+922)<.3f){F r=mix(2.2f,5.5f,hs(I+a,J+b,SD+923));if(r>1.5f*dx)cr=max(cr,mix(12,30,hs(I+a,J+b,SD+924))*(1-sm(r-.6f,r+.6f,d)));}}}
  g.h[i]-=pl*cr;}}
// roche d'origine : l'éboulis garde celle de la paroi qui l'a nourri
static VF origine(Gr&d,Flux&fd){VF src(d.h.size());
 #pragma omp parallel for
 for(int y=0;y<d.n;y++)for(int x=0;x<d.n;x++){size_t i=y*(size_t)d.n+x;F X=d.x0+x*d.dx,Y=d.y0+y*d.dx,z=d.h[i]-d.sed[i];int k=idx(prof(X,Y,z)),u=unite[min(max(k,0),(int)unite.size()-1)],uf=0;if(filon(X,Y,z,uf)<0)u=uf;src[i]=u;}
 if(MRQ.size()==src.size())for(size_t i=0;i<src.size();i++)if(MRQ[i]>=0&&(!meuble(MRQ[i])||d.sed[i]>.05f))src[i]=MRQ[i];
 fd.go(d.h,7000,.2f);inflow.clear();drain(d,fd);for(size_t z=fd.ord.size();z--;){int i=fd.ord[z],r=fd.rec[i];if(d.sed[r]>.25f&&(MRQ.size()!=src.size()||MRQ[r]<0)){F v=(d.sed[i]>.25f?d.trav[i]:0)+ec(i,r,d.n)*d.dx;if(v>d.trav[r]){d.trav[r]=v;if(r!=i)src[r]=src[i];}}}return src;}
// h, éboulis, trajet, débit, profondeur géologique, fracture, roche d'origine, niveau du lac (-1e9 : à sec)
static void ecris(const char*nom,Gr&d,const VF&src,const VF&eau){FILE*f=fopen(nom,"wb");F hd[4]={(F)d.n,d.dx,d.x0,d.y0};fwrite(hd,4,4,f);for(VF*v:{&d.h,&d.sed,&d.trav,&d.Q})fwrite(v->data(),4,v->size(),f);VF s(d.h.size()),q(d.h.size());
 #pragma omp parallel for
 for(int y=0;y<d.n;y++)for(int x=0;x<d.n;x++){size_t i=y*(size_t)d.n+x;F X=d.x0+x*d.dx,Y=d.y0+y*d.dx;s[i]=prof(X,Y,d.h[i]-d.sed[i]);q[i]=frac(X,Y,d.h[i],d.dx);}
 for(const VF*v:{(const VF*)&s,(const VF*)&q,&src,&eau})fwrite(v->data(),4,v->size(),f);fclose(f);}
// RECUL DES PAROIS : le gel ronge le pied de la paroi, qui recule en restant raide et laisse un glacis à l'angle d'éboulis.
// Deux parois qui se rejoignent font une crête en lame ; la roche fracturée recule plus vite : couloirs, brèches, gendarmes.
static void recul(Gr&g,int nk,int graine){const int n=g.n;const F dx=g.dx;for(int k=0;k<nk;k++){memoire(g);const VF h0=g.h;VF P(h0.size()),pm(h0.size());vector<int> J(h0.size());
  #pragma omp parallel for schedule(dynamic,16)
  for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){int i=y*n+x,j=i;F p=0;for(int e=0;e<8;e++){int q=i+DXI[e]+DYI[e]*n;F t=(h0[i]-h0[q])/(LL[e]*dx);if(t>p){p=t;j=q;}}P[i]=p;J[i]=j;F X=g.x0+x*dx,Y=g.y0+y*dx,f=tient(COL[i],h0[i]);pm[i]=(1.05f+2.3f*sm(.35f,.9f,f))*(1+.30f*fb(X/(dx*5),Y/(dx*5),SD+850,3));}
  for(int y=2;y<n-2;y++)for(int x=2;x<n-2;x++){int i=y*n+x;if(P[i]<.85f||P[J[i]]>.82f)continue;F fr=(1-COL[i].k)/.55f;F X=g.x0+x*dx,Y=g.y0+y*dx;if(.5f+.9f*fb(X/(dx*9),Y/(dx*9),graine+k/3*7,2)>.30f+.8f*fr+.3f*(1-tient(COL[i],h0[i])))continue;g.h[i]=min(g.h[i],h0[J[i]]+.70f*ec(i,J[i],n)*dx);}
  // un chicot isolé, dégagé sur cinq côtés ou plus, s'écroule au niveau de ses voisins
  {const VF h1=g.h;for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){int i=y*n+x,c=0;F m=0;for(int e=0;e<8;e++){F q=h1[i+DXI[e]+DYI[e]*n];c+=h1[i]-q>.45f*dx*LL[e];m+=q/8;}if(c>=5)g.h[i]=m;}}
  for(int s=0;s<4;s++)for(int b=1;b<n-1;b++)for(int a=1;a<n-1;a++){int i=(s&2?n-1-b:b)*n+(s&1?n-1-a:a);for(int e=0;e<8;e++)g.h[i]=min(g.h[i],g.h[i+DXI[e]+DYI[e]*n]+pm[i]*LL[e]*dx);}}}
// Un chicot de quelques mailles, plus haut que tout l'anneau qui l'entoure, s'écroule. Une crête sort toujours de l'anneau quelque part.
static void ebarbe(Gr&g,int nk,int R0=2,int R1=4){const int n=g.n;for(int k=0;k<nk;k++)for(int R=R0;R<=R1;R+=max(1,R0/2)){const VF h=g.h;
  #pragma omp parallel for
  for(int y=R;y<n-R;y++)for(int x=R;x<n-R;x++){int i=y*n+x;F a=-1e9,m=0;int c=0;for(int q=-R;q<=R;q++)for(int p=-R;p<=R;p+=(abs(q)==R?1:2*R)){F v=h[i+q*n+p];a=max(a,v);m+=v;c++;}if(h[i]>a+.12f*R*g.dx)g.h[i]=min(h[i],.5f*(a+m/c)+.12f*R*g.dx);}}}
// AIGUILLES : sur les crêtes, des fractures verticales isolent des tours. L'eau et le gel les vident en brèches et en cheminées ;
// il reste les tours, chacune à sa hauteur. Repéré en mètres vrais : même dessin à 4 m et à 1 m.
static void tours(Gr&g,F LU,F LV,F hmax,int gr,F elan=1.3f,F seuil=.62f){const int n=g.n;const F dx=g.dx;const int R=lroundf(LU*1.5f/dx);VF m=g.h,t(m.size());for(int k=0;k<2;k++){ // moyenne glissante, ligne puis colonne, deux fois
  for(int ax=0;ax<2;ax++){const int pi=ax?n:1,pj=ax?1:n;
   #pragma omp parallel for
   for(int j=0;j<n;j++){double s=0;auto at=[&](int i){return m[(size_t)j*pj+(size_t)min(n-1,max(0,i))*pi];};for(int i=-R;i<=R;i++)s+=at(i);for(int i=0;i<n;i++){t[(size_t)j*pj+(size_t)i*pi]=s/(2*R+1);s+=at(i+R+1)-at(i-R);}}m.swap(t);}}
 #pragma omp parallel for schedule(dynamic,16)
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){size_t i=y*(size_t)n+x;F e=g.h[i]-m[i];if(e<3)continue;F X=g.x0+x*dx,Y=g.y0+y*dx,wx=LV*.45f*fb(X/LU,Y/LU,gr,4),wy=LV*.45f*fb(X/LU+9,Y/LU,gr+1,4),c=cosf(.5f),s=sinf(.5f),u=((X+wx)*c+(Y+wy)*s)/LU,v=(-(X+wx)*s+(Y+wy)*c)/LV;
  int a=floorf(u),b=floorf(v),ia=0,ib=0;F d1=9,d2=9;for(int q=-1;q<3;q++)for(int p=-1;p<3;p++){F du=u-(a+p+.12f+.76f*hs(a+p,b+q,gr+2)),dv=v-(b+q+.12f+.76f*hs(a+p,b+q,gr+3)),d=hypotf(du*LU,dv*LV);if(d<d1||d1==9){if(d1<9)d2=min(d2,d1);d1=d;ia=a+p;ib=b+q;}else d2=min(d2,d);}
  F bord=.5f*(d2-d1),zo=sm(-.15f,.2f,fb(X/(LU*4.5f),Y/(LU*4.5f),gr+4,2)),pro=(LV>70?sm(16,46,e)*sm(-.45f,-.1f,2*zo-1+fb(X/300,Y/300,gr+9,2)):sm(LV*.35f,LV*.85f,e)*zo),H=hs(ia,ib,gr+5);
  // une tour sur trois dépasse : parois presque droites, sommet cassé en biais ; entre les tours, brèche ou cheminée
  F br=1-sm(.4f,LV*.16f,bord),t=max(0.f,H-seuil)/(1-seuil),pan=4*fb(X/9,Y/9,gr+8,3)*LV/30;
  F haut=t>0?min(hmax,elan*e)*(LV>70?.25f+.75f*t:.35f+.65f*t)*(LV>70?.60f*sm(LV*.07f,LV*.19f,bord)+.40f*sqrtf(cl((bord-LV*.12f)/(LV*.30f),0,1)):elan>2?.50f*sm(.5f,LV*.10f,bord)+.50f*cl((bord-LV*.08f)/(LV*.30f),0,1):.86f*sm(.5f,LV*.13f,bord)+.14f*sm(LV*.13f,LV*.4f,bord))+pan*sm(0,.3f,t)*sm(1,4,bord):0;
  g.h[i]+=pro*(haut-min(e,hmax)*(.75f*br*(.4f+.6f*hs(ia+ib,ia-ib,gr+6))+.30f*(1-H)*(t>0?0:1)));}}
static void aiguilles(Gr&g){if(SITE==2){tours(g,34,15,22,SD+870);return;} // Néouvielle : dents de scie
 tours(g,120,84,165,SD+880,2.6f,.45f);tours(g,64,48,95,SD+870,2.6f,.60f);tours(g,30,19,26,SD+890);} // flèches effilées, puis gendarmes
// Au bord d'une grille fine, le relief rejoint celui de la grille plus large : pas de marche ni de trou entre deux niveaux de détail.
static void raccord(Gr&g,const string&nom,F marge){FILE*f=fopen(nom.c_str(),"rb");F q[4];if(!f||fread(q,4,4,f)!=4){puts("raccord impossible : relancer l'étape 0");exit(1);}const int m=q[0];VF H(m*(size_t)m);if(fread(H.data(),4,H.size(),f)!=H.size())exit(1);fclose(f);
 #pragma omp parallel for
 for(int y=0;y<g.n;y++)for(int x=0;x<g.n;x++){F b=min(min(x,y),min(g.n-1-x,g.n-1-y))*g.dx;if(b>=marge)continue;F u=cl((g.x0+x*g.dx-q[2])/q[1],0,m-1.01f),v=cl((g.y0+y*g.dx-q[3])/q[1],0,m-1.01f);int i=u,j=v;u-=i;v-=j;const F*p=&H[j*(size_t)m+i];F h=(p[0]*(1-u)+p[1]*u)*(1-v)+(p[m]*(1-u)+p[m+1]*u)*v;size_t k=y*(size_t)g.n+x;g.h[k]=mix(h,g.h[k],sm(0,marge,b));}}
// on préfère un cadre où affleurent plusieurs roches
static F varie(const int*nu){int t=0,k=0;for(int i=0;i<NRO;i++)t+=nu[i];if(SITE==1)return .1f+.9f*nu[RHYO]/max(1,t);if(SITE==2){F r=(nu[CORN]+nu[MARB]+nu[SCHI])/(F)max(1,t);r=4*r*(1-r);return .05f+.95f*r*r;}for(int i=0;i<NRO;i++)k+=nu[i]>.05f*t;return .35f+.65f*min(1.f,(k-1)/3.f);}
// Ordessa : on cherche un canyon sous un plateau, donc beaucoup de replats dans le quart le plus haut du cadre
static F plateau(const Gr&g,int x,int y,int R,F bas,F haut){if(!ORD)return 1;int k=0,t=0,q=max(1,int(16/g.dx));for(int v=-R;v<=R;v+=max(1,R/12))for(int u=-R;u<=R;u+=max(1,R/12)){size_t i=(y+v)*(size_t)g.n+x+u;t++;if(g.h[i]<bas+.72f*(haut-bas))continue;k+=hypotf(g.h[i+q]-g.h[i-q],g.h[i+q*g.n]-g.h[i-q*g.n])/(2*q*g.dx)<.45f;}return .03f+.97f*min(1.f,k/(.30f*t));}
// cadre d'un point de la plaque : on préfère voir la faille coulissante, s'il y en a une
static F presDe(F x,F y){return FC.empty()?1:.35f+.65f*expf(-powf(dCo(FC[0],x,y)/900,2));}
int main(int ac,char**av){int et=ac>1?atoi(av[1]):0; // étape à relancer : 0 tout, 2 à partir de 4 m, 3 à partir de 1 m
 init(ac>2?atoi(av[2]):0);string O=dossier();for(auto m:{"lointain","moyen","relief"})remove((O+"brut_"+m+".bin").c_str());if(et)litCadre(); // à l'étape 0, repartir sans l'ancien cadre : même entrée, même résultat
 F lx=0,ly=0;const int ND=1537;
 if(et<2){
 Gr a(512,64,0,0);Flux fa(512);for(int y=0;y<512;y++)for(int x=0;x<512;x++)a.h[y*512+x]=760+90*fb(x/30.f,y/30.f,SD+50,6)+x*.35f;
 // point de la plaque : la forme large vient du méso ; l'érosion creuse ensuite les vallées jusqu'au niveau des bords
 VF CIB;F bas=0,K1=1;if(PT){Gr m(9,5000,0,0);m.x0=m.y0=-20000;m.h.assign(PO.M,PO.M+81);bas=1e9;CIB.resize(a.h.size());const F am=min(900.f,PO.ampl);for(int y=0;y<512;y++)for(int x=0;x<512;x++){F X=a.x0+x*64,Y=a.y0+y*64,e=min({x,y,511-x,511-y})/70.f,v=lire(m,m.h,X,Y);v+=mix(-.45f,.55f,sm(0,1,e))*am+(12+.22f*am)*fb(x/46.f,y/46.f,SD+51,5);v=max(v,4.f);if(VOL){F r=hypotf(X,Y),R=rcal(X,Y);v=min(v,VO.zb+90*fb(X/1500,Y/1500,SD+513,4));F e=env0(X,Y),o=ouvre(X,Y);if(r<R||(o>.05f&&r<R*3))e=mix(e,min(e,fond_(X,Y)),r<R?1:o*sm(R*3,R*1.1f,r));v=max(v,e);v+=o*sm(2000,3500,r)*sm(9500,6500,r)*55*max(0.f,fb(X/300,Y/300,SD+514,3));} // brèche, et buttes de l'avalanche qui l'a ouverte
   CIB[y*512+x]=v;bas=min(bas,v);}
  for(size_t i=0;i<a.h.size();i++)a.h[i]=VOL?CIB[i]+6*fb((i%512)/4.f,(i/512)/4.f,SD+50,5):bas+.10f*(CIB[i]-bas)+25*fb((i%512)/30.f,(i/512)/30.f,SD+50,6);K1=cl(sqrtf(PO.pluie),.45f,1.5f)*(VOL?.55f:1);
  inflow.assign(a.h.size(),0);}
 if(!PT)inflow.clear();int M=VOL?26:110;F gx=0,gy=0;for(int t=0;t<M;t++){F u=t<M*.7f?1650.f/(M*.7f):2;F K0=5.5e-6f*K1;if(PT){ // rivières venues d'amont : elles entrent au plus bas du bord, là où la plaque les fait passer
   if(t%10==0){fill(inflow.begin(),inflow.end(),0);for(auto&r:PO.riv){int X=cl((r.x-a.x0)/64,3,508),Y=cl((r.y-a.y0)/64,3,508);int d[4]={X,511-X,Y,511-Y},k=min_element(d,d+4)-d,b=-1;for(int u=-36;u<=36;u++){int xx=k==0?2:k==1?509:min(508,max(3,X+u)),yy=k==2?2:k==3?509:min(508,max(3,Y+u)),i=yy*512+xx;if(b<0||a.h[i]<a.h[b])b=i;}inflow[b]+=r.q;}}
   // le pays glisse le long de la faille pendant que l'érosion le creuse : vallées et crêtes finissent décalées
   if(!VOL&&!FC.empty()&&t<M*.75f){const Co&f=FC[0];F v=-f.rej/(M*.75f)/64;gx+=f.s*v;gy-=f.c*v;int sx=gx,sy=gy;if(sx||sy){gx-=sx;gy-=sy;const VF o=a.h;for(int y=1;y<511;y++)for(int x=1;x<511;x++)if(dCo(f,a.x0+x*64,a.y0+y*64)>0)a.h[y*512+x]=o[min(511,max(0,y-sy))*512+min(511,max(0,x-sx))];}}}
  for(int i=0;i<512;i++)for(int j:{i*512,i*512+511,i,511*512+i})a.h[j]+=0;VF up(0);
  // le soulèvement est plus fort au cœur de la chaîne ; sur la plaque, un ravin demande quelques mailles d'eau
  for(int y=0;y<512;y++)for(int x=0;x<512;x++){if(VOL)continue;if(PT){size_t i=y*512+x;a.h[i]+=t<M*.7f?.92f*(CIB[i]-bas)/(M*.7f)*(min({x,y,511-x,511-y})<1?1:1.35f):.6f;continue;}F e=min({x,y,511-x,511-y})/90.f;a.h[y*512+x]+=u*sm(0,1,e)*(.75f+.5f*vn(x/120.f,y/120.f,SD+60));}pas(a,fa,20000,K0,0,PT?.18f:.12f,t,PT?2.5e4f:0,true);}
 stat(a,"32 km, 64 m");ombre(a,(O+"r0.ppm").c_str(),512);
 if(PT)inflow.clear();
 // choix du cadre : là où la paroi est la plus forte, avec du calcaire en haut et de la marne en bas
 F bx=0,by=0,bs=-1,a_x=0,a_y=0;for(int y=130;y<382;y+=4)for(int x=130;x<382;x+=4){F mi=1e9,ma=-1e9,s=0;int nu[NRO]={};for(int v=-24;v<=24;v+=4)for(int u=-24;u<=24;u+=4){int i=(y+v)*512+x+u;F h=a.h[i];mi=min(mi,h);ma=max(ma,h);int k=idx(prof(a.x0+(x+u)*64,a.y0+(y+v)*64,h-2));if(k>=0&&k<(int)unite.size()){s+=dureU(unite[k])?1:0;nu[unite[k]]++;}}s/=169;if(PT){a_x=a.x0+x*64;a_y=a.y0+y*64;}F v=(PT?(ma-mi)*presDe(a_x,a_y):(ma-mi)*varie(nu)*plateau(a,x,y,24,mi,ma))*(SITE||ORD?1:1-2.4f*fabsf(s-.45f));if(v>bs){bs=v;bx=a.x0+x*64;by=a.y0+y*64;}}
 if(VOL){bx=.45f*VO.rc*cosf(VO.br);by=.45f*VO.rc*sinf(VO.br);}printf("cadre %.0f %.0f, dénivelé pondéré %.0f\n",bx,by,bs);
 {FILE*f=fopen((O+"cadre.txt").c_str(),"w");fprintf(f,"%f %f\n",bx,by);fclose(f);}litCadre();
 // B : 16 km à 16 m, puis glaciers (dernier âge froid) dans les vallées hautes
 Gr b(1024,16,bx,by);Flux fb_(1024);affine(a,fa,b,1);for(int t=0;t<46;t++)pas(b,fb_,2200,5.5e-6f*K1,0,.10f,1000+t,1500,true);stat(b,"16 km, 16 m");
 VF haut(b.h.size(),0);{VF ice(b.h.size());F ela=PT?PO.neiges-mix(900,1500,PO.craton):ORD?1850:SITE>=2?2120:SITE?1750:2000;vector<int>&o=fb_.ord;for(int k=0;k<34;k++){VF s=b.h;for(size_t i=0;i<s.size();i++)s[i]+=ice[i]*.8f;fb_.go(s,2000+k,.12f);VF q(s.size());for(size_t z=o.size();z--;){int i=o[z];q[i]=max(0.f,q[i]+cl((s[i]-ela)*.006f,-10,1.1f)*256);q[fb_.rec[i]]+=q[i];}
   VF low(s.size(),1e9f);fill(ice.begin(),ice.end(),0);for(int i:o){if(q[i]<6e4f)continue;int j=i;F L=0;for(int e=0;e<12&&fb_.rec[j]!=j;e++){L+=ec(j,fb_.rec[j],1024)*16;j=fb_.rec[j];}F sl=cl((s[i]-s[j])/(L+1),.03f,.7f),W=cl(3.1f*powf(q[i],.35f),40,1100),T=min(330.f,powf(q[i]/W/(2.15e-5f*sl*sl*sl),.2f)),v=q[i]/(W*T);F d=dur(prof(b.x0+(i%1024)*16,b.y0+(i/1024)*16,b.h[i]-3));F er=min(9.f,.11f*v*mix(1.5f,.55f,d)),R=W/32;int m=ceilf(R),X=i%1024,Y=i/1024;
     for(int y=-m;y<=m;y++)for(int x=-m;x<=m;x++){int xx=X+x,yy=Y+y;if(xx<1||yy<1||xx>1022||yy>1022)continue;F g=hypotf(x,y)/R;if(g>1)continue;int c=yy*1024+xx;F g3=g*g*g,z=b.h[i]-er+g3*g*T*1.15f;low[c]=min(low[c],z);ice[c]=max(ice[c],min(T*1.1f,b.h[i]+T-g3*T*.25f-b.h[c]));}}
   for(size_t i=0;i<low.size();i++)if(low[i]<b.h[i])b.h[i]=max(low[i],b.h[i]-7);for(size_t i=0;i<ice.size();i++)if(ice[i]>5)haut[i]=max(haut[i],b.h[i]+ice[i]);}}
 GLC=haut;if(alpin()){recul(b,14,SD+860);ebarbe(b,2);}
 fb_.go(b.h,2999,0);LK.assign(b.h.size(),0);lkx=b.x0;lky=b.y0;if(SITE>=2){VF p(LK.size());for(size_t i=0;i<p.size();i++)p[i]=fb_.fill[i]-b.h[i];int nl=0,na=0;
  // les grandes cuvettes se sont comblées : il ne reste d'eau qu'au plus creux, 28 ha au plus
  taches(1024,[&](int i){return p[i]>1.5f;},[&](vector<int>&L){if(L.size()<6)return;VF q;for(int i:L)q.push_back(p[i]);sort(q.rbegin(),q.rend());F s0=q.size()>1100?q[1100]:1.f;nl++;for(int i:L){LK[i]=min(32.f,2.2f*max(0.f,p[i]-s0));na+=LK[i]>0;}});
  for(int k=0;k<3;k++){VF t=LK;for(int y=1;y<1023;y++)for(int x=1;x<1023;x++){int i=y*1024+x;LK[i]=.4f*t[i]+.1f*(t[i-1]+t[i+1]+t[i-1024]+t[i+1024])+.05f*(t[i-1025]+t[i-1023]+t[i+1023]+t[i+1025]);}}
  printf("lacs glaciaires : %d, %.2f km2\n",nl,na*256e-6);}
 stat(b,"glaciers");if(VOL)cone(b);for(int t=0;t<14;t++)pas(b,fb_,900,5.5e-6f,0,.08f,3000+t,3000,true);ombre(b,(O+"r1.ppm").c_str(),1024);
 // version complète à 16 m pour l'horizon : éboulis, lacs et roche d'origine
 {Gr e=b;Flux fe(1024);const VF inf=inflow;vires(e);volcan(e,true);eboulis(e,fe);karst(e);VF w=niveau(e,fe),o=origine(e,fe);ecris((O+"lointain.bin").c_str(),e,o,w);inflow=inf;}

 // C : 4 km à 4 m, puis D : 2 km à 1 m
 lx=bx;ly=by;{F m=-1;for(int y=200;y<824;y+=6)for(int x=200;x<824;x+=6){F a0=1e9,a1=-1e9;int cal=0,n=0,nu[NRO]={};for(int v=-40;v<=40;v+=5)for(int u=-40;u<=40;u+=5){int i=(y+v)*1024+x+u;a0=min(a0,b.h[i]);a1=max(a1,b.h[i]);int k=idx(prof(b.x0+(x+u)*16,b.y0+(y+v)*16,b.h[i]-2));if(k>=0&&k<(int)unite.size())nu[unite[k]]++;n++;cal+=k>=0&&k<(int)unite.size()&&dureU(unite[k]);}F c=cal/(F)n,v=(a1-a0)*(PT?presDe(b.x0+x*16,b.y0+y*16):varie(nu)*plateau(b,x,y,40,a0,a1))*(SITE||ORD?1:1-1.6f*fabsf(c-.5f));if(SITE>=2){int l=0;for(int v=-36;v<=36;v+=3)for(int u=-36;u<=36;u+=3)l+=LK[(y+v)*1024+x+u]>.5f&&b.h[(y+v)*1024+x+u]> (PT?-1e9f:1550.f);v*=.45f+.55f*min(1.f,l/30.f);}if(v>m){m=v;lx=b.x0+x*16;ly=b.y0+y*16;}}if(VOL){lx=VO.x1+500*cosf(VO.br);ly=VO.y1+500*sinf(VO.br);}printf("paroi : %.0f %.0f (%.0f)\n",lx,ly,m);}
 if(HAUT){lx=1936;ly=-6672;} // site 4 : cadré sur la langue du glacier
 fb_.go(b.h,1);drain(b,fb_);Gr c0(1025,4,lx,ly);affine(b,fb_,c0,1);garde((O+"c0.bin").c_str(),c0,inflow);{FILE*f=fopen((O+"fond.bin").c_str(),"wb");F hb[4]={1024,16,b.x0,b.y0};fwrite(hb,4,4,f);fwrite(b.h.data(),4,b.h.size(),f);fwrite(haut.data(),4,haut.size(),f);fwrite(LK.data(),4,LK.size(),f);fclose(f);}}
 VF glace;litFond(glace);GLC=glace;MRQ.clear();
 if(et<3){Gr c=reprend((O+"c0.bin").c_str(),inflow);Flux fc(1025);
 // roches moutonnées : sous l'ancienne glace, la roche dure reste en bosses rabotées
 if(SITE>=2){const VF h0=c.h;
 #pragma omp parallel for
 for(int y=2;y<1023;y++)for(int x=2;x<1023;x++){size_t i=y*1025+x;F X=c.x0+x*4,Y=c.y0+y*4,g=hypotf(h0[i+2]-h0[i-2],h0[i+2050]-h0[i-2050])/16;F u=cl((X-lkx)/16,0,1022.9f),v=cl((Y-lky)/16,0,1022.9f);int a=u,b=v;u-=a;v-=b;const F*q=&glace[b*1024+a];F e=(q[0]*(1-u)+q[1]*u)*(1-v)+(q[1024]*(1-u)+q[1025]*u)*v-h0[i],m=sm(10,50,e)*sm(1.1f,.6f,g)*(1-sm(.5f,3,lac(X,Y)));if(m>0){F n1=fb(X/85,Y/85,SD+810,2),n2=fb(X/31,Y/31,SD+811,2);c.h[i]+=m*(24*(.45f-fabsf(n1))+9*(.4f-fabsf(n2)));}}}lx=c.x0+2050;ly=c.y0+2050;for(int t=0;t<45;t++)pas(c,fc,560,6e-6f,0,.10f,4000+t,200,true);if(alpin()){recul(c,26,SD+861);ebarbe(c,3);}stat(c,"4 km, 4 m");ombre(c,(O+"r2.ppm").c_str(),1025);
 {FILE*f=fopen((O+"c1.bin").c_str(),"wb");F h[4]={1025,4,c.x0,c.y0};fwrite(h,4,4,f);fwrite(c.h.data(),4,c.h.size(),f);VF q(c.h.size());
 #pragma omp parallel for
 for(size_t i=0;i<q.size();i++)q[i]=prof(c.x0+(i%1025)*4,c.y0+(i/1025)*4,c.h[i]);fwrite(q.data(),4,q.size(),f);fclose(f);}
 // cadre fin : une paroi avec sa base, centrée
 F m=-1;for(int y=200;y<824;y+=8)for(int x=200;x<824;x+=8){F a0=1e9,a1=-1e9;int cal=0,n=0,nu[NRO]={};for(int v=-180;v<=180;v+=18)for(int u=-180;u<=180;u+=18){int i=(y+v)*1025+x+u;a0=min(a0,c.h[i]);a1=max(a1,c.h[i]);int k=idx(prof(c.x0+(x+u)*4,c.y0+(y+v)*4,c.h[i]-2));if(k>=0&&k<(int)unite.size())nu[unite[k]]++;n++;cal+=k>=0&&k<(int)unite.size()&&dureU(unite[k]);}F q=cal/(F)n,v=(a1-a0)*(PT?presDe(c.x0+x*4,c.y0+y*4):varie(nu)*plateau(c,x,y,180,a0,a1))*(SITE||ORD?1:1-2.2f*fabsf(q-.42f));if(SITE==1){int l=0,t=0;for(int v=-170;v<=170;v+=12)for(int u=-170;u<=170;u+=12){auto H=[&](int p,int r){return c.h[min(1024,max(0,y+v+r))*1025+min(1024,max(0,x+u+p))];};F m=0;for(int k=0;k<8;k++)m+=H(lroundf(45*cosf(k*.785f)),lroundf(45*sinf(k*.785f)))/8;l+=H(0,0)-m>38;t++;}v*=.1f+.9f*min(1.f,l/(.22f*t));} // la fenêtre fine suit les crêtes saillantes
   if(SITE>=2){int l=0;for(int v=-150;v<=150;v+=10)for(int u=-150;u<=150;u+=10)l+=(PT||c.h[(y+v)*1025+x+u]>(SITE==2?1100:1550))&&lac(c.x0+(x+u)*4,c.y0+(y+v)*4)>.5f;v*=SITE==2?.08f+.92f*min(1.f,l/45.f):.35f+.65f*min(1.f,l/50.f);}if(v>m){m=v;lx=c.x0+x*4;ly=c.y0+y*4;}}
 if(HAUT){lx=1984;ly=-7792;}if(VOL){lx=VO.x1+520*cosf(VO.br);ly=VO.y1+520*sinf(VO.br);}
 if(ac>4){const F r=2050-ND/2-8;lx=cl(atof(av[3]),c.x0+2050-r,c.x0+2050+r);ly=cl(atof(av[4]),c.y0+2050-r,c.y0+2050+r);} // fenêtre fine demandée : ./relief 2 site x y
 Gr d0(ND,1,lx,ly);affine(c,fc,d0,1);garde((O+"d0.bin").c_str(),d0,inflow);if((SITE==1&&!VOL)||SITE==2)aiguilles(c);if(VOL)volcan(c,false);else vires(c);eboulis(c,fc);karst(c);if(alpin())raccord(c,O+"lointain.bin",320);VF eau=niveau(c,fc),src=origine(c,fc);ecris((O+"moyen.bin").c_str(),c,src,eau);}
 Gr d=reprend((O+"d0.bin").c_str(),inflow);Flux fd(ND);for(int t=0;t<14;t++)pas(d,fd,240,6e-6f,0,.14f,5000+t,220,true);if(alpin())ebarbe(d,2,4,12);if((SITE==1&&!VOL)||SITE==2)aiguilles(d);if(VOL)volcan(d,false);else vires(d);stat(d,"2 km, 1 m");
 // ÉBOULIS : les parois lâchent des pierres ; elles suivent la pente et s'arrêtent sous l'angle de repos. Les couloirs concentrent les chutes : cônes.
 eboulis(d,fd);
 {double m=0;for(size_t i=0;i<d.sed.size();i++)if(MRQ.size()!=d.sed.size()||!meuble(MRQ[i]))m+=d.sed[i];printf("éboulis déposés : %.2f Mm3\n",m/1e6);}
 VF mou(d.h.size());
 #pragma omp parallel for schedule(dynamic,16)
 for(int y=0;y<ND;y++)for(int x=0;x<ND;x++){size_t i=y*(size_t)ND+x;mou[i]=.05f*(1-dur(prof(d.x0+x,d.y0+y,d.h[i]-d.sed[i]-1)));}
 // TORRENTS : l'eau reprend les éboulis, y creuse des chenaux et étale les fines plus bas (modèle de tuyaux)
 {int N=ND*ND;VF w(N),s(N),fL(N),fR(N),fT(N),fB(N),s2(N);const F dt=.045f;for(int it=0;it<420;it++){F pl=it<360?.0007f:0;
   #pragma omp parallel for
   for(int y=1;y<ND-1;y++)for(int x=1;x<ND-1;x++){int i=y*ND+x;w[i]+=pl*(.6f+.8f*hs(x/3,y/3,it/40));F H=d.h[i]+w[i],k=dt*9.81f;fL[i]=max(0.f,fL[i]*.995f+k*(H-d.h[i-1]-w[i-1]));fR[i]=max(0.f,fR[i]*.995f+k*(H-d.h[i+1]-w[i+1]));fT[i]=max(0.f,fT[i]*.995f+k*(H-d.h[i-ND]-w[i-ND]));fB[i]=max(0.f,fB[i]*.995f+k*(H-d.h[i+ND]-w[i+ND]));F t=fL[i]+fR[i]+fT[i]+fB[i],q=t>0?min(1.f,w[i]/(t*dt)):0;fL[i]*=q;fR[i]*=q;fT[i]*=q;fB[i]*=q;}
   #pragma omp parallel for
   for(int y=2;y<ND-2;y++)for(int x=2;x<ND-2;x++){int i=y*ND+x;F in=fR[i-1]+fL[i+1]+fB[i-ND]+fT[i+ND],ou=fL[i]+fR[i]+fT[i]+fB[i],w0=w[i];w[i]=max(0.f,w0+dt*(in-ou));F wm=.5f*(w0+w[i])+.004f,u=.5f*(fR[i-1]-fL[i]+fR[i]-fL[i+1])/wm,v=.5f*(fB[i-ND]-fT[i]+fB[i]-fT[i+ND])/wm;F gx=(d.h[i+1]-d.h[i-1])*.5f,gy=(d.h[i+ND]-d.h[i-ND])*.5f,S=hypotf(gx,gy),sv=min(6.f,hypotf(u,v)),C=.010f*min(1.f,S+.03f)*sv*min(1.f,w[i]*14);
     if(C>s[i]){F du_=d.sed[i]>.03f?1:mou[i];F e=min(.012f,.05f*du_*(C-s[i])*dt*9);if(d.sed[i]>0){e=min(e,max(d.sed[i],.002f));d.sed[i]=max(0.f,d.sed[i]-e);}d.h[i]-=e;s[i]+=e;}else{F e=.35f*(s[i]-C)*dt*9;e=min(e,s[i]);d.h[i]+=e;d.sed[i]+=e;s[i]-=e;}
     F px=cl(x-cl(u,-9,9)*dt,1,ND-2.01f),py=cl(y-cl(v,-9,9)*dt,1,ND-2.01f);int a_=px,b_=py,j=b_*ND+a_;F fu=px-a_,fv=py-b_;s2[i]=(s[j]*(1-fu)+s[j+1]*fu)*(1-fv)+(s[j+ND]*(1-fu)+s[j+ND+1]*fu)*fv;w[i]*=.9985f;}
   swap(s,s2);}for(int i=0;i<N;i++){d.h[i]+=s[i];d.sed[i]+=s[i];}}
 // fluage final sur les pentes douces : efface les rainures d'une maille
 for(int k=0;k<10;k++){VF o=d.h;for(int y=1;y<ND-1;y++)for(int x=1;x<ND-1;x++){int i=y*ND+x;F S=hypotf(o[i+1]-o[i-1],o[i+ND]-o[i-ND])*.5f,w=.22f*(1-sm(.55f,1.05f,S));if(w>0)d.h[i]+=w*((o[i-1]+o[i+1]+o[i-ND]+o[i+ND])*.25f-o[i]);}}
 karst(d);if(alpin()||ORD)raccord(d,O+"moyen.bin",90);VF eau=niveau(d,fd),src=origine(d,fd);
 double ar=0;for(F s:d.sed)ar+=s>.4f;printf("éboulis : %.1f %% de la surface\n",ar/d.sed.size()*100);ombre(d,(O+"r3.ppm").c_str(),2049);
 ecris((O+"relief.bin").c_str(),d,src,eau);FILE*f;
 f=fopen((O+"pile.bin").c_str(),"wb");int np=force_.size();fwrite(&np,4,1,f);fwrite(force_.data(),4,np,f);fwrite(unite.data(),1,np,f);fclose(f);
 f=fopen("out/roches.csv","w");for(int k=0;k<NRO;k++)fprintf(f,"%s,%g,%g,%g,%g\n",RO[k].nom,RO[k].c[0],RO[k].c[1],RO[k].c[2],RO[k].lit);fclose(f);printf("total %.0f s\n",montre());
}
