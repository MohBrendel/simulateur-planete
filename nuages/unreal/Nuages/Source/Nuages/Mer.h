// L'etat de la mer la ou l'on est : d'ou viennent les vagues, leur hauteur, leur periode, et le courant. Du C++ nu : les essais le font tourner sans Unreal.
#pragma once
#include "Sol.h"

namespace NuagesSol
{
/** Le courant de surface de toute la planete, ecrit par globe.py : n lignes, 2 n colonnes, vers l'est puis vers le nord (m/s). */
struct Courants
{
	std::vector<float> V; int H = 0;
	bool Charge(const char* Fichier)
	{
		H = 0; FILE* f = std::fopen(Fichier, "rb"); if (!f) return false; float n = 0.f; bool Bon = std::fread(&n, 4, 1, f) == 1 && n >= 2.f && n <= 4096.f;
		if (Bon) { V.resize(size_t(n) * size_t(n) * 4); Bon = std::fread(V.data(), 4, V.size(), f) == V.size(); } std::fclose(f); if (Bon) H = int(n); return Bon;
	}
	void Lis(D3 n, float* r) const
	{
		r[0] = r[1] = 0.f; if (!H) return; const int L = 2 * H; const double x = (std::atan2(n.y, n.x) / (2. * Pi) + .5) * L - .5, y = std::min(std::max((.5 - std::asin(std::min(std::max(n.z, -1.), 1.)) / Pi) * H - .5, 0.), H - 1.001); const int i = int(std::floor(x)), j = int(y);
		for (int c = 0; c < 4; ++c) { const double w = (c & 1 ? x - i : 1. - x + i) * (c & 2 ? y - j : 1. - y + j); const size_t k = size_t(j + (c >> 1)) * L + (i + (c & 1) + L) % L; r[0] += float(w * V[k]); r[1] += float(w * V[size_t(H) * L + k]); }
	}
};

/** Comment naissent les vagues. Le vent pousse chaque vague d'autant mieux qu'il va plus vite qu'elle ; les deferlantes lui reprennent presque tout ; le reste allonge la vague
    (Kudryavtsev, Yurovskaya et Chapron 2021, leurs constantes). La cambrure se regle en moins d'une heure : il ne reste qu'une inconnue par cap, la longueur, et la croissance se resout d'un trait.
    Quand le vent tombe ou tourne, les vagues continuent sans lui : c'est la houle, et de nouvelles vagues naissent par-dessus. */
struct Mer
{
	static constexpr int CAPS = 24, TRAINS = 12, COURTES = 12; static constexpr double G = 9.81, VIE = 120., NAIT = 1.9;      // VIE : secondes que dure un train de vagues, le temps qu'un groupe passe ; NAIT : vent (m/s) sous lequel la viscosite eteint les rides
	Courants Eaux; float E[2][CAPS] = {}, T[2][CAPS] = {};      // ce qui arrive de chaque cap, mer du vent puis houle : energie (m2 par radian) et periode (s)
	double M0[2] = {}; float Courant[2] = {}, Vent[2] = {};        // variance de la hauteur (m2), des deux ; courant et vent a 10 m, vers l'est et le nord (m/s)
	float Train[TRAINS][4] = {}; double Age[TRAINS] = {}, Phase[TRAINS] = {}, Glisse[2] = {}, Risee[2] = {}; int Sorte[TRAINS] = {};      // pour Houle.ush : onde vers l'est et le sud (rad/m), ecart-type (m), phase ; Glisse, Risee : le chemin de ce qui flotte, et celui des rafales (m, est et sud)
	float Courte[COURTES] = {}, Raide = 0.f, Mouton = 0.f;      // variance des pentes des vagues de 12 m a 60 cm ; cambrure des trains ; part de la mer blanche d'ecume
	D3 Ou, Ancre; int Tour = 0; uint32_t Graine = 1;

	static double Force(double E0, double E1) { return 4. * std::sqrt(E0 + E1); }      // significative : la moyenne du tiers le plus haut
	double Hauteur() const { return Force(M0[0], M0[1]); }
	double Periode(int s) const { double e = 1e-12, p = 0.; for (int c = 0; c < CAPS; ++c) { e += E[s][c]; p += E[s][c] * T[s][c]; } return p / e; }

	/** Ce qui reste d'une vague que le vent ne nourrit plus, apres dt secondes : elle deferle tant qu'elle est cambree (Kudryavtsev 2021, eq. 18), puis ne perd que ce que l'air lui frotte (Ardhuin 2010, eq. 8 et 9). q : 1/w^4 */
	static double Use(double e, double q, double dt)
	{
		if (e < 1e-9) return 0.; const double w = std::pow(q, -.25), k = w * w / G, m = e * Pi / 2., a = k * k / .15, n = m / std::sqrt(1. + 2. * w * a * a * m * m * dt), h = 2. * std::sqrt(n);
		const double Air = 1.2e-3 * (16. * w * h * h / 1.5e-5 > 2e5 ? 16. * .007 * w * w * w * h / G : 2.4 * k * std::sqrt(3e-5 * w)); return e * n / m * std::exp(-Air * dt);
	}

	/** Ce qui arrive du cap c : on part de la terre, ou de 5000 km, et on revient vers n avec les vagues, sous le vent qu'il faisait quand elles sont passees. Vent(lieu, heures) : est et nord, m/s a 10 m. */
	template<class F> void Remonte(const Carte& C, D3 n, int c, F Souffle)
	{
		// shortcut: un seul groupe de houle par cap, et rien ne contourne les iles ; un vrai modele spectral si deux houles du meme cap doivent se croiser
		const FAxes A(n); const double a = 2. * Pi * (c + .5) / CAPS, Va = .87 * G / (4. * Pi) * std::min(std::max(double(E[0][c] + E[1][c] > 0.f ? T[E[1][c] > E[0][c]][c] : 8.f), 2.), 25.);      // la vitesse du groupe, celle de la derniere fois
		const D3 t = A.Est * std::cos(a) + A.Sud * std::sin(a); auto Loin = [](int j) { return 600. * (std::pow(1.3, j) - 1.); };
		int de = 0, a_ = 0; for (int j = 1; j <= 35; ++j) { const double d = Loin(j) / R; const Lieu l = C.Lis(n * std::cos(d) + t * std::sin(d)); if (l.h < 0.f || l.bord > .3f) { if (!de) de = j; a_ = j; } else if (de || Loin(j) > 12000.) break; }      // la plage ou l'on est ne compte pas
		double e = 0., q = 0., h = 0., qh = 1e-9, Da = 0.; if (de) for (int j = a_; j >= de; --j)      // e, q : la mer du vent ; h, qh : la houle
		{
			const double ds = Loin(j) - Loin(j - 1), s = .5 * (Loin(j) + Loin(j - 1)), d = s / R; const D3 P = n * std::cos(d) + t * std::sin(d), v = n * std::sin(d) - t * std::cos(d); float W[2]; Souffle(P, s / Va / 3600., W);
			const FAxes B(P); const double U = std::max(std::hypot(W[0], W[1]), .1f), co = (Dot(v, B.Est) * W[0] - Dot(v, B.Sud) * W[1]) / U, D = co > .05 ? 2. / Pi * co * co : 0., Plein = std::pow(U / (.85 * G), 4);      // .85 : la vague va alors aussi vite que le vent, il ne peut plus la pousser
			h = Use(h, qh, ds / Va); if (q > 0.) e = Use(e, q, ds / Va);
			if (D > Da) q *= std::pow(Da / D, 4. / 3.); Da = D;      // le vent tourne : vers son nouveau cap, les vagues n'ont que leur energie, pas encore la sienne
			auto Pousse = [&] { if (D > 0. && q < Plein) q = std::min(Plein, q + 5.16e-5 * U * U / (G * G * G) * ds * std::max(1. - NAIT * NAIT / (U * U), 0.)); return 2.14e-3 * U * G * std::pow(q, .75) * D; };      // soit e = 1,3e-6 x^3/4 et w = 11,8 x^-1/4, sans dimension
			double Vif = Pousse(); if (e > 0. && (Vif < .5 * e || q > 4. * Plein)) { qh = (h * qh + e * q) / (h + e); h += e; e = q = 0.; Vif = Pousse(); }
			e = std::max(e, Vif); if (e > 0. && h > 0. && q > .5 * qh) { e = std::max(e, h); q = std::max(q, qh); h = 0.; }      // la mer du vent a rattrape la houle : ce sont les memes vagues
		}
		E[0][c] = float(e); E[1][c] = float(h); T[0][c] = float(2. * Pi * std::pow(q, .25)); T[1][c] = float(h > 0. ? 2. * Pi * std::pow(qh, .25) : 0.);
	}

	double Hasard() { Graine = Graine * 1664525u + 1013904223u; return (Graine >> 8) / 16777216.; }

	/** Un train nait, de la mer du vent ou de la houle : son cap et sa periode sont tires dans ce qui arrive. */
	void Nait(int i)
	{
		int n = 0; for (int j = 0; j < TRAINS; ++j) n += j != i && Sorte[j]; const double Part = M0[1] / (M0[0] + M0[1] + 1e-12); const int s = Sorte[i] = n < (Part < .02 ? 0 : Part > .98 ? TRAINS : std::min(std::max(int(Part * TRAINS + .5), 3), TRAINS - 3));
		double S = 0.; for (float e : E[s]) S += e; double u = (i * 5 % TRAINS + Hasard()) / TRAINS * S; int c = 0; while (c < CAPS - 1 && u > E[s][c]) u -= E[s][c++];
		const double a = 2. * Pi * (c + Hasard()) / CAPS, r = std::min(std::max((i * 7 % TRAINS + Hasard()) / TRAINS, .05), .95), w = 2. * Pi / std::max(T[s][c], .5f) * (s ? .93 + .14 * r : std::pow(-1.25 / std::log(r), .25)), k = std::min(w * w / G, 2.);      // la houle, triee par le voyage, est reguliere ; la mer du vent a le spectre de Pierson et Moskowitz
		Train[i][0] = float(-std::cos(a) * k); Train[i][1] = float(-std::sin(a) * k); Phase[i] = 2. * Pi * Hasard();
	}

	/** Les vagues courtes, sous le vent du moment (V, m/s) pendant d secondes : chacune croit toute seule, d'autant plus vite qu'elle est courte (Plant 1982), jusqu'a deferler, et la viscosite l'use. Une rafale leve donc d'abord les rides,
	    un clapot d'un metre en un quart d'heure, et les plus longues attendent que la mer entiere grandisse. .09 : la cambrure ou elles deferlent, calee sur les pentes que Cox et Munk ont mesurees (1954). */
	void Clapote(double V, double d)
	{
		const double Tv = Periode(0), Lv = M0[0] > 1e-4 ? G * Tv * Tv / (4. * Pi) : 99., Us = (.75 + .067 * V) * 1e-3 * V * V;      // plus longues que la moitie de la mer du vent : ce sont deja les trains
		for (int i = 0; i < COURTES; ++i)
		{
			const double l = 12. * std::pow(.05, i / 11.), k = 2. * Pi / l, c2 = G / k + 7.3e-5 * k, w = k * std::sqrt(c2), a = (l < Lv ? .04 * Us / c2 * w * .5 * (1. + std::tanh(10. * (V / std::sqrt(c2) - .85))) : 0.) - 4.2e-6 * k * k, b = w / .0081, x = std::min(std::max(-2. * a * d, -60.), 60.);
			const double y = 1. / std::pow(std::max(Courte[i], 1e-6f), 2), z = std::fabs(a) < 1e-12 ? y + 2. * b * d : b / a + (y - b / a) * std::exp(x); Courte[i] = float(1. / std::sqrt(std::max(z, 1e-12)));      // dS/dt = a S - b S^3, resolu exactement
		}
	}

	/** n : ou l'on est ; ancre : l'origine du monde ; d : secondes ; Ici : le vent que l'on sent, rafales comprises, s'il differe de celui de la meteo. */
	template<class F> void Avance(const Carte& C, D3 n, D3 ancre, double d, F Souffle, const float* Ici = nullptr)
	{
		const bool Neuf = Long(n - Ou) * R > 50000.; if (Neuf) { Ou = n; Ancre = ancre; }
		for (int i = Neuf ? 3 * CAPS : 1; i--; Tour = (Tour + 1) % CAPS) Remonte(C, n, Tour, Souffle);      // trois fois, le temps que chaque vague trouve sa vitesse
		if (!Neuf) Ou = n; for (int s = 0; s < 2; ++s) { double S = 0.; for (float e : E[s]) S += e * 2. * Pi / CAPS; M0[s] += (S - M0[s]) * (Neuf ? 1. : 1. - std::exp(-d / 10.)); }
		Eaux.Lis(n, Courant); Souffle(n, 0., Vent); if (Ici) { Vent[0] = Ici[0]; Vent[1] = Ici[1]; } const double X = Courant[0], Y = -Courant[1], V = std::hypot(Vent[0], Vent[1]); Clapote(V, Neuf ? 1e7 : d);
		// L'ecume : ce que Callaghan et al. ont mesure en mer (2008), un peu moins si le vent vient de se lever (Brumer 2017 : comme la hauteur de la mer du vent, puissance 0,69)
		Mouton = float(.01 * (V < 3.7 ? 0. : V < 10.18 ? 3.18e-3 * std::pow(V - 3.7, 3) : std::min(4.82e-4 * std::pow(V + 1.98, 3), 10.)) * std::min(std::pow(Force(M0[0], 0.) * G / (.236 * V * V + 1e-3), .69), 1.));
		if (Long(ancre - Ancre) > 0.) { const FAxes A(Ancre); const D3 Q = (ancre - Ancre) * R; const double x = Dot(Q, A.Est), y = Dot(Q, A.Sud); Ancre = ancre; for (int i = 0; i < TRAINS; ++i) Phase[i] -= Train[i][0] * x + Train[i][1] * y; Glisse[0] -= x; Glisse[1] -= y; Risee[0] -= x; Risee[1] -= y; }      // l'origine change, pas les vagues
		int Nb[2] = {}; for (int i = 0; i < TRAINS; ++i) { Age[i] = Neuf ? (i + .5) / TRAINS : Age[i] + d / VIE; if (Neuf || Age[i] >= 1.) { Age[i] -= Age[i] >= 1.; Nait(i); } ++Nb[Sorte[i]]; }
		double r2 = 1e-8; for (int i = 0; i < TRAINS; ++i)
		{
			float* t = Train[i]; const double k = std::hypot(t[0], t[1]); Phase[i] = std::remainder(Phase[i] + (std::sqrt(G * k) + t[0] * X + t[1] * Y) * d, 2. * Pi);      // le courant porte les vagues
			t[2] = float(std::sqrt((Nb[1 - Sorte[i]] ? M0[Sorte[i]] : M0[0] + M0[1]) * 2. / Nb[Sorte[i]]) * std::sin(Pi * Age[i])); t[3] = float(Phase[i]); r2 += k * k * t[2] * t[2];
		}
		Raide = float(std::sqrt(r2)); Glisse[0] += (X + .02 * Vent[0]) * d; Glisse[1] += (Y - .02 * Vent[1]) * d; Risee[0] += Vent[0] * d; Risee[1] -= Vent[1] * d;      // le vent entraine la peau de l'eau a 2 % de sa vitesse, et emporte ses rafales
	}
};
}
