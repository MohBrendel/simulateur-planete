#!/usr/bin/env python3
"""La meteo de la visite. Elle part des deux jours calcules avec la carte de la planete, puis avance pendant que l'on joue, trois heures a la fois, avec toujours quelques heures d'avance.

  python3 nuages/unreal/vie.py --test     une petite planete : les fichiers que le jeu lit, et la reprise
Le jeu la lance (Visite.cpp, par genere.py --vit) et lui dit l'heure qu'il est dans besoin.txt."""
import glob, math, os, sys, time
ICI = os.path.dirname(os.path.abspath(__file__)); RACINE = os.path.dirname(os.path.dirname(ICI)); [sys.path.insert(0, d) for d in (RACINE + "/nuages", ICI) if d not in sys.path]
JOURS = 2                        # en mailles de 290 km, avant le jour qui donne leur finesse aux vents. Au bout de trois jours, le vent au sol fait les deux tiers de ce qu'il fait au bout de vingt ; il se leve en jouant
PAS, FILM, PASSE = 3, 5, 16      # heures entre deux images ; images des nuages lointains, et de l'air, que le jeu garde. Les memes dans visite.py et Visite.cpp
CHAMPS = "ps Q Ts sol fond etages eaux".split()


def garde(chemin, **d):
    import numpy as np
    with open(f"{chemin}.{os.getpid()}.tmp", "wb") as f: np.savez(f, **d)
    os.replace(f"{chemin}.{os.getpid()}.tmp", chemin)


def marque(terrain): return terrain.nom.rsplit(".bin ", 1)[-1]      # la somme du relief et les reglages, sans le dossier : la planete change de place quand on la garde


def etat(p): import numpy as np; return dict({k: getattr(p, k).astype(np.float32) for k in CHAMPS}, t=p.t, vent=p.courants.vent, poids=p.courants.poids)


def remet(p, d): [getattr(p, k).__setitem__(..., d[k]) for k in CHAMPS]; p.t = float(d["t"]); p.courants.vent[:] = d["vent"]; p.courants.poids = float(d["poids"])


def reduit(a, n):
    """L'image et ses versions deux fois plus petites, n en tout."""
    import numpy as np
    for _ in range(n): yield a; a = a.reshape(a.shape[0] // 2, 2, a.shape[1] // 2, 2, 4).mean((1, 3))


class Vie:
    def __init__(self, ou, fin=96, large=2048, dit=lambda part, texte: None, gros=32, terre=RACINE + "/out/terre.bin"):
        """ou : les donnees du jeu. Reprend la meteo la ou elle s'est arretee, ou la commence : un jour, le temps que les vents prennent leur finesse."""
        import affine, globe, numpy as np, planete
        from nuage import charge_c
        self.ou, self.large, self.np, self.affine, self.planete = ou, large, np, affine, planete; assert affine.PAS == PAS; self.c = charge_c("affine"); terrain = planete.Releve(terre); monde = lambda n: planete.Planete(n, 6371e3, 24., terrain)
        self.chemin = ou + "/vie.npz"; d = np.load(self.chemin) if os.path.exists(self.chemin) else {}; self.nom = f"{marque(terrain)} {fin} {large}"; neuve = not d or str(d["nom"]) != self.nom
        dit(0, "La météo : la planète en mailles de 96 km"); self.p = p = monde(fin); self.carte, self.fine, self.air = affine.Carte(p.r, 256), affine.Carte(p.r, large), affine.Carte(p.r, 90); self.garde = affine.HEURES // PAS + 1
        if not neuve: remet(p, d); self.t0, self.i, self.fine.seuils = float(d["t0"]), int(d["i"]), d["seuils"]; self.passe, self.colonnes, self.nues, self.vents = (list(d[k]) for k in ("passe", "colonnes", "nues", "vents")); [self.publie() for _ in [0] if not os.path.exists(ou + "/colonnes.bin")]; return
        g = monde(gros); avant = os.path.dirname(terre) + "/meteo.npz"
        if os.path.exists(avant) and str(np.load(avant)["nom"]) == marque(terrain): remet(g, np.load(avant))
        else:      # planete generee avant que la carte garde sa meteo
            for j in range(JOURS): g.avance(86400.); dit(.5 * (j + 1) / JOURS, f"La météo de toute la planète : jour {j + 1} sur {JOURS}")
        globe.resserre(g, p); p.courants.duree = 0.; self.t0, self.i, self.passe, self.colonnes, self.nues, self.vents = p.t + 86400., 1 - self.garde, [p.Q[1:].astype(np.float32)], [self.colonne()], [], []
        while self.i < 0: self.avance(False); dit(.5 + .4 * (1 + self.i / self.garde), "La météo prend ses détails")
        self.nues, self.vents = [self.nue()], [self.vent()]
        for k in range(1, FILM): self.avance(); dit(.9 + .025 * k, "Les premiers nuages")
        self.publie(); self.sauve()

    def sauve(self): np = self.np; garde(self.chemin, **etat(self.p), nom=self.nom, t0=self.t0, i=self.i, seuils=self.fine.seuils, **{k: np.array(getattr(self, k)) for k in ("passe", "colonnes", "nues", "vents")})

    def avance(self, nuages=True):
        """Trois heures de plus."""
        np = self.np; self.p.avance(PAS * 3600.); self.i += 1; assert np.isfinite(self.p.ps).all() and abs(self.p.ps).max() < 2e5, "la meteo s'est emballee"; self.passe = [*self.passe, self.p.Q[1:].astype(np.float32)][-self.garde:]; self.colonnes = [*self.colonnes, self.colonne()][-PASSE:]
        if nuages: self.nues, self.vents = [*self.nues, self.nue()][-FILM:], [*self.vents, self.vent()][-FILM:]

    def nue(self):
        """Les nuages vus de haut, etires par le vent, et leurs versions reduites, en blocs BC7."""
        np = self.np; f = self.affine.affine(self.p, self.passe, self.large, self.fine)[0]; a = np.dstack([*f, np.ones_like(f[0])]).astype(np.float32) * 255; r = []
        for x in reduit(a, int(math.log2(self.large)) - 1): x = np.ascontiguousarray((np.clip(x, 0, 255) + .5).astype(np.uint8)); y = np.empty(x.shape[0] * x.shape[1], np.uint8); self.c.bc7(x.shape[1], x.shape[0], x.ctypes, y.ctypes); r.append(y)
        return np.concatenate(r)

    def vent(self): np = self.np; return np.stack([np.dstack([*(np.clip(self.carte.lit(self.p.Q[2 + d, k]).reshape(256, 512) / 128 + 128 / 255, 0, 1) for d in (2, 1, 0)), np.ones((256, 512))]) * 255 + .5 for k in (2, 6, 8)]).astype(np.uint8)      # au milieu de chaque etage, de -64 a 64 m/s ; bleu, vert, rouge

    def colonne(self, n=90):
        """L'air de toute la planete, colonne par colonne : Colonne.h le lit, et les nuages proches naissent de la. Un point tous les 220 km."""
        np, p, c = self.np, self.p, self.air; la, lo = (.5 - (np.arange(n) + .5) / n) * np.pi, ((np.arange(2 * n) + .5) / n - 1) * np.pi; la, lo = (x.ravel() for x in np.meshgrid(la, lo, indexing="ij")); est, nord = np.stack([-np.sin(lo), np.cos(lo), 0 * lo]), np.stack([-np.sin(la) * np.cos(lo), -np.sin(la) * np.sin(lo), np.cos(la)])
        q = np.array([[c.lit(x) for x in y] for y in p.Q]); return np.stack([*q[0], *q[1], *np.einsum("dkp,dp->kp", q[2:], est), *np.einsum("dkp,dp->kp", q[2:], nord), *(c.lit(x) for x in (p.ps, p.haut, p.Ts, p.terre, *p.etages))], -1).astype(np.float32)

    def publie(self):
        """Les fichiers du jeu. L'image i est a la place i modulo leur nombre ; colonnes.bin est ecrit en dernier : c'est lui que le jeu surveille."""
        np, p = self.np, self.p; dernier = self.i; jour = math.floor((p.t - self.t0) / 86400) * 86400
        def film(nom, l, h, n, tailles, sorte, images, plans):      # les tailles l'une apres l'autre, chacune avec toutes ses images
            ou = {(dernier - k) % FILM: images[-1 - k] for k in range(len(images))}; images = [ou.get(k, images[0]) for k in range(FILM)]
            with open(f"{self.ou}/{nom}.film.tmp", "wb") as f:
                f.write(f"{l}|{h}|{FILM * n}|{tailles}|{sorte}".encode().ljust(64)); [x[a:b].tofile(f) for a, b in plans for x in images]
            os.replace(f"{self.ou}/{nom}.film.tmp", f"{self.ou}/{nom}.film")
        n = int(math.log2(self.large)) - 1; bouts = np.cumsum([0] + [(2 * self.large >> k) * (self.large >> k) for k in range(n)]); film("Nue", 2 * self.large, self.large, 1, n, "bc7", self.nues, list(zip(bouts, bouts[1:]))); film("Vent", 512, 256, 3, 1, "bgra", self.vents, [(0, 3)])
        ou = {(dernier - k) % PASSE: self.colonnes[-1 - k] for k in range(len(self.colonnes))}; a = np.stack([ou.get(k, self.colonnes[0]) for k in range(PASSE)]); bas = a.min((0, 1)); pas = np.maximum(a.max((0, 1)) - bas, 1e-12) / 65535; m = p.courants; v = m.vitesse() if m.poids > 0 else 0 * p.r.T
        c = self.affine.Carte(p.r, 180); la, lo = np.meshgrid((.5 - (np.arange(180) + .5) / 180) * np.pi, ((np.arange(360) + .5) / 180 - 1) * np.pi, indexing="ij"); x, y, z = (c.lit(q).reshape(180, 360) for q in v)      # le courant de surface, vers l'est puis le nord (m/s) : Mer.h le lit
        for nom, morceaux in (("courants", (np.float32(180), y * np.cos(lo) - x * np.sin(lo), z * np.cos(la) - np.sin(la) * (x * np.cos(lo) + y * np.sin(lo)))), ("colonnes", ([PASSE, PAS, 90, a.shape[-1], self.planete.DEPART + .5 + self.t0 / 86400 + 1, *p.soleil(self.t0 + jour), len(self.colonnes), dernier, 0, 0, 0, 0, 0, 0], bas, pas))):
            with open(f"{self.ou}/{nom}.tmp", "wb") as f:
                [np.asarray(q, np.float32).tofile(f) for q in morceaux]
                if nom == "colonnes": np.rint((a - bas) / pas).astype(np.uint16).tofile(f)
            os.replace(f"{self.ou}/{nom}.tmp", f"{self.ou}/{nom}.bin")


def vit(ou):
    """Tant que le jeu tourne : il ecrit l'heure qu'il est dans besoin.txt ; deux minutes sans nouvelles, et l'on s'arrete."""
    if hasattr(os, "nice"): os.nice(10)      # le jeu d'abord
    for f in glob.glob(ou + "/vie.npz.*.tmp"): os.remove(f)      # le jeu nous arrete parfois au milieu d'une ecriture
    besoin = ou + "/besoin.txt"; v = Vie(ou)
    while time.time() - (os.path.getmtime(besoin) if os.path.exists(besoin) else 0) < 120:
        try: heure = float(open(besoin).read())
        except ValueError: heure = -1.      # le jeu etait en train d'ecrire
        if v.i > heure // PAS + FILM - 2: time.sleep(.3); continue      # il lit les images heure // PAS et la suivante : la plus vieille gardee doit rester avant elles
        v.avance(); v.publie()
        if v.i % 4 == 0: v.sauve()


def test():
    import numpy as np, tempfile
    with tempfile.TemporaryDirectory() as d:
        y, x = np.mgrid[:2160, :4320]; (900 * np.sin(x / 300) * np.cos(y / 260)).astype(np.float32).tofile(d + "/terre.bin"); v = Vie(d, 8, 128, gros=8, terre=d + "/terre.bin"); a = np.fromfile(d + "/colonnes.bin", np.float32, 16); assert a[0] == PASSE and a[8] == 13 and a[9] == 4, a; assert os.path.getsize(d + "/Nue.film") == 64 + FILM * sum((256 >> k) * (128 >> k) for k in range(6)), os.path.getsize(d + "/Nue.film")
        v.avance(); w = Vie(d, 8, 128, terre=d + "/terre.bin"); assert w.i == 4; w.avance(); assert w.i == 5 and np.allclose(w.p.ps, v.p.ps, rtol=1e-3), abs(w.p.ps - v.p.ps).max(); w.publie(); f = np.fromfile(d + "/Nue.film", np.uint8)[64:]; assert (f[:256 * 128] == w.nues[-1][:256 * 128]).all()
        o = np.fromfile(d + "/colonnes.bin", np.float32, 16 + 110); b, p = o[16:71], o[71:]; q = np.fromfile(d + "/colonnes.bin", np.uint16, offset=4 * 126).reshape(PASSE, 90 * 180, 55)[5] * p + b; assert abs(q - w.colonnes[-1]).max(0)[48] < 2; print("Tout est bon.")


if __name__ == "__main__": test() if "--test" in sys.argv else sys.exit(__doc__)
