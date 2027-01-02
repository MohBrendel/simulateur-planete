// regle roche sortie sol.bin : lit des reglages (Taillant, Sol.h) sur l'entree et ecrit dans sortie, pour chacun, le sol a 4 m de deux montagnes de 4,4 km, toutes de cette roche. massifs.py --regle s'en sert.
#include <cstdio>
namespace NuagesSol{struct Taillant;} extern NuagesSol::Taillant regle;
#define REGLE regle
#include "../Nuages/Source/Nuages/Erosion.h"
using namespace NuagesSol; Taillant regle{};
int main(int c,char**v){if(c<4)return 1;const int roche=atoi(v[1]);static Terrain S;if(!S.Charge(v[3]))return 1;for(auto&x:S.C.Roche)x=uint8_t(roche);struct Q{int f,i,j;};std::vector<Q> q;const double P[2][2]={{29,-114.8},{48.6,11.2}};
for(auto&p:P){double a=p[0]*Pi/180,b=p[1]*Pi/180;D3 n{std::cos(a)*std::cos(b),std::cos(a)*std::sin(b),std::sin(a)};auto M=Manquent(S,n,7000.);std::vector<std::shared_ptr<const Carreau>> r(M.size());
#pragma omp parallel for schedule(dynamic)
for(int i=0;i<int(M.size());++i)r[i]=Taille_(S.C,M[i].f,M[i].i,M[i].j);for(size_t i=0;i<M.size();++i)S.Fins.Pose(M[i].f,M[i].i,M[i].j,r[i]);
for(int f=0;f<6;++f){const Face&F=LaFace(f);double z=Dot(n,F.n);if(z<.5)continue;double x=std::atan(Dot(n,F.u)/z),y=std::atan(Dot(n,F.v)/z);if(std::max(std::fabs(x),std::fabs(y))>Pi/4)continue;const double t=Carreau::COTE_M/8.;int I=int((x+Pi/4)*R/t),J=int((y+Pi/4)*R/t);for(int k=0;k<4;++k)q.push_back({f,I+k%2,J+k/2});break;}}
fprintf(stderr,"%zu carreaux\n",q.size());
for(;;){float*g=&regle.dur;for(int k=0;k<10;++k)if(scanf("%f",g+k)!=1)return 0;std::vector<std::shared_ptr<const Carreau>> r(q.size());
#pragma omp parallel for schedule(dynamic)
for(int i=0;i<int(q.size());++i)r[i]=Affine(S,q[i].f,q[i].i,q[i].j);
S.Pres.Cases.reset(new Carreaux::FCase[Carreaux::CASES]);S.Pres.Garde.clear();S.Pres.Nombre=0;for(size_t i=0;i<q.size();++i)S.Pres.Pose(q[i].f,q[i].i,q[i].j,r[i]);constexpr int N=1100;std::vector<float>z(size_t(2)*N*N);
#pragma omp parallel for schedule(dynamic,20)
for(int j=0;j<2*N;++j)for(int i=0;i<N;++i){const Q&o=q[j/N*4];const double t=Carreau::COTE_M/8.,s=4.;z[size_t(j)*N+i]=S.Lis(Direction(o.f,-Pi/4+(o.i*t+200.+i*s)/R,-Pi/4+(o.j*t+200.+(j%N)*s)/R),4.f).h;}
FILE*f=fopen(v[2],"wb");fwrite(z.data(),4,z.size(),f);fclose(f);printf("ok\n");fflush(stdout);}}
