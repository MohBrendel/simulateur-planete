// Le sol de la planete, de l'orbite a un metre : la carte a 5 km (out/sol.bin, voir sol.py) et tout le detail plus fin, calcule a la demande en chaque point.
// Aucune dependance a Unreal : Terrain.cpp s'en sert dans le jeu, essais/sol.cpp le dessine sans Unreal. Repere de la planete : centre en 0, z vers le nord, metres.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace NuagesSol
{
constexpr double R = 6371000., Pi = 3.14159265358979323846;
enum { GRANITE, DIORITE, GABBRO, ARDOISE = 14, CHARBON = 39, ALLUVIONS = 28, DUNES, LOESS, MORAINE, ARGILE_LAC = 34, SABLES_COTE = 35, TOURBE = 36, ROCHE_POURRIE = 37, LATERITE = 38, GLACE = 254 };      // les codes de roches.hpp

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

/** Ce que la carte a 5 km dit d'un lieu. */
struct Lieu { float h = 0.f, est = 0.f, nord = 0.f, eau = -1e9f, bord = 0.f, rude = 0.f, temp = 0.f, pluie = 0.f, ep = 0.f, sable = 0.f, glace = 0.f, debit = 0.f; float vent[4] = {}; uint8_t roche = 0, sol = 255; float teinte[3] = {}; };      // est, nord : pentes ; eau : niveau du lac ; bord : 0 a terre, 1 au milieu du lac

struct Carte
{
	int32_t L = 0, H = 0, l = 0, h = 0; std::vector<int16_t> Haut; std::vector<uint8_t> Eau, Roche, Sol, Ep, Debit, Pluie, Rude, Teinte; std::vector<int8_t> Temp; std::vector<float> Vent;
	bool Charge(const char* Fichier)
	{
		FILE* f = std::fopen(Fichier, "rb"); if (!f) return false;
		char m[4]; int32_t t[4]; bool Bon = std::fread(m, 1, 4, f) == 4 && !std::memcmp(m, "SOL1", 4) && std::fread(t, 4, 4, f) == 4 && t[0] == 8192 && t[1] == 4096 && t[2] == 2048 && t[3] == 1024;
		auto Lit = [&](auto& v, size_t n) { if (Bon) { v.resize(n); Bon = std::fread(v.data(), sizeof(v[0]), n, f) == n; } };
		if (Bon) { L = t[0]; H = t[1]; l = t[2]; h = t[3]; } const size_t N = size_t(L) * H, n = size_t(l) * h;
		Lit(Haut, N); for (auto* v : { &Eau, &Roche, &Sol, &Ep, &Debit }) Lit(*v, N); Lit(Temp, n); Lit(Pluie, n); Lit(Rude, n); Lit(Teinte, N / 4 * 3); Lit(Vent, 360 * 720 * 4); std::fclose(f); if (!Bon) L = 0; return Bon;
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
		auto W = [](float t, float* w, float* d) { const float s = 1.f - t; w[0] = s * s * s / 6.f; w[1] = (3.f * t * t * t - 6.f * t * t + 4.f) / 6.f; w[2] = (3.f * s * s * s - 6.f * s * s + 4.f) / 6.f; w[3] = t * t * t / 6.f; d[0] = -s * s * .5f; d[1] = (3.f * t * t - 4.f * t) * .5f; d[2] = -(3.f * s * s - 4.f * s) * .5f; d[3] = t * t * .5f; };
		float wx[4], dx[4], wy[4], dy[4], gx = 0.f, gy = 0.f; W(a, wx, dx); W(b, wy, dy); float eau = 0.f, pe = 0.f; int pres = 0; float mieux = -1.f;
		for (int q = 0; q < 4; ++q)
		{
			const int jj = std::min(std::max(j + q - 1, 0), H - 1); float s = 0.f, d = 0.f;
			for (int p = 0; p < 4; ++p)
			{
				const size_t k = size_t(jj) * L + (i + p - 1 + L) % L; const float z = Haut[k] * .5f, w = wx[p] * wy[q]; s += z * wx[p]; d += z * dx[p]; if (Eau[k]) { pe += w; eau += w * (z + Eau[k]); } r.sable += w * (Sol[k] == DUNES) * Ep[k]; r.glace += w * (Sol[k] == GLACE); r.debit += w * Debit[k]; r.ep += w * Ep[k];
				if (w > mieux) { mieux = w; pres = int(k); }
			}
			r.h += s * wy[q]; gx += d * wy[q]; gy += s * dy[q];
		}
		if (pe > .02f) { r.eau = eau / pe; r.bord = pe; }
		const double cl = std::max(std::sqrt(std::max(1. - n.z * n.z, 0.)), .02); r.est = float(gx / (2. * Pi * R / L * cl)); r.nord = float(-gy / (Pi * R / H)); r.roche = Roche[pres]; r.sol = Sol[pres];
		r.temp = Deux(Temp, l, h, u, v); r.pluie = std::pow(10.f, (Deux(Pluie, l, h, u, v) - 100.f) / 50.f); r.rude = Deux(Rude, l, h, u, v) * 4.f; for (int c = 0; c < 3; ++c) r.teinte[c] = Deux(Teinte, L / 2, H / 2, u, v, c, 3) / 255.f; for (int c = 0; c < 4; ++c) r.vent[c] = Deux(Vent, 720, 360, u, v, c, 4);
		return r;
	}
};

// ---- Six faces de cube autour de la planete. (a, b) : angles sur la face, de -pi/4 a pi/4
struct Face { D3 n, u, v; };
inline const Face& LaFace(int f) { static const Face F[6] = { { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, { { -1, 0, 0 }, { 0, -1, 0 }, { 0, 0, 1 } }, { { 0, 1, 0 }, { -1, 0, 0 }, { 0, 0, 1 } }, { { 0, -1, 0 }, { 1, 0, 0 }, { 0, 0, 1 } }, { { 0, 0, 1 }, { 0, 1, 0 }, { -1, 0, 0 } }, { { 0, 0, -1 }, { 0, 1, 0 }, { 1, 0, 0 } } }; return F[f]; }
inline D3 Direction(int f, double a, double b) { const Face& F = LaFace(f); return Unite(F.n + F.u * std::tan(a) + F.v * std::tan(b)); }

/** Un point du sol, pret a dessiner. */
struct Point { float h = 0.f, eau = -1e9f, roc = 0.f; float c[3] = {}; };      // eau : niveau de l'eau, -1e9 s'il n'y en a pas ; roc : 1 sur la roche nue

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
inline void Detail(double x, double y, uint32_t s, const Lieu& l, float maille, float& h, float& gx, float& gy)
{
	const float terre = h > 0.f ? 1.f : .35f, rivage = .22f + .78f * Lisse(0.f, 260.f, std::fabs(h)), glace = 1.f - .7f * Lisse(.3f, .7f, l.glace), mont = Lisse(50.f, 220.f, l.rude), sable = 1.f - .85f * Lisse(2.f, 12.f, l.sable), A = std::min(900.f, 7.f + 1.6f * l.rude) * terre * rivage * glace * sable * (1.f - l.bord);
	// les grandes formes : collines, et chaines a aretes vives en montagne
	float a = .80f * A; double f = 1. / 9400.; for (int k = 0; k < 3; ++k, a *= .5f, f *= 2.03) { if (1. / f < 2.f * maille) return; const Bruit3 b = Bruit(x * f, y * f, s + k); const float q = std::sqrt(b.v * b.v + .012f), m = Mele(1.f, -1.8f * b.v / q, mont) * a; h += Mele(b.v, .55f - 1.8f * q, mont) * a;      // q : |b.v| arrondi, sinon les ravins changeraient de sens d'un coup sur l'arete
		 gx += m * float(f) * b.x; gy += m * float(f) * b.y; }
	// les ravins descendent la pente, chaque taille creuse les flancs de la precedente
	float g = .30f * A; f = 1. / 3900.; float px = gx, py = gy;
	for (int k = 0; k < 9; ++k, g *= .48f, f *= 1.93)
	{
		if (1. / f < 2.5f * maille) return;
		const float p = std::sqrt(px * px + py * py), w = std::min(g, .055f / float(f)) * Lisse(.01f, .30f, p) * (1.f - .8f * Lisse(.6f, 1.2f, p));      // une pente deja raide ne se creuse plus
		 if (w < .02f) continue;
		const Bruit3 r = Ravins(x * f, y * f, px, py, s + 40 + k); const float m = float(f) * w; h += w * (r.v - .25f); px += m * r.x; py += m * r.y;
	}
	gx = px; gy = py;
	// la roche des pentes raides, puis les bosses du sol
	const float raide = Lisse(.45f, 1.1f, std::sqrt(px * px + py * py)) * (.25f + .75f * glace); a = (.35f + 5.5f * raide) * (.4f + .6f * std::min(1.f, A / 60.f)) * sable; f = 1. / 46.;
	for (int k = 0; k < 6; ++k, a *= .47f, f *= 2.1) { if (1. / f < 2.f * maille) return; const Bruit3 b = Bruit(x * f, y * f, s + 60 + k); h += a * (Mele(b.v, .5f - 2.f * std::fabs(b.v), raide)); }
}

/** Le sol au point n (direction depuis le centre). maille : distance (m) entre deux points calcules. pente : celle du sol dessine, si on la connait deja, sinon -1. */
struct Terrain
{
	Carte C;
	bool Charge(const char* F) { return C.Charge(F); }
	Point Lis(D3 n, float maille) const
	{
		const Lieu l = C.Lis(n); const D3 est = Unite(D3{ -n.y - 1e-12, n.x, 0. }), nord = Croix(n, est); float h = 0.f, gx = 0.f, gy = 0.f; double poids = 0.;
		for (int f = 0; f < 6; ++f)      // pres d'une arete du cube, deux faces se fondent sur 40 km : pas de couture
		{
			const Face& F = LaFace(f); const double z = Dot(n, F.n); if (z < .4) continue; const double a = std::atan(Dot(n, F.u) / z), b = std::atan(Dot(n, F.v) / z), e = (Pi / 4. - std::max(std::fabs(a), std::fabs(b))) * R, w = e > 20000. ? 1. : e < -20000. ? 0. : (e + 20000.) / 40000.; if (w <= 0.) continue;
			const D3 ta = Unite(F.u - F.n * std::tan(a)), tb = Unite(F.v - F.n * std::tan(b)); float q = l.h, x = float(Dot(est, ta) * l.est + Dot(nord, ta) * l.nord), y = float(Dot(est, tb) * l.est + Dot(nord, tb) * l.nord);
			Detail(a * R, b * R, uint32_t(100 * f + 7), l, maille, q, x, y); 
			if (l.sable > 1.f && q > 2.f) { const float e0 = float(Dot(est, ta)), e1 = float(Dot(est, tb)), n0 = float(Dot(nord, ta)), n1 = float(Dot(nord, tb)), V[4] = { l.vent[0] * e0 + l.vent[1] * n0, l.vent[0] * e1 + l.vent[1] * n1, l.vent[2] * e0 + l.vent[3] * n0, l.vent[2] * e1 + l.vent[3] * n1 }; q += Dune(a * R, b * R, Borne(l.sable / 75.f + .35f * Bruit(a * R / 1800., b * R / 1800., 5).v, .04f, 1.f), V, maille) * Lisse(1.f, 8.f, l.sable) * (1.f - Lisse(.15f, .4f, std::sqrt(x * x + y * y))); }
			h += float(w) * q; gx += float(w) * x; gy += float(w) * y; poids += w; if (w == 1.) break;
		}
		h /= float(poids); gx /= float(poids); gy /= float(poids); Point r; const float p = std::sqrt(gx * gx + gy * gy);
		if (l.eau > -1e8f) { const float b = l.bord + .12f * Bruit(n.x * R / 2600., (n.y + n.z) * R / 2600., 11).v, d = Lisse(.38f, .75f, b); h = Mele(h, std::min(h, l.eau - 1.f - 45.f * d), Lisse(.30f, .50f, b)); if (b > .3f) r.eau = l.eau; }
		if (h < 4.f && l.h < 60.f && r.eau < -1e8f) r.eau = 0.f;
		r.h = h; Couleur(l, h, p, n, maille, r); return r;
	}
	/** Couleur sans eclairage : la teinte du climat sur les pentes douces, la roche sur les raides, la neige en haut. */
	void Couleur(const Lieu& l, float h, float p, D3 n, float maille, Point& r) const
	{
		static const uint8_t PATINE[41][3] = { { 191, 169, 156 }, { 110, 93, 75 }, { 110, 93, 75 }, { 155, 114, 54 }, { 199, 169, 127 }, { 115, 91, 85 }, { 88, 67, 56 }, { 88, 67, 56 }, { 199, 169, 127 }, { 199, 169, 127 }, { 214, 198, 175 }, { 161, 145, 125 }, { 88, 99, 93 }, { 129, 121, 97 }, { 101, 96, 84 }, { 173, 173, 173 }, { 199, 169, 127 }, { 196, 132, 111 }, { 129, 121, 97 }, { 146, 117, 78 }, { 152, 147, 134 }, { 182, 173, 146 }, { 182, 173, 146 }, { 173, 173, 173 }, { 194, 170, 139 }, { 204, 200, 185 }, { 200, 200, 200 }, { 166, 142, 136 }, { 146, 117, 78 }, { 236, 193, 129 }, { 199, 169, 127 }, { 129, 121, 97 }, { 161, 145, 125 }, { 140, 130, 115 }, { 150, 140, 120 }, { 214, 198, 175 }, { 55, 48, 41 }, { 140, 81, 54 }, { 113, 56, 32 }, { 49, 49, 49 }, { 155, 111, 98 } };      // roches.hpp
		const float roc = Lisse(.42f, .85f, p); float tache = 1.f; { double f = 1. / 700.; for (int k = 0; k < 5 && 1. / f > 2.f * maille; ++k, f *= 4.3) tache += .10f * Bruit(n.x * R * f, (n.y + .7 * n.z) * R * f, 21 + 10 * k).v; }
		 const uint8_t* c = PATINE[std::min<int>(l.roche, 40)]; r.roc = roc; const float neige = std::max(Lisse(.42f, .58f, l.glace + .22f * Bruit(n.x * R / 3100., (n.y + .7 * n.z) * R / 3100., 23).v), Lisse(-120.f, 220.f, h - ((l.temp + 6.f) / .0062f - 200.f * std::min(l.pluie, 3.f)) - 260.f * Lisse(.5f, 1.1f, p) + 90.f * Bruit(n.x * R / 400., (n.y + .7 * n.z) * R / 400., 22).v)), sable = Lisse(1.f, 8.f, l.sable) * (1.f - roc), plage = h < 5.f && h > -30.f && l.eau < -1e8f ? 1.f - roc : 0.f; static const float BLANC[3] = { .93f, .95f, .97f }, SABLE[3] = { .925f, .757f, .506f }, PLAGE[3] = { .84f, .776f, .686f };
		for (int k = 0; k < 3; ++k) { float t = Mele(l.teinte[k], .8f * c[k] / 255.f, roc * .85f); t = Mele(t, SABLE[k], sable * .6f); t = Mele(t, PLAGE[k], plage * .7f) * tache; if (h < 0.f) t *= .55f; r.c[k] = Borne(Mele(t, BLANC[k], neige), 0.f, 1.f); }
	}
	double Altitude(D3 n, float maille = 2.f) const { return Lis(n, maille).h; }
	/** Altitudes (m) et niveau de l'eau (-1e9 : a sec) sur un carre de cote (m) centre en n, N x N, du nord au sud puis d'ouest en est. Lisible depuis n'importe quel fil d'execution. */
	void Grille(D3 n, double cote, int N, float* h, float* eau) const { const D3 e = Unite(D3{ -n.y - 1e-12, n.x, 0. }), no = Croix(n, e); for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i) { const Point p = Lis(Unite(n + e * (((i + .5) / N - .5) * cote / R) + no * ((.5 - (j + .5) / N) * cote / R)), float(cote / N)); h[j * N + i] = p.h; if (eau) eau[j * N + i] = p.h < p.eau ? p.eau : -1e9f; } }
};

// ---- Les morceaux du sol : un arbre de carres sur chaque face, quatre fois plus fins a chaque etage
constexpr int COTE = 64, FIN = 18;      // carres par cote ; dernier etage : 0,6 m entre deux points
struct Cle { int32_t f = 0, n = 0, i = 0, j = 0; bool operator==(const Cle& o) const { return f == o.f && n == o.n && i == o.i && j == o.j; } bool operator<(const Cle& o) const { return n != o.n ? n < o.n : f != o.f ? f < o.f : j != o.j ? j < o.j : i < o.i; } };
inline double Taille(int n) { return Pi / 2. * R / double(1 << n); }      // metres
inline D3 Milieu(Cle c) { const double k = Pi / 2. / double(1 << c.n); return Direction(c.f, -Pi / 4. + (c.i + .5) * k, -Pi / 4. + (c.j + .5) * k); }

struct Morceau { D3 Centre; std::vector<float> P, N, C, U, E; std::vector<int32_t> T, Te; float Bas = 0.f, Hautm = 0.f; };      // P : positions depuis Centre (m) ; C : couleur et part de roche ; U : metres sur la face, modulo 1024, pour le grain du sol ; E : surface de l'eau (x, y, z, profondeur) ; T, Te : triangles

inline Morceau Batit(const Terrain& S, Cle c)
{
	constexpr int M = COTE + 3; const double k = Pi / 2. / double(1 << c.n), pas = k / COTE; const float maille = float(Taille(c.n) / COTE); Morceau m; std::vector<Point> q(M * M); std::vector<D3> d(M * M), p(M * M);
	const D3 mi = Milieu(c); m.Centre = mi * (R + S.C.Lis(mi).h); m.Bas = 1e9f; m.Hautm = -1e9f; bool mouille = false;
	for (int j = 0; j < M; ++j) for (int i = 0; i < M; ++i) { const int a = j * M + i; d[a] = Direction(c.f, -Pi / 4. + c.i * k + (i - 1) * pas, -Pi / 4. + c.j * k + (j - 1) * pas); q[a] = S.Lis(d[a], maille); p[a] = d[a] * (R + q[a].h) - m.Centre; if (q[a].h < q[a].eau) mouille = true; m.Bas = std::min(m.Bas, q[a].h); m.Hautm = std::max(m.Hautm, q[a].h); }
	constexpr int V = COTE + 1; const float jupe = maille * 3.f + float(Taille(c.n) * Taille(c.n) / (8. * R)) * .1f; m.P.reserve((V * V + 4 * V) * 3); m.N.reserve(m.P.capacity()); m.C.reserve((V * V + 4 * V) * 4);
	const double u0 = std::fmod((c.i * k) * R, 1024.), v0 = std::fmod((c.j * k) * R, 1024.);
	auto Pose = [&](int i, int j, float bas) { const int a = (j + 1) * M + i + 1; const D3 x = p[a] - d[a] * bas, n = Unite(Croix(p[a + 1] - p[a - 1], p[a + M] - p[a - M])); for (double t : { x.x, x.y, x.z }) m.P.push_back(float(t)); for (double t : { n.x, n.y, n.z }) m.N.push_back(float(t)); m.C.insert(m.C.end(), { q[a].c[0], q[a].c[1], q[a].c[2], q[a].roc }); m.U.insert(m.U.end(), { float(u0 + i * pas * R), float(v0 + j * pas * R) }); };
	for (int j = 0; j < V; ++j) for (int i = 0; i < V; ++i) Pose(i, j, 0.f);
	auto Carre = [](std::vector<int32_t>& t, int a, int b, int e, int f) { t.insert(t.end(), { a, b, f, a, f, e }); };      // a-b en bas, e-f au-dessus, vus de dehors
	for (int j = 0; j < COTE; ++j) for (int i = 0; i < COTE; ++i) { const int a = j * V + i; Carre(m.T, a, a + 1, a + V, a + V + 1); }
	// une jupe descend au bord : elle bouche la fente avec un voisin plus grossier
	for (int b = 0; b < 4; ++b) { const int de = int(m.P.size() / 3); for (int t = 0; t < V; ++t) Pose(b == 0 ? t : b == 1 ? COTE : b == 2 ? COTE - t : 0, b == 0 ? 0 : b == 1 ? t : b == 2 ? COTE : COTE - t, jupe); for (int t = 0; t < COTE; ++t) { auto A = [&](int s) { const int i = b == 0 ? s : b == 1 ? COTE : b == 2 ? COTE - s : 0, j = b == 0 ? 0 : b == 1 ? s : b == 2 ? COTE : COTE - s; return j * V + i; }; Carre(m.T, de + t, de + t + 1, A(t), A(t + 1)); } }
	if (mouille)
	{
		m.E.resize(V * V * 4); for (int j = 0; j < V; ++j) for (int i = 0; i < V; ++i) { const int a = (j + 1) * M + i + 1; float n = q[a].eau; for (int b : { -1, 1, -M, M, -M - 1, M + 1, M - 1, 1 - M }) n = std::max(n, q[a + b].eau); if (n < -1e8f) n = q[a].h; const D3 x = d[a] * (R + n) - m.Centre; float* e = &m.E[(j * V + i) * 4]; e[0] = float(x.x); e[1] = float(x.y); e[2] = float(x.z); e[3] = n - q[a].h; }
		for (int j = 0; j < COTE; ++j) for (int i = 0; i < COTE; ++i) { const int a = j * V + i; bool eau = false; for (int b : { a, a + 1, a + V, a + V + 1 }) eau |= m.E[b * 4 + 3] > 0.f; if (eau) Carre(m.Te, a, a + 1, a + V, a + V + 1); }
	}
	return m;
}

/** Quels morceaux montrer depuis l'oeil o, et lesquels calculer d'abord. Pret(cle) : adresse du morceau (Bas et Hautm suffisent), nulle s'il n'est pas la ; les carres c doivent l'etre. Montre(cle) et Demande(cle, distance) sont appelees. finesse : un carre est coupe en quatre quand on en est plus pres que finesse fois son cote. */
template<class P, class M, class D> void Parcourt(Cle c, D3 o, double finesse, const P& Pret, const M& Montre, const D& Demande)
{
	const auto* Ici = Pret(c); auto Cache = [&](Cle k, double haut) { const D3 n = Milieu(k); const double t = Taille(k.n) * .75, r = Long(o), a = std::acos(std::min(1., Dot(n, o) / r)) - t / R, h = std::acos(std::min(1., R / std::max(r, R + 2.))) + std::acos(R / (R + std::max(1., haut))); return a > h; };      // derriere l'horizon
	if (Cache(c, Ici->Hautm)) return;
	const double t = Taille(c.n), d = std::max(0., Long(Milieu(c) * std::max(R + Ici->Bas, std::min(Long(o), R + Ici->Hautm)) - o) - .5 * t);      // de l'oeil au bord du carre, a son altitude
	if (c.n < FIN && d < finesse * t)
	{
		bool tous = true; Cle e[4]; for (int k = 0; k < 4; ++k) { e[k] = { c.f, c.n + 1, c.i * 2 + (k & 1), c.j * 2 + (k >> 1) }; if (!Cache(e[k], Ici->Hautm + 300.) && !Pret(e[k])) { Demande(e[k], d); tous = false; } }
		if (tous) { for (const Cle& k : e) if (Pret(k)) Parcourt(k, o, finesse, Pret, Montre, Demande); return; }
	}
	Montre(c);
}
}
