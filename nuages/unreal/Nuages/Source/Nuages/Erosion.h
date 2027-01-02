// Le relief autour de celui qui visite. De la carte a 5 km, les grandes vallees et les grands sommets, par carreaux de 156 km, a 520 m ; de la, des carreaux de 19,5 km, a 33 m, creuses par l'eau et la glace. Sol.h les lit, et ajoute ce qui est plus petit.
// Un carreau ne depend que de sa place : on le retrouve pareil en y revenant, et deux voisins se fondent sur 4 km.
#pragma once
#include "Sol.h"

namespace NuagesSol
{
/** Une grille carree de points, et le chemin que l'eau y prend. */
struct Bassin
{
	int n; float pas; int ox = 0, oy = 0; std::vector<float> h, plein, q; std::vector<int32_t> vers, ordre; std::vector<uint8_t> vu; std::vector<std::pair<float, int32_t>> tas; std::vector<float> dx, dy;      // dx, dy : de combien chaque point est deplace (m), si la grille est tordue ; ox, oy : la place du coin sur la face, en points : le hasard est alors le meme chez le voisin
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
		for (int i : ordre) { float b = 0.f; int r = vers[i]; for (int k = 0; k < 8; ++k) { const int j = i + D[k]; const float s = (plein[i] - plein[j]) / (dx.empty() ? LONG[k] : Loin(i, j) / pas) * (.65f + .7f * Sort(ox || oy ? i % n + ox : i, ox || oy ? (i / n + oy) * 8 + k : k, tour)); if (s > b) { b = s; r = j; } } vers[i] = r; }      // un peu de hasard : sinon les vallees s'alignent sur la grille
	}
	/** Les bassins (km2), dans q. entre : ceux des rivieres qui viennent d'ailleurs. Il faut Coule d'abord. */
	void Bassine(const std::vector<float>& entre) { for (size_t i = 0; i < q.size(); ++i) q[i] = entre[i] + pas * pas / 1e6f; for (size_t k = ordre.size(); k--;) if (const int i = ordre[k]; vers[i] != i) q[vers[i]] += q[i]; }
	float Loin(int i, int r) const { if (!dx.empty()) return std::hypot((i % n - r % n) * pas + dx[i] - dx[r], (i / n - r / n) * pas + dy[i] - dy[r]); const int d = std::abs(i - r); return d == 1 || d == n ? pas : pas * 1.4142136f; }
	/** Tord la grille, sauf a son bord. L'eau ne va que d'une case a l'autre : sur une grille droite, toutes les vallees et toutes les cretes iraient dans huit directions. x0, y0 : son coin (m, sur la face) ; L : la longueur d'un meandre. */
	void Tord(double x0, double y0, uint32_t s, double L)
	{
		dx.resize(h.size()); dy.resize(h.size()); for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i)
		{
			const double x = x0 + (i + .5) * pas, y = y0 + (j + .5) * pas, l = .35 * L; const float w = .17f * float(L) * Lisse(2.5f, 2.5f + .8f * float(L) / pas, float(std::min({ i, j, n - 1 - i, n - 1 - j }))); const size_t k = size_t(j) * n + i;
			dx[k] = w * (Bruit(x / L, y / L, s + 950).v + .35f * Bruit(x / l, y / l, s + 951).v); dy[k] = w * (Bruit(x / L, y / L, s + 952).v + .35f * Bruit(x / l, y / l, s + 953).v);
		}
	}
	/** Ou est chaque point d'une grille droite et deux fois plus fine, en cases de celle-ci. */
	void Retrouve(std::vector<float>& U, std::vector<float>& V) const
	{
		const int m = 2 * n; U.resize(size_t(m) * m); V.resize(U.size()); for (int j = 0; j < m; ++j) for (int i = 0; i < m; ++i)
		{
			const float a = .5f * i - .25f, b = .5f * j - .25f; float u = a, v = b; for (int t = 0; t < 8; ++t) { const int o = int(Borne(u, 0.f, n - 2.f)), r = int(Borne(v, 0.f, n - 2.f)), k = r * n + o; const float e = Borne(u - o, 0.f, 1.f), f = Borne(v - r, 0.f, 1.f); u = a - Mele(Mele(dx[k], dx[k + 1], e), Mele(dx[k + n], dx[k + n + 1], e), f) / pas; v = b - Mele(Mele(dy[k], dy[k + 1], e), Mele(dy[k + n], dy[k + n + 1], e), f) / pas; }
			U[size_t(j) * m + i] = Borne(u, 0.f, n - 1.f); V[size_t(j) * m + i] = Borne(v, 0.f, n - 1.f);
		}
	}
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
struct Pays { std::vector<float> h0, dur, pluie, neige, banc; std::vector<uint8_t> puits; std::vector<float> tient, lame, fleuve, massif, sec, raide, tenue, aire, glacier[2], palier, lite, debout; float pole[2] = { 0.f, 0.f }; };      // lame : l'eau qui ruisselle (m/an) ; fleuve : le debit que la carte donne (m3/s). Pour Etage : raide, la pente moyenne du pays ; tenue, celle de la roche d'ici ; aire, le bassin (km2) de ce qui coule la dans le grand carreau ; glacier, la glace (m3/an) qui y passe, au dernier age de glace et aujourd'hui ; lite : ce que pesent les couches ; debout : les fractures debout ; palier : 0 ou une riviere court presque a plat, 1 ou elle descend d'un palier a l'autre. pole : vers ou est le pole, sur la face

/** Un volcan pose sur le pays : son centre (m, sur la face), sa hauteur, son rayon a la base (0 : un grand, que la carte a deja), celui de son cratere. */
struct Volcan { double x, y; float haut, base, bouche; };
/** Les grands volcans de la carte, et les cones de scories autour d'eux : hauteur 0,18 et cratere 0,4 fois la largeur (Porter 1972, Wood 1980), soit 31 degres, l'angle ou les scories tiennent. */
inline std::vector<Volcan> Volcans(const Carte& C, int f, double x0, double y0, double cote)
{
	std::vector<Volcan> r; const Face& F = LaFace(f); const double xm = x0 + .5 * cote, ym = y0 + .5 * cote; const D3 mi = Direction(f, xm / R, ym / R); std::vector<D3> grands;
	for (const auto& v : C.Volcans) if (Dot(v.n, mi) > std::cos((cote + 25000.) / R)) { const double z = Dot(v.n, F.n); const uint32_t s = uint32_t(v.haut * 64.f); grands.push_back(v.n); r.push_back({ std::atan(Dot(v.n, F.u) / z) * R, std::atan(Dot(v.n, F.v) / z) * R, v.haut, 0.f, 160.f + 260.f * Sort(1, 2, s) }); }
	constexpr double L = 2400.; for (int j = int(std::floor(y0 / L)); j <= int((y0 + cote) / L); ++j) for (int i = int(std::floor(x0 / L)); i <= int((x0 + cote) / L); ++i)
	{
		const uint32_t s = uint32_t(400 + 10 * f); const double x = (i + .25 + .5 * Sort(i, j, s)) * L, y = (j + .25 + .5 * Sort(i, j, s + 1)) * L; const D3 n = Direction(f, x / R, y / R); double d = 1e9; for (const D3& g : grands) d = std::min(d, Long(n - g) * R);
		if (Sort(i, j, s + 2) > .05f + .55f * (1.f - Lisse(9000.f, 24000.f, float(d))) || d < 2500.) continue; const Lieu l = C.Lis(n); if (MATIERE[std::min<int>(l.roche, 40)] != 1 || l.h < 20.f || l.bord > .02f || l.pur < .1f || l.glace > .1f) continue;
		const float W = 450.f + 750.f * Sort(i, j, s + 3) * Sort(i, j, s + 4); r.push_back({ x, y, .18f * W, .5f * W, .2f * W });
	}
	return r;
}

/** La pente moyenne d'un pays, a 520 m, d'apres l'ecart des altitudes sur 25 km que donne la carte : quatorze vraies chaines. */
inline float Raideur(float rude)
{
	static const float X[10] = { 0.f, 25.f, 75.f, 125.f, 175.f, 250.f, 350.f, 450.f, 600.f, 900.f }, Y[10] = { .008f, .021f, .04f, .078f, .118f, .178f, .238f, .281f, .301f, .364f }; int i = 0; while (i < 8 && rude > X[i + 1]) ++i; return Mele(Y[i], Y[i + 1], std::min(1.5f, (rude - X[i]) / (X[i + 1] - X[i])));
}

/** S : le relief que les grands carreaux ont deja creuse ; sinon, la carte. */
inline Pays Releve(const Carte& C, int f, double x0, double y0, int n, float pas, const Terrain* S = nullptr, const Bassin* B = nullptr)      // B : une grille tordue
{
	static const float DUR[6] = { .80f, .66f, .62f, .50f, .5f, .34f }; Pays p; const size_t N = size_t(n) * n; for (auto* v : { &p.h0, &p.dur, &p.pluie, &p.neige, &p.banc, &p.tient, &p.lame, &p.fleuve, &p.massif, &p.sec, &p.raide, &p.tenue, &p.aire, &p.lite, &p.debout, &p.glacier[0], &p.glacier[1] }) v->resize(N); p.puits.resize(N); const uint32_t s = uint32_t(100 * f + 7);
	for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i)
	{
		const size_t k = size_t(j) * n + i; const double x = x0 + (i + .5) * pas + (B ? B->dx[k] : 0.f), y = y0 + (j + .5) * pas + (B ? B->dy[k] : 0.f); const D3 d = Direction(f, x / R, y / R); const Lieu l = C.Lis(d); const Face& F = LaFace(f); const double z = Dot(d, F.n); const D3 est = Unite(D3{ -d.y - 1e-12, d.x, 0. }), nord = Croix(d, est), ta = Unite(F.u - F.n * (Dot(d, F.u) / z)), tb = Unite(F.v - F.n * (Dot(d, F.v) / z));
		if (i == n / 2 && j == n / 2) { const float sens = d.z > 0. ? 1.f : -1.f; p.pole[0] = sens * float(Dot(nord, ta)); p.pole[1] = sens * float(Dot(nord, tb)); }
		float h = l.h, gx = float(Dot(est, ta) * l.est + Dot(nord, ta) * l.nord), gy = float(Dot(est, tb) * l.est + Dot(nord, tb) * l.nord), ici[3] = { 0.f, 0.f, 0.f }; const bool vu = S && S->Vaste(f, x, y, pas, h, gx, gy, ici) > 0.f; p.aire[k] = ici[0]; p.glacier[0][k] = ici[1]; p.glacier[1][k] = ici[2]; if (!vu) { float q = h; Detail(x, y, s, l, 1000.f, q, gx, gy); h = S ? q : Mele(q, h, Lisse(-60.f, 0.f, h)); } if (l.bord > .3f) h = std::max(h, l.eau);      // les fonds marins ne se creusent pas : ils gardent le hasard
		p.h0[k] = h; p.pluie[k] = Borne(std::max(l.pluie, std::min(.45f, 4.f * l.pluie)), .05f, 8.f); p.neige[k] = LigneNeiges(l); p.banc[k] = LIT[std::min<int>(l.roche, 40)] > 0.f ? float(Pendage(x, y, s, l.rude)) : -1e9f; p.sec[k] = Plateau(l) > .2f ? float(l.roche) + .9f * (1.f - Lisse(.35f, 1.3f, l.pluie)) : 0.f;
		{ const float T = std::max(l.temp, 0.f), L = .3f + .025f * T + 5e-5f * T * T * T, a = l.pluie / L; p.lame[k] = a < .316f ? 0.f : l.pluie - l.pluie / std::sqrt(.9f + a * a); p.fleuve[k] = l.debit > 0.f ? std::pow(10.f, l.debit / 50.f) : 0.f; }      // ce que l'air ne reprend pas (Turc 1954)
		p.tient[k] = Borne(1.f - l.sable / 8.f, 0.f, 1.f) * (1.f - Lisse(.05f, .3f, l.bord));
		p.dur[k] = DUR[std::min<int>(MATIERE[std::min<int>(l.roche, 40)], 5)] + .30f * Bruit(x / 2600., y / 2600., s + 200).v + .26f * Bruit(x / 610., y / 610., s + 201).v; p.massif[k] = Massif(x, y, s, l) * (1.f - Lisse(-1400.f, -1000.f, h - p.neige[k])); if (l.roche == GRANITE) p.dur[k] -= .30f;
		p.debout[k] = l.roche == GRANITE ? 1.f : l.roche == DIORITE || l.roche == GABBRO ? .8f : l.roche == GNEISS ? .5f : 0.f; p.lite[k] = Lite(l.roche) * Lisse(150.f, 400.f, l.rude); const float faille = l.rude > 120.f ? Lisse(120.f, 350.f, l.rude) * Faille(x, y, s, std::max(260.f, .8f * pas)) : 0.f; p.dur[k] -= .45f * faille;
		if (pas > 100.f) { p.raide[k] = Raideur(l.rude) * (1.f + .45f * Bruit(x / 60000., y / 60000., s + 910).v); p.tenue[k] = p.raide[k] * (1.f - .6f * faille) * (1.f + .72f * Bruit(x / 7000., y / 7000., s + 911).v + .40f * Bruit(x / 2600., y / 2600., s + 912).v); }
		p.puits[k] = (h <= 0.f && l.h < 60.f) || l.bord > .3f;
	}
	return p;
}

/** Ou en viennent les rivieres quand elles ont creuse longtemps : chaque point se tient au-dessus de ce qu'il a en aval, avec la pente que veut la taille de son bassin. C'est la meme loi dans toutes les chaines mesurees. De B.h a B.h ; B.q : les bassins (km2).
 *  F : l'altitude ou passent les cours d'eau de plus de grand km2 ; entre : le bassin qu'une riviere a deja en entrant ici. Avant(z, F), a chaque tour : de quoi corriger F, et faux pour tout laisser. */
template<class A> bool Etage(Bassin& B, const Pays& p, float fois, std::vector<float> F, const std::vector<float>& entre, float grand, int tours, const A& Avant)
{
	static const float PENTE[10] = { .61f, .60f, .47f, .26f, -.01f, -.357f, -.844f, -1.585f, -2.263f, -3.f };      // le logarithme de la pente, pour un pays de pente moyenne 1, des bassins de .002 km2 a ceux de 500, de quatre en quatre
	const int n = B.n, N = n * n; std::vector<float>& h = B.h; std::vector<float> z = h; const float a = B.pas * B.pas / 1e6f;
	for (int t = 0; t < tours; ++t)
	{
		B.Coule(z, p.puits, 7); for (int k = 0; k < N; ++k) B.q[k] = a + entre[k]; for (size_t k = B.ordre.size(); k--;) { const int i = B.ordre[k]; if (B.vers[i] != i) B.q[B.vers[i]] += B.q[i]; }
		if (!Avant(z, F)) return false; for (size_t k = B.ordre.size(); k--;) if (const int i = B.ordre[k], r = B.vers[i]; B.q[i] > .5f * grand) F[r] = std::min(F[r], F[i]);      // un fleuve perce la chaine qui le barre
		for (int k = 0; k < N; ++k) if (B.vers[k] == k) h[k] = p.puits[k] ? p.h0[k] : F[k];
		for (int i : B.ordre)
		{
			const int r = B.vers[i]; if (r == i) continue; const float u = Borne(std::log2(std::max(B.q[i], 1e-4f) * 1000.f) * .5f - .5f, 0.f, 8.999f), L = B.Loin(i, r), S = fois * p.tenue[i] * std::exp(Mele(PENTE[int(u)], PENTE[int(u) + 1], u - int(u)) + (p.lite[i] > 0.f ? .9f * p.lite[i] * Couches(h[r] + p.banc[i], B.pas) : 0.f)); float e = h[r] + S * L;
			if (const float w = Lisse(.35f * grand, 1.4f * grand, B.q[i]); w > 0.f) { const float m = p.palier.empty() ? 1.f : std::max(p.palier[i], Lisse(150.f, 300.f, F[i] - h[r])); e = Mele(e, h[r] + Borne(F[i] - h[r], 2e-4f * L, Mele(std::min(.012f, S), std::max(3.f * S, p.palier.empty() ? .04f : .06f), m) * L), w); } h[i] = e;
		}
		for (int sens = 0; sens < 2; ++sens) for (int c = n + 1; c < N - n - 1; ++c)      // une crete entre une vallee basse et une haute recule, au lieu de finir en falaise
		{
			const int k = sens ? N - 1 - c : c, e = sens ? 1 : -1; if (p.puits[k] || k % n == 0 || k % n == n - 1) continue; const float m = (3.2f * fois * p.tenue[k] + .03f) * B.pas; h[k] = std::min({ h[k], h[k + e] + m, h[k + e * n] + m, h[k + e * n + 1] + 1.4142f * m, h[k + e * n - 1] + 1.4142f * m });
		}
		for (int k = 0; k < N; ++k) if (!p.puits[k]) z[k] = t == tours - 1 ? h[k] : Mele(z[k], h[k], .6f);
	}
	h = z; return true;
}

/** Un age de l'eau : elle creuse ou elle se rassemble (Braun et Willett 2013), la pente s'eboule au-dela de ce que tient la roche, et le sol rampe. */
inline void Creuse(Bassin& B, const Pays& p, float duree, uint32_t tour, float source = 2.5e4f, float tenue = 1.f, float rampe = 1.f)      // source : la pluie (m3/an) qu'il faut recevoir pour commencer un ravin ; tenue : fois la pente que la roche tient ; rampe : fois ce que le sol rampe
{
	const int n = B.n; B.Coule(B.h, p.puits, tour); std::vector<float>& h = B.h; const float a = B.pas * B.pas; for (int i = 0; i < n * n; ++i) B.q[i] = a * p.pluie[i];
	for (size_t k = B.ordre.size(); k--;) { const int i = B.ordre[k]; if (B.vers[i] != i) B.q[B.vers[i]] += B.q[i]; }
	const int D[8] = { 1, n + 1, n, n - 1, -1, -n - 1, -n, 1 - n };
	for (int i : B.ordre)
	{
		const int r = B.vers[i]; if (p.tient[i] <= 0.f) continue; const float avant = h[i]; float z = std::max(h[i], B.plein[i]); if (z <= h[r]) continue;
		const int ro = int(p.sec[i]); const float sec = (p.sec[i] - ro) / .9f, banc = ro ? Dur(z + p.banc[i], ro) : 0.f, dur = Borne(ro ? Mele(Mele(p.dur[i], .25f, .4f + .6f * sec), 1.05f, banc) : p.dur[i] + (p.lite[i] > 0.f ? .5f * p.lite[i] * Couches(z + p.banc[i], B.pas) : 0.f), 0.f, 1.f), M = p.massif[i], E = 5.5e-6f * Mele(1.9f, .22f, dur) * (1.f - .93f * M) * duree * std::sqrt(std::max(0.f, B.q[i] - source)) / B.Loin(i, r); z = (z + E * h[r]) / (1.f + E);
		const float m = tenue * Mele(Mele(Mele(.50f, 1.9f, dur * dur), 4.f, M), 2.f + 2.f * sec, banc); float haut = 1e9f; for (int k = 0; k < 8; ++k) if (B.plein[i + D[k]] < B.plein[i]) haut = std::min(haut, h[i + D[k]] + m * B.pas * (k & 1 ? 1.4142136f : 1.f)); if (z > haut) z = Mele(z, haut, .7f);
		h[i] = Mele(avant, z, p.tient[i]);
	}
	static thread_local std::vector<float> g; g.assign(h.size(), 0.f);
	for (int j = 1; j < n - 1; ++j) for (int i = 1; i < n - 1; ++i) { const int k = j * n + i; if (p.puits[k]) continue; const float gx = (h[k + 1] - h[k - 1]) / (2.f * B.pas), gy = (h[k + n] - h[k - n]) / (2.f * B.pas), s = gx * gx + gy * gy; if (const float M = p.massif[k]; s < 1.2f || M > .1f) g[k] = (s < 1.2f ? std::max(std::min(.24f, .10f / (1.f - std::min(.8f, .8f * s))), .16f * M) : .16f * M) * (p.sec[k] > 0.f ? 1.f - .85f * Dur(h[k] + p.banc[k], int(p.sec[k])) : 1.f) * (.25f * (h[k - 1] + h[k + 1] + h[k - n] + h[k + n]) - h[k]) * p.tient[k] * rampe; }
	for (size_t k = 0; k < h.size(); ++k) h[k] += g[k];
}

/** L'eau qui suit la grille laisse des cotes d'une ou deux cases de large. On lisse, puis on rend aux formes plus larges ce qu'elles ont perdu (Taubin 1995). */
inline void Lime(Bassin& B, const Pays& p, int fois)
{
	const int n = B.n; std::vector<float> z; for (int t = 0; t < 2 * fois; ++t) { z = B.h; const float w = t & 1 ? -.53f : .50f; for (int j = 1; j < n - 1; ++j) for (int i = 1; i < n - 1; ++i) { const int k = j * n + i; if (!p.puits[k]) B.h[k] += w * p.tient[k] * (.15f * (z[k - 1] + z[k + 1] + z[k - n] + z[k + n]) + .10f * (z[k - n - 1] + z[k - n + 1] + z[k + n - 1] + z[k + n + 1]) - z[k]); } }
}

/** Rend au pays son altitude moyenne sur quelques kilometres : les montagnes se soulevent a mesure qu'on les creuse. */
inline void Souleve(Bassin& B, const Pays& p, float part, float rayon = 1900.f)
{
	std::vector<float> d(B.h.size()); for (size_t i = 0; i < d.size(); ++i) d[i] = p.h0[i] - B.h[i]; Flou(d, B.n, int(rayon / B.pas)); for (size_t i = 0; i < d.size(); ++i) if (!p.puits[i]) B.h[i] += part * d[i] * p.tient[i];
}

/** Passe a une grille deux fois plus fine, avec un peu de desordre a cette taille. */
inline void Double(const std::vector<float>& a, int n, std::vector<float>& b, float bruit, uint32_t s)
{
	const int m = 2 * n; b.resize(size_t(m) * m); for (int j = 0; j < m; ++j) for (int i = 0; i < m; ++i) { const int p = i / 2, q = j / 2, P = std::min(std::max(p + (i & 1 ? 1 : -1), 0), n - 1), Q = std::min(std::max(q + (j & 1 ? 1 : -1), 0), n - 1); const float u = a[size_t(q) * n + p], v = a[size_t(q) * n + P], w = a[size_t(Q) * n + p], x = a[size_t(Q) * n + P], g = std::fabs(u - v) + std::fabs(u - w); b[size_t(j) * m + i] = .5625f * u + .1875f * (v + w) + .0625f * x + bruit * g * Bruit(i * .31, j * .31, s).v; }
}

/** Lit a aux endroits U, V (en cases) : une courbe cubique, sans depasser les quatre points autour. */
inline std::vector<float> Lit(const std::vector<float>& a, int n, const std::vector<float>& U, const std::vector<float>& V)
{
	std::vector<float> b(U.size()); auto P = [](float t, float* w) { w[0] = .5f * t * (t * (2.f - t) - 1.f); w[1] = .5f * (t * t * (3.f * t - 5.f) + 2.f); w[2] = .5f * t * (t * (4.f - 3.f * t) + 1.f); w[3] = .5f * t * t * (t - 1.f); };
	for (size_t k = 0; k < b.size(); ++k)
	{
		const int p = std::min(int(U[k]), n - 2), q = std::min(int(V[k]), n - 2); float w[4], z[4], r = 0.f; P(U[k] - p, w); P(V[k] - q, z); for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i) r += z[j] * w[i] * a[size_t(std::min(std::max(q + j - 1, 0), n - 1)) * n + std::min(std::max(p + i - 1, 0), n - 1)];
		const float* c = &a[size_t(q) * n + p]; b[k] = Borne(r, std::min({ c[0], c[1], c[n], c[n + 1] }), std::max({ c[0], c[1], c[n], c[n + 1] }));
	}
	return b;
}

/** La largeur (m) d'un glacier ou il passe q m3 de glace par an. */
inline float Largeur(float q) { return Borne(3.1f * std::pow(q, .35f), 60.f, 3000.f); }
/** Combien il passe de glace en chaque point (m3/an) : la neige gagnee au-dessus de la limite, plus bas sur les versants a l'ombre, descend la pente, puis fond sur toute la largeur du glacier. s : le dessus ; plus : de combien la limite des neiges etait plus bas ; entre : ce qui vient d'ailleurs. Il faut B.Coule d'abord. */
inline void Glisse(const Bassin& B, const Pays& p, const std::vector<float>& s, float plus, const std::vector<float>& entre, std::vector<float>& q)
{
	const int n = B.n, e = std::max(1, int(200.f / B.pas)); const float a = B.pas; q = entre;
	for (size_t k = B.ordre.size(); k--;)
	{
		const int i = B.ordre[k], x = i % n, y = i / n; const float d = -1.f / (2.f * e * a), ombre = x < e || y < e || x >= n - e || y >= n - e ? 0.f : Borne(2.5f * d * ((s[i + e] - s[i - e]) * p.pole[0] + (s[i + e * n] - s[i - e * n]) * p.pole[1]), -1.f, 1.f), b = Borne((s[i] - p.neige[i] + plus + 200.f * ombre) * .006f, -10.f, .5f * std::min(p.pluie[i], 4.f)) * a;
		q[i] = std::max(0.f, q[i] + b * (b > 0.f ? a : std::max(a, Largeur(q[i])))); if (B.vers[i] != i) q[B.vers[i]] += q[i];
	}
}

/** Le dernier age de glace : la limite des neiges etait mille metres plus bas (Porter 2001). Chaque glacier a creuse son auge, d'autant plus profonde qu'il etait gros : les petites vallees restent perchees au-dessus de la grande. */
inline void Auge(Bassin& B, const Pays& p, const std::vector<float>& entre)
{
	const int n = B.n; const float a = B.pas, MIN = 6e5f; std::vector<float>& h = B.h; B.Coule(h, p.puits, 90); std::vector<float> q, z = h, bas = h; Glisse(B, p, h, 1000.f, entre, q); std::vector<int> amont(h.size(), -1);
	for (int i : B.ordre) if (const int r = B.vers[i]; amont[r] < 0 || q[i] > q[amont[r]]) amont[r] = i;
	for (int i : B.ordre)
	{
		if (q[i] < MIN) continue; const int r = B.vers[i]; z[i] = h[i] - 45.f * std::pow(q[i] * 1e-6f, .33f) * Mele(1.4f, .6f, p.dur[i]);
		if (amont[r] == i && q[r] >= MIN) z[i] = Borne(z[i], z[r] - .006f * B.Loin(i, r), z[r] + Borne(.5f * std::pow(q[i] * 1e-6f, -.35f), .03f, .6f) * B.Loin(i, r));
	}
	for (int t = 0; t < 4; ++t) { const std::vector<float> y = z; for (int i : B.ordre) if (const int r = B.vers[i], m = amont[i]; q[i] >= MIN && amont[r] == i && q[r] >= MIN && m >= 0 && q[m] >= MIN) z[i] = .5f * y[i] + .25f * (y[r] + y[m]); }
	for (int i : B.ordre)
	{
		if (q[i] < MIN) continue; const float d = .55f * Largeur(q[i]), haut = .5f * d; const int m = int(d / a), X = i % n, Y = i / n;
		for (int y = std::max(-m, 1 - Y); y <= std::min(m, n - 2 - Y); ++y) for (int x = std::max(-m, 1 - X); x <= std::min(m, n - 2 - X); ++x) if (const float r = std::hypot(float(x), float(y)) * a / d; r <= 1.f) { const int c = i + y * n + x; bas[c] = std::min(bas[c], z[i] + haut * std::pow(r, 2.4f)); }
	}
	for (size_t i = 0; i < h.size(); ++i) if (!p.puits[i]) h[i] = Mele(h[i], bas[i], p.tient[i]);
}

/** Les glaciers d'aujourd'hui : leur epaisseur (m). La glace coule des que le poids le demande : plus le dessus est plat, plus elle est epaisse (Nye 1951). On remonte du front vers les sommets ; d'une rive a l'autre, le dessus est a niveau. */
inline std::vector<float> Gele(Bassin& B, const Pays& p, const std::vector<float>& entre)
{
	const int n = B.n, D[8] = { 1, n + 1, n, n - 1, -1, -n - 1, -n, 1 - n }; const std::vector<float>& h = B.h; std::vector<float> g(h.size(), 0.f), s = h, q, gros, loin, lit = h; Flou(lit, n, int(200.f / B.pas)); std::vector<uint8_t> glace; std::vector<std::pair<float, int32_t>> tas; const auto Plus = [](const std::pair<float, int32_t>& a, const std::pair<float, int32_t>& b) { return a.first > b.first; };
	for (int tour = 0; tour < 2; ++tour)
	{
		B.Coule(s, p.puits, 2000u + tour); Glisse(B, p, s, 0.f, entre, q); gros = q; for (size_t k = B.ordre.size(); k--;) { const int i = B.ordre[k], r = B.vers[i]; if (q[i] > 0.f && q[r] > 0.f) gros[r] = std::max(gros[r], gros[i]); }
		glace.assign(h.size(), 0); s.assign(h.size(), 1e9f); loin.assign(h.size(), 0.f); tas.clear();      // glace : 1, elle y coule ; 2, de la on va vers elle ; 0, rien
		for (int i : B.ordre) { const int r = B.vers[i]; glace[i] = q[i] <= 0.f ? (glace[r] ? 2 : 0) : glace[r] == 1 || gros[i] > 4e5f; }
		for (int fois = 0; fois < 2; ++fois)      // d'abord les glaciers qui descendent le plus bas, puis ceux qui s'arretent au-dessus d'eux
		{
			for (int i : B.ordre) if (const int r = B.vers[i]; glace[i] == 1 && glace[r] != 1 && (fois ? s[i] > 1e8f : !glace[r])) { s[i] = lit[i] + 8.f; tas.push_back({ s[i], i }); }
			std::make_heap(tas.begin(), tas.end(), Plus);
			while (!tas.empty())
			{
				std::pop_heap(tas.begin(), tas.end(), Plus); const auto [e, i] = tas.back(); tas.pop_back(); if (e > s[i]) continue; const int x = i % n, y = i / n; if (x < 1 || y < 1 || x > n - 2 || y > n - 2) continue;
				for (int k = 0; k < 8; ++k)
				{
					const int j = i + D[k]; if (!glace[j] || p.puits[j]) continue; const float L = B.pas * (k & 1 ? 1.4142136f : 1.f); float v = e, d = 0.f; if (glace[j] == 2) { d = loin[i] + L; if (v - .12f * d < h[j] + 1.f) continue; } else { const float b = e - .12f * loin[i], u = b - lit[j]; v = .5f * (b + lit[j] + std::sqrt(u * u + 56.f * L)); }
					if (v < s[j]) { s[j] = v; loin[j] = d; tas.push_back({ v, j }); std::push_heap(tas.begin(), tas.end(), Plus); }
				}
			}
			if (!fois) for (size_t i = 0; i < s.size(); ++i) if (s[i] < 1e8f) glace[i] = 0;
		}
		for (size_t i = 0; i < s.size(); ++i) { s[i] -= .12f * loin[i]; if (s[i] > 1e8f || s[i] < h[i]) s[i] = h[i]; g[i] = s[i] - h[i]; }
	}
	for (int tour = 0; tour < 12; ++tour) { q = s; for (int j = 1; j < n - 1; ++j) for (int i = 1; i < n - 1; ++i) { const int k = j * n + i; if (g[k] > 0.f) s[k] = std::max(h[k], .5f * q[k] + .125f * (q[k - 1] + q[k + 1] + q[k - n] + q[k + n])); } }
	for (int j = 1; j < n - 1; ++j) for (int i = 1; i < n - 1; ++i) { const int k = j * n + i; const float raide = std::hypot(h[k + 1] - h[k - 1], h[k + n] - h[k - n]) / (2.f * B.pas); g[k] = (s[k] - h[k]) * (1.f - Lisse(.75f, 1.15f, raide) * (1.f - Lisse(12.f, 30.f, s[k] - h[k]))); }      // trop raide, elle tombe : la roche affleure, sans fosse au bord de la glace
	for (size_t k = 0; k < s.size(); ++k) if (!p.puits[k] && s[k] > h[k]) B.h[k] = s[k] - g[k]; return g;
}

/** Un grand carreau, de 156 km de cote : les fleuves, les grandes vallees et les grands sommets, que la carte a 5 km ne montre pas. Il garde l'altitude moyenne de la carte sur douze kilometres, et ou passent les rivieres. Creuse a 520 m, garde a 260. */
inline std::shared_ptr<const Carreau> Etend(const Carte& C, int f, int I, int J, const std::atomic<bool>* Assez = nullptr)
{
	constexpr int b = 64, n = Carreau::N / 2 + 2 * b; constexpr double pas = 16. * Carreau::PAS; const double x0 = -Pi / 4. * R + I * 8. * Carreau::COTE_M - b * pas, y0 = -Pi / 4. * R + J * 8. * Carreau::COTE_M - b * pas; const uint32_t s = uint32_t(100 * f + 7); const int r = int(6000. / pas);
	static const float FOND[5] = { .73f, 1.34f, 1.83f, 2.13f, 2.2f };      // de combien (km) une riviere coule sous la moyenne du pays, pour une pente moyenne de 1, des bassins de 8 km2 a ceux de 2000
	Bassin B(n, float(pas)); B.Tord(x0, y0, s, 15000.); const Pays p = Releve(C, f, x0, y0, n, float(pas), nullptr, &B); B.ox = I * (n - 2 * b) + 65536; B.oy = J * (n - 2 * b) + 65536; std::vector<float> m = p.h0, d(m.size()); Flou(m, n, r); bool un = true;
	for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) { const size_t k = size_t(j) * n + i; const double x = x0 + (i + .5) * pas + B.dx[k], y = y0 + (j + .5) * pas + B.dy[k]; B.h[k] = p.puits[k] ? p.h0[k] : std::max(1.f, p.h0[k] + 1000.f * p.raide[k] * (1.1f * Bruit(x / 11000., y / 11000., s + 900).v + .6f * Bruit(x / 4300., y / 4300., s + 902).v + .3f * Bruit(x / 1500., y / 1500., s + 901).v)); }
	if (!Etage(B, p, 1.25f, m, std::vector<float>(m.size(), 0.f), 60.f, 10, [&](const std::vector<float>& z, std::vector<float>& F)
	{
		if (Assez && *Assez) return false; if (!un) { for (size_t k = 0; k < d.size(); ++k) d[k] = p.h0[k] - z[k]; Flou(d, n, r); for (size_t k = 0; k < d.size(); ++k) m[k] += .5f * d[k]; } un = false;
		for (size_t k = 0; k < d.size(); ++k) { const float u = Borne(std::log2(B.q[k] * .125f) * .5f, 0.f, 3.999f); F[k] = m[k] - 1000.f * p.raide[k] * Mele(FOND[int(u)], FOND[int(u) + 1], u - int(u)); } return true;
	})) return nullptr;
	auto c = std::make_shared<Carreau>(); std::vector<float> U, V; B.Retrouve(U, V); const std::vector<float> h = Lit(B.h, n, U, V), rien(h.size(), 0.f); c->Pose(h, rien, rien, 2 * n); constexpr int M = Carreau::M, e = n - M / 2; c->lac.resize(3 * M * M); std::vector<float> q[3] = { B.q }; for (int a = 0; a < 2; ++a) Glisse(B, p, B.h, a ? 0.f : 1000.f, std::vector<float>(B.h.size(), 0.f), q[1 + a]); for (int a = 0; a < 3; ++a) for (int j = 0; j < M; ++j) for (int i = 0; i < M; ++i) { const size_t k = size_t(j + e) * 2 * n + i + e; c->lac[(a * M + j) * M + i] = q[a][size_t(V[k] + .5f) * n + size_t(U[k] + .5f)]; } return c;      // lac : ici, le bassin (km2), puis la glace qui passe (m3/an), au dernier age de glace et aujourd'hui
}

/** Les cones d'eboulis : ce qui tombe d'une paroi s'entasse a son pied, a 34 degres et sur 45 m au plus, surtout sous les couloirs, et recouvre ce qui est plus bas. Un dome, sans fracture, n'en donne pas. Rend l'epaisseur (m). Il faut B.Coule d'abord. */
inline std::vector<float> Eboule(const Bassin& B, const Pays& p, const std::vector<float>& glace, float paroi = 40.f, float part = .30f, float epais = 45.f)      // paroi : la hauteur (m) a partir de laquelle il en tombe assez
{
	const float aire = B.pas * B.pas / 1085.f; const int n = B.n, D[8] = { 1, n + 1, n, n - 1, -1, -n - 1, -n, 1 - n }; const std::vector<float>& h = B.h; std::vector<float> haut(h.size(), 0.f), tas(h), monte(h.size(), 1.f);      // haut : hauteur de paroi au-dessus ; monte : cases dont les pierres arrivent ici
	for (size_t k = B.ordre.size(); k--;)
	{
		const int i = B.ordre[k]; monte[B.vers[i]] += B.vers[i] != i ? monte[i] : 0.f; if (glace[i] > 1.f) continue; float raide = 0.f; for (int q = 0; q < 8; ++q) raide = std::max(raide, (h[i] - h[i + D[q]]) / (B.pas * (q & 1 ? 1.4142136f : 1.f)));
		if (raide < .95f && haut[i] > paroi) tas[i] = std::max(tas[i], h[i] + std::min(part * haut[i], epais) * (.25f + .75f * Lisse(3.f, 22.f, monte[i] * aire)));
		for (int q = 0; q < 8; ++q) { const int j = i + D[q]; if (h[j] >= h[i]) continue; const float L = B.pas * (q & 1 ? 1.4142136f : 1.f); if (raide >= .95f && h[i] - h[j] > .9f * L && p.massif[i] < .3f) haut[j] = std::max(haut[j], haut[i] + h[i] - h[j]); if (tas[i] > h[i]) tas[j] = std::max(tas[j], std::min(tas[i] - .67f * L, h[j] + epais)); }
	}
	for (size_t i = 0; i < h.size(); ++i) tas[i] = glace[i] > 1.f ? h[i] : tas[i]; const std::vector<float> sol = tas;
	for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) { const int k = j * n + i, a = j ? n : 0, b = j < n - 1 ? n : 0, c = i ? 1 : 0, d = i < n - 1 ? 1 : 0; tas[k] = (sol[k] - h[k]) * (1.f - Lisse(.80f, 1.f, std::hypot(sol[k + d] - sol[k - c], sol[k + b] - sol[k - a]) / (2.f * B.pas))); } Flou(tas, n, 1);      // rien ne tient sur une paroi
	std::vector<float> plus(h.size(), 1e9f); for (size_t i = 0; i < h.size(); ++i) if (glace[i] > 1.f) plus[i] = 0.f; for (int i : B.ordre) if (glace[i] <= 1.f) { plus[i] = plus[B.vers[i]] + 5.f; tas[i] = std::min(tas[i], plus[i]); } return tas;      // au bord d'un glacier, la glace emporte les pierres
}

/** Les lacs dans les cuvettes, et les rivieres qui en sortent, avec leur debit. entre : les bassins (km2) des rivieres qui viennent d'ailleurs. */
inline void Arrose(Bassin& B, const Pays& p, const std::vector<float>& glace, const std::vector<float>& entre, Carreau& r)
{
	constexpr int M = Carreau::M; const int n = B.n, b = (n - M) / 2, D[8] = { 1, n + 1, n, n - 1, -1, -n - 1, -n, 1 - n }; std::vector<float>& h = B.h; std::vector<float> dessus = h; for (size_t i = 0; i < h.size(); ++i) dessus[i] += glace[i];
	B.Coule(dessus, p.puits, 301); std::vector<float> niveau(h.size(), -1e9f), Q(h.size()); std::vector<uint8_t> vu(h.size(), 0); std::vector<int> t;
	for (int i0 = 0; i0 < n * n; ++i0)
	{
		if (vu[i0] || B.plein[i0] - dessus[i0] < .05f) continue; t.assign(1, i0); vu[i0] = 1; float bas = B.plein[i0], fond = 0.f; bool gele = false;
		for (size_t k = 0; k < t.size(); ++k) { const int i = t[k]; bas = std::min(bas, B.plein[i]); fond = std::max(fond, B.plein[i] - h[i]); gele |= glace[i] > 1.f; for (int d : D) if (const int j = i + d; !vu[j] && B.plein[j] - dessus[j] >= .05f && std::fabs(B.plein[j] - B.plein[i]) < .5f) { vu[j] = 1; t.push_back(j); } }
		const bool lac = !gele && fond > 3.f && t.size() > 14; for (int i : t) { if (lac) niveau[i] = bas; else if (!gele) h[i] = B.plein[i]; }      // les petits creux se comblent
	}
	for (int i = 0; i < n * n; ++i) Q[i] = (B.pas * B.pas + 1e6f * entre[i]) * p.lame[i] / 3.156e7f; for (size_t k = B.ordre.size(); k--;) { const int i = B.ordre[k]; if (B.vers[i] != i) Q[B.vers[i]] += Q[i]; }
	B.Bassine(entre); const float maitre = .3f * *std::max_element(B.q.begin(), B.q.end()); constexpr int C = 150; for (int J = 0; J < n / C; ++J) for (int I = 0; I < n / C; ++I) { int k = J * C * n + I * C; for (int y = 0; y < C; ++y) for (int x = 0; x < C; ++x) { const int i = (J * C + y) * n + I * C + x; if (Q[i] > Q[k]) k = i; } if (p.fleuve[k] > 3.f && B.q[k] > maitre) Q[k] = std::max(Q[k], p.fleuve[k]); }      // un fleuve vient de plus loin que les grands carreaux : la carte donne son debit, au plus gros cours d'eau d'ici ; pas au ruisseau d'un versant voisin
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

/** L'eau depose ce qu'elle a arrache : les graviers remplissent le fond des vallees, la ou elles descendent doucement ; un torrent qui y debouche batit un cone, d'autant plus raide que son bassin est petit. Il faut B.Coule d'abord, et les bassins (km2) dans B.q. */
inline void Comble(Bassin& B, const Pays& p, const std::vector<float>& glace, const std::vector<float>& raide, double x0, double y0, uint32_t s)      // raide : la pente moyenne du pays, sur la grille quatre fois plus large
{
	const int n = B.n, D[8] = { 1, n + 1, n, n - 1, -1, -n - 1, -n, 1 - n }; std::vector<float>& h = B.h; std::vector<float> z(h.size(), -1e9f), cone(h.size(), 0.f); std::vector<std::pair<float, int32_t>> tas;
	for (int i : B.ordre)
	{
		const int r = B.vers[i]; if (p.puits[i] || glace[i] > 1.f) continue; const float L = B.Loin(i, r), A = B.q[i]; const double x = x0 + (i % n) * double(B.pas), y = y0 + (i / n) * double(B.pas); const bool creux = B.plein[i] - h[i] > 1.f;
		const float haut = 30.f * std::min(1.f, raide[size_t(i / n / 4) * (n / 4) + i % n / 4] / .25f); float e = A > 8.f ? -1e9f : std::min(h[i] + 1.5f * haut, z[r] + (A < .15f ? .012f : Borne(.07f * std::pow(A, -.4f), .006f, .25f)) * L);
		if (const float k = Lisse(.7f, 12.f, A); k > 0.f && !creux) e = std::max(e, std::min(B.plein[i] + k * haut * (.55f + .9f * Bruit(x / 3000., y / 3000., s + 920).v), std::max(z[r], h[r]) + .035f * L));
		if (e > h[i]) { z[i] = e; if (A > .15f && A < 8.f && z[r] > -1e8f) { cone[i] = Borne(.07f * std::pow(A, -.4f), .03f, .25f); tas.push_back({ e, i }); } }
	}
	for (size_t i = 0; i < h.size(); ++i) z[i] = std::max(z[i], h[i]);
	std::make_heap(tas.begin(), tas.end()); while (!tas.empty())      // le cone s'etale de chaque cote du torrent
	{
		std::pop_heap(tas.begin(), tas.end()); const auto [e, i] = tas.back(); tas.pop_back(); const int x = i % n, y = i / n; if (e < z[i] || x < 1 || y < 1 || x > n - 2 || y > n - 2) continue;
		for (int k = 0; k < 8; ++k) { const int j = i + D[k]; if (const float v = e - cone[i] * B.pas * (k & 1 ? 1.4142136f : 1.f); v > z[j] + .01f && v < h[j] + 30.f && !p.puits[j] && glace[j] <= 1.f) { z[j] = v; cone[j] = cone[i]; tas.push_back({ v, j }); std::push_heap(tas.begin(), tas.end()); } }
	}
	for (int t = 0; t < 6; ++t) { const std::vector<float> q = z; for (int j = 1; j < n - 1; ++j) for (int i = 1; i < n - 1; ++i) { const int k = j * n + i; if (q[k] > h[k] + .01f) z[k] = std::max(h[k], .5f * q[k] + .125f * (q[k - 1] + q[k + 1] + q[k - n] + q[k + n])); } }
	h = z;
}

/** Pres des neiges, le gel ouvre les fractures debout du granite et de ses cousins : des couloirs dans les parois, des breches dans les cretes, et entre elles des aiguilles. */
inline void Aiguise(Bassin& B, const Pays& p, const std::vector<float>& glace, double x0, double y0, uint32_t s)
{
	const int n = B.n; B.Coule(B.h, p.puits, 199); const std::vector<float> h = B.h; std::vector<float> pied(h.size(), -1e9f); for (int k : B.ordre)      // du pied vers la crete : un couloir ne descend pas plus bas que ce qu'il a dessous. pied : la glace au bas de la paroi ; une petite arete qui en sort a peine reste entiere
	{
		const int i = k % n, j = k / n; pied[k] = glace[k] > 1.f ? h[k] : pied[B.vers[k]]; if (i < 1 || j < 1 || i > n - 2 || j > n - 2) continue; const float fort = p.debout[k] * p.tient[k] * Lisse(-1300.f, -500.f, h[k] - p.neige[k]) * Lisse(40.f, 200.f, h[k] - pied[k]) * Lisse(.35f, .85f, std::hypot(h[k + 1] - h[k - 1], h[k + n] - h[k - n]) / (2.f * B.pas)); if (fort < .02f) continue;
		const double x = x0 + (i + .5) * B.pas, y = y0 + (j + .5) * B.pas; double X, Y; Fractures(x, y, s, X, Y); float cede = 0.f; for (int e = 0; e < 2; ++e)      // les memes directions qu'a 4 m (Affine)
		{
			const double a = 1.15 * e; const float L = e ? 340.f : 480.f; const double d = (X * std::cos(a) + Y * std::sin(a)) / L + .5 * Bruit(x / 1100., y / 1100., s + 281 + e).v + .10 * Bruit(x / 210., y / 210., s + 283 + e).v; cede = std::max(cede, (1.f - Lisse(20.f, 80.f, float(std::fabs(d - std::floor(d) - .5) * L))) * (.3f + .7f * Sort(int(std::floor(d)), e, s + 285)));
		}
		B.h[k] = std::min(h[k], std::max(h[k] - 110.f * fort * cede, B.h[B.vers[k]] + .25f * B.pas));
	}
}

/** Calcule un carreau : 250, puis 500, puis 1000 points de cote, avec six kilometres de plus tout autour pour que les bords n'y soient pour rien. Il part des grands carreaux, qui doivent etre la. Rien si l'on a dit Assez en route. */
inline std::shared_ptr<const Carreau> Taille_(const Terrain& T, int f, int I, int J, const std::atomic<bool>* Assez = nullptr)
{
	constexpr int BORD = 200, n = Carreau::N + 2 * BORD, QUART = n / 4; const Carte& C = T.C; const float pas = float(Carreau::PAS); const double x0 = -Pi / 4. * R + I * Carreau::COTE_M - BORD * Carreau::PAS, y0 = -Pi / 4. * R + J * Carreau::COTE_M - BORD * Carreau::PAS; const uint32_t s = uint32_t(100 * f + 7);
	const std::vector<Volcan> V = Volcans(C, f, x0, y0, n * Carreau::PAS); auto Place = [I, J](Bassin& B, int q) { B.ox = (I * Carreau::N - BORD) / q + 65536 * 8 / q; B.oy = (J * Carreau::N - BORD) / q + 65536 * 8 / q; };
	Bassin A(QUART, 4.f * pas); A.Tord(x0, y0, s + 20, 3200.); Place(A, 4); Pays p = Releve(C, f, x0, y0, QUART, 4.f * pas, &T, &A); std::vector<float> entre(p.h0.size(), 0.f), glace[2] = { entre, entre }; p.palier = entre; constexpr float GRAND = 8.f;
	for (int j = 0; j < QUART; ++j) for (int i = 0; i < QUART; ++i)
	{
		const size_t k = size_t(j) * QUART + i; const double x = x0 + (i + .5) * 4. * pas + A.dx[k], y = y0 + (j + .5) * 4. * pas + A.dy[k]; p.palier[k] = Lisse(.12f, .22f, Bruit(x / 5200., y / 5200., s + 914).v); p.tenue[k] *= 1.f + .8f * Bruit(x / 900., y / 900., s + 913).v; A.h[k] = p.puits[k] ? p.h0[k] : p.h0[k] + 300.f * p.raide[k] * (Bruit(x / 1900., y / 1900., s + 903).v + .5f * Bruit(x / 800., y / 800., s + 904).v);
		if (std::min({ i, j, QUART - 1 - i, QUART - 1 - j }) != 1 || p.aire[k] < .35f * GRAND) continue; bool bas = true; for (int v = std::max(1, j - 3); v <= std::min(QUART - 2, j + 3); ++v) for (int u = std::max(1, i - 3); u <= std::min(QUART - 2, i + 3); ++u) if (std::min({ u, v, QUART - 1 - u, QUART - 1 - v }) == 1) bas = bas && p.h0[size_t(v) * QUART + u] >= p.h0[k]; if (bas) { entre[k] = p.aire[k]; for (int a = 0; a < 2; ++a) glace[a][k] = p.glacier[a][k]; }      // une riviere entre ici : elle vient de plus loin
	}
	if (!Etage(A, p, 1.2f, p.h0, entre, GRAND, 8, [Assez](const std::vector<float>&, std::vector<float>&) { return !(Assez && *Assez); })) return nullptr;
	const std::vector<float> raide = p.raide; Auge(A, p, glace[0]); A.Coule(A.h, p.puits, 91); A.Bassine(entre); std::vector<uint8_t> eaux(A.h.size(), 0);      // 1, une cuvette comblee ; 2, un lac
	std::vector<int32_t> lac_(A.h.size(), 0), taille(A.h.size(), 0); for (int i : A.ordre) if (A.plein[i] - A.h[i] > 1.f) { const int r = A.vers[i]; lac_[i] = eaux[r] ? lac_[r] : i; ++taille[lac_[i]]; eaux[i] = eaux[r] ? eaux[r] : A.q[i] > 10.f * (.3f + 1.7f * Sort(i % QUART + A.ox, i / QUART + A.oy, s)) ? 1 : 2; if (eaux[i] == 1) A.h[i] = A.plein[i]; }      // une grosse riviere a deja rempli sa cuvette ; une petite, pas encore : un lac
	for (size_t k = 0; k < eaux.size(); ++k) if (eaux[k] == 2) A.h[k] = std::max(A.h[k], A.plein[k] - 15.f - .06f * A.pas * std::sqrt(float(taille[lac_[k]])));      // un petit lac n'est jamais un puits : 75 m au plus pour un kilometre carre
	auto Venu = [](const std::vector<float>& v, int fois) { const int m = QUART * fois; std::vector<float> w(size_t(m) * m, 0.f); for (int j = 0; j < QUART; ++j) for (int i = 0; i < QUART; ++i) if (v[size_t(j) * QUART + i] > 0.f) w[size_t(fois * j + fois / 2) * m + fois * i + fois / 2] = v[size_t(j) * QUART + i]; return w; };      // les memes entrees, sur une grille plus fine
	p = Releve(C, f, x0, y0, n / 2, 2.f * pas, &T); Bassin B(n / 2, 2.f * pas); Place(B, 2); { std::vector<float> u, v; A.Retrouve(u, v); B.h = Lit(A.h, QUART, u, v); B.Coule(B.h, p.puits, 92); for (size_t k = 0; k < u.size(); ++k) if (eaux[size_t(v[k] + .5f) * QUART + size_t(u[k] + .5f)] == 2) p.tient[k] = 0.f; else if (!p.puits[k]) B.h[k] = std::max(B.h[k], B.plein[k]); }      // en redressant la grille, une gorge etroite se bouche par endroits : ce ne sont pas des lacs
	for (int t = 0; t < 2; ++t) { if (Assez && *Assez) return nullptr; Creuse(B, p, 8000.f, 100 + t); }
	Souleve(B, p, 1.f, 3000.f);
	for (const Volcan& v : V) if (v.base <= 0.f)      // un grand volcan se dresse sur un pays deja use : un cone concave, 33 degres en haut, presque plat en bas
	{
		const double q = 2. * pas; const float H = v.haut + std::min(v.haut, 900.f), bas = C.Lis(Direction(f, v.x / R, v.y / R)).h - v.haut, large = 1.55f * H;
		for (int j = 0; j < n / 2; ++j) for (int i = 0; i < n / 2; ++i) { const double X = x0 + (i + .5) * q, Y = y0 + (j + .5) * q; const float d = float(std::hypot(X - v.x, Y - v.y)) * (1.f + .12f * Bruit(X / 1900., Y / 1900., s + 411).v); float& h = B.h[size_t(j) * (n / 2) + i]; if (d > 9000.f || p.puits[size_t(j) * (n / 2) + i]) continue; const float e = bas + H * std::exp(-d / large) * (1.f - Lisse(6000.f, 9000.f, d)), k = 90.f, t = Borne(.5f + .5f * (e - h) / k, 0.f, 1.f); h = Mele(h, e, t) + k * t * (1.f - t); }
	}
	const std::vector<float> g = Gele(B, p, Venu(glace[1], 2)); B.Coule(B.h, p.puits, 90); std::vector<float> lac(B.h.size()), dessus = B.h; for (size_t k = 0; k < g.size(); ++k) { lac[k] = g[k] < 1.f ? std::max(0.f, B.plein[k] - B.h[k]) : 0.f; dessus[k] += g[k]; }
	p = Releve(C, f, x0, y0, n, pas, &T); Bassin D(n, pas); Place(D, 1); Double(B.h, n / 2, D.h, .35f, s + 301); std::vector<float> G, creux;
	Double(g, n / 2, G, 0.f, 0); Double(lac, n / 2, creux, 0.f, 0); for (size_t k = 0; k < G.size(); ++k) p.tient[k] *= (1.f - Lisse(2.f, 10.f, G[k])) * (creux[k] > 2.f ? 0.f : 1.f);      // le fond des cuvettes ne se comble pas
	const std::vector<float> lit = D.h; std::vector<float> lisse; Double(dessus, n / 2, lisse, 0.f, 0); for (size_t k = 0; k < G.size(); ++k) if (G[k] > 1.f) { D.h[k] = std::max(D.h[k], lisse[k]); p.pluie[k] = -5.f; }      // l'eau des parois s'arrete sur la glace et s'y perd, sinon elle creuse un fosse tout autour
	Aiguise(D, p, G, x0, y0, s); for (int t = 0; t < 2; ++t) { if (Assez && *Assez) return nullptr; Creuse(D, p, 5000.f, 200 + t); }
	Lime(D, p, 3); for (size_t k = 0; k < G.size(); ++k) if (G[k] > 1.f) { D.h[k] = lit[k]; G[k] = std::max(0.f, lisse[k] - lit[k]); } else G[k] = 0.f;
	std::vector<float> cendre(D.h.size(), 0.f); for (const Volcan& v : V)      // apres l'erosion : ces cones sont jeunes. L'eau s'infiltre au fond du cratere : un puits
	{
		const double X = (v.x - x0) / pas, Y = (v.y - y0) / pas; const float Rm = (v.base > 0.f ? 1.3f * v.base : v.bouche) / pas + 1.f; float bord = -1e9f; if (X > 2. && Y > 2. && X < n - 2. && Y < n - 2.) p.puits[size_t(Y) * n + size_t(X)] = 1; const int i0 = std::max(1, int(X - Rm)), i1 = std::min(n - 2, int(X + Rm)), j0 = std::max(1, int(Y - Rm)), j1 = std::min(n - 2, int(Y + Rm));
		if (v.base <= 0.f) for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) if (std::hypot(i + .5 - X, j + .5 - Y) * pas < v.bouche) bord = std::max(bord, D.h[size_t(j) * n + i]);
		float m = 0.f, mx = 0.f, my = 0.f, xx = 1e-6f; int nb = 0; if (v.base > 0.f) for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i) { const float a = float(i + .5 - X), b = float(j + .5 - Y), h = D.h[size_t(j) * n + i]; m += h; mx += a * h; my += b * h; xx += a * a; ++nb; }
		if (v.base > 0.f) { if (nb < 30 || i0 < 2 || j0 < 2 || i1 > n - 3 || j1 > n - 3) continue; m /= nb; mx /= xx; my /= xx; if (std::hypot(mx, my) > .30f * pas || m < 5.f) continue; }      // le pays dessous, en moyenne : un cone de scories ensevelit les bosses, et ne tient pas sur une pente raide
		for (int j = j0; j <= j1; ++j) for (int i = i0; i <= i1; ++i)
		{
			const size_t k = size_t(j) * n + i; if (G[k] > 1.f || D.h[k] <= 0.f) continue; const double u = (i + .5 - X) * pas, w = (j + .5 - Y) * pas; const float d = float(std::hypot(u, w)) * (1.f + .14f * Bruit(1.4 * u / (std::hypot(u, w) + 1.) + .37 * v.x, 1.4 * w / (std::hypot(u, w) + 1.), s + 410).v), q = d / v.bouche, creux_ = 1.f - q * q;
			if (v.base <= 0.f) { if (q < 1.f) D.h[k] = std::min(D.h[k], bord - .15f * v.bouche - .55f * v.bouche * creux_); continue; }      // le cratere d'un grand volcan : un puits dans son sommet
			const float z = d > v.base ? 0.f : q > 1.f ? v.haut * (v.base - d) / (v.base - v.bouche) : v.haut * (1.f - .5f * creux_); if (z > 0.f) D.h[k] = Mele(D.h[k], m + mx * float(i + .5 - X) + my * float(j + .5 - Y), Lisse(0.f, .25f * v.haut, z)) + z; cendre[k] = std::max(cendre[k], 6.f * Lisse(0.f, .12f * v.haut, z));
		}
	}
	D.Coule(D.h, p.puits, 300); const std::vector<float> venu = Venu(entre, 4); D.Bassine(venu);
	Comble(D, p, G, raide, x0, y0, s); std::vector<float> e = Eboule(D, p, G); for (size_t k = 0; k < e.size(); ++k) { D.h[k] += e[k]; e[k] = std::max(e[k], cendre[k]); }
	auto r = std::make_shared<Carreau>(); Arrose(D, p, G, venu, *r); r->Pose(D.h, G, e, n); return r;
}

/** Autour de celui qui marche, un etage de plus, a 4 m : huit carreaux fins par cote de carreau. L'eau, le gel et les pierres qui tombent reprennent le relief a 33 m, le long des fractures de la roche. Les montagnes restent a leur place, et l'eau a la sienne.
 *  Il faut que les carreaux a 33 m d'ici soient calcules. Un pays plat n'en a pas besoin : le carreau rendu est vide. */
inline std::shared_ptr<const Carreau> Affine(const Terrain& S, int f, int I, int J, const std::atomic<bool>* Assez = nullptr)
{
	constexpr int G = 150, n = Carreau::N + 2 * G, m = n / 2; constexpr double pas = Carreau::PAS / 8.; const double x0 = -Pi / 4. * R + I * Carreau::COTE_M / 8. - G * pas, y0 = -Pi / 4. * R + J * Carreau::COTE_M / 8. - G * pas; const uint32_t s = uint32_t(100 * f + 7); auto r = std::make_shared<Carreau>();
	Pays p; const size_t N = size_t(m) * m; for (auto* v : { &p.h0, &p.dur, &p.pluie, &p.banc, &p.tient, &p.massif, &p.sec, &p.neige, &p.lite }) v->resize(N); p.puits.assign(N, 0); std::vector<float> mouille(N); float bas = 1e9f, haut = -1e9f; const float q = float(2. * pas);
	std::vector<float> pente(N), nu(N), bosse(N), faille(N), couche(N), large; std::vector<int> roche(N);
	for (int j = 0; j < m; ++j)
	{
		if (Assez && *Assez) return nullptr;
		for (int i = 0; i < m; ++i)
		{
			const double x = x0 + (i + .5) * q, y = y0 + (j + .5) * q; const size_t k = size_t(j) * m + i; Lieu l = S.C.Lis(Direction(f, x / R, y / R)); const float neiges = LigneNeiges(l); float h = l.h, gx = 0.f, gy = 0.f; const float part = S.Creuse(f, x, y, l, q, h, gx, gy, false);
			l.massif = Massif(x, y, s, l) * (1.f - Lisse(-1100.f, -800.f, h - neiges)); const bool eau = h < 1.f || (l.lac > -1e8f && h < l.lac + .5f);
			p.tient[k] = part * (1.f - Lisse(.05f, .3f, l.glace)) * (1.f - l.lit) * (1.f - Lisse(2.f, 8.f, l.sable)) * (1.f - Lisse(.05f, .3f, l.bord)); p.puits[k] = eau; mouille[k] = eau || l.rive < 6.f || l.glace > .2f;
			p.h0[k] = h; pente[k] = std::hypot(gx, gy); nu[k] = 1.f - l.eboulis; roche[k] = l.roche; { const Taillant t = LeTaillant(l.roche); bosse[k] = t.bosse; faille[k] = t.faille; } p.pluie[k] = Borne(l.pluie, .3f, 4.f); p.massif[k] = l.massif; p.banc[k] = LIT[std::min<int>(l.roche, 40)] > 0.f ? float(Pendage(x, y, s, l.rude)) : -1e9f; p.sec[k] = Plateau(l) > .2f ? float(l.roche) + .9f * (1.f - Lisse(.35f, 1.3f, l.pluie)) : 0.f;
			couche[k] = p.lite[k] = Lite(l.roche) * Lisse(150.f, 400.f, l.rude); if (std::min(i, j) > G / 2 && std::max(i, j) < m - G / 2) { bas = std::min(bas, h); haut = std::max(haut, h); }
		}
	}
	if (haut - bas < 160.f) return r;
	Flou(mouille, m, 7); for (size_t k = 0; k < N; ++k) p.tient[k] *= 1.f - Lisse(0.f, .22f, mouille[k]);      // l'eau et la glace restent ou elles sont, et leurs rives aussi
	large = p.h0; Flou(large, m, 18); for (auto* v : { &bosse, &faille, &couche }) Flou(*v, m, 7);      // d'une roche a l'autre, pas de marche
	for (int j = 0; j < m; ++j) for (int i = 0; i < m; ++i)
	{
		const double x = x0 + (i + .5) * q, y = y0 + (j + .5) * q; const size_t k = size_t(j) * m + i; const Taillant t = LeTaillant(roche[k]); float& h = p.h0[k];
		// Cinq familles de fractures debout, de la plus large a la plus serree : la roche y cede, l'eau en fait des couloirs. ferme : 1 dans une paroi saine, 0 la ou la roche est broyee. Ce qui depasse du versant et ce qui est raide est plutot sain ; les creux se remplissent
		double X, Y; Fractures(x, y, s, X, Y); const float lu = float(X / 560. + .35 * Bruit(x / 170., y / 170., s + 277).v), lv = float(Y / 190. + .45 * Bruit(x / 170., y / 170., s + 278).v);
		const float sain = .62f + 1.5f * Bruit(lu, lv, s + 273).v + 1.1f * (pente[k] - .75f) + Borne((h - large[k]) / 45.f, -.7f, .7f), paroi = nu[k] * Lisse(0.f, 1.f, sain), ferme = nu[k] * Lisse(0.f, 1.f, sain + .5f * Bruit(x / 75., y / 75., s + 274).v); float cede = 0.f, pan = 0.f; for (int e = 0; e < 5; ++e)
		{
			static const float ECART[5] = { 65.f, 124.f, 240.f, 27.f, 40.f }, PAN[5] = { 1.f, 1.9f, 3.7f, 1.f, 1.f }, CEDE[5] = { .4f, .76f, 1.48f, .48f, .48f }; const double a = 1.15 * e, c = std::cos(a), g = std::sin(a); const float L = ECART[e]; const double d = (X * c + Y * g) / L + .35 * Bruit(x / (2.5 * L), y / (2.5 * L), s + 261 + e).v + .15 * Bruit(x / (.7 * L), y / (.7 * L), s + 291 + e).v + .06 * Bruit(x / 45., y / 45., s + 265 + e).v; const int b = int(std::floor(d + .5));
			const float long_ = Lisse(.02f, .47f, Bruit((Y * c - X * g) / (4. * L), b * 7.7, s + 266 + e).v), loin = float(std::fabs(d - b)) * L; cede = std::max(cede, (1.f - Lisse(2.f, 6.f + .09f * L, loin)) * long_ * (.3f + .7f * Sort(b, e, s + 269)) * CEDE[e]);      // une fracture ne court pas sans fin
			const double bloc = 1.45 * L, w = (X * std::cos(a + .5) + Y * std::sin(a + .5)) / bloc + .35 * Bruit(x / (2.5 * bloc), y / (2.5 * bloc), s + 263 + e).v + .15 * Bruit(x / (.7 * bloc), y / (.7 * bloc), s + 296 + e).v; const float v = float(w - std::floor(w)); pan += PAN[e] * (.1f + 1.6f * Bruit((Y * std::cos(a + .5) - X * std::sin(a + .5)) / (3. * bloc), std::floor(w) * 5.3, s + 301 + e).v) * (v < .8f ? v / .8f : (1.f - v) / .2f);      // des pans : chaque bloc penche, et finit en marche
		}
		const float noise = 1.6f * Bruit(x / 290., y / 290., s + 268).v + Bruit(x / 130., y / 130., s + 270).v + .4f * Bruit(x / 52., y / 52., s + 271).v; float pousse = bosse[k] * (.1f + 1.1f * paroi * Lisse(.3f, .8f, pente[k])) * (.5f * noise + .7f * pan) - faille[k] * cede * Lisse(.15f, .8f, pente[k]);
		if (couche[k] > .02f && p.banc[k] > -1e8f) pousse += couche[k] * Lisse(.15f, .5f, pente[k]) * (.4f + .6f * ferme) * Gradin(h + p.banc[k]);
		h += p.tient[k] * pousse * (1.f - .9f * p.massif[k]); p.neige[k] = ferme; p.dur[k] = std::max(t.dur + t.ecarte * (ferme - .5f) - .45f * std::min(cede, 1.f), std::sqrt(std::max(.74f / t.tenue - .5f, 0.f) / 1.4f)); p.pluie[k] *= .15f + .85f * ferme;
	}
	const Taillant t = LeTaillant(S.C.Lis(Direction(f, (x0 + m * q * .5) / R, (y0 + m * q * .5) / R)).roche); auto Use = [&](Bassin& B, int fois, float duree, uint32_t tour, float rayon) { for (int k = 0; k < fois; ++k) { if (Assez && *Assez) return false; Creuse(B, p, duree, tour + k, t.source, t.tenue, t.rampe); if (k % 3 == 2) Souleve(B, p, .5f, rayon); } return true; };
	Bassin A(m, q); A.ox = I * 300 + 4096; A.oy = J * 300 + 4096; A.h = p.h0; if (!Use(A, 6, t.duree, 400, 300.f)) return nullptr;
	for (auto* v : { &p.h0, &p.dur, &p.pluie, &p.tient, &p.massif, &p.neige }) { std::vector<float> w; Double(*v, m, w, 0.f, 0); *v = std::move(w); } { auto Gros = [&](auto& v) { auto w = v; w.resize(size_t(n) * n); for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) w[size_t(j) * n + i] = v[size_t(j / 2) * m + i / 2]; v = std::move(w); }; Gros(p.banc); Gros(p.lite); Gros(p.sec); Gros(p.puits); }
	Bassin B(n, float(pas)); B.ox = I * 600 + 4096; B.oy = J * 600 + 4096; Double(A.h, m, B.h, 0.f, 0);
	for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) { const size_t k = size_t(j) * n + i; const double x = x0 + (i + .5) * pas, y = y0 + (j + .5) * pas; p.dur[k] += .25f * Bruit(x / 19., y / 19., s + 275).v; B.h[k] += p.tient[k] * (1.f - .9f * p.massif[k]) * .005f * t.bosse * Bruit(x / 11., y / 11., s + 276).v; }
	if (!Use(B, 3, .5f * t.duree, 420, 150.f)) return nullptr;
	B.Coule(B.h, p.puits, 440); for (size_t k = 0; k < B.h.size(); ++k) if (p.tient[k] > 0.f) B.h[k] = std::max(B.h[k], B.plein[k]); 
	B.Coule(B.h, p.puits, 441); const std::vector<float> tas = Eboule(B, p, std::vector<float>(B.h.size(), 0.f), 12.f, .18f, 18.f); for (size_t k = 0; k < tas.size(); ++k) B.h[k] += tas[k] * p.tient[k];      // au pied des parois, des cones
	// Entre les parois saines, de 24 a 39 degres, les pierres tombees comblent les creux et laissent depasser les bosses
	std::vector<float> e(B.h.size(), 0.f), arete = B.h; Flou(arete, n, 5); for (int j = 1; j < n - 1; ++j) for (int i = 1; i < n - 1; ++i) { const size_t k = size_t(j) * n + i; const float a = float(.5 / pas), g = a * std::hypot(arete[k + 1] - arete[k - 1], arete[k + n] - arete[k - n]); e[k] = Lisse(.38f, .50f, g) * (1.f - Lisse(.78f, .90f, g)) * (1.f - Lisse(.35f, .7f, p.neige[k] + 1.f - t.eboulis)) * (1.f - p.massif[k]) * p.tient[k]; }
	Flou(e, n, 2); for (size_t k = 0; k < e.size(); ++k) { const float d = arete[k] - B.h[k]; B.h[k] += e[k] * d * (d > 0.f ? 1.f : t.enfouit); e[k] = std::max(2.5f * e[k], tas[k] * p.tient[k]); } arete = B.h;
	for (int j = 1; j < n - 1; ++j) for (int i = 1; i < n - 1; ++i) { const size_t k = size_t(j) * n + i; e[k] *= 1.f - Lisse(.85f, 1.05f, std::hypot(B.h[k + 1] - B.h[k - 1], B.h[k + n] - B.h[k - n]) * float(.5 / pas)); }      // le reste est de la roche nue
	// Une arete : le sol y est plus haut que tout autour, a deux tailles
	Flou(arete, n, 5); for (size_t k = 0; k < e.size(); ++k) arete[k] = 400.f * Lisse(1.6f, 4.5f, B.h[k] - arete[k]) * p.tient[k]; Flou(arete, n, 1);
	r->Pose(B.h, arete, e, n, false); return r;
}

struct Ici { int f = 0, i = 0, j = 0; double loin = 0.; int etage = 1; };      // etage : 0, un grand carreau de 156 km ; 1, un de 19,5 km, a 33 m ; 2, un de 2,4 km, a 4 m
inline std::shared_ptr<const Carreau> Calcule(const Terrain& S, const Ici& q, const std::atomic<bool>* Assez = nullptr) { return q.etage == 0 ? Etend(S.C, q.f, q.i, q.j, Assez) : q.etage == 1 ? Taille_(S, q.f, q.i, q.j, Assez) : Affine(S, q.f, q.i, q.j, Assez); }
/** Les grands carreaux qui manquent a moins de rayon metres de n, les plus proches d'abord. */
inline std::vector<Ici> ManquentLoin(const Terrain& S, D3 n, double rayon)
{
	std::vector<Ici> r; if (S.Vastes.Plein()) return r;
	for (int f = 0; f < 6; ++f)
	{
		const Face& F = LaFace(f); const double z = Dot(n, F.n); if (z < .4) continue; const double t = 8. * Carreau::COTE_M, bord = 24000., a = (std::atan(Dot(n, F.u) / z) + Pi / 4.) * R, b = (std::atan(Dot(n, F.v) / z) + Pi / 4.) * R; if (std::min(a, b) < -rayon - bord || std::max(a, b) > 64. * t + rayon + bord) continue;
		for (int j = std::max(-1, int(std::floor((b - rayon) / t))); j <= std::min(64, int(std::floor((b + rayon) / t))); ++j) for (int i = std::max(-1, int(std::floor((a - rayon) / t))); i <= std::min(64, int(std::floor((a + rayon) / t))); ++i)
			if (const double d = std::hypot(std::max({ i * t - a, a - (i + 1) * t, 0. }), std::max({ j * t - b, b - (j + 1) * t, 0. })); d <= rayon && !S.Vastes.Lit(f, i, j)) r.push_back({ f, i, j, d, 0 });
	}
	std::sort(r.begin(), r.end(), [](const Ici& a, const Ici& b) { return a.loin < b.loin; }); return r;
}
/** Le large, ou il n'y a rien a creuser. Un point tous les cinq kilometres, la finesse de la carte. */
inline bool EnMer(const Carte& C, int f, int I, int J) { for (int j = 0; j < 5; ++j) for (int i = 0; i < 5; ++i) if (C.Lis(Direction(f, -Pi / 4. + (I + i * .25) * Carreau::COTE_M / R, -Pi / 4. + (J + j * .25) * Carreau::COTE_M / R)).h > -150.f) return false; return true; }
/** Les carreaux qui manquent a moins de rayon metres de n, les plus proches d'abord : ceux dont les grands carreaux sont deja la. */
inline std::vector<Ici> Manquent(const Terrain& S, D3 n, double rayon)
{
	std::vector<Ici> r; if (S.Fins.Plein()) return r;
	for (int f = 0; f < 6; ++f)
	{
		const Face& F = LaFace(f); const double z = Dot(n, F.n); if (z < .4) continue; const double a = (std::atan(Dot(n, F.u) / z) + Pi / 4.) * R, b = (std::atan(Dot(n, F.v) / z) + Pi / 4.) * R, t = Carreau::COTE_M, bord = 24000.; if (std::min(a, b) < -rayon - bord || std::max(a, b) > 512. * t + rayon + bord) continue;
		for (int j = int(std::floor((b - rayon) / t)); j <= int(std::floor((b + rayon) / t)); ++j) for (int i = int(std::floor((a - rayon) / t)); i <= int(std::floor((a + rayon) / t)); ++i)
		{
			if (std::min(i, j) < -2 || std::max(i, j) > 513 || S.Fins.Lit(f, i, j)) continue; const double d = std::hypot(std::max({ i * t - a, a - (i + 1) * t, 0. }), std::max({ j * t - b, b - (j + 1) * t, 0. })); if (d > rayon || EnMer(S.C, f, i, j)) continue; auto Grand = [](double k) { return int(std::floor(k / 8.)); };
			bool pret = true; for (int y = Grand(j - 1.3); y <= Grand(j + 2.3); ++y) for (int x = Grand(i - 1.3); x <= Grand(i + 2.3); ++x) pret = pret && S.Vastes.Lit(f, x, y); if (pret) r.push_back({ f, i, j, d });      // six kilometres de bord, et le fondu entre deux grands carreaux
		}
	}
	std::sort(r.begin(), r.end(), [](const Ici& a, const Ici& b) { return a.loin < b.loin; }); return r;
}
/** Les carreaux a 4 m qui manquent a moins de rayon metres de n, les plus proches d'abord : ceux dont le relief a 33 m est deja la. */
inline std::vector<Ici> ManquentPres(const Terrain& S, D3 n, double rayon)
{
	std::vector<Ici> r; if (S.Pres.Plein() || (S.Perdi.N && Long(n - S.Perdi.n) * R < 13000.)) return r;      // au Perdiguere, le vrai relief est deja plus fin
	for (int f = 0; f < 6; ++f)
	{
		const Face& F = LaFace(f); const double z = Dot(n, F.n), t = Carreau::COTE_M / 8., large = 3000.; if (z < .4) continue; const double a = (std::atan(Dot(n, F.u) / z) + Pi / 4.) * R, b = (std::atan(Dot(n, F.v) / z) + Pi / 4.) * R; if (std::min(a, b) < -rayon || std::max(a, b) > 4096. * t + rayon) continue;
		for (int j = int(std::floor((b - rayon) / t)); j <= int(std::floor((b + rayon) / t)); ++j) for (int i = int(std::floor((a - rayon) / t)); i <= int(std::floor((a + rayon) / t)); ++i)
		{
			const double d = std::hypot(std::max({ i * t - a, a - (i + 1) * t, 0. }), std::max({ j * t - b, b - (j + 1) * t, 0. })); if (d > rayon || S.Pres.Lit(f, i, j)) continue; auto Grand = [&](double x) { return int(std::floor(x / Carreau::COTE_M)); };
			bool pret = true; for (int y = Grand(j * t - large); y <= Grand((j + 1) * t + large); ++y) for (int x = Grand(i * t - large); x <= Grand((i + 1) * t + large); ++x) pret = pret && (S.Fins.Lit(f, x, y) || EnMer(S.C, f, x, y)); if (pret) r.push_back({ f, i, j, d, 2 });
		}
	}
	std::sort(r.begin(), r.end(), [](const Ici& a, const Ici& b) { return a.loin < b.loin; }); return r;
}
}
