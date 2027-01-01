// Le menu « Generer ma planete » : les cartes se lisent et se dessinent, la souris tourne le globe, et la demande ne dit que ce qui change
#include <filesystem>
#include <fstream>
#include <sstream>
#define private public
#define protected public
#include "plugin.h"
namespace fs=std::filesystem;
int main(){
 auto pres=[](double a,double b,double e){if(!(std::abs(a-b)<=e)){printf("%g au lieu de %g\n",a,b);assert(0);}};
 // une carte ou le rouge dit la longitude, le vert la latitude, et la valeur la latitude de -90 a 90
 const int L=360,H=180,l=40,h=8;auto carte=[&](const char*unite){std::string o="360|180|40|8|-90|90|"+std::string(unite);o.resize(256);for(int y=0;y<H;y++)for(int x=0;x<L;x++)for(int k:{0,(H-1-y)*255/(H-1),x*255/(L-1),(H-1-y)*255/(H-1)})o+=char(k);o+=std::string(l*h*4,'\x7f');return o;};
 const std::string o=carte("deg");NuagesAtlas::FCarte C;assert(C.Charge((const uint8_t*)o.data(),o.size())&&C.Unite=="deg"&&C.L==L&&C.Lh==h);NuagesAtlas::FCarte F;for(size_t n:{size_t(0),size_t(100),o.size()-1})assert(!F.Charge((const uint8_t*)o.data(),n));std::string faux=o;faux[0]='9';faux[1]='9';assert(!F.Charge((const uint8_t*)faux.data(),faux.size()));
 pres(atof(C.Lit(.5,0).c_str()),28.6,1.2);{const std::string n=carte("Mer;Gres;Sable");NuagesAtlas::FCarte N;assert(N.Charge((const uint8_t*)n.data(),n.size()));assert(N.Lit(-1.5707,0)=="Mer"&&N.Lit(1.5,0).empty());}
 // un lieu connu tombe au milieu, le globe se ferme a l'antimeridien, et ce qu'on tire suit la souris
 NuagesAtlas::FVue V;V.L=900;V.H=700;double a,b,c;for(bool g:{true,false}){V.bGlobe=g;V.Zoom=3;V.Lat=.3;V.Lon=3.1;V.Cadre();assert(V.Lieu(450,350,a,b,c));pres(a,.3,2e-3);pres(b,3.1,2e-3);assert(V.Lieu(520,350,a,b,c)&&std::abs(b)<=NuagesAtlas::Pi);double a0,b0;V.Lieu(450,350,a0,b0,c);V.Tire(20,10);assert(V.Lieu(470,360,a,b,c));pres(a,a0,.004);pres(std::remainder(b-b0,2*NuagesAtlas::Pi),0,.006);}
 V=NuagesAtlas::FVue();V.L=900;V.H=700;V.Lat=V.Lon=0;assert(!V.Lieu(2,2,a,b,c));std::vector<uint8_t>p(900*4);NuagesAtlas::Ligne(C,V,350,p.data());assert(p[3]==255&&p[0]<20);pres(p[450*4+2],127,3);pres(p[450*4+1],127,3);assert(p[350*4+2]<p[550*4+2]);      // l'est est a droite
 // l'acteur, avec un faux genere.py
 const std::string t=std::string(DOSSIER)+"/Generation";fs::create_directories(t);
 {std::ofstream s(t+"/faux.py");s<<"import sys,shutil\nd=sys.argv[2]\nopen(d+'/appel.txt','w').write(' '.join(sys.argv[1:]))\nshutil.copy(d+'/modele',d+'/'+('plaques' if sys.argv[1]=='--calcule' else 'satellite')+'.carte')\nopen(d+'/etat.txt','w').write('1.000|Planete prete')\n";std::ofstream m(t+"/modele",std::ios::binary);m<<o;}
 ANuagesGeneration A;A.BeginPlay();A.Dossier=FString(t);A.Python=FString("python3");A.Programme=FString(t+"/faux.py");assert(A.Demande().s=="8"&&A.Image);
 A.Tirage=12;A.Valeurs[0]=14;A.Valeurs[7]=101.5f;assert(A.Demande().s=="12 plaques=14 soleil=101.5");A.Tick(1);assert(A.Monde.Points.empty()&&A.Toile);      // rien a montrer : un fond uni
 A.Garde();assert(!A.Travaille());A.Genere();assert(A.Travaille());A.Tick(1);assert(!A.Travaille()&&A.bNeuve&&A.Progres==1&&A.Existe[2]&&!A.Existe[0]&&A.Monde.L==L);      // le satellite manque : les plaques en attendant
 {std::ifstream s(t+"/appel.txt");std::string x;std::getline(s,x);assert(x=="--calcule "+t+" 12 plaques=14 soleil=101.5");}
 auto*J=(APlayerController*)A.GetController();auto&S=FSlateApplication::Get().souris;S=FVector2D(450,350);A.Tick(.01f);const int n=A.Toile->envois;A.Tick(.01f);assert(A.Toile->envois==n&&!A.Lieu.IsEmpty());      // rien ne bouge : rien n'est redessine
 const double lon=A.Regard.Lon;J->gauche=true;S=FVector2D(480,350);A.Tick(.01f);assert(A.Regard.Lon<lon&&A.Toile->envois==n+1);J->gauche=false;J->molette=1;A.Tick(.01f);J->molette=0;pres(A.Regard.Zoom,1.25,1e-6);S=FVector2D(-50,10);A.Tick(.01f);assert(A.Lieu.IsEmpty());
 FGeometry::taille=FVector2D(3200,1800);A.Tick(.01f);assert(A.Toile->L==1600&&A.Toile->H==900);A.Garde();A.Tick(1);assert(!A.bNeuve&&A.Existe[0]);A.Montre(0);A.EnGlobe(false);A.Tick(.01f);assert(A.Monde.L==L);
 // l'accueil : sans planete gardee rien a visiter, puis la visite se prepare, et la planete tourne seule. On change de partie une fois « Chargement » affiche, sans perdre ni les reglages ni le calcul en cours
 auto ecrit=[&](const char*f,const char*x){std::ofstream(t+"/"+f)<<x;};fs::remove(t+"/planete.txt");fs::remove(t+"/visite.txt");A.Tick(1);assert(A.Visite==ENuageVisite::Rien);ecrit("planete.txt","12-34");A.Tick(1);assert(A.Visite==ENuageVisite::APreparer);ecrit("visite.txt","12-33");A.Tick(1);assert(A.Visite==ENuageVisite::APreparer);
 A.Prepare();assert(A.Travaille());A.Tick(1);assert(!A.bNeuve);{std::ifstream s(t+"/appel.txt");std::string x;std::getline(s,x);assert(x=="--visite "+t);}ecrit("visite.txt","12-34");ecrit("../courants.bin","");A.Tick(1);assert(A.Visite==ENuageVisite::Prete);
 A.Montre(0);A.EnGlobe(true);A.Tick(.01f);const double l0=A.Regard.Lon;for(int i=0;i<30;i++)A.Tick(.05f);pres(std::remainder(A.Regard.Lon-l0,2*NuagesAtlas::Pi),-1.5*NuagesAtlas::Pi/60,.006);A.bAccueil=false;const double l1=A.Regard.Lon;for(int i=0;i<9;i++)A.Tick(.05f);assert(A.Regard.Lon==l1);
 // un clic sans tirer choisit une terre, l'arrete de tourner et l'entoure ; en mer ou en tirant, rien
 {A.bAccueil=true;S=FVector2D(1600,900);A.Regard.Lat=.5;A.Regard.Lon=1;auto clic=[&](double dx){J->vient=true;A.Tick(.01f);J->vient=false;S.X+=dx;J->lache=true;A.Tick(.01f);J->lache=false;S.X-=dx;};clic(40);assert(A.Choix.IsEmpty());clic(0);assert(!A.Choix.IsEmpty());pres(A.ChoixLat,.5,.01);pres(std::remainder(A.ChoixLon-1,2*NuagesAtlas::Pi),0,.02);const double l=A.Regard.Lon;A.Tick(.05f);assert(A.Regard.Lon==l);
 for(bool g:{true,false}){NuagesAtlas::FVue W=A.Regard;W.bGlobe=g;double x,y,a,b,c;assert(W.Ecran(.7,1.4,x,y)&&W.Lieu(x,y,a,b,c));pres(a,.7,1e-4);pres(b,1.4,1e-4);}double x,y;assert(!A.Regard.Ecran(-.5,1-3,x,y));
 A.Visiter(true);assert(NuagesArrivee().bPied&&NuagesArrivee().Sol==0);pres(std::asin(NuagesAncre().z),.5,.01);assert(FString(A.Vers)=="Visite");A.Vers=nullptr;A.Visiter(false);assert(!NuagesArrivee().bPied&&NuagesArrivee().Nuages==1);A.Vers=nullptr;
 A.Regard.Lat=-.5;clic(0);assert(A.Choix.IsEmpty());A.bAccueil=false;auto*C=(APlayerController*)A.GetController();NuagesAttend(C,true);NuagesAttend(C,true);NuagesAttend(C,false);}
 {std::ofstream s(t+"/lent.py");s<<"import time\ntime.sleep(4)\n";}A.Programme=FString(t+"/lent.py");A.Genere();assert(A.Travaille());A.Part("Visite");for(int i=0;i<3;i++){A.Tick(.01f);assert(UGameplayStatics::ouvre.empty());}A.Tick(.01f);assert(UGameplayStatics::ouvre=="/Game/Nuages/Visite");A.EndPlay(EEndPlayReason::LevelTransition);assert(A.Travaille());
 {ANuagesGeneration B;B.BeginPlay();assert(B.Travaille()&&B.Tirage==12&&B.Valeurs[0]==14&&B.bAccueil);B.EndPlay(EEndPlayReason::Quit);assert(!B.Travaille());}
 {auto*C=(APlayerController*)A.GetController();assert(!NuagesPause(C,false)&&NuagesPause(C,true)&&NuagesPause(C,false)&&!NuagesPause(C,true));}
 A.Python=FString();A.Genere();assert(!A.Travaille());A.EndPlay(EEndPlayReason::Type{});puts("Tout est bon.");}
