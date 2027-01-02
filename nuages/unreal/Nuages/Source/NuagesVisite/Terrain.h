#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/GameModeBase.h"
#include "ProceduralMeshComponent.h"
#include "../Nuages/Erosion.h"
#include "../Nuages/Mer.h"
#include <map>
#include <vector>
#include "Terrain.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FMinimalViewInfo;

/** Un morceau de sol calcule en arriere-plan, en centimetres, pret pour Unreal. */
struct FTerrainMorceau
{
	TArray<FVector3f> P, N, Pe, Ne; TArray<FVector2f> U[4], Ue, Ve; TArray<FColor> C; TArray<uint32> T, Te;
	NuagesSol::D3 Centre; float Bas = 0.f, Hautm = 0.f;
};

/** Le dessin d'un morceau. ProceduralMeshComponent garde 152 octets par point tant qu'il existe, soit plus de 2 Go pour un paysage : on ne lui prete les points que le temps de les envoyer a la carte graphique, et on n'en garde que 60. */
UCLASS()
class UNuagesMorceau : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	void Prend(TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe> M, bool bMer);
	void Rend() { Morceau.Reset(); DestroyComponent(); }      // tout de suite : le ramasse-miettes d'Unreal ne passe que toutes les minutes

private:
	TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe> Morceau;
	bool bEau = false;
};

/** Le sol de toute la planete : des carres fins pres de la camera, larges au loin, calcules en arriere-plan (Sol.h) et poses autour de l'ancrage. */
UCLASS()
class NUAGESVISITE_API ANuagesTerrain : public AActor
{
	GENERATED_BODY()

public:
	ANuagesTerrain();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float Duree) override;

	UPROPERTY(EditAnywhere, Category = "Terrain") TObjectPtr<UMaterialInterface> MatiereSol;
	UPROPERTY(EditAnywhere, Category = "Terrain") TObjectPtr<UMaterialInterface> MatiereEau;
	/** Un carre est coupe en quatre quand on en est plus pres que ce nombre de fois son cote. Plus haut : plus fin et plus lourd. */
	UPROPERTY(EditAnywhere, Category = "Terrain") float Finesse = 2.f;

private:
	struct FPose { UNuagesMorceau *Maille = nullptr, *Eau = nullptr; NuagesSol::D3 Centre; float Bas = 0.f, Hautm = 0.f; int64 Lu = 0, Vu = 0; int32 Points = 0; bool bVisible = false, bVieux = false; };      // bVieux : le relief fin est arrive depuis
	struct FChantier { NuagesSol::Cle Cle; TFuture<TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe>> Travail; bool bVieux = false; };
	struct FTaille { NuagesSol::Ici Ou; TFuture<std::shared_ptr<const NuagesSol::Carreau>> Travail; };
	void Pose(NuagesSol::Cle Cle, TSharedPtr<FTerrainMorceau, ESPMode::ThreadSafe> S);
	void Souffle(float Duree);
	void Creuse(NuagesSol::D3 Oeil, bool bCharge);

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Mer;

	std::map<NuagesSol::Cle, FPose> Poses;
	std::vector<FChantier> Chantiers;
	std::vector<FTaille> Tailles;      // les carreaux de relief fin que l'on creuse (Erosion.h)
	std::atomic<bool> bAssez{ false };
	std::vector<NuagesSol::Ici> Manque;
	double ProchainTour = 0.;
	int32 Creuses = 0;
	NuagesSol::D3 Ancre;
	FVector2D Cap;            // ou va le vent, est et sud
	float Temps = 0.f;
	int64 Image = 0;
	int32 Envoi = 0;          // points envoyes a la carte graphique pendant cette image
};

/** Visite : meme clavier que le reste. On vole a la vitesse de sa hauteur ; une fois pose, on marche et on court. */
UCLASS()
class NUAGESVISITE_API ANuagesVisiteur : public ADefaultPawn
{
	GENERATED_BODY()

public:
	ANuagesVisiteur();
	virtual void Tick(float Duree) override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void CalcCamera(float Duree, FMinimalViewInfo& Sortie) override;
	virtual void BeginPlay() override;
	/** Avant, Cote, Monte : de -1 a 1. Tourne, Leve : degres. */
	void Vole(double Duree, FVector Ordre, double Tourne, double Leve, double Fois);
	void Marche(double Duree, FVector Ordre, double Tourne, double Leve, bool bCourt);
	void SePose();      // du vol a la marche, la ou l'on est

	NuagesSol::D3 Ou, Cap = { 0., 0., 1. }, Elan;      // depuis le centre de la planete, metres
	double Site = -80., Hauteur = 0.;                 // Hauteur : au-dessus du sol ou de l'eau
	double Onde = 0.;                                 // ce que la houle souleve le regard (m)
	double Pieds = 0., Chute = 0.;                    // altitude des pieds (m), et vitesse vers le haut quand on ne touche plus le sol (m/s)
	bool bPied = false, bAir = false, bDescend = false, bAttend = false;      // bDescend : se poser tout seul ; bAttend : l'ecran de chargement est la
	FRotator Vers;

private:
	void Va(const NuagesSol::Vue& V);
	void Regarde(double Tourne, double Leve);
	void Place();

	float Attente = 0.f;
	int32 Images = 0;
	bool bPris = false;
};

UCLASS()
class NUAGESVISITE_API ANuagesJeuVisite : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANuagesJeuVisite();
};
