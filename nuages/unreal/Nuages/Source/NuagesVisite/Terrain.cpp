// Pose dans Unreal le sol calcule par Sol.h, et s'y promene. Le monde a pour origine l'ancrage, au niveau de la mer sous la camera : 1 unite = 1 cm, X est, Y sud, Z haut.
#include "Terrain.h"

#include "Async/Async.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Modules/ModuleManager.h"
#include "ProceduralMeshComponent.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, NuagesVisite)

using namespace NuagesSol;
NUAGES_API const NuagesSol::Terrain& NuagesLeSol();
NUAGES_API NuagesSol::D3& NuagesAncre();
NUAGES_API bool NuagesPause(APlayerController* C, bool bBascule);

namespace
{
	constexpr double OEIL = 1.75, DEGRES = 3.14159265358979 / 180.;
	constexpr int32 ENSEMBLE = 24;      // morceaux calcules a la fois
	constexpr int64 GARDE = 300;        // images pendant lesquelles un morceau inutile reste en memoire

	FVector Monde(const FAxes& A, D3 P) { const D3 D = P - A.Haut * R; return FVector(Dot(D, A.Est), Dot(D, A.Sud), Dot(D, A.Haut)) * 100.; }
	D3 Planete(const FAxes& A, const FVector& V) { return A.Haut * R + A.Est * (V.X / 100.) + A.Sud * (V.Y / 100.) + A.Haut * (V.Z / 100.); }

	/** Les morceaux sont en axes de la planete, y retourne : il ne reste qu'une vraie rotation pour les poser. */
	FTransform Place(const FAxes& A, D3 Centre) { return FTransform(FMatrix(FVector(A.Est.x, A.Sud.x, A.Haut.x), FVector(-A.Est.y, -A.Sud.y, -A.Haut.y), FVector(A.Est.z, A.Sud.z, A.Haut.z), Monde(A, Centre))); }

	TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe> Prepare(Cle K)
	{
		const Morceau M = Batit(NuagesLeSol(), K); TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe> S = MakeShared<FTerrainMorceau, ESPMode::ThreadSafe>(); S->Centre = M.Centre; S->Bas = M.Bas; S->Hautm = M.Hautm;
		auto Octet = [](float X) { return uint8(Borne(X, 0.f, 1.f) * 255.f + .5f); }; const int32 V = int32(M.P.size() / 3), E = int32(M.E.size() / 4); S->P.Reserve(V); S->N.Reserve(V); S->U.Reserve(V); S->C.Reserve(V);
		for (int32 I = 0; I < V; ++I) { S->P.Add(FVector(M.P[I * 3], -M.P[I * 3 + 1], M.P[I * 3 + 2]) * 100.); S->N.Add(FVector(M.N[I * 3], -M.N[I * 3 + 1], M.N[I * 3 + 2])); S->U.Add(FVector2D(M.U[I * 2], M.U[I * 2 + 1])); S->C.Add(FColor(Octet(M.C[I * 4]), Octet(M.C[I * 4 + 1]), Octet(M.C[I * 4 + 2]), Octet(M.C[I * 4 + 3]))); }
		S->T.Append(M.T.data(), int32(M.T.size())); S->Te.Append(M.Te.data(), int32(M.Te.size())); if (M.Te.empty()) return S;
		for (int32 I = 0; I < E; ++I)      // l'eau : verte pres du bord, bleu nuit au large
		{
			const float* X = &M.E[I * 4]; const D3 N = Unite(M.Centre + D3{ X[0], X[1], X[2] }); const float F = Lisse(0.f, 40.f, X[3]);
			S->Pe.Add(FVector(X[0], -X[1], X[2]) * 100.); S->Ne.Add(FVector(N.x, -N.y, N.z)); S->Ue.Add(S->U[I]); S->Ce.Add(FColor(Octet(Mele(.30f, .10f, F)), Octet(Mele(.52f, .22f, F)), Octet(Mele(.52f, .36f, F)), 255));
		}
		return S;
	}
}

ANuagesTerrain::ANuagesTerrain() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Centre")); }      // apres la camera

void ANuagesTerrain::BeginPlay()
{
	Super::BeginPlay(); Ancre = NuagesAncre();
	if (!NuagesLeSol().C.L && GEngine) GEngine->AddOnScreenDebugMessage(70, 60.f, FColor::Red, TEXT("Sol introuvable : à l'accueil, prépare la visite"));
}

void ANuagesTerrain::EndPlay(const EEndPlayReason::Type Raison) { for (FChantier& C : Chantiers) C.Travail.Wait(); Chantiers.clear(); Poses.clear(); Super::EndPlay(Raison); }

void ANuagesTerrain::Pose(Cle K, const FTerrainMorceau& M)
{
	// shortcut: ProceduralMeshComponent garde aussi les points en memoire vive (environ 0,7 Mo par morceau) ; un dessin a nous le jour ou la memoire manque
	UProceduralMeshComponent* C = NewObject<UProceduralMeshComponent>(this); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(K.n >= 11); C->SetVisibility(false); C->SetRelativeTransform(Place(FAxes(Ancre), M.Centre));
	const TArray<FProcMeshTangent> Aucune; C->CreateMeshSection(0, M.P, M.T, M.N, M.U, M.C, Aucune, false); C->SetMaterial(0, MatiereSol);
	if (M.Te.Num() > 0) { C->CreateMeshSection(1, M.Pe, M.Te, M.Ne, M.Ue, M.Ce, Aucune, false); C->SetMaterial(1, MatiereEau); }
	C->RegisterComponent(); FPose P; P.Maille = C; P.Centre = M.Centre; P.Bas = M.Bas; P.Hautm = M.Hautm; P.Lu = Image; Poses[K] = P;
}

void ANuagesTerrain::Tick(float Duree)
{
	Super::Tick(Duree); const Terrain& Sol = NuagesLeSol(); APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0); if (!Sol.C.L || !Camera) return; ++Image;
	const D3 A = NuagesAncre(); const FAxes Axes(A); if (Long(A - Ancre) > 0.) { Ancre = A; for (auto& P : Poses) P.second.Maille->SetRelativeTransform(Place(Axes, P.second.Centre)); }
	// Ce qui est pret : pas plus de 2 ms par image, pour que le vol reste fluide
	const double Fin = FPlatformTime::Seconds() + .002;
	for (size_t I = 0; I < Chantiers.size() && FPlatformTime::Seconds() < Fin;) if (Chantiers[I].Travail.IsReady()) { Pose(Chantiers[I].Cle, *Chantiers[I].Travail.Get()); if (I + 1 < Chantiers.size()) Chantiers[I] = MoveTemp(Chantiers.back()); Chantiers.pop_back(); } else ++I;
	const D3 Oeil = Planete(Axes, Camera->GetCameraLocation()); std::vector<std::pair<double, Cle>> Voulus;
	auto Pret = [this](Cle K) -> const FPose* { const auto P = Poses.find(K); if (P == Poses.end()) return nullptr; P->second.Lu = Image; return &P->second; };
	auto Demande = [&](Cle K, double D) { Voulus.push_back({ K.n * 1e9 + D, K }); };
	for (int32 F = 0; F < 6; ++F) { const Cle K{ F, 0, 0, 0 }; if (Pret(K)) Parcourt(K, Oeil, Finesse, Pret, [this](Cle M) { Poses[M].Vu = Image; }, Demande); else Demande(K, 0.); }
	std::sort(Voulus.begin(), Voulus.end());      // les grands d'abord, puis les plus proches
	for (const auto& V : Voulus)
	{
		if (int32(Chantiers.size()) >= ENSEMBLE) break;
		const Cle K = V.second; bool bDeja = false; for (const FChantier& C : Chantiers) bDeja |= C.Cle == K;
		if (bDeja) continue;
		FChantier C; C.Cle = K; C.Travail = Async(EAsyncExecution::ThreadPool, [K] { return Prepare(K); }); Chantiers.push_back(MoveTemp(C));
	}
	for (auto P = Poses.begin(); P != Poses.end();)
	{
		FPose& M = P->second; const bool bVoir = M.Vu == Image; if (bVoir != M.bVisible) { M.bVisible = bVoir; M.Maille->SetVisibility(bVoir); }
		if (P->first.n > 0 && Image - M.Lu > GARDE) { M.Maille->DestroyComponent(); P = Poses.erase(P); } else ++P;
	}
}

ANuagesJeuVisite::ANuagesJeuVisite() { DefaultPawnClass = ANuagesVisiteur::StaticClass(); }

ANuagesVisiteur::ANuagesVisiteur() { PrimaryActorTick.bCanEverTick = true; bAddDefaultMovementBindings = false; Ou = Unite(D3{ -.462, -.745, .482 }) * (R + 9e6); }

void ANuagesVisiteur::Vole(double Duree, FVector Ordre, double Tourne, double Leve, double Fois)
{
	const Terrain& Sol = NuagesLeSol(); D3 Haut = Unite(Ou); auto Couche = [&] { Cap = Cap - Haut * Dot(Cap, Haut); if (Long(Cap) < 1e-3) Cap = Croix(Haut, std::fabs(Haut.z) < .9 ? D3{ 0., 0., 1. } : D3{ 1., 0., 0. }); Cap = Unite(Cap); };
	auto Plancher = [&](D3 N) { if (!Sol.C.L) return OEIL; const Point P = Sol.Lis(N, .6f); return std::max(P.h, P.eau) + OEIL; };
	// De la planete, l'est est a droite du nord : on tourne a droite en allant de Cap vers Croix(Cap, Haut)
	Couche(); Cap = Cap * std::cos(Tourne * DEGRES) + Croix(Cap, Haut) * std::sin(Tourne * DEGRES); Site = std::min(std::max(Site + Leve, -89.), 89.);
	const D3 Regard = Cap * std::cos(Site * DEGRES) + Haut * std::sin(Site * DEGRES), Droite = Croix(Cap, Haut); double Bas = Plancher(Haut); const double H0 = Long(Ou) - R - Bas; const bool bSol = H0 < .05 && Ordre.Z <= 0.;
	const D3 Voulu = ((bSol ? Cap : Regard) * Ordre.X + Droite * Ordre.Y + Haut * Ordre.Z) * (std::max(H0, bSol ? 1.5 : 3.) * Fois);      // en une seconde, on parcourt sa hauteur ; au sol, on marche
	Elan = Elan + (Voulu - Elan) * (1. - std::exp(-6. * Duree)); Ou = Ou + Elan * Duree; Haut = Unite(Ou); Bas = Plancher(Haut);
	const double Z = Long(Ou) - R; Ou = Haut * (R + (bSol ? Bas : std::min(std::max(Z, Bas), 3e7))); Hauteur = Long(Ou) - R - Bas; Couche();      // au sol, on suit le terrain, en descente aussi
	if (Long(Haut - NuagesAncre()) * R > 20000. + .3 * Hauteur) NuagesAncre() = Haut;
	const FAxes A(NuagesAncre()); auto Axe = [&A](D3 D) { return FVector(Dot(D, A.Est), Dot(D, A.Sud), Dot(D, A.Haut)); };
	SetActorLocation(Monde(A, Ou)); Vers = FRotationMatrix::MakeFromXZ(Axe(Cap * std::cos(Site * DEGRES) + Haut * std::sin(Site * DEGRES)), Axe(Haut)).Rotator();
}

void ANuagesVisiteur::Tick(float Duree)
{
	Super::Tick(Duree); APlayerController* C = Cast<APlayerController>(GetController()); if (!C) return;
	if (!bPris) { bPris = true; C->SetInputMode(FInputModeGameOnly()); C->SetShowMouseCursor(false); }
	if (C->WasInputKeyJustPressed(EKeys::Tab) || C->WasInputKeyJustPressed(EKeys::M) || C->WasInputKeyJustPressed(EKeys::Escape)) NuagesPause(C, true);
	const bool bPause = NuagesPause(C, false); auto Appuie = [C, bPause](std::initializer_list<FKey> Touches) { if (bPause) return 0.; for (const FKey& T : Touches) if (C->IsInputKeyDown(T)) return 1.; return 0.; };
	float X = 0.f, Y = 0.f; C->GetInputMouseDelta(X, Y); if (bPause) X = Y = 0.f;
	Vole(FMath::Min(Duree, .1f), FVector(Appuie({ EKeys::Z, EKeys::Up }) - Appuie({ EKeys::S, EKeys::Down }), Appuie({ EKeys::D, EKeys::Right }) - Appuie({ EKeys::Q, EKeys::Left }), Appuie({ EKeys::E, EKeys::SpaceBar }) - Appuie({ EKeys::A, EKeys::LeftControl })), X * 2.5, Y * 2.5, Appuie({ EKeys::LeftShift, EKeys::RightShift }) > 0. ? 4. : 1.);
	++Images; Attente += Duree; if (Attente < .25f || !GEngine) return; const D3 N = Unite(Ou);
	GEngine->AddOnScreenDebugMessage(71, 1.f, FColor::White, FString::Printf(TEXT("%.0f FPS   lat %.2f   lon %.2f   altitude %.0f m   hauteur %.0f m"), Images / Attente, std::asin(N.z) / DEGRES, std::atan2(N.y, N.x) / DEGRES, Long(Ou) - R, Hauteur)); Images = 0; Attente = 0.f;
}

void ANuagesVisiteur::EndPlay(const EEndPlayReason::Type Raison) { if (NuagesPause(nullptr, false)) NuagesPause(Cast<APlayerController>(GetController()), true); Super::EndPlay(Raison); }

void ANuagesVisiteur::CalcCamera(float Duree, FMinimalViewInfo& Sortie) { Super::CalcCamera(Duree, Sortie); Sortie.Location = GetActorLocation(); Sortie.Rotation = Vers; }
