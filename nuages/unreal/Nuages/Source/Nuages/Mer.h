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

struct Mer
{
	static constexpr int CAPS = 24, TRAINS = 12; static constexpr double G = 9.81, VIE = 120.;      // VIE : secondes que dure un train de vagues, le temps qu'un groupe passe
	Courants Eaux; float E[CAPS] = {}, T[CAPS] = {};      // ce qui arrive de chaque cap : energie (m2 par radian) et periode (s)
	float M0 = 0.f, Courant[2] = {}, Vent[2] = {};        // variance de la hauteur (m2) ; courant et vent a 10 m, vers l'est et le nord (m/s)
	float Train[TRAINS][4] = {}; double Age[TRAINS] = {}, Phase[TRAINS] = {}, Glisse[2] = {};      // pour Houle.ush : onde vers l'est et le sud (rad/m), ecart-type (m), phase ; Glisse : le chemin de ce qui flotte (m, est et sud)
	D3 Ou, Ancre; int Tour = 0; uint32_t Graine = 1;

	double Hauteur() const { return 4. * std::sqrt(M0); }      // significative : la moyenne du tiers le plus haut
	double Periode() const { double e = 1e-9, p = 0.; for (int c = 0; c < CAPS; ++c) { e += E[c]; p += E[c] * T[c]; } return p / e; }

	/** Ce qui arrive du cap c, en remontant la mer jusqu'a la terre, et le temps : une vague d'energie E voyage a 8 m/s, le vent qu'elle a croise il y a deux jours etait celui d'alors.
	    La croissance suit JONSWAP (Hasselmann 1973) jusqu'a la mer formee de Pierson et Moskowitz (1964) ; l'etalement, le carre du cosinus. Vent(lieu, heures) : est et nord, m/s a 10 m. */
	template<class F> void Remonte(const Carte& C, D3 n, int c, F Souffle)
	{
		// shortcut: toutes les vagues voyagent a 8 m/s (celles de 10 s), et rien ne contourne les iles ; un vrai modele spectral si la houle arrive trop tard
		const FAxes A(n); const double a = 2. * Pi * (c + .5) / CAPS; const D3 t = A.Est * std::cos(a) + A.Sud * std::sin(a); auto Loin = [](int j) { return 6000. * (std::pow(1.25, j) - 1.); };
		int de = 0, a_ = 0; for (int j = 1; j <= 30; ++j) { const double d = Loin(j) / R; const Lieu l = C.Lis(n * std::cos(d) + t * std::sin(d)); if (l.h < 0.f || l.bord > .3f) { if (!de) de = j; a_ = j; } else if (de || Loin(j) > 12000.) break; }      // la plage ou l'on est ne compte pas
		double e = 0., p = 0.; if (de) for (int j = a_; j >= de; --j)
		{
			const double ds = Loin(j) - Loin(j - 1), s = .5 * (Loin(j) + Loin(j - 1)), d = s / R; const D3 P = n * std::cos(d) + t * std::sin(d), v = n * std::sin(d) - t * std::cos(d); float W[2]; Souffle(P, s / 8. / 3600., W);
			const FAxes B(P); const double U = std::max(std::hypot(W[0], W[1]), .1f), co = (Dot(v, B.Est) * W[0] - Dot(v, B.Sud) * W[1]) / U, D = 2. / Pi * co * co, u = U * U / G; e *= std::exp(-ds / 5e6);      // la houle s'use en 5000 km (Ardhuin 2009 : de 2000 a plus de 20000)
			if (co <= .05 || e >= .00369 * u * u * D) continue; e = std::min(.00369 * u * u * D, e + 1.6e-7 * u * ds * D); p = std::max(p, .286 * std::cbrt(e / (D * 1.6e-7 * u * u)) * U / G);
		}
		E[c] = float(e); T[c] = float(p);
	}

	double Hasard() { Graine = Graine * 1664525u + 1013904223u; return (Graine >> 8) / 16777216.; }

	/** Un train nait : son cap et sa periode sont tires dans ce qui arrive, chacun porte la meme energie. */
	void Nait(int i)
	{
		double S = 0.; for (float e : E) S += e; double u = (i * 5 % TRAINS + Hasard()) / TRAINS * S; int c = 0; while (c < CAPS - 1 && u > E[c]) u -= E[c++];
		const double a = 2. * Pi * (c + Hasard()) / CAPS, r = std::min(std::max((i * 7 % TRAINS + Hasard()) / TRAINS, .05), .95), w = 2. * Pi / std::max(T[c], .5f) * std::pow(-1.25 / std::log(r), .25), k = std::min(w * w / G, 2.);      // la part de l'energie sous une frequence, chez Pierson et Moskowitz
		Train[i][0] = float(-std::cos(a) * k); Train[i][1] = float(-std::sin(a) * k); Phase[i] = 2. * Pi * Hasard();
	}

	/** n : ou l'on est ; ancre : l'origine du monde ; d : secondes. */
	template<class F> void Avance(const Carte& C, D3 n, D3 ancre, double d, F Souffle)
	{
		const bool Neuf = Long(n - Ou) * R > 50000.; if (Neuf) { Ou = n; Ancre = ancre; }
		for (int i = Neuf ? CAPS : 1; i--; Tour = (Tour + 1) % CAPS) Remonte(C, n, Tour, Souffle);
		if (!Neuf) Ou = n; double S = 0.; for (float e : E) S += e * 2. * Pi / CAPS; M0 += float((S - M0) * (Neuf ? 1. : 1. - std::exp(-d / 10.)));
		Eaux.Lis(n, Courant); Souffle(n, 0., Vent); const double X = Courant[0], Y = -Courant[1]; if (Long(ancre - Ancre) > 0.) { const FAxes A(Ancre); const D3 Q = (ancre - Ancre) * R; const double x = Dot(Q, A.Est), y = Dot(Q, A.Sud); Ancre = ancre; for (int i = 0; i < TRAINS; ++i) Phase[i] -= Train[i][0] * x + Train[i][1] * y; Glisse[0] -= x; Glisse[1] -= y; }      // l'origine change, pas les vagues
		for (int i = 0; i < TRAINS; ++i)
		{
			Age[i] = Neuf ? (i + .5) / TRAINS : Age[i] + d / VIE; if (Neuf || Age[i] >= 1.) { Age[i] -= Age[i] >= 1.; Nait(i); }
			float* t = Train[i]; Phase[i] = std::remainder(Phase[i] + (std::sqrt(G * std::hypot(t[0], t[1])) + t[0] * X + t[1] * Y) * d, 2. * Pi); t[2] = float(std::sqrt(M0 * 2. / TRAINS) * std::sin(Pi * Age[i])); t[3] = float(Phase[i]);      // le courant porte les vagues
		}
		Glisse[0] += (X + .02 * Vent[0]) * d; Glisse[1] += (Y - .02 * Vent[1]) * d;      // le vent entraine la peau de l'eau a 2 % de sa vitesse
	}
};
}
