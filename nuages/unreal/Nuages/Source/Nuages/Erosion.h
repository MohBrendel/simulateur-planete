// Le relief fin autour de celui qui visite : des carreaux de 19,5 km, a 33 m, creuses par l'eau et la glace a partir de la carte a 5 km. Sol.h les lit, et ajoute ce qui est plus petit.
// Un carreau ne depend que de sa place : on le retrouve pareil en y revenant, et deux voisins se fondent sur 4 km.
#pragma once
#include "Sol.h"

namespace NuagesSol
{
/** Une grille carree de points, et le chemin que l'eau y prend. */
struct Bassin
{
	int n; float pas; std::vector<float> h, plein, q; std::vector<int32_t> vers, ordre; std::vector<uint8_t> vu; std::vector<std::pair<float, int32_t>> tas;
	Bassin(int N, float Pas) : n(N), pas(Pas), h(size_t(N) * N), plein(h.size()), q(h.size()), vers(h.size()), vu(h.size()) { ordre.reserve(h.size()); }

	/** L'eau monte jusqu'au col le plus bas (inondation par priorite, Barnes 2014), puis suit la plus forte pente. Puits : la mer et les lacs. Les bords sont ouverts. */
	void Coule(const std::vector<float>& z, const std::vector<uint8_t>& puits, uint32_t tour)
	{
		static const float LONG[8] = { 1.f, 1.4142136f, 1.f, 1.4142136f, 1.f, 1.4142136f, 1.f, 1.4142136f }; const int D[8] = { 1, n + 1, n, n - 1, -1, -n - 1, -n, 1 - n }, N = n * n;
		const auto Plus = [](const std::pair<float, int32_t>& a, const std::pair<float, int32_t>& b) { return a.first > b.first; }; auto Bord = [this](int i) { const int x = i % n, y = i / n; return x == 0 || y == 0 || x == n - 1 || y == n - 1; };
		auto Ouvre = [&](int i, int j, float e) { if (vu[j]) return; vu[j] = 1; vers[j] = i; plein[j] = std::max(z[j], e + 1e-3f); tas.push_back({ plein[j], j }); std::push_heap(tas.begin(), tas.end(), Plus); };
		std::fill(vu.begin(), vu.end(), uint8_t(0)); ordre.clear(); tas.clear(); for (int i = 0; i < N; ++i) if (Bord(i) || puits[i]) { vu[i] = 1; plein[i] = z[i]; vers[i] = i; }
		for (int y = 1; y < n - 1; ++y) for (int x = 1; x < n - 1; ++x) { const int i = y * n + x; if (vu[i]) continue; int r = -1; for (int d : D) if (vers[i + d] == i + d && vu[i + d] == 1 && (r < 0 || z[i + d] < z[r])) r = i + d; if (r >= 0) { vu[i] = 2; vers[i] = r; plein[i] = std::max(z[i], z[r] + 1e-3f); tas.push_back({ plein[i], i }); } }
		std::make_heap(tas.begin(), tas.end(), Plus); while (!tas.empty()) { std::pop_heap(tas.begin(), tas.end(), Plus); const auto [e, i] = tas.back(); tas.pop_back(); ordre.push_back(i); for (int d : D) Ouvre(i, i + d, e); }
		for (int i : ordre) { float b = 0.f; int r = vers[i]; for (int k = 0; k < 8; ++k) { const int j = i + D[k]; const float s = (plein[i] - plein[j]) / LONG[k] * (.65f + .7f * Sort(i, k, tour)); if (s > b) { b = s; r = j; } } vers[i] = r; }      // un peu de hasard : sinon les vallees s'alignent sur la grille
	}
	float Loin(int i, int r) const { const int d = std::abs(i - r); return d == 1 || d == n ? pas : pas * 1.4142136f; }
};

/** Moyenne glissante sur (2 r + 1) points, deux fois, en ligne puis en colonne. */
inline void Flou(std::vector<float>& v, int n, int r)
{
	std::vector<float> t(n); if (r < 1) return;
	for (int tour = 0; tour < 4; ++tour) for (int a = 0; a < n; ++a)
	{
		float* p = tour & 1 ? &v[a] : &v[size_t(a) * n]; const int s = tour & 1 ? n : 1; double m = 0.; for (int k = -r; k <= r; ++k) m += p[std::min(std::max(k, 0), n - 1) * s];
		for (int i = 0; i < n; ++i) { t[i] = float(m / (2 * r + 1)); m += p[std::min(i + r + 1, n - 1) * s] - p[std::max(i - r, 0) * s]; }
		for (int i = 0; i < n; ++i) p[i * s] = t[i];
	}
}

/** Ce que la carte dit de chaque point de la grille, et qui ne change pas pendant que l'eau creuse. */
struct Pays { std::vector<float> h0, dur, pluie, neige, banc; std::vector<uint8_t> puits; std::vector<float> tient, lame, fleuve; };      // lame : l'eau qui ruisselle (m/an) ; fleuve : le debit que la carte donne (m3/s)

inline Pays Releve(const Carte& C, int f, double x0, double y0, int n, float pas)
{
	static const float DUR[6] = { .80f, .66f, .62f, .50f, .5f, .34f }; Pays p; const size_t N = size_t(n) * n; for (auto* v : { &p.h0, &p.dur, &p.pluie, &p.neige, &p.banc, &p.tient, &p.lame, &p.fleuve }) v->resize(N); p.puits.resize(N); const uint32_t s = uint32_t(100 * f + 7);
	for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i)
	{
		const double x = x0 + (i + .5) * pas, y = y0 + (j + .5) * pas; const D3 d = Direction(f, x / R, y / R); const Lieu l = C.Lis(d); const size_t k = size_t(j) * n + i; const Face& F = LaFace(f); const double z = Dot(d, F.n); const D3 est = Unite(D3{ -d.y - 1e-12, d.x, 0. }), nord = Croix(d, est), ta = Unite(F.u - F.n * (Dot(d, F.u) / z)), tb = Unite(F.v - F.n * (Dot(d, F.v) / z));
		float h = l.h, gx = float(Dot(est, ta) * l.est + Dot(nord, ta) * l.nord), gy = float(Dot(est, tb) * l.est + Dot(nord, tb) * l.nord); Detail(x, y, s, l, 1000.f, h, gx, gy); if (l.bord > .3f) h = std::max(h, l.eau);
		p.h0[k] = h; p.pluie[k] = Borne(l.pluie, .05f, 8.f); p.neige[k] = LigneNeiges(l); p.banc[k] = LIT[std::min<int>(l.roche, 40)] > 0.f ? float((x + .6 * y) * .05 + 260. * Bruit(x / 9000., y / 9000., s + 202).v) : -1e9f;      // le pendage des couches
		{ const float T = std::max(l.temp, 0.f), L = .3f + .025f * T + 5e-5f * T * T * T, a = l.pluie / L; p.lame[k] = a < .316f ? 0.f : l.pluie - l.pluie / std::sqrt(.9f + a * a); p.fleuve[k] = l.debit > 0.f ? std::pow(10.f, l.debit / 50.f) : 0.f; }      // ce que l'air ne reprend pas (Turc 1954)
		p.tient[k] = Borne(1.f - l.sable / 8.f, 0.f, 1.f) * (1.f - Lisse(.05f, .3f, l.bord));
		p.dur[k] = DUR[std::min<int>(MATIERE[std::min<int>(l.roche, 40)], 5)] + .30f * Bruit(x / 2600., y / 2600., s + 200).v + .26f * Bruit(x / 610., y / 610., s + 201).v; p.puits[k] = (h <= 0.f && l.h < 60.f) || l.bord > .3f;
	}
	return p;
}

/** Un age de l'eau : elle creuse ou elle se rassemble (Braun et Willett 2013), la pente s'eboule au-dela de ce que tient la roche, et le sol rampe. */
inline void Creuse(Bassin& B, const Pays& p, float duree, uint32_t tour)
{
	const int n = B.n; B.Coule(B.h, p.puits, tour); std::vector<float>& h = B.h; const float a = B.pas * B.pas; for (int i = 0; i < n * n; ++i) B.q[i] = a * p.pluie[i];
	for (size_t k = B.ordre.size(); k--;) { const int i = B.ordre[k]; if (B.vers[i] != i) B.q[B.vers[i]] += B.q[i]; }
	const int D[8] = { 1, n + 1, n, n - 1, -1, -n - 1, -n, 1 - n };
	for (int i : B.ordre)
	{
		const int r = B.vers[i]; if (p.tient[i] <= 0.f) continue; const float avant = h[i]; float z = std::max(h[i], B.plein[i]); if (z <= h[r]) continue;
		const float dur = Borne(p.dur[i] + (p.banc[i] > -1e8f ? .55f * Bruit((z + p.banc[i]) / 90., .5, 77).v : 0.f), 0.f, 1.f), E = 5.5e-6f * Mele(1.9f, .22f, dur) * duree * std::sqrt(std::max(0.f, B.q[i] - 2.5e4f)) / B.Loin(i, r); z = (z + E * h[r]) / (1.f + E);
		const float m = Mele(.50f, 1.9f, dur * dur); float haut = 1e9f; for (int k = 0; k < 8; ++k) if (B.plein[i + D[k]] < B.plein[i]) haut = std::min(haut, h[i + D[k]] + m * B.pas * (k & 1 ? 1.4142136f : 1.f)); if (z > haut) z = Mele(z, haut, .7f);
		h[i] = Mele(avant, z, p.tient[i]);
	}
	static thread_local std::vector<float> g; g.assign(h.size(), 0.f);
	for (int j = 1; j < n - 1; ++j) for (int i = 1; i < n - 1; ++i) { const int k = j * n + i; if (p.puits[k]) continue; const float gx = (h[k + 1] - h[k - 1]) / (2.f * B.pas), gy = (h[k + n] - h[k - n]) / (2.f * B.pas), s = gx * gx + gy * gy; if (s < 1.2f) g[k] = std::min(.24f, .10f / (1.f - std::min(.8f, .8f * s))) * (.25f * (h[k - 1] + h[k + 1] + h[k - n] + h[k + n]) - h[k]) * p.tient[k]; }
	for (size_t k = 0; k < h.size(); ++k) h[k] += g[k];
}

/** Rend au pays son altitude moyenne sur quelques kilometres : les montagnes se soulevent a mesure qu'on les creuse. */
inline void Souleve(Bassin& B, const Pays& p, float part)
{
	std::vector<float> d(B.h.size()); for (size_t i = 0; i < d.size(); ++i) d[i] = p.h0[i] - B.h[i]; Flou(d, B.n, int(1900.f / B.pas)); for (size_t i = 0; i < d.size(); ++i) if (!p.puits[i]) B.h[i] += part * d[i] * p.tient[i];
}

/** Passe a une grille deux fois plus fine, avec un peu de desordre a cette taille. */
inline void Double(const std::vector<float>& a, int n, std::vector<float>& b, float bruit, uint32_t s)
{
	const int m = 2 * n; b.resize(size_t(m) * m); for (int j = 0; j < m; ++j) for (int i = 0; i < m; ++i) { const int p = i / 2, q = j / 2, P = std::min(std::max(p + (i & 1 ? 1 : -1), 0), n - 1), Q = std::min(std::max(q + (j & 1 ? 1 : -1), 0), n - 1); const float u = a[size_t(q) * n + p], v = a[size_t(q) * n + P], w = a[size_t(Q) * n + p], x = a[size_t(Q) * n + P], g = std::fabs(u - v) + std::fabs(u - w); b[size_t(j) * m + i] = .5625f * u + .1875f * (v + w) + .0625f * x + bruit * g * Bruit(i * .31, j * .31, s).v; }
}

/** La glace des vallees hautes : la neige gagnee au-dessus de la limite descend la pente ; l'epaisseur qui laisse passer ce debit vient de la loi de Glen (Cuffey et Paterson 2010). Elle creuse des auges. */
inline std::vector<float> Gele(Bassin& B, const Pays& p)
{
	const int n = B.n; const float a = B.pas; std::vector<float> g(B.h.size(), 0.f), s, bas, q; const std::vector<uint8_t> rien(B.h.size(), 0); float trop = -1e9f; for (size_t i = 0; i < g.size(); ++i) if (!p.puits[i]) trop = std::max(trop, B.h[i] - p.neige[i]);
	if (trop < 0.f) return g;
	auto Large = [](float d) { return Borne(3.1f * std::pow(d, .35f), 60.f, 3000.f); };
	for (int tour = 0; tour < 12; ++tour)
	{
		s = B.h; for (size_t i = 0; i < s.size(); ++i) s[i] += .8f * g[i];
		B.Coule(s, p.puits, 2000u + tour); q.assign(s.size(), 0.f); bas.assign(s.size(), 1e9f); std::fill(g.begin(), g.end(), 0.f);
		for (size_t k = B.ordre.size(); k--;) { const int i = B.ordre[k]; const float b = Borne((s[i] - p.neige[i]) * .006f, -10.f, .5f * std::min(p.pluie[i], 4.f)) * a; q[i] = std::max(0.f, q[i] + b * (b > 0.f ? a : std::max(a, Large(q[i])))); q[B.vers[i]] += q[i]; }      // elle fond sur toute sa largeur
		for (int i : B.ordre)
		{
			if (q[i] < 5e5f) continue; int j = i; float L = 0.f; for (int e = 0; e < 8 && B.vers[j] != j; ++e) { L += B.Loin(j, B.vers[j]); j = B.vers[j]; }
			const float pente = Borne((s[i] - s[j]) / (L + 1.f), .03f, .7f), large = Large(q[i]), haut = std::min(330.f, std::pow(q[i] / large / (2.15e-5f * pente * pente * pente), .2f)), creuse = std::min(7.f, .09f * q[i] / (large * haut) * Mele(1.5f, .55f, p.dur[i])), rayon = large * .5f + a; const int m = int(rayon / a), X = i % n, Y = i / n;
			for (int y = std::max(-m, 1 - Y); y <= std::min(m, n - 2 - Y); ++y) for (int x = std::max(-m, 1 - X); x <= std::min(m, n - 2 - X); ++x)
			{
				const float r = std::hypot(float(x), float(y)) * a / rayon; if (r > 1.f) continue; const int c = i + y * n + x; const float r3 = r * r * r; bas[c] = std::min(bas[c], B.h[i] - creuse + r3 * r * haut * 1.15f); g[c] = std::max(g[c], std::min(haut * 1.1f, B.h[i] + haut * (1.f - r3 * r) - B.h[c]));
			}
		}
		for (size_t i = 0; i < g.size(); ++i) { if (bas[i] < B.h[i]) B.h[i] = std::max(bas[i], B.h[i] - 6.f); g[i] = p.puits[i] ? 0.f : std::max(g[i], 0.f); }
	}
	// la surface de la glace est lisse, d'une rive a l'autre
	s = B.h; for (size_t i = 0; i < s.size(); ++i) s[i] += g[i];
	for (int tour = 0; tour < 30; ++tour) { q = s; for (int j = 1; j < n - 1; ++j) for (int i = 1; i < n - 1; ++i) { const int k = j * n + i; if (g[k] > 0.f) s[k] = std::max(B.h[k], .5f * q[k] + .125f * (q[k - 1] + q[k + 1] + q[k - n] + q[k + n])); } }
	for (size_t i = 0; i < g.size(); ++i) g[i] = s[i] - B.h[i]; return g;
}

/** Les cones d'eboulis : ce qui tombe d'une paroi s'entasse a son pied, a 34 degres, surtout sous les couloirs, et recouvre ce qui est plus bas. Rend l'epaisseur (m). Il faut B.Coule d'abord. */
inline std::vector<float> Eboule(const Bassin& B, const std::vector<float>& glace)
{
	const int n = B.n, D[8] = { 1, n + 1, n, n - 1, -1, -n - 1, -n, 1 - n }; const std::vector<float>& h = B.h; std::vector<float> haut(h.size(), 0.f), tas(h), monte(h.size(), 1.f);      // haut : hauteur de paroi au-dessus ; monte : cases dont les pierres arrivent ici
	for (size_t k = B.ordre.size(); k--;)
	{
		const int i = B.ordre[k]; monte[B.vers[i]] += B.vers[i] != i ? monte[i] : 0.f; if (glace[i] > 1.f) continue; float raide = 0.f; for (int q = 0; q < 8; ++q) raide = std::max(raide, (h[i] - h[i + D[q]]) / (B.pas * (q & 1 ? 1.4142136f : 1.f)));
		if (raide < .95f && haut[i] > 40.f) tas[i] = std::max(tas[i], h[i] + std::min(.30f * haut[i], 70.f) * (.25f + .75f * Lisse(3.f, 22.f, monte[i])));
		for (int q = 0; q < 8; ++q) { const int j = i + D[q]; if (h[j] >= h[i]) continue; const float L = B.pas * (q & 1 ? 1.4142136f : 1.f); if (raide >= .95f && h[i] - h[j] > .9f * L) haut[j] = std::max(haut[j], haut[i] + h[i] - h[j]); if (tas[i] > h[i]) tas[j] = std::max(tas[j], tas[i] - .67f * L); }
	}
	for (size_t i = 0; i < h.size(); ++i) tas[i] = glace[i] > 1.f ? 0.f : tas[i] - h[i]; Flou(tas, n, 1); return tas;
}

/** Les lacs dans les cuvettes, et les rivieres qui en sortent, avec leur debit. */
inline void Arrose(Bassin& B, const Pays& p, const std::vector<float>& glace, Carreau& r)
{
	constexpr int M = Carreau::M; const int n = B.n, b = (n - M) / 2, D[8] = { 1, n + 1, n, n - 1, -1, -n - 1, -n, 1 - n }; std::vector<float>& h = B.h; std::vector<float> dessus = h; for (size_t i = 0; i < h.size(); ++i) dessus[i] += glace[i];
	B.Coule(dessus, p.puits, 301); std::vector<float> niveau(h.size(), -1e9f), Q(h.size()); std::vector<uint8_t> vu(h.size(), 0); std::vector<int> t;
	for (int i0 = 0; i0 < n * n; ++i0)
	{
		if (vu[i0] || B.plein[i0] - dessus[i0] < .05f) continue; t.assign(1, i0); vu[i0] = 1; float bas = B.plein[i0], fond = 0.f; bool gele = false;
		for (size_t k = 0; k < t.size(); ++k) { const int i = t[k]; bas = std::min(bas, B.plein[i]); fond = std::max(fond, B.plein[i] - h[i]); gele |= glace[i] > 1.f; for (int d : D) if (const int j = i + d; !vu[j] && B.plein[j] - dessus[j] >= .05f && std::fabs(B.plein[j] - B.plein[i]) < .5f) { vu[j] = 1; t.push_back(j); } }
		const bool lac = !gele && fond > 2.f && t.size() > 5; for (int i : t) { if (lac) niveau[i] = bas; else if (!gele) h[i] = B.plein[i]; }      // les petits creux se comblent
	}
	for (int i = 0; i < n * n; ++i) Q[i] = B.pas * B.pas * p.lame[i] / 3.156e7f; for (size_t k = B.ordre.size(); k--;) { const int i = B.ordre[k]; if (B.vers[i] != i) Q[B.vers[i]] += Q[i]; }
	constexpr int C = 150; for (int J = 0; J < n / C; ++J) for (int I = 0; I < n / C; ++I) { int k = J * C * n + I * C; for (int y = 0; y < C; ++y) for (int x = 0; x < C; ++x) { const int i = (J * C + y) * n + I * C + x; if (Q[i] > Q[k]) k = i; } if (p.fleuve[k] > 3.f) Q[k] = std::max(Q[k], p.fleuve[k]); }      // un fleuve vient de plus loin que ce carreau : la carte donne son debit, au plus gros cours d'eau d'ici
	for (size_t k = B.ordre.size(); k--;) { const int i = B.ordre[k]; Q[B.vers[i]] = std::max(Q[B.vers[i]], Q[i]); }

	// Les cours d'eau : le chemin d'une case a l'autre, arrondi, toujours en descente. Sous trente litres par seconde, rien
	auto Coule = [&](int i) { return Q[i] > .03f && glace[i] < 1.f && !p.puits[i]; }; std::vector<float> X(h.size()), Y(h.size()), Z(h); std::vector<int> amont(h.size(), -1); const float pas = B.pas;
	for (int i = 0; i < n * n; ++i) { X[i] = i % n + .5f; Y[i] = i / n + .5f; } for (int i : B.ordre) if (const int j = B.vers[i]; j != i && Coule(i) && (amont[j] < 0 || Q[i] > Q[amont[j]])) amont[j] = i;
	for (int tour = 0; tour < 4; ++tour) { const std::vector<float> x = X, y = Y; for (int i : B.ordre) if (const int j = B.vers[i], a = amont[i]; Coule(i) && a >= 0 && j != i) { X[i] = .5f * x[i] + .25f * (x[a] + x[j]); Y[i] = .5f * y[i] + .25f * (y[a] + y[j]); } }
	for (int i : B.ordre) if (Coule(i) && niveau[i] < -1e8f) { const float u = X[i] - .5f, v = Y[i] - .5f; const int a = int(v) * n + int(u); const float x = u - int(u), y = v - int(v); Z[i] = (h[a] * (1.f - x) + h[a + 1] * x) * (1.f - y) + (h[a + n] * (1.f - x) + h[a + n + 1] * x) * y; }
	for (size_t k = B.ordre.size(); k--;)
	{
		const int i = B.ordre[k], j = B.vers[i]; if (!Coule(i) || j == i) continue; if (niveau[i] > -1e8f) Z[i] = niveau[i]; const float L = std::hypot(X[j] - X[i], Y[j] - Y[i]) * pas; Z[j] = niveau[j] > -1e8f ? niveau[j] : std::min(Z[j], Z[i] - 2e-3f * L);
	}
	for (int tour = 0; tour < 3; ++tour) { const std::vector<float> z = Z; for (int i : B.ordre) if (const int j = B.vers[i], a = amont[i]; Coule(i) && a >= 0 && j != i && niveau[i] < -1e8f) Z[i] = .5f * z[i] + .25f * (z[a] + z[j]); }      // une pente reguliere, sans marche a chaque case
	for (int i : B.ordre) if (const int j = B.vers[i]; Coule(i) && j != i && niveau[i] < -1e8f) Z[i] = std::max(Z[i], Z[j]);      // jamais plus bas que le lac ou l'on se jette
	auto Pente = [&](int i) { const int j = B.vers[i], a = amont[i] < 0 ? i : amont[i]; return (Z[a] - Z[j]) / ((std::hypot(X[j] - X[a], Y[j] - Y[a]) + .01f) * pas); };
	for (int i : B.ordre)
	{
		const int j = B.vers[i]; if (!Coule(i) || j == i || (niveau[i] > -1e8f && niveau[j] > -1e8f)) continue;
		const float x = X[i] - b, y = Y[i] - b, u = X[j] - b, v = Y[j] - b; if (std::min(x, u) < 1.f || std::min(y, v) < 1.f || std::max(x, u) > M - 1 || std::max(y, v) > M - 1) continue;
		r.Biefs.push_back({ x, y, u, v, Z[i], Z[j], Q[i], Q[j], Carreau::Vite(Q[i], Pente(i)), Carreau::Vite(Q[j], Pente(j)) });
	}
	r.Range();

	// Le niveau des lacs, aussi sur leurs rives : c'est le sol qui dit ou l'eau s'arrete. Sauf en aval, ou elle resterait en l'air
	r.lac.assign(M * M, -1e9f); for (int j = 0; j < M; ++j) for (int i = 0; i < M; ++i) { const int k = (j + b) * n + i + b; float l = niveau[k]; for (int y = -2; y < 3 && l < -1e8f; ++y) for (int x = -2; x < 3; ++x) if (const float q = niveau[k + y * n + x]; q > l && h[k] >= q - .01f) l = q; r.lac[j * M + i] = l; }
}

/** Calcule un carreau : 250, puis 500, puis 1000 points de cote, avec six kilometres de plus tout autour pour que les bords n'y soient pour rien. Rien si l'on a dit Assez en route. */
inline std::shared_ptr<const Carreau> Taille_(const Carte& C, int f, int I, int J, const std::atomic<bool>* Assez = nullptr)
{
	constexpr int n = Carreau::N + 2 * 200; const float pas = float(Carreau::PAS); const double x0 = -Pi / 4. * R + I * Carreau::COTE_M - 200 * Carreau::PAS, y0 = -Pi / 4. * R + J * Carreau::COTE_M - 200 * Carreau::PAS; const uint32_t s = uint32_t(100 * f + 7);
	Pays p = Releve(C, f, x0, y0, n / 4, 4.f * pas); Bassin A(n / 4, 4.f * pas); A.h = p.h0; for (int t = 0; t < 48; ++t) { if (Assez && *Assez) return nullptr; Creuse(A, p, 20000.f, t); if (t % 4 == 3) Souleve(A, p, .6f); }
	p = Releve(C, f, x0, y0, n / 2, 2.f * pas); Bassin B(n / 2, 2.f * pas); Double(A.h, n / 4, B.h, .35f, s + 300); for (int t = 0; t < 14; ++t) { if (Assez && *Assez) return nullptr; Creuse(B, p, 8000.f, 100 + t); if (t % 5 == 4) Souleve(B, p, .6f); }
	{ Pays v = p; for (float& x : v.neige) x -= 1000.f; Gele(B, v); }      // le dernier age de glace : la limite des neiges etait mille metres plus bas (Porter 2001). Il reste des cirques, des auges, et des cuvettes ou l'eau dort
	const std::vector<float> g = Gele(B, p); B.Coule(B.h, p.puits, 90); std::vector<float> lac(B.h.size()), dessus = B.h; for (size_t k = 0; k < g.size(); ++k) { lac[k] = g[k] < 1.f ? std::max(0.f, B.plein[k] - B.h[k]) : 0.f; dessus[k] += g[k]; }
	p = Releve(C, f, x0, y0, n, pas); Bassin D(n, pas); Double(B.h, n / 2, D.h, .35f, s + 301); std::vector<float> G, creux;
	Double(g, n / 2, G, 0.f, 0); Double(lac, n / 2, creux, 0.f, 0); for (size_t k = 0; k < G.size(); ++k) p.tient[k] *= (1.f - Lisse(2.f, 10.f, G[k])) * (creux[k] > 2.f ? 0.f : 1.f); for (int t = 0; t < 6; ++t) { if (Assez && *Assez) return nullptr; Creuse(D, p, 2500.f, 200 + t); }      // le fond des cuvettes ne se comble pas
	std::vector<float> lisse; Double(dessus, n / 2, lisse, 0.f, 0); for (size_t k = 0; k < G.size(); ++k) G[k] = G[k] > 1.f ? std::max(0.f, lisse[k] - D.h[k]) : 0.f;
	D.Coule(D.h, p.puits, 300); const std::vector<float> e = Eboule(D, G); for (size_t k = 0; k < e.size(); ++k) D.h[k] += e[k];
	auto r = std::make_shared<Carreau>(); Arrose(D, p, G, *r); r->Pose(D.h, G, e, n); return r;
}

struct Ici { int f = 0, i = 0, j = 0; double loin = 0.; };
/** Le large, ou il n'y a rien a creuser. Un point tous les cinq kilometres, la finesse de la carte. */
inline bool EnMer(const Carte& C, int f, int I, int J) { for (int j = 0; j < 5; ++j) for (int i = 0; i < 5; ++i) if (C.Lis(Direction(f, -Pi / 4. + (I + i * .25) * Carreau::COTE_M / R, -Pi / 4. + (J + j * .25) * Carreau::COTE_M / R)).h > -150.f) return false; return true; }
/** Les carreaux qui manquent a moins de rayon metres de n, les plus proches d'abord. */
inline std::vector<Ici> Manquent(const Terrain& S, D3 n, double rayon)
{
	std::vector<Ici> r; if (S.Fins.Plein()) return r;
	for (int f = 0; f < 6; ++f)
	{
		const Face& F = LaFace(f); const double z = Dot(n, F.n); if (z < .4) continue; const double a = (std::atan(Dot(n, F.u) / z) + Pi / 4.) * R, b = (std::atan(Dot(n, F.v) / z) + Pi / 4.) * R, t = Carreau::COTE_M, bord = 24000.; if (std::min(a, b) < -rayon - bord || std::max(a, b) > 512. * t + rayon + bord) continue;
		for (int j = int(std::floor((b - rayon) / t)); j <= int(std::floor((b + rayon) / t)); ++j) for (int i = int(std::floor((a - rayon) / t)); i <= int(std::floor((a + rayon) / t)); ++i)
		{
			if (std::min(i, j) < -2 || std::max(i, j) > 513 || S.Fins.Lit(f, i, j)) continue; const double d = std::hypot(std::max({ i * t - a, a - (i + 1) * t, 0. }), std::max({ j * t - b, b - (j + 1) * t, 0. })); if (d <= rayon && !EnMer(S.C, f, i, j)) r.push_back({ f, i, j, d });
		}
	}
	std::sort(r.begin(), r.end(), [](const Ici& a, const Ici& b) { return a.loin < b.loin; }); return r;
}
}
