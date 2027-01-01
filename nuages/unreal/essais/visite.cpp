// La visite : de l'orbite au sol, les nuages naissent de l'air du lieu, restent au-dessus du meme sol quand on avance, et s'effacent quand on remonte. Sur une meteo inventee : colonnes.bin n'est pas dans le depot.
#define private public
#define protected public
#define SOL_A_PART
#include "plugin.h"
#include <fstream>
#include <unistd.h>
struct FPlatformTime { static double Seconds(); };
FString Ailleurs();
#define NuagesDonnees Ailleurs
#include "../Nuages/Source/Nuages/Sol.cpp"
struct FCamera { FVector ou; FVector GetCameraLocation() const { return ou; } FRotator GetCameraRotation() const { return {}; } float GetFOVAngle() const { return 90.f; } }; static FCamera Cam;
struct FStat : UGameplayStatics { static FCamera* GetPlayerCameraManager(void*, int) { return &Cam; } };
#define APlayerCameraManager FCamera
#define UGameplayStatics FStat
#include "../Nuages/Source/Nuages/Visite.cpp"
FString Ailleurs() { return DOSSIER; }
double FPlatformTime::Seconds() { return gMonde->t; }
using namespace NuagesSol;

static void Meteo(int Dernier)      // partout le meme air des tropiques, humide en bas ; vent d'est de 8 m/s ; soleil au-dessus de la longitude 0 a 0 h ; huit images toutes les 3 h, jusqu'a la numero Dernier
{
	FColonne C{}; C.Ps = 101325.f; C.Haut = 0.f; C.Ts = 302.f; C.Terre = 0.f; C.Couvert[0] = .3f; C.Couvert[2] = .2f;
	for (int k = 0; k < NuagesColonne::K; ++k) { const double s = .5 * (NuagesColonne::SIGMA[k] + NuagesColonne::SIGMA[k + 1]), T = std::max(300. * std::pow(s, .19), 200.), p = s * C.Ps; C.Th[k] = float(T * std::pow(1e5 / p, .2856)); C.Q[k] = float((k < 2 ? .8 : .55) * NuagesColonne::Sature(T, p)); C.Est[k] = -8.f; C.Nord[k] = 0.f; }
	FILE* f = fopen(DOSSIER "/colonnes.bin", "wb"); const int I = 8, H = 9; const float E[16] = { I, 3.f, H, NuagesColonne::NOMBRES, 180.f, 1.f, 0.f, 0.f, float(std::min(Dernier + 1, I)), float(Dernier) }; float P[NuagesColonne::NOMBRES]; std::fill(P, P + NuagesColonne::NOMBRES, 1e-6f);
	fwrite(E, 4, 16, f); fwrite(&C, sizeof(C), 1, f); fwrite(P, sizeof(P), 1, f); const std::vector<uint16_t> Z(I * H * 2 * H * NuagesColonne::NOMBRES, 0); fwrite(Z.data(), 2, Z.size(), f); fclose(f);
}

int main()
{
	Meteo(400); for (const std::string n : { "visite.bin", "bruit.raw" }) { remove((DOSSIER "/" + n).c_str()); const int r = symlink((RACINE "/Nuages/Donnees/" + n).c_str(), (DOSSIER "/" + n).c_str()); assert(!r); (void)r; }
	// Les films : deux images de 16 x 8 et leurs versions reduites ; un fichier coupe ou faux est refuse
	auto Film = [](const char* n, const char* Tete, size_t Poids) { FILE* f = fopen((std::string(DOSSIER "/") + n + ".film").c_str(), "wb"); char t[64] = {}; strcpy(t, Tete); fwrite(t, 1, 64, f); for (size_t i = 0; i < Poids; ++i) fputc(int(i % 251), f); fclose(f); };
	Film("Nue", "16|8|2|2|bc7", 2 * (128 + 32)); Film("ZNue", "16|8|2|2|bc7", 2 * (128 + 32)); Film("Vent", "16|8|2|1|bgra", 2 * 512); Film("ZVent", "16|8|2|1|bgra", 2 * 512 - 1);
	{ UTexture2DArray* T = NuagesDeroule("Nue", false); assert(T && T->P->Mips.Num() == 2 && T->P->N == 2 && T->P->PixelFormat == PF_BC7 && T->P->Mips[1]->L == 8 && T->P->Mips[1]->BulkData.o.size() == 64 && T->P->Mips[1]->BulkData.o[1] == 257 % 251); assert(NuagesDeroule("Vent", false)->P->PixelFormat == PF_B8G8R8A8 && !NuagesDeroule("ZVent", false) && !NuagesDeroule("Rien", false)); Film("ZVent", "16|8|2|9|bgra", 9999); assert(!NuagesDeroule("ZVent", false)); Film("ZVent", "16|8|2|1|bgra", 2 * 512); }
	{ Film("Ton", "8|8|3|2|bc5", 3 * (64 + 16)); UTexture2DArray* T = NuagesDeroule("Ton", true); assert(T && T->P->PixelFormat == PF_BC5 && T->AddressY == TA_Wrap && NuagesDeroule("Nue", false)->AddressY == TA_Clamp); }      // les matieres du sol (sols.py)
	ANuagesVisite a; UTextureRenderTargetVolume x, y, z; UMaterialInterface m; UTextureRenderTarget2D n1, n2, n3; a.Image = &x; a.Glisse = &y; a.Bruit = &z; a.Matiere = a.MatiereOmbre = a.MatiereNuit = a.MatiereFilm = &m; a.Nue = &n1; a.NueLoin = &n2; a.Reflet = &n3; a.BeginPlay(); assert(a.Simu && a.Vol->Air.Images == 8 && a.VueFilm->images.size() == 2 && a.Vol->Air.Fin() == 1200.);
	D3 N = Unite(D3{ .8, .55, .2 }); double Alt = 9e6; auto Vole = [&](int n) { for (int i = 0; i < n; ++i) { const FAxes A(NuagesAncre()); const D3 P = N * (R + Alt); Cam.ou = FVector(Dot(P, A.Est), Dot(P, A.Sud), Dot(P, A.Haut) - R) * 100.; a.Tick(.04f); gMonde->t += .04; } };
	auto& V = *a.Vol; NuagesAncre() = N;

	// De l'orbite : aucun calcul, et le jour passe vite. On est parti de jour
	Vole(1); { const double Midi = std::atan2(V.Soleil().y, V.Soleil().x) - std::atan2(N.y, N.x); const double h = 12. - std::remainder(Midi * 12. / Pi, 24.); printf("arrivee a %.1f h\n", h); assert(h > 7.9 && h < 15.1 && V.Heure >= 1188.); } const double H0 = V.Heure; Vole(25); assert(!V.bNe && !V.Naissance.IsValid() && V.Local == 0.f && std::fabs((V.Heure - H0) * 3600. - 720.) < 30.);
	// On descend : ils naissent et se forment avant d'etre montres
	Alt = 3.9e5; Vole(3); assert(V.bNe && V.Local == 0.f); const double Forme = a.Simu->Scene.Formation * 60.; for (int i = 0; i < 20000 && a.Simu->Lis().Apres < Forme; ++i) Vole(1); assert(a.Simu->Lis().Apres >= Forme && V.Local == 0.f);
	Alt = 4e4; Vole(200); assert(V.Local > .5f && V.Local < .9f); Alt = 2000.; Vole(200); assert(V.Local > .98f);
	{ const double H1 = V.Heure; Vole(50); printf("pres des nuages : %.1f s de meteo par seconde\n", (V.Heure - H1) * 1800.); assert(V.Heure > H1 && (V.Heure - H1) * 1800. < 21.); }

	// On avance de 30 km en oblique, et l'origine du monde change en route : le domaine reste au-dessus du meme sol, le soleil et les axes ne sautent pas
	auto Ou = [&](D3 G) { const D3 Q = (G - N) * R, Ay = Croix(N, V.Ax); return FVector(Dot(Q, V.Ax) + V.D.X, Dot(Q, Ay) + V.D.Y, 0.); };
	const D3 Depart = N, Repere = Unite(N + FAxes(N).Est * .001); const FVector Avant = Ou(Repere); const FVector3f S0 = a.Regard.Soleil; const FNuageSimu* Le = a.Simu.get();
	for (int i = 0; i < 300; ++i) { N = Unite(N + (FAxes(N).Est * .8 - FAxes(N).Sud * .6) * (100. / R)); if (i == 150) NuagesAncre() = N; Vole(1); assert(std::fabs(Long(V.Ax) - 1.) < 1e-9 && std::fabs(Dot(V.Ax, N)) < 1e-9); }
	{ const FVector Ecart = Ou(Repere) - Avant; const FVector3f S1 = a.Regard.Soleil; printf("apres %.1f km : le sol a glisse de %.2f m sous le domaine\n", Long(N - Depart) * R / 1000., Ecart.Size()); assert(Ecart.Size() < 5. && std::hypot(S1.X - S0.X, S1.Y - S0.Y, S1.Z - S0.Z) < .05 && a.Simu.get() == Le && std::fabs(V.D.Size() - 3e4) < 50.); }
	// Le regard part des axes du domaine : la hauteur du soleil y est celle du ciel du lieu, et la derive est le chemin fait
	assert(std::fabs(a.Regard.Soleil.Z - Dot(V.Soleil(), N)) < 1e-4 && a.Regard.Derive.X == float(-V.D.X) && a.Regard.Derive.Y == float(V.D.Y) && a.Regard.Oeil.Z == 2000.f); puts(*a.Texte);

	// On remonte : tout s'efface et le calcul s'arrete ; redescendre ailleurs en fait naitre d'autres
	Alt = 3e5; Vole(250); assert(V.Local == 0.f); { const double T = a.Simu->Lis().Apres; Vole(20); assert(a.Simu->Lis().Apres == T); } N = Unite(N + FAxes(N).Est * .1); Vole(3); assert(V.bNe && a.Simu.get() != Le);
	// La meteo avance pendant que l'on joue : l'image nouvelle est prise, et le temps ne depasse jamais la derniere
	{ Meteo(401); V.AttenteMeteo = 0.f; Vole(2); assert(V.Air.Dernier == 401); std::ifstream f(DOSSIER "/besoin.txt"); double h = 0.; f >> h; assert(std::fabs(h - V.Heure) < .5); V.Calcul.v = 1; V.AttenteMeteo = 99.f; V.Heure = V.Air.Fin() - .05; Vole(200); printf("le temps attend la meteo a %.3f h de la fin\n", V.Air.Fin() - V.Heure); assert(V.Heure <= V.Air.Fin() && V.Heure > V.Air.Fin() - .04); V.Calcul = FProcHandle(); V.AttenteMeteo = 0.f; }
	// Par le pole, rien ne casse
	N = Unite(D3{ 1e-4, 0., 1. }); for (int i = 0; i < 40; ++i) { N = Unite(N - D3{ 1e-5, 0., 0. }); Vole(1); assert(std::isfinite(V.Ax.x + V.D.X + V.Heure + a.Regard.Soleil.X)); }
	a.EndPlay(EEndPlayReason::Quit); puts("Tout est bon.");
}
