// L'accueil du programme, et le menu « Generer ma planete ». genere.py fait les calculs et ecrit les cartes ; ici on regle, on lance, on regarde.
#include "Nuages.h"
#include "Sol.h"

#include "Async/ParallelFor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SWidget.h"

FString NuagesDonnees();
void NuagesOublieSol();
NuagesSol::D3& NuagesAncre();
NuagesSol::Arrivee& NuagesArrivee();
const NuagesSol::Terrain& NuagesLeSol();

TArray<float> ANuagesGeneration::Valeurs; FString ANuagesGeneration::Etat; float ANuagesGeneration::Progres = 0.f; int32 ANuagesGeneration::Tirage = 8; bool ANuagesGeneration::bNeuve = false;
FProcHandle ANuagesGeneration::Travail; ANuagesGeneration::ETache ANuagesGeneration::Tache = ANuagesGeneration::ETache::Aucune;

/** Python et genere.py, ou leur version emballee dans le jeu compile. */
bool NuagesProgramme(FString& Python, FString& Programme)
{
	FString Ligne; if (!FFileHelper::LoadFileToString(Ligne, *FPaths::Combine(NuagesDonnees(), TEXT("Generation/lance.txt"))) || !Ligne.Split(TEXT("|"), &Python, &Programme)) return false;
	if (FPaths::IsRelative(Python)) for (FString* F : { &Python, &Programme }) *F = FPaths::ConvertRelativePathToFull(FPaths::Combine(NuagesDonnees(), *F));      // dans le jeu compile, les calculs sont ranges avec ses donnees (calculs.py)
	return true;
}

void NuagesOuvre(const UObject* Ici, const TCHAR* Carte) { UGameplayStatics::OpenLevel(Ici, FName(*(FString(TEXT("/Game/Nuages/")) + Carte))); }

FString FNuageReglage::Ecrit(float V) const { return Pas < 1.f ? FString::Printf(TEXT("%s%.1f%s"), Avant, V, Apres) : FString::Printf(TEXT("%s%.0f%s"), Avant, V, Apres); }

const TArray<FNuageReglage>& ANuagesGeneration::Reglages()
{
	static const TArray<FNuageReglage> R = {
		{ TEXT("plaques"), TEXT("Plaques"), TEXT(""), TEXT(""), 4.f, 30.f, 1.f, 12.f },
		{ TEXT("continents"), TEXT("Continents de départ"), TEXT(""), TEXT(""), 1.f, 14.f, 1.f, 7.f },
		{ TEXT("croute"), TEXT("Surface des continents"), TEXT("x "), TEXT(""), .4f, 1.8f, .1f, 1.f },
		{ TEXT("duree"), TEXT("Histoire"), TEXT(""), TEXT(" millions d'années"), 60.f, 500.f, 20.f, 300.f },
		{ TEXT("elan"), TEXT("Vitesse des plaques"), TEXT("x "), TEXT(""), .3f, 2.5f, .1f, 1.f },
		{ TEXT("erosion"), TEXT("Érosion"), TEXT("x "), TEXT(""), 0.f, 4.f, .1f, 1.f },
		{ TEXT("mer"), TEXT("Niveau de la mer : continents noyés"), TEXT(""), TEXT(" %"), 4.f, 74.f, 2.f, 28.f },
		{ TEXT("soleil"), TEXT("Soleil"), TEXT(""), TEXT(" % du nôtre"), 92.f, 108.f, .5f, 100.f },
		{ TEXT("tour"), TEXT("Un tour de la planète (Coriolis)"), TEXT(""), TEXT(" h"), 8.f, 72.f, 1.f, 24.f },
		{ TEXT("incline"), TEXT("Inclinaison"), TEXT(""), TEXT("°"), 0.f, 45.f, 1.f, 23.44f } };
	return R;
}

const TArray<FNuageCarteMonde>& ANuagesGeneration::Cartes()
{
	static const TArray<FNuageCarteMonde> C = { { TEXT("satellite"), TEXT("Satellite") }, { TEXT("relief"), TEXT("Relief") }, { TEXT("plaques"), TEXT("Plaques") }, { TEXT("sol"), TEXT("Type de sol") }, { TEXT("pluie"), TEXT("Pluie") },
		{ TEXT("temperature"), TEXT("Température") }, { TEXT("pression"), TEXT("Pression") }, { TEXT("vent"), TEXT("Vent") }, { TEXT("humidite"), TEXT("Humidité") } };
	return C;
}

ANuagesJeuGeneration::ANuagesJeuGeneration() { DefaultPawnClass = ANuagesGeneration::StaticClass(); }

ANuagesGeneration::ANuagesGeneration() { PrimaryActorTick.bCanEverTick = true; }

void ANuagesGeneration::BeginPlay()
{
	Super::BeginPlay(); NuagesOublieSol();
	if (Valeurs.Num() == 0) for (const FNuageReglage& R : Reglages()) Valeurs.Add(R.Depart);
	for (int32 I = 0; I < Cartes().Num(); ++I) Existe.Add(0);
	Dossier = FPaths::ConvertRelativePathToFull(FPaths::Combine(NuagesDonnees(), TEXT("Generation"))); Brosse = MakeShared<FSlateBrush>();
	if (!NuagesProgramme(Python, Programme)) Etat = TEXT("Calculs introuvables : ferme Unreal, puis relance python3 nuages/unreal/installe.py");
	if (UGameViewportClient* Ecran = GetWorld()->GetGameViewport()) { Panneau = NuagesMenuGeneration(this); Ecran->AddViewportWidgetContent(Panneau.ToSharedRef(), 10); }
}

void ANuagesGeneration::EndPlay(const EEndPlayReason::Type Raison)
{
	Coupe(Raison);
	if (UGameViewportClient* Ecran = GetWorld()->GetGameViewport(); Ecran && Panneau) Ecran->RemoveViewportWidgetContent(Panneau.ToSharedRef());
	Panneau.Reset(); Image.Reset(); Super::EndPlay(Raison);
}

/** Le tirage, puis seulement ce qui differe de la planete de depart. */
FString ANuagesGeneration::Demande() const
{
	FString D = FString::Printf(TEXT("%d"), Tirage);
	for (int32 I = 0; I < Valeurs.Num(); ++I) if (const FNuageReglage& R = Reglages()[I]; FMath::Abs(Valeurs[I] - R.Depart) > .01f * R.Pas) D += FString::Printf(TEXT(" %s=%.4g"), R.Cle, Valeurs[I]);
	return D;
}

void ANuagesGeneration::Lance(const FString& Quoi)
{
	if (Travail.IsValid() || Python.IsEmpty()) return;
	Progres = 0.f; Etat = TEXT("Lancement"); FFileHelper::SaveStringToFile(FString(TEXT("0|Lancement")), *FPaths::Combine(Dossier, TEXT("etat.txt")));
	Travail = FPlatformProcess::CreateProc(*Python, *FString::Printf(TEXT("\"%s\" %s"), *Programme, *Quoi), true, true, true, nullptr, 0, nullptr, nullptr);
	if (!Travail.IsValid()) Etat = TEXT("Calculs introuvables : ferme Unreal, puis relance python3 nuages/unreal/installe.py");
}

void ANuagesGeneration::Genere() { if (Travaille()) return; bNeuve = false; Tache = ETache::Calcule; Lance(FString::Printf(TEXT("--calcule \"%s\" %s"), *Dossier, *Demande())); }

void ANuagesGeneration::Garde() { if (!bNeuve || Travaille()) return; Tache = ETache::Garde; Lance(FString::Printf(TEXT("--garde \"%s\""), *Dossier)); }

void ANuagesGeneration::Prepare() { if (Travaille()) return; Tache = ETache::Visite; Lance(FString::Printf(TEXT("--visite \"%s\""), *Dossier)); }

void ANuagesGeneration::Visiter(bool bPied)
{
	if (bPied) NuagesAncre() = NuagesSol::D3{ std::cos(ChoixLat) * std::cos(ChoixLon), std::cos(ChoixLat) * std::sin(ChoixLon), std::sin(ChoixLat) };
	NuagesArrivee() = bPied ? NuagesSol::Arrivee{ true, 0.f, 0.f } : NuagesSol::Arrivee(); Part(TEXT("Visite"));
}

void ANuagesGeneration::Perdiguere()
{
	const NuagesSol::Vrai& V = NuagesLeSol().Perdi; if (!V.N) { Etat = TEXT("Relief du Perdiguère introuvable : ferme Unreal, puis relance python3 nuages/unreal/installe.py"); return; }
	NuagesAncre() = V.Ou(NuagesSol::VUES[0].x, NuagesSol::VUES[0].y); NuagesArrivee() = NuagesSol::Arrivee{ true, 0.f, 0.f, 0 }; Part(TEXT("Visite"));
}

void ANuagesGeneration::Quitte() { UKismetSystemLibrary::QuitGame(this, Cast<APlayerController>(GetController()), EQuitPreference::Quit, false); }

void ANuagesGeneration::Annule()
{
	if (!Travail.IsValid() || Tache == ETache::Garde) return;      // quelques fichiers a deplacer : on ne coupe pas au milieu
	FPlatformProcess::TerminateProc(Travail, true); FPlatformProcess::CloseProc(Travail); Travail.Reset(); Progres = 0.f; Etat = TEXT("Annulé");
}

void ANuagesGeneration::Coupe(EEndPlayReason::Type Raison)
{
	if (Raison == EEndPlayReason::LevelTransition || !Travail.IsValid() || Tache == ETache::Garde) return;
	FPlatformProcess::TerminateProc(Travail, true); FPlatformProcess::CloseProc(Travail); Travail.Reset(); Progres = 0.f; Etat.Empty();
}

/** Deux fois par seconde : ou en est le calcul, et la carte montree a-t-elle change ? */
void ANuagesGeneration::Surveille()
{
	const bool bCourt = Travail.IsValid() && FPlatformProcess::IsProcRunning(Travail);      // avant de lire : ce qui est ecrit au dernier moment n'est pas perdu
	FString Ligne, Part, Texte; if (Travail.IsValid() && FFileHelper::LoadFileToString(Ligne, *FPaths::Combine(Dossier, TEXT("etat.txt"))) && Ligne.Split(TEXT("|"), &Part, &Texte)) { Progres = FCString::Atof(*Part); Etat = Texte; }
	if (Travail.IsValid() && !bCourt)
	{
		FPlatformProcess::CloseProc(Travail); Travail.Reset(); bNeuve = Progres >= 1.f && (Tache == ETache::Calcule || (bNeuve && Tache == ETache::Visite));
		if (Progres < 1.f) { Etat = Progres < 0.f ? FString::Printf(TEXT("Échec : %s"), *Etat) : FString(TEXT("Échec : le calcul s'est arrêté")); Progres = 0.f; }
	}
	FString Mienne, Faite; const bool bMienne = FFileHelper::LoadFileToString(Mienne, *FPaths::Combine(Dossier, TEXT("planete.txt"))), bFaite = FFileHelper::LoadFileToString(Faite, *FPaths::Combine(Dossier, TEXT("visite.txt")));      // la planete gardee, et celle dont la visite est prete
	Visite = Travaille() && Tache == ETache::Visite ? ENuageVisite::EnCours : !bMienne ? ENuageVisite::Rien : bFaite && Mienne == Faite && FPaths::FileExists(FPaths::Combine(Dossier, TEXT("../vie.npz"))) ? ENuageVisite::Prete : ENuageVisite::APreparer;
	bPerdiguere = FPaths::FileExists(FPaths::Combine(Dossier, TEXT("../perdiguere.bin")));
	for (int32 I = 0; I < Existe.Num(); ++I) Existe[I] = FPaths::FileExists(FPaths::Combine(Dossier, FString(Cartes()[I].Cle) + TEXT(".carte")));
	int32 Voit = Carte; if (!Existe[Voit]) Voit = Existe[2] ? 2 : Existe[1] ? 1 : Voit;      // pas encore calculee : les plaques en attendant
	const FString Fichier = FPaths::Combine(Dossier, FString(Cartes()[Voit].Cle) + TEXT(".carte")); const int64 Date = Existe[Voit] ? IFileManager::Get().GetTimeStamp(*Fichier).GetTicks() + Voit : 0;
	if (Date == DateVue) return;
	TArray<uint8> Octets; if (Date == 0) { Monde = NuagesAtlas::FCarte(); DateVue = 0; bRefaire = true; }
	else if (FFileHelper::LoadFileToArray(Octets, *Fichier) && Monde.Charge(Octets.GetData(), size_t(Octets.Num()))) { DateVue = Date; bRefaire = true; }
}

/** shortcut: le processeur dessine la carte, seulement quand elle change : un ou deux millions de points. A passer sur la carte graphique si tourner le globe saccade. */
void ANuagesGeneration::Dessine()
{
	const int32 L = Regard.L, H = Regard.H; if (L < 16 || H < 16) return;
	if (!Toile || Toile->GetSizeX() != L || Toile->GetSizeY() != H) { Toile = UTexture2D::CreateTransient(L, H, PF_B8G8R8A8); if (!Toile) return; Toile->UpdateResource(); Brosse->SetResourceObject(Toile); Brosse->ImageSize = FVector2D(L, H); }
	uint8* Points = new uint8[size_t(L) * H * 4]; ParallelFor(H, [&](int32 Y) { NuagesAtlas::Ligne(Monde, Regard, Y, Points + size_t(Y) * L * 4); });
	double X0 = 0., Y0 = 0.; if (bAccueil && !Choix.IsEmpty() && Regard.Ecran(ChoixLat, ChoixLon, X0, Y0))      // un anneau clair borde de noir, autour du lieu choisi
		for (int32 Y = FMath::Max(int32(Y0) - 12, 0); Y < FMath::Min(int32(Y0) + 13, H); ++Y) for (int32 X = FMath::Max(int32(X0) - 12, 0); X < FMath::Min(int32(X0) + 13, L); ++X) { const double D = FMath::Abs(std::hypot(X + .5 - X0, Y + .5 - Y0) - 8.); if (D < 3.) for (int32 K = 0; K < 3; ++K) Points[(size_t(Y) * L + X) * 4 + K] = D < 1.5 ? 255 : 0; }
	Toile->UpdateTextureRegions(0, 1, new FUpdateTextureRegion2D(0, 0, 0, 0, L, H), uint32(L) * 4, 4, Points, [](uint8* P, const FUpdateTextureRegion2D* R) { delete[] P; delete R; }); bRefaire = false;
}

void ANuagesGeneration::Tick(float Duree)
{
	Super::Tick(Duree); APlayerController* C = Cast<APlayerController>(GetController()); if (!C || !Image) return;
	if (!bPris) { bPris = true; C->SetShowMouseCursor(true); C->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false)); }
	if (Vers && ++Images > 3) { const TCHAR* Ou = Vers; Vers = nullptr; NuagesOuvre(this, Ou); return; }
	Attente += Duree; if (Attente > .5f || DateVue < 0) { Attente = 0.f; Surveille(); }

	const FGeometry Cadre = Image->GetCachedGeometry(); const FVector2D Taille = Cadre.GetLocalSize(), Ou = Cadre.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos()); const double Reduit = FMath::Min(1., 1600. / FMath::Max(Taille.X, 1.));
	const int32 L = int32(Taille.X * Reduit), H = int32(Taille.Y * Reduit); if (L != Regard.L || H != Regard.H) { Regard.L = L; Regard.H = H; Regard.Cadre(); bRefaire = true; }
	const bool bDedans = Ou.X >= 0. && Ou.Y >= 0. && Ou.X < Taille.X && Ou.Y < Taille.Y; const FVector2D P(Ou.X * Reduit, Ou.Y * Reduit);
	if (C->IsInputKeyDown(EKeys::LeftMouseButton) && bDedans && (P.X != Souris.X || P.Y != Souris.Y) && !C->WasInputKeyJustPressed(EKeys::LeftMouseButton)) { Regard.Tire(P.X - Souris.X, P.Y - Souris.Y); bRefaire = true; }
	Souris = P; const double Cran = (C->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1. : 0.) - (C->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1. : 0.); if (Cran != 0. && bDedans) { Regard.Grossit(FMath::Pow(1.25, Cran)); bRefaire = true; }

	double Lat = 0., Lon = 0., Bord = 0.; Lieu.Empty(); if (C->WasInputKeyJustPressed(EKeys::LeftMouseButton)) Appui = bDedans ? P : FVector2D(-1e6, 0.);
	if (bDedans && !Monde.Points.empty() && Regard.Lieu(P.X, P.Y, Lat, Lon, Bord))
		Lieu = FString::Printf(TEXT("%s\n%.1f° %s, %.1f° %s"), UTF8_TO_TCHAR(Monde.Lit(Lat, Lon).c_str()), FMath::Abs(Lat) * 180. / UE_PI, Lat < 0. ? TEXT("S") : TEXT("N"), FMath::Abs(Lon) * 180. / UE_PI, Lon < 0. ? TEXT("O") : TEXT("E"));
	// A l'accueil, un clic sans tirer choisit ou l'on arrivera a pied. Il faut la carte de la planete gardee, et une terre
	if (bAccueil && C->WasInputKeyJustReleased(EKeys::LeftMouseButton) && FMath::Abs(P.X - Appui.X) + FMath::Abs(P.Y - Appui.Y) < 5.)
	{
		const bool bTerre = Visite == ENuageVisite::Prete && Existe[0] && !Lieu.IsEmpty() && std::atof(Monde.Lit(Lat, Lon).c_str()) > 0.; Choix = bTerre ? Lieu : FString(); ChoixLat = Lat; ChoixLon = Lon; bRefaire = true;
	}
	// A l'accueil, la planete tourne toute seule, un tour en deux minutes, dessinee trente fois par seconde au plus ; un lieu choisi l'arrete
	if (bAccueil && Choix.IsEmpty() && Regard.bGlobe && !Monde.Points.empty()) { Tourne += Duree; if (Tourne > .033f) { Regard.Lon = std::remainder(Regard.Lon - Tourne * NuagesAtlas::Pi / 60., 2. * NuagesAtlas::Pi); Tourne = 0.f; bRefaire = true; } }
	if (bRefaire) Dessine();
}
