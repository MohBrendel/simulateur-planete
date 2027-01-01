// De la meteo du globe a l'air d'un nuage : une colonne de 12 couches de 96 km devient les profils du domaine fin, et son ciel de depart. Du C++ nu : les essais le font tourner sans Unreal.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace NuagesColonne
{
constexpr int K = 12, PROFILS = 15;                     // couches de planete.py ; profils de nuage.comp
constexpr double SIGMA[K + 1] = { 1, .97, .92, .85, .76, .66, .56, .46, .36, .26, .17, .09, 0 }, G = 9.81, RD = 287., CP = 1005., P0 = 1e5;

/** Une colonne du globe, dans l'ordre ou globe.py l'ecrit : temperature potentielle (K), eau (kg/kg), vent vers l'est et le nord (m/s) ; puis au sol pression (Pa), altitude (m), temperature du sol (K), terre (0 a 1), et ciel couvert par les nuages bas, moyens, hauts (0 a 1). */
struct FColonne { float Th[K], Q[K], Est[K], Nord[K], Ps, Haut, Ts, Terre, Couvert[3]; };
constexpr int NOMBRES = sizeof(FColonne) / sizeof(float);

/** La grille du domaine fin, comme couches() dans carte.py. */
struct FGrille { int N, Nz; double Dx, Etire_Z, T00; };
inline double Face(const FGrille& A, double k) { const double x = k / A.Nz; return (A.Etire_Z > 0. ? std::sinh(A.Etire_Z * x) / A.Etire_Z : x) * A.Nz * A.Dx; }

inline double Sature(double T, double p)                // eau que l'air peut porter : sur l'eau, puis sur la glace quand il gele. Comme CONDENSE dans nuage.comp
{
	const double f = std::clamp((T - 238.15) / 30., 0., 1.), e = 610.94 * std::exp(17.625 * (T - 273.15) / (T - 30.11)), g = 611.21 * std::exp(22.587 * (T - 273.15) / (T + .7));
	return .622 * (f * e / (p - .378 * e) + (1. - f) * g / (p - .378 * g));
}

/** La loi normale a l'envers (Tukey) : de combien d'ecarts types faut-il depasser la moyenne pour ne garder qu'une part a du ciel. */
inline double Seuil(double a) { a = std::clamp(a, .004, .996); return (std::pow(a, .135) - std::pow(1. - a, .135)) / .1975; }

/** Altitude (m) et temperature (K) au milieu de chaque couche. */
inline void Couches(const FColonne& C, double* z, double* T)
{
	double h = C.Haut; for (int k = 0; k < K; ++k)
	{
		const double s = .5 * (SIGMA[k] + SIGMA[k + 1]); T[k] = C.Th[k] * std::pow(s * C.Ps / P0, RD / CP);
		z[k] = h + RD * T[k] / G * std::log(SIGMA[k] / s); if (k < K - 1) h += RD * T[k] / G * std::log(SIGMA[k] / SIGMA[k + 1]);
	}
}
inline double Entre(const float* V, const double* z, double Z) { int k = 0; while (k < K - 2 && Z > z[k + 1]) ++k; const double x = std::clamp((Z - z[k]) / (z[k + 1] - z[k]), 0., 1.); return V[k] * (1. - x) + V[k + 1] * x; }

/** Le temps qu'il fait dans la colonne, a l'altitude Z : K, hPa, m/s vers l'est et le nord. */
struct FTemps { double T, P, Est, Nord; };
inline FTemps Temps(const FColonne& C, double Z)
{
	double z[K], T[K]; Couches(C, z, T); int k = 0; while (k < K - 1 && Z > z[k + 1]) ++k;      // sous la premiere couche et au-dessus de la derniere, 6,5 K par km et plus rien
	const double x = k < K - 1 ? (Z - z[k]) / (z[k + 1] - z[k]) : 0., t = x < 0. ? T[0] + .0065 * (z[0] - Z) : k < K - 1 ? T[k] * (1. - x) + T[k + 1] * x : T[k], p = .5 * (SIGMA[k] + SIGMA[k + 1]) * C.Ps * std::exp(-G * (Z - z[k]) / (RD * .5 * (T[k] + t)));
	return { t, p / 100., Entre(C.Est, z, Z), Entre(C.Nord, z, Z) };
}

/** Les colonnes de toute la planete, heure par heure, ecrites par vie.py : 16 nombres, le plus petit et le pas de chacune des NOMBRES grandeurs, puis tout en entiers de 16 bits. */
struct FColonnes
{
	std::vector<uint16_t> V; float Bas[NOMBRES] = {}, Pas[NOMBRES] = {}; int Images = 0, H = 0, Nombre = 0, Dernier = 0; double Heures = 3., Jour0 = 0., Soleil[3] = { 1., 0., 0. };      // H lignes, 2 H colonnes ; Heures entre deux images ; Nombre : celles deja calculees, jusqu'a Dernier, rangees a leur numero modulo Images ; Jour0 : jour de l'annee a la longitude 0
	bool Charge(const uint8_t* O, size_t Taille)
	{
		float E[16]; const size_t D = sizeof(E) + sizeof(Bas) + sizeof(Pas); if (Taille < D) return false;
		std::memcpy(E, O, sizeof(E)); std::memcpy(Bas, O + sizeof(E), sizeof(Bas)); std::memcpy(Pas, O + sizeof(E) + sizeof(Bas), sizeof(Pas)); Images = int(E[0]); Heures = E[1]; H = int(E[2]); Jour0 = E[4]; for (int i = 0; i < 3; ++i) Soleil[i] = E[5 + i]; Nombre = int(E[8]); Dernier = int(E[9]);
		if (int(E[3]) != NOMBRES || Images < 1 || Nombre < 1 || Nombre > Images || H < 2 || Heures <= 0. || Taille != D + size_t(Images) * H * 2 * H * NOMBRES * 2) { Images = 0; return false; }
		V.resize((Taille - D) / 2); std::memcpy(V.data(), O + D, Taille - D); return true;
	}
	double Fin() const { return Dernier * Heures; }
	/** Avant la premiere image gardee ou apres la derniere, le temps de la plus proche. */
	FColonne Lis(double x, double y, double z, double Heure) const
	{
		const int L = 2 * H; const double T = std::clamp(Heure / Heures, double(Dernier - Nombre + 1), double(Dernier)), X = (std::atan2(y, x) / (2. * 3.14159265358979) + .5) * L - .5, Y = std::clamp((.5 - std::asin(std::clamp(z, -1., 1.)) / 3.14159265358979) * H - .5, 0., H - 1.);
		const int xa = int(std::floor(X)), ya = std::min(int(Y), H - 2), i = int(std::floor(T)); const double t = T - i, fx = X - xa, fy = Y - ya; float R[NOMBRES] = {};
		for (int c = 0; c < 8; ++c)
		{
			const double w = (c & 1 ? fx : 1. - fx) * (c & 2 ? fy : 1. - fy) * (c & 4 ? t : 1. - t); if (w <= 0.) continue;
			const uint16_t* P = &V[((size_t(((i + (c >> 2)) % Images + Images) % Images) * H + ya + (c >> 1 & 1)) * L + (xa + (c & 1) + L) % L) * NOMBRES]; for (int q = 0; q < NOMBRES; ++q) R[q] += float(w * P[q]);
		}
		for (int q = 0; q < NOMBRES; ++q) R[q] = Bas[q] + Pas[q] * R[q];
		FColonne S; std::memcpy(&S, R, sizeof(S)); return S;
	}
};

/** Ce que l'on tire d'une colonne : les profils de nuage.comp (Nz + 2 valeurs chacun), et par couche du domaine l'ecart type de l'humidite et l'etage qui la porte. */
struct FAir { double Lcl = 0., Marge[3] = {}; };

constexpr double TACHE = .10;                            // ecart type de l'humidite relative entre deux points d'une maille de 96 km

/** Profils : PROFILS x (Nz + 2) valeurs. Tache : 3 x Nz, ecart type de l'eau de chaque etage (kg/kg). Cx, Cy : l'axe x du domaine, en est et nord ; y est a sa gauche. */
inline FAir Pose(const FColonne& C, const FGrille& A, double Cx, double Cy, float* Profils, float* Tache)
{
	FAir R; const int Nz = A.Nz, L = Nz + 2; double z[K], T[K]; Couches(C, z, T); auto Lit = [&](const float* V, double Z) { return Entre(V, z, Z); };
	// Le bas : l'air brasse par le sol jusqu'ou il condense (Bolton 1980), si le sol est plus chaud que lui
	const double e = C.Q[0] * C.Ps / .622, Td = 243.5 / (17.67 / std::log(std::max(e, 1.) / 611.2) - 1.) + 273.15, Bas = 125. * std::max(T[0] - Td, .5), Brasse = std::clamp((C.Ts - T[0] + 1.5) / 2., 0., 1.); R.Lcl = C.Haut + std::clamp(Bas, 250., 3000.);
	double Ex = std::pow(C.Ps * std::exp(G * C.Haut / (RD * T[0])) / P0, RD / CP); auto P = [&](int f, int k) -> float& { return Profils[f * L + k + 1]; };
	for (int k = 0; k < Nz; ++k)
	{
		const double f0 = Face(A, k), f1 = Face(A, k + 1), Z = .5 * (f0 + f1), w = Brasse * std::clamp((R.Lcl + 150. - Z) / 300., 0., 1.);
		const double Th = Lit(C.Th, Z) * (1. - w) + w * (C.Th[0] + .1), Q = std::max(Lit(C.Q, Z) * (1. - w) + w * C.Q[0] * .98, 1e-7), E = Lit(C.Est, Z), No = Lit(C.Nord, Z);
		const double D = G * (f1 - f0) / (CP * Th), x = Ex - .5 * D, p = P0 * std::pow(x, CP / RD); Ex -= D;
		P(3, k) = x; P(4, k) = p; P(0, k) = p / (RD * Th * x); P(2, k) = Th * (1. + .61 * Q); P(5, k) = Z < 11000. ? 1.7 / 86400. / x : 0.; P(6, k) = std::clamp((Z / Face(A, Nz) - .8) / .2, 0., 1.) / 60.;
		P(7, k) = Cx * E + Cy * No; P(8, k) = Cx * No - Cy * E; P(9, k) = Th - A.T00; P(10, k) = Q; P(11, k) = P(12, k) = P(13, k) = 0.; P(14, k) = 1.;
		for (int i = 0; i < 3; ++i) Tache[i * Nz + k] = 0.;
	}
	for (int k = 0; k < Nz; ++k) if (.5 * (Face(A, k) + Face(A, k + 1)) > R.Lcl) P(10, k) = float(std::min(double(P(10, k)), .88 * Sature((P(9, k) + A.T00) * P(3, k), P(4, k))));      // hors des couches ci-dessous, l'air ne deborde pas : planete.c compte sa saturation sur l'eau, meme dans le froid des cirrus
	// Chaque etage couvert a une couche humide ; elle deborde la ou le hasard du ciel l'a faite plus humide que la moyenne, sur la part que la planete a comptee
	const double Bords[4] = { P0, 68000., 44000., 9000. }; for (int i = 0; i < 3; ++i)
	{
		int Mieux = -1; double Hr = 0.;
		for (int k = 0; k < Nz; ++k) { const double Z = .5 * (Face(A, k) + Face(A, k + 1)), p = P(4, k), hr = P(10, k) / Sature((P(9, k) + A.T00) * P(3, k), p); if (p > Bords[i] || p <= Bords[i + 1] || Z < R.Lcl + (i ? 0. : 300.) || Z > .8 * Face(A, Nz)) continue; if (hr > Hr) { Hr = hr; Mieux = k; } }
		if (Mieux < 0 || C.Couvert[i] < .02) continue;
		R.Marge[i] = Hr;
		const double Zm = .5 * (Face(A, Mieux) + Face(A, Mieux + 1)), Epais = i == 0 ? 500. : i == 1 ? 600. : 800., Vise = 1. + TACHE * Seuil(C.Couvert[i]);
		for (int k = 0; k < Nz; ++k)
		{
			const double Z = .5 * (Face(A, k) + Face(A, k + 1)), g = std::exp(-(Z - Zm) * (Z - Zm) / (Epais * Epais)); if (Z < R.Lcl || g < .02 || Z < C.Haut) continue;
			const double qs = Sature((P(9, k) + A.T00) * P(3, k), P(4, k)); P(10, k) += g * (Vise * qs - P(10, k)); Tache[i * Nz + k] = TACHE * qs * g;
		}
	}
	for (int f = 0; f < PROFILS; ++f) { Profils[f * L] = P(f, 0); Profils[f * L + Nz + 1] = P(f, Nz - 1); }      // les bords repetent
	for (int k = 0; k <= Nz; ++k) Profils[L + k + 1] = .5f * (Profils[k] + Profils[k + 1]);      // densite aux faces
	return R;
}

/** Les masses des couches a chaque niveau de la multigrille, comme multigrille() dans carte.py. Prof : ou commence chaque niveau dans Niv ; Mz : ses couches. */
inline void Niveaux(const FGrille& A, const float* Profils, int Combien, const int* Mz, const int* Prof, float* Niv)
{
	const int L = A.Nz + 2; auto E = [&](int k) { return (Face(A, k + 1) - Face(A, k)) / A.Dx; };
	for (int i = 0; i < Combien; ++i)
	{
		float* V = Niv + Prof[i]; const int m = Mz[i];
		if (i) { const float* U = Niv + Prof[i - 1]; for (int k = 0; k < m; ++k) V[k] = .5f * (U[2 * k] + U[2 * k + 1]); for (int k = 0; k <= m; ++k) V[m + k] = U[2 * m + 2 * k]; continue; }
		for (int k = 0; k < m; ++k) V[k] = float(Profils[k + 1] * E(k));
		for (int k = 0; k <= m; ++k) V[m + k] = float(Profils[L + k + 1] / (k == 0 ? E(0) : k == m ? E(m - 1) : .5 * (E(k - 1) + E(k))));
	}
}

/** Un nombre de 0 a 1, toujours le meme pour le meme rang. */
inline float Sort(uint32_t i) { i ^= i >> 16; i *= 0x45d9f3bu; i ^= i >> 16; i *= 0x45d9f3bu; i ^= i >> 16; return float(i >> 8) / 16777216.f; }

/** Un hasard doux qui se repete sans couture sur le domaine : moyenne nulle, ecart type 1. Taille : la longueur des taches, en part du domaine. */
inline void Taches(int N, uint32_t Graine, float* V)
{
	auto Alea = [&Graine] { Graine ^= Graine << 13; Graine ^= Graine >> 17; Graine ^= Graine << 5; return Graine / 4294967296.; };
	std::fill(V, V + N * N, 0.f);
	for (int m : { 3, 6, 12, 24 })                        // quatre tailles, de 16 a 2 km pour 48 km. La plus grosse compte le plus
	{
		static thread_local float P[24 * 24]; for (int i = 0; i < m * m; ++i) P[i] = float(2. * Alea() - 1.); const float Poids = std::pow(3.f / m, .55f);
		for (int j = 0; j < N; ++j) for (int i = 0; i < N; ++i)
		{
			const float x = float(i) * m / N, y = float(j) * m / N; const int a = int(x), b = int(y); const float s = x - a, t = y - b, u = s * s * (3.f - 2.f * s), v = t * t * (3.f - 2.f * t); const int c = (a + 1) % m, d = (b + 1) % m;
			V[j * N + i] += Poids * ((P[b * m + a] * (1.f - u) + P[b * m + c] * u) * (1.f - v) + (P[d * m + a] * (1.f - u) + P[d * m + c] * u) * v);
		}
	}
	double S = 0., S2 = 0.; for (int i = 0; i < N * N; ++i) { S += V[i]; S2 += double(V[i]) * V[i]; } const float M = float(S / (N * N)), D = float(1. / std::sqrt(std::max(S2 / (N * N) - double(M) * M, 1e-12))); for (int i = 0; i < N * N; ++i) V[i] = (V[i] - M) * D;
}
}
