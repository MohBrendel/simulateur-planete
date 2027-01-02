// Le sol de la planete, de l'orbite a un metre : la carte a 5 km (out/sol.bin, voir sol.py) et tout le detail plus fin, calcule a la demande en chaque point.
// Aucune dependance a Unreal : Terrain.cpp s'en sert dans le jeu, essais/sol.cpp le dessine sans Unreal. Repere de la planete : centre en 0, z vers le nord, metres.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <memory>
#include <string>
#include <vector>

namespace NuagesSol
{
constexpr double R = 6371000., Pi = 3.14159265358979323846;
enum { GRANITE, DIORITE, GABBRO, GNEISS = 11, ARDOISE = 14, CHARBON = 39, ALLUVIONS = 28, DUNES, LOESS, MORAINE, SABLES_GLACE, EBOULIS, ARGILE_LAC, SABLES_COTE = 35, TOURBE = 36, ROCHE_POURRIE = 37, LATERITE = 38, GLACE = 254 };      // les codes de roches.hpp

struct D3 { double x = 0., y = 0., z = 0.; };
inline D3 operator+(D3 a, D3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline D3 operator-(D3 a, D3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline D3 operator*(D3 a, double k) { return { a.x * k, a.y * k, a.z * k }; }
inline double Dot(D3 a, D3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline D3 Croix(D3 a, D3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline double Long(D3 a) { return std::sqrt(Dot(a, a)); }
inline D3 Unite(D3 a) { return a * (1. / Long(a)); }
inline float Borne(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
inline float Lisse(float a, float b, float x) { x = Borne((x - a) / (b - a), 0.f, 1.f); return x * x * (3.f - 2.f * x); }
inline float Mele(float a, float b, float t) { return a + (b - a) * t; }

/** Ce que l'accueil dit a la visite : arriver a pied, a l'ancrage. Puis ou en sont le sol et les nuages d'ici, 1 : prets. */
struct Arrivee { bool bPied = false; float Sol = 1.f, Nuages = 1.f; int Vue = -1; };      // Vue : d'une photo du Perdiguere (VUES)

/** Nombre de 0 a 1, le meme a chaque fois pour les memes entiers. */
inline uint32_t Melange(int32_t x, int32_t y, uint32_t s) { uint32_t h = uint32_t(x) * 0x27d4eb2du ^ uint32_t(y) * 0x165667b1u ^ s * 0x9e3779b9u; h ^= h >> 15; h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u; return h ^ h >> 16; }
inline float Sort(int32_t x, int32_t y, uint32_t s) { return float(Melange(x, y, s) >> 8) * (1.f / 16777216.f); }

/** Les axes du monde d'Unreal poses en N : X est, Y sud, Z haut. */
struct FAxes { D3 Est, Sud, Haut; explicit FAxes(D3 N) : Est(Unite(D3{ -N.y - 1e-12, N.x, 0. })), Sud(Croix(Est, N)), Haut(N) {} };

struct Bruit3 { float v, x, y; };
/** Bruit de gradient, de -1 a 1 environ, et ses deux pentes. */
inline Bruit3 Bruit(double px, double py, uint32_t s)
{
	const double fx = std::floor(px), fy = std::floor(py); const int32_t i = int32_t(fx), j = int32_t(fy); const float x = float(px - fx), y = float(py - fy);
	const float u = x * x * x * (x * (x * 6.f - 15.f) + 10.f), v = y * y * y * (y * (y * 6.f - 15.f) + 10.f), du = 30.f * x * x * (x * (x - 2.f) + 1.f), dv = 30.f * y * y * (y * (y - 2.f) + 1.f);
	auto G = [&](int a, int b, float& gx, float& gy) { const uint32_t h = Melange(i + a, j + b, s); gx = float(h & 0xffffu) * (2.f / 65535.f) - 1.f; gy = float(h >> 16) * (2.f / 65535.f) - 1.f; return gx * (x - a) + gy * (y - b); };
	float ax, ay, bx, by, cx, cy, dx, dy; const float a = G(0, 0, ax, ay), b = G(1, 0, bx, by), c = G(0, 1, cx, cy), d = G(1, 1, dx, dy), k = a - b - c + d;
	return { 1.4f * (a + u * (b - a) + v * (c - a) + u * v * k), 1.4f * (ax + u * (bx - ax) + v * (cx - ax) + u * v * (ax - bx - cx + dx) + du * (b - a + v * k)), 1.4f * (ay + u * (by - ay) + v * (cy - ay) + u * v * (ay - by - cy + dy) + dv * (c - a + u * k)) };
}

/** Ravins : des rides paralleles a la pente, recollees de case en case. (cx, cy) : pente du terrain. Rend -1 au fond, 1 sur la crete, et la pente de ces rides. */
inline Bruit3 Ravins(double px, double py, float cx, float cy, uint32_t s)
{
	const float l = 1.f / std::sqrt(cx * cx + cy * cy + 1e-12f), tx = -cy * l, ty = cx * l; const double fx = std::floor(px), fy = std::floor(py); const int32_t i = int32_t(fx), j = int32_t(fy); const float x = float(px - fx), y = float(py - fy); float c = 0.f, q = 0.f, w = 1e-6f;
	for (int b = -1; b < 2; ++b) for (int a = -1; a < 2; ++a)
	{
		const uint32_t h = Melange(i + a, j + b, s); const float dx = x - a - .1f - .8f * float(h & 0xffffu) * (1.f / 65535.f), dy = y - b - .1f - .8f * float(h >> 16) * (1.f / 65535.f), d = dx * dx + dy * dy, p = std::max(0.f, 1.f - d * .62f), k = p * p * p;
		// cos et sin par polynomes : l'angle ne depasse pas quelques tours
		float t = dx * tx + dy * ty; t -= std::floor(t + .5f); const float t2 = t * t, co = 1.f + t2 * (-19.7392f + t2 * (64.9394f + t2 * (-85.4568f + t2 * (60.2446f - 26.4263f * t2)))), si = t * (6.28319f + t2 * (-41.3417f + t2 * (81.6053f + t2 * (-76.7059f + t2 * (42.0587f - 15.0946f * t2)))));
		c += k * co; q += k * si; w += k;
	}
	const float n = 1.f / std::max(std::sqrt(c * c + q * q), .35f * w); return { c * n, -6.28319f * q * n * tx, -6.28319f * q * n * ty };
}

/** Roche massive, comme dans paroi.cpp : elle casse en faces planes. A chaque taille L, la surface est le dessus de pyramides obliques, allongees al fois vers py. joint : distance (m) a la fissure qui separe deux faces ; qui : numero de la face, de 0 a 1. */
inline float Facette(double px, double py, float L, float al, uint32_t s, float& joint, float* qui = nullptr)
{
	px /= L; py /= double(L) * al; const double fx = std::floor(px), fy = std::floor(py); const int32_t i = int32_t(fx), j = int32_t(fy); const float u = float(px - fx), v = float(py - fy); float m1 = -9.f, m2 = -9.f; uint32_t face = 0;
	for (int b = -2; b < 3; ++b) for (int a = -2; a < 3; ++a)
	{
		const uint32_t h = Melange(i + a, j + b, s), g = h * 0x9e3779b1u ^ h >> 13; auto O = [](uint32_t q, int k) { return float(q >> k & 255u) * (1.f / 255.f); };
		const float x = u - a - .15f - .7f * O(h, 0), y = v - b - .15f - .7f * O(h, 8), t = 1.1f * (O(h, 16) - .5f), c = 1.f - t * t * .5f, X = std::fabs(x * c + y * t), Y = std::fabs(y * c - x * t);
		const float z = .55f * O(h, 24) + .5f * ((O(g, 0) - .5f) * (x * c + y * t) + (O(g, 8) - .5f) * (y * c - x * t)) - std::max(X * (.8f + .9f * O(g, 16)), Y * (.75f + .8f * O(g, 24)));      // le penchant reste plus faible que les flancs : une pyramide ne deborde pas de ses voisines
		 if (z > m1) { m2 = m1; m1 = z; face = h; } else m2 = std::max(m2, z);
	}
	joint = (m1 - m2) * L; if (qui) *qui = float(face & 1023u) * (1.f / 1023.f); return m1 - .09f;
}

inline const float GRAVIER[11] = { .35f, 0.f, 0.f, .7f, .5f, 1.f, 0.f, .1f, 0.f, .4f, .45f };      // part de gravier dans chaque sol, des alluvions a la laterite : regle a l'oeil
inline const uint8_t MATIERE[41] = { 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 3, 0, 0, 5, 5, 2, 3, 3, 3, 3, 5, 5, 5, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 5, 5 };      // l'image de chaque roche (sols.py) : 0 granite, 1 lave, 2 calcaire, 3 gres, 5 schiste

/** Poids d'une B-spline cubique entre quatre points, et leurs pentes. */
inline void Spline(float t, float* w, float* d) { const float s = 1.f - t; w[0] = s * s * s / 6.f; w[1] = (3.f * t * t * t - 6.f * t * t + 4.f) / 6.f; w[2] = (3.f * s * s * s - 6.f * s * s + 4.f) / 6.f; w[3] = t * t * t / 6.f; d[0] = -s * s * .5f; d[1] = (3.f * t * t - 4.f * t) * .5f; d[2] = -(3.f * s * s - 4.f * s) * .5f; d[3] = t * t * .5f; }

/** Ce que la carte a 5 km dit d'un lieu. */
struct Lieu { float combe = 0.f, envers = 0.f, bombe = 0.f; float h = 0.f, est = 0.f, nord = 0.f, eau = -1e9f, bord = 0.f, rude = 0.f, temp = 0.f, pluie = 0.f, ep = 0.f, sable = 0.f, glace = 0.f, debit = 0.f, gravier = 0.f, fin = 0.f, nu = 0.f, crete = 0.f, creux = 0.f, eboulis = 0.f, lit = 0.f, lac = -1e9f, rive = 1e9f, large = 0.f, niveau = 0.f, court[2] = {}; float vent[4] = {}, pur = 1.f, massif = 0.f, chaos = 0.f, banc = -1.f, vrai = 0.f, net = 0.f; uint8_t roche = 0, autre = 0, sol = 255; float teinte[3] = {}; };      // est, nord : pentes ; gravier : part du sol ; fin : part du relief creuse (Erosion.h), nu : de la roche qui y affleure, crete : 1 sur une arete, creux : 1 au fond d'une crevasse ; eboulis : 1 dans un cone d'eboulis ; lit : 1 dans le lit d'une riviere ; lac : niveau d'un lac de montagne ; rive : distance (m) a la rive d'une riviere, negative dans l'eau, large, niveau et court : les siens ; eau : niveau du lac ; bord : 0 a terre, 1 au milieu du lac ; pur : 0 au contact d'une autre roche, et laquelle

/** Altitude (m) au-dessus de laquelle la neige de l'hiver ne fond plus : plus haut s'il fait chaud, plus bas s'il pleut beaucoup. La meme dans meso.cpp. Comparee a l'oeil aux Alpes, aux monts Olympic, a l'Himalaya, a la Norvege, a la Nouvelle-Zelande. */
inline float LigneNeiges(const Lieu& l) { return (l.temp + 6.f) / .0062f - 200.f * std::min(l.pluie, 5.f); }

/** Un vrai relief, mesure, pose sur la planete : le massif du Perdiguere (perdiguere.py). Au centre un point tous les 2 m, sur 6 km ; autour un point tous les 30 m, qui se fond dans la planete entre 13 et 19 km. */
struct Carte; struct Vrai
{
	int32_t N = 0, M = 0, K = 0; float pas = 2.f, loin = 30.f; D3 n, est, nord; std::vector<std::vector<float>> Fin, Loin; std::vector<uint8_t> Eau, Eboulis, Crete; std::vector<float> Niveau;      // Fin, Loin : les points d'une courbe cubique, puis leurs versions deux fois plus grossieres ; Eau : rang du lac, 0 a sec
	bool Charge(const char* Fichier, const Carte& C);
	static void Courbe(const std::vector<std::vector<float>>& h, int n, float pas, double x, double y, float maille, float& z, float& gx, float& gy);
	/** Le sol en d, sa pente vers l'est et le nord, et ce que l'on y trouve. Rend la part du vrai relief. maille : la finesse voulue (m). */
	float Lis(D3 d, float maille, Lieu& l, float& h, float& ge, float& gn) const;
	D3 Ou(double x, double y) const { return Unite(n + est * (x / R) + nord * (y / R)); }      // x, y : metres vers l'est et le nord
};

struct Carte
{
	int32_t L = 0, H = 0, l = 0, h = 0; std::vector<int16_t> Haut; std::vector<uint8_t> Eau, Roche, Sol, Ep, Debit, Pluie, Rude, Teinte; std::vector<int8_t> Temp; std::vector<float> Vent; struct Sommet { D3 n; float haut; }; std::vector<Sommet> Volcans;      // haut : de combien il depasse le pays a dix kilometres (m)
	bool Charge(const char* Fichier)
	{
		FILE* f = std::fopen(Fichier, "rb"); if (!f) return false;
		char m[4]; int32_t t[4]; bool Bon = std::fread(m, 1, 4, f) == 4 && !std::memcmp(m, "SOL2", 4) && std::fread(t, 4, 4, f) == 4 && t[0] == 8192 && t[1] == 4096 && t[2] == 2048 && t[3] == 1024;
		auto Lit = [&](auto& v, size_t n) { if (Bon) { v.resize(n); Bon = std::fread(v.data(), sizeof(v[0]), n, f) == n; } };
		if (Bon) { L = t[0]; H = t[1]; l = t[2]; h = t[3]; } const size_t N = size_t(L) * H, n = size_t(l) * h;
		Lit(Haut, N); for (auto* v : { &Eau, &Roche, &Sol, &Ep, &Debit }) Lit(*v, N); Lit(Temp, n); Lit(Pluie, n); Lit(Rude, n); Lit(Teinte, N / 4 * 3); Lit(Vent, 360 * 720 * 4); std::fclose(f); if (!Bon) { L = 0; return false; }
		for (int j = 3; j < H - 3; ++j)      // les volcans : un sommet de lave qui domine ses voisins
		{
			const double la = (.5 - (j + .5) / H) * Pi; const int e = std::min(int(1. / std::cos(la) + .5), 40); for (int i = 0; i < L; ++i)
			{
				const size_t k = size_t(j) * L + i; if (Haut[k] < 200 || Roche[k] < 4 || Roche[k] > 9) continue; float tour_ = 0.f; bool Haut_ = true;
				for (int y = -2; y < 3 && Haut_; ++y) for (int x = -2; x < 3; ++x) { const int16_t z = Haut[size_t(j + y) * L + (i + x * e + L * 2) % L]; if (std::abs(x) == 2 || std::abs(y) == 2) tour_ += z / 32.f; else if ((x || y) && z >= Haut[k]) { Haut_ = false; break; } }
				if (const float p = .5f * Haut[k] - tour_; Haut_ && p > 400.f) { const double lo = ((i + .5) / L - .5) * 2. * Pi; Volcans.push_back({ { std::cos(la) * std::cos(lo), std::cos(la) * std::sin(lo), std::sin(la) }, p }); }
			}
		}
		return true;
	}
	template<class T> float Deux(const std::vector<T>& v, int32_t W, int32_t T_, double x, double y, int c = 0, int m = 1) const      // entre quatre points ; x fait le tour
	{
		x = x * W - .5; y = y * T_ - .5; y = y < 0. ? 0. : y > T_ - 1.001 ? T_ - 1.001 : y; const double fx = std::floor(x); const int i = (int(fx) + W) % W, i1 = (i + 1) % W, j = int(y); const float u = float(x - fx), w = float(y - j);
		auto P = [&](int a, int b) { return float(v[(size_t(b) * W + a) * m + c]); }; return (P(i, j) * (1.f - u) + P(i1, j) * u) * (1.f - w) + (P(i, j + 1) * (1.f - u) + P(i1, j + 1) * u) * w;
	}
	Lieu Lis(D3 n) const
	{
		Lieu r; const double u = std::atan2(n.y, n.x) / (2. * Pi) + .5, v = .5 - std::asin(n.z < -1. ? -1. : n.z > 1. ? 1. : n.z) / Pi, x = u * L - .5, y = v * H - .5, fx = std::floor(x), fy = std::floor(y); const int i = int(fx), j = int(fy); const float a = float(x - fx), b = float(y - fy);
		// altitude : B-spline cubique, donc des pentes sans cassure d'une maille a l'autre
		float wx[4], dx[4], wy[4], dy[4], gx = 0.f, gy = 0.f; Spline(a, wx, dx); Spline(b, wy, dy); float eau = 0.f, pe = 0.f; int pres = 0; float mieux = -1.f; int qui[16], nb = 0; float S[16];      // qui, S : les roches d'alentour et leur part
		for (int q = 0; q < 4; ++q)
		{
			const int jj = std::min(std::max(j + q - 1, 0), H - 1); float s = 0.f, d = 0.f;
			for (int p = 0; p < 4; ++p)
			{
				const size_t k = size_t(jj) * L + (i + p - 1 + L) % L; const float z = Haut[k] * .5f, w = wx[p] * wy[q]; s += z * wx[p]; d += z * dx[p]; if (Eau[k]) { pe += w; eau += w * (z + Eau[k]); } r.sable += w * (Sol[k] == DUNES) * Ep[k]; r.glace += w * (Sol[k] == GLACE); r.ep += w * Ep[k]; r.gravier += w * (Ep[k] < 1 || Sol[k] > 38 ? .55f : Sol[k] < 28 ? 0.f : GRAVIER[Sol[k] - 28]);
				if (w > mieux) { mieux = w; pres = int(k); }
				int o = 0; while (o < nb && qui[o] != Roche[k]) ++o; if (o == nb) { qui[nb++] = Roche[k]; S[o] = 0.f; } S[o] += w;
			}
			r.h += s * wy[q]; gx += d * wy[q]; gy += s * dy[q];
		}
		if (pe > .02f) { r.eau = eau / pe; r.bord = pe; }
		const double cl = std::max(std::sqrt(std::max(1. - n.z * n.z, 0.)), .02); r.est = float(gx / (2. * Pi * R / L * cl)); r.nord = float(-gy / (Pi * R / H)); r.roche = r.autre = Roche[pres]; r.sol = Sol[pres]; r.debit = Debit[pres];
		if (nb > 1)      // un contact entre deux roches serpente a toutes les tailles, de 9 km a 30 m : la carte n'en sait que des carres de 5 km
		{
			float un = -1.f, deux = -1.f; for (int o = 0; o < nb; ++o) { float q = 0.f, e = 1.5f; double f = 1. / 9000.; for (int c = 0; c < 6; ++c, f *= 3.1, e *= .36f) q += e * Bruit(n.x * R * f + 9. * qui[o], (n.y + .7 * n.z) * R * f, 210 + c).v; const float t = S[o] * (1.f + q * (1.f - S[o])); if (t > un) { deux = un; r.autre = r.roche; un = t; r.roche = uint8_t(qui[o]); } else if (t > deux) { deux = t; r.autre = uint8_t(qui[o]); } }
			r.pur = un - std::max(deux, 0.f);
		}
		r.temp = Deux(Temp, l, h, u, v); r.pluie = std::pow(10.f, (Deux(Pluie, l, h, u, v) - 100.f) / 50.f); r.rude = Deux(Rude, l, h, u, v) * 4.f; for (int c = 0; c < 3; ++c) r.teinte[c] = Deux(Teinte, L / 2, H / 2, u, v, c, 3) / 255.f; for (int c = 0; c < 4; ++c) r.vent[c] = Deux(Vent, 720, 360, u, v, c, 4);
		return r;
	}
};

/** D'ou les photos 049, 084, 068 et 018 de Recitasse sont prises, retrouve par la ligne des cretes : metres vers l'est et le nord, hauteur au-dessus du sol (m), cap et site (deg). La cinquieme survole le glacier. */
struct Vue { float x, y, haut, cap, site; };
inline const Vue VUES[5] = { { -1680.f, 640.f, 0.f, 106.4f, -4.f }, { -535.f, 890.f, 0.f, 329.5f, -5.f }, { -1680.f, 1080.f, 200.f, 110.8f, -7.f }, { -770.f, 306.f, 0.f, 73.2f, -2.f }, { -450.f, 500.f, 300.f, 190.f, -22.f } };
inline bool Vrai::Charge(const char* Fichier, const Carte& C)
{
	FILE* f = std::fopen(Fichier, "rb"); if (!f) return false;
	char m[4]; int32_t t[4]; float q[4]; bool Bon = std::fread(m, 1, 4, f) == 4 && !std::memcmp(m, "VRAI", 4) && std::fread(t, 4, 4, f) == 4 && std::fread(q, 4, 4, f) == 4 && t[0] > 64 && t[0] <= 8192 && t[1] > 64 && t[1] <= 8192 && t[2] == t[0] / 4 && t[3] >= 0 && t[3] < 256;
	auto Prend = [&](auto& v, size_t n_) { if (Bon) { v.resize(n_); Bon = std::fread(v.data(), sizeof(v[0]), n_, f) == n_; } }; Fin.assign(1, {}); Loin.assign(1, {});
	if (Bon) { Prend(Fin[0], size_t(t[0]) * t[0]); Prend(Loin[0], size_t(t[1]) * t[1]); Prend(Eau, size_t(t[0]) * t[0]); Prend(Eboulis, size_t(t[2]) * t[2]); Prend(Crete, size_t(t[2]) * t[2]); Prend(Niveau, size_t(t[3])); } std::fclose(f); if (!Bon) return false;
	pas = q[2]; loin = q[3]; auto Reduit = [](std::vector<std::vector<float>>& h, int n_) { for (int e = 1; n_ / 2 > 16; ++e) { const int p = n_, k = n_ /= 2; h.emplace_back(size_t(k) * k); for (int j = 0; j < k; ++j) for (int i = 0; i < k; ++i) { const float* a = &h[e - 1][size_t(2 * j) * p + 2 * i]; h[e][size_t(j) * k + i] = .25f * (a[0] + a[1] + a[p] + a[p + 1]); } } }; Reduit(Fin, t[0]); Reduit(Loin, t[1]);
	// Sa place : un pays de montagne sans lac, a la latitude des Pyrenees pour que le soleil y soit le meme
	double mieux = 1e18; int ou = -1; for (int j = int((.5 - 48. / 180.) * C.H); j < int((.5 - 37. / 180.) * C.H); j += 3) for (int i = 0; i < C.L; i += 4)
	{
		double s = 0., bas = 1e9; for (int b = -4; b < 5; b += 2) for (int a = -6; a < 7; a += 3) { const size_t k = size_t(j + b) * C.L + (i + a + C.L) % C.L; const double z = .5 * C.Haut[k]; s += std::fabs(z - 1500.) + (C.Eau[k] ? 3000. : 0.); bas = std::min(bas, z); } const double la = (.5 - (j + .5) / C.H) * 180.; s += 25. * 40. * std::fabs(la - q[0]) + (bas < 100. ? 1e6 : 0.); if (s < mieux) { mieux = s; ou = j * C.L + i; }
	}
	const double la = (.5 - (ou / C.L + .5) / C.H) * Pi, lo = ((ou % C.L + .5) / C.L - .5) * 2. * Pi; n = { std::cos(la) * std::cos(lo), std::cos(la) * std::sin(lo), std::sin(la) }; est = Unite(D3{ -n.y, n.x, 0. }); nord = Croix(n, est); N = t[0]; M = t[1]; K = t[2]; return true;
}
inline void Vrai::Courbe(const std::vector<std::vector<float>>& h, int n, float pas, double x, double y, float maille, float& z, float& gx, float& gy)
{
	int e = 0; while (e + 1 < int(h.size()) && maille > 1.5f * pas * float(1 << e)) ++e;
	const int m = n >> e; const double c = double(pas) * (1 << e), u = std::min(std::max((x + .5 * n * pas) / c - .5, 1.), m - 2.001), v = std::min(std::max((.5 * n * pas - y) / c - .5, 1.), m - 2.001); const int i = int(u), j = int(v); float wx[4], dx[4], wy[4], dy[4]; Spline(float(u - i), wx, dx); Spline(float(v - j), wy, dy); z = gx = gy = 0.f;
	for (int b = 0; b < 4; ++b) { const float* p = &h[e][size_t(j + b - 1) * m + i - 1]; const float s = wx[0] * p[0] + wx[1] * p[1] + wx[2] * p[2] + wx[3] * p[3]; z += wy[b] * s; gx += wy[b] * (dx[0] * p[0] + dx[1] * p[1] + dx[2] * p[2] + dx[3] * p[3]); gy -= dy[b] * s; } gx /= float(c); gy /= float(c);      // les lignes vont du nord au sud
}
/** La glace du Perdiguere : ce qui reste du Seil de la Baque, trace sur le relief mesure, ou elle est lisse et deja fendue (m, est et nord du centre). Rend 1 dessus, 0 a vingt metres de ses bords, que le bruit dechiquete. */
inline float GlacePerdi(double x, double y)
{
	if (x < -1230. || x > 980. || y < -230. || y > 440.) return 0.f; struct P2 { float x, y; }; static const std::vector<P2> BORDS[3] = { { { -773.f, 100.f }, { -693.f, 151.f }, { -573.f, 120.f }, { -493.f, 87.f }, { -440.f, 47.f }, { -387.f, 17.f }, { -280.f, 4.f }, { -187.f, -13.f }, { -200.f, -73.f }, { -320.f, -67.f }, { -440.f, -40.f }, { -547.f, -27.f }, { -673.f, -33.f }, { -727.f, 33.f } }, { { -1176.f, 391.f }, { -1087.f, 373.f }, { -1027.f, 327.f }, { -880.f, 343.f }, { -860.f, 287.f }, { -891.f, 213.f }, { -967.f, 227.f }, { -1053.f, 287.f }, { -1160.f, 333.f } }, { { 807.f, 73.f }, { 877.f, 53.f }, { 923.f, -60.f }, { 880.f, -173.f }, { 760.f, -173.f }, { 700.f, -127.f }, { 693.f, -87.f }, { 760.f, -13.f } } };
	float pres = -1e9f; for (const auto& B : BORDS)
	{
		bool dans = false; float d2 = 1e9f; for (size_t i = 0, j = B.size() - 1; i < B.size(); j = i++)
		{
			const float ax = B[j].x, ay = B[j].y, dx = B[i].x - ax, dy = B[i].y - ay, px = float(x) - ax, py = float(y) - ay, t = Borne((px * dx + py * dy) / (dx * dx + dy * dy), 0.f, 1.f), ex = px - t * dx, ey = py - t * dy; d2 = std::min(d2, ex * ex + ey * ey);
			if ((B[i].y > y) != (ay > y) && px < dx * py / dy) dans = !dans;
		}
		pres = std::max(pres, dans ? std::sqrt(d2) : -std::sqrt(d2));
	}
	return Lisse(-10.f, 10.f, pres + 11.f * Bruit(x / 47., y / 47., 43).v + 5.f * Bruit(x / 13., y / 13., 44).v);
}
inline float Vrai::Lis(D3 d, float maille, Lieu& l, float& h, float& ge, float& gn) const
{
	if (!N || Dot(d, n) < .999) return 0.f; const double x = Dot(d, est) * R, y = Dot(d, nord) * R; const float part = 1.f - Lisse(13000.f, 19000.f, float(std::hypot(x, y))); if (part <= 0.f) return 0.f;
	const float bord = .5f * float(N) * pas, net = 1.f - Lisse(bord - 400.f, bord - 20.f, float(std::max(std::fabs(x), std::fabs(y)))); if (net < 1.f) Courbe(Loin, M, loin, x, y, maille, h, ge, gn);
	if (net > 0.f) { float z, a, b; Courbe(Fin, N, pas, x, y, maille, z, a, b); float zc, ac, bc; Courbe(Fin, N, pas, x, y, 24.f, zc, ac, bc); l.combe = net * (zc - z);      // m : plus bas que ses alentours, la ou la neige reste
		 if (net < 1.f) { h = Mele(h, z, net); ge = Mele(ge, a, net); gn = Mele(gn, b, net); } else { h = z; ge = a; gn = b; } }
	// Du granite a nu, de l'herbe rase plus bas, un climat de haute montagne. Le reste vient du relief lui-meme
	static const float HERBE[3] = { .40f, .37f, .25f }, ARENE[3] = { .52f, .49f, .44f }; const float haut = Lisse(2050.f, 2500.f, h); for (int k = 0; k < 3; ++k) l.teinte[k] = Mele(l.teinte[k], Mele(HERBE[k], ARENE[k], haut), part); for (float* p : { &l.sable, &l.glace, &l.bord, &l.debit }) *p *= 1.f - part; l.rude = Mele(l.rude, 320.f, part); l.temp = Mele(l.temp, 17.5f, part); l.pluie = Mele(l.pluie, 1.8f, part); l.vrai = part; l.net = net; l.lac = -1e9f; l.eboulis = l.crete = 0.f;
	if (part > .5f) { l.roche = l.autre = GRANITE; l.pur = 1.f; l.sol = 255; l.ep = 0.f; l.eau = -1e9f; l.gravier = .55f; }
	if (net > 0.f)
	{
		const double u = (x + bord) / pas, v = (bord - y) / pas; if (const int k = Eau[size_t(std::min(std::max(int(v), 0), N - 1)) * N + std::min(std::max(int(u), 0), N - 1)]; k > 0 && k <= int(Niveau.size())) l.lac = Niveau[k - 1];
		const double a = std::min(std::max(u / 4. - .5, 0.), K - 1.001), b = std::min(std::max(v / 4. - .5, 0.), K - 1.001); const size_t q = size_t(b) * K + size_t(a); const float s = float(a - std::floor(a)), t = float(b - std::floor(b)); auto Deux = [&](const std::vector<uint8_t>& c) { return ((c[q] * (1.f - s) + c[q + 1] * s) * (1.f - t) + (c[q + K] * (1.f - s) + c[q + K + 1] * s) * t) / 255.f; }; l.eboulis = net * Deux(Eboulis); l.crete = net * Deux(Crete) * (1.f - l.eboulis);
		const float p = std::hypot(ge, gn), eparse = Lisse(-.15f, .35f, Bruit(x / 140., y / 140., 41).v + .5f * Bruit(x / 31., y / 31., 42).v) * haut * Lisse(.10f, .28f, p) * (1.f - Lisse(.60f, .85f, p)); l.eboulis = std::max(l.eboulis, .8f * net * eparse * (1.f - l.crete));      // entre les dalles, des blocs partout : le masque ne dit que les grands cones
		if (const float g = GlacePerdi(x, y); g > 0.f) { l.glace = std::max(l.glace, g); l.eboulis *= 1.f - g; l.crete *= 1.f - g; l.gravier *= 1.f - g; }
	}
	return part;
}

// ---- Six faces de cube autour de la planete. (a, b) : angles sur la face, de -pi/4 a pi/4
struct Face { D3 n, u, v; };
inline const Face& LaFace(int f) { static const Face F[6] = { { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, { { -1, 0, 0 }, { 0, -1, 0 }, { 0, 0, 1 } }, { { 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 } }, { { 0, -1, 0 }, { 1, 0, 0 }, { 0, 0, 1 } }, { { 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 } }, { { 0, 0, -1 }, { 0, 1, 0 }, { 1, 0, 0 } } }; return F[f]; }
inline D3 Direction(int f, double a, double b) { const Face& F = LaFace(f); return Unite(F.n + F.u * std::tan(a) + F.v * std::tan(b)); }

/** Un point du sol, pret a dessiner. */
struct Point { float h = 0.f, eau = -1e9f, roc = 0.f, pierres = 0.f, crete = 0.f, paroi = 0.f, lichen = 0.f; float c[3] = {}, gravier = 0.f, sable = 0.f, neige = 0.f, trempe = 0.f, court[2] = {}, mele = 0.f, chaos = 0.f, blocs = 0.f, banc = -1.f; uint8_t roche = 0, autre = 0; bool ronde = false; float Patine(int k) const; D3 cote; };      // gravier, sable, neige : parts du sol, et -gravier celle de la glace ; trempe : 1 au bord de l'eau ; eau : niveau de l'eau, -1e9 s'il n'y en a pas ; court : le courant d'une riviere (m/s), vers l'est et le nord ; roc : 1 sur la roche nue ; pierres : part du sol qu'elles couvrent, rondes ou non ; cote : de combien la roche avance hors du versant, a plat (m)

// Par roche, de roches.hpp : couleur patinee, epaisseur des bancs (m, 0 : massif), ecart des fractures (m)
inline uint8_t PATINE[41][3] = { { 190, 182, 168 }, { 110, 93, 75 }, { 110, 93, 75 }, { 155, 114, 54 }, { 199, 169, 127 }, { 115, 91, 85 }, { 88, 67, 56 }, { 88, 67, 56 }, { 199, 169, 127 }, { 199, 169, 127 }, { 214, 198, 175 }, { 161, 145, 125 }, { 88, 99, 93 }, { 129, 121, 97 }, { 101, 96, 84 }, { 173, 173, 173 }, { 199, 169, 127 }, { 196, 132, 111 }, { 129, 121, 97 }, { 146, 117, 78 }, { 152, 147, 134 }, { 182, 173, 146 }, { 182, 173, 146 }, { 173, 173, 173 }, { 194, 170, 139 }, { 204, 200, 185 }, { 200, 200, 200 }, { 166, 142, 136 }, { 146, 117, 78 }, { 236, 193, 129 }, { 199, 169, 127 }, { 129, 121, 97 }, { 161, 145, 125 }, { 140, 130, 115 }, { 150, 140, 120 }, { 214, 198, 175 }, { 55, 48, 41 }, { 140, 81, 54 }, { 113, 56, 32 }, { 49, 49, 49 }, { 155, 111, 98 } };      // roches.hpp
inline float Point::Patine(int k) const
{
	static const float TENDRE[2][3] = { { .86f, .68f, .56f }, { .97f, .90f, .78f } }, FERME[2][3] = { { 1.12f, 1.10f, 1.06f }, { 1.16f, 1.11f, 1.02f } }; const int m = MATIERE[std::min<int>(roche, 40)] == 2;      // les bancs tendres sont plus rouges et plus sombres que les durs
	return Mele(PATINE[std::min<int>(roche, 40)][k], PATINE[std::min<int>(autre, 40)][k], mele) * (banc < 0.f ? 1.f : Mele(TENDRE[m][k], FERME[m][k], banc));
}
/** Deux matieres et la part de la seconde, en un nombre qui s'interpole : un triangle n'a qu'une paire. Le reste tient dans les demi-precisions des UV d'Unreal. */
inline float Paire(int un, int deux, float part) { if (un > deux) { std::swap(un, deux); part = 1.f - part; } if (un == deux) { part = deux ? 1.f : 0.f; (deux ? un : deux) = deux ? 0 : 1; } return deux * (deux - 1) / 2 + un + .03125f + .9375f * part; }
inline const float LIT[41] = { 0.f, 0.f, 0.f, 0.f, 20.f, 30.f, 15.f, 8.f, 30.f, 5.f, 1.f, .05f, .05f, .005f, .005f, 0.f, 2.f, 2.f, .4f, 3.f, .005f, .2f, .5f, 1.f, .7f, .6f, 1.f, .4f, .3f, .1f, 0.f, 0.f, .5f, 0.f, .01f, .1f, 0.f, 0.f, 0.f, 2.f, .05f }, JOINT[41] = { 4.f, 2.f, 2.f, .6f, 2.f, 1.f, .8f, .8f, 3.f, 2.f, .6f, 1.5f, 1.f, .6f, .3f, 1.5f, 2.f, 4.f, .5f, 4.f, .1f, .2f, 1.f, 2.f, 1.f, .3f, 2.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, .05f, .1f };

/** La trame d'une chaine, qui tourne doucement d'un pays a l'autre : u (m) en travers des plis, v le long. */
inline void Trame(double x, double y, uint32_t s, double& u, double& v)
{
	const double a = 6.2832 * Sort(3, 7, s + 240), c = std::cos(a), d = std::sin(a), X = x + 26000. * Bruit(x / 70000., y / 70000., s + 240).v, Y = y + 26000. * Bruit(x / 70000., y / 70000., s + 241).v; u = X * c + Y * d; v = Y * c - X * d;
}
/** Un repere pour les fractures debout de la roche, dont la direction tourne d'un massif a l'autre. Il ne faut pas tourner x et y d'un angle qui change : a des milliers de km de l'origine, les fractures se resserreraient a l'infini. */
inline void Fractures(double x, double y, uint32_t s, double& u, double& v)
{
	const double a = 6.2832 * Sort(5, 9, s + 260), c = std::cos(a), d = std::sin(a), X = x + 7000. * Bruit(x / 21000., y / 21000., s + 260).v, Y = y + 7000. * Bruit(x / 21000., y / 21000., s + 259).v; u = X * c + Y * d; v = Y * c - X * d;
}
/** Des couches presque a plat sous les plateaux ; sous les montagnes, des plis de 4 a 9 km de large, bien plus longs, qui les penchent de 20 degres en moyenne. Rend l'altitude (m) a ajouter pour savoir dans quel banc on est. */
inline double Pendage(double x, double y, uint32_t s, float rude)
{
	double h = .012 * x + .007 * y + Mele(70.f, 420.f, Lisse(250.f, 600.f, rude)) * Bruit(x / 9000., y / 9000., s + 202).v; const float plis = Lisse(380.f, 560.f, rude); if (plis <= 0.f) return h;
	double u, v; Trame(x, y, s, u, v); return h + plis * (2600. * Bruit(u / 9000., v / 42000., s + 242).v + 900. * Bruit(u / 3600., v / 20000., s + 243).v);
}
/** Ce que les couches d'une montagne changent a la durete, de -1 a 1 : des formations de plus d'un kilometre, des barres de quelques centaines de metres, des bancs. Rien de plus fin que pas. */
inline float Couches(double d, float pas)
{
	float v = 0.f; for (const auto& [T, k] : { std::pair(1300., .8f), std::pair(430., .9f), std::pair(140., .6f), std::pair(45., .4f) }) if (T > pas) v += k * Bruit(d / T, 3.7, 80 + uint32_t(T)).v; return Borne(2.2f * v, -1.f, 1.f);
}
/** Un versant coupe dans des couches : un banc dur y fait une barre, un banc tendre un replat. d : l'altitude dans les couches ; rend de combien la deplacer (m). */
inline float Gradin(double d)
{
	float r = 0.f; for (const double T : { 150., 47. }) { const double t = d / T + .5 * Bruit(d / (2.6 * T), 5.1, 91).v; const int k = int(std::floor(t)); const float u = float(t - k), c = .15f + .25f * Sort(k, int(T), 92), o = Sort(k, int(T), 93), g = 1.f - .85f * o * o; r += float(T) * ((u < 1.f - c ? g * u : 1.f - (1.f - u) * (1.f - g * (1.f - c)) / c) - u); } return r;
}
/** Ce que les couches pesent dans chaque famille de roche : presque rien dans le schiste, tout dans le calcaire, ou un banc fait une barre. Le granite n'en a pas. */
inline float Lite(int roche) { static const float K[6] = { .50f, .50f, 1.f, .80f, 0.f, .40f }; return LIT[std::min(roche, 40)] > 0.f ? K[std::min<int>(MATIERE[std::min(roche, 40)], 5)] : 0.f; }
/** 1 au milieu d'une zone de faille, ou la roche est broyee sur large metres de chaque cote : une famille le long des plis, deux en travers. */
inline float Faille(double x, double y, uint32_t s, float large)
{
	double u, v; Trame(x, y, s, u, v); const double tord = 900. * Bruit(x / 5200., y / 5200., s + 251).v; float r = 0.f; for (int e = 0; e < 3; ++e)
	{
		const double a = e == 0 ? 0. : e == 1 ? .96 : -1.13, c = std::cos(a), d = std::sin(a), L = e ? 5200. : 6500.; const Bruit3 b = Bruit((u * c + v * d + tord) / L, (v * c - u * d) / (6. * L), s + 245 + e);
		r = std::max(r, Lisse(0.f, .45f, Bruit(u / 17000. + 17. * e, v / 17000., s + 248 + e).v + (e ? 0.f : .1f)) * (1.f - Lisse(.4f * large, large, std::fabs(b.v) * float(L) / (std::hypot(b.x, b.y / 6.f) + .05f))));
	}
	return r;
}
/** 1 dans un banc dur, qui fait falaise, 0 dans un banc tendre, qui fait talus. Le calcaire a les bancs les plus epais (Verdon, Vercors), puis le gres. */
inline float Dur(double d, int roche) { const double L = MATIERE[std::min(roche, 40)] == 2 ? 190. : 105.; return Lisse(-.12f, .12f, Bruit(d / L, 7.3, 77).v + .35f * Bruit(d / (.31 * L), 2.7, 78).v); }
/** 1 la ou des couches sont restees a plat, en plateau ; 0 dans une chaine, ou elles sont plissees. */
inline float Plateau(const Lieu& l) { return l.roche >= 16 && l.roche < 28 ? (1.f - Lisse(380.f, 480.f, l.rude)) * Lisse(0.f, .25f, l.pur) : 0.f; }

/** Le granite est coupe en compartiments de quelques centaines de metres : certains presque sans fracture, d'autres broyes. L'eau emporte les seconds, les premiers restent en domes (bornhardts : Twidale 1982). Rend 1 dans un compartiment massif. Le gneiss en a aussi, plus rarement. */
inline float Massif(double x, double y, uint32_t s, const Lieu& l)
{
	const float part = (l.roche == GRANITE ? .62f : l.roche == GNEISS ? .22f : 0.f) + .30f * Bruit(x / 14000., y / 14000., s + 230).v; if (part < .05f || (l.roche != GRANITE && l.roche != GNEISS)) return 0.f;
	constexpr double L = 950.; const double X = (x + 150. * Bruit(x / 700., y / 700., s + 231).v) / L, Y = (y + 150. * Bruit(x / 700., y / 700., s + 232).v) / L * .8; const int i = int(std::floor(X)), j = int(std::floor(Y)); float d1 = 9.f, d2 = 9.f; uint32_t qui = 0;
	for (int b = -1; b < 2; ++b) for (int a = -1; a < 2; ++a) { const uint32_t h = Melange(i + a, j + b, s + 233); const float u = float(X - i - a) - .1f - .8f * float(h & 0xffffu) * (1.f / 65535.f), v = float(Y - j - b) - .1f - .8f * float(h >> 16) * (1.f / 65535.f), d = std::sqrt(u * u + v * v); if (d < d1) { d2 = d1; d1 = d; qui = h; } else d2 = std::min(d2, d); }
	return float((qui * 0x9e3779b1u) >> 8) * (1.f / 16777216.f) < part ? Lisse(.06f, .34f, d2 - d1) * Lisse(0.f, .06f, l.pur) : 0.f;
}
/** Ou le granite fracture, pourri sur place puis lave de son arene, laisse ses noyaux en chaos de boules : autour des domes, en plaques, et nulle part ou les anciens glaciers ont balaye. */
inline float Chaos(double x, double y, uint32_t s, const Lieu& l, float h) { return l.roche != GRANITE ? 0.f : Lisse(.02f, .30f, Bruit(x / 420., y / 420., s + 235).v + .45f * Bruit(x / 130., y / 130., s + 236).v) * (1.f - Lisse(.35f, .7f, l.massif)) * (1.f - Lisse(-1100.f, -800.f, h - LigneNeiges(l))) * Lisse(0.f, .03f, l.pur) * (1.f - l.glace); }

/** Dunes d'un vent de direction fixe (u0, u1) : genre 0 transversales et barkhanes, 1 longitudinales, 2 etoiles ; s : reserve de sable, 0 a 1. */
inline float Champ(double x, double y, float s, double u0, double u1, int genre, float maille)
{
	const double a = x * u0 + y * u1, b = -x * u1 + y * u0; float z = 0.f; const float tr = .62f;
	if (genre == 0)
	{
		if (s > .35f) for (int k = 0; k < 2; ++k)      // transversales
		{
			const float M = k ? 52.f : 260.f, A = .055f * M, c = 1.f - A / tr / M; if (M < 4.f * maille) continue;
			const double q = a / M + (k ? .5f : .75f) * Bruit(b / (M * 2.4), a / (M * 6), 953 + k).v; const float f = float(q - std::floor(q)); z += Lisse(.35f, .75f, s) * A * (.25f + .75f * Lisse(-.4f, .2f, Bruit(b / (M * 2), q * .9, 957 + k).v)) * (f < c ? std::pow(f / c, 1.3f) : (1.f - f) / (1.f - c));
		}
		const float w = 1.f - Lisse(.45f, .7f, s);      // barkhanes
		if (w > 0.f) for (int e = 0; e < 2; ++e)
		{
			const double C = e ? 120. : 330.; const int I = int(std::floor(a / C)), J = int(std::floor(b / C));
			for (int j = -1; j < 2; ++j) for (int i = -1; i < 2; ++i)
			{
				const int p = I + i, o = J + j; if (Sort(p, o, 960 + e) > .15f + 1.1f * s) continue; const float G = float(C) * Mele(.32f, .72f, Sort(p, o, 962 + e)), A = .10f * G * Lisse(3.f, 9.f, G / maille); if (G < 4.f * maille) continue;
				const float X = float(a - (p + .5 + .5 * (Sort(p, o, 964 + e) - .5)) * C) / G, Y = float(b - (o + .5 + .5 * (Sort(p, o, 966 + e) - .5)) * C) / G; float t = A * (1.f - std::pow(X / (X > 0.f ? 1.f : .65f), 2.f) - 4.f * Y * Y); if (t <= 0.f) continue;
				const float d = .5f - std::hypot(X - .60f, Y); if (d > 0.f) t = std::min(t, std::max(0.f, t - tr * G * d)); z = std::max(z, w * t);
			}
		}
	}
	else if (genre == 1)
	{
		const float M = 450.f, A = .055f * M; if (M > 4.f * maille) { const double q = b / M + .75 * Bruit(a / (M * 7), b / (M * 1.6), 970).v; const float f = float(q - std::floor(q)); z = Lisse(.05f, .4f, s) * A * (.35f + .65f * Lisse(-.45f, .1f, Bruit(a / (M * 4), std::floor(q) * 7.3, 972).v)) * std::max(0.f, 1.f - std::pow(std::fabs(f - .5f) * .42f * M / A, 1.15f)); }
	}
	else
	{
		const double C = 950.; const int I = int(std::floor(a / C)), J = int(std::floor(b / C));      // en etoile
		for (int j = -1; j < 2; ++j) for (int i = -1; i < 2; ++i)
		{
			const int p = I + i, o = J + j; if (Sort(p, o, 980) > .35f + s) continue; const float G = float(C) * Mele(.38f, .62f, Sort(p, o, 981)), A = .16f * G * Lisse(3.f, 9.f, G / maille); if (G < 4.f * maille) continue;      // de loin, elles naissent peu a peu
			
			const float X = float(a - (p + .5 + .55 * (Sort(p, o, 982) - .5)) * C), Y = float(b - (o + .5 + .55 * (Sort(p, o, 983) - .5)) * C), d = std::hypot(X, Y) / G; if (d >= 1.f) continue; const int n = 3 + int(3.f * Sort(p, o, 984));
			const float t = std::atan2(Y, X) + 1.1f * d * (Sort(p, o, 985) - .5f) + .25f * Bruit(X / 160.f, Y / 160.f, 986).v, g = 6.2832f / float(n), k = t / g + Sort(p, o, 987), e = std::fabs(k - std::floor(k) - .5f) * g * d * G; z = std::max(z, std::min(A * std::pow(1.f - d, 1.25f), std::max(0.f, A * std::pow(1.f - d, .85f) - .5f * e)));
		}
	}
	return z;
}

/** Dunes : meme regle que relief.cpp, le vent des deux saisons v (sur les axes de la face) et la reserve de sable font le genre. La direction avance par seizieme de tour et se fond de l'un a l'autre : un vent qui tourne ne tord pas les dunes. */
inline float Dune(double x, double y, float s, const float* v, float maille)
{
	double u0 = v[0] + v[2], u1 = v[1] + v[3]; const float r = float(std::hypot(u0, u1) * .5); if (r < .025f) { u0 = -v[1]; u1 = v[0]; }
	const double q = std::atan2(u1, u0) * 8. / Pi, e = std::floor(q); const float t = Lisse(.40f, .60f, float(q - e)), g0 = Lisse(.74f, .86f, r), g2 = (1.f - Lisse(.30f, .40f, r)) * Lisse(.80f, .90f, s), G[3] = { g0, (1.f - g0) * (1.f - g2), (1.f - g0) * g2 }; float z = 0.f;
	for (int k = 0; k < 2; ++k) { const float w = k ? t : 1.f - t; const double a = (e + k) * Pi / 8.; if (w > 0.f) for (int g = 0; g < 3; ++g) if (G[g] > 0.f) z += w * G[g] * Champ(x, y, s, std::cos(a), std::sin(a), g, maille); }
	return z;
}

/** Le relief plus fin que 5 km, sur une face : ajoute a h et a la pente (gx, gy). maille : rien de plus petit n'est calcule, on ne le verrait pas. */
inline void Detail(double x, double y, uint32_t s, const Lieu& l, float maille, float& h, float& gx, float& gy, float debut = 1e9f, Lieu* fin = nullptr)      // debut : rien de plus large n'est ajoute, c'est deja dans h
{
	const auto Reste = [&l](float P) { return P <= 6.f ? 1.f : l.vrai && P > 90.f ? 0.f : 1.f - l.net; };      // ce qu'un vrai relief ne dit pas deja
	const float terre = .35f + .65f * Lisse(-40.f, 40.f, h), rivage = .22f + .78f * Lisse(0.f, 260.f, std::fabs(h)), glace = 1.f - .7f * Lisse(.3f, .7f, l.glace), mont = Lisse(50.f, 220.f, l.rude), sable = 1.f - .85f * Lisse(2.f, 12.f, l.sable), A = std::min(900.f, 7.f + 1.6f * l.rude) * terre * rivage * glace * sable * (1.f - l.bord);
	// les grandes formes : collines, chaines a aretes vives en montagne, et plateaux entailles de canyons la ou les couches sont a plat
	const float plateau = Plateau(l);
	float a = .80f * A; double f = 1. / 9400.; for (int k = 0; k < 3; ++k, a *= .5f, f *= 2.03) { if (1. / f < 2.f * maille) return;
		if (1. / f > debut) continue;
		const Bruit3 b = Bruit(x * f, y * f, s + k); const float q = std::sqrt(b.v * b.v + .012f), t = Borne((q - .09f) / .22f, 0.f, 1.f), m = Mele(Mele(1.f, -1.8f * b.v / q, mont), 1.1f * 6.f * t * (1.f - t) / .22f * b.v / q, plateau) * a; h += Mele(Mele(b.v, .55f - 1.8f * q, mont), 1.1f * t * t * (3.f - 2.f * t) - .8f, plateau) * a;      // q : |b.v| arrondi, sinon les ravins changeraient de sens d'un coup sur l'arete
		 gx += m * float(f) * b.x; gy += m * float(f) * b.y; }
	// les ravins descendent la pente, chaque taille creuse les flancs de la precedente
	const float lisse = (1.f - .85f * std::max(l.eboulis, l.lit)) * (1.f - .93f * l.massif); float g = .30f * A; f = 1. / 3900.;      // lisse : un cone d'eboulis est regulier, un dome aussi
	 float px = gx, py = gy;
	for (int k = 0; k < 9; ++k, g *= .48f, f *= 1.93)
	{
		if (1. / f < 2.5f * maille) break;
		if (1. / f > debut) continue;
		const float p = std::sqrt(px * px + py * py), w = Reste(float(1. / f)) * std::max(std::min(g, .055f / float(f)) * Lisse(.01f, .30f, p) * (1.f - .8f * Lisse(.6f, 1.2f, p)), debut < 1e8f && f < .025 ? .050f / float(f) * Lisse(.45f, .85f, p) * glace : 0.f) * lisse;      // une pente deja raide ne se creuse plus, sauf en couloirs dans les vraies parois
		 if (w < .02f) continue;
		const Bruit3 r = Ravins(x * f, y * f, px, py, s + 40 + k); const float m = float(f) * w; h += w * (r.v - .25f); px += m * r.x; py += m * r.y;
	}
	// Une paroi : des couloirs et des contreforts a aretes vives descendent la pente, puis des vires et des ressauts la coupent en travers
	if (const float p = std::sqrt(px * px + py * py), roche = Lisse(.50f, .95f, p) * glace * sable * lisse - .005f; fin && roche > 0.f)      // un seuil ou tout part de zero, sinon une marche se voit
	{
		const float nue = Lisse(.05f, .45f, roche); fin->nu = std::max(fin->nu, nue); int e = 0; for (const float P : { 210.f, 80.f, 31.f })
		{
			if (P < 3.f * maille) break; ++e; const float reste = Reste(P); if (reste <= 0.f) continue; const float tord = .20f * P; const double X = (x + tord * Bruit(x / (1.7 * P), y / (1.7 * P), s + 160 + e).v) / P, Y = (y + tord * Bruit(x / (1.7 * P), y / (1.7 * P), s + 165 + e).v) / P;
			const Bruit3 b = Ravins(X, Y, px, py, s + 170 + e); const float v = Borne(b.v, -.995f, .995f), t = std::acos(-v) * .31831f, k = reste * roche * nue * .17f * P * (.45f + 1.1f * Lisse(-.35f, .35f, Bruit(x / (5. * P), y / (5. * P), s + 175 + e).v)), m = k * .31831f / (P * std::sqrt(1.f - v * v) + .12f * P); h += k * (t - .5f); px += m * b.x; py += m * b.y;
		}
		for (const float L : { 84.f, 27.f })
		{
			if (L < 5.f * maille * p) break; const float reste = Reste(L); if (reste <= 0.f) continue; const double d = h / L + .9 * Bruit(x / (4.5 * L), y / (4.5 * L), s + 180 + int(L)).v + .25 * Bruit(x / L, y / L, s + 181 + int(L)).v + (.11 * x + .07 * y) / L; const float t = float(d - std::floor(d)), k = reste * roche * .75f * Lisse(-.4f, .25f, Bruit(x / (8. * L), y / (8. * L), s + 182 + int(L)).v), u = Borne((t - .22f) / .56f, 0.f, 1.f), q = 1.f + k * (6.f * u * (1.f - u) / .56f - 1.f);
			h += k * L * (u * u * (3.f - 2.f * u) - t); px *= q; py *= q;
		}
	}
	// Des couches a plat : chaque banc dur fait une corniche, chaque banc tendre un talus ou une vire, du fond du canyon jusqu'au plateau
	if (fin && plateau > 0.f) if (const float fort = plateau * glace * sable * lisse * (1.f - l.eboulis) * Lisse(.10f, .30f, std::sqrt(px * px + py * py)); fort > 0.f)
	{
		const double pend = Pendage(x, y, s, l.rude); for (const float L_ : { 88.f, 26.f, 7.5f })
		{
			const float L = L_ * (MATIERE[l.roche] == 2 ? 1.8f : 1.f); if (L < 2.5f * maille) break; const double d = (h + pend) / L + .35 * Bruit(x / (40. * L), y / (40. * L), s + 190 + int(L)).v + .14 * Bruit(x / (3.2 * L), y / (3.2 * L), s + 195 + int(L)).v + .05 * Bruit(x / L, y / L, s + 191 + int(L)).v; const int i = int(std::floor(d)); const float t = float(d - i), m = .30f + .4f * Sort(i, int(L), 79), g_ = .13f, u = Borne((t - m + g_) / (2.f * g_), 0.f, 1.f), k = fort * (L_ > 50.f ? .88f : .7f) * Lisse(-.45f, .1f, Bruit(x / (14. * L), y / (14. * L) + 7. * i, s + 197).v), q = 1.f + k * (6.f * u * (1.f - u) / (2.f * g_) - 1.f);
			h += k * L * (u * u * (3.f - 2.f * u) - t); px *= q; py *= q;
		}
	}
	if (fin && plateau > 0.f) fin->banc = Mele(.5f, Dur(h * 2.6 + 2.6 * Pendage(x, y, s, l.rude), l.roche), plateau);
	// la roche affleure en bosses au milieu de la terre et des eboulis, de plus en plus quand la pente se raidit
	const float penche = std::sqrt(px * px + py * py); if (const float p = penche; fin && p > .22f)
	{
		const float fort = .12f * Lisse(.22f, .60f, p) * (1.f - .8f * Lisse(.65f, 1.05f, p)) * glace * sable * lisse, seuil = Mele(.62f, -.22f, Lisse(.25f, 1.05f, p)) - .35f * Bruit(x / 640., y / 640., s + 80).v; int e = 0;
		for (const float P : { 150.f, 57.f, 21.f })
		{
			if (P < 2.5f * maille) break; const float reste = Reste(P); if (reste <= 0.f) { ++e; continue; }
			const Bruit3 b = Bruit(x / P, y / P, s + 81 + e), c = Bruit(x * 3.3 / P, y * 3.3 / P, s + 91 + e); ++e; const float v = b.v + .26f * c.v, u = Borne((v - seuil) / .40f, 0.f, 1.f), q = u * u * (3.f - 2.f * u), m = reste * fort * 6.f * u * (1.f - u) / .40f;
			h += reste * fort * P * (q - .4f); px += m * (b.x + .86f * c.x); py += m * (b.y + .86f * c.y); fin->nu = std::max(fin->nu, reste * q * Lisse(.22f, .45f, p) * glace * sable * lisse);
		}
	}
	// La glace qui plonge se fend en travers ; la ou elle tombe, elle se brise en blocs, les seracs. Les bords s'etalent sur plusieurs mailles, sinon ils feraient des dents de scie
	if (const float p = std::sqrt(px * px + py * py); fin && l.glace > .5f && maille < 18.f && p > .07f)
	{
		const float chute = Lisse(.26f, .46f, p + .10f * Bruit(x / 210., y / 210., s + 73).v) * Lisse(-.5f, 4.f, l.bombe + 6.f * Bruit(x / 340., y / 340., s + 78).v) * Lisse(.5f, 1.f, l.glace) * (1.f - l.vrai);      // le petit glacier du Perdiguere, trop mince, se fend sans tomber en blocs
		if (maille < 5.f && chute < 1.f) for (int e = 0; e < 2; ++e)
		{
			const double P = e ? 23. : 58.; const float large = (e ? 1.1f : 3.2f) * Borne(1.6f * (Bruit(x / 95., y / 95., s + 72 + 5 * e).v + .25f * Lisse(.08f, .25f, p) - (e ? .30f : .22f)), 0.f, 1.f); if (large < .15f) continue;
			const float v = Ravins(x / P + .05 * Bruit(x / 9., y / 9., s + 74).v, y / P, -py, px, s + 70 + e).v, d = float(P) * .1592f * std::acos(Borne(-v, -1.f, 1.f)), bord = std::max(.5f, 2.f * maille), c = (1.f - Lisse(large, large + bord, d)) * (1.f - chute) * Borne(1.5f * large / maille, 0.f, 1.f);
			h -= (e ? 5.f : 16.f) * std::min(1.f, large) * c; fin->creux = std::max(fin->creux, c * std::min(1.f, large));
		}
		if (chute > 0.f) for (const float P : { 46.f, 17.f, 6.f })
		{
			if (P < 2.6f * maille) break;
			float fente, qui; const float casse = (P > 40.f ? 1.f : P > 10.f ? .7f : .3f) * chute * (.25f + 1.15f * Lisse(-.35f, .35f, Bruit(x / (3.5 * P), y / (3.5 * P), s + 77).v)), k = casse * (1.f - Lisse(.10f * P, .26f * P, maille)), r = Facette(.8 * x + .6 * y + .45 * P * Bruit(x / P, y / P, s + 75).v, .8 * y - .6 * x, P, .8f, s + 76, fente, &qui), bord = std::max(.09f * P, 3.f * maille), c = 1.f - Lisse(.02f * P, .02f * P + bord, fente);
			h += k * P * ((.55f * (qui - .5f) + .22f * std::min(r, .12f)) * (1.f - c) - .36f * c);      // des blocs au dessus presque plat, chacun a sa hauteur : des pyramides feraient des aiguilles
			fin->creux = std::max(fin->creux, std::min(1.f, casse) * (1.f - Lisse(.22f * P, .38f * P, maille)) * c * (P > 10.f ? 1.f : .5f));
		}
	}
	gx = px; gy = py;
	if (fin && l.chaos > 0.f) for (const float P : { 38.f, 15.f }) { if (P < 3.f * maille) break; const float v = Bruit(x / P, y / P, s + 237).v; h += l.chaos * lisse * .22f * P * Lisse(-.15f, .55f, v); }      // un chaos : des tas de boules, que Tombe pose
	// les bosses du sol ; celles de la roche, Pousse les fait : sur une paroi, une altitude qui ondule ferait des plis de rideau
	a = .35f * (1.f - .8f * Lisse(.45f, 1.1f, penche)) * (.4f + .6f * std::min(1.f, A / 60.f)) * sable * (l.glace > .5f ? 2.f : 1.f); f = 1. / 46.;
	for (int k = 0; k < 9; ++k, a *= .47f, f *= 2.1) { if (1. / f < 2.f * maille) return; if (k == 6) a = .02f * sable; h += Reste(float(1. / f)) * a * Bruit(x * f, y * f, s + 60 + k).v; }      // sous le metre, les mottes : deux centimetres
}

/** De combien de metres la roche sort du versant, vers dehors (comme paroi.cpp) : une paroi garde ainsi ses faces, ses surplombs et ses fissures, la ou une altitude seule ferait des rideaux. roc : part de roche nue, qui porte les petites faces ; les grandes suivent le versant. ombre : clarte de chaque creux et de chaque face, 1 en moyenne. */
inline float Pousse(double x, double y, float h, float gx, float gy, const Lieu& l, float maille, uint32_t s, float roc, float& ombre)
{
	const float p2 = gx * gx + gy * gy, p = std::sqrt(p2); auto Lite = [](int o) { const float e = LIT[std::min(o, 40)]; return e > 0.f && e < 4.f ? 1.f : 0.f; }; const float banc = Mele(Lite(l.roche), Lite(l.autre), .5f * (1.f - Lisse(0.f, .015f, l.pur))); ombre = 1.f; float sort = 0.f, ton = 0.f;
	const float plat = 1.f - Lisse(.35f, .75f, p), cote = Lisse(.36f, .64f, gy * gy / (p2 + 1e-9f)), grand = Lisse(.35f, .85f, p) * (1.f - .55f * l.fin) * (1.f - l.massif), zone = .65f + .45f * Lisse(-.3f, .3f, Bruit(x / 130., y / 130., s + 110).v), fort = zone * (1.f - .85f * l.massif) * (1.f + .5f * l.crete) * Mele(1.f, .55f, banc), flou = 7.f * Bruit((x + .7 * h) / 90., (y - .6 * h) / 90., s + 111).v + 1.1f * Bruit((x + .7 * h) / 13., (y - .6 * h) / 13., s + 112).v;
	auto Casse = [&](double u, double v, float poids)      // vue de face : u le long de la paroi, v vers le haut
	{
		static const float TAILLE[7] = { 66.f, 23.f, 8.5f, 3.1f, 1.15f, .42f, .17f }, FORT[7] = { .32f, .50f, .70f, .80f, .90f, .95f, .80f }, BIAIS[7] = { .1f, -.12f, .22f, .4f, -.2f, .5f, -.6f }; u += flou + .15 * v; v += .7 * flou;
		for (int k = 0; k < 7; ++k)
		{
			const float L = TAILLE[k], voit = 1.f - Lisse(.24f * L, .45f * L, maille); if (voit <= 0.f) break;
			float fente, qui; const float r = Facette(u + BIAIS[k] * v, v, L, k < 3 ? 1.6f : 1.2f, s + 120 + 3 * k, fente, &qui), c = 1.f - Lisse(0.f, std::max(.05f * L, 1.2f * maille), fente), f = poids * voit * (k < 2 ? grand : roc) * (k < 1 ? 1.f : fort) * (l.vrai ? 1.f - l.net * (k < 2 ? 1.f : k < 3 ? .6f : 0.f) : 1.f);
			sort += f * L * (FORT[k] * r - .05f * c * std::min(1.f, 8.f / L)); ton += f * (.55f * r - .16f * c + .16f * (qui - .5f));
		}
	};
	if (plat < 1.f) { if (cote < 1.f) Casse(y, h, (1.f - plat) * (1.f - cote)); if (cote > 0.f) Casse(x + 500., h, (1.f - plat) * cote); }
	if (plat > 0.f) Casse(.8 * x + .6 * y, .8 * y - .6 * x, .30f * plat);
	if (l.massif > 0.f) for (int k = 0; k < 3; ++k)      // un dome s'ecaille : des dalles courbes, paralleles a sa surface, dont les bords font des marches en arc ; et l'eau y laisse de longues coulees sombres
	{
		static const float LARGE[3] = { 210.f, 64.f, 19.f }, MARCHE[3] = { 3.2f, 1.1f, .32f }; if (LARGE[k] < 6.f * maille) break; const float q = 3.f * Bruit((x + .5 * h) / LARGE[k], (y - .4 * h) / LARGE[k], s + 240 + k).v + .25f * Bruit(x / (.2 * LARGE[k]), y / (.2 * LARGE[k]), s + 243 + k).v, t = q - std::floor(q), bord = Lisse(0.f, std::max(.05f, 8.f * maille / LARGE[k]), t); sort += l.massif * MARCHE[k] * (bord - t); ton -= .22f * l.massif * (1.f - bord) * Lisse(.1f, .5f, p);
	}
	if (l.massif > 0.f && p > .3f && maille < 4.f) for (const float P : { 17.f, 6.f }) if (P > 3.f * maille) ton -= .34f * l.massif * Lisse(.3f, .7f, p) * Lisse(.35f, .95f, Ravins(x / P, y / P, gx, gy, s + 250).v) * Lisse(0.f, .4f, Bruit(x / 75., y / 75., s + 251).v);
	if (banc > 0.f) for (int k = 0; k < 4; ++k)      // des bancs : chacun avance ou recule, un joint creux le separe du suivant, des cassures debout le coupent en blocs
	{
		static const float TAILLE[4] = { 27.f, 7.f, 1.8f, .45f }, FORT[4] = { .20f, .19f, .26f, .32f }; const float L = TAILLE[k], voit = (1.f - Lisse(.18f * L, .40f * L, maille)) * (1.f - .6f * plat) * (k < 1 ? grand : roc) * banc; if (voit <= 0.f) continue;
		const double d = h + .06 * x + .035 * y + 90. * Bruit(x / 7000., y / 7000., s + 202).v, m = d / L + .55 * Bruit(x / (9. * L), y / (9. * L), s + 150 + k).v; const int i = int(std::floor(m)); const float t = float(m - i), large = std::max(.07f, 1.5f * maille / L), bord = std::min(t, 1.f - t);
		auto Banc = [&](int q) { const float w = L * (1.4f + 2.2f * Sort(q, k, s + 151)), a = Sort(q, k, s + 152); const double u = (x * .9 + y * .43) / w + 9. * a, v = (y * .9 - x * .43) / w; const int iu = int(std::floor(u)), iv = int(std::floor(v)); const float b = float(std::min(std::min(u - iu, 1. - (u - iu)), std::min(v - iv, 1. - (v - iv)))) * w; return (a - .5f) + .7f * (Sort(iu * 31 + q, iv, s + 153 + k) - .5f) * Lisse(0.f, std::max(.06f * L, 1.3f * maille), b); };
		float v = Banc(i); if (bord < large) { const float n = Banc(t < .5f ? i - 1 : i + 1); v = Mele(.5f * (v + n), v, Lisse(0.f, large, bord)); } const float joint = 1.f - Lisse(0.f, large + .04f, bord);
		sort += voit * L * (FORT[k] * v - .05f * joint); ton += voit * (.22f * v - .14f * joint + .10f * (Sort(i, k, s + 155) - .5f));
	}
	ombre = Borne(1.f + ton, .5f, 1.35f); return sort;
}

/** Comment chaque roche se taille a 4 m, regle sur vingt-trois massifs mesures par l'IGN (massifs.py). dur : durete ; bosse, faille : relief des pans et creux des fractures (m) ;
 *  duree : de l'usure ; eboulis : plus il est grand, plus il y en a ; source : pluie qu'il faut pour commencer un couloir (m3/an) ; tenue, rampe : Creuse, dans Erosion.h ; ecarte : de la roche broyee a la roche saine, ecart de durete ; enfouit : ce que les pierres tombees cachent d'une bosse, de 0 a 1. */
struct Taillant { float dur, bosse, faille, duree, eboulis, source, tenue, rampe, ecarte, enfouit; };
inline Taillant LeTaillant(int roche)
{
#ifdef REGLE
	return REGLE;
#endif
	static const Taillant T[6] = { { 0.9f, 48.8f, 19.3f, 3350.f, 0.794f, 3020.f, 1.87f, 0.0995f, 0.592f, 0.45f }, { 0.9f, 17.f, 9.51f, 2996.f, 0.748f, 2410.f, 2.11f, 0.119f, 0.523f, 0.43f }, { 0.861f, 21.7f, 14.3f, 2500.f, 0.92f, 2610.f, 1.73f, 0.207f, 0.804f, 0.562f }, { 0.612f, 20.3f, 13.1f, 2580.f, 0.85f, 2580.f, 1.66f, 0.153f, 0.727f, 0.543f }, { 0.612f, 20.3f, 13.1f, 2580.f, 0.85f, 2580.f, 1.66f, 0.153f, 0.727f, 0.543f }, { 0.851f, 16.f, 5.99f, 3180.f, 0.64f, 3120.f, 2.19f, 0.101f, 0.513f, 0.531f } };      // granite et gneiss, lave, calcaire, gres, (rien), schiste
	return T[std::min<int>(MATIERE[std::min(roche, 40)], 5)];
}

/** Le relief creuse par l'eau et la glace sur 19,5 km de cote, a 33 m (Erosion.h le calcule), et ses versions plus grossieres. x, y : metres sur la face, depuis son centre. */
struct Carreau
{
	static constexpr int N = 600, B = 64, M = N + 2 * B, ETAGES = 4; static constexpr double COTE_M = Pi / 2. * R / 512., PAS = COTE_M / N;      // B : points gardes au-dela du bord, ou l'on se fond avec le voisin
	std::vector<float> h[ETAGES], lac; std::vector<uint8_t> glace, eboulis;      // lac : niveau de l'eau, -1e9 a sec ; epaisseur de glace, par 2 m, et d'eboulis, par quart de metre
	struct Bief { float x, y, u, v, z, w, q, p, c, d; }; std::vector<Bief> Biefs; static constexpr int K = M / 4; std::vector<uint32_t> Debut; std::vector<uint32_t> Liste;      // un bout de riviere, d'un point a l'autre : places (en points), altitudes, debits (m3/s), vitesses (m/s). Debut, Liste : ceux qui passent pres de chaque case de quatre points
	static float Large(float q) { return 7.f * std::sqrt(q); }
	static float Fond(float q) { return .4f * std::pow(q, .36f); }      // largeur et profondeur d'une riviere de debit q (Leopold et Maddock 1953)
	static float Vite(float q, float pente) { return std::min(12.f * std::pow(Fond(q), .667f) * std::sqrt(std::max(pente, 1e-4f)), 6.f); }      // Manning, pour un lit de blocs
	void Range()
	{
		for (int tour = 0; tour < 2; ++tour)
		{
			if (!tour) Debut.assign(K * K + 1, 0); else { for (int k = 0; k < K * K; ++k) Debut[k + 1] += Debut[k]; Liste.resize(Debut[K * K]); }
			for (size_t i = Biefs.size(); i--;) { const Bief& b = Biefs[i]; const float r = (1.6f * Large(b.p) + 16.f) / float(PAS); for (int y = std::max(0, int((std::min(b.y, b.v) - r) / 4.f)); y <= std::min(K - 1, int((std::max(b.y, b.v) + r) / 4.f)); ++y) for (int x = std::max(0, int((std::min(b.x, b.u) - r) / 4.f)); x <= std::min(K - 1, int((std::max(b.x, b.u) + r) / 4.f)); ++x) { if (!tour) ++Debut[y * K + x]; else Liste[--Debut[y * K + x]] = uint32_t(i); } }
		}
	}
	/** La riviere la plus proche : distance a sa rive (m, negative dans l'eau), largeur, niveau de l'eau, et le courant (m/s) vers x et y. Rien a moins de maille : faux. */
	bool Coule(double u, double v, float maille, float& bord, float& large, float& niveau, float* court) const
	{
		const float x = float(u + B), y = float(v + B); const int i = int(x) / 4, j = int(y) / 4; if (Debut.empty() || x < 0.f || y < 0.f || i >= K || j >= K) return false; bord = 1e9f;
		for (uint32_t k = Debut[j * K + i]; k < Debut[j * K + i + 1]; ++k)
		{
			const Bief& b = Biefs[Liste[k]]; const float dx = b.u - b.x, dy = b.v - b.y, l2 = dx * dx + dy * dy + 1e-6f, t = Borne(((x - b.x) * dx + (y - b.y) * dy) / l2, 0.f, 1.f), q = Mele(b.q, b.p, t), L = Large(q); if (L < .35f * maille) continue;
			const float d = std::hypot(x - b.x - t * dx, y - b.y - t * dy) * float(PAS) - .5f * L; if (d >= bord) continue;
			const float l = std::sqrt(l2), vite = Mele(b.c, b.d, t); bord = d; large = L; niveau = Mele(b.z, b.w, t) - .1f - .5f * Fond(q); court[0] = dx / l * vite; court[1] = dy / l * vite;
		}
		return bord < 1e8f;
	}
	void Pose(const std::vector<float>& sol, const std::vector<float>& g, const std::vector<float>& e_, int n, bool bGlace = true)      // bGlace : g est une epaisseur de glace, a ajouter au sol ; sinon, sur un carreau fin, une part d'arete
	{
		const int b = (n - M) / 2; h[0].resize(M * M); glace.resize(M * M); eboulis.resize(M * M);
		for (int j = 0; j < M; ++j) for (int i = 0; i < M; ++i) { const size_t k = size_t(j + b) * n + i + b; const int a = j * M + i; h[0][a] = sol[k] + (bGlace ? g[k] : 0.f); glace[a] = uint8_t(Borne(g[k] * .5f + .5f, 0.f, 255.f)); eboulis[a] = uint8_t(Borne(4.f * e_[k] + .5f, 0.f, 255.f)); }
		for (int e = 1; e < ETAGES; ++e) { const int m = M >> e, d = 2 * m; h[e].resize(m * m); for (int j = 0; j < m; ++j) for (int i = 0; i < m; ++i) { const float* p = &h[e - 1][(2 * j * d + 2 * i)]; h[e][j * m + i] = .25f * (p[0] + p[1] + p[d] + p[d + 1]); } }
	}
	/** u, v : en points, depuis le coin du carreau. Courbe cubique : des pentes sans cassure. */
	void Lis(double u, double v, float maille, float& z, float& gx, float& gy, float& gl, float& q, float& crete) const
	{
		int e = 0; while (e < ETAGES - 1 && maille > 1.5 * PAS * (1 << e)) ++e;
		const int m = M >> e; const double x = std::min(std::max((u + B) / (1 << e) - .5, 1.), m - 2.001), y = std::min(std::max((v + B) / (1 << e) - .5, 1.), m - 2.001); const int i = int(x), j = int(y); float wx[4], dx[4], wy[4], dy[4]; Spline(float(x - i), wx, dx); Spline(float(y - j), wy, dy); z = gx = gy = 0.f;
		for (int b = 0; b < 4; ++b) { const float* p = &h[e][size_t(j + b - 1) * m + i - 1]; z += wy[b] * (wx[0] * p[0] + wx[1] * p[1] + wx[2] * p[2] + wx[3] * p[3]); gx += wy[b] * (dx[0] * p[0] + dx[1] * p[1] + dx[2] * p[2] + dx[3] * p[3]); gy += dy[b] * (wx[0] * p[0] + wx[1] * p[1] + wx[2] * p[2] + wx[3] * p[3]); }
		const float k = 1.f / float(PAS * (1 << e)); gx *= k; gy *= k;
		crete = 0.f; if (e == 0) { const float* p = &h[0][size_t(j) * m + i]; const float s = float(x - i), t = float(y - j); auto Bosse = [&](const float* a) { return a[-1] + a[1] + a[-m] + a[m] - 4.f * a[0]; }; crete = Lisse(.012f, .030f, -float(k * k) * ((Bosse(p) * (1.f - s) + Bosse(p + 1) * s) * (1.f - t) + (Bosse(p + m) * (1.f - s) + Bosse(p + m + 1) * s) * t)); }      // une arete : le sol y tombe des deux cotes
		const double X = std::min(std::max(u + B - .5, 0.), M - 1.001), Y = std::min(std::max(v + B - .5, 0.), M - 1.001); const int a = int(Y) * M + int(X); const float s = float(X - int(X)), t = float(Y - int(Y));
		auto Deux = [&](const std::vector<uint8_t>& c) { return (c[a] * (1.f - s) + c[a + 1] * s) * (1.f - t) + (c[a + M] * (1.f - s) + c[a + M + 1] * s) * t; }; gl = 2.f * Deux(glace); q = .25f * Deux(eboulis);
	}
};

/** Les carreaux deja calcules. Un seul fil en ajoute ; tous peuvent lire en meme temps. */
struct Carreaux
{
	static constexpr int CASES = 1024; struct FCase { std::atomic<const Carreau*> c{ nullptr }; std::atomic<int64_t> cle{ -1 }; }; std::unique_ptr<FCase[]> Cases{ new FCase[CASES] }; std::vector<std::shared_ptr<const Carreau>> Garde; std::atomic<int> Nombre{ 0 }; std::vector<std::pair<int, std::shared_ptr<const Carreau>>> Morts; int Tour = 0;
	static int64_t Nom(int f, int i, int j) { return (int64_t(f) * 8192 + i + 512) * 8192 + j + 512; }
	static uint32_t Ou(int64_t k) { return Melange(int32_t(k >> 13), int32_t(k & 8191), 5) % CASES; }
	const Carreau* Lit(int f, int i, int j) const { const int64_t k = Nom(f, i, j); uint32_t a = Ou(k); for (int n = 0; n < CASES; ++n, a = (a + 1) % CASES) { const int64_t q = Cases[a].cle.load(std::memory_order_acquire); if (q == k) { const Carreau* c = Cases[a].c.load(std::memory_order_acquire); return Cases[a].cle.load(std::memory_order_acquire) == k ? c : nullptr; } if (q == -1) return nullptr; } return nullptr; }      // -2 : une place liberee, la file continue
	/** Oublie les carreaux trop loin : Loin(f, i, j). A appeler deux fois par seconde, du fil qui appelle Pose. D'autres fils lisent peut-etre encore le carreau, un millieme de seconde au plus : sa memoire n'est rendue que cent appels plus tard. */
	template<class L> void Oublie(const L& Loin)
	{
		++Tour; std::erase_if(Morts, [this](const auto& m) { return Tour - m.first > 100; });
		for (int a = 0; a < CASES; ++a)
		{
			const int64_t k = Cases[a].cle.load(); if (k < 0 || !Loin(int(k >> 26), int(k >> 13 & 8191) - 512, int(k & 8191) - 512)) continue;
			const auto g = std::find_if(Garde.begin(), Garde.end(), [&](const auto& c) { return c.get() == Cases[a].c.load(); }); Cases[a].cle.store(-2, std::memory_order_release); --Nombre; if (g != Garde.end()) { Morts.push_back({ Tour, std::move(*g) }); Garde.erase(g); }
		}
	}
	bool Pose(int f, int i, int j, std::shared_ptr<const Carreau> c) { if (Plein() || Lit(f, i, j)) return false; const int64_t k = Nom(f, i, j); uint32_t a = Ou(k); while (Cases[a].cle.load() >= 0) a = (a + 1) % CASES; Cases[a].c.store(c.get(), std::memory_order_release); Cases[a].cle.store(k, std::memory_order_release); Garde.push_back(std::move(c)); ++Nombre; return true; }
	bool Plein() const { return Nombre >= 300; }
};

/** Part du sol couverte de pierres, et si l'eau ou la glace les ont arrondies. Regle a l'oeil, sauf la pente ou un eboulis tient : 35 a 40 degres. */
inline void Pierres(const Lieu& l, float p, Point& r)
{
	const int s = l.ep < 1.f ? 255 : l.sol; r.roche = l.roche; r.autre = l.autre; r.mele = .5f * (1.f - Lisse(0.f, .010f + .05f * std::max(l.eboulis, l.lit), l.pur)); r.ronde = s == ALLUVIONS || s == MORAINE || s == SABLES_GLACE || s == SABLES_COTE || s == ROCHE_POURRIE;      // moins d'un metre de terre : la roche affleure
	const float k = s == EBOULIS || s == 255 ? .10f : s == MORAINE ? .08f : s == ALLUVIONS || s == SABLES_GLACE ? .05f : s == LATERITE ? .04f : s == SABLES_COTE || s == ROCHE_POURRIE ? .015f : 0.f;
	r.ronde = l.lit > .3f || (r.ronde && l.eboulis < .5f); r.pierres = (std::max({ k, .30f * l.lit, .72f * Lisse(0.f, .75f, l.eboulis) }) + .25f * Lisse(.28f, .62f, p) * (1.f - l.eboulis) * (s == DUNES || s == GLACE ? 0.f : 1.f)) * (1.f - Lisse(.85f, 1.1f, p)) * (1.f - Lisse(2.f, 8.f, l.sable)) * (1.f - .95f * l.massif);
	r.blocs = l.eboulis * (1.f - Lisse(.32f, .60f, p)) * (1.f - l.lit);      // les plus gros roulent le plus loin : ils finissent au pied de l'eboulis
}

/** Le sol au point n (direction depuis le centre). maille : distance (m) entre deux points calcules. pente : celle du sol dessine, si on la connait deja, sinon -1. */
struct Terrain
{
	Carte C; Vrai Perdi; mutable Carreaux Vastes, Fins, Pres;      // Vastes : les grandes vallees, a 260 m, jusqu'a l'horizon ; Pres : a 4 m, autour de celui qui marche
	Carreaux& Etage(int e) const { return e == 0 ? Vastes : e == 1 ? Fins : Pres; }
	static float Poids(double t) { constexpr float b = float(Carreau::B - 4) / Carreau::N; return Lisse(-b, b, float(t)) * Lisse(-b, b, float(1. - t)); }
	/** Les grandes vallees et les grands sommets (Etend, dans Erosion.h), la ou ils sont calcules. Rend leur part. aire : le bassin (km2) de ce qui coule la, puis la glace (m3/an) qui y passait au dernier age de glace, et qui y passe. */
	float Vaste(int f, double x, double y, float maille, float& h, float& gx, float& gy, float* aire = nullptr) const
	{
		if (!Vastes.Nombre) return 0.f; const double u = (x + Pi / 4. * R) / (8. * Carreau::COTE_M), v = (y + Pi / 4. * R) / (8. * Carreau::COTE_M); const int I = int(std::floor(u)), J = int(std::floor(v)); float p = 0.f, H_ = 0.f, X = 0.f, Y = 0.f, A[3] = { 0.f, 0.f, 0.f };
		for (int j = J - 1; j < J + 2; ++j) for (int i = I - 1; i < I + 2; ++i)
		{
			const float w = Poids(u - i) * Poids(v - j); if (w <= 0.f) continue; const Carreau* c = Vastes.Lit(f, i, j); if (!c) continue; float z, a, b, g, q, e; const double U = (u - i) * Carreau::N, V = (v - j) * Carreau::N; c->Lis(U, V, .125f * maille, z, a, b, g, q, e); p += w; H_ += w * z; X += w * a; Y += w * b;
			if (aire) for (int k = 0; k < 3; ++k) A[k] += w * c->lac[(k * Carreau::M + std::min(int(V + Carreau::B), Carreau::M - 1)) * Carreau::M + std::min(int(U + Carreau::B), Carreau::M - 1)];
		}
		if (p <= 0.f) return 0.f; const float k = 1.f / p; h = H_ * k; gx = .125f * X * k; gy = .125f * Y * k; if (aire) for (int q = 0; q < 3; ++q) aire[q] = A[q] * k; return std::min(p, 1.f);
	}
	/** Le relief fin la ou il est calcule, fondu dans celui de loin sur les bords. Rend la part du fin. */
	float Creuse(int f, double x, double y, Lieu& l, float maille, float& h, float& gx, float& gy, bool bPres = true) const
	{
		if (!Fins.Nombre) return 0.f;
		const double u = (x + Pi / 4. * R) / Carreau::COTE_M, v = (y + Pi / 4. * R) / Carreau::COTE_M; const int I = int(std::floor(u)), J = int(std::floor(v)); float p = 0.f, H_ = 0.f, X = 0.f, Y = 0.f, G = 0.f, Q = 0.f, K = 0.f, N = 0.f, pn = 0.f, B = 0.f, mieux = 0.f, ecart = 0.f; l.lac = -1e9f; l.rive = 1e9f;
		for (int j = J - 1; j < J + 2; ++j) for (int i = I - 1; i < I + 2; ++i) { const float w = Poids(u - i) * Poids(v - j); if (w <= 0.f) continue; const Carreau* c = Fins.Lit(f, i, j); if (!c) continue; float z, a, b, g, q, e; c->Lis((u - i) * Carreau::N, (v - j) * Carreau::N, maille, z, a, b, g, q, e); p += w; H_ += w * z; X += w * a; Y += w * b; G += w * g; Q += w * q; K += w * e; if (g > 3.f && maille < 18.f) { float bas = z; c->Lis((u - i) * Carreau::N, (v - j) * Carreau::N, 330.f, z, a, b, g, q, e); std::swap(z, bas); B += w * (z - bas); }
			if (const int ou = std::min(int((v - j) * Carreau::N + Carreau::B), Carreau::M - 1) * Carreau::M + std::min(int((u - i) * Carreau::N + Carreau::B), Carreau::M - 1); c->lac[ou] > -1e8f) { N += w * c->lac[ou]; pn += w; }
			if (w > mieux) { mieux = w; ecart = z; const double m = R / Carreau::PAS, sx = 7. * Bruit(x / 90., y / 90., 130).v + 2.2 * Bruit(x / 23., y / 23., 131).v, sy = 7. * Bruit(x / 90., y / 90., 132).v + 2.2 * Bruit(x / 23., y / 23., 133).v; if (!c->Coule((u - i) * Carreau::N + sx * m / R, (v - j) * Carreau::N + sy * m / R, maille, l.rive, l.large, l.niveau, l.court)) l.rive = 1e9f; }      // shortcut: au milieu du fondu de deux carreaux, une riviere peut sauter de quelques metres ; les recoudre si on le voit
		}
		if (p <= 0.f) return 0.f; const float k = 1.f / p; h = H_ * k; gx = X * k; gy = Y * k; l.glace = Lisse(3.f, 16.f, G * k); l.bombe = B * k; l.eboulis = Lisse(.4f, 2.5f, Q * k); l.crete = K * k * (1.f - l.eboulis); if (pn > .5f * p) l.lac = N / pn; l.niveau += h - ecart; if (l.rive < 1e8f) l.lit = 1.f - Lisse(0.f, 3.f + .5f * l.large, l.rive);
			if (bPres && Pres.Nombre && maille < 30.f) Affine(8. * u, 8. * v, f, l, maille, h, gx, gy); return std::min(p, 1.f);
	}
	/** L'etage a 4 m (Affine, dans Erosion.h), fondu dans celui a 33 m la ou il s'arrete. u, v : en carreaux fins. */
	void Affine(double u, double v, int f, Lieu& l, float maille, float& h, float& gx, float& gy) const
	{
		const int I = int(std::floor(u)), J = int(std::floor(v)); float p = 0.f, H_ = 0.f, X = 0.f, Y = 0.f, Q = 0.f, K = 0.f, L = 0.f;
		for (int j = J - 1; j < J + 2; ++j) for (int i = I - 1; i < I + 2; ++i)
		{
			const float w = Poids(u - i) * Poids(v - j); if (w <= 0.f) continue; const Carreau* c = Pres.Lit(f, i, j); if (!c || c->h[0].empty()) continue; float z, a, b, g, q, e; c->Lis((u - i) * Carreau::N, (v - j) * Carreau::N, 8.f * maille, z, a, b, g, q, e);
			p += w; H_ += w * z; X += w * a; Y += w * b; Q += w * q; K += w * g; if (maille < 12.f) { c->Lis((u - i) * Carreau::N, (v - j) * Carreau::N, 8.f * 24.f, z, a, b, g, q, e); L += w * z; }
		}
		if (p <= 0.f) return; const float k = 1.f / p; p = std::min(p, 1.f); h = Mele(h, H_ * k, p); gx = Mele(gx, 8.f * X * k, p); gy = Mele(gy, 8.f * Y * k, p); l.net = p; l.eboulis = Mele(l.eboulis, Lisse(.3f, 1.6f, Q * k), p); l.crete = Mele(l.crete, Borne(K * k / 400.f, 0.f, 1.f) * (1.f - l.eboulis), p); if (L > 0.f) l.combe = p * (L - H_) * k;      // ce qui est plus bas que ses alentours garde la neige
	}
	/** F : la carte de la planete, sol.bin. Le vrai relief est a cote, s'il y en a un. */
	bool Charge(const char* F) { if (!C.Charge(F)) return false; std::string P(F); P.replace(P.find_last_of("/\\") + 1, std::string::npos, "perdiguere.bin"); Perdi.Charge(P.c_str(), C); P.replace(P.find_last_of("/\\") + 1, std::string::npos, "patine.txt"); Apprend(P.c_str()); return true; }
	/** Les couleurs apprises de photos (matieres.py apprend) : par roche, de combien multiplier le rouge, le vert et le bleu de toute sa famille. */
	static void Apprend(const char* F)
	{
		static const std::vector<uint8_t> Avant(&PATINE[0][0], &PATINE[0][0] + 123); std::copy(Avant.begin(), Avant.end(), &PATINE[0][0]); FILE* f = std::fopen(F, "rb"); if (!f) return; char nom[32]; float q[3]; static const char* const FAMILLE[6] = { "granite", "lave", "calcaire", "gres", "", "schiste" };
		while (std::fscanf(f, "%31s %f %f %f", nom, q, q + 1, q + 2) == 4) for (int r = 0; r < 41; ++r) if (!std::strcmp(FAMILLE[MATIERE[r]], nom)) for (int k = 0; k < 3; ++k) PATINE[r][k] = uint8_t(Borne(PATINE[r][k] * q[k], 1.f, 255.f));
		std::fclose(f);
	}
	Point Lis(D3 n, float maille) const
	{
		Lieu l = C.Lis(n); float hv = 0.f, ev = 0.f, nv = 0.f; const float vrai = Perdi.Lis(n, maille, l, hv, ev, nv); const D3 est = Unite(D3{ -n.y - 1e-12, n.x, 0. }), nord = Croix(n, est); float glace = 0.f, h = 0.f, gx = 0.f, gy = 0.f, creux = 0.f, nu = 0.f, ombre = 0.f; double poids = 0.; D3 cote; float versnord = 0.f;
		for (int f = 0; f < 6; ++f)      // pres d'une arete du cube, deux faces se fondent sur 40 km : pas de couture
		{
			const Face& F = LaFace(f); const double z = Dot(n, F.n); if (z < .4) continue; const double a = std::atan(Dot(n, F.u) / z), b = std::atan(Dot(n, F.v) / z), e = (Pi / 4. - std::max(std::fabs(a), std::fabs(b))) * R, w = e > 20000. ? 1. : e < -20000. ? 0. : (e + 20000.) / 40000.; if (w <= 0.) continue;
			const D3 ta = Unite(F.u - F.n * std::tan(a)), tb = Unite(F.v - F.n * std::tan(b)); float q = l.h, x = float(Dot(est, ta) * l.est + Dot(nord, ta) * l.nord), y = float(Dot(est, tb) * l.est + Dot(nord, tb) * l.nord);
			const uint32_t s = uint32_t(100 * f + 7); Lieu fin = l; fin.vrai = 0.f; float qf = 0.f, xf = 0.f, yf = 0.f, qg = 0.f, xg = 0.f, yg = 0.f; const float part = vrai < 1.f ? Creuse(f, a * R, b * R, fin, maille, qf, xf, yf) : 0.f, vaste = part < 1.f && vrai < 1.f ? Vaste(f, a * R, b * R, maille, qg, xg, yg) : 0.f, x0 = Mele(x, xg, vaste), y0 = Mele(y, yg, vaste); float nx = Mele(x0, xf, part), ny = Mele(y0, yf, part);      // vers dehors : la pente des versants, pas celle des bosses, sinon la roche poussee se replierait sur elle-meme
			if (part < 1.f && vrai < 1.f) { Lieu sans = l; sans.vrai = 0.f; if (vaste < 1.f) Detail(a * R, b * R, s, sans, maille, q, x, y); if (vaste > 0.f) { Detail(a * R, b * R, s, sans, maille, qg, xg, yg, 2000.f); q = Mele(q, qg, vaste); x = Mele(x, xg, vaste); y = Mele(y, yg, vaste); } }
			if (part > 0.f) { fin.massif = Massif(a * R, b * R, s, l) * (1.f - Lisse(-1100.f, -800.f, qf - LigneNeiges(l)));      // la ou les anciens glaciers ont passe, ils ont emporte les ecailles : restent des dalles et des parois cassees
			   fin.chaos = Chaos(a * R, b * R, s, fin, qf); Detail(a * R, b * R, s, fin, maille, qf, xf, yf, 150.f, &fin); q = Mele(q, qf, part); x = Mele(x, xf, part); y = Mele(y, yf, part); glace += float(w) * (Mele(l.glace, fin.glace, part) - l.glace); l.fin += float(w) * part; creux += float(w) * part * fin.creux; }
			if (vrai > 0.f)
			{
				Lieu m = l; const float X = float(Dot(est, ta)) * ev + float(Dot(nord, ta)) * nv, Y = float(Dot(est, tb)) * ev + float(Dot(nord, tb)) * nv; float qv = hv, xv = X, yv = Y; Detail(a * R, b * R, s, m, maille, qv, xv, yv, 90.f, &m);
				q = Mele(q, qv, vrai); x = Mele(x, xv, vrai); y = Mele(y, yv, vrai); nx = Mele(nx, X, vrai); ny = Mele(ny, Y, vrai); l.fin += float(w) * (1.f - part) * vrai; creux += float(w) * (1.f - part) * vrai * m.creux; if (vrai > .5f) { fin = m; fin.rive = 1e9f; fin.lit = 0.f; }
			}
			if (l.sable > 1.f && q > 2.f) { const float e0 = float(Dot(est, ta)), e1 = float(Dot(est, tb)), n0 = float(Dot(nord, ta)), n1 = float(Dot(nord, tb)), V[4] = { l.vent[0] * e0 + l.vent[1] * n0, l.vent[0] * e1 + l.vent[1] * n1, l.vent[2] * e0 + l.vent[3] * n0, l.vent[2] * e1 + l.vent[3] * n1 }; q += Dune(a * R, b * R, Borne(l.sable / 75.f + .35f * Bruit(a * R / 1800., b * R / 1800., 5).v, .04f, 1.f), V, maille) * Lisse(1.f, 8.f, l.sable) * (1.f - Lisse(.15f, .4f, std::sqrt(x * x + y * y))); }
			if (fin.rive < 1e8f && part > .5f)      // la riviere : un lit en auge, des rives de plus en plus raides, pour rejoindre le versant avant le bord des cases de Range
			{
				const float bord = fin.rive, fond = Carreau::Fond(fin.large * fin.large / 49.f), t = 1.f + 2.f * bord / fin.large, galets = .10f * std::min(1.f, 2.f * fond) * Bruit(a * R / 2.3, b * R / 2.3, s + 140).v;
				q = Mele(std::max(q, fin.niveau + .12f), q, Lisse(0.f, 3.f + .6f * fin.large, bord)); q = std::min(q, bord > 0.f ? fin.niveau + .1f * Lisse(0.f, 1.f, bord) + (.55f + .10f * bord) * bord : fin.niveau - fond * (1.f - t * t) + galets);
				if (w >= .5) { l.rive = bord; l.large = fin.large; l.niveau = fin.niveau; l.lit = fin.lit; const float X = fin.court[0], Y = fin.court[1]; l.court[0] = float(Dot(est, ta)) * X + float(Dot(est, tb)) * Y; l.court[1] = float(Dot(nord, ta)) * X + float(Dot(nord, tb)) * Y; }
			}
			if (std::max(part, vrai) > .5f && w >= .5) { l.lac = fin.lac; l.eboulis = fin.eboulis; l.crete = fin.crete; l.massif = fin.massif; l.chaos = fin.chaos; l.banc = fin.banc; }
			fin.fin = std::max(part, vrai); fin.glace = Mele(l.glace, fin.glace, part); const float pf = std::sqrt(x * x + y * y), roc = Ronge(Roc(fin, pf), a * R, b * R, s + 97, maille); float clair = 1.f; const float sec = 1.f - Lisse(4.f, 12.f, l.sable); nu += float(w) * roc;
			if ((roc > .02f || nx * nx + ny * ny > .12f) && fin.glace < .6f && maille < 30.f && l.bord < .3f) { const float r = (1.f - Lisse(.3f, .6f, fin.glace)) * sec * (1.f - Lisse(.05f, .3f, l.bord)) * (1.f - std::max(fin.lit, .8f * fin.eboulis)) * (1.f - .75f * Paroi(fin, roc, pf)) * Pousse(a * R, b * R, q, nx, ny, fin, maille, s, roc, clair) / std::sqrt(1.f + nx * nx + ny * ny); q += r; cote = cote - (ta * nx + tb * ny) * (w * r); clair = Mele(1.f, clair, std::max(roc, .4f)); }
			versnord += float(w) * (float(Dot(nord, ta)) * x + float(Dot(nord, tb)) * y); ombre += float(w) * clair; h += float(w) * q; gx += float(w) * x; gy += float(w) * y; poids += w; if (w == 1.) break;
		}
		h /= float(poids); gx /= float(poids); gy /= float(poids); l.glace += glace / float(poids); l.fin /= float(poids); l.nu = nu / float(poids); l.creux = creux / float(poids); l.envers = Borne(float(n.z > 0. ? -versnord : versnord) / float(poids), -1.f, 1.f); Point r; r.cote = cote * (1. / poids); const float p = std::sqrt(gx * gx + gy * gy);
		if (l.eau > -1e8f) { const float b = l.bord + .12f * Bruit(n.x * R / 2600., (n.y + n.z) * R / 2600., 11).v, d = Lisse(.38f, .75f, b), f = l.eau - 1.f - 45.f * d + .5f * Bruit(n.x * R / 34., (n.y + n.z) * R / 34., 12).v; h = Mele(h, .5f * (h + f - std::sqrt((h - f) * (h - f) + 4.f)), Lisse(.30f, .50f, b)); if (b > .3f) r.eau = l.eau; }
		if (h < 4.f && l.h < 60.f && r.eau < -1e8f) r.eau = 0.f;
		if (r.eau < -1e8f) r.eau = l.lac; if (l.rive < 1.f + 2.f * maille && l.niveau > r.eau) { r.eau = l.niveau; r.court[0] = l.court[0]; r.court[1] = l.court[1]; }
		r.h = h; Pierres(l, p, r); Couleur(l, h, p, n, maille, ombre / float(poids), r); return r;
	}
	/** Deux sols s'interpenetrent par plaques de toutes tailles : le bord d'une part q, lisse, devient dentele. */
	static float Ronge(float q, double x, double y, uint32_t s, float maille) { const float w = 4.f * q * (1.f - q); return w < .01f || maille > 8.f ? q : Lisse(.18f, .82f, q + w * (.55f * Bruit(x / 11., y / 11., s).v + .40f * Bruit(x / 3.1, y / 3.1, s + 1).v + .30f * Bruit(x / .9, y / .9, s + 2).v)); }
	/** Part de roche nue : les pentes raides, les aretes, les affleurements. */
	static float Roc(const Lieu& l, float p) { return std::max({ Lisse(.42f + .13f * l.fin, .85f + .10f * l.fin, p), l.nu, .9f * l.crete, Lisse(.3f, .7f, l.massif) * Lisse(.05f, .22f, p) }) * (1.f - Lisse(.3f, .6f, l.glace)) * (1.f - Lisse(4.f, 12.f, l.sable)) * (1.f - std::max(l.eboulis, l.lit)); }
	/** Part d'une paroi que tiennent de vrais blocs : du granite, du gneiss, une lave. Les couches ont leurs bancs, le grain fin ses feuillets. */
	static float Paroi(const Lieu& l, float roc, float p) { return LIT[std::min<int>(l.roche, 40)] > 0.f && l.roche != GNEISS ? 0.f : std::max(Lisse(.35f, .75f, roc) * Lisse(.45f - .3f * l.crete, .85f - .4f * l.crete, p), Lisse(.35f, .7f, l.crete)) * (1.f - l.massif) * (1.f - Lisse(.3f, .6f, l.glace)); }
	/** Le point qui se dessine a la verticale de n : la roche avance hors du versant, ce n'est pas celui dont on part. */
	Point Sous(D3& n, float maille) const { const D3 n0 = n; Point p = Lis(n, maille); for (int k = 0; k < 3 && Dot(p.cote, p.cote) > 1e-4; ++k) { n = Unite(n0 - p.cote * (1. / R)); p = Lis(n, maille); } return p; }
	/** Couleur sans eclairage : la teinte du climat sur les pentes douces, la roche sur les raides, la neige en haut. */
	void Couleur(const Lieu& l, float h, float p, D3 n, float maille, float ombre, Point& r) const
	{
		const float roc = l.nu; float tache = 1.f; { double f = 1. / 700.; for (int k = 0; k < 5 && 1. / f > 2.f * maille; ++k, f *= 4.3) tache += .10f * Bruit(n.x * R * f, (n.y + .7 * n.z) * R * f, 21 + 10 * k).v; }
		r.banc = l.banc; const int ma = MATIERE[std::min<int>(l.roche, 40)]; const float frais = ma == 1 || ma == 3 ? .85f : .55f, plus = ma == 1 ? .01f : ma == 3 ? .16f : .20f; float c[3]; for (int k = 0; k < 3; ++k) c[k] = r.Patine(k); r.roc = roc; r.paroi = Paroi(l, roc, p); r.chaos = l.chaos * (1.f - l.lit) * (1.f - Lisse(.55f, .95f, p)); r.crete = l.crete * (1.f - Lisse(.3f, .6f, l.glace)) * (1.f - l.massif); const float tient = Lisse(-120.f, 220.f, h - LigneNeiges(l) - 500.f * Lisse(.6f, 1.2f, p) * (1.f - l.glace) + 90.f * Bruit(n.x * R / 400., (n.y + .7 * n.z) * R / 400., 22).v), glace = Lisse(.42f, .58f, l.glace + .22f * (1.f - l.fin) * Bruit(n.x * R / 3100., (n.y + .7 * n.z) * R / 3100., 23).v), sable = Lisse(1.f, 8.f, l.sable) * (1.f - roc), plage = h > -30.f && l.eau < -1e8f ? (1.f - roc) * (1.f - Lisse(4.f, 6.f, h)) : 0.f;
		const float moraine = Lisse(.04f, .25f, l.glace) * (1.f - glace) * (1.f - roc) * l.fin; static const float BLANC[3] = { .93f, .95f, .97f }, VIVE[3] = { .80f, .855f, .885f }, FOND[3] = { .16f, .47f, .66f }, SABLE[3] = { .925f, .757f, .506f }, PLAGE[3] = { .84f, .776f, .686f }, MORAINE_[3] = { .55f, .51f, .47f };
		r.pierres = Mele(r.pierres, .30f, moraine) * (1.f - std::max(tient, glace)) * (1.f - .9f * roc); 
		const float mince = Lisse(.50f, .95f, .75f * Lisse(-1150.f, -350.f, h - LigneNeiges(l)) + .34f * l.envers + .42f * Lisse(0.f, 3.5f, l.combe) - .30f * Lisse(-.2f, -2.5f, l.combe) - .25f * l.crete - .25f * Lisse(.9f, 1.5f, p) + .35f * glace + .16f * Bruit(n.x * R / 60., (n.y + .7 * n.z) * R / 60., 36).v + (maille < 4.f ? .14f * Bruit(n.x * R / 9., (n.y + .7 * n.z) * R / 9., 37).v + .10f * l.eboulis : 0.f) + (maille < 1.3f ? .22f * Bruit(n.x * R / 2.7, (n.y + .7 * n.z) * R / 2.7, 38).v : 0.f));      // sous la limite des neiges, la derniere chute reste dans les creux et sur les versants a l'ombre, et par petites plaques entre les blocs
		r.neige = std::max(tient, .85f * mince * (1.f - sable)) * (1.f - l.creux); r.pierres *= 1.f - .5f * mince; r.sable = std::max(sable, plage); r.gravier = Ronge(Borne(std::max({ l.gravier + .8f * Lisse(.3f, .65f, p), moraine, l.eboulis, l.lit }), 0.f, 1.f), n.x * R, (n.y + .7 * n.z) * R, 24, maille) * (1.f - sable) * (1.f - glace) - glace;
		if (r.eau > -1e8f) r.trempe = h < r.eau ? 1.f - .2f * Lisse(0.f, .1f, r.eau - h) : 1.f - Lisse(.1f, .7f, h - r.eau); r.trempe = std::max(r.trempe, .3f * Lisse(1.5f, 3.f, l.pluie) * (1.f - sable));      // l'eau monte de quelques decimetres dans le sol ; au-dela de trois metres de pluie par an, il ne seche plus
		const double u = n.x * R, v = (n.y + .7 * n.z) * R; auto Br = [&](double L, uint32_t g) { return L > 2.f * maille ? Bruit(u / L, v / L, g).v : 0.f; };
		// La rouille suit les contacts de la roche : des bandes penchees, de quelques dizaines de metres, par groupes. Une pierre d'eboulis, cassee hier, est plus claire que la paroi patinee
		static const float OCRE[3] = { 1.13f, .92f, .72f }; const float bande = Bruit((h + .30 * u + .18 * v) / 38. + .7 * Bruit(u / 140., v / 140., 27).v, (.5 * u - .8 * v) / 420., 25).v, rouille = std::max(roc, .7f * l.eboulis) * Lisse(.04f, .36f, bande + .30f * Br(23., 26) + .18f * Br(5., 28)) * Lisse(-.22f, .12f, Bruit(u / 750., v / 750., 29).v);
		// Le lichen couvre la roche qui ne bouge plus : les aretes d'abord, les parois ensuite, jamais un eboulis frais
		r.lichen = roc * (.22f + .78f * l.crete) * (1.f - l.eboulis) * (1.f - rouille) * Lisse(-.25f, .35f, Br(85., 34) + .5f * Br(11., 35)) * Lisse(.4f, .9f, l.pluie) * (1.f - Lisse(-600.f, 300.f, h - LigneNeiges(l))) * (1.f - l.massif); static const float VERT[3] = { .84f, .86f, .72f };
		for (int k = 0; k < 3; ++k) { float t = Mele(Mele(l.teinte[k], .92f * c[k] / 255.f, .7f * Lisse(.3f, .6f, p) * (1.f - sable)), .68f * c[k] / 255.f * Mele(1.f, OCRE[k], rouille) * Mele(1.f, VERT[k], r.lichen), roc * .85f); t = Mele(t, (frais * c[k] / 255.f + plus) * Mele(1.f, OCRE[k], rouille), .85f * l.eboulis * (1.f - sable)); t = Mele(t, .45f * c[k] / 255.f + .28f, .7f * l.lit); t = Mele(t, MORAINE_[k], .8f * moraine); t = Mele(t, SABLE[k], sable * .6f); t = Mele(t, PLAGE[k], plage * .7f) * tache * ombre; r.c[k] = Borne(Mele(Mele(t, Mele(VIVE[k] * (.75f + .25f * tache), FOND[k], l.creux), glace), BLANC[k], r.neige), 0.f, 1.f); }      // sous la limite des neiges, la glace est a nu, grise, et bleue dans ses fentes
	}
	double Altitude(D3 n, float maille = 2.f) const { return Lis(n, maille).h; }
	/** Altitudes (m) et niveau de l'eau (-1e9 : a sec) sur un carre de cote (m) centre en n, N x N, du nord au sud puis d'ouest en est. Lisible depuis n'importe quel fil d'execution. */
	void Grille(D3 n, double cote, int N, float* h, float* eau) const { const D3 e = Unite(D3{ -n.y - 1e-12, n.x, 0. }), no = Croix(n, e); for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) { const Point p = Lis(Unite(n + e * (((i + .5) / N - .5) * cote / R) + no * ((.5 - (j + .5) / N) * cote / R)), float(cote / N)); h[j * N + i] = p.h; if (eau) eau[j * N + i] = p.h < p.eau ? p.eau : -1e9f; } }
};

// ---- Les morceaux du sol : un arbre de carres sur chaque face, quatre fois plus fins a chaque etage
constexpr int COTE = 64, FIN = 20;      // carres par cote ; dernier etage : 15 cm entre deux points
struct Cle { int32_t f = 0, n = 0, i = 0, j = 0; bool operator==(const Cle& o) const { return f == o.f && n == o.n && i == o.i && j == o.j; } bool operator<(const Cle& o) const { return n != o.n ? n < o.n : f != o.f ? f < o.f : j != o.j ? j < o.j : i < o.i; } };
inline double Taille(int n) { return Pi / 2. * R / double(1 << n); }      // metres
inline D3 Milieu(Cle c) { const double k = Pi / 2. / double(1 << c.n); return Direction(c.f, -Pi / 4. + (c.i + .5) * k, -Pi / 4. + (c.j + .5) * k); }

// ---- Les pierres : une au plus par case, toujours la meme au meme endroit. Une case d'un etage porte des pierres d'un tiers a deux tiers de son cote
constexpr int GROS = 19, MENU = 26;      // de 8 m a 5 cm
struct Pierre { Point sol; D3 n, pente, debout; float D = 0.f, a = 0.f, b = 0.f, haut = 0.f, cap = 0.f; uint32_t s = 0; bool lame = false, pris = false, boule = false, tenu = false; };      // D : diametre ; a, b, haut : demi-axes ; cap : de a, sur la face ; pris : un bloc d'arete, aligne sur ses voisins ; tenu : un bloc encore dans sa paroi, dont la face plate suit le versant, sa normale etant pente et son axe debout

/** Y a-t-il une pierre dans cette case ? Combien de chaque taille : Golombek et Rapp 1997, la part du sol sous les pierres plus larges que D est k exp(-q D), q = 1,79 + 0,152/k. Jamais plus large que deux fois l'ecart des fractures de sa roche. */
inline bool Tombe(const Terrain& S, Cle c, Pierre& r)
{
	const uint32_t s = uint32_t(700 + c.n * 8 + c.f); const float t = float(Taille(c.n)), D0 = t / 3.f, hasard = Sort(c.i, c.j, s); auto Part = [&](float k) { const float q = 1.79f + .152f / k; return 6.6f * k * (std::exp(-q * D0) - std::exp(-2.f * q * D0)); };      // 6,6 : cote de la case au carre, sur la surface moyenne d'une de ses pierres
	const bool dresse = c.n < 23; if (hasard > (dresse ? .9f : Part(.7f))) return false;
	auto H = [&](uint32_t i) { return Sort(c.i, c.j, s + 1000u * i); }; const double k = Pi / 2. / double(1 << c.n), x = -Pi / 4. + (c.i + .05 + .9 * H(1)) * k, y = -Pi / 4. + (c.j + .05 + .9 * H(2)) * k; r.n = Direction(c.f, x, y); r.sol = S.Lis(r.n, t * .5f);
	auto Glisse = [&] { if (c.n > 23) return false; const Face& F = LaFace(c.f); const double e = .5 * D0 / R; return std::hypot(S.Lis(Unite(r.n + F.u * e), t * .5f).h - r.sol.h, S.Lis(Unite(r.n + F.v * e), t * .5f).h - r.sol.h) > .5f * D0 * 1.05f; };      // sur plus de 45 degres, une pierre ne reste pas
	static const float BOULES[7] = { .60f, .66f, .55f, .36f, .16f, .08f, .05f }; if (hasard < r.sol.chaos * BOULES[std::min(c.n - GROS, 6)] && r.sol.h > r.sol.eau && !Glisse())      // une boule d'un chaos : un noyau de granite entre quatre fractures, arrondi sous terre
	{
		r.D = D0 * std::exp2(H(3)); r.a = .5f * r.D * (1.f + .35f * H(4)); r.b = .5f * r.D * (.75f + .3f * H(5)); r.haut = .5f * r.D * (.62f + .35f * H(6)); r.cap = 6.2832f * H(7); r.s = Melange(c.i, c.j, s + 9000u); r.sol.ronde = true; r.boule = true; return true;
	}
	const float cap = 3.f * Bruit(x * R / 900., y * R / 900., 33).v;      // les fractures d'un massif, les memes d'une arete a l'autre
	const float ecart = r.sol.crete * Lisse(-.2f, .3f, Bruit(x * R / 70., y * R / 70., 32).v); auto Lame = [&] { r.pris = r.lame = true; r.a = r.D * (.36f + .2f * H(4)); r.b = r.D * (.2f + .14f * H(5)); r.haut = r.D * (.6f + .7f * H(6) * H(6)); r.cap = cap + .5f * (H(8) - .5f); r.s = Melange(c.i, c.j, s + 9000u); return true; };      // restee debout entre deux fractures ouvertes
	if (c.n < GROS + 3 && r.sol.paroi > 0.f && hasard < .30f * ecart) { r.D = D0 * std::exp2(H(3)); return Lame(); }
	if (r.sol.paroi > 0.f && hasard < (c.n > GROS ? .88f : .6f) * r.sol.paroi && c.n < 24 && r.sol.h > r.sol.eau)      // une paroi : le sol n'a qu'un point par maille, etire de haut en bas. Ses faces planes sont donc de vrais blocs, a demi sortis de la roche
	{
		if (hasard > (c.n > GROS ? .88f : .6f) * r.sol.paroi * (.6f + .4f * Lisse(-.25f, .2f, Bruit(x * R / 75., y * R / 75., 34).v + .5f * r.sol.crete)) * (1.f - .4f * r.sol.neige)) return false;      // par endroits la paroi est lisse : une grande dalle, que seule Pousse fissure
		const FAxes A(r.n); const double e = std::max(.5 * t, 9.); auto Haut = [&](D3 d) { return double(S.Lis(Unite(r.n + d * (e / R)), float(e)).h - r.sol.h) / e; }; r.D = D0 * std::exp2(H(3)); r.a = r.D * (.32f + .36f * H(4)); r.b = r.D * (.24f + .20f * H(5)); r.haut = r.D * (.80f + .95f * H(6)); r.s = Melange(c.i, c.j, s + 9000u);      // des dalles et des piliers, deux a trois fois plus hauts que larges
		const double est = -Haut(A.Est), sud = -Haut(A.Sud), raide = std::hypot(est, sud), vers = std::atan2(sud, est), pas = .7, joint = cap + pas * std::round((vers - cap) / pas), face = vers + .75 * (joint - vers) + .10 * (H(7) - .5);      // leurs faces suivent les fractures du massif : deux voisins sont dans le meme plan, ou font un diedre
		r.pente = Unite(r.n + (A.Est * std::cos(face) + A.Sud * std::sin(face)) * (raide + .12 * (H(8) - .5))); D3 v = r.n - r.pente * Dot(r.n, r.pente) + Croix(r.n, r.pente) * (.12 * std::sin(3.f * cap) + .08 * (H(9) - .5)); if (Long(v) < .2) v = A.Est * std::cos(cap) + A.Sud * std::sin(cap); v = Unite(v - r.pente * Dot(v, r.pente)); r.debout = Unite(v + r.pente * (.10 * (H(11) - .5))); r.pente = Unite(r.pente - r.debout * Dot(r.pente, r.debout)); r.pris = r.tenu = true; return true;
	}
	const float part = std::min(.7f, r.sol.pierres * (1.f + 1.4f * Bruit(x * R / 23., y * R / 23., 31).v)); r.D = D0 * std::exp2(H(3)); if (H(10) < r.sol.mele) r.sol.roche = r.sol.autre; const int o = std::min<int>(r.sol.roche, 40);      // des coins en ont plus que d'autres
	static const float PIED[5] = { .07f, .16f, .22f, .15f, .06f }; const bool pied = c.n - GROS < 5 && hasard < r.sol.blocs * PIED[c.n - GROS] && r.D < 3.5f * JOINT[o];
	if (!pied && (part < .002f || hasard > Part(part) || r.D > 2.f * std::max(JOINT[o], .05f) || r.sol.h < r.sol.eau - .5f * r.D))
	{
		if (!dresse || hasard > r.sol.crete || r.sol.h < r.sol.eau) return false;      // une arete n'est qu'un empilement de blocs, pris dans les memes fractures, avec des lames restees debout (blocs.cpp, et les photos de Recitasse)
		const Face& F = LaFace(c.f); for (const D3& d : { F.u, F.v, F.u * -1., F.v * -1. }) if (S.Lis(Unite(r.n + d * (.5 * r.D / R)), t * .5f).h < r.sol.h - .8f * r.D) return false;      // au flanc d'un a-pic, il serait tombe
		r.cap = cap + 1.5708f * std::floor(4.f * H(7)) + .35f * (H(8) - .5f); r.s = Melange(c.i, c.j, s + 9000u); r.pris = true;
		if (H(9) < .22f * ecart) return Lame();
		r.a = r.D * (.65f + .35f * H(4)); r.b = r.D * (.45f + .30f * H(5)); r.haut = r.D * (.35f + .35f * H(6)); return true;
	}
	if (Glisse()) return false;
	r.a = .5f * r.D * (1.f + .25f * H(4)); r.b = .5f * r.D * (.7f + .3f * H(5)); r.haut = .5f * r.D * (.8f + .3f * H(6)) * (r.sol.ronde ? .65f : LIT[o] > 0.f ? Borne(LIT[o] / JOINT[o], .25f, .9f) : .8f); r.cap = 6.2832f * H(7); r.s = Melange(c.i, c.j, s + 9000u); return true;
}
constexpr float ENFOUI = .6f;      // un bloc de paroi sort du versant de moins de la moitie de sa demi-epaisseur
/** Les deux axes couches d'une pierre dont l'axe debout est z. */
inline void Couche(const Pierre& r, int f, D3 z, D3& x, D3& y) { if (r.tenu) { y = r.pente; x = Croix(y, z); return; } const D3 u = LaFace(f).u, a = Unite(u - z * Dot(u, z)), b = Croix(z, a); x = a * std::cos(r.cap) + b * std::sin(r.cap); y = Croix(z, x); }
inline float Sorti(const Pierre& r) { return r.pris && !r.lame ? .05f : r.boule ? .02f + .32f * Sort(51, 0, r.s) : .35f; }      // le milieu d'une pierre est au-dessus du sol d'autant de fois sa demi-hauteur ; un bloc d'arete tient encore au rocher

/** Altitude ou les pieds se posent en n : le sol, le dessus d'une pierre de plus de 20 cm, ou l'eau ou l'on nage. */
inline float Pied(const Terrain& S, D3 n)
{
	const Point p = S.Sous(n, float(Taille(FIN) / COTE)); float h = std::max(p.h, p.eau - 1.5f); int f = 0; for (int k = 1; k < 6; ++k) if (Dot(n, LaFace(k).n) > Dot(n, LaFace(f).n)) f = k;
	const Face& F = LaFace(f); const double z = Dot(n, F.n), a = (std::atan(Dot(n, F.u) / z) + Pi / 4.) / (Pi / 2.), b = (std::atan(Dot(n, F.v) / z) + Pi / 4.) / (Pi / 2.);
	for (int e = GROS; e <= 24; ++e) { const int i = int(a * (1 << e)), j = int(b * (1 << e)); for (int q = -1; q < 2; ++q) for (int o = -1; o < 2; ++o)
	{
		Pierre r; if (!Tombe(S, { f, e, i + o, j + q }, r)) continue; D3 x, y; Couche(r, f, r.tenu ? r.debout : r.n, x, y); const D3 d = (n - r.n) * R;
		if (r.tenu)      // la verticale sort du bloc par l'une de ses faces
		{
			const D3 o_ = d + r.pente * (ENFOUI * r.b); double bas = -1e9, haut = 1e9; const std::pair<D3, float> cotes[3] = { { x, r.a }, { y, r.b }, { r.debout, r.haut } }; for (const auto& [axe, l] : cotes) { const double v = Dot(n, axe), u = Dot(o_, axe); if (std::fabs(v) < 1e-6) { if (std::fabs(u) > .85 * l) haut = -1e9; continue; } const double a1 = (-.85 * l - u) / v, a2 = (.85 * l - u) / v; bas = std::max(bas, std::min(a1, a2)); haut = std::min(haut, std::max(a1, a2)); }
			if (haut > bas && haut < 1e8) h = std::max(h, r.sol.h + float(haut)); continue;
		}
		 const float u = float(Dot(d, x)) / r.a, v = float(Dot(d, y)) / r.b, g = u * u + v * v; if (g < 1.f) h = std::max(h, p.h + r.haut * (Sorti(r) + .95f * std::sqrt(std::sqrt(1.f - g * g))));
	} }
	return h;
}

/** Une boule de triangles, quatre finesses : 20, 80, 320 et 1280. */
struct Boule { std::vector<D3> v; std::vector<int32_t> t; };
inline const Boule& LaBoule(int k)
{
	static const std::vector<Boule> B = [] { const double g = (1. + std::sqrt(5.)) / 2.; std::vector<Boule> b(4); b[0] = { { { -1, g, 0 }, { 1, g, 0 }, { -1, -g, 0 }, { 1, -g, 0 }, { 0, -1, g }, { 0, 1, g }, { 0, -1, -g }, { 0, 1, -g }, { g, 0, -1 }, { g, 0, 1 }, { -g, 0, -1 }, { -g, 0, 1 } }, { 0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1 } }; for (D3& x : b[0].v) x = Unite(x);
		for (int n = 1; n < 4; ++n) { b[n].v = b[n - 1].v; std::vector<std::pair<int64_t, int>> fait; auto Milieu_ = [&](int p, int q) { const int64_t c = int64_t(std::min(p, q)) << 32 | std::max(p, q); for (const auto& e : fait) if (e.first == c) return e.second; b[n].v.push_back(Unite(b[n].v[p] + b[n].v[q])); fait.push_back({ c, int(b[n].v.size()) - 1 }); return fait.back().second; }; const auto& t = b[n - 1].t; for (size_t i = 0; i < t.size(); i += 3) { const int p = t[i], q = t[i + 1], r = t[i + 2], x = Milieu_(p, q), y = Milieu_(q, r), z = Milieu_(r, p); b[n].t.insert(b[n].t.end(), { p, x, z, q, y, x, r, z, y, x, y, z }); } }
		return b; }();
	return B[k];
}

/** Ce qu'un lac porte de farine de roche : 0, une eau pure, presque noire ; 1, un bleu laiteux. Chaque niveau tire le sien, donc deux lacs voisins different et un lac n'a qu'une couleur. shortcut: tire au sort ; la lire aux glaciers en amont si leur place doit l'expliquer */
inline float Farine(D3 n, float niveau) { return Lisse(-.30f, .30f, Bruit(n.x * R / 9000. + niveau / 37., (n.y + .7 * n.z) * R / 9000., 61).v); }
struct Morceau { D3 Centre; std::vector<float> P, N, C, U, E; std::vector<int32_t> T, Te; float Bas = 0.f, Hautm = 0.f; };      // P : positions depuis Centre (m) ; C : couleur et part de roche ; U : huit par point, images de la roche (Paire), gravier, sable, neige, eau dans le sol, couleur de la roche ; E : surface de l'eau (x, y, z, profondeur, puis la pente du fond vers l'est et le sud, ou pour un lac et une riviere le courant en m/s) ; T, Te : triangles

/** Des blocs casses, tout faits : des plans de fracture coupent un cube, puis l'usure rabote les aretes. Comme les formes de blocs.cpp, mais a faces planes : 40 triangles de loin, 200 de pres, contre 1280 pour une boule qu'on deforme. */
struct Bloc { std::vector<D3> v, n; std::vector<int32_t> t; };
constexpr int FORMES = 24;      // deux tiers de blocs, puis des lames dressees
inline const Bloc& LeBloc(int k, bool use)
{
	static const std::vector<Bloc> B = []
	{
		struct Plan { D3 n; double d; }; std::vector<Bloc> b(FORMES * 2);
		for (int f = 0; f < FORMES; ++f)
		{
			int g = 0; auto H = [&] { return Sort(f, ++g, 77) - .5; }; std::vector<Plan> P; const bool lame = f >= FORMES * 2 / 3;
			for (int q = 0; q < 6; ++q) { const double c = q & 1 ? -1. : 1.; D3 n{ .36 * H(), .36 * H(), .30 * H() }; (q / 2 == 0 ? n.x : q / 2 == 1 ? n.y : n.z) = c; P.push_back({ Unite(n), .86 + .24 * H() }); }
			for (int q = 0; q < (lame ? 6 : 8); ++q) { const D3 n = lame && q < 4 ? Unite(D3{ H(), H(), .28 + .25 * H() }) : Unite(D3{ H(), H(), H() }); P.push_back({ n, lame && q < 4 ? .62 + .3 * H() : 1.02 + .26 * H() }); }
			for (int tour = 0; tour < 2; ++tour)
			{
				Bloc& o = b[f * 2 + tour]; const int N = int(P.size()); std::vector<std::vector<D3>> face(N); std::vector<Plan> coupe;
				for (int i = 0; i < N; ++i)
				{
					const D3 n = P[i].n, a = Unite(Croix(n, std::fabs(n.z) < .8 ? D3{ 0, 0, 1 } : D3{ 1, 0, 0 })), e = Croix(n, a); std::vector<D3> p; std::vector<int> voisin; for (int q = 0; q < 4; ++q) { p.push_back(n * P[i].d + a * (q == 0 || q == 3 ? 4. : -4.) + e * (q < 2 ? 4. : -4.)); voisin.push_back(-1); }
					for (int j = 0; j < N && !p.empty(); ++j) if (j != i) { std::vector<D3> r; std::vector<int> w; const int m = int(p.size()); for (int q = 0; q < m; ++q) { const D3 A = p[q], C = p[(q + 1) % m]; const double u = Dot(A, P[j].n) - P[j].d, v = Dot(C, P[j].n) - P[j].d; if (u <= 0.) { r.push_back(A); w.push_back(voisin[q]); } if ((u <= 0.) != (v <= 0.)) { r.push_back(A + (C - A) * (u / (u - v))); w.push_back(u <= 0. ? j : voisin[q]); } } p = r; voisin = w; }
					for (size_t q = 0; q < p.size(); ++q) if (voisin[q] > i && Long(p[(q + 1) % p.size()] - p[q]) > .05) { const D3 m = Unite(n + P[voisin[q]].n); coupe.push_back({ m, Dot(m, (p[q] + p[(q + 1) % p.size()]) * .5) - .018 - .03 * Sort(i, voisin[q], f) }); }
					const int de = int(o.v.size()); for (const D3& q : p) { o.v.push_back(q); o.n.push_back(n); } for (int q = 2; q < int(p.size()); ++q) o.t.insert(o.t.end(), { de, de + q - 1, de + q });
				}
				P.insert(P.end(), coupe.begin(), coupe.end());
			}
		}
		return b;
	}();
	return B[k * 2 + use];
}

/** Une pierre : un bloc casse, ou un galet. Posee en o, z : son axe debout. finesse : 0 de loin, ou un bloc casse ne se distingue plus d'un galet et coute deux fois plus ; 3 de tout pres. */
inline void Sculpte(Morceau& m, const Pierre& r, int f, D3 o, D3 z, int finesse)
{
	D3 x, y; Couche(r, f, z, x, y); const int de = int(m.P.size() / 3), ro = std::min<int>(r.sol.roche, 40); const float ton = r.tenu ? .90f + .16f * Sort(50, 0, r.s) : .78f + .34f * Sort(50, 0, r.s), *c = r.sol.c, neige = r.sol.neige, rousse = ro < 4 && !r.tenu && Sort(53, 0, r.s) < .012f ? 1.f : 0.f; const uint8_t* q = PATINE[ro]; const D3 haut = r.n;
	auto Pose = [&](D3 p, D3 g) { const D3 P = o + x * (p.x * r.a) + y * (p.y * r.b) + z * (p.z * r.haut), N = Unite(x * (g.x / r.a) + y * (g.y / r.b) + z * (g.z / r.haut)); m.P.insert(m.P.end(), { float(P.x), float(P.y), float(P.z) }); m.N.insert(m.N.end(), { float(N.x), float(N.y), float(N.z) }); static const float FER[3] = { .82f, .62f, .48f }, LICHEN[3] = { .86f, .88f, .73f }; const float debout = float(Dot(N, haut)), blanc = neige * Lisse(.55f, .85f, debout), vert = r.sol.lichen * Lisse(-.1f, .6f, debout) * (Sort(54, 0, r.s) < .7f ? 1.f : .2f);      // une pierre sur cent est rouillee de part en part ; la neige et le lichen se posent sur le dessus
		for (int k = 0; k < 3; ++k) m.C.push_back(Borne(Mele((Mele(.8f * q[k] / 255.f, neige < .9f ? (c[k] - (.93f + .02f * k) * neige) / (1.f - neige) : .8f * q[k] / 255.f, r.tenu ? .8f : .40f + .4f * std::max(r.sol.gravier, 0.f) * (1.f - r.sol.roc))) * ton * Mele(1.f, FER[k], rousse) * Mele(1.f, LICHEN[k], vert), .95f, blanc), 0.f, 1.f)); m.C.push_back(1.f); m.U.insert(m.U.end(), { Paire(MATIERE[ro], MATIERE[ro], 0.f), 0.f, 0.f, blanc, r.sol.trempe, q[0] / 255.f, q[1] / 255.f, q[2] / 255.f }); };
	if (r.boule && finesse > 0)      // un noyau de granite garde quelque chose du bloc dont il vient : des cotes aplatis, chacun a sa facon
	{
		const Boule& B = LaBoule(finesse); D3 plan[6]; for (int k = 0; k < 6; ++k) plan[k] = Unite(D3{ Sort(k, 1, r.s) - .5, Sort(k, 2, r.s) - .5, 1.2 * (Sort(k, 3, r.s) - .5) }); const double e = 3. + 2. * Sort(52, 0, r.s);
		std::vector<D3> p, g(B.v.size()); for (const D3& d : B.v) { double k = std::pow(std::pow(std::fabs(d.x), e) + std::pow(std::fabs(d.y), e) + std::pow(std::fabs(d.z), e), -1. / e); for (int o_ = 0; o_ < 6; ++o_) { const double l = k * Dot(d, plan[o_]), coupe = .58 + .3 * Sort(o_, 4, r.s); if (l > coupe) k *= (coupe + .22 * (l - coupe)) / l; } p.push_back(d * (k * (1. + .05 * Bruit(3. * d.x + 7. * d.z, 3. * d.y - 2. * d.z, r.s).v))); }
		for (size_t i = 0; i < B.t.size(); i += 3) { const D3 n = Croix(p[B.t[i + 1]] - p[B.t[i]], p[B.t[i + 2]] - p[B.t[i]]); for (int k = 0; k < 3; ++k) g[B.t[i + k]] = g[B.t[i + k]] + n; }
		for (size_t i = 0; i < p.size(); ++i) Pose(p[i], Dot(g[i], p[i]) < 0. ? g[i] * -1. : g[i]); for (int t : B.t) m.T.push_back(de + t); return;
	}
	if (!r.sol.ronde && finesse < 1)      // de loin, un bloc est une caisse : dix triangles a faces nettes, sans celle qui est dans le sol, contre vingt pour un galet
	{
		int q_ = de; for (int e = 0; e < 3; ++e) for (double c_ : { -1., 1. }) { if (c_ < 0. && e == (r.tenu ? 1 : 2)) continue; auto D = [&](double i, double j) { D3 d; (e == 0 ? d.x : e == 1 ? d.y : d.z) = c_; (e == 0 ? d.y : e == 1 ? d.z : d.x) = i * c_; (e == 0 ? d.z : e == 1 ? d.x : d.y) = j; return d; }; D3 n = D(0., 0.); for (const D3& d : { D(-1., -1.), D(1., -1.), D(1., 1.), D(-1., 1.) }) Pose(d * .82, n); m.T.insert(m.T.end(), { q_, q_ + 1, q_ + 2, q_, q_ + 2, q_ + 3 }); q_ += 4; } return;
	}
	if (r.sol.ronde) { const Boule& B = LaBoule(finesse); for (const D3& d : B.v) { const double s = std::pow(d.x * d.x * d.x * d.x + d.y * d.y * d.y * d.y + d.z * d.z * d.z * d.z, -.25); Pose(d * s, D3{ d.x * d.x * d.x, d.y * d.y * d.y, d.z * d.z * d.z } + d * .05); } for (int t : B.t) m.T.push_back(de + t); return; }
	const Bloc& B = LeBloc(r.lame ? FORMES * 2 / 3 + int(r.s % (FORMES / 3)) : int(r.s % (FORMES * 2 / 3)), finesse > 1); for (size_t k = 0; k < B.v.size(); ++k) Pose(B.v[k], B.n[k]); for (int t : B.t) m.T.push_back(de + t);
}

constexpr float RIVE = 1.2f;      // m : jusqu'ou l'eau monte sur la plage, entre deux vagues

inline Morceau Batit(const Terrain& S, Cle c)
{
	constexpr int G = 2, M = COTE + 1 + 2 * G; const double k = Pi / 2. / double(1 << c.n), pas = k / COTE; const float maille = float(Taille(c.n) / COTE); Morceau m; std::vector<Point> q(M * M); std::vector<D3> d(M * M), p(M * M);
	const D3 mi = Milieu(c); m.Centre = mi * (R + S.C.Lis(mi).h); m.Bas = 1e9f; m.Hautm = -1e9f; bool mouille = false;
	for (int j = 0; j < M; ++j) for (int i = 0; i < M; ++i) { const int a = j * M + i; d[a] = Direction(c.f, -Pi / 4. + c.i * k + (i - G) * pas, -Pi / 4. + c.j * k + (j - G) * pas); q[a] = S.Lis(d[a], maille); p[a] = d[a] * (R + q[a].h) + q[a].cote - m.Centre; if (q[a].h < q[a].eau + RIVE) mouille = true; m.Bas = std::min(m.Bas, q[a].h); m.Hautm = std::max({ m.Hautm, q[a].h, q[a].eau }); }      // Hautm : l'eau comprise, sinon le large se decoupe comme si l'on etait a des kilometres du fond
	// au bord d'une paroi en biais, un point sur deux tombe d'un cote : une rangee d'aiguilles. Un point bien plus haut ou plus bas que ses voisins se rapproche de leur moyenne
	{ const std::vector<D3> v = p; for (int j = 1; j < M - 1; ++j) for (int i = 1; i < M - 1; ++i) { const int a = j * M + i; D3 s{ 0, 0, 0 }; for (int b : { -M - 1, -M, 1 - M, -1, 1, M - 1, M, M + 1 }) s = s + v[a + b] * .125; p[a] = v[a] + (s - v[a]) * (.8 * Lisse(.5f, 2.f, float(Long(s - v[a])) / maille)); } }
	int nb[8] = {}, un = 0, deux = 1; for (const Point& t : q) ++nb[MATIERE[std::min<int>(t.roche, 40)]]; un = int(std::max_element(nb, nb + 8) - nb); nb[un] = -1; deux = int(std::max_element(nb, nb + 8) - nb);      // shortcut: deux matieres par morceau ; la ou trois se touchent, la troisieme a la photo de la premiere et garde sa couleur
	constexpr int V = COTE + 1; const float jupe = maille * 3.f + float(Taille(c.n) * Taille(c.n) / (8. * R)) * .1f; m.P.reserve((V * V + 4 * V) * 3); m.N.reserve(m.P.capacity()); m.C.reserve((V * V + 4 * V) * 4);
	auto Pose = [&](int i, int j, float bas) { const int a = (j + G) * M + i + G; const D3 x = p[a] - d[a] * bas, n = Unite(Croix(p[a + 1] - p[a - 1], p[a + M] - p[a - M])); for (double t : { x.x, x.y, x.z }) m.P.push_back(float(t)); for (double t : { n.x, n.y, n.z }) m.N.push_back(float(t)); m.C.insert(m.C.end(), { q[a].c[0], q[a].c[1], q[a].c[2], q[a].roc }); const auto Part = [&](int roche) { return MATIERE[std::min<int>(roche, 40)] == deux ? 1.f : 0.f; }; m.U.insert(m.U.end(), { Paire(un, deux, Mele(Part(q[a].roche), Part(q[a].autre), q[a].mele)), q[a].gravier, q[a].sable, q[a].neige, q[a].trempe, q[a].Patine(0) / 255.f, q[a].Patine(1) / 255.f, q[a].Patine(2) / 255.f }); };
	for (int j = 0; j < V; ++j) for (int i = 0; i < V; ++i) Pose(i, j, 0.f);
	auto Carre = [](std::vector<int32_t>& t, int a, int b, int e, int f) { t.insert(t.end(), { a, b, f, a, f, e }); };      // a-b en bas, e-f au-dessus, vus de dehors
	for (int j = 0; j < COTE; ++j) for (int i = 0; i < COTE; ++i) 
	{
		const int a = j * V + i, b = (j + G) * M + i + G; if (Long(p[b] - p[b + M + 1]) < Long(p[b + 1] - p[b + M])) Carre(m.T, a, a + 1, a + V, a + V + 1); else m.T.insert(m.T.end(), { a, a + 1, a + V, a + 1, a + V + 1, a + V });      // plie selon la plus courte diagonale : une arete en biais ne fait plus des dents de scie
	}
	// une jupe descend au bord : elle bouche la fente avec un voisin plus grossier
	auto Bord = [](int b, int s) { const int i = b == 0 ? s : b == 1 ? COTE : b == 2 ? COTE - s : 0, j = b == 0 ? 0 : b == 1 ? s : b == 2 ? COTE : COTE - s; return j * V + i; };
	for (int b = 0; b < 4; ++b) { const int de = int(m.P.size() / 3); for (int t = 0; t < V; ++t) Pose(b == 0 ? t : b == 1 ? COTE : b == 2 ? COTE - t : 0, b == 0 ? 0 : b == 1 ? t : b == 2 ? COTE : COTE - t, jupe); for (int t = 0; t < COTE; ++t) Carre(m.T, de + t, de + t + 1, Bord(b, t), Bord(b, t + 1)); }
	// Les pierres assez grosses pour se voir a la distance ou ce morceau se montre ; posees sur le sol dessine, couchees le long de la pente. Dans un eboulis, celles de moins de dix centimetres sont dans la photo : les sculpter prenait quinze millions de triangles
	if (c.n + 5 >= GROS) for (int e = std::max(GROS, c.n), der = c.n == FIN ? MENU : c.n + 5; e <= der; ++e) for (int j = 0, N = 1 << (e - c.n); j < N; ++j) for (int i = 0; i < N; ++i)
	{
		Pierre r; if (!Tombe(S, { c.f, e, c.i * N + i, c.j * N + j }, r) || (e == MENU && r.sol.gravier > .8f)) continue; const Face& F = LaFace(c.f); const double w = Dot(r.n, F.n), x = (std::atan(Dot(r.n, F.u) / w) + Pi / 4. - c.i * k) / pas + G, y = (std::atan(Dot(r.n, F.v) / w) + Pi / 4. - c.j * k) / pas + G; const int a = int(y) * M + int(x); const double u = x - int(x), v = y - int(y);
		if (e > 23) if (const D3 pa = Croix(p[a + 1] - p[a], p[a + M] - p[a]); Dot(pa, r.n) < .69 * Long(pa)) continue;      // comme Glisse, pour les petites
		const D3 o = (p[a] * (1. - u) + p[a + 1] * u) * (1. - v) + (p[a + M] * (1. - u) + p[a + M + 1] * u) * v, pente = Unite(Croix(p[a + 1] - p[a], p[a + M] - p[a])), z = r.tenu ? r.debout : Unite(pente * (r.pris ? .35 : .7) + r.n * (r.pris ? .65 : .3) + D3{ Sort(1, 1, r.s) - .5, Sort(2, 1, r.s) - .5, Sort(3, 1, r.s) - .5 } * .35); const float vu = r.D / (maille * COTE);
		Sculpte(m, r, c.f, r.tenu ? o - r.pente * (ENFOUI * r.b) : o + z * (Sorti(r) * r.haut), z, vu > .12f ? 3 : vu > .08f ? 2 : vu > .04f || (c.n == FIN && !r.sol.ronde) ? 1 : 0);
	}
	if (mouille)
	{
		m.E.resize(V * V * 6); for (int j = 0; j < V; ++j) for (int i = 0; i < V; ++i) { const int a = (j + G) * M + i + G; float n = q[a].eau; int de = a; if (n < -1e8f) for (int b : { -1, 1, -M, M, -M - 1, M + 1, M - 1, 1 - M }) if (const float v = q[a + b].eau; v > -1e8f && (n < -1e8f || v < n)) { n = v; de = a + b; } const bool sec = n < -1e8f; if (sec) n = q[a].h; const D3 x = d[a] * (R + n) - m.Centre; float* e = &m.E[(j * V + i) * 6]; e[0] = float(x.x); e[1] = float(x.y); e[2] = float(x.z); e[3] = sec ? -9.f : n - q[a].h; const FAxes A(d[a]); const D3 N = Croix(p[a + 1] - p[a - 1], p[a + M] - p[a - M]); const double z = std::max(Dot(N, d[a]), 1e-6 * Long(N)); e[4] = Borne(float(Dot(N, A.Est) / z), -.5f, .5f); e[5] = Borne(float(Dot(N, A.Sud) / z), -.5f, .5f); if (n > 1.5f) { e[4] = q[de].court[0]; e[5] = -q[de].court[1]; } }
		for (int j = 0; j < COTE; ++j) for (int i = 0; i < COTE; ++i) { const int a = j * V + i; bool eau = false; for (int b : { a, a + 1, a + V, a + V + 1 }) eau |= m.E[b * 6 + 3] > -RIVE; if (eau) Carre(m.Te, a, a + 1, a + V, a + V + 1); }
		for (int b = 0; b < 4; ++b)      // et une jupe aussi, la ou l'eau est profonde : deux voisins ne dessinent pas les memes vagues
		{
			const int de = int(m.E.size() / 6); for (int t = 0; t < V; ++t) { const int a = Bord(b, t); float e[6]; std::copy_n(&m.E[a * 6], 6, e); const D3 z = d[(a / V + G) * M + a % V + G] * std::min(maille, 8.f); e[0] -= float(z.x); e[1] -= float(z.y); e[2] -= float(z.z); m.E.insert(m.E.end(), e, e + 6); }
			for (int t = 0; t < COTE; ++t) if (m.E[(de + t) * 6 + 3] > 3.f && m.E[(de + t) * 6 + 9] > 3.f) Carre(m.Te, de + t, de + t + 1, Bord(b, t), Bord(b, t + 1));
		}
	}
	return m;
}

/** Quels morceaux montrer depuis l'oeil o, et lesquels calculer d'abord. Pret(cle) : adresse du morceau (Bas et Hautm suffisent), nulle s'il n'est pas la ; les carres c doivent l'etre. Montre(cle) et Demande(cle, distance) sont appelees. finesse : un carre est coupe en quatre quand on en est plus pres que finesse fois son cote, mesure le long de la pente. */
template<class P, class M, class D> void Parcourt(Cle c, D3 o, double finesse, const P& Pret, const M& Montre, const D& Demande)
{
	const auto* Ici = Pret(c); auto Cache = [&](Cle k, double haut) { const D3 n = Milieu(k); const double t = Taille(k.n) * .75, r = Long(o), a = std::acos(std::min(1., Dot(n, o) / r)) - t / R, h = std::acos(std::min(1., R / std::max(r, R + 2.))) + std::acos(R / (R + std::max(1., haut))); return a > h; };      // derriere l'horizon
	if (Cache(c, Ici->Hautm)) return;
	const double t = Taille(c.n), d = std::max(0., Long(Milieu(c) * std::max(R + Ici->Bas, std::min(Long(o), R + Ici->Hautm)) - o) - .5 * t);      // de l'oeil au bord du carre, a son altitude
	const double raide = Ici->Hautm - Ici->Bas, cote = std::min(std::sqrt(t * t + raide * raide), 1.35 * t);      // une paroi a plus de surface que son ombre au sol : elle se coupe plus tot
	if (c.n < FIN && d < finesse * cote)
	{
		bool tous = true; Cle e[4]; for (int k = 0; k < 4; ++k) { e[k] = { c.f, c.n + 1, c.i * 2 + (k & 1), c.j * 2 + (k >> 1) }; if (!Cache(e[k], Ici->Hautm + 300.) && !Pret(e[k])) { Demande(e[k], d); tous = false; } }
		if (tous) { for (const Cle& k : e) if (Pret(k)) Parcourt(k, o, finesse, Pret, Montre, Demande); return; }
	}
	Montre(c);
}
}
