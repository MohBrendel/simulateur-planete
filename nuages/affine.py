"""Les nuages de la planete, plus fins que ses mailles, sans rien inventer : ce sont ses vents qui les etirent.
Chaque point remonte le vent calcule des dernieres 24 heures et prend l'humidite qui s'y trouvait. Un vent aux grandes mailles suffit a filer
l'air sec et l'air humide en bandes bien plus fines (Sutton 1994 ; Pierrehumbert et Roca 1998 pour l'humidite). Ensuite chaque grande
maille garde exactement sa part de nuages : le detail ne change pas la meteo.

  python3 affine.py terre.bin        un jour de plus depuis la meteo gardee par planete.py, puis rendu/affine.png
  python3 affine.py --test           la part de nuages de chaque grande maille est gardee, un air immobile ne file rien
"""
import ctypes, os, sys
import numpy as np
import planete
from nuage import charge_c, ptr
from planete import ICI, K, P0, RD, SIGMA, unit

HEURES, PAS = 24, 3             # h de vent remontees, et temps entre deux vents retenus
FLOU = .25                      # humidite entre le ciel clair et le ciel couvert, a cette finesse
ETAGE = [(1, 2, 3, 4), (5, 6, 7), (8, 9)]      # couches des nuages bas, moyens, hauts


def vit(p, heures=HEURES):
    """Fait vivre la planete et retient ses vents : [humidite, vent x, y, z] toutes les PAS heures."""
    passe = [p.Q[1:].astype(np.float32)]
    for _ in range(heures // PAS): p.avance(PAS * 3600.); passe.append(p.Q[1:].astype(np.float32))
    return passe


class Carte:
    """Passe des mailles de la planete a une carte de n lignes et 2n colonnes : latitude-longitude, ou carree autour de zone = (centre, demi-largeur en radians). taille : largeur des mailles, si elles sont inegales."""
    def __init__(self, r, n, zone=None, taille=None):
        from scipy.sparse import csr_matrix
        from scipy.spatial import cKDTree
        arbre = cKDTree(r); C = len(r); taille = np.full(C, np.sqrt(4 * np.pi / C)) if taille is None else taille; self.m = m = min(n, round(3 * (2 * zone[1] if zone else np.pi) / taille.min())); self.zone = None
        def noyau(q, k): w, i = arbre.query(q, k=k, workers=-1); w = np.exp(-1.1 * (w / taille[i].mean(1, keepdims=True))**2); w /= w.sum(1, keepdims=True); return csr_matrix((w.ravel().astype(np.float32), i.ravel(), np.arange(0, w.size + 1, k)), (len(q), C))
        def grille(m): la = (.5 - (np.arange(m) + .5) / m) * np.pi; lo = ((np.arange(2 * m) + .5) / m - 1) * np.pi; return np.stack([np.outer(np.cos(la), np.cos(lo)), np.outer(np.cos(la), np.sin(lo)), np.outer(np.sin(la), np.ones(2 * m))], -1).reshape(-1, 3)
        if zone:
            centre = unit(np.asarray(zone[0], float)); est = unit(np.cross([0, 0, 1.], centre)); nord = np.cross(centre, est); self.zone = np.array([*centre, *est, *nord, zone[1]], np.float32)
            def grille(m): y, x = np.meshgrid(1 - (np.arange(m) + .5) / m * 2, (np.arange(2 * m) + .5) / m - 1, indexing="ij"); h = np.hypot(x, y) * zone[1]; return (np.cos(h)[..., None] * centre + np.sinc(h / np.pi)[..., None] * zone[1] * (x[..., None] * est + y[..., None] * nord)).reshape(-1, 3)
        self.M, self.lisse, self.C = noyau(grille(m), 21), noyau(r, 21), C          # 21 voisines : au-dela, le poids est negligeable et les mailles ne se voient pas
        self.n = n; q = grille(n); self.maille = arbre.query(q, workers=-1)[1].astype(np.int32); self.p = q.astype(np.float32); self.poids = (np.ones(len(q)) if zone else np.sqrt(1 - q[:, 2]**2)).astype(np.float32); self.c = charge_c("affine"); self.seuils = np.full((3, C), .8)
        self.somme = self.total(np.ones(len(q), np.float32)); self.vues = self.somme > 0; self.part = np.maximum(self.lisse @ self.vues.astype(float), 1e-9); self.somme = np.maximum(self.somme, 1e-9)

    def lit(self, champ, p=None):
        """champ (une valeur par maille) aux points p, ou sur toute la carte."""
        return self.entre(self.m, self.M @ champ.astype(np.float32), self.p if p is None else p)

    def entre(self, m, g, p): f = np.empty(len(p), np.float32); self.c.lit(m, *ptr(self.zone) if self.zone is not None else [None], ctypes.c_long(len(p)), *ptr(np.ascontiguousarray(g), p, f)); return f

    def total(self, f): x = np.empty(self.C); self.c.somme(ctypes.c_long(len(f)), self.C, *(a.ctypes.data_as(ctypes.c_void_p) for a in (self.maille, np.ascontiguousarray(f, np.float32), self.poids, x))); return x

    def moyenne(self, f):
        """Moyenne autour de chaque maille que la carte couvre."""
        return self.lisse @ (self.total(f) / self.somme) / self.part * self.vues


def origine(c, passe, k, rayon):
    """Ou se trouvait, au debut, l'air de la couche k qui est maintenant au-dessus de chaque point de la carte."""
    # shortcut: l'air reste dans sa couche, a revoir si l'on remonte plus d'un jour
    vents = np.ascontiguousarray(np.stack([c.M @ v[1:, k].T for v in passe]), np.float32); n = c.n // 2; x = c.p.reshape(c.n, 2 * c.n, 3); x = x[::2, ::2] + x[1::2, ::2] + x[::2, 1::2] + x[1::2, 1::2]      # un point sur deux suffit : le vent, lui, est lisse
    x = np.ascontiguousarray(unit(x).reshape(-1, 3), np.float32); c.c.remonte(c.m, *ptr(c.zone) if c.zone is not None else [None], ctypes.c_long(len(x)), len(passe), *ptr(vents), ctypes.c_float(PAS * 3600. / 2 / rayon), *ptr(x)); return np.ascontiguousarray(np.stack([c.entre(n, x[:, d], c.p) for d in range(3)], -1))                                                         # « place » n'a pas besoin de la longueur exacte


def affine(p, passe, n=1080, c=None):
    """Part de nuages bas, moyens, hauts sur une carte de n lignes et 2n colonnes. c : la Carte d'un appel precedent, pour ne pas la refaire."""
    c = c or Carte(p.r, n); s = .5 * (SIGMA[1:] + SIGMA[:-1])[:, None] * p.ps; T = p.Q[0] * (s / P0)**(RD / 1005); es = 610.94 * np.exp(17.625 * (T - 273.15) / (T - 30.11)); qs = .622 * es / np.maximum(s - .378 * es, .1 * s); sortie = []
    for i, couches in enumerate(ETAGE):
        haut = 0.
        for k in couches:
            h = np.minimum(c.lit(passe[0][0, k], origine(c, passe, k, p.rayon)) / c.lit(qs[k]), 1); haut = haut + np.exp((h - c.lit(c.moyenne(h)) + c.lit(passe[-1][0, k] / qs[k])) / .03)      # le detail vient du passe, la moyenne du present. L'air qui monte sur un relief perd l'eau en trop
        haut = .03 * np.log(haut); but = c.lisse @ (p.etages[i] * c.vues) / c.part * c.vues; seuil = c.seuils[i]         # la couche la plus humide de l'etage l'emporte, sans cassure
        for _ in range(40):                                              # chaque maille retrouve sa part. D'une image a la suivante, les seuils changent peu
            f = np.clip((haut - c.lit(seuil)) / FLOU + .5, 0, 1); trop = c.moyenne(f) - but
            if abs(trop).mean() < .001: break
            seuil += .5 * FLOU * trop / np.maximum(c.moyenne((f > 0) & (f < 1)), .15)
        sortie.append(f)
    return np.array(sortie, np.float32).reshape(3, n, 2 * n), c


def tests():
    p = planete.Planete(16); c = Carte(p.r, 180); w = 1.5 / (HEURES * 3600); v = np.zeros((4, K, p.C), np.float32); v[1:] = (w * p.rayon * np.cross([0, 0, 1.], p.r)).T[:, None]      # une planete qui tourne d'un bloc de 1,5 radian
    x = origine(c, [v] * (HEURES // PAS + 1), 5, p.rayon); a = -1.5; juste = np.stack([np.cos(a) * c.p[:, 0] - np.sin(a) * c.p[:, 1], np.sin(a) * c.p[:, 0] + np.cos(a) * c.p[:, 1], c.p[:, 2]], -1); e = np.linalg.norm(x - juste, axis=1).max(); print(f"Apres 1,5 radian de vent, l'air est retrouve a {e:.3f} pres (une maille : {p.pas_h:.3f})"); assert e < .5 * p.pas_h
    passe = vit(p, 24); f, c = affine(p, passe, 180)
    for i in range(3): m, b = c.moyenne(f[i].ravel()), c.lisse @ p.etages[i]; print(f"Etage {i} : nuages {np.average(m, weights=p.aire):.3f}, la meteo donnait {np.average(b, weights=p.aire):.3f}"); assert abs(m - b).mean() < .02
    assert np.isfinite(f).all(); print("Tout est bon.")


if __name__ == "__main__":
    if "--test" in sys.argv: sys.exit(tests())
    if len(sys.argv) < 2: sys.exit(__doc__)
    from PIL import Image
    p = planete.Planete(rayon=6371e3, rotation=24., terrain=planete.Releve(sys.argv[1])); garde = os.path.join(ICI, "terre.npz")
    if not p.reprend(garde): sys.exit("Lance d'abord : python3 planete.py 15 " + sys.argv[1])
    f, c = affine(p, vit(p)); p.garde(garde); n = f.shape[1]; h = p.terrain.altitude(c.p); sol = np.where((h > 0)[:, None], [.60, .49, .33], [.03, .11, .24]); froid = c.lit(p.Ts) < np.where(h > 0, 268, 270.5); sol[froid] = [.84, .89, .94]
    voile = 1 - (1 - .95 * f[0]) * (1 - .8 * f[1]) * (1 - .45 * f[2]); voile = voile.reshape(-1, 1); os.makedirs(os.path.join(ICI, "rendu"), exist_ok=True)
    Image.fromarray(((sol * (1 - voile) + voile) * 255).astype(np.uint8).reshape(n, 2 * n, 3)).save(os.path.join(ICI, "rendu", "affine.png")); print("rendu/affine.png")
