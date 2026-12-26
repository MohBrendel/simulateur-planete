// Glaciers, crevasses, séracs, neige, farine glaciaire. Lit les grilles de relief (16, 4, 1 m), n'y touche pas.
//   ./glace calcul outN altitude_equilibre [altitude_neves]     -> outN/glace.bin, crevasses.bin, neige_{moyen,relief,lointain}.bin
//   ./glace vue outN cx cy cz tx ty sortie [champ_deg]          -> maillage de glace et de neige devant l'appareil
//   ./glace zone outN cx cy cote pas sortie                     -> maillage régulier, pour Unreal
// Axes : x vers l'est, y vers le sud. Vent dominant d'ouest-nord-ouest.
#include <bits/stdc++.h>
using namespace std;typedef float F;typedef vector<F> VF;
static F cl(F v,F a,F b){return v<a?a:v>b?b:v;}static F sm(F a,F b,F x){F t=cl((x-a)/(b-a),0,1);return t*t*(3-2*t);}static F mix(F a,F b,F t){return a+(b-a)*t;}
static F hs(int x,int y,int s){uint32_t h=x*374761393u+y*668265263u+s*2246822519u;h=(h^(h>>13))*1274126177u;return((h^(h>>16))&0xffffff)/16777216.f;}
static F vn(F x,F y,int s){int a=floorf(x),b=floorf(y);F u=x-a,v=y-b;u=u*u*u*(u*(u*6-15)+10);v=v*v*v*(v*(v*6-15)+10);return mix(mix(hs(a,b,s),hs(a+1,b,s),u),mix(hs(a,b+1,s),hs(a+1,b+1,s),u),v)*2-1;}
static F fb(F x,F y,int s,int o){F r=0,a=.5f;for(int i=0;i<o;i++){r+=a*vn(x,y,s+i);F t=x*1.6f+y*1.2f;y=y*1.6f-x*1.2f;x=t;a*=.5f;}return r;}
struct G{int n=0;F d=1,x0=0,y0=0;VF v;F at(F x,F y)const{F u=cl((x-x0)/d,0,n-1.001f),w=cl((y-y0)/d,0,n-1.001f);int a=u,b=w;u-=a;w-=b;const F*q=&v[b*(size_t)n+a];return(q[0]*(1-u)+q[1]*u)*(1-w)+(q[n]*(1-u)+q[n+1]*u)*w;}
 F cub(F x,F y)const{F u=cl((x-x0)/d,1,n-2.001f),w=cl((y-y0)/d,1,n-2.001f);int a=u,b=w;u-=a;w-=b;F r[4];auto c=[](F a,F b,F c,F d,F t){return b+.5f*t*(c-a+t*(2*a-5*b+4*c-d+t*(3*(b-c)+d-a)));};for(int k=0;k<4;k++){const F*q=&v[(b+k-1)*(size_t)n+a];r[k]=c(q[-1],q[0],q[1],q[2],u);}return c(r[0],r[1],r[2],r[3],w);}
 bool in(F x,F y,F m)const{return n&&x>x0+m&&y>y0+m&&x<x0+(n-1)*d-m&&y<y0+(n-1)*d-m;}};
static G lit(const string&p,int k){G g;FILE*f=fopen(p.c_str(),"rb");F h[4];if(!f||fread(h,4,4,f)!=4){fprintf(stderr,"manque %s\n",p.c_str());exit(1);}g.n=h[0];g.d=h[1];g.x0=h[2];g.y0=h[3];size_t N=g.n*(size_t)g.n;g.v.resize(N);fseek(f,16+4*N*k,SEEK_SET);if(fread(g.v.data(),4,N,f)!=N)exit(1);fclose(f);return g;}
static void ecrit(const string&p,const G&g,vector<const VF*> c){FILE*f=fopen(p.c_str(),"wb");F h[4]={(F)g.n,g.d,g.x0,g.y0};fwrite(h,4,4,f);for(auto q:c)fwrite(q->data(),4,q->size(),f);fclose(f);}
// ensoleillement moyen d'une journée d'été, ombres portées comprises : 0 à l'ombre, 1 en plein soleil
static VF soleil(const G&g){int n=g.n;VF r(g.v.size());const F EL[7]={16,36,54,64,54,36,16},AZ[7]={80,100,130,180,230,260,280};
 #pragma omp parallel for schedule(dynamic,8)
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){int x1=max(0,x-1),x2=min(n-1,x+1),y1=max(0,y-1),y2=min(n-1,y+1);F gx=(g.v[y*(size_t)n+x2]-g.v[y*(size_t)n+x1])/((x2-x1)*g.d),gy=(g.v[y2*(size_t)n+x]-g.v[y1*(size_t)n+x])/((y2-y1)*g.d),l=1/sqrtf(1+gx*gx+gy*gy),s=0,t=0,z=g.v[y*(size_t)n+x];
  for(int k=0;k<7;k++){F e=EL[k]*.0174533f,a=AZ[k]*.0174533f,sx=sinf(a),sy=-cosf(a),c=cosf(e),w=sinf(e);t+=w;F i=(-gx*sx*c-gy*sy*c+w)*l;if(i<=0)continue;F m=1;for(F q=g.d*2;q<1400;q*=1.35f){F X=x+sx*q/g.d,Y=y+sy*q/g.d;if(X<0||Y<0||X>=n||Y>=n)break;if(g.v[(int)Y*(size_t)n+(int)X]>z+q*w/c){m=.12f;break;}}s+=i*m;}r[y*(size_t)n+x]=s/t;}return r;}
// abri du vent (pente la plus forte vers l'amont du vent) : >0 à l'abri, la neige s'y dépose ; <0 exposé, elle est soufflée
static VF abri(const G&g){int n=g.n;VF r(g.v.size());
 #pragma omp parallel for schedule(dynamic,8)
 for(int y=0;y<n;y++)for(int x=0;x<n;x++){F z=g.v[y*(size_t)n+x],s=0;for(int k=-1;k<=1;k++){F a=(290+k*20)*.0174533f,sx=sinf(a),sy=-cosf(a),m=-3;for(F q=max(8.f,g.d);q<220;q*=1.3f){int X=x+sx*q/g.d+.5f,Y=y+sy*q/g.d+.5f;if(X<0||Y<0||X>=n||Y>=n)break;m=max(m,(g.v[Y*(size_t)n+X]-z)/q);}s+=max(m,-1.f);}r[y*(size_t)n+x]=s/3;}return r;}
static VF pentes(const G&g){int n=g.n;VF r(g.v.size());for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){size_t i=y*(size_t)n+x;r[i]=hypotf(g.v[i+1]-g.v[i-1],g.v[i+n]-g.v[i-n])/(2*g.d);}return r;}
static vector<int> tri(const VF&h){vector<int> o(h.size());iota(o.begin(),o.end(),0);sort(o.begin(),o.end(),[&](int a,int b){return h[a]>h[b];});return o;}
static void lisse(VF&v,int n,int k){VF t(v);for(;k--;){for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){size_t i=y*(size_t)n+x;t[i]=.25f*v[i]+.125f*(v[i-1]+v[i+1]+v[i-n]+v[i+n])+.0625f*(v[i-n-1]+v[i-n+1]+v[i+n-1]+v[i+n+1]);}v.swap(t);}}
// Neige restant en fin d'été. Résultat signé : négatif là où tout a fondu, pour un bord net une fois interpolé.
static F CX=0,CY=0,CR=0; // cratère actif : le sol y est chaud, la neige n'y tient pas
static VF neige(const G&g,F zn){int n=g.n;size_t N=g.v.size();G l=g;lisse(l.v,n,max(1,(int)(10/(g.d*g.d))));VF so=soleil(l),ab=abri(l),pe=pentes(l),s(N),q(N);const F R2=1.41421356f;
 #pragma omp parallel for
 for(size_t i=0;i<N;i++){F x=g.x0+(i%n)*g.d,y=g.y0+(i/n)*g.d,z=g.v[i],a=ab[i],t=1-sm(.75f,1.5f,pe[i]);F p=4.2f*sm(zn-900,zn+200,z)*(1+2.6f*cl(a*1.5f,0,1))*mix(.25f,1,sm(-.45f,.02f,a))*(1+.35f*fb(x/60,y/60,31,3));s[i]=p*t;q[i]=p*(1-t)*1.0f;}
 // avalanches : la neige des parois descend et s'arrête là où la pente s'adoucit
 auto o=tri(l.v);for(int i:o){int x=i%n,y=i/n;if(x<1||y<1||x>n-2||y>n-2)continue;F d=q[i]*(pe[i]<.8f?min(1.f,g.d/38*(1-pe[i]*.7f)):0);d=min(d,max(0.f,9-s[i]));s[i]+=d;F r=q[i]-d;if(r<=0)continue;F w[8],t=0;int J[8]={i+1,i-1,i+n,i-n,i+n+1,i+n-1,i-n+1,i-n-1};for(int k=0;k<8;k++){F e=max(0.f,(l.v[i]-l.v[J[k]])/(k<4?1:R2));w[k]=e*e*e;t+=w[k];}if(t>0)for(int k=0;k<8;k++)q[J[k]]+=r*w[k]/t;}
 // la surface de la neige est plus lisse que le sol : elle comble les creux
 VF S(N);for(size_t i=0;i<N;i++)S[i]=g.v[i]+s[i];lisse(S,n,max(1,(int)(60/(g.d*g.d))));
 #pragma omp parallel for
 for(size_t i=0;i<N;i++){F x=g.x0+(i%n)*g.d,y=g.y0+(i/n)*g.d,z=g.v[i];s[i]=mix(s[i],S[i]-g.v[i],.75f);F fonte=(1.2f+7.5f*sm(.25f,.95f,so[i]))*exp2f(-(z-zn)/330)+.7f*fb(x/17,y/17,41,4);s[i]=min(cl(s[i]-fonte,-6,14),mix(14,.8f,sm(.65f,1.25f,pe[i])));} // en paroi, seulement un placage
 for(int k=0;k<2;k++)lisse(s,n,1);
 // au-delà de 65° rien ne tient ; compté sur le vrai relief et une maille autour, sinon la neige du replat s'étire sur toute la falaise
 for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){size_t i=y*(size_t)n+x;F m=0;for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++)m=max(m,fabsf(g.v[i+v*n+u]-g.v[i])/(g.d*(u&&v?R2:1)));if(m>2.1f)s[i]=-6;}
 if(CR>0)for(size_t i=0;i<N;i++){F x=g.x0+(i%n)*g.d-CX,y=g.y0+(i/n)*g.d-CY,q=hypotf(x,y)/CR+.18f*fb(x/60,y/60,43,4);if(q<1.12f)s[i]=min(s[i],mix(-6,14,sm(1,1.12f,q)));}
 return s;}
struct Crev{F x,y,a,l,w,p,c,t;}; // centre, direction, demi-longueur, demi-largeur, profondeur, flèche, type : 0 transversale 1 longitudinale 2 marginale 3 rimaye
static VF comble(const VF&h,int N,vector<int>*rec=nullptr,vector<int>*o=nullptr){VF fi(h.size());vector<char> vu(h.size());priority_queue<pair<F,int>,vector<pair<F,int>>,greater<>> P;if(rec)rec->assign(h.size(),-1);for(int i=0;i<N;i++)for(int j:{i,(N-1)*N+i,i*N,i*N+N-1})if(!vu[j]){vu[j]=1;fi[j]=h[j];P.push({h[j],j});}
  while(!P.empty()){auto[z,i]=P.top();P.pop();if(o)o->push_back(i);int x=i%N,y=i/N;for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++){int X=x+u,Y=y+v;if(X<0||Y<0||X>=N||Y>=N)continue;int j=Y*N+X;if(vu[j])continue;vu[j]=1;if(rec)(*rec)[j]=i;fi[j]=max(h[j],z+1e-3f);P.push({fi[j],j});}}return fi;}
static int calcul(string O,F ela,F zn){if(ifstream f(O+"site.txt");f){int ty;string l,d;f>>ty;while(getline(f,l))if(l.size())d=l;if(ty==1){istringstream q(d);F v[11];for(F&k:v)q>>k;if(!q)return puts("site.txt : volcan illisible"),1;CX=v[5];CY=v[6];CR=v[9];}}
 for(auto m:{"lointain","moyen","relief"})if(string a=O+"brut_"+m+".bin",q=O+m+".bin";!filesystem::exists(a))filesystem::copy_file(q,a);else filesystem::copy_file(a,q,filesystem::copy_options::overwrite_existing); // on repart toujours du relief sans moraine
 G b16=lit(O+"lointain.bin",0),lac=lit(O+"lointain.bin",7);int N=b16.n;
 VF s;G b;VF H,U,W,HP;
 for(int niv=0;niv<3;niv++){if(niv==2){HP=H;ela-=85;}int f=niv?2:4,n=N/f;b.n=n;b.d=16*f;b.x0=b16.x0+(f-1)*8;b.y0=b16.y0+(f-1)*8;VF Hp=H;b.v.assign(n*n,0);for(int y=0;y<n;y++)for(int x=0;x<n;x++){F a=0;for(int v=0;v<f;v++)for(int u=0;u<f;u++)a+=b16.v[(y*f+v)*N+x*f+u];b.v[y*n+x]=a/(f*f);}
  H.assign(n*n,0);if(niv==2)H=Hp;else if(niv)for(int y=0;y<n;y++)for(int x=0;x<n;x++)H[y*n+x]=Hp[y/2*(n/2)+x/2];
  VF so=soleil(b),ab=abri(b),pe=pentes(b),ac(n*n),D(n*n),FX(n*n),FY(n*n);
  // apport des avalanches et du vent, en mètres d'eau par an, à topographie nue
  {VF q(n*n);for(int i=0;i<n*n;i++){F p=1.5f*sm(ela-500,ela+200,b.v[i]),t=1-sm(.9f,1.7f,pe[i]);ac[i]=p*t*(.35f*sm(.0f,.6f,ab[i])-.5f*sm(-.1f,-.6f,ab[i]));q[i]=p*(1-t);}for(int i:tri(b.v)){int x=i%n,y=i/n;if(x<1||y<1||x>n-2||y>n-2)continue;F d=pe[i]<.75f?q[i]*min(1.f,b.d/160):0;d=min(d,2.5f);ac[i]+=d;F r=q[i]-d,w[4],t=0;int J[4]={i+1,i-1,i+n,i-n};for(int k=0;k<4;k++){F e=max(0.f,b.v[i]-b.v[J[k]]);w[k]=e*e;t+=w[k];}if(t>0)for(int k=0;k<4;k++)q[J[k]]+=r*w[k]/t;}}
  F T=niv==2?70:niv?110:500,t=0;const F fd=4.26e-5f,fs=1.28f;long it=0;// invariants sortis de la boucle : altitude d'équilibre locale et part de neige retenue par la pente
  VF eq(n*n),re(n*n),su(n*n);for(int i=0;i<n*n;i++){eq[i]=ela+(so[i]-.72f)*420;re[i]=1-.8f*sm(.9f,1.7f,pe[i]);}
  const F id=1/b.d,i2=.5f*id,*z0=b.v.data(),*pac=ac.data(),*peq=eq.data(),*pre=re.data();F*h=H.data(),*d=D.data(),*s=su.data(),*fx=FX.data(),*fy=FY.data();
  while(t<T){F dm=1,dt;
   #pragma omp parallel
   {
   #pragma omp for
   for(int i=0;i<n*n;i++)s[i]=z0[i]+h[i];
   #pragma omp for reduction(max:dm)
   for(int y=1;y<n-1;y++)
    #pragma omp simd reduction(max:dm)
    for(int i=y*n+1;i<y*n+n-1;i++){F q=h[i],sx=(s[i+1]-s[i-1])*i2,sy=(s[i+n]-s[i-n])*i2,S=min(.55f,sx*sx+sy*sy);d[i]=q<.01f?0:min(9e4f,S*q*q*q*(fd*q*q+fs));dm=max(dm,d[i]);}
   #pragma omp single
   dt=min(.5f,.22f*b.d*b.d/dm);
   #pragma omp for
   for(int y=1;y<n-1;y++){const F l=.2f*b.d/dt;
    #pragma omp simd
    for(int i=y*n+1;i<y*n+n-1;i++){F u=s[i]-s[i+1],v=s[i]-s[i+n],a=l*(u>0?h[i]:h[i+1]),c=l*(v>0?h[i]:h[i+n]);fx[i]=cl((u>0?d[i]:d[i+1])*u*id,-a,a);fy[i]=cl((v>0?d[i]:d[i+n])*v*id,-c,c);}}
   #pragma omp for
   for(int y=2;y<n-2;y++)
    #pragma omp simd
    for(int i=y*n+2;i<y*n+n-2;i++){F g=s[i]-peq[i],m=cl(g*.0065f,-9,1.5f)*(g>0?pre[i]:1)+pac[i];h[i]=max(0.f,h[i]+dt*(m+(fx[i-1]-fx[i]+fy[i-n]-fy[i])*id));}
   }
   t+=dt;it++;}
  printf("%s, %d m : %ld pas, %.2f km2, épaisseur max %.0f m\n",niv==2?"petit âge glaciaire":"glace",(int)b.d,it,count_if(H.begin(),H.end(),[](F h){return h>8;})*b.d*b.d/1e6,*max_element(H.begin(),H.end()));}
 ela+=85;VF HL=H;H=HP;int n=b.n;const F fd=4.26e-5f,fs=1.28f;
 // la glace ne tient pas en coupole sur une pointe raide : elle est retirée
 {VF pb=pentes(b);for(int i=0;i<n*n;i++)if(pb[i]>.55f)H[i]*=sm(1.2f,.55f,pb[i]*sm(75,25,H[i]));}
 // surface prolongée hors de la glace : la langue plonge sous le terrain, le bord fin vient du croisement des deux
 VF E(n*n);vector<char> ok(n*n);for(int i=0;i<n*n;i++)if(H[i]>6){ok[i]=1;E[i]=b.v[i]+H[i];}else E[i]=-1e4f;
 for(int k=0;k<8;k++){auto o2=ok;VF E2=E;for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){int i=y*n+x;if(ok[i])continue;F a=0,w=0;for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++){int j=i+v*n+u;if(ok[j]){a+=E[j];w++;}}if(w>0){E2[i]=min(a/w-5-3*k,b.v[i]+3);o2[i]=1;}}ok=o2;E=E2;}
 for(int i=0;i<n*n;i++)if(E[i]<-9e3f)E[i]=b.v[i]-60;
 {VF t=E;lisse(t,n,2);for(int i=0;i<n*n;i++)E[i]=t[i];}
 U.assign(n*n,0);W=U;VF V(n*n),e1(n*n),th(n*n),cl_(n*n);VF pe2(n*n);
 for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){int i=y*n+x;F sx=(E[i+1]-E[i-1])/(2*b.d),sy=(E[i+n]-E[i-n])/(2*b.d),S=hypotf(sx,sy)+1e-5f,h=H[i];pe2[i]=S;F ts=min(.75f,S)*h,v=min(420.f,1.25f*fd*ts*ts*ts*h+fs*ts*ts*ts/(h+20));if(h>2){U[i]=-sx/S*v;W[i]=-sy/S*v;}}
 lisse(U,n,2);lisse(W,n,2);for(int i=0;i<n*n;i++)V[i]=hypotf(U[i],W[i]);
 // étirement : la crevasse s'ouvre en travers de la direction où la glace s'étire le plus
 for(int y=2;y<n-2;y++)for(int x=2;x<n-2;x++){int i=y*n+x;if(H[i]<10)continue;F xx=(U[i+1]-U[i-1])/(2*b.d),yy=(W[i+n]-W[i-n])/(2*b.d),xy=.5f*(U[i+n]-U[i-n]+W[i+1]-W[i-1])/(2*b.d);F m=.5f*(xx+yy),r=hypotf(.5f*(xx-yy),xy);e1[i]=m+r;th[i]=.5f*atan2f(xy,.5f*(xx-yy));}
 // coordonnées portées par la glace : ps en travers, sg le long de l'écoulement, en mètres. Les stries les suivent.
 VF ps(n*n),sg(n*n);{vector<char> M(n*n);for(int i=0;i<n*n;i++)M[i]=H[i]>2&&V[i]>.05f&&i%n>0&&i%n<n-1&&i>=n&&i<n*n-n;for(int i=0;i<n*n;i++){ps[i]=(i%n)*b.d;sg[i]=(i/n)*b.d;}
  for(int k=0;k<2600;k++)for(int c=0;c<2;c++)
   #pragma omp parallel for
   for(int y=1;y<n-1;y++)for(int x=1+((y+c)&1);x<n-1;x+=2){int i=y*n+x;if(!M[i])continue;F a=0,e=0,w=0;const int J[4]={i+1,i-1,i+n,i-n};const F X[4]={1,-1,0,0},Y[4]={0,0,1,-1};for(int q=0;q<4;q++){int j=J[q];if(!M[j])continue;F u=U[i]/V[i]+U[j]/V[j],v=W[i]/V[i]+W[j]/V[j],l=hypotf(u,v)+1e-6f;u/=l;v/=l;a+=ps[j]-(-v*X[q]+u*Y[q])*b.d;e+=sg[j]-(u*X[q]+v*Y[q])*b.d;w++;}if(w>0){ps[i]+=1.85f*(a/w-ps[i]);sg[i]+=1.85f*(e/w-sg[i]);}}
  for(int k=0;k<10;k++){auto M2=M;for(int y=1;y<n-1;y++)for(int x=1;x<n-1;x++){int i=y*n+x;if(M[i])continue;F a=0,e=0,w=0;for(int j:{i+1,i-1,i+n,i-n})if(M[j]){a+=ps[j];e+=sg[j];w++;}if(w>0){ps[i]=a/w;sg[i]=e/w;M2[i]=1;}}M=M2;}}
 // remontée de chaque filet de glace jusqu'à sa source : temps de trajet, origine, passage près d'un bord (moraine médiane)
 G gU=b,gW=b,gH=b,gE=b;gU.v=U;gW.v=W;gH.v=H;gE.v=E;VF ag(N*N),deb(N*N),ox(N*N),oy(N*N),chu(N*N);G pr=b;pr.v=pentes(b);G g1=b;g1.v=pe2;
 #pragma omp parallel for schedule(dynamic,8)
 for(int y=2;y<N-2;y++)for(int x=2;x<N-2;x++){size_t i=y*(size_t)N+x;F X=b16.x0+x*16,Y=b16.y0+y*16;if(gH.at(X,Y)<2)continue;F t=0,dm=1e9,db=0,tc=1e9;for(int k=0;k<700;k++){F u=gU.at(X,Y),w=gW.at(X,Y),v=hypotf(u,w);if(v<.6f)break;F ux=u/v,uy=w/v;F el=min(gH.at(X-uy*36,Y+ux*36),gH.at(X+uy*36,Y-ux*36)),me=mix(gH.at(X,Y),el,.5f);if(me<14&&pr.at(X,Y)>.25f)db=max(db,(1-me/14)*expf(-k*.0016f));if(tc>1e8&&g1.at(X,Y)>.42f)tc=t;X-=ux*12;Y-=uy*12;t+=12/v;}
  ag[i]=t;deb[i]=db;ox[i]=X;oy[i]=Y;chu[i]=tc;}
 lisse(deb,N,1);
 // distance au bord de la glace, comptée positive vers l'intérieur
 VF dg(N*N);{G gb=b;vector<float> m(N*N);for(int i=0;i<N*N;i++){F X=b16.x0+(i%N)*16,Y=b16.y0+(i/N)*16;m[i]=gE.cub(X,Y)-gb.cub(X,Y);}lisse(m,N,1);
  VF a(N*N,1e6),e(N*N,1e6);for(int i=0;i<N*N;i++){bool q=m[i]>4;(q?e:a)[i]=0;}auto dt_=[&](VF&d){for(int s=0;s<2;s++)for(int k0=0;k0<N*N;k0++){int i=s?N*N-1-k0:k0,x=i%N,y=i/N,q=s?1:-1;if(x<1||y<1||x>N-2||y>N-2)continue;d[i]=min({d[i],d[i+q]+16,d[i+q*N]+16,d[i+q*N+q]+22.63f,d[i+q*N-q]+22.63f});}};dt_(a);dt_(e);for(int i=0;i<N*N;i++)dg[i]=m[i]>4?a[i]:-e[i];
  for(int i=0;i<N*N;i++)dg[i]=dg[i]>0?dg[i]-8:dg[i]+8;lisse(dg,N,2);}
 // altitude de la neige sur la glace
 VF so=soleil(gE),ab=abri(gE),NS(n*n),SR(n*n);for(int i=0;i<n*n;i++){F x=b.x0+(i%n)*b.d,y=b.y0+(i/n)*b.d,e=ela+(so[i]-.72f)*420-ab[i]*160;NS[i]=cl((E[i]-e)/45+.8f*fb(x/300,y/300,71,4),-4,4);SR[i]=H[i]>12?sm(.36f,.60f,pe2[i])*sm(.02f,.10f,e1[i])*sm(12,30,H[i]):0;}lisse(NS,n,1);lisse(SR,n,2);
 // crevasses, une à une
 vector<Crev> C;{mt19937 r(5);uniform_real_distribution<F> R(0,1);G ge=b,gt=b,gs=b;ge.v=e1;gs.v=SR;unordered_map<int64_t,vector<int>> M;auto key=[](F x,F y){return((int64_t)floorf(x/60)<<32)^(uint32_t)(int)floorf(y/60);};long ess=0;int ty[4]={};
  for(int k=0;k<n*n;k++){if(H[k]<14||e1[k]<.012f)continue;r.seed(k);R.reset();const int m=10;for(int q=0;q<m;q++){ess++;F X=b.x0+(k%n+R(r)-.5f)*b.d,Y=b.y0+(k/n+R(r)-.5f)*b.d,e=ge.at(X,Y),h=gH.at(X,Y);if(e<.014f||h<14||gs.at(X,Y)>.45f||R(r)>sm(.010f,.055f,e))continue;F a=th[k]+1.5708f,u=U[k],w=W[k],d=fabsf(remainderf(th[k]-atan2f(w,u),3.14159265f))*57.3f;int T=d<32?0:d>60?1:2;F l=mix(9,62,powf(R(r),1.6f))*sm(0,90,h+20),wi=mix(.22f,3.4f,powf(R(r),2.2f))*mix(.45f,1.5f,sm(.02f,.12f,e)),es=mix(26,9,sm(.02f,.14f,e))+wi*2;
     bool bon=true;int cx=floorf(X/60),cy=floorf(Y/60);for(int v=-2;v<=2&&bon;v++)for(int z=-2;z<=2&&bon;z++){auto it=M.find(((int64_t)(cx+z)<<32)^(uint32_t)(cy+v));if(it!=M.end())for(int j:it->second){F dx=X-C[j].x,dy=Y-C[j].y,A=dx*cosf(a)+dy*sinf(a),B=-dx*sinf(a)+dy*cosf(a);if(fabsf(B)<es&&fabsf(A)<(l+C[j].l)*.82f){bon=false;break;}}}
     if(!bon)continue;a+=.10f*(R(r)-.5f);F fle=(R(r)-.5f)*.16f*l;M[key(X,Y)].push_back(C.size());C.push_back({X,Y,a,l,wi,min(h*.55f,mix(7,28,R(r))*min(1.f,.4f+wi/2)),fle,(F)T});ty[T]++;}}
  // rimaye : la glace qui coule se décolle de celle qui colle à la paroi
  for(int y=2;y<n-2;y++)for(int x=2;x<n-2;x++){int i=y*n+x;if(H[i]<12||H[i]>45||NS[i]<.3f)continue;F gx=(b.v[i+1]-b.v[i-1])/(2*b.d),gy=(b.v[i+n]-b.v[i-n])/(2*b.d),S=hypotf(gx,gy);int u=i+(int)roundf(gx/S)+(int)roundf(gy/S)*n;if(S<.45f||H[u]>9)continue;F X=b.x0+(x+.45f*gx/S)*b.d,Y=b.y0+(y+.45f*gy/S)*b.d;C.push_back({X,Y,atan2f(gx,-gy),b.d*.95f,.7f+1.5f*R(r),12,0,3});ty[3]++;}
  printf("crevasses : %d transversales, %d longitudinales, %d marginales, %d rimayes\n",ty[0],ty[1],ty[2],ty[3]);
  FILE*f=fopen((O+"crevasses.bin").c_str(),"wb");fwrite(C.data(),sizeof(Crev),C.size(),f);fclose(f);
  f=fopen((O+"crevasses.csv").c_str(),"w");fputs("x_m,y_m,direction_deg,longueur_m,largeur_m,profondeur_m,type\n",f);const char*nt[4]={"transversale","longitudinale","marginale","rimaye"};for(auto&c:C)fprintf(f,"%.1f,%.1f,%.0f,%.1f,%.2f,%.1f,%s\n",c.x,c.y,c.a*57.2958f,2*c.l,2*c.w,c.p,nt[(int)c.t]);fclose(f);}
 // moraines du petit âge glaciaire : bourrelets au bord de l'ancienne langue, et lacs retenus derrière
 {G gm=b,ge=b,gh=b,gp=b;gp.v=pentes(b);ge.v=E;gh.v=H;for(int i=0;i<n*n;i++)gm.v[i]=HL[i]>8;lisse(gm.v,n,2);G lv;vector<char> dans;
  for(auto m:{"lointain","moyen","relief"}){string p=O+m+".bin";G g=lit(p,0),se=lit(p,1),wa=lit(p,7);int q=g.n;VF ph(g.v.size());
   #pragma omp parallel for schedule(dynamic,8)
   for(int y=0;y<q;y++)for(int x=0;x<q;x++){size_t i=y*(size_t)q+x;F X=g.x0+x*g.d,Y=g.y0+y*g.d,f=gm.cub(X,Y);ph[i]=f;if(f<.02f||wa.v[i]>-1e8)continue;F gx=(gm.cub(X+12,Y)-gm.cub(X-12,Y))/24,gy=(gm.cub(X,Y+12)-gm.cub(X,Y-12))/24,S=max(.004f,hypotf(gx,gy)),d=(f-.5f)/S+9*fb(X/70,Y/70,91,3),z=g.v[i];F pe=gp.at(X,Y);
    F k=sm(ela-20,ela-140,z)*(1-sm(.75f,1.1f,pe))*sm(6,-2,ge.at(X,Y)-z),w=max(d>0?15.f:27.f,g.d*.9f),r=(15+17*fb(X/160,Y/160,92,3))*exp(-d*d/(w*w)),w2=max(9.f,g.d*.9f);for(int e=1;e<4;e++){F u=d-34*e-14*hs(e,3,93);r+=(4.5f-e)*exp(-u*u/(w2*w2));}
    F t=sm(.35f,.55f,f);r=max(0.f,r)*(1+.25f*fb(X/9,Y/9,94,3))+t*(.7f+.9f*fb(X/12,Y/12,95,4));r*=k;if(r>0){g.v[i]+=r;se.v[i]+=r;}}
   if(string(m)!="relief"){VF fi=comble(g.v,q);vector<char> vu(g.v.size());double ha=0;int nb=0;G L=g;fill(L.v.begin(),L.v.end(),-1e9f);for(int s0=0;s0<q*q;s0++){auto bon=[&](int i){return!vu[i]&&fi[i]-g.v[i]>2.2f&&ph[i]>.25f&&wa.v[i]<-1e8;};if(!bon(s0))continue;vector<int> c{s0};vu[s0]=1;F lev=1e9;for(size_t k=0;k<c.size();k++){int i=c[k];lev=min(lev,fi[i]);for(int j:{i+1,i-1,i+q,i-q})if(j>=0&&j<q*q&&bon(j)){vu[j]=1;c.push_back(j);}}if(c.size()*g.d*g.d<1500)continue;nb++;for(int i:c){F X=g.x0+(i%q)*g.d,Y=g.y0+(i/q)*g.d;L.v[i]=lev-1.6f;if(ge.at(X,Y)<g.v[i]+2){wa.v[i]=lev-1.6f>g.v[i]?lev-1.6f:-1e9;ha+=g.d*g.d/1e4;}}}printf("%s : %d lacs de moraine, %.1f ha\n",m,nb,ha);lv=L;}
   else for(int y=0;y<q;y++)for(int x=0;x<q;x++){size_t i=y*(size_t)q+x;F X=g.x0+x,Y=g.y0+y;int a=(X-lv.x0)/lv.d+.5f,b_=(Y-lv.y0)/lv.d+.5f;F l=-1e9;for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++)if(a+u>=0&&b_+v>=0&&a+u<lv.n&&b_+v<lv.n)l=max(l,lv.v[(b_+v)*(size_t)lv.n+a+u]);if(l>g.v[i]&&ge.at(X,Y)<g.v[i]+2)wa.v[i]=max(wa.v[i],l);}
   FILE*f=fopen(p.c_str(),"rb+");size_t N1=4*g.v.size();fseek(f,16,SEEK_SET);fwrite(g.v.data(),1,N1,f);fwrite(se.v.data(),1,N1,f);fseek(f,16+7*N1,SEEK_SET);fwrite(wa.v.data(),1,N1,f);fclose(f);if(string(m)=="lointain"){b16=g;lac=wa;}}}
 // farine glaciaire : portée par l'eau de fonte, diluée par les affluents clairs, déposée en partie dans chaque lac
 VF tr(N*N),h=b16.v;{vector<int> rec,o;comble(h,N,&rec,&o);
  VF qe(N*N),qf(N*N);for(size_t k=o.size();k--;){int i=o[k];F X=b16.x0+(i%N)*16,Y=b16.y0+(i/N)*16,g=gH.at(X,Y)>5&&gE.at(X,Y)<ela+150;qe[i]+=1+6*g;qf[i]+=6*g;bool L=lac.v[i]>-1e8;tr[i]=qf[i]/qe[i];if(L&&!(rec[i]>=0&&lac.v[rec[i]]>-1e8))qf[i]*=.6f;if(rec[i]>=0){qe[rec[i]]+=qe[i];qf[rec[i]]+=qf[i];}}
  int nl=0;double a=0;for(int i=0;i<N*N;i++)if(lac.v[i]>-1e8){nl++;a+=tr[i]>.12f;}printf("lacs : %.0f ha, dont %.0f %% de mailles troubles\n",nl*256e-4,nl?a/nl*100:0);}
 // porche : là où le torrent sort de la langue. x, y, direction vers l'amont, débit relatif
 {VF P;vector<int> rec,o;comble(h,N,&rec,&o);VF q(N*N);G gd=b16;gd.v=dg;for(size_t k=o.size();k--;){int i=o[k];q[i]+=dg[i]>0;if(rec[i]>=0)q[rec[i]]+=q[i];if(rec[i]>=0&&dg[i]>0&&dg[rec[i]]<=0&&q[i]>500&&b16.v[i]<ela-250){F X=b16.x0+(i%N)*16,Y=b16.y0+(i/N)*16,gx=gd.cub(X+20,Y)-gd.cub(X-20,Y),gy=gd.cub(X,Y+20)-gd.cub(X,Y-20);bool pres=false;for(size_t z=0;z<P.size();z+=4)pres|=hypotf(P[z]-X,P[z+1]-Y)<150;if(pres)continue;for(int e=0;e<4;e++){F l=hypotf(gx,gy)+1e-6f,D=gd.cub(X,Y);X-=gx/l*D;Y-=gy/l*D;}P.insert(P.end(),{X,Y,atan2f(gy,gx),q[i]});}}
  FILE*f=fopen((O+"porches.bin").c_str(),"wb");fwrite(P.data(),4,P.size(),f);fclose(f);printf("porches : %d\n",(int)P.size()/4);
  // torrent : du porche au premier lac, dans le terrain à 1 m
  string p=O+"relief.bin";G g=lit(p,0),wa=lit(p,7);int m=g.n;VF fi=comble(g.v,m,&rec);for(size_t z=0;z<P.size();z+=4){F X=P[z]+cosf(P[z+2])*30,Y=P[z+1]+sinf(P[z+2])*30;if(!g.in(X,Y,40))continue;int i=(int)((Y-g.y0)/g.d)*m+(int)((X-g.x0)/g.d);vector<int> c;while(i>=0&&wa.v[i]<-1e8&&c.size()<4000){c.push_back(i);i=rec[i];}VF lv(c.size());F bas=1e9;for(size_t k=0;k<c.size();k++)lv[k]=bas=min(bas,g.v[c[k]]+.10f);if(i>=0&&wa.v[i]>-1e8)for(F&l:lv)l=max(l,wa.v[i]);
   for(size_t k=0;k<c.size();k++){int x=c[k]%m,y=c[k]/m;F R=2.6f+1.6f*vn(k/23.f,z,97)+min(2.f,k/160.f);for(int v=-7;v<=7;v++)for(int u=-7;u<=7;u++){int j=(y+v)*m+x+u;if(x+u<1||y+v<1||x+u>m-2||y+v>m-2)continue;F e=hypotf(u,v)/R;if(e<1.9f){F t=lv[k]-(e<1?.55f*(1-e*e):-1.1f*(e-1));if(g.v[j]>t){g.v[j]=t;}if(e<1.15f&&wa.v[j]<-1e8)wa.v[j]=lv[k];}}}printf("torrent : %d m\n",(int)c.size());}
  FILE*w=fopen(p.c_str(),"rb+");fseek(w,16,SEEK_SET);fwrite(g.v.data(),4,g.v.size(),w);fseek(w,16+28*g.v.size(),SEEK_SET);fwrite(wa.v.data(),4,wa.v.size(),w);fclose(w);}
 {VF d[12];for(auto&q:d)q.resize(N*N);G gn=b,gs=b,g4=b,g5=b,g6=b,g7=b,g8=b;gn.v=NS;gs.v=SR;g4.v=ps;g5.v=sg;for(int i=0;i<n*n;i++){F v=V[i]+1e-3f;g6.v[i]=U[i]/v;g7.v[i]=W[i]/v;}G gd=b16;gd.v=dg;
  for(int y=0;y<N;y++)for(int x=0;x<N;x++){size_t i=y*(size_t)N+x;F X=b16.x0+x*16,Y=b16.y0+y*16;d[1][i]=gH.at(X,Y);d[2][i]=gn.at(X,Y);d[3][i]=gs.at(X,Y);d[7][i]=g4.at(X,Y);d[8][i]=g5.at(X,Y);d[10][i]=gE.cub(X,Y);
   // front : la glace y coule vers le bord. Elle s'y épaissit, alors qu'un flanc ne fait qu'un épaulement
   F gx=gd.at(X+24,Y)-gd.at(X-24,Y),gy=gd.at(X,Y+24)-gd.at(X,Y-24),l=hypotf(gx,gy)+1e-4f,fr=sm(.15f,.75f,-(gx*g6.at(X,Y)+gy*g7.at(X,Y))/l);d[4][i]=fr;}
  lisse(d[4],N,3);VF fr=d[4];d[4]=deb;for(int i=0;i<N*N;i++){F X=b16.x0+(i%N)*16,Y=b16.y0+(i/N)*16,D=dg[i];d[11][i]=fr[i];d[0][i]=D>0?min(d[10][i],b.cub(X,Y)+sqrtf(22.4f*D)):b.cub(X,Y)-60;}
  VF fd16(N*N);for(int i=0;i<N*N;i++)fd16[i]=b.cub(b16.x0+(i%N)*16,b16.y0+(i/N)*16);
  ecrit(O+"glace.bin",b16,{&d[0],&d[1],&d[2],&d[3],&deb,&ag,&chu,&d[7],&d[8],&tr,&d[10],&d[11],&dg,&fd16});}
 for(auto m:{"lointain","moyen","relief"}){G g=lit(O+m+".bin",0),w=lit(O+m+".bin",7);VF s=neige(g,zn);for(size_t i=0;i<s.size();i++)if(w.v[i]>-1e8)s[i]=-6;printf("neige %s : %.1f %% du terrain\n",m,100.*count_if(s.begin(),s.end(),[](F v){return v>0;})/s.size());ecrit(O+"neige_"+m+".bin",g,{&s});}
 return 0;}
// --- surface fine
struct Surf{G E,H,NS,SR,DB,AG,CH,OX,OY,FR,DG,LI,T[3],S[3];VF PO;vector<Crev> C;unordered_map<int64_t,vector<int>> M;
 Surf(string O){E=lit(O+"glace.bin",10);FR=lit(O+"glace.bin",11);DG=lit(O+"glace.bin",12);LI=lit(O+"glace.bin",13);{FILE*f=fopen((O+"porches.bin").c_str(),"rb");if(f){fseek(f,0,SEEK_END);PO.resize(ftell(f)/4);rewind(f);if(fread(PO.data(),4,PO.size(),f)!=PO.size())exit(1);fclose(f);}}H=lit(O+"glace.bin",1);NS=lit(O+"glace.bin",2);SR=lit(O+"glace.bin",3);DB=lit(O+"glace.bin",4);AG=lit(O+"glace.bin",5);CH=lit(O+"glace.bin",6);OX=lit(O+"glace.bin",7);OY=lit(O+"glace.bin",8);const char*m[3]={"relief","moyen","lointain"};for(int k=0;k<3;k++){T[k]=lit(O+m[k]+".bin",0);S[k]=lit(O+"neige_"+m[k]+".bin",0);}
  FILE*f=fopen((O+"crevasses.bin").c_str(),"rb");fseek(f,0,SEEK_END);C.resize(ftell(f)/sizeof(Crev));rewind(f);if(fread(C.data(),sizeof(Crev),C.size(),f)!=C.size())exit(1);fclose(f);for(int i=0;i<(int)C.size();i++){int r=ceilf((C[i].l+6)/40),a=floorf(C[i].x/40),b=floorf(C[i].y/40);for(int v=-r;v<=r;v++)for(int u=-r;u<=r;u++)M[((int64_t)(a+u)<<32)^(uint32_t)(b+v)].push_back(i);}}
 // z ; A : neige (m), glace 0/1, creux (m), débris, stries, sérac, écart au sol
 F z(F x,F y,F*A)const{int k=T[0].in(x,y,6)?0:T[1].in(x,y,12)?1:2;F r=T[k].cub(x,y),sn=S[k].at(x,y),ng=NS.at(x,y),dg=DG.cub(x,y);
  dg+=(1-sm(20,90,dg))*(4.5f*fb(x/38,y/38,101,3)+2.2f*fb(x/9,y/9,104,3)); // bord irrégulier
  F av=sm(1.6f,-.2f,ng),fr=FR.at(x,y),e0=E.cub(x,y),pl=LI.cub(x,y)+sqrtf(22.4f*max(0.f,dg)*(1+.25f*fr)); // profil plastique : H = racine(2 tau d / rho g), tau = 1 bar
  F bo_=mix(9.f,48.f,fr)*expf(-dg*dg/mix(3600.f,48000.f,fr)),e=mix(e0,min(e0+bo_,max(pl,r+.25f*sqrtf(22.4f*max(0.f,dg)))),av);if(dg<=0)e=r-20;
  {F ph=sqrtf(22.4f*max(0.f,dg+2))+2;e=min(e,min(LI.cub(x,y),r+12)+ph);} // en altitude aussi, le bord ne dépasse pas ce que la glace peut porter : pas d'aiguille au-dessus d'un couloir

  F s0=SR.at(x,y)*sm(8,45,dg)*(1-.7f*sm(.5f,2.5f,ng)),db=(DB.at(x,y)+av*.55f*sm(24,3,dg+16*fb(x/15,y/15,106,4)))*(1-.8f*sm(.05f,.4f,s0)),sr=s0*(1-.85f*sm(.25f,.5f,db)),ep=e-r;for(int q=0;q<9;q++)A[q]=0;A[7]=OX.at(x,y);A[8]=OY.at(x,y);F zg=-1e9,cr=0,s2=0;
  if(ep>-6){ // glace
   F nv=sm(-.2f,1.2f,ng+.5f*fb(x/22,y/22,77,3)),nu=1-nv;F bo=sm(0,14,ep);zg=e+bo*(.9f*fb(x/45,y/45,11,3)+nu*(.38f*fb(x/6,y/6,12,4)+.10f*fb(x/.9f,y/.9f,13,3)));
   F mo=sm(.30f,.72f,db+.22f*fb(x/14,y/14,15,4))*sm(.6f,-.8f,ng);zg+=bo*mo*(1.8f+.5f*fb(x/3,y/3,16,4)); // la moraine protège la glace : elle fait saillie
   F ag=AG.at(x,y),ch=CH.at(x,y);if(ch<200&&ag>0){F l=1/(1e-4f+hypotf(CH.at(x+14,y)-CH.at(x-14,y),CH.at(x,y+14)-CH.at(x,y-14))/28),q=sinf(6.2832f*ch);F o=nu*sm(200,15,ch)*sm(.5f,3,ch)*sm(22,55,l)*(1-mo);zg+=bo*o*min(1.3f,l*.016f)*q;s2+=o*.5f*q;} // une vague par an sous la chute
   {F p=A[7],g=A[8],c1=fb(p/8,g/150,18,3),c2=fabsf(fb(p/2.6f,g/70,22,3));s2+=1.3f*c1+.5f*c2;zg+=bo*nu*(1-mo)*(1.1f*c1-.9f*c2);} // sillons et bandes allongés dans l'écoulement
   if(sr>.02f){ // séracs : blocs basculés de deux tailles, séparés par des vides
    for(int l=0;l<2;l++){F c=l?6.5f:19;F X=x/c+.18f*fb(x/8,y/8,21,3),Y=y/c+.18f*fb(x/8,y/8,24,3);int a=floorf(X),b=floorf(Y);F f1=9,f2=9;int ia=0,ib=0;F px=0,py=0;for(int v=-1;v<=1;v++)for(int u=-1;u<=1;u++){F qx=a+u+.5f+.75f*(hs(a+u,b+v,l*9+1)-.5f),qy=b+v+.5f+.75f*(hs(a+u,b+v,l*9+2)-.5f),d=max(fabsf(X-qx),fabsf(Y-qy))*.6f+.55f*hypotf(X-qx,Y-qy);if(d<f1){f2=f1;f1=d;ia=a+u;ib=b+v;px=X-qx;py=Y-qy;}else f2=min(f2,d);}
     F g=(f2-f1)*c,am=l?.32f:1;zg+=sr*bo*am*(7.5f*(hs(ia,ib,l*9+3)-.45f)+c*(px*(hs(ia,ib,l*9+4)-.5f)+py*(hs(ia,ib,l*9+5)-.5f))*.8f);F fo=sr*am*13*sm(l?.5f:1.6f,0,g-(sr-.5f)*1.2f)*bo;zg-=fo;cr+=fo;}}
   auto it=M.find(((int64_t)floorf(x/40)<<32)^(uint32_t)(int)floorf(y/40));if(it!=M.end()&&ep>4){F br=.35f*fb(x/2.2f,y/2.2f,61,4),m=0,lv=0;for(int i:it->second){const Crev&c=C[i];F dx=x-c.x,dy=y-c.y,ca=cosf(c.a),sa=sinf(c.a),u=(dx*ca+dy*sa)/c.l;if(fabsf(u)>=1)continue;F t=-dx*sa+dy*ca-c.c*(1-u*u)*2+c.l*.07f*vn(u*3.1f+i,i*.7f,62)+br;F w=c.w*powf(1-u*u,.7f)*(1+.35f*vn(u*7+i*3.3f,i,63))*mix(1,.72f,nv);
      F pont=nv>.5f&&c.w<1.4f?sm(.0f,.25f,vn(u*4+i*1.7f,i*2.1f,64)):0;F d=fabsf(t);if(d<w){F q=c.p*powf(1-d/w,.33f);q=mix(q,.35f,pont);m=max(m,q);}else if(d<w+3)lv=max(lv,(1-(d-w)/3)*min(1.f,c.w));if(c.t==3&&t<0)lv=max(lv,0.f);}
    zg-=min(m,max(0.f,ep*.8f))*bo;cr+=m*bo;zg-=lv*.10f*nv;}
   A[0]=nv*2.2f*bo;A[3]=mo;A[4]=s2;A[5]=sr;}
  // neige au sol : rides de vent, coupelles de fonte
  F zs=r+sn;if(sn>-1.5f){F v=290*.0174533f,wx=-sinf(v),wy=cosf(v),lo=x*wx+y*wy,tr=-x*wy+y*wx,q=sm(-.2f,.7f,sn);zs+=q*(.10f*fb(lo/3.2f,tr/1.1f,51,4)+.30f*fb(x/14,y/14,52,3));F c=.62f,X=x/c+.3f*vn(x,y,53),Y=y/c+.3f*vn(x,y,54);int a=floorf(X),b=floorf(Y);F f=9;for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)f=min(f,hypotf(X-a-i-.2f-.6f*hs(a+i,b+j,55),Y-b-j-.2f-.6f*hs(a+i,b+j,56)));zs+=q*.13f*min(f*f,.8f);}
  if(zg>=zs-.0f&&ep>-6){A[1]=1;A[2]=cr;A[6]=zg-r;if(A[0]>.5f){F v=290*.0174533f,wx=-sinf(v),wy=cosf(v);zg+=sm(.5f,2,A[0])*(cr>0?0:1)*.09f*fb((x*wx+y*wy)/3.2f,(-x*wy+y*wx)/1.1f,51,4);}return zg;}
  A[0]=max(0.f,sn);A[1]=0;A[2]=0;A[3]=0;A[4]=0;A[6]=zs-r;return zs;}};
// Porche : la langue y est un vrai volume, creusé d'une galerie. Surfaces duales sur une boîte autour de la sortie du torrent.
struct Boite{F x,y,a;bool dans(F X,F Y,F m)const{F u=(X-x)*cosf(a)+(Y-y)*sinf(a),v=-(X-x)*sinf(a)+(Y-y)*cosf(a);return u>-32+m&&u<62-m&&fabsf(v)<38-m;}};
static void porche(const Surf&S,const Boite&b,F p,VF&V,vector<int>&T,VF&B){F ca=cosf(b.a),sa=sinf(b.a);int nu=94/p,nv=76/p;auto mon=[&](F u,F v,F&X,F&Y){X=b.x+ca*u-sa*v;Y=b.y+sa*u+ca*v;};VF Z(nu*nv),R(nu*nv),At(nu*nv*9);
 #pragma omp parallel for
 for(int j=0;j<nv;j++)for(int i=0;i<nu;i++){F X,Y;mon(-32+i*p,-38+j*p,X,Y);Z[j*nu+i]=S.z(X,Y,&At[9*(j*nu+i)]);R[j*nu+i]=Z[j*nu+i]-At[9*(j*nu+i)+6];}
 F lo=1e9,hi=-1e9,X,Y;for(int k=0;k<nu*nv;k++){lo=min(lo,R[k]);hi=max(hi,Z[k]);}mon(4,0,X,Y);F sol=R[(int)(38/p)*nu+(int)(36/p)];lo=max(lo,sol-12)-1;hi=min(hi,sol+60)+1;int nz=(hi-lo)/p;auto id=[&](int i,int j,int k){return(size_t)(k*(size_t)nv+j)*nu+i;};VF d((size_t)nu*nv*nz),cv(d.size());
 #pragma omp parallel for
 for(int k=0;k<nz;k++)for(int j=0;j<nv;j++)for(int i=0;i<nu;i++){F u=-32+i*p,v=-38+j*p,z=lo+k*p,q=Z[j*nu+i],g=R[j*nu+i];F s=At[9*(j*nu+i)+1]>.5f?(z-q)*.75f:9; // hors de la glace : vide
  F w=v-2.2f*sinf(u/17),h=z-sol-.10f*max(0.f,u),la=mix(12.f,6.5f,sm(0,45,u)),ha=mix(10.5f,5.f,sm(0,50,u));F t=hypotf(w/la,max(h,0.f)/ha),no=.09f*vn(u/3.2f,v/3.2f,121)+.07f*vn(v/2.1f+z/2.3f,u/2.4f,122);F ga=(1+no-t)*min(la,ha);ga=min(ga,(56-u)*.8f); // galerie
  // niche d'effondrement : tranches de glace parties en arcs autour de l'entrée
  F ar=-99;for(int e=0;e<3;e++){F ru=9+6.5f*e+1.5f*vn(v/7,e,123),rv=15+5*e,top=14.5f+5.5f*e;ar=max(ar,min((1-hypotf((u+4)/ru,w/rv))*min(ru,rv),top-h));}F cr=max(ga,ar);cv[id(i,j,k)]=cr;d[id(i,j,k)]=max(s,cr);}
 // blocs tombés devant l'entrée
 for(int e=0;e<34;e++){F t=mix(1.f,5.f,powf(hs(e,1,131),2.4f))*.5f,u=-15+17*hs(e,2,131),v=(hs(e,3,131)-.5f)*(34-t*4),a=6.28f*hs(e,4,131),q=.7f*(hs(e,5,131)-.5f);int I=(u+32)/p,J=(v+38)/p;F g=R[J*nu+I]+t*.45f;int m=t*2/p+1;for(int k=max(0,(int)((g-lo)/p)-m);k<min(nz,(int)((g-lo)/p)+m);k++)for(int j=max(0,J-m);j<min(nv,J+m);j++)for(int i=max(0,I-m);i<min(nu,I+m);i++){F x=(i-I)*p,y=(j-J)*p,z=lo+k*p-g,x1=x*cosf(a)+y*sinf(a),y1=-x*sinf(a)+y*cosf(a),z1=z*cosf(q)+x1*sinf(q);x1=x1*cosf(q)-z*sinf(q);F s=max({fabsf(x1)*.85f,fabsf(y1),fabsf(z1)*1.5f,fabsf(x1*.6f+y1*.75f+z1*.3f)*1.05f,fabsf(x1*.5f-y1*.3f-z1*.9f)*1.1f})-t*(1+.12f*vn(x+e*9,y+z,132));size_t w=id(i,j,k);if(s<d[w]){d[w]=s;cv[w]=-.8f;}}}
 vector<int> iv(d.size(),-1);int v0=V.size()/3;
 for(int k=0;k<nz-1;k++)for(int j=0;j<nv-1;j++)for(int i=0;i<nu-1;i++){F s[8];int m=0;for(int q=0;q<8;q++){s[q]=d[id(i+(q&1),j+(q>>1&1),k+(q>>2))];m|=(s[q]<0)<<q;}if(!m||m==255)continue;F a=0,c=0,e=0;int t=0;for(int q=0;q<8;q++)for(int g:{1,2,4})if(!(q&g)&&(s[q]<0)!=(s[q|g]<0)){F w=s[q]/(s[q]-s[q|g]);a+=(q&1)+(g==1)*w;c+=(q>>1&1)+(g==2)*w;e+=(q>>2)+(g==4)*w;t++;}F u=-32+(i+a/t)*p,v=-38+(j+c/t)*p,z=lo+(k+e/t)*p,X,Y;mon(u,v,X,Y);iv[id(i,j,k)]=V.size()/3;V.insert(V.end(),{X,Y,z});F at[9];copy_n(&At[9*(j*nu+i)],9,at);F c1=cv[id(i,j,k)];if(c1>-p*1.5f){at[0]=0;at[1]=1;at[2]=c1==-.8f?1.1f:mix(.8f,13.f,sm(6,44,u));at[3]=.45f*sm(1.6f,.1f,z-R[j*nu+i]);}at[1]=1;B.insert(B.end(),at,at+9);}
 auto quad=[&](int a,int c,int e,int g,bool r){if(min({a,c,e,g})<0)return;if(r)swap(c,g);T.insert(T.end(),{a,c,e,a,e,g});};
 for(int k=1;k<nz-1;k++)for(int j=1;j<nv-1;j++)for(int i=1;i<nu-1;i++){bool s=d[id(i,j,k)]<0;if(s!=(d[id(i+1,j,k)]<0))quad(iv[id(i,j-1,k-1)],iv[id(i,j,k-1)],iv[id(i,j,k)],iv[id(i,j-1,k)],s);if(s!=(d[id(i,j+1,k)]<0))quad(iv[id(i-1,j,k-1)],iv[id(i-1,j,k)],iv[id(i,j,k)],iv[id(i,j,k-1)],s);if(s!=(d[id(i,j,k+1)]<0))quad(iv[id(i-1,j-1,k)],iv[id(i,j-1,k)],iv[id(i,j,k)],iv[id(i-1,j,k)],s);}
 printf("porche en %.0f %.0f : %.2f M triangles\n",b.x,b.y,(V.size()/3-v0)*2/1e6);}
// Corniches : le vent d'ouest-nord-ouest pousse la neige au-delà de la crête ; elle surplombe le versant sous le vent.
// On balaie des lignes parallèles au vent ; sur chacune, une crête bordée d'un versant raide porte une corniche, reliée à celle de la ligne voisine.
static void corniches(const Surf&S,F cx,F cy,F ray,VF&V,vector<int>&T,VF&B){const F wx=.9397f,wy=.342f,ps=.45f;const int NL=2*ray/ps,NP=26;struct C{F a,z,k;int l;};vector<vector<C>> L(NL);auto sf=[&](F a,F l,F*A){return S.z(cx+wx*a-wy*l,cy+wy*a+wx*l,A);};
 #pragma omp parallel for schedule(dynamic,8)
 for(int j=0;j<NL;j++){F l=-ray+j*ps;int n=2*ray;VF h(n);for(int i=0;i<n;i++){F a=-ray+i,x=cx+wx*a-wy*l,y=cy+wy*a+wx*l;int k=S.T[0].in(x,y,12)?0:S.T[1].in(x,y,12)?1:2;h[i]=0;for(int q=-2;q<=2;q++)for(int u=-1;u<=1;u++){F X=x-wy*q*1.2f+wx*u,Y=y+wx*q*1.2f+wy*u;h[i]+=(S.T[k].at(X,Y)+max(0.f,S.S[k].at(X,Y)))/15;}}
  for(int i=12;i<n-14;i++){if(h[i]-h[i+7]<3.2f||h[i]-h[i+12]<6.5f||h[i]-h[i-8]>7.5f)continue;bool m=true;for(int q=-4;q<=4;q++)m&=h[i+q]<=h[i]+.06f*abs(q)*(q<0);if(!m)continue;F a=-ray+i,x=cx+wx*a-wy*l,y=cy+wy*a+wx*l;int k=S.T[0].in(x,y,12)?0:S.T[1].in(x,y,12)?1:2;F s=0;for(int q=-14;q<=0;q+=2)s=max(s,S.S[k].at(x+wx*q,y+wy*q));if(s<.25f)continue;L[j].push_back({a,h[i],sm(.2f,1.6f,s)*sm(3,8,h[i]-h[i+7]),-1});}}
 // chaînage des lignes
 vector<vector<pair<int,C>>> P;for(int j=0;j<NL;j++)for(auto&c:L[j]){int b=-1;F bd=9;for(int e=(int)P.size()-1;e>=0;e--){auto&u=P[e].back();int g=j-u.first;if(g<1||g>7)continue;F d=fabsf(u.second.a-c.a);if(d<1.8f+.5f*g&&fabsf(u.second.z-c.z)<1.5f+.4f*g&&d<bd){bd=d;b=e;}}
   if(b>=0){auto u=P[b].back();int g=j-u.first;for(int e=1;e<g;e++){F t=e/(F)g;P[b].push_back({u.first+e,{mix(u.second.a,c.a,t),mix(u.second.z,c.z,t),mix(u.second.k,c.k,t),b}});}}if(b<0){b=P.size();P.push_back({});}c.l=b;P[b].push_back({j,c});}
 int nb=0;F lt=0;for(auto&p:P){int m=p.size();F km=0;for(auto&q:p)km+=q.second.k/m;if(m*ps<14||km<.3f)continue;for(int e=0;e<10;e++)for(int i=1;i<m-1;i++){p[i].second.a=.5f*p[i].second.a+.25f*(p[i-1].second.a+p[i+1].second.a);p[i].second.z=.5f*p[i].second.z+.25f*(p[i-1].second.z+p[i+1].second.z);p[i].second.k=.5f*p[i].second.k+.25f*(p[i-1].second.k+p[i+1].second.k);}
  nb++;lt+=m*ps;if(m*ps>45){C c=p[m/2].second;F l=-ray+p[m/2].first*ps;printf("  %.0f m vers %.0f %.0f %.0f, force %.2f\n",m*ps,cx+wx*c.a-wy*l,cy+wy*c.a+wx*l,c.z,km);}int v0=V.size()/3;for(int i=0;i<m;i++){C c=p[i].second;F l=-ray+p[i].first*ps,x=cx+wx*c.a-wy*l,y=cy+wy*c.a+wx*l,A[9];F bout=sm(0,9,min(i,m-1-i)*ps),K=min(1.f,c.k*1.9f)*bout,O=(.05f+4.4f*K)*(1+.45f*fb(l/7,c.a/40,141,3)+.18f*fb(l/1.6f,3,143,3)),E=.02f+1.25f*K; // avancée, épaisseur
    F s6=sf(c.a-6,l,A)-c.z,s3=sf(c.a-3,l,A)-c.z,f1=sf(c.a+1.3f,l,A)-c.z,f3=sf(c.a+2.6f,l,A)-c.z;const F G[11][2]={{-6,s6-.25f},{-4.4f,mix(s6,s3,.5f)+.12f},{-2.4f,s3*.7f+.35f*E+.05f},{-.4f,.75f*E},{.45f*O,.80f*E},{.82f*O,.42f*E},{O,-.18f*E},{.93f*O,-.75f*E},{.62f*O,-1.05f*E},{.30f*O+.1f,min(f1*.5f,-1.35f*E)},{1.6f,min(f3-.4f,-2.0f*E)}};
    for(int q=0;q<NP;q++){F t=q*9.999f/(NP-1);int g=t;t-=g;auto cr=[&](int d){F a=G[max(0,g-1)][d],b=G[g][d],e=G[min(10,g+1)][d],f=G[min(10,g+2)][d];return b+.5f*t*(e-a+t*(2*a-5*b+4*e-f+t*(3*(b-e)+f-a)));};F a=cr(0),z=cr(1);bool des=q>NP*.6f;z+=(des?.10f:.05f)*fb(l/1.3f,a*1.3f,145,3)*bout;V.insert(V.end(),{x+wx*a,y+wy*a,c.z+z});F at[9]={2.4f,0,0,0,0,0,1,0,0};B.insert(B.end(),at,at+9);}}
  for(int i=0;i<m-1;i++)for(int q=0;q<NP-1;q++){int a=v0+i*NP+q,b=a+1,d=a+NP,e=d+1;T.insert(T.end(),{a,d,e,a,e,b});}}
 printf("corniches : %d, %.0f m en tout\n",nb,lt);}
static void maille(const Surf&S,const VF&P,int nx,int ny,const char*nom,F seuil,const vector<Boite>&BO,const F*oeil=nullptr){size_t N=nx*(size_t)ny;VF Z(N),A(N*9);
 #pragma omp parallel for schedule(dynamic,8)
 for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){size_t k=j*(size_t)nx+i;Z[k]=S.z(P[2*k],P[2*k+1],&A[9*k]);}
 // vue : ce qu'une crête de glace cache nettement n'est pas maillé
 vector<char> cache(N);if(oeil)for(int i=0;i<nx;i++){F m=-9;for(int j=0;j<ny;j++){size_t k=j*(size_t)nx+i;F d=hypotf(P[2*k]-oeil[0],P[2*k+1]-oeil[1]),a=(Z[k]-oeil[2])/d;cache[k]=d>50&&a<m-.03f-3/d;m=max(m,a);}}
 vector<int> id(N,-1),T;VF V,B;auto som=[&](size_t k){if(id[k]<0){id[k]=V.size()/3;V.insert(V.end(),{P[2*k],P[2*k+1],Z[k]});B.insert(B.end(),&A[9*k],&A[9*k]+9);}return id[k];};
 for(int j=0;j<ny-1;j++)for(int i=0;i<nx-1;i++){size_t k=j*(size_t)nx+i,q[4]={k,k+1,k+nx+1,k+nx};
  // une nappe de neige tendue sur une falaise passerait devant la roche, qui est en retrait : on ne la maille pas
  {F a=1e9,b=-1e9,g=0;for(size_t w:q){a=min(a,Z[w]);b=max(b,Z[w]);g=max(g,A[9*w+1]);}if(g<.5f&&b-a>2.4f*hypotf(P[2*q[0]]-P[2*q[2]],P[2*q[0]+1]-P[2*q[2]+1]))continue;}
  if(max({A[9*q[0]+6],A[9*q[1]+6],A[9*q[2]+6],A[9*q[3]+6]})<seuil||any_of(BO.begin(),BO.end(),[&](const Boite&b){return b.dans(P[2*q[0]],P[2*q[0]+1],3)&&b.dans(P[2*q[2]],P[2*q[2]+1],3);})||(cache[q[0]]&&cache[q[1]]&&cache[q[2]]&&cache[q[3]]))continue;int a=som(q[0]),b=som(q[1]),c=som(q[2]),d=som(q[3]);T.insert(T.end(),{a,b,c,a,c,d});}
 if(oeil)corniches(S,oeil[0],oeil[1],700,V,T,B);
 for(auto&b:BO)porche(S,b,oeil?cl(.0016f*hypotf(b.x-oeil[0],b.y-oeil[1]),.25f,.7f):.5f,V,T,B);
 for(F v:V)if(!isfinite(v)){fputs("sommet invalide\n",stderr);exit(1);}
 FILE*f=fopen(nom,"wb");int h[2]={(int)V.size()/3,(int)T.size()/3};fwrite(h,4,2,f);fwrite(V.data(),4,V.size(),f);fwrite(T.data(),4,T.size(),f);fwrite(B.data(),4,B.size(),f);fclose(f);printf("glace et neige : %.2f M triangles\n",h[1]/1e6);}
int main(int c,char**v){if(c<4){puts("voir l'en-tête de glace.cpp");return 1;}string m=v[1],O=string(v[2]);if(O.back()!='/')O+="/";if(m=="calcul"){F e=atof(v[3]);return calcul(O,e,c>4?atof(v[4]):e);}
 if(m=="vue"&&c>8){Surf S(O);F cx=atof(v[3]),cy=atof(v[4]),cz=atof(v[5]),a0=atan2f(atof(v[7])-cy,atof(v[6])-cx),de=(c>9?atof(v[9]):50)*.0174533f;const int nx=1400;const F ra=1.0055f;int ny=logf(15000/1.2f)/logf(ra);VF P(2*(size_t)nx*ny);for(int j=0;j<ny;j++){F d=1.2f*powf(ra,j);for(int i=0;i<nx;i++){F a=a0-de+2*de*i/(nx-1);P[2*(j*(size_t)nx+i)]=cx+cosf(a)*d;P[2*(j*(size_t)nx+i)+1]=cy+sinf(a)*d;}}{const F o[3]={cx,cy,cz};vector<Boite> BO;for(size_t q=0;q<S.PO.size();q+=4)if(hypotf(S.PO[q]-cx,S.PO[q+1]-cy)<1600&&fabsf(remainderf(atan2f(S.PO[q+1]-cy,S.PO[q]-cx)-a0,6.2831853f))<de)BO.push_back({S.PO[q],S.PO[q+1],S.PO[q+2]});maille(S,P,nx,ny,v[8],-.4f,BO,o);};return 0;}
 if(m=="zone"&&c>7){Surf S(O);F cx=atof(v[3]),cy=atof(v[4]),l=atof(v[5]),p=atof(v[6]);int n=l/p+1.5f;VF P(2*(size_t)n*n);for(int j=0;j<n;j++)for(int i=0;i<n;i++){P[2*(j*(size_t)n+i)]=cx-l/2+i*p;P[2*(j*(size_t)n+i)+1]=cy-l/2+j*p;}vector<Boite> BO;for(size_t q=0;q<S.PO.size();q+=4)if(max(fabsf(S.PO[q]-cx),fabsf(S.PO[q+1]-cy))<l/2-45)BO.push_back({S.PO[q],S.PO[q+1],S.PO[q+2]});maille(S,P,n,n,v[7],-.3f,BO);return 0;}return 1;}
