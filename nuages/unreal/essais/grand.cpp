// grand sol.bin sortie : le relief creuse a 33 m, par carres de 39 km, de douze montagnes de la planete. massifs.py --grand s'en sert.
#include <cstdio>
#include "Remplit.h"
using namespace NuagesSol;
int main(int c, char** v)
{
	static const double OU[12][2] = { { 27, -114 }, { 35, -112.75 }, { 14, 61 }, { 40, -113 }, { 30.25, -4 }, { 43.5, -17 }, { 3.75, -27 }, { -25.5, -149 }, { 34.5, -119.75 }, { 48.25, 11 }, { -34.25, 53.5 }, { -28.75, -140 } }; constexpr int N = 1200;
	static Carte C; FILE* o = c > 2 && C.Charge(v[1]) ? std::fopen(v[2], "wb") : nullptr; if (!o) { std::fprintf(stderr, "usage : grand sol.bin sortie\n"); return 1; }
	for (const auto& q : OU)
	{
		const double a = q[0] * Pi / 180., b = q[1] * Pi / 180.; const D3 n{ std::cos(a) * std::cos(b), std::cos(a) * std::sin(b), std::sin(a) }; Terrain S; S.C = C; Remplit(S, n, 29000.);
		for (int f = 0; f < 6; ++f)
		{
			const Face& F = LaFace(f); const double z = Dot(n, F.n); if (z < .5) continue; const double x = std::atan(Dot(n, F.u) / z), y = std::atan(Dot(n, F.v) / z); if (std::max(std::fabs(x), std::fabs(y)) > Pi / 4.) continue; std::vector<float> h(N * N);
			#pragma omp parallel for
			for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) { const double X = x * R + (i - N / 2) * Carreau::PAS, Y = y * R + (j - N / 2) * Carreau::PAS; Lieu l; float gx, gy; float& p = h[size_t(j) * N + i]; if (S.Creuse(f, X, Y, l, 30.f, p, gx, gy, false) <= 0.f) p = C.Lis(Direction(f, X / R, Y / R)).h; }
			std::fwrite(h.data(), 4, h.size(), o); break;
		}
		std::printf("%.2f %.2f\n", q[0], q[1]); std::fflush(stdout);
	}
	std::fclose(o);
}
