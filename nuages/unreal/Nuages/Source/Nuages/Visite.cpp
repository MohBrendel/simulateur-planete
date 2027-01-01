// La visite : on survole la planete, et les nuages naissent de l'air qu'elle a la ou l'on est (Colonne.h), au-dessus de son relief et de ses mers (Sol.h).
// Le domaine calcule fait 48 km et se repete : il reste pose sur le sol, l'oeil s'y deplace, et rien ne se recalcule quand on avance. De haut, et au-dela de 95 km, on voit les nuages de la meteo.
#include "Simu.h"
#include "Mer.h"

#include "Async/Async.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2DArray.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Widgets/SWidget.h"

using NuagesSol::D3; using NuagesColonne::FColonne;
bool NuagesProgramme(FString& Python, FString& Programme);
const NuagesSol::Terrain& NuagesLeSol();
NuagesSol::D3& NuagesAncre();
NuagesSol::Arrivee& NuagesArrivee();
NuagesSol::Mer& NuagesLaMer();

UTexture2DArray* NuagesTexture(const TArray64<uint8>& O, bool bCarreau);
/** Un film de vie.py ou de sols.py : toutes ses images et leurs versions reduites, mises telles quelles dans une texture. bCarreau : elle se repete aussi de haut en bas. Rien si le fichier manque ou ne tient pas debout. */
NUAGES_API UTexture2DArray* NuagesDeroule(const TCHAR* Nom, bool bCarreau)
{
	TArray64<uint8> O; FFileHelper::LoadFileToArray(O, *FPaths::Combine(NuagesDonnees(), FString(Nom) + TEXT(".film"))); return NuagesTexture(O, bCarreau);
}

UTexture2DArray* NuagesTexture(const TArray64<uint8>& O, bool bCarreau)
{
	if (O.Num() < 64) return nullptr;
	char Tete[65] = {}, Sorte[8] = {}; FMemory::Memcpy(Tete, O.GetData(), 64); int L = 0, H = 0, N = 0, Tailles = 0; if (std::sscanf(Tete, "%d|%d|%d|%d|%7s", &L, &H, &N, &Tailles, Sorte) != 5 || L < 4 || H < 4 || L > 16384 || H > 16384 || N < 1 || N > 256 || Tailles < 1 || (FMath::Min(L, H) >> (Tailles - 1)) < 4) return nullptr;
	const bool bSerre = Sorte[0] == 'b' && Sorte[1] == 'c'; auto Poids = [&](int32 K) { return int64(L >> K) * (H >> K) * N * (bSerre ? 1 : 4); }; int64 Ou = 64; for (int32 K = 0; K < Tailles; ++K) Ou += Poids(K); if (O.Num() != Ou) return nullptr;
	UTexture2DArray* T = NewObject<UTexture2DArray>(GetTransientPackage(), NAME_None, RF_Transient); FTexturePlatformData* P = new FTexturePlatformData(); P->SizeX = L; P->SizeY = H; P->SetNumSlices(N); P->PixelFormat = bSerre ? (Sorte[2] == '5' ? PF_BC5 : PF_BC7) : PF_B8G8R8A8; T->SetPlatformData(P); Ou = 64;
	for (int32 K = 0; K < Tailles; ++K) { FTexture2DMipMap* M = new FTexture2DMipMap(L >> K, H >> K, N); P->Mips.Add(M); M->BulkData.Lock(LOCK_READ_WRITE); FMemory::Memcpy(M->BulkData.Realloc(Poids(K)), O.GetData() + Ou, Poids(K)); M->BulkData.Unlock(); Ou += Poids(K); }
	T->SRGB = false; T->NeverStream = true; T->AddressX = TA_Wrap; T->AddressY = bCarreau ? TA_Wrap : TA_Clamp; T->UpdateResource(); return T;      // le tour du monde se referme, les poles non
}

namespace
{
	constexpr int32 IMAGES = 5;      // nuages lointains gardes par vie.py
	constexpr double PRES = 4e5, VOIT = 6e4, NET = 3e4;      // altitudes (m) ou les nuages commencent a se former, a se montrer, et ou ils sont entiers
	constexpr double LOIN = 3e5, VIEUX = 3.;            // chemin (m) ou heures au-dela desquels des nuages caches ne valent plus : d'autres naissent
	using FAir = TSharedPtr<FNuageAir, ESPMode::ThreadSafe>; using FModele = TSharedPtr<FNuageModele, ESPMode::ThreadSafe>; using FCalcul = TSharedPtr<FNuageSimu, ESPMode::ThreadSafe>;
	double Horizon(double X, double Cote) { return X - Cote * std::round(X / Cote); }      // le domaine se repete : la copie la plus proche

	/** L'air d'une colonne, pret pour le domaine. Ax : son axe x. Motif : ou sont les taches humides ; Glisse : le chemin qu'elles ont fait (mailles). */
	FAir Souffle(const FColonne& C, const NuagesColonne::FGrille& G, D3 N, D3 Ax, const TArray<float>& Motif, const FVector2D* Glisse, double& Lcl)
	{
		const NuagesSol::FAxes A(N); FAir M = MakeShared<FNuageAir, ESPMode::ThreadSafe>(); const int32 T = G.N * G.N; M->Prof.SetNumUninitialized(NuagesColonne::PROFILS * (G.Nz + 2)); M->Taches.SetNumUninitialized(3 * G.Nz + 3 * T);
		Lcl = NuagesColonne::Pose(C, G, NuagesSol::Dot(Ax, A.Est), -NuagesSol::Dot(Ax, A.Sud), M->Prof.GetData(), M->Taches.GetData()).Lcl; M->Corio = float(2. * 7.292e-5 * N.z);
		for (int32 E = 0; E < 3; ++E)
		{
			const int32 X = ((FMath::RoundToInt32(Glisse[E].X) % G.N) + G.N) % G.N, Y = ((FMath::RoundToInt32(Glisse[E].Y) % G.N) + G.N) % G.N;
			for (int32 J = 0; J < G.N; ++J) for (int32 I = 0; I < G.N; ++I) M->Taches[3 * G.Nz + E * T + (J + Y) % G.N * G.N + (I + X) % G.N] = Motif[E * T + J * G.N + I];
		}
		return M;
	}

	/** Le relief, la mer et le soleil des pentes sous le domaine, autour de N. D : le chemin fait dans le domaine. Une vingtaine de millisecondes : jamais sur le fil du jeu. */
	FModele Arpente(const NuagesColonne::FGrille& G, double Maille, D3 N, D3 Ax, FVector2D D, const FColonne& C, D3 Soleil)
	{
		const NuagesSol::Terrain& Sol = NuagesLeSol(); const D3 Ay = NuagesSol::Croix(N, Ax); const int32 M = G.N, T = M * M; const double Cote = M * Maille, Jour = FMath::Max(NuagesSol::Dot(N, Soleil), 0.);
		FModele S = MakeShared<FNuageModele, ESPMode::ThreadSafe>(); S->bVent = false; S->Haut.SetNumUninitialized(T); S->Sol.SetNumUninitialized(3 * T); TArray<float> H, Part; H.SetNumUninitialized(T); Part.SetNumUninitialized(T);
		ParallelFor(M, [&](int32 J) { for (int32 I = 0; I < M; ++I)
		{
			const double X = Horizon((I + .5) * Maille - .5 * Cote - D.X, Cote), Y = Horizon((J + .5) * Maille - .5 * Cote - D.Y, Cote); const int32 L = J * M + I; Part[L] = FMath::SmoothStep(.5f, .38f, float(FMath::Max(FMath::Abs(X), FMath::Abs(Y)) / Cote));
			if (!Sol.C.L) { H[L] = C.Haut; S->Sol[L] = C.Terre < .5f ? 1.f : 0.f; continue; }
			const NuagesSol::Point P = Sol.Lis(NuagesSol::Unite(N + Ax * (X / NuagesSol::R) + Ay * (Y / NuagesSol::R)), float(Maille)); H[L] = FMath::Max(P.h, P.eau); S->Sol[L] = P.eau > P.h ? 1.f : 0.f;
		} });
		double Somme = 0.; for (float X : H) Somme += X; const float Moyenne = float(Somme / T); for (int32 L = 0; L < T; ++L) H[L] = Moyenne + (H[L] - Moyenne) * Part[L];      // les bords se rejoignent sans falaise
		for (int32 J = 0; J < M; ++J) for (int32 I = 0; I < M; ++I)
		{
			const int32 L = J * M + I; const bool bEau = S->Sol[L] > .5f; const double Z = FMath::Max(H[L], 0.f) / (G.Nz * G.Dx) * G.Etire_Z;
			const D3 Pente = NuagesSol::Unite(Ax * (H[J * M + (I + M - 1) % M] - H[J * M + (I + 1) % M]) + Ay * (H[(J + M - 1) % M * M + I] - H[(J + 1) % M * M + I]) + N * (2. * Maille));
			S->Haut[L] = float(FMath::Clamp(std::round(std::asinh(Z) / G.Etire_Z * G.Nz), 0., G.Nz - 8.));
			S->Sol[T + L] = bEau ? 0.f : float(900. * (FMath::Max(NuagesSol::Dot(Pente, Soleil), 0.) - Jour) * FMath::Min(Jour * 6., 1.)); S->Sol[2 * T + L] = C.Ts - .0065f * (H[L] - C.Haut);
		}
		return S;
	}
}

struct ANuagesVisite::FVol
{
	struct FMeteo { NuagesColonne::FColonnes Air; TArray64<uint8> Nue, Vent; };
	FProcHandle Calcul; FDateTime Date; TFuture<TSharedPtr<FMeteo, ESPMode::ThreadSafe>> Neuve; float AttenteMeteo = 0.f; double Lance = -1e9;      // vie.py : il avance la meteo pendant que l'on joue
	NuagesColonne::FColonnes Air; FColonne Ici; TArray<float> Motif;
	D3 N, Ax{ 0., 0., 1. }; FVector2D D; double Heure = 0., HeureNe = -100., HeureSol = -100., Lcl = 0., Bas = 0.; FVector2D DSol, Glisse[3]; bool bParti = false;
	TFuture<FCalcul> Naissance; TFuture<FModele> Sol; int32 Numero = 0, NumeroSol = 0;
	float Local = 0.f, Attente = 0.f, AttenteTexte = 0.f; double HorlogeAvant = 0.; int32 Images = 0; bool bNe = false, bRate = false;
	D3 Soleil() const { const double A = Heure * NuagesSol::Pi / 12., C = std::cos(A), S = std::sin(A); const double* V = Air.Soleil; return NuagesSol::Unite(D3{ C * V[0] + S * V[1], C * V[1] - S * V[0], V[2] }); }      // comme GlobeTourne
};

ANuagesVisite::ANuagesVisite()
{
	Depart = TEXT("visite"); bJournee = true;           // la lune est a l'oppose du soleil
	Film = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Film")); Film->SetupAttachment(RootComponent); Film->SetCollisionEnabled(ECollisionEnabled::NoCollision); Film->SetCastShadow(false); Film->SetMobility(EComponentMobility::Movable); Film->SetTranslucentSortPriority(-5);      // apres les etoiles, avant les nuages calcules
}

void ANuagesVisite::BeginPlay()
{
	AActor::BeginPlay(); RegleNettete(Nettete); Vol = MakeShared<FVol>(); auto Manque = [](const TCHAR* Quoi) { if (GEngine) GEngine->AddOnScreenDebugMessage(1, 60.f, FColor::Red, Quoi); };
	const FString Air = FPaths::Combine(NuagesDonnees(), TEXT("colonnes.bin")); Vol->Date = IFileManager::Get().GetTimeStamp(*Air);
	TArray<uint8> Octets; if (!FFileHelper::LoadFileToArray(Octets, *Air) || !Vol->Air.Charge(Octets.GetData(), Octets.Num())) { Manque(TEXT("Météo introuvable : à l'accueil, prépare la visite")); return; }
	NuagesLaMer() = NuagesSol::Mer(); NuagesLaMer().Eaux.Charge(TCHAR_TO_UTF8(*FPaths::Combine(NuagesDonnees(), TEXT("courants.bin"))));
	if (MatiereNuit) { VueNuit = UMaterialInstanceDynamic::Create(MatiereNuit, this); Voute->SetStaticMesh(Sphere); Voute->SetMaterial(0, VueNuit); Voute->SetWorldScale3D(FVector(2e8)); }      // 100 000 km de rayon : derriere la planete, meme vue de loin
	if (MatiereFilm) { VueFilm = UMaterialInstanceDynamic::Create(MatiereFilm, this); Film->SetStaticMesh(Cube); Film->SetMaterial(0, VueFilm); Film->SetWorldScale3D(FVector(1000.));
		for (const TCHAR* Nom : { TEXT("Nue"), TEXT("Vent") }) { UTexture2DArray* T = NuagesDeroule(Nom, false); if (T) VueFilm->SetTextureParameterValue(Nom, T); else Manque(TEXT("Nuages lointains introuvables : à l'accueil, prépare la visite")); }
	}
	FCalcul S = MakeShared<FNuageSimu, ESPMode::ThreadSafe>(); if (!Image || !Glisse || !Bruit || !Nue || !NueLoin || !Reflet || !Matiere || !S->Charge(NuagesDonnees(), Depart)) { Manque(TEXT("Nuages introuvables : relance python3 nuages/unreal/installe.py")); return; }
	Simu = S; Regard = FNuageRegard(); Regard.bSuit = true; Installe(); AllumeSon(); const int32 T = S->N * S->N; Vol->Motif.SetNumUninitialized(3 * T); for (int32 E = 0; E < 3; ++E) NuagesColonne::Taches(S->N, 7u + 17u * E, Vol->Motif.GetData() + E * T);
	if (UGameViewportClient* Ecran = GetWorld()->GetGameViewport()) { TWeakObjectPtr<ANuagesVisite> Moi(this); const TSharedRef<SWidget> Coin = NuagesCoin([Moi] { return Moi.IsValid() ? Moi->Texte : FString(); }); Panneau = Coin; Ecran->AddViewportWidgetContent(Coin, 5); }
}

void ANuagesVisite::EndPlay(const EEndPlayReason::Type Raison)
{
	if (UGameViewportClient* Ecran = GetWorld()->GetGameViewport(); Ecran && Panneau) Ecran->RemoveViewportWidgetContent(Panneau.ToSharedRef());
	if (Vol) { if (Vol->Calcul.IsValid()) { FPlatformProcess::TerminateProc(Vol->Calcul, true); FPlatformProcess::CloseProc(Vol->Calcul); Vol->Calcul.Reset(); } if (Vol->Neuve.IsValid()) Vol->Neuve.Wait(); if (Vol->Naissance.IsValid()) Vol->Naissance.Wait(); if (Vol->Sol.IsValid()) Vol->Sol.Wait(); }      // ils lisent le sol, que l'accueil oublie
	Panneau.Reset(); Vol.Reset(); ANuages::EndPlay(Raison);
}

/** Lance vie.py, lui dit l'heure qu'il est, et prend les heures qu'il vient de finir. */
void ANuagesVisite::Meteo(float Duree)
{
	FVol& V = *Vol;
	if (V.Neuve.IsValid() && V.Neuve.IsReady())
	{
		const TSharedPtr<FVol::FMeteo, ESPMode::ThreadSafe> M = V.Neuve.Get(); V.Neuve.Reset();
		if (M && VueFilm) { UTexture2DArray *Nues = NuagesTexture(M->Nue, false), *Vents = NuagesTexture(M->Vent, false); if (Nues && Vents) { VueFilm->SetTextureParameterValue(TEXT("Nue"), Nues); VueFilm->SetTextureParameterValue(TEXT("Vent"), Vents); } }      // shortcut: toutes les images remontent sur la carte graphique pour une seule de neuve, 55 Mo toutes les trois heures de meteo ; n'envoyer que la neuve si l'on sent un a-coup
		if (M) V.Air = MoveTemp(M->Air);
	}
	V.AttenteMeteo -= Duree; if (V.AttenteMeteo > 0.f) return;
	V.AttenteMeteo = .5f; const FString Dossier = NuagesDonnees(), Air = FPaths::Combine(Dossier, TEXT("colonnes.bin")); FFileHelper::SaveStringToFile(FString::Printf(TEXT("%.3f"), V.Heure), *FPaths::Combine(Dossier, TEXT("besoin.txt")));
	if (const double Ici = FPlatformTime::Seconds(); !V.Calcul.IsValid() && Ici - V.Lance > 60.) { V.Lance = Ici; FString Python, Programme; if (NuagesProgramme(Python, Programme)) V.Calcul = FPlatformProcess::CreateProc(*Python, *FString::Printf(TEXT("\"%s\" --vit \"%s\""), *Programme, *FPaths::ConvertRelativePathToFull(FPaths::Combine(Dossier, TEXT("Generation")))), true, true, true, nullptr, 0, nullptr, nullptr); }
	else if (V.Calcul.IsValid() && !FPlatformProcess::IsProcRunning(V.Calcul)) { FPlatformProcess::CloseProc(V.Calcul); V.Calcul.Reset(); }      // il s'arrete tout seul apres deux minutes de pause : on le relance. S'il ne veut pas, le temps continue avec la derniere meteo connue
	if (V.Neuve.IsValid()) return;
	if (const FDateTime Date = IFileManager::Get().GetTimeStamp(*Air); Date != V.Date)
	{
		V.Date = Date; V.Neuve = Async(EAsyncExecution::ThreadPool, [Dossier, Air]() -> TSharedPtr<FVol::FMeteo, ESPMode::ThreadSafe>
		{
			TSharedPtr<FVol::FMeteo, ESPMode::ThreadSafe> M = MakeShared<FVol::FMeteo, ESPMode::ThreadSafe>(); TArray<uint8> Octets; if (!FFileHelper::LoadFileToArray(Octets, *Air) || !M->Air.Charge(Octets.GetData(), Octets.Num())) return nullptr;
			FFileHelper::LoadFileToArray(M->Nue, *FPaths::Combine(Dossier, TEXT("Nue.film"))); FFileHelper::LoadFileToArray(M->Vent, *FPaths::Combine(Dossier, TEXT("Vent.film"))); return M;
		});
	}
}

void ANuagesVisite::Tick(float Duree)
{
	AActor::Tick(Duree); const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0); if (!Simu || (Vol && Vol->bRate)) NuagesArrivee().Nuages = 1.f;      // rien a attendre
	if (!Simu || !Camera) return;
	FVol& V = *Vol; const NuagesSol::FAxes A(NuagesAncre()); const FVector Oeil = Camera->GetCameraLocation(); auto Axe = [&A](D3 X) { return FVector(NuagesSol::Dot(X, A.Est), NuagesSol::Dot(X, A.Sud), NuagesSol::Dot(X, A.Haut)); };
	const D3 P = A.Haut * (NuagesSol::R + Oeil.Z / 100.) + A.Est * (Oeil.X / 100.) + A.Sud * (Oeil.Y / 100.), N = NuagesSol::Unite(P); const double Alt = NuagesSol::Long(P) - NuagesSol::R;
	if (!V.bParti)      // on arrive maintenant s'il fait jour la ou l'on est, sinon a 8 h le lendemain
	{
		V.bParti = true; V.N = N; if (std::fabs(N.z) > .9) V.Ax = D3{ 1., 0., 0. };
		const double Debut = FMath::Max(V.Air.Dernier - IMAGES + 1, 0) * V.Air.Heures, Ici = FMath::Fmod(Debut + (std::atan2(N.y, N.x) - std::atan2(V.Air.Soleil[1], V.Air.Soleil[0])) * 12. / NuagesSol::Pi + 60., 24.); V.Heure = Debut + (Ici < 8. ? 8. - Ici : Ici > 15. ? 32. - Ici : 0.);
	}
	Meteo(Duree); const double Fin = V.Air.Fin(); const bool bAttend = V.Calcul.IsValid() && V.Heure > Fin;      // en avance sur la meteo : le temps s'arrete, et rien ne nait
	// Le chemin de l'oeil dans le domaine : x vers Ax, y a sa gauche. Ax suit la courbe du sol sans tourner
	V.Ax = NuagesSol::Unite(V.Ax - N * NuagesSol::Dot(V.Ax, N)); const D3 Ay = NuagesSol::Croix(N, V.Ax), Fait = (N - V.N) * NuagesSol::R; V.N = N; V.D = V.D + FVector2D(NuagesSol::Dot(Fait, V.Ax), NuagesSol::Dot(Fait, Ay));
	const NuagesColonne::FGrille G = Simu->Grille(); const double Maille = Simu->Scene.Plat * Simu->Dx;

	// La naissance, en arriere-plan
	if (V.Naissance.IsValid() && V.Naissance.IsReady())
	{
		const FCalcul S = V.Naissance.Get(); V.Naissance.Reset(); V.bRate = !S;
		if (S) { Arrete(); Simu = S; Installe(); V.bNe = true; ++V.Numero; Horloge = V.HorlogeAvant = 0.; Allure = Vitesse; for (FVector2D& X : V.Glisse) X = FVector2D(); }
	}
	else if (!V.Naissance.IsValid() && !V.bRate && !bAttend && V.Local <= 0.f && Alt < PRES && (!V.bNe || V.D.Size() > LOIN || FMath::Abs(V.Heure - V.HeureNe) > VIEUX))
	{
		V.Ici = V.Air.Lis(N.x, N.y, N.z, V.Heure); V.D = V.DSol = FVector2D(); V.HeureNe = V.HeureSol = V.Heure; V.bNe = false;
		V.Naissance = Async(EAsyncExecution::ThreadPool, [Dossier = NuagesDonnees(), Cle = Depart, C = V.Ici, G, Maille, N, Ax = V.Ax, Motif = V.Motif, Soleil = V.Soleil()]() -> FCalcul
		{
			FCalcul S = MakeShared<FNuageSimu, ESPMode::ThreadSafe>(); if (!S->Charge(Dossier, Cle)) return FCalcul();
			const FVector2D Rien[3] = {}; double Lcl = 0.; const FAir M = Souffle(C, G, N, Ax, Motif, Rien, Lcl); S->Nait(*M, C.Ts, Lcl + C.Haut); S->Faconne(Arpente(G, Maille, N, Ax, FVector2D(), C, Soleil)); S->bMemoire = false; S->Lent = .022f; return S;      // on garde 45 images par seconde avant de calculer plus vite
		});
	}

	// Le temps : vingt fois le vrai pres des nuages, et toujours plus vite en montant. Pres d'eux, c'est leur calcul qui donne l'heure
	const FNuageScene& Q = Simu->Scene; const FNuageSimu::FHeures H = Simu->Lis(); const bool bVite = H.Apres < Q.Formation * 60., bMontre = V.bNe && !bVite && Alt < VOIT; const double Avant = Horloge;
	Vitesse = 20.f * FMath::Pow(36.f, FMath::Clamp(float(FMath::Loge(FMath::Max(Alt, 1.) / 2e4) / 4.605), 0.f, 1.f));
	if (V.Calcul.IsValid()) Vitesse = FMath::Min(Vitesse, float(FMath::Max(Fin - V.Heure, 0.) * 180.));      // jamais plus loin que la meteo calculee : on ralentit quand il n'en reste plus que vingt secondes
	if (float& Pret = NuagesArrivee().Nuages; Pret < 1.f && V.bNe) Pret = bVite ? float(H.Apres / (Q.Formation * 60.)) : 1.f;
	float Voulue = Vitesse; if (H.Reste > 0. && Horloge >= H.Avant) Voulue = FMath::Min(Voulue, float((H.Apres - Horloge) / H.Reste));
	Allure = FMath::Lerp(Allure, Voulue, FMath::Min(Duree * 6.f, 1.f)); if (V.bNe && bVite) { Horloge = H.Apres; V.HeureNe = V.Heure; } else if (bMontre) Horloge = FMath::Clamp(Horloge + Duree * Allure, FMath::Min(H.Debut, H.Apres), H.Apres);
	V.Heure = V.Heure + (bMontre ? Horloge - Avant : double(Duree) * Vitesse) / 3600.;
	const float Cible = bMontre ? 1.f - FMath::SmoothStep(float(NET), float(VOIT), float(Alt)) : 0.f; V.Local += (Cible - V.Local) * (1.f - FMath::Exp(-Duree)); if (Cible <= 0.f && V.Local < .004f) V.Local = 0.f;

	// Ce que le domaine doit savoir du lieu et de l'heure : son air deux fois par seconde, son sol tous les trois kilometres
	const D3 Soleil = V.Soleil(); V.Attente += Duree;
	if (V.bNe && (bVite || bMontre || V.Local > 0.f))
	{
		if (V.Attente > .5f)
		{
			const FColonne C = V.Air.Lis(N.x, N.y, N.z, V.Heure); const float K = 1.f - FMath::Exp(-V.Attente / 10.f); float* I = reinterpret_cast<float*>(&V.Ici); const float* J = reinterpret_cast<const float*>(&C); for (int32 X = 0; X < NuagesColonne::NOMBRES; ++X) I[X] += K * (J[X] - I[X]);
			const FAir M = Souffle(V.Ici, G, N, V.Ax, V.Motif, V.Glisse, V.Lcl); V.Attente = 0.f; const double Pas = Horloge - V.HorlogeAvant; V.HorlogeAvant = Horloge;
			for (int32 E = 0; E < 3; ++E)               // les taches humides vont avec le vent de leur etage
			{
				double S = 1e-12, X = 0., Y = 0.; for (int32 Z = 0; Z < G.Nz; ++Z) { const double W = M->Taches[E * G.Nz + Z]; S += W; X += W * M->Prof[7 * (G.Nz + 2) + Z + 1]; Y += W * M->Prof[8 * (G.Nz + 2) + Z + 1]; }
				V.Glisse[E] = V.Glisse[E] + FVector2D(X / S * Pas / Maille, Y / S * Pas / Maille);
			}
			ENQUEUE_RENDER_COMMAND(NuagesAir)([S = Simu, M](FRHICommandListImmediate&) { S->Respire(M); });
		}
		if (V.Sol.IsValid() && V.Sol.IsReady()) { const FModele M = V.Sol.Get(); V.Sol.Reset(); if (V.NumeroSol == V.Numero) { ENQUEUE_RENDER_COMMAND(NuagesRelief)([S = Simu, M](FRHICommandListImmediate&) { S->Faconne(M); }); } }
		else if (!V.Sol.IsValid() && ((V.D - V.DSol).Size() > 3000. || FMath::Abs(V.Heure - V.HeureSol) > .4))
		{
			V.DSol = V.D; V.HeureSol = V.Heure; V.NumeroSol = V.Numero; V.Sol = Async(EAsyncExecution::ThreadPool, [G, Maille, N, Ax = V.Ax, D = V.D, C = V.Ici, Soleil] { return Arpente(G, Maille, N, Ax, D, C, Soleil); });
		}
	}

	// La lumiere et le regard, dans les axes du monde pour Unreal, puis dans ceux du domaine pour les nuages
	Regard.Aspect = FVector4f(Q.Relief, Q.Opacite, Q.Flou, Q.Vapeur); Regard.Duree = Duree; Regard.Temps = float(FMath::Fmod(GetWorld()->GetTimeSeconds(), 3600.)); Regard.bNuage = V.Local > 0.f;
	Astre = Axe(Soleil); HautSoleil = FMath::RadiansToDegrees(FMath::Asin(float(FMath::Clamp(NuagesSol::Dot(Soleil, N), -1., 1.)))); Eclaire(Oeil); Vise(); Regard.Jour = FMath::Max(FMath::Sin(FMath::DegreesToRadians(HautSoleil)), 0.f); Regard.bEau = false;
	const FVector X = Axe(V.Ax), Y = Axe(Ay * -1.), Z = Axe(N); auto Dedans = [&](const FVector3f& B) { const FVector C(B); return FVector3f(float(FVector::DotProduct(C, X)), float(FVector::DotProduct(C, Y)), float(FVector::DotProduct(C, Z))); };
	Regard.Avant = Dedans(Regard.Avant); Regard.Droite = Dedans(Regard.Droite); Regard.Haut = Dedans(Regard.Haut); Regard.Soleil = Dedans(Regard.Soleil); Regard.Oeil = FVector3f(0.f, 0.f, float(Alt)); Regard.Derive = FVector3f(float(-V.D.X), float(V.D.Y), 0.f);
	auto Trois = [](UMaterialInstanceDynamic* M, const TCHAR* Nom, const FVector& B) { M->SetVectorParameterValue(Nom, FLinearColor(float(B.X), float(B.Y), float(B.Z))); };
	Boite->SetVisibility(V.Local > 0.f); Boite->SetWorldScale3D(FVector(1000.)); Boite->SetWorldLocation(Oeil); Film->SetWorldLocation(Oeil); Vue->SetScalarParameterValue(TEXT("Local"), V.Local); Trois(Vue, TEXT("Forme"), FVector(Q.Base, 0., Q.Epaisseur));
	if (VueOmbre)
	{
		VueOmbre->SetScalarParameterValue(TEXT("Local"), V.Local); Trois(VueOmbre, TEXT("Pied"), Oeil / 100. - Z * Alt); Trois(VueOmbre, TEXT("AxeX"), X); Trois(VueOmbre, TEXT("AxeY"), Y); Trois(VueOmbre, TEXT("AxeZ"), Z);
		Trois(VueOmbre, TEXT("Soleil"), FVector(Regard.Soleil)); Trois(VueOmbre, TEXT("Derive"), FVector(Regard.Derive));
	}
	if (VueFilm)
	{
		const std::pair<const TCHAR*, D3> Dit[] = { { TEXT("Ou"), N }, { TEXT("Est"), A.Est }, { TEXT("Sud"), A.Sud }, { TEXT("Dessus"), A.Haut }, { TEXT("Soleil"), Soleil } }; for (const auto& B : Dit) Trois(VueFilm, B.first, FVector(B.second.x, B.second.y, B.second.z));
		VueFilm->SetScalarParameterValue(TEXT("Alt"), float(Alt / 1000.)); VueFilm->SetScalarParameterValue(TEXT("Heure"), float(FMath::Fmod(FMath::Min(V.Heure, Fin), IMAGES * V.Air.Heures))); Trois(VueFilm, TEXT("ZCentre"), FVector(-N.x, -N.y, -N.z)); VueFilm->SetScalarParameterValue(TEXT("Local"), V.Local);
	}

	// La mer autour de soi. Le vent de la meteo est celui d'une centaine de metres : il en reste 81 % a 10 m au-dessus de l'eau (profil logarithmique)
	if (Alt < 2e4 && NuagesLeSol().C.L)
	{
		auto Air = [&V](D3 P, double Avant, float* W) { const NuagesColonne::FColonne C = V.Air.Lis(P.x, P.y, P.z, V.Heure - Avant); W[0] = .81f * C.Est[0]; W[1] = .81f * C.Nord[0]; };
		float Ici[2]; Air(N, 0., Ici); if (Alt < 200. && H.Cap.X * H.Cap.X + H.Cap.Y * H.Cap.Y > 0.f) { const NuagesSol::FAxes B(N); const D3 W = V.Ax * H.Cap.X - Ay * H.Cap.Y; Ici[0] += V.Local * float(NuagesSol::Dot(W, B.Est) - Ici[0]); Ici[1] += V.Local * float(-NuagesSol::Dot(W, B.Sud) - Ici[1]); }      // sous un nuage calcule, la rafale de l'averse
		NuagesLaMer().Avance(NuagesLeSol().C, N, NuagesAncre(), Duree, Air, Ici);
	}

	// Ce qu'on entend, ce qui tombe, ce qu'on lit
	const float L = V.Local; const FVector4f Sonde(H.Sonde.X * L, H.Sonde.Y * L, H.Sonde.Z * L, H.Sonde.W * L); const FVector3f Tombe = H.Tombe * L; VentIci = H.Sonde.X * L; Regard.Froid = H.Mesure.X;
	Goutte(Duree, FVector(V.D.X, -V.D.Y, Alt) * 100., Sonde, Tombe, H.Cap);
	Ecoute(FVector(0., 0., FMath::Max(Alt - V.Bas, 0.) * 100.), Sonde, Tombe, H.Autour, FVector3f(X * H.Cap.X + Y * H.Cap.Y)); V.AttenteTexte += Duree; ++V.Images;
	if (V.AttenteTexte > .25f)
	{
		const NuagesSol::Terrain& Sol = NuagesLeSol(); double Bas = 0.; if (Sol.C.L) { const NuagesSol::Point S = Sol.Lis(N, 30.f); Bas = FMath::Max(S.h, S.eau); }
		const bool bIci = Alt - Bas < 2e4; const NuagesColonne::FTemps C = NuagesColonne::Temps(V.Air.Lis(N.x, N.y, N.z, V.Heure), bIci ? Alt : Bas + 2.); double Est = C.Est, Nord = C.Nord, T = C.T - 273.15; const NuagesSol::FAxes B(N);      // de tres haut, le temps qu'il fait au sol sous soi
		if (L > .5f && H.Cap.X * H.Cap.X + H.Cap.Y * H.Cap.Y > 0.f) { const D3 W = V.Ax * H.Cap.X - Ay * H.Cap.Y; Est = NuagesSol::Dot(W, B.Est); Nord = -NuagesSol::Dot(W, B.Sud); T = H.Mesure.X; }      // dans les nuages calcules, leur air a eux
		FGlobeReleve R; R.Temperature = T; R.Vent = FMath::Sqrt(Est * Est + Nord * Nord) * 3.6; R.Cap = FMath::Atan2(float(-Est), float(-Nord)) * 180. / NuagesSol::Pi; R.Pression = C.P; const double Date = V.Air.Jour0 + V.Heure / 24. + std::atan2(N.y, N.x) / (2. * NuagesSol::Pi); R.Jour = FMath::FloorToInt32(Date); R.Heure = (Date - R.Jour) * 24.;
		Texte = NuagesReleve(V.Images / V.AttenteTexte, R); const NuagesSol::Mer& M = NuagesLaMer();
		for (int32 I = 0; I < 2; ++I) if (const double Haut = M.Force(M.M0[I], 0.); bIci && Haut > .05) Texte += FString::Printf(TEXT("\n%s %.1f m, %.0f s"), I ? TEXT("Houle") : TEXT("Vagues"), Haut, M.Periode(I));
		if (const double Kmh = std::hypot(M.Courant[0], M.Courant[1]) * 3.6; bIci && Kmh > .05) Texte += FString::Printf(TEXT("\nCourant %.1f km/h, cap %s"), Kmh, NuagesCap(std::atan2(M.Courant[0], M.Courant[1]) * 180. / NuagesSol::Pi));
		V.Images = 0; V.AttenteTexte = 0.f;
		V.Bas = Bas;
	}
	if (!V.bNe || !(bVite || bMontre || L > 0.f)) return;      // caches, les nuages attendent
	const int32 M = Simu->N; FNuageRegard Voit = Regard; if (L <= 0.f) Voit.Vers = Voit.VersLoin = nullptr;
	const FIntVector Case((Simu->Trouve(V.D.X) % M + M) % M, (Simu->Trouve(V.D.Y) % M + M) % M, Simu->TrouveZ(FMath::Max(Alt, 0.)));
	ENQUEUE_RENDER_COMMAND(NuagesAvance)([S = Simu, Part = NuagesArrivee().Nuages < 1.f ? 1.f : .25f, Voit, Quand = Horloge, bVite, Case, Lampe = FVector3f(Regard.Soleil.X, -Regard.Soleil.Y, Regard.Soleil.Z)](FRHICommandListImmediate& RHICmdList) { S->PartVite = Part; S->Avance(RHICmdList, Quand, bVite, Case, Lampe, Voit); });
}
