// Pose dans Unreal le sol calcule par Sol.h, et s'y promene. Le monde a pour origine l'ancrage, au niveau de la mer sous la camera : 1 unite = 1 cm, X est, Y sud, Z haut.
#include "Terrain.h"

#include "Async/Async.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2DArray.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, NuagesVisite)

namespace NuagesMer
{
using std::cos; using std::exp; using std::floor; using std::sin; using std::sqrt;
struct float3 { float x, y, z; float3(float X, float Y, float Z) : x(X), y(Y), z(Z) {} };
struct float4 { float x, y, z, w; };
#include "../../Shaders/Houle.ush"
}

using namespace NuagesSol;
NUAGES_API const NuagesSol::Terrain& NuagesLeSol();
NUAGES_API NuagesSol::D3& NuagesAncre();
NUAGES_API UTexture2DArray* NuagesDeroule(const TCHAR* Nom, bool bCarreau);
NUAGES_API NuagesSol::Arrivee& NuagesArrivee();
NUAGES_API NuagesSol::Mer& NuagesLaMer();
NUAGES_API bool NuagesPause(APlayerController* C, bool bBascule);
NUAGES_API void NuagesAttend(APlayerController* C, bool bOuvre);

namespace
{
	constexpr double OEIL = 1.75, DEGRES = 3.14159265358979 / 180.;
	constexpr double PAS = 1.4, COURSE = 5., MARCHE = .5, SAUT = 3.;      // m/s, m/s, hauteur (m) que l'on enjambe, m/s vers le haut
	constexpr int32 ENSEMBLE = 24, PEU = 4;      // morceaux calcules a la fois ; PEU quand presque rien ne manque, a pied : le reste du processeur va a Unreal
	constexpr int32 ENVOI = 40000;      // points envoyes a la carte graphique par image : un carre qui se coupe en quatre en a jusqu'a 236 000, et Unreal les copie tous dans la meme image
	constexpr double AUTOUR = 9000., LOIN = 40000., HORIZON = 110000., BASSE = 12000., PRES = 4000., RAS = 2500.;      // HORIZON : jusqu'ou les grandes vallees sont creusees ; PRES, RAS : jusqu'ou le sol a 4 m s'etend, et la hauteur de vol ou l'on cesse d'en creuser ; relief fin attendu avant d'entrer, puis creuse en avance (m) ; altitude au-dessus de laquelle on n'en creuse plus
	constexpr int64 GARDE = 120;        // images pendant lesquelles un morceau inutile reste en memoire

	FVector Monde(const FAxes& A, D3 P) { const D3 D = P - A.Haut * R; return FVector(Dot(D, A.Est), Dot(D, A.Sud), Dot(D, A.Haut)) * 100.; }
	D3 Planete(const FAxes& A, const FVector& V) { return A.Haut * R + A.Est * (V.X / 100.) + A.Sud * (V.Y / 100.) + A.Haut * (V.Z / 100.); }

	/** Les morceaux sont en axes de la planete, y retourne : il ne reste qu'une vraie rotation pour les poser. */
	FTransform Place(const FAxes& A, D3 Centre) { return FTransform(FMatrix(FVector(A.Est.x, A.Sud.x, A.Haut.x), FVector(-A.Est.y, -A.Sud.y, -A.Haut.y), FVector(A.Est.z, A.Sud.z, A.Haut.z), Monde(A, Centre))); }

	TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe> Prepare(Cle K)
	{
		const Morceau M = Batit(NuagesLeSol(), K); TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe> S = MakeShared<FTerrainMorceau, ESPMode::ThreadSafe>(); S->Centre = M.Centre; S->Bas = M.Bas; S->Hautm = M.Hautm;
		auto Octet = [](float X) { return uint8(Borne(X, 0.f, 1.f) * 255.f + .5f); }; const int32 V = int32(M.P.size() / 3), E = int32(M.E.size() / 6); S->P.Reserve(V); S->N.Reserve(V); S->C.Reserve(V); for (TArray<FVector2f>& U : S->U) U.Reserve(V);
		for (int32 I = 0; I < V; ++I) { S->P.Add(FVector3f(M.P[I * 3], -M.P[I * 3 + 1], M.P[I * 3 + 2]) * 100.f); S->N.Add(FVector3f(M.N[I * 3], -M.N[I * 3 + 1], M.N[I * 3 + 2])); const float* U = &M.U[I * 8]; S->U[0].Add(FVector2f(U[0], U[1])); S->U[1].Add(FVector2f(U[2], U[3])); S->U[2].Add(FVector2f(U[4], M.C[I * 4 + 3])); S->U[3].Add(FVector2f(U[5], U[6])); S->C.Add(FColor(Octet(M.C[I * 4]), Octet(M.C[I * 4 + 1]), Octet(M.C[I * 4 + 2]), Octet(U[7]))); }
		S->T.Append(reinterpret_cast<const uint32*>(M.T.data()), int32(M.T.size())); S->Te.Append(reinterpret_cast<const uint32*>(M.Te.data()), int32(M.Te.size())); if (M.Te.empty()) return S;
		for (int32 I = 0; I < E; ++I)      // l'eau : son fond, si elle est douce, sa farine de roche, et la pente du fond ou le courant
		{
			const float* X = &M.E[I * 6]; const D3 Q = M.Centre + D3{ X[0], X[1], X[2] }, N = Unite(Q); const float Niveau = float(Long(Q) - R);
			S->Pe.Add(FVector3f(X[0], -X[1], X[2]) * 100.f); S->Ne.Add(FVector3f(float(N.x), float(-N.y), float(N.z))); S->Ue.Add(FVector2f(std::min(X[3], 1000.f), Niveau > 1.5f ? 1.f + Farine(N, Niveau) : 0.f)); S->Ve.Add(FVector2f(X[4], X[5]));
		}
		return S;
	}
}

ANuagesTerrain::ANuagesTerrain() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Centre")); }      // apres la camera

void ANuagesTerrain::BeginPlay()
{
	Super::BeginPlay(); Ancre = NuagesAncre();
	if (UTexture2DArray* Ton = MatiereSol ? NuagesDeroule(TEXT("Ton"), true) : nullptr, *Pente = Ton ? NuagesDeroule(TEXT("Pente"), true) : nullptr, *Teinte = Pente ? NuagesDeroule(TEXT("Teinte"), true) : nullptr; Teinte)      // sans elles, le sol garde ses couleurs, sans grain
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MatiereSol, this); M->SetTextureParameterValue(TEXT("Ton"), Ton); M->SetTextureParameterValue(TEXT("Pente"), Pente); M->SetTextureParameterValue(TEXT("Teinte"), Teinte); M->SetScalarParameterValue(TEXT("Fin"), 1.f); MatiereSol = M;
	}
	if (MatiereEau) { UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MatiereEau, this); MatiereEau = M; Mer = M; }
	if (!NuagesLeSol().C.L) NuagesArrivee().Sol = 1.f;
	if (!NuagesLeSol().C.L && GEngine) GEngine->AddOnScreenDebugMessage(70, 60.f, FColor::Red, TEXT("Sol introuvable : à l'accueil, prépare la visite"));
}

void ANuagesTerrain::EndPlay(const EEndPlayReason::Type Raison) { bAssez = true; for (FTaille& T : Tailles) T.Travail.Wait(); Tailles.clear(); for (FChantier& C : Chantiers) C.Travail.Wait(); Chantiers.clear(); Poses.clear(); Super::EndPlay(Raison); }

/** Donne au materiau les vagues, le vent et le courant du moment. */
void ANuagesTerrain::Souffle(float Duree)
{
	Temps += Duree; if (!Mer) return; const NuagesSol::Mer& M = NuagesLaMer(); const double V = std::hypot(M.Vent[0], M.Vent[1]);
	if (!(Cap.X * Cap.X + Cap.Y * Cap.Y > 0.)) Cap = FVector2D(V > 0. ? M.Vent[0] / V : 0., V > 0. ? -M.Vent[1] / V : 0.);      // le sens des petites vagues ne change qu'avec l'ancrage, sinon leur dessin tournerait d'un bloc
	for (int32 I = 0; I < NuagesSol::Mer::TRAINS; ++I) { const float* T = M.Train[I]; Mer->SetVectorParameterValue(*FString::Printf(TEXT("T%d"), I), FLinearColor(T[0], T[1], T[2])); }
	for (int32 I = 0; I < 4; ++I) Mer->SetVectorParameterValue(*FString::Printf(TEXT("F%d"), I), FLinearColor(M.Train[3 * I][3], M.Train[3 * I + 1][3], M.Train[3 * I + 2][3]));      // a part : l'alpha d'un parametre ne sort pas avec sa couleur
	for (int32 I = 0; I < 4; ++I) Mer->SetVectorParameterValue(*FString::Printf(TEXT("C%d"), I), FLinearColor(M.Courte[3 * I], M.Courte[3 * I + 1], M.Courte[3 * I + 2]));
	Mer->SetVectorParameterValue(TEXT("Vent"), FLinearColor(Cap.X, Cap.Y, V)); Mer->SetVectorParameterValue(TEXT("Glisse"), FLinearColor(M.Glisse[0], M.Glisse[1], M.Raide)); Mer->SetVectorParameterValue(TEXT("Risee"), FLinearColor(M.Risee[0], M.Risee[1], M.Mouton)); Mer->SetScalarParameterValue(TEXT("Temps"), Temps);
}

void UNuagesMorceau::Prend(TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe> M, bool bMer)
{
	Morceau = M; bEau = bMer; FProcMeshSection S; for (const FVector3f& P : bEau ? M->Pe : M->P) S.SectionLocalBox += FVector(P); SetProcMeshSection(0, S);      // l'encombrement seul
}

/** Appele chaque fois qu'Unreal envoie le morceau a la carte graphique : quand il apparait, ou quand une matiere change. */
FPrimitiveSceneProxy* UNuagesMorceau::CreateSceneProxy()
{
	FProcMeshSection* S = GetProcMeshSection(0); if (!S || !Morceau.IsValid()) return nullptr;
	const FTerrainMorceau& M = *Morceau; const TArray<FVector3f>&P = bEau ? M.Pe : M.P, &N = bEau ? M.Ne : M.N; S->ProcIndexBuffer = bEau ? M.Te : M.T; S->ProcVertexBuffer.SetNum(P.Num());
	for (int32 I = 0; I < P.Num(); ++I)
	{
		FProcMeshVertex& V = S->ProcVertexBuffer[I]; V.Position = FVector(P[I]); V.Normal = FVector(N[I]); V.UV0 = FVector2D((bEau ? M.Ue : M.U[0])[I]); V.UV1 = FVector2D((bEau ? M.Ve : M.U[1])[I]);
		if (!bEau) { V.UV2 = FVector2D(M.U[2][I]); V.UV3 = FVector2D(M.U[3][I]); V.Color = M.C[I]; }
	}
	FPrimitiveSceneProxy* const Dessin = UProceduralMeshComponent::CreateSceneProxy(); S->ProcVertexBuffer.Empty(); S->ProcIndexBuffer.Empty(); return Dessin;      // il en a fait sa copie
}

void ANuagesTerrain::Pose(Cle K, TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe> S)
{
	const FTerrainMorceau& M = *S; UNuagesMorceau* C = NewObject<UNuagesMorceau>(this); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(K.n >= 17 || (K.n >= 11 && M.Hautm - M.Bas > .06 * Taille(K.n))); C->SetVisibility(false); C->SetRelativeTransform(Place(FAxes(Ancre), M.Centre));
	// Au-dessus, l'ombre : un sol presque plat n'en fait pas, sauf ses pierres de pres. Sous un soleil bas, ses grands triangles se faisaient de l'ombre a eux-memes, tout noirs
	C->Prend(S, false); C->SetMaterial(0, MatiereSol);
	C->RegisterComponent(); FPose P; P.Maille = C;
	if (M.Te.Num() > 0)      // l'eau a part : elle est transparente et ne fait pas d'ombre sur son fond
	{
		P.Eau = NewObject<UNuagesMorceau>(this); P.Eau->SetupAttachment(C); P.Eau->SetCollisionEnabled(ECollisionEnabled::NoCollision); P.Eau->SetCastShadow(false); P.Eau->SetVisibility(false);
		P.Eau->Prend(S, true); P.Eau->SetBoundsScale(float(1. + 20. / Taille(K.n))); P.Eau->SetMaterial(0, MatiereEau); P.Eau->RegisterComponent();
	}
	P.Centre = M.Centre; P.Bas = M.Bas; P.Hautm = M.Hautm; P.Lu = Image - 1; P.Points = M.P.Num() + M.Pe.Num(); FPose& Avant = Poses[K]; P.Vu = Avant.Vu; if (Avant.Maille) { if (Avant.Eau) Avant.Eau->Rend(); Avant.Maille->Rend(); }
	if (Avant.bVisible) { P.bVisible = true; C->SetVisibility(true, true); Envoi += P.Points; } Poses[K] = P;
}

/** Creuse le relief fin autour de l'oeil, et fait refaire les morceaux de sol qu'il change. */
void ANuagesTerrain::Creuse(D3 Oeil, bool bCharge)
{
	const Terrain& Sol = NuagesLeSol(); const D3 N = Unite(Oeil);
	for (size_t I = 0; I < Tailles.size();)
	{
		if (!Tailles[I].Travail.IsReady()) { ++I; continue; }
		const Ici Q = Tailles[I].Ou; if (Sol.Etage(Q.etage).Pose(Q.f, Q.i, Q.j, Tailles[I].Travail.Get())) ++Creuses;
		auto Touche = [&Q, &Sol](Cle K)      // les voisins aussi : ils s'y fondent sur leurs bords. Un grand carreau ne change rien la ou le relief fin est deja pose
		{
			if (K.f != Q.f || K.n <= (Q.etage == 2 ? 12 : Q.etage == 1 ? 5 : 2) || (Q.etage == 0 && K.n >= 9 && Sol.Fins.Lit(K.f, K.i >> (K.n - 9), K.j >> (K.n - 9)))) return false;
			constexpr double B = double(Carreau::B) / Carreau::N; const double T = std::ldexp(1., 6 + 3 * Q.etage - K.n); return K.i * T < Q.i + 1 + B && (K.i + 1) * T > Q.i - B && K.j * T < Q.j + 1 + B && (K.j + 1) * T > Q.j - B;
		};
		for (auto& P : Poses) if (Touche(P.first)) P.second.bVieux = true;
		for (FChantier& C : Chantiers) if (Touche(C.Cle)) C.bVieux = true;
		if (I + 1 < Tailles.size()) Tailles[I] = MoveTemp(Tailles.back()); Tailles.pop_back(); ProchainTour = 0.;
	}
	if (const double Quand = FPlatformTime::Seconds(); Quand > ProchainTour) { ProchainTour = Quand + .5;
		auto Loin = [&N](double C, double D) { return [&N, C, D](int f, int i, int j) { return Long(Direction(f, -Pi / 4. + (i + .5) * C / R, -Pi / 4. + (j + .5) * C / R) - N) * R > D + C; }; }; Sol.Vastes.Oublie(Loin(8. * Carreau::COTE_M, 1.5 * HORIZON)); Sol.Fins.Oublie(Loin(Carreau::COTE_M, 1.5 * LOIN)); Sol.Pres.Oublie(Loin(Carreau::COTE_M / 8., 2. * PRES));      // ce qu'on a quitte
		Manque = Long(Oeil) - R < BASSE ? Manquent(Sol, N, bCharge ? AUTOUR : LOIN) : std::vector<Ici>();
		if (Long(Oeil) - R < BASSE) { const std::vector<Ici> G = ManquentLoin(Sol, N, HORIZON); Manque.insert(Manque.begin(), G.begin(), G.end()); }      // le relief fin en part
		if (Long(Oeil) - R - Sol.Altitude(N, 300.f) < RAS) { const std::vector<Ici> P = ManquentPres(Sol, N, bCharge ? .5 * PRES : PRES); Manque.insert(Manque.begin(), P.begin(), P.end()); } }      // d'abord ce que l'on a sous les yeux
	for (const Ici& Q : Manque)
	{
		if (Tailles.size() >= (bCharge ? 6u : 2u)) break;      // ensuite, deux fils suffisent : a pied, on met une heure a traverser un carreau
		bool bDeja = false; for (const FTaille& T : Tailles) bDeja |= T.Ou.etage == Q.etage && T.Ou.f == Q.f && T.Ou.i == Q.i && T.Ou.j == Q.j;
		if (bDeja || Sol.Etage(Q.etage).Lit(Q.f, Q.i, Q.j)) continue;
		FTaille T; T.Ou = Q; T.Travail = Async(EAsyncExecution::Thread, [&Sol, Q, Stop = &bAssez] { return Calcule(Sol, Q, Stop); }); Tailles.push_back(MoveTemp(T));
	}
}

void ANuagesTerrain::Tick(float Duree)
{
	Super::Tick(Duree); const Terrain& Sol = NuagesLeSol(); APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0); if (!Sol.C.L || !Camera) return; ++Image;
	const D3 A = NuagesAncre(); const FAxes Axes(A); if (Long(A - Ancre) > 0.) { Ancre = A; Cap = FVector2D(); for (auto& P : Poses) P.second.Maille->SetRelativeTransform(Place(Axes, P.second.Centre)); }
	const bool bCharge = NuagesArrivee().Sol < 1.f; Souffle(Duree);
	// Ce qui est pret : pas plus de 2 ms par image, pour que le vol reste fluide, et 30 derriere l'ecran de chargement
	const double Fin = FPlatformTime::Seconds() + (bCharge ? .03 : .002); const int32 Assez = bCharge ? INT32_MAX : ENVOI; Envoi = 0;
	for (size_t I = 0; I < Chantiers.size() && Envoi < Assez && FPlatformTime::Seconds() < Fin;) if (Chantiers[I].Travail.IsReady()) { Pose(Chantiers[I].Cle, Chantiers[I].Travail.Get()); Poses[Chantiers[I].Cle].bVieux = Chantiers[I].bVieux; if (I + 1 < Chantiers.size()) Chantiers[I] = MoveTemp(Chantiers.back()); Chantiers.pop_back(); } else ++I;
	const D3 Oeil = Planete(Axes, Camera->GetCameraLocation()); std::vector<std::pair<double, Cle>> Voulus;
	if (Image > 2) Creuse(Oeil, bCharge);      // les deux premieres images, la camera n'est pas encore la ou l'on arrive
	if (bCharge && !Manque.empty()) { NuagesArrivee().Sol = .6f * float(Creuses) / float(Creuses + int32(Manque.size())); return; }      // le sol attend son relief
	int32 Manquants = 0; auto Demande = [&](Cle K, double D) { Manquants += D < 1e12; Voulus.push_back({ K.n * 1e9 + D, K }); };
	auto Pret = [&](Cle K) -> const FPose* { const auto P = Poses.find(K); if (P == Poses.end()) return nullptr; if (P->second.bVieux && P->second.Lu != Image) Demande(K, 1e12); P->second.Lu = Image; return &P->second; };      // refaits apres tout ce qui manque
	for (int32 F = 0; F < 6; ++F) { const Cle K{ F, 0, 0, 0 }; if (Pret(K)) Parcourt(K, Oeil, Finesse, Pret, [this](Cle M) { Poses[M].Vu = Image; }, Demande); else Demande(K, 0.); }
	if (bCharge) NuagesArrivee().Sol = Voulus.empty() && Chantiers.empty() ? 1.f : FMath::Min(.6f + float(Poses.size()) / 3500.f, .99f);      // environ 1400 morceaux pour voir jusqu'a l'horizon
	std::sort(Voulus.begin(), Voulus.end());      // les grands d'abord, puis les plus proches
	for (const auto& V : Voulus)
	{
		if (int32(Chantiers.size()) >= (bCharge || Manquants > 4 * PEU ? ENSEMBLE : PEU)) break;
		const Cle K = V.second; bool bDeja = false; for (const FChantier& C : Chantiers) bDeja |= C.Cle == K;
		if (bDeja) continue;
		FChantier C; C.Cle = K; C.Travail = Async(EAsyncExecution::ThreadPool, [K] { return Prepare(K); }); Chantiers.push_back(MoveTemp(C));
	}
	// On montre les nouveaux peu a peu, les grands d'abord, plus vite quand il en attend beaucoup ; un ancien reste tant qu'un nouveau qui le remplace attend son tour : pas de trou
	int64 Total = 0; for (const auto& P : Poses) if (P.second.Vu == Image && !P.second.bVisible) Total += P.second.Points;
	const int64 Place_ = std::max<int64>(Assez, Total / 16); std::vector<Cle> Attendent;
	for (auto& P : Poses) if (FPose& M = P.second; M.Vu == Image && !M.bVisible) { if (Envoi > 0 && Envoi + M.Points > Place_) { Attendent.push_back(P.first); continue; } Envoi += M.Points; M.bVisible = true; M.Maille->SetVisibility(true, true); }
	auto Couvre = [&Attendent](Cle K) { for (const Cle& A : Attendent) { const Cle &G = A.n < K.n ? A : K, &F = A.n < K.n ? K : A; const int32 D = F.n - G.n; if (F.f == G.f && F.i >> D == G.i && F.j >> D == G.j) return true; } return false; };
	for (auto P = Poses.begin(); P != Poses.end();)
	{
		FPose& M = P->second; if (M.bVisible && M.Vu != Image && !Couvre(P->first)) { M.bVisible = false; M.Maille->SetVisibility(false, true); }
		if (P->first.n > 0 && !M.bVisible && Image - M.Lu > GARDE) { if (M.Eau) M.Eau->Rend(); M.Maille->Rend(); P = Poses.erase(P); } else ++P;
	}
}

ANuagesJeuVisite::ANuagesJeuVisite() { DefaultPawnClass = ANuagesVisiteur::StaticClass(); }

ANuagesVisiteur::ANuagesVisiteur() { PrimaryActorTick.bCanEverTick = true; bAddDefaultMovementBindings = false; Ou = Unite(D3{ -.462, -.745, .482 }) * (R + 9e6); }

/** De la planete, l'est est a droite du nord : on tourne a droite en allant de Cap vers Croix(Cap, Haut). */
void ANuagesVisiteur::Regarde(double Tourne, double Leve)
{
	const D3 Haut = Unite(Ou); Cap = Cap - Haut * Dot(Cap, Haut); if (Long(Cap) < 1e-3) Cap = Croix(Haut, std::fabs(Haut.z) < .9 ? D3{ 0., 0., 1. } : D3{ 1., 0., 0. });
	Cap = Unite(Cap); Cap = Cap * std::cos(Tourne * DEGRES) + Croix(Cap, Haut) * std::sin(Tourne * DEGRES); Site = std::min(std::max(Site + Leve, -89.), 89.);
}

void ANuagesVisiteur::Place()
{
	const D3 Haut = Unite(Ou); if (Long(Haut - NuagesAncre()) * R > 20000. + .3 * Hauteur) NuagesAncre() = Haut;
	const FAxes A(NuagesAncre()); auto Axe = [&A](D3 D) { return FVector(Dot(D, A.Est), Dot(D, A.Sud), Dot(D, A.Haut)); };
	Onde = 0.; const Terrain& Sol = NuagesLeSol();      // une vague souleve le regard au lieu de passer par-dessus ; a la nage, il redescend avec elle
	if (const Point P = Sol.C.L && Hauteur < 30. ? Sol.Lis(Haut, .15f) : Point(); P.eau > P.h)
	{
		NuagesMer::float4 T[NuagesSol::Mer::TRAINS]; FMemory::Memcpy(T, NuagesLaMer().Train, sizeof(T)); const FVector M = Monde(A, Ou) / 100.; const double Oeil = Long(Ou) - R;
		Onde = std::max(P.eau + (P.eau > 1.5f ? 0.f : NuagesMer::Houle(T, float(M.X), float(M.Y), P.eau - P.h, 0.f, 0.f, 0.f).x) + .25 - Oeil, bPied && Pieds < P.eau - 1.45 ? P.h - Pieds : 0.);
	}
	SetActorLocation(Monde(A, Ou + Haut * Onde)); Vers = FRotationMatrix::MakeFromXZ(Axe(Cap * std::cos(Site * DEGRES) + Haut * std::sin(Site * DEGRES)), Axe(Haut)).Rotator();
}

void ANuagesVisiteur::Vole(double Duree, FVector Ordre, double Tourne, double Leve, double Fois)
{
	const Terrain& Sol = NuagesLeSol(); auto Plancher = [&](D3 N) { if (!Sol.C.L) return OEIL; D3 Ici = N; const Point P = Sol.Sous(Ici, .15f); return std::max(P.h, P.eau) + OEIL; };
	Regarde(Tourne, Leve); D3 Haut = Unite(Ou); const D3 Regard = Cap * std::cos(Site * DEGRES) + Haut * std::sin(Site * DEGRES), Droite = Croix(Cap, Haut);
	const D3 Voulu = (Regard * Ordre.X + Droite * Ordre.Y + Haut * Ordre.Z) * (std::max(Long(Ou) - R - Plancher(Haut), 3.) * Fois);      // en une seconde, on parcourt sa hauteur
	Elan = Elan + (Voulu - Elan) * (1. - std::exp(-6. * Duree)); Ou = Ou + Elan * Duree; Haut = Unite(Ou); const double Bas = Plancher(Haut);
	Ou = Haut * (R + std::min(std::max(Long(Ou) - R, Bas), 3e7)); Hauteur = Long(Ou) - R - Bas; Regarde(0., 0.); Place();
	if (Hauteur < .05 && Ordre.Z <= 0. && Duree > 0.) SePose();
}

void ANuagesVisiteur::SePose() { bPied = true; bAir = bDescend = false; Chute = 0.; Elan = D3(); Pieds = Long(Ou) - R - OEIL; }

void ANuagesVisiteur::Marche(double Duree, FVector Ordre, double Tourne, double Leve, bool bCourt)
{
	const Terrain& Sol = NuagesLeSol(); Regarde(Tourne, Leve); D3 Haut = Unite(Ou); D3 Vers_ = Cap * Ordre.X + Croix(Cap, Haut) * Ordre.Y; if (const double L = Long(Vers_); L > 1.) Vers_ = Vers_ * (1. / L);
	if (const Point P = Sol.C.L ? Sol.Lis(Haut, .5f) : Point(); P.eau - P.h > 1.5f)      // a la nage, le courant et la peau de l'eau poussee par le vent emportent ; pres du bord, le fond retient le courant
	{
		const NuagesSol::Mer& M = NuagesLaMer(); const FAxes A(Haut); const double F = Lisse(1.5f, 30.f, P.eau - P.h); Ou = Ou + (A.Est * (F * M.Courant[0] + .02 * M.Vent[0]) - A.Sud * (F * M.Courant[1] + .02 * M.Vent[1])) * Duree; Haut = Unite(Ou);
	}
	double Vitesse = bCourt ? COURSE : PAS;
	if (Sol.C.L && Long(Vers_) > 0.)
	{
		const D3 Demi = Unite(Vers_) * (.5 / R); D3 Derriere = Unite(Haut - Demi), Devant = Unite(Haut + Demi); const Point A = Sol.Sous(Derriere, .5f), B = Sol.Sous(Devant, .5f);
		Vitesse *= std::exp(.175 - 3.5 * std::fabs(double(B.h - A.h) + .05)) * Mele(1.f, .4f, Borne((B.eau - B.h) / 1.2f, 0.f, 1.f));      // Tobler 1993 : 5 km/h a plat, la moitie sur une pente de 20 %, presque rien a 45 degres. L'eau freine : regle a l'oeil
	}
	Elan = Elan + (Vers_ * Vitesse - Elan) * (1. - std::exp(-(bAir ? 1. : 8.) * Duree));
	// Trop haut pour l'enjamber : on essaie de le contourner, sinon on s'arrete
	double Bas = Sol.C.L ? Pied(Sol, Haut) : 0.; bool bPasse = false;
	for (const double Angle : { 0., 40., -40., 80., -80. })
	{
		const D3 Essai = Elan * std::cos(Angle * DEGRES) + Croix(Elan, Haut) * std::sin(Angle * DEGRES), N = Unite(Ou + Essai * (Duree * std::cos(Angle * DEGRES))); const double H = Sol.C.L ? Pied(Sol, N) : 0.;
		if (H > Pieds + MARCHE && H > Bas) continue;
		Haut = N; Bas = H; bPasse = true; break;
	}
	if (!bPasse) Elan = D3();
	if (!bAir && Ordre.Z > 0.) { bAir = true; Chute = SAUT; }
	if (bAir || Pieds > Bas + MARCHE) { bAir = true; Chute -= 9.81 * Duree; Pieds += Chute * Duree; if (Pieds <= Bas) { Pieds = Bas; Chute = 0.; bAir = false; } }
	else Pieds += (Bas - Pieds) * (1. - std::exp(-12. * Duree));      // le regard ne tressaute pas a chaque motte
	Ou = Haut * (R + Pieds + OEIL); Hauteur = Pieds - Bas; Regarde(0., 0.);
	Place();
}

/** A l'endroit d'une photo du Perdiguere, tourne comme elle. */
void ANuagesVisiteur::Va(const Vue& V)
{
	const Terrain& Sol = NuagesLeSol(); const D3 N = Sol.Perdi.Ou(V.x, V.y), Est = Unite(D3{ -N.y, N.x, 0. }), Nord = Croix(N, Est); Ou = N * (R + OEIL + Pied(Sol, N)); Cap = Nord * std::cos(V.cap * DEGRES) + Est * std::sin(V.cap * DEGRES); Site = V.site; SePose();
	if (V.haut > 0.f) { bPied = false; Ou = Ou + N * double(V.haut); Hauteur = V.haut; } Place();
}

void ANuagesVisiteur::BeginPlay()
{
	Super::BeginPlay(); if (!NuagesArrivee().bPied) return;
	const Terrain& Sol = NuagesLeSol(); const D3 N = NuagesAncre(); Ou = N * (R + OEIL + (Sol.C.L ? Pied(Sol, N) : 0.)); Cap = { 0., 0., 1. }; Site = 0.; SePose(); if (const int Vue = NuagesArrivee().Vue; Vue >= 0 && Sol.Perdi.N) Va(VUES[Vue]); bAttend = true; if (bPied) Marche(0., FVector(0., 0., 0.), 0., 0., false);
}

void ANuagesVisiteur::Tick(float Duree)
{
	Super::Tick(Duree); APlayerController* C = Cast<APlayerController>(GetController()); if (!C) return;
	if (!bPris) { bPris = true; C->SetInputMode(FInputModeGameOnly()); C->SetShowMouseCursor(false); if (bAttend) NuagesAttend(C, true); }
	if (C->WasInputKeyJustPressed(EKeys::Tab) || C->WasInputKeyJustPressed(EKeys::M) || C->WasInputKeyJustPressed(EKeys::Escape)) NuagesPause(C, true);
	if (bAttend)
	{
		NuagesSol::Arrivee& A = NuagesArrivee(); if (A.Sol < 1.f || (A.Nuages < 1.f && !C->WasInputKeyJustPressed(EKeys::SpaceBar))) return;
		bAttend = false; A.Nuages = 1.f; NuagesAttend(C, false);
	}
	const bool bPause = NuagesPause(C, false);
	if (const Vrai& V = NuagesLeSol().Perdi; V.N && !bPause && Long(Unite(Ou) - V.n) * R < 20000.)      // les chiffres du haut, avec ou sans Maj, et ceux d'un clavier francais
	{
		const FKey Chiffres[5][3] = { { EKeys::One, EKeys::NumPadOne, EKeys::Ampersand }, { EKeys::Two, EKeys::NumPadTwo, EKeys::E_AccentAigu }, { EKeys::Three, EKeys::NumPadThree, EKeys::Quote }, { EKeys::Four, EKeys::NumPadFour, EKeys::Apostrophe }, { EKeys::Five, EKeys::NumPadFive, FKey(TEXT("LeftParantheses")) } };
		for (int32 I = 0; I < 5; ++I) for (const FKey& K : Chiffres[I]) if (C->WasInputKeyJustPressed(K)) Va(VUES[I]);
	}
	 auto Appuie = [C, bPause](std::initializer_list<FKey> Touches) { if (bPause) return 0.; for (const FKey& T : Touches) if (C->IsInputKeyDown(T)) return 1.; return 0.; };
	float X = 0.f, Y = 0.f; C->GetInputMouseDelta(X, Y); if (bPause) X = Y = 0.f;
	const double Avant = Appuie({ EKeys::Z, EKeys::Up }) - Appuie({ EKeys::S, EKeys::Down }), Cote = Appuie({ EKeys::D, EKeys::Right }) - Appuie({ EKeys::Q, EKeys::Left }), Monte = Appuie({ EKeys::E }), Saute = Appuie({ EKeys::SpaceBar }); const bool bVite = Appuie({ EKeys::LeftShift, EKeys::RightShift }) > 0.;
	if (Monte > 0.) bPied = bDescend = false; else if (!bPied && !bPause && C->WasInputKeyJustPressed(EKeys::F)) bDescend = true;
	if (bPied) Marche(FMath::Min(Duree, .1f), FVector(Avant, Cote, Saute), X * 2.5, Y * 2.5, bVite);
	else Vole(FMath::Min(Duree, .1f), FVector(Avant, Cote, bDescend ? -1. : FMath::Max(Monte, Saute) - Appuie({ EKeys::A, EKeys::LeftControl })), X * 2.5, Y * 2.5, bVite ? 4. : 1.);
	++Images; Attente += Duree; if (Attente < .25f || !GEngine) return; const D3 N = Unite(Ou);
	GEngine->AddOnScreenDebugMessage(71, 1.f, FColor::White, FString::Printf(TEXT("%.0f FPS   lat %.2f   lon %.2f   altitude %.0f m   %s"), Images / Attente, std::asin(N.z) / DEGRES, std::atan2(N.y, N.x) / DEGRES, Long(Ou) - R, *(bPied ? FString(TEXT("à pied (E : s'envoler)")) : FString::Printf(TEXT("hauteur %.0f m (F : se poser)"), Hauteur)))); Images = 0; Attente = 0.f;
}

void ANuagesVisiteur::EndPlay(const EEndPlayReason::Type Raison) { if (bAttend) NuagesAttend(Cast<APlayerController>(GetController()), false); if (NuagesPause(nullptr, false)) NuagesPause(Cast<APlayerController>(GetController()), true); Super::EndPlay(Raison); }

void ANuagesVisiteur::CalcCamera(float Duree, FMinimalViewInfo& Sortie) { Super::CalcCamera(Duree, Sortie); Sortie.Location = GetActorLocation(); Sortie.Rotation = Vers; }
