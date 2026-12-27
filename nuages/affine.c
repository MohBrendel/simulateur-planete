// Les boucles de affine.py : lire une carte de m lignes et 2m colonnes entre ses points, et remonter le vent.
// zone : nul pour une carte latitude-longitude. Sinon le centre, l'est, le nord et la demi-largeur (radians) d'une carte carree posee sur la planete, distances justes depuis le centre.
#include <math.h>
#include <omp.h>
#include <string.h>
typedef struct { int a, b; float x, y; } Lieu;      // deux colonnes voisines, et la place entre les points

static inline Lieu place(int m, const float *z, const float *p) {
  if (z) {
    float c = z[0] * p[0] + z[1] * p[1] + z[2] * p[2], e = z[3] * p[0] + z[4] * p[1] + z[5] * p[2], n = z[6] * p[0] + z[7] * p[1] + z[8] * p[2], h = sqrtf(e * e + n * n) + 1e-9f, k = atan2f(h, c) / h / z[9];
    float x = fminf(fmaxf((e * k + 1) * m - .5f, 0), 2 * m - 1.001f), y = fminf(fmaxf((1 - n * k) * .5f * m - .5f, 0), m - 1.001f); int i = (int)x, j = (int)y; return (Lieu){j * 2 * m + i, j * 2 * m + i + 1, x - i, y - j};
  }
  float y = fminf(fmaxf((.5f - asinf(fminf(fmaxf(p[2], -1), 1)) / (float)M_PI) * m - .5f, 0), m - 1.001f), x = (atan2f(p[1], p[0]) / (float)M_PI + 1) * m - .5f;
  int j = (int)y, i = (int)floorf(x), s = 2 * m; return (Lieu){j * s + (i + s) % s, j * s + (i + 1 + s) % s, x - i, y - j};
}
static inline float entre(int m, const float *g, Lieu l) { const float *h = g + 2 * m; return (g[l.a] * (1 - l.x) + g[l.b] * l.x) * (1 - l.y) + (h[l.a] * (1 - l.x) + h[l.b] * l.x) * l.y; }

void lit(int m, const float *zone, long n, const float *g, const float *p, float *sortie) {
#pragma omp parallel for schedule(static)
  for (long i = 0; i < n; i++) sortie[i] = entre(m, g, place(m, zone, p + 3 * i));
}

// Somme des f x poids de chaque maille
void somme(long n, int C, const int *maille, const float *f, const float *poids, double *sortie) {
  memset(sortie, 0, C * sizeof(double));
#pragma omp parallel for schedule(static) reduction(+ : sortie[:C])
  for (long i = 0; i < n; i++) sortie[maille[i]] += (double)f[i] * poids[i];
}

// vents : fois cartes de 3 composantes cote a cote, du passe au present. x : points de depart, remplaces par l'endroit d'ou vient l'air. dt : rayons parcourus par m/s en un demi-pas
void remonte(int m, const float *zone, long n, int fois, const float *vents, float dt, float *x) {
  long S = 6L * m * m;
#pragma omp parallel for schedule(static)
  for (long i = 0; i < n; i++) { float *p = x + 3 * i;
    for (int a = fois - 1; a > 0; a--) for (int demi = 0; demi < 2; demi++) {
      float t = .25f + .5f * demi, q[3] = {p[0], p[1], p[2]};
      for (int tour = 0; tour < 2; tour++) {      // d'abord un demi-trajet, puis le trajet entier avec le vent du milieu
        Lieu l = place(m, zone, q); float r = 0, pas = tour ? dt : .5f * dt;
        const float *v = vents + a * S, *h = v + 6 * m; float A = (1 - l.x) * (1 - l.y), B = l.x * (1 - l.y), C = (1 - l.x) * l.y, D = l.x * l.y;
        for (int d = 0; d < 3; d++) {
          int g = 3 * l.a + d, e = 3 * l.b + d; float present = v[g] * A + v[e] * B + h[g] * C + h[e] * D, passe = v[g - S] * A + v[e - S] * B + h[g - S] * C + h[e - S] * D;
          q[d] = p[d] - pas * ((1 - t) * present + t * passe); r += q[d] * q[d];
        }
        r = 1 / sqrtf(r); for (int d = 0; d < 3; d++) q[d] *= r;
      }
      p[0] = q[0]; p[1] = q[1]; p[2] = q[2];
    } }
}
