// Le sol de la planete, charge une seule fois pour tout le jeu, et l'ancrage que partagent le vol, le sol et les nuages.
#include "Sol.h"

#include "CoreMinimal.h"
#include "Misc/Paths.h"

FString NuagesDonnees();

/** Vide (C.L nul) si sol.bin manque. Ensuite, lisible depuis n'importe quel fil d'execution. */
NUAGES_API const NuagesSol::Terrain& NuagesLeSol()
{
	static const NuagesSol::Terrain Sol = [] { NuagesSol::Terrain T; T.Charge(TCHAR_TO_UTF8(*FPaths::Combine(NuagesDonnees(), TEXT("sol.bin")))); return T; }();
	return Sol;
}

/** Direction, depuis le centre de la planete, du point au niveau de la mer qui sert d'origine au monde : X est, Y sud, Z haut, 1 unite = 1 cm. Celui qui vole la change, avant que le sol soit place. */
NUAGES_API NuagesSol::D3& NuagesAncre() { static NuagesSol::D3 N{ 1., 0., 0. }; return N; }
