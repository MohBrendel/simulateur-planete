#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/PlatformProcess.h"
#include "Atlas.h"
#include <memory>
#include <vector>
#include "Nuages.generated.h"

namespace NuagesSon { class FMoteur; struct FTonnerres; }
struct FNuageClaque;

class APlayerController;
struct FMinimalViewInfo;
class FTextureResource;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USoundWaveProcedural;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;
class UTextureRenderTarget2D;
class UTextureRenderTargetVolume;
class SWidget;
struct FSlateBrush;
struct FNuageSimu;

/** Vol libre au clavier francais : ZQSD ou fleches, E ou Espace pour monter, A ou Ctrl pour descendre, Maj pour aller vite. */
UCLASS()
class NUAGES_API ANuagesJoueur : public ADefaultPawn
{
	GENERATED_BODY()

public:
	ANuagesJoueur();
	virtual void Tick(float Duree) override;
};

UCLASS()
class NUAGES_API ANuagesJeu : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANuagesJeu();
};

/** Le temps qu'il fait en un point : degres C, km/h, degres depuis le nord, hPa, heure solaire du lieu, jour de l'annee (1 : 1er janvier). */
struct FGlobeReleve { double Temperature = 0., Vent = 0., Cap = 0., Pression = 0., Heure = 0.; int32 Jour = 1; };

/** La meteo du globe, ecrite par globe.py : 16 nombres, puis temperature, vent x, y, z et pression sur la planete, puis sur la zone detaillee. */
struct FGlobeMeteo
{
	TArray<float> V; int32 Images = 0, Lignes = 0, Cote = 0;
	double Pas = 3., Vitesse = 0., Depart = 0., Jour0 = 0.;      // heures ; heures par seconde ; heure du film au lancement ; jour de l'annee a la longitude 0
	FVector Repere[3];                                  // zone : centre, est, nord
	bool Charge(const TArray<uint8>& Octets);
	FGlobeReleve Lis(const FVector& N, double Heure) const;
};

FString NuagesDate(int32 Jour);
/** Un cap, en degres depuis le nord, dit en toutes lettres. */
const TCHAR* NuagesCap(double Degres);

/** Le coin en haut a droite : images par seconde, heure, date, temperature, vent, pression. Texte : relu a chaque image. */
FString NuagesReleve(float Fps, const FGlobeReleve& R);
TSharedRef<SWidget> NuagesCoin(TFunction<FString()> Texte);

/** Vol autour du globe : memes touches que ANuagesJoueur, avec le haut a l'oppose du centre de la planete. */
UCLASS()
class NUAGES_API ANuagesGlobe : public ADefaultPawn
{
	GENERATED_BODY()

public:
	ANuagesGlobe();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float Duree) override;
	virtual void CalcCamera(float Duree, FMinimalViewInfo& Sortie) override;

private:
	void Vole(float Duree, FVector Ordre, double Tourne, double Leve, double Fois);

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Vue;
	TSharedPtr<SWidget> Panneau;
	FGlobeMeteo Meteo;
	FString Texte;
	FVector Cap = FVector(0., 0., 1.), Elan = FVector(0., 0., 0.);      // au depart : le nord en haut de l'ecran, et la planete en face
	FRotator Vers;
	double Site = -89., Heure = 0.;
	float Attente = 0.f;
	int32 Images = 0;
	bool bMeteo = false, bPris = false;
};

UCLASS()
class NUAGES_API ANuagesJeuGlobe : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANuagesJeuGlobe();
};

/** Un curseur du menu « Generer ma planete » : son nom pour ./planete, son nom a l'ecran, ce qui entoure sa valeur, ses bornes, son pas, et sa valeur sur la planete de depart. */
struct FNuageReglage { const TCHAR *Cle, *Nom, *Avant, *Apres; float Bas, Haut, Pas, Depart; FString Ecrit(float V) const; };

/** Une carte de ce menu : son fichier, son nom. */
struct FNuageCarteMonde { const TCHAR *Cle, *Nom; };

/** Passe a une autre partie du programme : « Generation » (l'accueil), « Visite » ou « Ciel ». */
NUAGES_API void NuagesOuvre(const UObject* Ici, const TCHAR* Carte);
/** Ouvre ou ferme le petit menu de la visite : reprendre, accueil, quitter. Rend vrai s'il est ouvert ; sans bascule, le dit seulement. */
NUAGES_API bool NuagesPause(APlayerController* C, bool bBascule);
/** Montre ou retire l'ecran de chargement de l'arrivee a pied. */
NUAGES_API void NuagesAttend(APlayerController* C, bool bOuvre);

/** Ou en est la visite : pas de planete, a preparer, en preparation, prete. */
enum class ENuageVisite : uint8 { Rien, APreparer, EnCours, Prete };

/** L'accueil du programme, et le menu « Generer ma planete » : il lance genere.py, et montre ses cartes a mesure, a plat ou sur le globe. */
UCLASS()
class NUAGES_API ANuagesGeneration : public APawn
{
	GENERATED_BODY()

public:
	ANuagesGeneration();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float Duree) override;

	static const TArray<FNuageReglage>& Reglages();
	static const TArray<FNuageCarteMonde>& Cartes();

	void Genere();
	void Annule();
	void Garde();      // la planete calculee devient celle de la visite
	void Prepare();    // ce qu'il faut pour la visiter : glaces, relief a 5 km, meteo fine
	void Perdiguere();                                           // a pied, dans le vrai relief des photos
	void Visiter(bool bPied);                                    // de l'espace, ou a pied au lieu choisi sur le globe
	void Part(const TCHAR* Ou) { Vers = Ou; Images = 0; }      // vers une autre partie, une fois « Chargement » affiche
	void Quitte();
	static void Coupe(EEndPlayReason::Type Raison);             // on quitte le programme : le calcul s'arrete. On change seulement de partie : il continue
	void Hasard() { Tirage = FMath::RandRange(1, 999); }
	void Terre() { for (int32 I = 0; I < Valeurs.Num(); ++I) Valeurs[I] = Reglages()[I].Depart; }
	void Montre(int32 I) { Carte = I; DateVue = -1; }
	void EnGlobe(bool bOui) { Regard.bGlobe = bOui; Regard.Cadre(); bRefaire = true; }
	bool Travaille() const { return Travail.IsValid(); }
	FString Demande() const;

	// Gardes d'une partie a l'autre : on peut aller voir les nuages pendant qu'une planete se calcule
	static TArray<float> Valeurs;
	static FString Etat;                                         // ce qui se calcule
	static float Progres;
	static int32 Tirage;
	static bool bNeuve;                                          // une planete finie, pas encore gardee

	ENuageVisite Visite = ENuageVisite::Rien; bool bPerdiguere = false;
	const TCHAR* Vers = nullptr;
	bool bAccueil = true;
	TArray<uint8> Existe;                                         // 1 : cette carte est calculee
	NuagesAtlas::FVue Regard;
	TSharedPtr<FSlateBrush> Brosse;
	TSharedPtr<SWidget> Image;                                   // pour savoir ou est la carte a l'ecran
	FString Lieu;                                                // ce qu'il y a sous la souris
	int32 Carte = 0;
	FString Choix;                                               // le lieu ou arriver a pied ; vide : aucun, ou la mer

private:
	void Lance(const FString& Quoi);
	void Surveille();
	void Dessine();

	UPROPERTY() TObjectPtr<UTexture2D> Toile;
	TSharedPtr<SWidget> Panneau;
	NuagesAtlas::FCarte Monde;
	enum class ETache : uint8 { Aucune, Calcule, Garde, Visite };
	static FProcHandle Travail;
	static ETache Tache;
	FString Dossier, Python, Programme;
	FVector2D Souris = FVector2D(0., 0.), Appui = FVector2D(-1e6, 0.);      // Appui : ou le bouton a ete enfonce
	double ChoixLat = 0., ChoixLon = 0.;
	int64 DateVue = -1;                                          // date du fichier montre
	float Attente = 1.f, Tourne = 0.f;
	int32 Images = 0;
	bool bRefaire = true, bPris = false;
};

UCLASS()
class NUAGES_API ANuagesJeuGeneration : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANuagesJeuGeneration();
};

TSharedRef<SWidget> NuagesMenuGeneration(ANuagesGeneration* Nuages);

/** Un eclair en cours. */
struct FNuageEclair
{
	FVector Lieu = FVector::ZeroVector, Bout = FVector::ZeroVector;      // deux extremites du canal dans le nuage
	double Debut = -100.;
	float Force = 1.f;      // 1 : 30 000 amperes, un coup ordinaire
	FLinearColor Couleur = FLinearColor::White, Froid = FLinearColor::White;      // canal brulant, puis canal qui refroidit
	int32 Genre = 0;                                    // NuagesFoudre::EGenre
	float Montee = 0.f, Tenue = 0.f, Rayon = 0.f, Epais = 0.f;      // voir FPhenomene dans Foudre.h
	bool bPropre = false;
	TArray<FVector2f> Coups;      // instant (s), puissance
};

/** La vue scientifique : ce qu'elle montre, et ou. Memes nombres que dans Science.usf. */
struct FNuageScience
{
	int32 Grandeur = 1, Vecteurs = 2, Couches = 1, Coupes = 8 | 1;      // Couches : 1 isobares, 2 bord du nuage. Coupes : 1 horizontale, 2 verticale, 4 en vue separee, 8 tout le volume au lieu des coupes
	float Altitude = 1000.f, Position = 0.f, Zoom = 1.f, Densite = .25f;      // Densite : part des lignes de vent tracees
	bool bNuage = true;                                 // garder le nuage derriere
	FVector2f Champ = FVector2f(1.f, 1.f);
	FIntPoint Ecran = FIntPoint(0, 0);
	FTextureResource* Vers = nullptr;
};

/** Ce qu'on pose dans le bac a sable. Longueurs en metres, angle en degres. */
struct FNuageObjet
{
	int32 Sorte = 0;                                    // 0 temperature (C), 1 humidite (%), 2 pression (hPa), 3 relief (m), 4 eau
	float Force = 1.f, A = 2000.f, B = 2000.f, Haut = 1000.f, X = 0.f, Y = 0.f, Angle = 0.f;      // A, B : demi-axes ; Haut : epaisseur d'air concernee
};

/** Ce que la camera voit et ce qui l'eclaire, envoye a Vue.usf a chaque image. Longueurs en metres. */
struct FNuageRegard
{
	FVector3f Oeil = FVector3f::ZeroVector, Avant = FVector3f::ZeroVector, Droite = FVector3f::ZeroVector, Haut = FVector3f::ZeroVector, Derive = FVector3f::ZeroVector, Soleil = FVector3f::ZeroVector, CoulSoleil = FVector3f::ZeroVector, CoulHaut = FVector3f::ZeroVector, CoulCiel = FVector3f::ZeroVector, EclairLieu = FVector3f::ZeroVector, EclairBout = FVector3f::ZeroVector, EclairCouleur = FVector3f::ZeroVector;
	FVector3f Glisse = FVector3f::ZeroVector;           // chemin de l'horizon lointain dans le repere du domaine detaille, qui suit son orage (m)
	FVector2f Champ = FVector2f(1.f, 1.f);
	FIntPoint Ecran = FIntPoint(0, 0);
	float Bourgeons = 1.f, Temps = 0.f, Jour = 0.f;      // Jour : sinus de la hauteur du soleil
	FVector4f Aspect = FVector4f(1.f, .15f, 0.f, 0.f);      // relief, opacite, flou, vapeur
	FVector4f Sol = FVector4f(2350.f, 0.f, 0.f, 0.f);      // altitude ou la neige tient (m), automne, hiver, mouille : voir Sol.ush
	float Ecart = 0.f, Duree = 0.f;                     // degres que la saison ajoute a l'air ; duree de l'image (s)
	// Les gouttes autour de la camera, voir Pluie.usf
	FVector2f Vent = FVector2f(0.f, 0.f), Chemin = FVector2f(0.f, 0.f);
	FVector3f OeilPres = FVector3f::ZeroVector, Bouge = FVector3f::ZeroVector;
	FVector3f Ici = FVector3f::ZeroVector;              // pluie, grele et neige qui tombent ici, mm/h
	float Phase = 0.f, Froid = 15.f;
	bool bNuage = true;                                 // dessiner le nuage et son ombre
	bool bSuit = false;                                 // le repere suit l'oeil, et Derive est le chemin qu'il a fait (la visite)
	bool bMarques = false;                              // montrer au sol ce qu'on a pose
	FTextureResource* Vers = nullptr;
	FTextureResource* VersLoin = nullptr;
	FTextureResource* VersReflet = nullptr;
	bool bEau = false;                                  // la mer, un lac ou des flaques : il faut le reflet des nuages
	FNuageScience Science;
};

/** Un reglage de l'atelier, decrit par unreal/atelier.py. */
struct FNuageCurseur
{
	FString Cle, Groupe, Nom, Unite;
	float Min = 0.f, Max = 1.f;
	int32 Decimales = 0;
};

/** Une ligne du menu, preparee par unreal/exporte.py. */
struct FNuageChoix
{
	FString Cle, Groupe, Titre, Phrase;
};

/** Le ciel vivant : calcule les nuages sur la carte graphique, les dessine, et regle soleil, lune et etoiles. */
UCLASS()
class NUAGES_API ANuages : public AActor
{
	GENERATED_BODY()

public:
	ANuages();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float Duree) override;

	/** Change de scene : une cle de unreal/catalogue.py. Regle aussi le soleil, la camera et la vitesse du temps. */
	void ChangeScene(const FString& Cle);

	/** Part de la resolution de l'ecran calculee, de .3 a 1 ; Unreal reconstruit le reste. */
	void RegleNettete(float Part);
	void Quitte();

	/** Ouvre ou ferme le menu. */
	void OuvreMenu();

	/** Montre ou cache la vue scientifique (touche V). Science : ses reglages. */
	void OuvreScience();
	bool VoitScience() const { return PanneauScience.IsValid(); }
	FString MesureIci() const;

	/** L'atelier : on change l'air de la scene ouverte, et atelier.py calcule la scene qui en nait. */
	TArray<FNuageCurseur> Curseurs;
	TMap<FString, TMap<FString, float>> Origines;      // par scene, ses reglages d'origine
	TMap<FString, float> Atelier;                       // ceux du panneau
	FString NomScene, Etat;
	float Progres = 0.f;                                // 0 a 1 ; -1 : echec, dit par Etat
	void Genere();
	void Annule();
	void RemetAtelier() { const TMap<FString, float>* O = Origines.Find(Depart); Atelier = O ? *O : TMap<FString, float>(); }
	/** Le bac a sable : on y pose de la chaleur, de l'humidite, des pressions, des montagnes et des lacs. Outil : celui du prochain clic, -1 aucun. */
	bool bTerre = false, bBacChange = false;
	TArray<FNuageObjet> Bac;
	int32 Outil = -1, Choisi = -1;
	float VentForce = 3.f, VentCap = 0.f;
	bool Modele(const APlayerController* C);
	TArray<FNuageObjet> Enleves;                        // ce qu'on vient d'enlever, pour pouvoir le remettre
	void Supprime();
	void Vide();
	void Remet();
	float Terrain(float X, float Y, float& Eau) const;

	/** Heure, date et lieu : le soleil et la lune en decoulent, et la saison change l'air et le sol. */
	bool bJournee = false;
	float Heure = 14.f, JourAnnee = 196.f, Latitude = 45.f, DureeJour = 10.f, DureeSaison = 0.f;      // DureeJour : minutes reelles, a partir de 60 l'heure du nuage ; DureeSaison : jours, 0 la date ne bouge pas

	float Allure = 0.f;                                 // secondes de meteo par seconde en ce moment : moins que Vitesse si la carte ne suit pas, negative si l'on revient en arriere
	bool bRecule = false;                               // touche R
	int32 EclairVoulu = -1;                                 // eclair a declencher, NuagesFoudre::EGenre

	/** Points de vue et lumieres tout prets, memes noms que le menu. */
	void Va(int32 Ou);
	void Lumiere(int32 Laquelle);
	int32 Onglet = 0;                                   // du menu, a droite ; -1 : ferme
	float Saison() const { return Regard.Ecart; }

	bool Travaille() const { return Travail.IsValid(); }
	FNuageScience Science;
	FVector4f Bornes = FVector4f(0.f, 0.f, 0.f, 0.f);      // valeurs extremes montrees, etendue de la pression, vent le plus fort
	float Plancher = 0.f, Plafond = 1000.f, Demi = 1000.f;      // du domaine calcule, en metres

	/** Scene de depart : une cle de unreal/catalogue.py, comme orage, cirrus ou cyclone. */
	UPROPERTY(EditAnywhere, Category = "Nuages")
	FString Depart = TEXT("orage");

	/** Reglages du menu, donnes par la scene. Vitesse : secondes de meteo par seconde reelle. Soleil en degres : hauteur, direction. */
	float Vitesse = 20.f, HautSoleil = 30.f, CapSoleil = 120.f, Nettete = .75f;

	TArray<FNuageChoix> Choix;

	/** Vitesse de deplacement du joueur, en m/s, donnee par la scene. Maj la multiplie par 6. */
	float VitesseVol = 120.f;

	/** Le vent calcule emporte la camera et la secoue. */
	UPROPERTY(EditAnywhere, Category = "Nuages")
	bool bEmporte = false;

	/** Volume du vent, de la pluie, de la grele et du tonnerre. 0 = muet. */
	UPROPERTY(EditAnywhere, Category = "Nuages", meta = (ClampMin = "0", ClampMax = "2"))
	float Son = 1.f;

	/** Part du vent et du tonnerre dans ce qu'on entend, de 0 a 2. */
	UPROPERTY(EditAnywhere, Category = "Nuages", meta = (ClampMin = "0", ClampMax = "2"))
	float SonVent = 1.f;

	UPROPERTY(EditAnywhere, Category = "Nuages", meta = (ClampMin = "0", ClampMax = "2"))
	float SonTonnerre = 1.f;

	/** Nombre d'eclairs, par rapport a ce que donne la simulation. 0 = aucun. */
	UPROPERTY(EditAnywhere, Category = "Nuages", meta = (ClampMin = "0"))
	float Eclairs = 1.f;

	/** Taille des bourgeons du nuage, par rapport a celle de la scene. */
	UPROPERTY(EditAnywhere, Category = "Nuages", meta = (ClampMin = "0.2", ClampMax = "4"))
	float Bourgeons = 1.f;

	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UTextureRenderTargetVolume> Image;

	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UTextureRenderTargetVolume> Glisse;

	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UTextureRenderTargetVolume> Bruit;

	/** Les nuages vus par la camera, et leur distance. */
	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UTextureRenderTarget2D> Nue;

	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UTextureRenderTarget2D> NueLoin;

	/** Les nuages dans le miroir de l'eau, quatre fois plus petite. */
	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UTextureRenderTarget2D> Reflet;

	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UMaterialInterface> Matiere;

	/** Ombre des nuages au sol. */
	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UMaterialInterface> MatiereOmbre;

	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UMaterialInterface> MatiereEclair;

	/** Formes simples d'Unreal, citees ici pour qu'elles suivent dans le jeu compile. */
	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UStaticMesh> Cube;

	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UStaticMesh> Cylindre;

	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UStaticMesh> Sphere;

	/** Etoiles, Voie lactee et lune. */
	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UMaterialInterface> MatiereNuit;

	UPROPERTY(VisibleAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UStaticMeshComponent> Voute;

	/** Le sol jusqu'a 2000 km : des carreaux de 100 km poses sur une Terre ronde, sous la camera. */
	UPROPERTY(VisibleAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UInstancedStaticMeshComponent> Plaine;

	/** Boite dans laquelle les nuages sont dessines. */
	UPROPERTY(VisibleAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UStaticMeshComponent> Boite;

	UPROPERTY(VisibleAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UInstancedStaticMeshComponent> Canal[3];      // le tronc, les grosses branches, les petites

	UPROPERTY(VisibleAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UPointLightComponent> Lueur;

protected:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Vue;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VueEclair[3];

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VueOmbre;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VueNuit;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VueSol;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> ToileScience;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Voix;

	UPROPERTY(Transient)
	TObjectPtr<USoundWaveProcedural> Onde;

	void Arrete();
	void Installe();
	void Tourne(float Duree, double Meteo);
	void Goutte(float Duree, const FVector& Oeil, const FVector4f& Sonde, const FVector3f& Tombe, const FVector3f& Cap);
	FVector Emporte(float Duree, double Pas, const FVector& Air, const FVector& Sol, APawn* Joueur);
	FString FichierBac() const;
	FString BacAvant;                                   // le bac a sable d'ou part la scene que l'atelier calcule
	float EcartBac = 0.f, Mouille = 0.f, SolBlanc = 0.f;      // sol mouille, sol couvert de neige ou de grelons
	FVector OeilAvant = FVector::ZeroVector;
	FVector2D Chemin = FVector2D::ZeroVector;
	void LitScenes();
	void Surveille();
	void LitBac();
	void EnvoieBac();
	bool bTientObjet = false;
	FVector2f Prise = FVector2f(0.f, 0.f);
	double DernierBac = -1.;
	FVector SoleilBac = FVector::ZeroVector;
	FString Python, Programme;
	FProcHandle Travail;
	double DernierRegard = -1.;
	FVector Eclaire(const FVector& Oeil);
	FVector Astre = FVector::ZeroVector;                // ou est le soleil, si la planete le dit ; sinon HautSoleil et CapSoleil
	void Vise();
	void Foudre(bool bVite);
	void Frappe(const FVector& Oeil, FVector2D Foyer, int32 Genre = -1);
	int32 Suite = -1;                                   // ce qu'un gros eclair positif declenche au-dessus de l'orage
	FVector3f Coeur = FVector3f::ZeroVector;
	FVector2f Etage = FVector2f(0.f, 0.f);
	int32 Poses[3] = {};                                // bouts de canal deja montres
	TSharedPtr<FNuageClaque, ESPMode::ThreadSafe> Claque;
	void AllumeSon();
	void Ecoute(const FVector& Oeil, const FVector4f& Sonde, const FVector3f& Tombe, const float* Autour, const FVector3f& Cap);

	TSharedPtr<FNuageSimu, ESPMode::ThreadSafe> Simu;
	double Horloge = 0., ChargeVue = 0.;
	FVector Elan = FVector::ZeroVector, VentSenti = FVector::ZeroVector, Porte = FVector::ZeroVector, PorteVu = FVector::ZeroVector;      // camera emportee : sa vitesse et le vent qu'elle sent (m/s) ; chemin fait ainsi a cette image, et celui deja vu (m)
	FRotator Secousse = FRotator::ZeroRotator; float Bouffee = 0.f;
	FVector Trajet = FVector::ZeroVector;      // chemin de l'observateur pose au sol, dans le repere qui suit l'orage (m)
	float Reserve = 0.f;
	FNuageEclair Eclair, Prochain;      // Prochain : celui que Prepare calcule
	TFuture<TSharedPtr<FNuageClaque, ESPMode::ThreadSafe>> Prepare;
	std::shared_ptr<NuagesSon::FMoteur> Moteur;
	std::shared_ptr<const NuagesSon::FTonnerres> Tonnerres;
	TSharedPtr<SWidget> Menu, PanneauScience;
	FVector3f Releve = FVector3f::ZeroVector;
	float VentIci = 0.f;
	FNuageRegard Regard;
	bool bAccueil = false;    // le menu a deja ete montre
	bool bPlace = false;      // le joueur doit etre pose devant la scene
};

/** La visite de la planete : les nuages y naissent de l'air qu'elle a la ou l'on est, voir Visite.cpp. */
UCLASS()
class NUAGES_API ANuagesVisite : public ANuages
{
	GENERATED_BODY()

public:
	ANuagesVisite();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float Duree) override;

	/** Les nuages de la meteo de la planete, vus de haut et jusqu'a l'horizon. */
	UPROPERTY(EditAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UMaterialInterface> MatiereFilm;

	UPROPERTY(VisibleAnywhere, Category = "Nuages|Rendu")
	TObjectPtr<UStaticMeshComponent> Film;

private:
	struct FVol;                                        // ou l'on est, et l'air qu'il y fait
	TSharedPtr<FVol> Vol;
	void Meteo(float Duree);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VueFilm;

	TSharedPtr<SWidget> Panneau;
	FString Texte;
};

/** Le panneau du menu, dans Menu.cpp. */
TSharedRef<SWidget> NuagesMenu(ANuages* Nuages);

/** L'image des coupes et sa legende, dans Menu.cpp ; et la couleur d'une valeur, de 0 a 1. */
FLinearColor NuagesTeinteVent(float X);
FVector NuagesPousse(FVector Va, const FVector& Air, const FVector& Sol, bool bPose, double Pas);
TSharedRef<SWidget> NuagesScience(ANuages* Nuages, UTextureRenderTarget2D* Toile);
FLinearColor NuagesTeinte(float X);
