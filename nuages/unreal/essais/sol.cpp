// Dessine le sol de Sol.h sans Unreal, avec les memes morceaux que dans le jeu : une image et le temps de calcul.
// g++ -O3 -march=x86-64-v3 -ffast-math -fopenmp -std=c++20 nuages/unreal/essais/sol.cpp -o sol
// ./sol out/sol.bin image.ppm lat lon hauteur(m) cap(deg) plongee(deg) [L H finesse champ]    (ou « vrai x,y » au lieu de lat lon : metres autour du centre du Perdiguere)    ou    ./sol out/sol.bin essai
#include "../Nuages/Source/Nuages/Erosion.h"
#include <chrono>
#include <cstdlib>
#include <map>
using namespace NuagesSol;
static double Heure() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static D3 Lieu_(double la, double lo) { la *= Pi / 180.; lo *= Pi / 180.; return { std::cos(la) * std::cos(lo), std::cos(la) * std::sin(lo), std::sin(la) }; }

static int Essai(const Terrain& S)
{
	int faux = 0; double pire = 0.;
	for (int k = 0; k < 4000; ++k)      // de part et d'autre d'une arete du cube, le sol se suit ; et la pente de la carte est juste
	{
		const D3 n = Direction(k % 6, k & 8 ? Pi / 4. : (Sort(k, 1, 1) - .5) * 1.5, k & 8 ? (Sort(k, 2, 1) - .5) * 1.5 : -Pi / 4.), e = Unite(D3{ Sort(k, 3, 1) - .5, Sort(k, 4, 1) - .5, Sort(k, 5, 1) - .5 }) * (.5 / R);
		pire = std::max(pire, std::fabs(S.Altitude(Unite(n + e)) - S.Altitude(Unite(n - e))));
		if (std::fabs(n.z) < .98) { const D3 est = Unite(D3{ -n.y, n.x, 0. }), nord = Croix(n, est); const Lieu l = S.C.Lis(n); const double p = 200.; const float a = (S.C.Lis(Unite(n + est * (p / R))).h - S.C.Lis(Unite(n - est * (p / R))).h) / float(2. * p), b = (S.C.Lis(Unite(n + nord * (p / R))).h - S.C.Lis(Unite(n - nord * (p / R))).h) / float(2. * p); if (std::fabs(a - l.est) > .01f + .1f * std::fabs(a) || std::fabs(b - l.nord) > .01f + .1f * std::fabs(b)) ++faux; }
	}
	for (int f = 0; f < 6; ++f) { const Face& F = LaFace(f); if (Dot(Croix(F.u, F.v), F.n) < .99) ++faux; }
	std::printf("plus grand saut sur 1 m aux aretes : %.2f m ; pentes fausses : %d\n", pire, faux);
	for (int n : { 0, 4, 8, 12, 15, 18 }) { const double t = Heure(); int m = 0; for (int k = 0; k < 24; ++k) m += int(Batit(S, { k % 6, n, int((1 << n) * Sort(k, n, 3)), int((1 << n) * Sort(k, n, 4)) }).T.size() > 0); std::printf("etage %2d (%7.1f m entre points) : %.1f ms le morceau\n", n, Taille(n) / COTE, (Heure() - t) * 1000. / m); }
	return pire > 3. || faux > 40;
}

int main(int c, char** v)
{
	static Terrain S; if (c < 3 || !S.Charge(v[1])) { std::fprintf(stderr, "usage : sol out/sol.bin image.ppm lat lon hauteur cap plongee [L H finesse champ]\n"); return 1; }
	if (!std::strcmp(v[2], "essai")) return Essai(S);
	const bool vrai = !std::strcmp(v[3], "vrai"); if (vrai && !S.Perdi.N) { std::fprintf(stderr, "perdiguere.bin manque\n"); return 1; } const double la = std::atof(v[3]), lo = std::atof(v[4]), ha = std::atof(v[5]), cap = std::atof(v[6]) * Pi / 180., pl = std::atof(v[7]) * Pi / 180.; const int L = c > 8 ? std::atoi(v[8]) : 1600, H = c > 9 ? std::atoi(v[9]) : 900; const double fin = c > 10 ? std::atof(v[10]) : 2.5, champ = c > 11 ? std::atof(v[11]) : 60.; double la_ = 0., lo_ = 0.; if (vrai) std::sscanf(v[4], "%lf,%lf", &la_, &lo_);
	const D3 z = vrai ? S.Perdi.Ou(la_, lo_) : Lieu_(la, lo), est = Unite(D3{ -z.y, z.x, 0. }), nord = Croix(z, est); if (!vrai) for (const bool pres : { false, true })      // le relief creuse, comme dans le jeu ; SANS=1 : sans l'etage a 4 m
	{
		if (pres && std::getenv("SANS")) break; const std::vector<Ici> M = pres ? ManquentPres(S, z, 4000.) : Manquent(S, z, 20000.); std::vector<std::shared_ptr<const Carreau>> r(M.size());
		#pragma omp parallel for schedule(dynamic)
		for (int k = 0; k < int(M.size()); ++k) r[k] = pres ? Affine(S, M[k].f, M[k].i, M[k].j) : Taille_(S.C, M[k].f, M[k].i, M[k].j);
		for (size_t k = 0; k < M.size(); ++k) (pres ? S.Pres : S.Fins).Pose(M[k].f, M[k].i, M[k].j, r[k]);
	}
	const Point ici = S.Lis(z, .6f); const double sol = std::max(ici.h, ici.eau); const D3 o = z * (R + sol + ha), pr = nord * std::cos(cap) + est * std::sin(cap), av = Unite(pr * std::cos(pl) - z * std::sin(pl)), dr = Unite(Croix(av, z)), ha_ = Croix(dr, av), so = Unite(z * .45 + est * .75 + nord * .35);
	// les morceaux : on les demande et on les calcule jusqu'a ce que tout soit la, comme dans le jeu mais sans limite de temps
	std::map<Cle, Morceau> Tout; std::vector<Cle> vus; double t0 = Heure(); int tours = 0;
	for (;; ++tours) { std::vector<Cle> dem; vus.clear(); auto D = [&](Cle k, double) { dem.push_back(k); }; auto P = [&](Cle k) { const auto q = Tout.find(k); return q == Tout.end() ? nullptr : &q->second; }; for (int f = 0; f < 6; ++f) { const Cle k{ f, 0, 0, 0 }; if (P(k)) Parcourt(k, o, fin, P, [&](Cle q) { vus.push_back(q); }, D); else D(k, 0.); } if (dem.empty()) break; std::vector<Morceau> m(dem.size());
#pragma omp parallel for schedule(dynamic)
		for (int i = 0; i < int(dem.size()); ++i) m[i] = Batit(S, dem[i]); for (size_t i = 0; i < dem.size(); ++i) Tout[dem[i]] = std::move(m[i]); }
	int fond = 0; size_t tri = 0; for (Cle k : vus) { fond = std::max(fond, k.n); tri += Tout[k].T.size() / 3 + Tout[k].Te.size() / 3; }
	std::printf("sol a %.0f m ; %zu morceaux montres, %zu calcules en %.2f s (%d tours), etage %d, %.1f M triangles\n", sol, vus.size(), Tout.size(), Heure() - t0, tours, fond, tri / 1e6);
	// dessin : lancer simple de triangles, profondeur en 1/z
	const double foc = L * .5 / std::tan(champ * Pi / 360.); std::vector<float> Z(size_t(L) * H, 0.f), I(size_t(L) * H * 3); std::vector<uint8_t> Trou(size_t(L) * H, 1);
	struct S2 { double x, y, w; float c[3]; }; const double hor = std::sqrt(std::max(0., 2. * R * (ha + sol) + (ha + sol) * (ha + sol)));
	for (int j = 0; j < H; ++j) for (int i = 0; i < L; ++i) { const D3 r = Unite(av * foc + dr * (i + .5 - L * .5) + ha_ * (H * .5 - j - .5)); const double b = Dot(r, o), q = b * b - Dot(o, o) + (R + 60000.) * (R + 60000.); float g = q > 0. && -b + std::sqrt(q) > 0. ? float(std::min(1., (std::sqrt(q) - std::max(0., b > 0 ? b : 0.)) / 600000.)) : 0.f; if (ha < 60000.) g = 1.f; const float u = float(std::max(0., Dot(r, z))); float* p = &I[(size_t(j) * L + i) * 3]; p[0] = g * Mele(.62f, .16f, std::sqrt(u)); p[1] = g * Mele(.74f, .34f, std::sqrt(u)); p[2] = g * Mele(.86f, .68f, std::sqrt(u)); }
	auto Air = [&](D3 p, float* k) { const double d = Long(p - o), m = std::min(d, hor * 1.2) * std::exp(-std::max(0., ha + sol) / 30000.) + std::min(60000., d) * .4; const float a = 1.f - float(std::exp(-m / 190000.)); const float B[3] = { .55f, .69f, .88f }; for (int c_ = 0; c_ < 3; ++c_) k[c_] = Mele(k[c_], B[c_], a); };
	auto Tri = [&](const S2& a, const S2& b, const S2& e, float alpha) { const double s = (b.x - a.x) * (e.y - a.y) - (b.y - a.y) * (e.x - a.x); if (s <= 0.) return; const int x0 = std::max(0, int(std::ceil(std::min({ a.x, b.x, e.x }) - .5))), x1 = std::min(L - 1, int(std::floor(std::max({ a.x, b.x, e.x }) - .5))), y0 = std::max(0, int(std::ceil(std::min({ a.y, b.y, e.y }) - .5))), y1 = std::min(H - 1, int(std::floor(std::max({ a.y, b.y, e.y }) - .5)));
		for (int y = y0; y <= y1; ++y) for (int x = x0; x <= x1; ++x) { const double X = x + .5, Y = y + .5, u = ((b.x - X) * (e.y - Y) - (b.y - Y) * (e.x - X)) / s, w = ((e.x - X) * (a.y - Y) - (e.y - Y) * (a.x - X)) / s, t = 1. - u - w; if (u < -1e-9 || w < -1e-9 || t < -1e-9) continue; const float d = float(u * a.w + w * b.w + t * e.w); const size_t q = size_t(y) * L + x; if (d <= Z[q]) continue; if (alpha == 1.f) Z[q] = d; for (int k = 0; k < 3; ++k) { const float n = float((u * a.c[k] * a.w + w * b.c[k] * b.w + t * e.c[k] * e.w) / d); I[q * 3 + k] = Mele(I[q * 3 + k], n, alpha); } Trou[q] = 0; } };
	auto Ecran = [&](D3 p, S2& s) { const D3 d = p - o; const double w = Dot(d, av); if (w < .05) return false; s.w = 1. / w; s.x = L * .5 + foc * Dot(d, dr) / w; s.y = H * .5 - foc * Dot(d, ha_) / w; return true; };
	for (Cle k : vus)
	{
		const Morceau& m = Tout[k]; const size_t n = m.P.size() / 3; std::vector<S2> s(n); std::vector<char> ok(n);
		for (size_t i = 0; i < n; ++i) { const D3 p = m.Centre + D3{ m.P[i * 3], m.P[i * 3 + 1], m.P[i * 3 + 2] }, q{ m.N[i * 3], m.N[i * 3 + 1], m.N[i * 3 + 2] }; ok[i] = Ecran(p, s[i]); const float so_ = float(std::max(0., Dot(q, so))) * 1.25f, ci = .32f + .12f * float(Dot(q, Unite(p))); for (int b = 0; b < 3; ++b) { const float t = std::pow(m.C[i * 4 + b], 2.2f); s[i].c[b] = t * (so_ + ci * (b == 2 ? 1.25f : b == 1 ? 1.05f : .9f)); s[i].c[b] = std::pow(std::min(1.f, s[i].c[b]), 1.f / 2.2f); } Air(p, s[i].c); }
		for (size_t i = 0; i < m.T.size(); i += 3) { const int a = m.T[i], b = m.T[i + 1], e = m.T[i + 2]; if (ok[a] && ok[b] && ok[e]) Tri(s[b], s[a], s[e], 1.f); }
	}
	for (Cle k : vus) { const Morceau& m = Tout[k]; const size_t n = m.E.size() / 6; std::vector<S2> s(n); std::vector<char> ok(n); for (size_t i = 0; i < n; ++i) { const D3 p = m.Centre + D3{ m.E[i * 6], m.E[i * 6 + 1], m.E[i * 6 + 2] }; ok[i] = Ecran(p, s[i]); const float r = float(std::pow(1. - std::fabs(Dot(Unite(o - p), Unite(p))), 5.)); s[i].c[0] = Mele(.05f, .55f, r); s[i].c[1] = Mele(.17f, .68f, r); s[i].c[2] = Mele(.30f, .82f, r); Air(p, s[i].c); } for (size_t i = 0; i < m.Te.size(); i += 3) { const int a = m.Te[i], b = m.Te[i + 1], e = m.Te[i + 2]; if (ok[a] && ok[b] && ok[e]) Tri(s[b], s[a], s[e], .86f); } }
	FILE* f = std::fopen(v[2], "wb"); if (!f) return 1; std::fprintf(f, "P6\n%d %d\n255\n", L, H); for (float x : I) std::fputc(int(Borne(x, 0.f, 1.f) * 255.f + .5f), f); std::fclose(f); return 0;
}
