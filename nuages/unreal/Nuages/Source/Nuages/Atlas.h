// Les cartes du menu « Generer ma planete », ecrites par genere.py, et leur dessin : a plat ou sur le globe. Rien d'Unreal ici, pour pouvoir les dessiner sans lui.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace NuagesAtlas
{
	constexpr double Pi = 3.14159265358979;

	/** 256 octets de texte (largeur, hauteur, largeur et hauteur de la legende, bas, haut, unite ou noms), l'image, puis la legende. Un point : bleu, vert, rouge, et la valeur de 0 a 255. */
	struct FCarte
	{
		int L = 0, H = 0, Ll = 0, Lh = 0; float Bas = 0.f, Haut = 1.f; std::string Unite; std::vector<uint8_t> Points, Legende;

		bool Charge(const uint8_t* O, size_t Taille)
		{
			FCarte C; if (Taille < 256) return false;
			const std::string T(reinterpret_cast<const char*>(O), 255); size_t A = 0; std::string M[7];
			for (int I = 0; I < 7; ++I) { const size_t B = I < 6 ? T.find('|', A) : T.find_last_not_of(std::string(" \0", 2)) + 1; if (B == std::string::npos || B < A) return false; M[I] = T.substr(A, B - A); A = B + 1; }
			C.L = std::atoi(M[0].c_str()); C.H = std::atoi(M[1].c_str()); C.Ll = std::atoi(M[2].c_str()); C.Lh = std::atoi(M[3].c_str()); C.Bas = float(std::atof(M[4].c_str())); C.Haut = float(std::atof(M[5].c_str())); C.Unite = M[6];
			if (C.L < 2 || C.H < 2 || C.L > 16384 || C.H > 8192 || C.Ll < 1 || C.Lh < 1 || C.Ll > 4096 || C.Lh > 256) return false;
			const size_t N = size_t(C.L) * C.H * 4, K = size_t(C.Ll) * C.Lh * 4; if (Taille != 256 + N + K) return false;
			C.Points.assign(O + 256, O + 256 + N); C.Legende.assign(O + 256 + N, O + Taille); *this = std::move(C); return true;
		}

		/** Ce que vaut la carte en un point, pour l'afficher sous la souris. */
		std::string Lit(double Lat, double Lon) const
		{
			if (Points.empty()) return {};
			const int X = std::min(int((Lon / (2. * Pi) + .5) * L), L - 1), Y = std::clamp(int((.5 - Lat / Pi) * H), 0, H - 1), V = Points[(size_t(Y) * L + std::max(X, 0)) * 4 + 3];
			if (Unite.find(';') != std::string::npos) { size_t A = 0; for (int I = 0; I < V; ++I) { A = Unite.find(';', A); if (A == std::string::npos) return {}; ++A; } return Unite.substr(A, Unite.find(';', A) - A); }
			const float P = (Haut - Bas) / 255.f; char T[32]; std::snprintf(T, sizeof T, P < .1f ? "%.1f " : "%.0f ", double(Bas + P * float(V))); return T + Unite;
		}
	};

	/** Ou l'on regarde : le point au milieu (radians), et le grossissement, 1 pour voir toute la planete. */
	struct FVue
	{
		bool bGlobe = true; double Lat = .3, Lon = 0., Zoom = 1.; int L = 0, H = 0;

		double Rayon() const { return .48 * std::max(std::min(L, H - 150), 16) * Zoom; }                  // du globe, en points ; 75 en haut pour les boutons, 75 en bas pour la legende
		double Carte() const { return std::min(double(L), 2. * H) * .96 * Zoom; }                        // largeur de la carte a plat

		/** Le lieu sous un point de l'ecran. Bord : de 0, hors de la planete, a 1. */
		bool Lieu(double X, double Y, double& La, double& Lo, double& Bord) const
		{
			X -= .5 * L; Y = .5 * H - Y;
			if (!bGlobe)
			{
				const double C = Carte(); La = Lat + Y / C * 2. * Pi; Lo = Lon + X / C * 2. * Pi; Bord = std::abs(La) < .5 * Pi && std::abs(X) <= .5 * C ? 1. : 0.;
				Lo -= 2. * Pi * std::floor(Lo / (2. * Pi) + .5); return Bord > 0.;
			}
			const double R = Rayon(), D = std::sqrt(X * X + Y * Y); Bord = std::clamp(R - D + .5, 0., 1.); if (Bord <= 0.) return false;
			const double K = std::min(1., (R - .01) / std::max(D, 1e-9)); X *= K / R; Y *= K / R; const double Z = std::sqrt(std::max(1. - X * X - Y * Y, 0.)), S = std::sin(Lat), C = std::cos(Lat);
			La = std::asin(std::clamp(Y * C + Z * S, -1., 1.)); Lo = Lon + std::atan2(X, Z * C - Y * S); Lo -= 2. * Pi * std::floor(Lo / (2. * Pi) + .5); return true;
		}

		/** L'inverse : ou ce lieu tombe a l'ecran. Faux s'il est derriere. */
		bool Ecran(double La, double Lo, double& X, double& Y) const
		{
			const double D = std::remainder(Lo - Lon, 2. * Pi); if (!bGlobe) { const double C = Carte() / (2. * Pi); X = .5 * L + D * C; Y = .5 * H - (La - Lat) * C; return true; }
			const double R = Rayon(); X = .5 * L + R * std::cos(La) * std::sin(D); Y = .5 * H - R * (std::sin(La) * std::cos(Lat) - std::cos(La) * std::cos(D) * std::sin(Lat)); return std::sin(La) * std::sin(Lat) + std::cos(La) * std::cos(D) * std::cos(Lat) > 0.;
		}

		/** La souris tire la planete : le lieu saisi reste sous elle, pres du milieu. */
		void Tire(double Dx, double Dy) { const double P = bGlobe ? 1. / Rayon() : 2. * Pi / Carte(); Lon -= Dx * P / (bGlobe ? std::max(std::cos(Lat), .2) : 1.); Lon -= 2. * Pi * std::floor(Lon / (2. * Pi) + .5); Lat = std::clamp(Lat + Dy * P, -1.55, 1.55); Cadre(); }
		void Grossit(double Fois) { Zoom = std::clamp(Zoom * Fois, 1., 12.); Cadre(); }
		void Cadre() { if (!bGlobe) { const double Reste = std::max(.5 * Pi - Pi * H / Carte(), 0.); Lat = std::clamp(Lat, -Reste, Reste); } }      // a plat, pas de vide au-dessus des poles
	};

	/** Une ligne de l'image, en bleu, vert, rouge, opacite. */
	inline void Ligne(const FCarte& C, const FVue& V, int Y, uint8_t* O)
	{
		static const double Fond[3] = { 10., 9., 9. }, Air[3] = { 235., 170., 105. };
		const double R = V.Rayon(); const int Haut = V.H - C.Lh - 16, Gauche = (V.L - C.Ll) / 2;
		for (int X = 0; X < V.L; ++X, O += 4)
		{
			double La, Lo, Bord, T[3] = { Fond[0], Fond[1], Fond[2] }; const double Dx = X + .5 - .5 * V.L, Dy = Y + .5 - .5 * V.H;
			if (V.bGlobe && !C.Points.empty()) { const double H = (std::sqrt(Dx * Dx + Dy * Dy) - R) / (.02 * R); if (H > -2. && H < 6.) for (int K = 0; K < 3; ++K) T[K] += Air[K] * .32 * std::exp(-std::max(H, 0.) * 1.3); }      // un filet d'air, pour detacher le globe du noir
			if (!C.Points.empty() && V.Lieu(X + .5, Y + .5, La, Lo, Bord))
			{
				const double U = (Lo / (2. * Pi) + .5) * C.L - .5, W = std::clamp((.5 - La / Pi) * C.H - .5, 0., C.H - 1.001); const int I = int(std::floor(U)), J = int(W), A = (I + C.L) % C.L, B = (A + 1) % C.L; const double Fu = U - I, Fw = W - J;
				const uint8_t *P = &C.Points[size_t(J) * C.L * 4], *Q = P + size_t(C.L) * 4; const double D2 = (Dx * Dx + Dy * Dy) / (R * R), Lueur = V.bGlobe ? .42 + .58 * std::sqrt(std::sqrt(std::max(1. - D2, 0.))) : 1.;
				for (int K = 0; K < 3; ++K) T[K] += (((P[A * 4 + K] * (1. - Fu) + P[B * 4 + K] * Fu) * (1. - Fw) + (Q[A * 4 + K] * (1. - Fu) + Q[B * 4 + K] * Fu) * Fw) * Lueur - T[K]) * Bord;
			}
			if (Y >= Haut && Y < Haut + C.Lh && X >= Gauche && X < Gauche + C.Ll) { const uint8_t* P = &C.Legende[(size_t(Y - Haut) * C.Ll + X - Gauche) * 4]; for (int K = 0; K < 3; ++K) T[K] = P[K]; }
			for (int K = 0; K < 3; ++K) O[K] = uint8_t(std::clamp(T[K] + .5, 0., 255.));
			O[3] = 255;
		}
	}
}
