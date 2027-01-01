// Le sol de la planete, charge une seule fois par visite, et l'ancrage que partagent le vol, le sol et les nuages.
#include "Mer.h"

#include "CoreMinimal.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"

FString NuagesDonnees();

struct FNuagesGardeSol { FCriticalSection Clef; TUniquePtr<NuagesSol::Terrain> Terrain; };
static FNuagesGardeSol& NuagesGardeSol() { static FNuagesGardeSol G; return G; }

/** Vide (C.L nul) si sol.bin manque. Ensuite, lisible depuis n'importe quel fil d'execution. */
NUAGES_API const NuagesSol::Terrain& NuagesLeSol()
{
	FNuagesGardeSol& G = NuagesGardeSol(); FScopeLock Verrou(&G.Clef);
	if (!G.Terrain) { G.Terrain = MakeUnique<NuagesSol::Terrain>(); G.Terrain->Charge(TCHAR_TO_UTF8(*FPaths::Combine(NuagesDonnees(), TEXT("sol.bin")))); }
	return *G.Terrain;
}

/** A l'accueil : la prochaine visite relira sol.bin, qui a pu changer de planete. Plus aucun calcul de la visite ne tourne alors. */
void NuagesOublieSol() { FNuagesGardeSol& G = NuagesGardeSol(); FScopeLock Verrou(&G.Clef); G.Terrain.Reset(); }

/** Direction, depuis le centre de la planete, du point au niveau de la mer qui sert d'origine au monde : X est, Y sud, Z haut, 1 unite = 1 cm. Celui qui vole la change, avant que le sol soit place. */
NUAGES_API NuagesSol::D3& NuagesAncre() { static NuagesSol::D3 N{ 1., 0., 0. }; return N; }

NUAGES_API NuagesSol::Arrivee& NuagesArrivee() { static NuagesSol::Arrivee A; return A; }

/** Les vagues et le courant la ou est la camera : la visite (Visite.cpp) les fait avancer, le sol et le nageur les lisent. */
NUAGES_API NuagesSol::Mer& NuagesLaMer() { static NuagesSol::Mer M; return M; }
