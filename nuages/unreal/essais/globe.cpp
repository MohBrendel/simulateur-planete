// Le globe : la meteo lue sous l'oeil, et un vol qui ne traverse jamais le sol et garde le haut en haut
#define private public
#define protected public
#include "plugin.h"
int main(){
 // vent d'ouest de 10 m/s partout, 1000 hPa, temperature : 280 K + 1 par image + 10 fois l'est de la carte ; zone centree en (0,0), 20 K plus chaude
 const int I=4,H=18,C=8;std::vector<float>v{I,3,.2f,4,180.5f,1,0,0,0,1,0,0,0,1,H,C};
 for(int g=0;g<2;g++)for(int i=0;i<I;i++)for(int c=0;c<5;c++){int h=g?C:H;for(int y=0;y<h;y++)for(int x=0;x<2*h;x++){double lo=g?0:((x+.5)/h-1)*UE_PI;v.push_back(c==0?280+i+(g?20:0):c==1?-10*sin(lo):c==2?10*cos(lo):c==3?0:1e5);}}
 TArray<uint8>o;o.v.resize(v.size()*4);memcpy(o.v.data(),v.data(),o.v.size());FGlobeMeteo M;assert(M.Charge(o));auto pres=[](double a,double b,double e){if(std::abs(a-b)>e){printf("%g au lieu de %g\n",a,b);assert(0);}};
 auto N=[](double la,double lo){la*=UE_PI/180;lo*=UE_PI/180;return FVector(cos(la)*cos(lo),cos(la)*sin(lo),sin(la));};
 auto r=M.Lis(N(40,90),4.5);pres(r.Temperature,281.5-273.15,.01);pres(r.Vent,36,.6);pres(r.Cap,-90,.5);pres(r.Pression,1000,.01);pres(r.Heure,22.5,1e-6);pres(r.Jour,180,0);      // jour 180 midi a Greenwich + 4 h 30 + 6 h
 r=M.Lis(N(0,0),10.5);pres(r.Temperature,(303+300)/2.-273.15,.01);pres(M.Lis(N(0,180),0).Vent,36,.6);pres(M.Lis(N(0,-179.99),0).Cap,-90,.5);for(double la:{-90.,90.})assert(std::isfinite(M.Lis(N(la,0),0).Vent));      // la derniere image rejoint la premiere
 o.v.pop_back();o.v.pop_back();o.v.pop_back();o.v.pop_back();assert(!M.Charge(o));
 ANuagesGlobe a;a.ou=FVector(15000,0,0);for(int i=0;i<600;i++)a.Vole(1/60.f,FVector(1,0,0),0,0,3);pres(a.ou.Size(),6401,1);pres(a.ou.Y,0,.01);assert(a.ou.X>0);      // tout droit : on s'arrete au-dessus du sol, en face
 a.Vole(.016f,FVector(),0,79,1);double haut=0;FVector p=a.ou;bool pole=false;for(int i=0;i<120000;i++){a.Vole(1/60.f,FVector(1,0,0),0,0,1);haut=std::max(haut,a.ou.Size()-6371);pole|=a.ou.Z>6000;}pres(a.Cap.Size(),1,1e-9);pres(FVector::DotProduct(a.Cap,a.ou.GetSafeNormal()),0,1e-3);assert(pole&&haut<60);(void)p;      // plusieurs tours par les poles, en rasant
 a.Vole(.016f,FVector(),90,0,1);a.ou=FVector();a.Vole(.016f,FVector(),0,0,1);assert(std::isfinite(a.ou.Size()));puts("Tout est bon.");}
