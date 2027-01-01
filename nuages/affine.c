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

// Une image de l x h points (rouge, vert, bleu, alpha) en blocs BC7, 1 octet par point, le format que la carte graphique lit sans le deplier. Mode 6 seul : deux couleurs par carre de 4 x 4 et seize teintes entre elles, ce qui suffit a des nuages
static const int POIDS[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};
static inline void pose(unsigned long long *b, int *ou, unsigned v, int n) { int k = *ou >> 6, d = *ou & 63; b[k] |= (unsigned long long)v << d; if (d + n > 64) b[k + 1] |= (unsigned long long)v >> (64 - d); *ou += n; }

// Des pierres (sols.py), une au plus par case : la plus haute l'emporte. t : place en x et y, taille, sens, allongement, puis tirage (posee si moins de 1)
void pierres(int n, int c, float pas, float mm, float rond, const float *t, float *haut, float *qui) {
  int cc = c * c; float cote = (float)n / c;
  for (int k = 0; k < cc; k++) if (t[5 * cc + k] < 1) {
    float r = .5f * mm * (.55f + .6f * t[2 * cc + k]), a = 6.2832f * t[3 * cc + k], e = .65f + .35f * t[4 * cc + k], x = (k % c + t[k]) * cote, y = (k / c + t[cc + k]) * cote, ca = cosf(a) / (r / pas), sa = sinf(a) / (r / pas); int m = (int)(r / pas * 1.2f) + 1;
    for (int j = (int)y - m; j <= (int)y + m; j++) for (int i = (int)x - m; i <= (int)x + m; i++) {
      float u = i + .5f - x, v = j + .5f - y, d = 1 - powf(fabsf(u * ca + v * sa), 2.2f) - powf(fabsf((v * ca - u * sa) / e), 2.2f); if (d <= 0) continue;
      long o = (long)((j + n) % n) * n + (i + n) % n; float z = r * e * .9f * powf(d, rond); if (z > haut[o]) { haut[o] = z; qui[o] = fmodf(t[5 * cc + k] * 977, 1); }
    }
  }
}

// Deux valeurs par point, chacune en blocs BC4 : huit paliers entre la plus petite et la plus grande
void bc5(int l, int h, const unsigned char *image, unsigned char *sortie) {
#pragma omp parallel for schedule(static)
  for (int by = 0; by < h; by += 4) for (int bx = 0; bx < l; bx += 4) for (int c = 0; c < 2; c++) {
    int p[16], bas = 255, haut = 0; for (int i = 0; i < 16; i++) { p[i] = image[2 * ((by + i / 4) * (long)l + bx + i % 4) + c]; if (p[i] < bas) bas = p[i]; if (p[i] > haut) haut = p[i]; }
    unsigned char *o = sortie + ((by / 4) * (long)(l / 4) + bx / 4) * 16 + 8 * c; unsigned long long q = 0; int d = haut - bas; o[0] = haut; o[1] = bas;
    if (d) for (int i = 0; i < 16; i++) { int k = ((haut - p[i]) * 14 + d) / (2 * d); q |= (unsigned long long)(k == 0 ? 0 : k == 7 ? 1 : k + 1) << (3 * i); }
    for (int i = 0; i < 6; i++) o[2 + i] = q >> (8 * i);
  }
}

void bc7(int l, int h, const unsigned char *image, unsigned char *sortie) {
#pragma omp parallel for schedule(static)
  for (int by = 0; by < h; by += 4) for (int bx = 0; bx < l; bx += 4) {
    float p[16][4], m[4] = {0}, c[4][4] = {{0}}, d[4], t[16], bouts[2][4];
    for (int i = 0; i < 16; i++) { const unsigned char *o = image + 4 * ((by + i / 4) * (long)l + bx + i % 4); for (int k = 0; k < 4; k++) m[k] += (p[i][k] = o[k]) / 16; }
    for (int i = 0; i < 16; i++) for (int k = 0; k < 4; k++) for (int q = 0; q < 4; q++) c[k][q] += (p[i][k] - m[k]) * (p[i][q] - m[q]);
    // la direction ou les 16 couleurs s'etalent le plus
    int g = 0; for (int k = 1; k < 4; k++) if (c[k][k] > c[g][g]) g = k;
    for (int k = 0; k < 4; k++) d[k] = c[g][k];
    for (int tour = 0; tour < 8; tour++) { float e[4], n = 1e-9f; for (int k = 0; k < 4; k++) { e[k] = 0; for (int q = 0; q < 4; q++) e[k] += c[k][q] * d[q]; n += e[k] * e[k]; } n = 1 / sqrtf(n); for (int k = 0; k < 4; k++) d[k] = e[k] * n; }
    float bas = 0, haut = 0; for (int i = 0; i < 16; i++) { t[i] = 0; for (int k = 0; k < 4; k++) t[i] += (p[i][k] - m[k]) * d[k]; bas = fminf(bas, t[i]); haut = fmaxf(haut, t[i]); }
    for (int k = 0; k < 4; k++) bouts[0][k] = m[k] + bas * d[k], bouts[1][k] = m[k] + haut * d[k];
    // les bouts s'ecrivent sur 7 bits et un huitieme commun aux quatre canaux
    int e[2][4], b8[2]; for (int s = 0; s < 2; s++) { float mieux = 1e30f; for (int b = 0; b < 2; b++) { float perte = 0; int f[4]; for (int k = 0; k < 4; k++) { int v = (int)lrintf((bouts[s][k] - b) / 2); f[k] = v < 0 ? 0 : v > 127 ? 127 : v; float x = f[k] * 2 + b - bouts[s][k]; perte += x * x; } if (perte < mieux) { mieux = perte; b8[s] = b; memcpy(e[s], f, sizeof f); } } }
    float u[4], n = 1e-9f; for (int k = 0; k < 4; k++) { u[k] = (e[1][k] - e[0][k]) * 2 + b8[1] - b8[0]; n += u[k] * u[k]; }
    int q[16]; for (int i = 0; i < 16; i++) { float x = 0; for (int k = 0; k < 4; k++) x += (p[i][k] - e[0][k] * 2 - b8[0]) * u[k]; x *= 64 / n; int v = (int)lrintf(x * 15 / 64); v = v < 0 ? 0 : v > 15 ? 15 : v; if (v && fabsf(POIDS[v - 1] - x) < fabsf(POIDS[v] - x)) v--; if (v < 15 && fabsf(POIDS[v + 1] - x) < fabsf(POIDS[v] - x)) v++; q[i] = v; }
    int tourne = q[0] > 7; if (tourne) for (int i = 0; i < 16; i++) q[i] = 15 - q[i];      // le premier point n'a que 3 bits : on echange les bouts
    unsigned long long b[2] = {0}; int ou = 0; pose(b, &ou, 64, 7); for (int k = 0; k < 4; k++) for (int s = 0; s < 2; s++) pose(b, &ou, e[s ^ tourne][k], 7); for (int s = 0; s < 2; s++) pose(b, &ou, b8[s ^ tourne], 1);
    for (int i = 0; i < 16; i++) pose(b, &ou, q[i], i ? 4 : 3);
    memcpy(sortie + ((by / 4) * (long)(l / 4) + bx / 4) * 16, b, 16);
  }
}

// Une paroi cassee qui se repete (sols.py) : les faces de Facette, Sol.h. u, v : place de chaque point, en cases ; n, m : cases par cote ; q : huit nombres au hasard par case. Ajoute la hauteur a h et le ton a ton.
void cassure(int N, int n, int m, float fort, const float *u, const float *v, const float *q, float *h, float *ton) {
#pragma omp parallel for schedule(static)
  for (long k = 0; k < (long)N * N; k++) {
    int i = (int)floorf(u[k]), j = (int)floorf(v[k]); float m1 = -9, m2 = -9, face = 0;
    for (int b = -2; b < 3; b++) for (int a = -2; a < 3; a++) {
      const float *p = q + 8 * ((long)((j + b + 2 * m) % m) * n + (i + a + 2 * n) % n); float x = u[k] - i - a - .15f - .7f * p[0], y = v[k] - j - b - .15f - .7f * p[1], t = 1.1f * (p[2] - .5f), X = x + y * t, Y = y - x * t;
      float z = .55f * p[3] + .5f * ((p[4] - .5f) * X + (p[5] - .5f) * Y) - fmaxf(fabsf(X) * (.8f + .9f * p[6]), fabsf(Y) * (.75f + .8f * p[7])); if (z > m1) m2 = m1, m1 = z, face = p[3]; else m2 = fmaxf(m2, z);
    }
    float c = fmaxf(0, 1 - (m1 - m2) / .05f); h[k] += fort / n * (m1 - .09f - .06f * c); ton[k] += fort * (.30f * m1 - .20f * c + .22f * (face - .5f));
  }
}
