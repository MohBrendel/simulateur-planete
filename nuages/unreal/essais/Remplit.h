#pragma once
#include "../Nuages/Source/Nuages/Erosion.h"

namespace NuagesSol
{
/** Tout de suite, pour un outil ou un essai : le relief a moins de rayon metres de n, puis, jusqu'a pres metres, a 4 m. */
inline void Remplit(const Terrain& S, D3 n, double rayon, double pres = 0.)
{
	for (int e = 0; e < (pres > 0. ? 3 : 2); ++e)
	{
		const std::vector<Ici> M = e == 0 ? ManquentLoin(S, n, rayon + 46000.) : e == 1 ? Manquent(S, n, rayon) : ManquentPres(S, n, pres); std::vector<std::shared_ptr<const Carreau>> r(M.size());
		#pragma omp parallel for schedule(dynamic)
		for (int k = 0; k < int(M.size()); ++k) r[k] = Calcule(S, M[k]);
		for (size_t k = 0; k < M.size(); ++k) S.Etage(e).Pose(M[k].f, M[k].i, M[k].j, r[k]);
	}
}
}
