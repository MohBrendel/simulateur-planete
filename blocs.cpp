// ÉTAPE 3 : les blocs. a) formes de roches cassées, b) empilement : chaque bloc tombe, roule jusqu'à un creux, se cale, et le tas monte.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <array>
#include <map>
#include <algorithm>
#include <cstdint>
#include <random>
#include <string>
using namespace std;typedef float F;typedef array<F,3> V3;static mt19937 R(3);static F U(){return uniform_real_distribution<F>(0,1)(R);}static F Nn(){return normal_distribution<F>(0,1)(R);}
static F cl(F x,F a,F b){return x<a?a:x>b?b:x;}static F sm(F a,F b,F x){x=cl((x-a)/(b-a),0,1);return x*x*(3-2*x);}
static F h3(int x,int y,int z,int s){uint32_t h=x*374761393u^y*668265263u^z*2147483647u^s*1274126177u;h=(h^h>>13)*1274126177u;return (h^h>>16)*2.3283064e-10f;}
static F vn(V3 p,int s){int a=floorf(p[0]),b=floorf(p[1]),c=floorf(p[2]);F u=p[0]-a,v=p[1]-b,w=p[2]-c,r=0;u=u*u*(3-2*u);v=v*v*(3-2*v);w=w*w*(3-2*w);for(int k=0;k<8;k++)r+=h3(a+(k&1),b+(k>>1&1),c+(k>>2),s)*((k&1)?u:1-u)*((k>>1&1)?v:1-v)*((k>>2)?w:1-w);return r*2-1;}
static F fb(V3 p,int s,int o){F t=0,a=.5;for(int i=0;i<o;i++){t+=a*vn(p,s+i);for(auto&q:p)q=q*2.07f+1.7f;a*=.5f;}return t;}
static F mix2(F a,F b,F t){return a+(b-a)*t;}
static V3 nz(V3 a){F l=sqrtf(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);return{a[0]/l,a[1]/l,a[2]/l};}static F dt(V3 a,V3 b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
// Roche : bloc limité par des plans de fracture (bancs + diaclases), coins cassés, arêtes usées, surface rugueuse
static void roche(int id,int genre){vector<V3> v={{-1,1.618,0},{1,1.618,0},{-1,-1.618,0},{1,-1.618,0},{0,-1,1.618},{0,1,1.618},{0,-1,-1.618},{0,1,-1.618},{1.618,0,-1},{1.618,0,1},{-1.618,0,-1},{-1.618,0,1}};for(auto&p:v)p=nz(p);
 vector<array<int,3>> f={{0,11,5},{0,5,1},{0,1,7},{0,7,10},{0,10,11},{1,5,9},{5,11,4},{11,10,2},{10,7,6},{7,1,8},{3,9,4},{3,4,2},{3,2,6},{3,6,8},{3,8,9},{4,9,5},{2,4,11},{6,2,10},{8,6,7},{9,8,1}};
 for(int k=0;k<6;k++){map<pair<int,int>,int> m;vector<array<int,3>> g;auto mi=[&](int a,int b){auto q=minmax(a,b);auto it=m.find(q);if(it!=m.end())return it->second;v.push_back(nz({v[a][0]+v[b][0],v[a][1]+v[b][1],v[a][2]+v[b][2]}));return m[q]=(int)v.size()-1;};for(auto&t:f){int a=mi(t[0],t[1]),b=mi(t[1],t[2]),c=mi(t[2],t[0]);g.push_back({t[0],a,c});g.push_back({t[1],b,a});g.push_back({t[2],c,b});g.push_back({a,b,c});}f=g;}
 struct Pn{V3 n;F d;};vector<Pn> P;
 V3 ex={1,0,0},ey=nz({.18f*Nn(),1,.1f*Nn()}),ez=nz({.12f*Nn(),.12f*Nn(),1});F a=1,b=.62f+.3f*U(),c=genre==1?.28f+.16f*U():.48f+.3f*U(); // genre 1 : dalle ; 3 : lame dressée
 if(genre==3){b=.18f+.16f*U();a=.30f+.22f*U();c=1;}
 for(int s:{-1,1}){auto ad=[&](V3 n,F d){V3 q=nz({s*n[0]+.13f*Nn(),s*n[1]+.13f*Nn(),s*n[2]+.13f*Nn()});P.push_back({q,d*(.9f+.2f*U())});};ad(ex,a);ad(ey,b);ad(ez,c);}
 int nb=genre==2?16:5+R()%6;for(int k=0;k<nb;k++){V3 n=nz({Nn(),Nn(),Nn()});if(genre==3){n[2]=k<4?.55f+.5f*U():.35f*fabsf(n[2]);n=nz(n);}F e=sqrtf(powf(a*n[0],2)+powf(b*n[1],2)+powf(c*n[2],2));P.push_back({n,e*(genre==2?1.02f+.06f*U():genre==3&&k<4?.62f+.28f*U():1.0f+.25f*U())});}
 F us=genre==2?.10f:.022f;int sd=id*31;FILE*o=fopen(("out/roche"+to_string(id)+".obj").c_str(),"w");
 for(auto&p:v){F s=0;F k=1/us;F m=1e9;for(auto&q:P){F t=dt(p,q.n);if(t>.02f)m=min(m,q.d/t);}for(auto&q:P){F t=dt(p,q.n);if(t>.02f)s+=expf(-(q.d/t-m)*k);}F r=m-us*logf(s);V3 q={p[0]*r,p[1]*r,p[2]*r};
  F n1=fb({q[0]*2.2f,q[1]*2.2f,q[2]*2.2f},sd,5),n2=fb({q[0]*9,q[1]*9,q[2]*11},sd+9,4);F lit=vn({q[0]*1.1f,q[1]*1.1f,q[2]*13+n1*1.2f},sd+20);F ec=sm(.12f,.2f,fabsf(vn({q[0]*3.1f,q[1]*3.1f,q[2]*3.1f},sd+30))); // éclats
  r*=1+(genre==2?.05f:.085f)*n1+.022f*n2+(genre==2?.0f:.022f)*lit-.018f*(1-ec);fprintf(o,"v %.5f %.5f %.5f\n",p[0]*r,p[1]*r,p[2]*r);}
 for(auto&t:f)fprintf(o,"f %d %d %d\n",t[0]+1,t[1]+1,t[2]+1);fclose(o);}
struct Rl{int n;F dx,x0,y0;vector<F> h,sed,trav,src;F at(const vector<F>&a,F x,F y)const{x=cl((x-x0)/dx,0,n-1.01f);y=cl((y-y0)/dx,0,n-1.01f);int i=x,j=y;F u=x-i,v=y-j;size_t k=j*(size_t)n+i;return(a[k]*(1-u)+a[k+1]*u)*(1-v)+(a[k+n]*(1-u)+a[k+n+1]*u)*v;}};
int main(int ac,char**av){ // blocs cx cy coté
 int nr=32;F ex=ac>5?atof(av[5])/2:0;const char*nom=ac>6?av[6]:"out/blocs_a.bin";for(int i=0;i<nr;i++)roche(i,i<13?0:i<20?1:i<24?2:3);if(ac<4)return 0;
 Rl g;string D(nom);D=D.substr(0,D.find('/')+1);FILE*f=fopen((D+"relief.bin").c_str(),"rb");F hd[4];if(!f||fread(hd,4,4,f)!=4){fprintf(stderr,"pas de relief dans %s : la sortie doit être dans un dossier outN/\n",D.c_str());return 1;}g.n=hd[0];g.dx=hd[1];g.x0=hd[2];g.y0=hd[3];for(auto*a:{&g.h,&g.sed,&g.trav}){a->resize(g.n*(size_t)g.n);if(!fread(a->data(),4,a->size(),f))return 1;}g.src.resize(g.h.size());if(fseek(f,16+24L*(long)g.h.size(),SEEK_SET)||!fread(g.src.data(),4,g.src.size(),f))return 1;fclose(f);
 // blocs crete 0 0 0 0 sortie : dalles empilées et lames dressées le long des lignes de crête
 if(string(av[1])=="crete"){vector<array<F,10>> O;int nl=0;auto H=[&](F x,F y){return g.at(g.h,x,y);};
  for(int j=14;j<g.n-14;j++)for(int i=14;i<g.n-14;i++){F x=g.x0+i*g.dx,y=g.y0+j*g.dx,h=H(x,y),b=0,ux=1,uy=0;if(g.at(g.sed,x,y)>.5f)continue;for(int k=0;k<8;k++){F a=k*.3927f,c=cosf(a),s=sinf(a),m=h-max(H(x+9*c,y+9*s),H(x-9*c,y-9*s));if(m>b&&h>=H(x+2*c,y+2*s)-.25f&&h>=H(x-2*c,y-2*s)-.25f){b=m;ux=c;uy=s;}}
   if(b<3)continue;V3 q={x/34,y/34,0};F gr=sm(-.15f,.35f,vn(q,91)),f=sm(3,9,b);int nb=U()<.55f*f+.12f?1+(U()<.4f):0;for(int k=0;k<nb;k++){F X=x+Nn()*1.1f,Y=y+Nn()*1.1f;bool la=U()<.05f+.17f*gr*f;F r=la?1.6f+3.6f*powf(U(),1.7f)*(.6f+.6f*gr):.45f+1.9f*powf(U(),1.8f);
     {int vide=0;for(int q=0;q<8;q++){F w=q*.785f;vide+=H(X+(r*.7f+1.5f)*cosf(w),Y+(r*.7f+1.5f)*sinf(w))<H(X,Y)-1.3f*r-1.5f;}if(vide>(la?5:3))continue;} // sommet trop étroit : rien n'y tient
     // la dalle penche en travers de la crête, la lame reste presque droite
     F t=(la?.16f:.42f)*Nn();V3 n=nz({ux*t+.12f*Nn(),uy*t+.12f*Nn(),1});int id=la?24+R()%8:U()<.6f?13+R()%7:R()%13;nl+=la;O.push_back({X,Y,H(X,Y)+r*(la?.42f:.12f),r,n[0],n[1],n[2],atan2f(uy,ux)+1.571f+.35f*Nn(),(F)id,U()});}}
  FILE*o=fopen(nom,"wb");fwrite(O.data(),40,O.size(),o);fclose(o);printf("%zu pièces de crête, dont %d lames\n",O.size(),nl);return 0;}
 F cx=atof(av[1]),cy=atof(av[2]),L=atof(av[3]),px=ac>4?atof(av[4]):.05f;int n=L/px;F x0=cx-L/2,y0=cy-L/2;vector<F> z(n*(size_t)n);for(int j=0;j<n;j++)for(int i=0;i<n;i++)z[j*(size_t)n+i]=g.at(g.h,x0+i*px,y0+j*px);
 vector<array<F,10>> O;double posee=0;
 // du plus gros au plus petit par vagues : les petits comblent les vides entre les gros, comme dans un vrai pierrier
 struct Vg{F d0,d1;F couv;};F lim=px*2.4f;vector<Vg> W={{1.8f,5.f,.14f},{.8f,1.8f,.34f},{.4f,.8f,.6f},{.2f,.4f,.85f},{.1f,.2f,.8f},{.05f,.1f,.6f}};
 for(auto&w:W){if(w.d1<lim)break;F dm=(w.d0+w.d1)/2;long N=w.couv*L*L/(dm*dm*.55f);for(long k=0;k<N;k++){F x=x0+U()*L,y=y0+U()*L,s=g.at(g.sed,x,y),tr=g.at(g.trav,x,y);
   F gros=max((D!="out/")?.45f:0.f,sm(5,130,tr));const F nu_=(D!="out/")?.75f:.28f;F pr=s>.25f?1:s>.05f?.8f:nu_*((D!="out/")?.06f+.94f*sm(.05f,.45f,vn({x/21.f,y/21.f,3},78)+.5f*vn({x/8.f,y/8.f,3},79)):1); // hors éboulis : quelques pierres isolées
   if(w.d0>=.8f)pr*=mix2(.03f,1.f,gros);else if(w.d0>=.4f)pr*=mix2(.25f,1.f,gros);else if(w.d0<.2f)pr*=mix2(1.f,.55f,gros);
   {F q=1,hx=(g.at(g.h,x+q,y)-g.at(g.h,x-q,y))/2,hy=(g.at(g.h,x,y+q)-g.at(g.h,x,y-q))/2,p=hypotf(hx,hy);if(p>.92f||(s<.2f&&p>.5f))continue;} // là, la roche nue est en 3D
   {const int a=cl(lroundf((x-g.x0)/g.dx),0,g.n-1),b=cl(lroundf((y-g.y0)/g.dx),0,g.n-1),u=g.src[b*(size_t)g.n+a];if(s>.05f&&u>=41)pr*=u==44?.35f:u==41?.12f:u==42||u==43?0:.01f;} // sol meuble de geo.hpp (ALLU = 41) : des pierres dans la moraine et les alluvions, presque aucune dans la terre, aucune dans le sable et le lœss
   if(fabsf(x-cx)<ex&&fabsf(y-cy)<ex)continue;F am=.5f+.8f*(vn({x/6.f,y/6.f,1},77)*.5f+.5f);if(U()>pr*am)continue;
   F D=w.d0*powf(w.d1/w.d0,powf(U(),1.5f)),r=D/2;int e=max(1,int(r*.8f/px));int i=(x-x0)/px,j=(y-y0)/px;
   for(int st=0;st<14;st++){if(i<e||j<e||i>=n-e||j>=n-e)break;F gx=(z[j*(size_t)n+i+e]-z[j*(size_t)n+i-e])/(2*e*px),gy=(z[(j+e)*(size_t)n+i]-z[(j-e)*(size_t)n+i])/(2*e*px),q=hypotf(gx,gy);if(q<.76f+.22f*U())break;i-=lroundf(gx/q*e*.7f);j-=lroundf(gy/q*e*.7f);}
   if(i<e||j<e||i>=n-e||j>=n-e)continue;F gx=(z[j*(size_t)n+i+e]-z[j*(size_t)n+i-e])/(2*e*px),gy=(z[(j+e)*(size_t)n+i]-z[(j-e)*(size_t)n+i])/(2*e*px);
   if(hypotf(gx,gy)>1.05f)continue; // trop raide : rien n'y tient
   // appui moyen sous le bloc, enfoncement d'un tiers de l'épaisseur
   F mo=0,hi=-1e9;int c=0;for(int b=-e;b<=e;b+=max(1,e/3))for(int a=-e;a<=e;a+=max(1,e/3)){if(a*a+b*b>e*e)continue;F v=z[(j+b)*(size_t)n+i+a]-gx*a*px-gy*b*px;mo+=v;hi=max(hi,v);c++;}mo/=c;F ap=mix2(mo,hi,.35f);
   int id=R()%20;if(U()<.04f)id=20+R()%4;F ep=id<13?.6f:id<20?.36f:.7f;F t=.22f+.5f*powf(U(),3);V3 N3=nz({-gx+t*Nn()*.6f,-gy+t*Nn()*.6f,1});F zc=ap+r*ep*.42f;
   O.push_back({x0+i*px,y0+j*px,zc,r,N3[0],N3[1],N3[2],U()*6.283f,(F)id,U()});posee+=D*D*D*.35;
   for(int b=-e;b<=e;b++)for(int a=-e;a<=e;a++){F q=(a*a+b*b)/(F)(e*e);if(q>1)continue;F v=zc+gx*a*px+gy*b*px+r*ep*.85f*sqrtf(1-q*.85f);F&Z=z[(j+b)*(size_t)n+i+a];Z=max(Z,v);}}
  printf("calibre %.2f-%.2f m : %zu blocs au total\n",w.d0,w.d1,O.size());fflush(stdout);}
 f=fopen(nom,"wb");fwrite(O.data(),40,O.size(),f);fclose(f);printf("%zu blocs, %.0f m3\n",O.size(),posee);}
