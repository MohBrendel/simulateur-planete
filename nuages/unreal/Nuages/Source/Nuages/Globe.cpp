// Le globe : voler autour de la planete, et lire le temps qu'il fait au sol sous soi. 1 cm d'Unreal = 1 km, y retourne (voir globe.py).
#include "Nuages.h"

#include "Camera/CameraTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

FString NuagesDonnees();

namespace { constexpr double RAYON = 6371., PLANCHER = 30., DEGRES = UE_PI / 180.; }      // plancher : les nuages hauts sont a 10 km

bool FGlobeMeteo::Charge(const TArray<uint8>& Octets)
{
	V.SetNumUninitialized(Octets.Num() / 4); if (V.Num() < 16) return false;
	FMemory::Memcpy(V.GetData(), Octets.GetData(), int64(V.Num()) * 4);
	Images = int32(V[0]); Pas = V[1]; Vitesse = V[2]; Depart = V[3]; Jour0 = V[4]; Lignes = int32(V[14]); Cote = int32(V[15]);
	for (int32 I = 0; I < 3; ++I) Repere[I] = FVector(V[5 + 3 * I], V[6 + 3 * I], V[7 + 3 * I]);
	return Images > 0 && Pas > 0. && int64(V.Num()) == 16 + int64(Images) * 10 * (int64(Lignes) * Lignes + int64(Cote) * Cote);
}

FGlobeReleve FGlobeMeteo::Lis(const FVector& N, double Heure) const
{
	const double Lon = FMath::Atan2(N.Y, N.X), Lat = FMath::Asin(FMath::Clamp(N.Z, -1., 1.)), T = Heure / Pas; const int32 I0 = int32(T) % Images, I1 = (I0 + 1) % Images; const double Part = T - FMath::FloorToDouble(T);
	// Une grandeur C, entre quatre points de la carte (H lignes, 2H colonnes), puis entre deux images
	auto Entre = [&](int64 Debut, int32 H, double X, double Y, bool bTour, int32 C)
	{
		const int32 L = 2 * H; X = X * L - .5; Y = FMath::Clamp(Y * H - .5, 0., H - 1.); if (!bTour) X = FMath::Clamp(X, 0., L - 1.);
		const int32 Xa = FMath::FloorToInt32(X), Ya = FMath::Min(int32(Y), H - 2); const double Fx = X - Xa, Fy = Y - Ya;
		auto Point = [&](int32 I, int32 Dx, int32 Dy) { const int32 Xb = bTour ? (Xa + Dx + L) % L : FMath::Min(Xa + Dx, L - 1); return double(V[int32(Debut + (int64(I) * 5 + C) * H * L + int64(Ya + Dy) * L + Xb)]); };
		auto Image = [&](int32 I) { return (Point(I, 0, 0) * (1. - Fx) + Point(I, 1, 0) * Fx) * (1. - Fy) + (Point(I, 0, 1) * (1. - Fx) + Point(I, 1, 1) * Fx) * Fy; };
		return Image(I0) * (1. - Part) + Image(I1) * Part;
	};
	// La zone detaillee, avec le meme fondu que GlobeZoneUV dans Globe.ush
	const double Q[3] = { FVector::DotProduct(N, Repere[1]), FVector::DotProduct(N, Repere[2]), FVector::DotProduct(N, Repere[0]) }, H = FMath::Sqrt(Q[0] * Q[0] + Q[1] * Q[1]), K = FMath::Atan2(H, Q[2]) / FMath::Max(H, 1e-6) * RAYON;
	const double S = FMath::Clamp((1000. - H * K) / 350., 0., 1.), Zone = S * S * (3. - 2. * S); double G[5];
	for (int32 C = 0; C < 5; ++C)
	{
		G[C] = Zone < 1. ? Entre(16, Lignes, Lon / (2. * UE_PI) + .5, .5 - Lat / UE_PI, true, C) : 0.;
		if (Zone > 0.) G[C] = G[C] * (1. - Zone) + Zone * Entre(16 + int64(Images) * 10 * Lignes * Lignes, Cote, .5 + Q[0] * K / 2600., .5 - Q[1] * K / 2600., false, C);
	}
	const FVector Vent(G[1], G[2], G[3]), Est(-FMath::Sin(Lon), FMath::Cos(Lon), 0.), Nord = FVector::CrossProduct(N, Est); const double E = FVector::DotProduct(Vent, Est), No = FVector::DotProduct(Vent, Nord), Date = Jour0 + Heure / 24. + Lon / (2. * UE_PI);
	FGlobeReleve R; R.Temperature = G[0] - 273.15; R.Vent = FMath::Sqrt(E * E + No * No) * 3.6; R.Cap = FMath::Atan2(-E, -No) / DEGRES; R.Pression = G[4] / 100.; R.Jour = FMath::FloorToInt32(Date); R.Heure = (Date - R.Jour) * 24.; return R;      // Cap : d'ou vient le vent
}

TSharedRef<SWidget> NuagesCoin(TFunction<FString()> Texte)
{
	return SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FMargin(24.f)).Visibility(EVisibility::HitTestInvisible)
		[ SNew(STextBlock).Text_Lambda([Texte] { return FText::FromString(Texte()); }).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).Justification(ETextJustify::Right).ShadowOffset(FVector2D(1., 1.)).ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, .8f)) ];
}

const TCHAR* NuagesCap(double Degres)
{
	static const TCHAR* Caps[8] = { TEXT("nord"), TEXT("nord-est"), TEXT("est"), TEXT("sud-est"), TEXT("sud"), TEXT("sud-ouest"), TEXT("ouest"), TEXT("nord-ouest") }; return Caps[(FMath::RoundToInt32(Degres / 45.) + 8) % 8];
}

FString NuagesReleve(float Fps, const FGlobeReleve& R)
{
	const int32 Minutes = FMath::Min(int32(R.Heure * 60.), 1439);
	return FString::Printf(TEXT("%.0f FPS\n%02d h %02d\n%s\n%.0f °C\nVent %.0f km/h, %s\n%.0f hPa"), Fps, Minutes / 60, Minutes % 60, *NuagesDate(R.Jour), R.Temperature, R.Vent, NuagesCap(R.Cap), R.Pression);
}

ANuagesJeuGlobe::ANuagesJeuGlobe() { DefaultPawnClass = ANuagesGlobe::StaticClass(); }

ANuagesGlobe::ANuagesGlobe() { PrimaryActorTick.bCanEverTick = true; bAddDefaultMovementBindings = false; }

void ANuagesGlobe::BeginPlay()
{
	Super::BeginPlay();
	TArray<uint8> Octets; const FString Fichier = FPaths::Combine(NuagesDonnees(), TEXT("globe.bin"));
	bMeteo = FFileHelper::LoadFileToArray(Octets, *Fichier) && Meteo.Charge(Octets); Heure = bMeteo ? Meteo.Depart : 0.; if (!bMeteo) Texte = TEXT("Météo illisible : relance globe.py");
	for (TActorIterator<AStaticMeshActor> A(GetWorld()); A; ++A) if (A->ActorHasTag(TEXT("Globe"))) Vue = A->GetStaticMeshComponent()->CreateDynamicMaterialInstance(0);
	if (UGameViewportClient* Ecran = GetWorld()->GetGameViewport())
	{
		TWeakObjectPtr<ANuagesGlobe> Moi(this);
		const TSharedRef<SWidget> Coin = NuagesCoin([Moi] { return Moi.IsValid() ? Moi->Texte : FString(); });
		Panneau = Coin; Ecran->AddViewportWidgetContent(Coin, 5);
	}
}

void ANuagesGlobe::EndPlay(const EEndPlayReason::Type Raison)
{
	if (UGameViewportClient* Ecran = GetWorld()->GetGameViewport(); Ecran && Panneau) Ecran->RemoveViewportWidgetContent(Panneau.ToSharedRef());
	Panneau.Reset(); if (NuagesPause(nullptr, false)) NuagesPause(Cast<APlayerController>(GetController()), true); Super::EndPlay(Raison);
}

/** Le haut est toujours a l'oppose du centre de la planete : on en fait le tour sans jamais avoir la tete en bas. Avant, Cote, Monte : de -1 a 1. Tourne, Leve : degres. */
void ANuagesGlobe::Vole(float Duree, FVector Ordre, double Tourne, double Leve, double Fois)
{
	FVector P = GetActorLocation(), Haut = P.GetSafeNormal(); if (Haut.Size() < .5) { Haut = FVector(1., 0., 0.); P = Haut * RAYON; }
	auto Couche = [&] { Cap = Cap - Haut * FVector::DotProduct(Cap, Haut); if (Cap.Size() < 1e-3) Cap = FVector::CrossProduct(Haut, FMath::Abs(Haut.Z) < .9 ? FVector(0., 1., 0.) : FVector(1., 0., 0.)); Cap = Cap.GetSafeNormal(); };
	Couche(); Cap = Cap * FMath::Cos(Tourne * DEGRES) + FVector::CrossProduct(Haut, Cap) * FMath::Sin(Tourne * DEGRES); Site = FMath::Clamp(Site + Leve, -89., 89.);
	const FVector Regard = Cap * FMath::Cos(Site * DEGRES) + Haut * FMath::Sin(Site * DEGRES), Droite = FVector::CrossProduct(Haut, Cap);
	const FVector Voulu = (Regard * Ordre.X + Droite * Ordre.Y + Haut * Ordre.Z) * (FMath::Max(P.Size() - RAYON, PLANCHER) * Fois);      // en une seconde, on parcourt sa propre altitude
	Elan = Elan + (Voulu - Elan) * (1. - FMath::Exp(-6. * Duree)); P = P + Elan * Duree; P = P.GetSafeNormal() * FMath::Clamp(P.Size(), RAYON + PLANCHER, 100000.); SetActorLocation(P);
	Haut = P.GetSafeNormal(); Couche(); Vers = FRotationMatrix::MakeFromXZ(Cap * FMath::Cos(Site * DEGRES) + Haut * FMath::Sin(Site * DEGRES), Haut).Rotator();
}

void ANuagesGlobe::Tick(float Duree)
{
	Super::Tick(Duree);
	APlayerController* C = Cast<APlayerController>(GetController()); if (!C) return;
	if (!bPris) { bPris = true; C->SetInputMode(FInputModeGameOnly()); C->SetShowMouseCursor(false); }
	if (C->WasInputKeyJustPressed(EKeys::Tab) || C->WasInputKeyJustPressed(EKeys::M) || C->WasInputKeyJustPressed(EKeys::Escape)) NuagesPause(C, true);
	const bool bPause = NuagesPause(C, false); auto Appuie = [C, bPause](std::initializer_list<FKey> Touches) { if (bPause) return 0.; for (const FKey& T : Touches) if (C->IsInputKeyDown(T)) return 1.; return 0.; };
	float X = 0.f, Y = 0.f; C->GetInputMouseDelta(X, Y); if (bPause) X = Y = 0.f;
	Vole(FMath::Min(Duree, .1f), FVector(Appuie({ EKeys::Z, EKeys::Up }) - Appuie({ EKeys::S, EKeys::Down }), Appuie({ EKeys::D, EKeys::Right }) - Appuie({ EKeys::Q, EKeys::Left }), Appuie({ EKeys::E, EKeys::SpaceBar }) - Appuie({ EKeys::A, EKeys::LeftControl })), X * 2.5, Y * 2.5, Appuie({ EKeys::LeftShift, EKeys::RightShift }) > 0. ? 3. : 1.);
	++Images; Attente += Duree; if (!bMeteo) return;
	Heure = FMath::Fmod(Heure + Duree * Meteo.Vitesse, Meteo.Images * Meteo.Pas); if (Vue) Vue->SetScalarParameterValue(TEXT("Heure"), float(Heure));
	if (Attente < .25f) return;                                 // quatre fois par seconde : lisible
	const FVector P = GetActorLocation().GetSafeNormal(); Texte = NuagesReleve(Images / Attente, Meteo.Lis(FVector(P.X, -P.Y, P.Z), Heure)); Images = 0; Attente = 0.f;
}

void ANuagesGlobe::CalcCamera(float Duree, FMinimalViewInfo& Sortie) { Super::CalcCamera(Duree, Sortie); Sortie.Location = GetActorLocation(); Sortie.Rotation = Vers; }      // sans passer par le controleur, qui empeche de pencher la tete a plus de 90 degres du haut d'Unreal
