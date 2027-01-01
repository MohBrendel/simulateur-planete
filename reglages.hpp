// Les réglages de la planète, communs à planete.cpp, terre.cpp et nuages/planete.py : out/reglages.txt, une ligne « nom valeur » par réglage changé. Sans ce fichier, tout est comme sur la Terre.
#pragma once
#include <cstdio>
#include <cstring>
#include <cstdlib>
static double regle(const char*nom,double defaut,double bas,double haut){char n[32];double v;if(FILE*f=fopen("out/reglages.txt","r")){while(fscanf(f,"%31s %lf",n,&v)==2)if(!strcmp(n,nom)&&v==v)defaut=v<bas?bas:v>haut?haut:v;fclose(f);}return defaut;}
