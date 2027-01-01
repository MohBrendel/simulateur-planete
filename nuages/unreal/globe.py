#!/usr/bin/env python3
"""La planete entiere vue de l'espace, dans Unreal : relief et climat de out/terre.bin, nuages de la meteo affines par le vent.
Avant : ./planete 8 && ./terre a la racine, et unreal/installe.py une fois.

  python3 nuages/unreal/globe.py                       calcule la meteo, cree la carte Nuages/Globe et l'ouvre. ZQSD pour voler
  python3 nuages/unreal/globe.py chemin/Nuage.uproject autre projet
  python3 nuages/unreal/globe.py --apercu              sans Unreal : dessine le globe dans nuages/rendu/globe.png
  python3 nuages/unreal/globe.py --apercu --film       la meme chose, et deux jours en video (il faut ffmpeg)
  python3 nuages/unreal/globe.py --zone LAT LON        choisit la zone detaillee (latitude de -18 a 18)
  python3 nuages/unreal/globe.py --neuf                refait la meteo (elle est gardee dans nuages/rendu)

Unreal lance aussi ce fichier, pour creer la carte."""
import math, os, sys
ICI = os.environ.get("NUAGES_ICI") or os.path.dirname(os.path.abspath(__file__)); RACINE = os.path.dirname(os.path.dirname(ICI)); RENDU = os.path.join(RACINE, "nuages/rendu")
IMAGES = ("Sol", "Pente", "Nue", "Vent", "ZSol", "ZPente", "ZNue", "ZVent"); ECLAT = 1.1
FILM, PAS = 16, 3          # nombre d'images de la meteo, et heures entre deux. Des jours entiers : le film boucle sans que le soleil saute
DIT = lambda part, texte: print(texte, flush=True)      # ou en est le calcul, de 0 a 1 : l'accueil du jeu le remplace par le sien
VITESSE = .2               # heures de meteo par seconde
RAYON = 6371.              # km


def compile_(*noms):
    """Les programmes de la racine, a jour. Dans le jeu compile, ils le sont deja."""
    import subprocess
    if os.path.exists(RACINE + "/compile.sh") and subprocess.run(["bash", "compile.sh", *noms], cwd=RACINE).returncode: raise RuntimeError("compilation impossible : lance bash compile.sh et envoie-moi ce qu'il dit")


def meteo(neuf, large=32, fin=96):
    """Vingt jours en mailles de 290 km, puis quatre en mailles de 96 km, puis le film : les nuages affines et les vents, toutes les PAS heures. Rend la temperature du sol, la direction du soleil au debut du film, et la planete toutes les PAS heures depuis la veille du film."""
    import numpy as np, planete, affine
    chemin = os.path.join(RENDU, "globe.npz"); terrain = planete.Releve(os.path.join(RACINE, "out/terre.bin")); assert affine.PAS == PAS; monde = lambda n: planete.Planete(n, 6371e3, 24., terrain); champs = "ps Q Ts sol fond etages eaux".split()
    if not neuf and os.path.exists(chemin):
        d = np.load(chemin)
        if "tot_ps" in d and str(d["nom"]) == terrain.nom and int(d["film"]) == FILM: return monde(fin), {k: d[k] for k in d.files}
    p = monde(large); os.makedirs(RENDU, exist_ok=True)
    for j in range(20): p.avance(86400.); DIT(.05 * (j + 1) / 20, f"La météo de toute la planète : jour {j + 1} sur 24")
    f = monde(fin); resserre(p, f)
    for j in range(3):
        f.avance(86400.); DIT(.05 + .05 * (j + 1), f"La météo de toute la planète : jour {j + 21} sur 24")
        if j == 0: tot = dict({"tot_" + k: getattr(f, k).astype(np.float32) for k in champs}, tot_t=f.t, tot_vent=f.courants.vent.copy(), tot_poids=f.courants.poids)      # la zone partira de la : il faut quatre jours a une tempete pour grandir dans ses mailles fines
    t0 = f.t; vent, poids = f.courants.vent.copy(), f.courants.poids; suite = []; c, veille = affine.Carte(f.r, 2048), affine.HEURES // PAS
    for i in range(-veille, FILM):
        suite.append({k: getattr(f, k).astype(np.float32) for k in champs})
        if i == 0: froid, debut = c.lit(f.Ts).reshape(2048, 4096), f.soleil()
        if i >= 0: film("", i, affine.affine(f, [x["Q"][1:] for x in suite[-1 - veille:]], 2048, c)[0], f, affine.Carte(f.r, 256) if i == 0 else None); DIT(.2 + .45 * (i + 1) / FILM, f"Les nuages vus de haut : image {i + 1} sur {FILM}")
        if i < FILM - 1: f.avance(PAS * 3600.)
    d = dict(tot, nom=terrain.nom, film=FILM, froid=froid, soleil=debut, t0=t0, vent=vent, poids=poids, **{k: np.array([x[k] for x in suite]) for k in champs}); np.savez(chemin, **d); return f, d


def film(quoi, i, nues, p, carte=None):
    """Ecrit l'image i du film : les nuages, et le vent au milieu de chaque etage, de -64 a 64 m/s."""
    import numpy as np
    film.carte = carte or film.carte; ecrit(f"{quoi}Nue_{i:02}", np.dstack([*nues, np.ones_like(nues[0])]))
    for e, k in enumerate((2, 6, 8)): ecrit(f"{quoi}Vent_{3 * i + e:02}", np.dstack([*(film.carte.lit(p.Q[2 + d, k]).reshape(256, 512) / 128 + 128 / 255 for d in range(3)), np.ones((256, 512))]))


def au_sol(c, ps, Q):
    """Ce que l'ecran affiche, sur la carte c : temperature de l'air ramenee au sol, vent de la couche la plus basse (une centaine de metres), pression."""
    import numpy as np, planete
    return np.array([c.lit(x) for x in (Q[0, 0] * (ps / planete.P0)**(planete.RD / 1005), *Q[2:, 0], ps)], np.float32)


def tempete(g, d):
    """La plus forte tempete tropicale du globe au milieu du film : un creux de pression au-dessus de la mer, entre 5 et 18 degres, et de l'air plus chaud en altitude en son centre. Rend latitude et longitude, ou rien."""
    import numpy as np, planete
    from scipy.spatial import cKDTree
    i = len(d["ps"]) - FILM // 2; ps, s = d["ps"][i], .5 * (planete.SIGMA[1:] + planete.SIGMA[:-1]); mer = ps * np.exp(g.haut * planete.G / (planete.RD * 288)); T = (d["Q"][i, 0, 6:8] * (s[6:8, None] * ps / planete.P0)**(planete.RD / 1005)).mean(0); lat, lon = np.degrees(np.arcsin(g.r[:, 2])), np.degrees(np.arctan2(g.r[:, 1], g.r[:, 0]))
    c = np.flatnonzero((g.terre < .5) & (abs(lat) > 5) & (abs(lat) < 18)); autour = cKDTree(g.r).query_ball_point(g.r[c], 900 / RAYON); creux = np.array([np.median(mer[v]) - mer[a] if T[a] > np.median(T[v]) + .5 else 0 for a, v in zip(c, autour)]); k = c[creux.argmax()]
    if creux.max() > 300: print(f"tempete tropicale : {creux.max() / 100:.0f} hPa de creux", flush=True); return round(lat[k]), round(lon[k])


def choisit(h):
    """Une zone montagneuse au bord de la mer, entre 18 degres sud et nord : la, le relief fin se passe des poles."""
    import numpy as np
    from scipy.ndimage import uniform_filter
    a = np.maximum(h, 0)[::4, ::4]; m = lambda x: uniform_filter(x.astype(np.float32), 45, mode=("nearest", "wrap")); terre = m(a > 0); note = np.sqrt(np.maximum(m(a**2) - m(a)**2, 0)) * ((terre > .35) & (terre < .75)); note[:216] = note[324:] = 0      # colonnes de 540 lignes
    j, i = np.unravel_index(note.argmax(), note.shape); return round(90 - (j + .5) / 3), round((i + .5) / 3 - 180)


def zone(g, d, lat, lon, face=64, zoom=7.):
    """La zone detaillee : meme meteo, sur des mailles resserrees autour d'elle (22 km). Le reste de la planete la suit, et la guide de loin."""
    import numpy as np, planete, affine
    from scipy.sparse import csr_matrix
    from scipy.spatial import cKDTree
    a, b = np.radians([lat, lon]); centre = np.array([np.cos(a) * np.cos(b), np.cos(a) * np.sin(b), np.sin(a)]); f = planete.Planete(face, 6371e3, 24., g.terrain, centre, zoom); veille = affine.HEURES // PAS
    def pose(i): [getattr(g, k).__setitem__(..., d[k][i]) for k in "ps Q Ts sol fond etages eaux".split()]
    def poids(de, vers, larg): w, i = cKDTree(de.r).query(vers.r, k=21); w = np.exp(-1.1 * (w / larg)**2) * de.aire[i] + 1e-30; w /= w.sum(1, keepdims=True); return csr_matrix((w.ravel(), i.ravel(), np.arange(0, w.size + 1, 21)), (vers.C, de.C))
    [getattr(g, k).__setitem__(..., d["tot_" + k]) for k in "ps Q Ts sol fond etages eaux".split()]; g.t = float(d["tot_t"]); g.courants.vent[:] = d["tot_vent"]; g.courants.poids = float(d["tot_poids"]); resserre(g, f); reste = float(d["t0"]) - g.t; h = max(round(reste / 10800), 1)
    for i in range(h): f.avance(reste / h); DIT(.65 + .17 * (i + 1) / h, "La région détaillée : ses tempêtes grandissent")
    bord = .3 * np.clip(np.arccos(np.clip(f.r @ centre, -1, 1)) * RAYON / 1000 - 1, 0, 1)      # la zone est guidee de loin seulement : le globe, trop grossier, y eteindrait les tempetes qu'elle fait grandir
    monte, descend = poids(f, g, g.pas_h), poids(g, f, g.pas_h); passe = [f.Q[1:].astype(np.float32)]; ici = (centre, 1300 / RAYON); k = affine.Carte(f.r, 2048, ici, f.taille); petite = affine.Carte(f.r, 128, ici, f.taille); releves = []
    for i in range(1 - veille, FILM):
        f.avance(PAS * 3600.); pose(i + veille)
        for q in (0, 2, 3, 4):
            for c in range(3, planete.K): f.Q[q, c] += bord * (descend @ (g.Q[q, c] - monte @ f.Q[q, c]))      # au-dela de 96 km, la zone garde les memes depressions que le globe (von Storch 2000)
        f.Q[2:] -= np.einsum("ikc,ci->kc", f.Q[2:], f.r) * f.r.T[:, None]; passe.append(f.Q[1:].astype(np.float32))
        if i >= 0: film("Z", i, affine.affine(f, passe[-4:], 2048, k)[0], f, affine.Carte(f.r, 256, ici, f.taille) if i == 0 else None); releves.append(au_sol(petite, f.ps, f.Q)); DIT(.82 + .18 * (i + 1) / FILM, f"La région détaillée : image {i + 1} sur {FILM}")
    np.save(RENDU + "/zone.npy", releves); return [float(x) for x in k.zone[:9]]


def colonnes(g, d, zone, chemin, n=90):
    """L'air de toute la planete, colonne par colonne, pour la visite : Colonne.h le lit, et les nuages naissent de la. Un point tous les 220 km."""
    import numpy as np, planete, affine
    # shortcut: la zone detaillee n'y est pas, sa meteo a 22 km ne sert qu'aux nuages vus de loin ; l'ajouter si les nuages proches n'y ressemblent pas assez a ceux vus de haut
    c = affine.Carte(g.r, n); v = affine.HEURES // PAS; la, lo = (.5 - (np.arange(n) + .5) / n) * np.pi, ((np.arange(2 * n) + .5) / n - 1) * np.pi; la, lo = (x.ravel() for x in np.meshgrid(la, lo, indexing="ij")); nul = 0 * la; est, nord = np.stack([-np.sin(lo), np.cos(lo), nul]), np.stack([-np.sin(la) * np.cos(lo), -np.sin(la) * np.sin(lo), np.cos(la)])
    def image(i): q = np.array([[c.lit(x) for x in y] for y in d["Q"][i]]); return np.stack([*q[0], *q[1], *np.einsum("dkp,dp->kp", q[2:], est), *np.einsum("dkp,dp->kp", q[2:], nord), *(c.lit(x) for x in (d["ps"][i], g.haut, d["Ts"][i], g.terre, *d["etages"][i]))], -1)
    a = np.stack([image(v + i) for i in range(FILM)]); bas = a.min((0, 1)); pas = np.maximum(a.max((0, 1)) - bas, 1e-12) / 65535
    with open(chemin, "wb") as f: [np.asarray(x, np.float32).tofile(f) for x in ([FILM, PAS, n, a.shape[-1], planete.DEPART + .5 + float(d["t0"]) / 86400 + 1, *d["soleil"], *zone[:6], 0, 0], bas, pas)]; np.rint((a - bas) / pas).astype(np.uint16).tofile(f)


def courants(g, d, chemin, n=180):
    """Le courant de surface de toute la planete, vers l'est puis le nord (m/s), pour la visite : Mer.h le lit."""
    import numpy as np, affine
    m = g.courants; m.vent[:] = d["tot_vent"]; m.poids = float(d["tot_poids"]); v = m.vitesse(); c = affine.Carte(g.r, n); la, lo = np.meshgrid((.5 - (np.arange(n) + .5) / n) * np.pi, ((np.arange(2 * n) + .5) / n - 1) * np.pi, indexing="ij"); x, y, z = (c.lit(q).reshape(n, 2 * n) for q in v)
    with open(chemin, "wb") as f: [np.asarray(q, np.float32).tofile(f) for q in (n, y * np.cos(lo) - x * np.sin(lo), z * np.cos(la) - np.sin(la) * (x * np.cos(lo) + y * np.sin(lo)))]


def ecrit(nom, a): import numpy as np; from PIL import Image; Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(f"{RENDU}/T_Globe{nom}.png", compress_level=1)


def resserre(p, f):
    """Donne a la planete f, aux mailles plus fines, l'etat de la planete p."""
    import numpy as np
    from scipy.spatial import cKDTree
    w, i = cKDTree(p.r).query(f.r, k=8); w = np.exp(-1.1 * w**2 * p.C / (4 * np.pi)); w /= w.sum(1, keepdims=True); lit = lambda a: (a[..., i] * w).sum(-1); g = 9.81 / (287 * 280)
    f.ps[:] = lit(p.ps * np.exp(p.haut * g)) * np.exp(-f.haut * g); f.Q[:] = lit(p.Q); f.Q[2:] -= np.einsum("ikc,ci->kc", f.Q[2:], f.r) * f.r.T[:, None]; f.t = p.t
    f.Ts[:] = lit(p.Ts + .0065 * p.haut) - .0065 * f.haut; f.fond[:] = lit(p.fond); f.sol[:] = lit(p.sol) * (f.terre > .5); f.etages[:] = lit(p.etages); f.eaux[:] = lit(p.eaux); f.courants.vent[:] = lit(p.courants.vent) * f.courants.eau; f.courants.poids = p.courants.poids


def sol(quoi, h, lac, q, pl, ro, tp, est, nord, froid=None):
    """Sol : couleur (racine) et part de mer. Pente : vers l'est et le nord."""
    import carte_terre as t, numpy as np
    c = (t.couleurs(h, lac, q, pl, ro, tp) / 255)**2.2; mer = ((h <= 0) | ((lac > -1e8) & (tp > -12))).astype(np.float32)
    c *= (.65 - .4 * mer)[..., None]      # couleurs de carte ramenees a ce que renvoient un vrai desert (40 %) et une vraie mer (5 %)
    if froid is not None: glace = np.clip((271.6 - froid) / 1.2, 0, 1) * (h <= 0); c = c * (1 - glace[..., None]) + np.array([.62, .68, .72]) * glace[..., None]; mer = mer * (1 - glace)
    # jamais 0 dans le canal alpha : a l'import, Unreal repeint les pixels transparents
    code = lambda a: np.sign(a) * np.sqrt(np.clip(abs(a) * 2, 0, 1)) / 2 + .5; ecrit(quoi + "Sol", np.dstack([np.sqrt(np.clip(c, 0, 1)), np.maximum(mer, 1 / 255)])); ecrit(quoi + "Pente", np.dstack([code(est), code(nord), 0 * h, 0 * h + 1]))


def images(neuf=False, ou=None, donnees=ICI + "/Nuages/Donnees"):
    """Toutes les images du globe (4096 x 2048) et de la zone. ou : latitude et longitude de la zone. Ce qui est deja calcule est garde. Rend la direction du soleil et le repere de la zone."""
    import json, subprocess, numpy as np
    from PIL import Image
    os.chdir(RACINE); [sys.path.insert(0, d) for d in (RACINE, os.path.join(RACINE, "nuages"))]; g, d = meteo(neuf); import carte_terre as t, planete
    note = os.path.join(RENDU, "globe.json"); ancien = json.load(open(note)) if os.path.exists(note) else {}; ancien = ancien if isinstance(ancien, dict) and (ancien.get("nom"), ancien.get("debut")) == (g.terrain.nom, planete.DEPART) and not neuf else {}
    taille = lambda a, f=Image.Resampling.BOX: np.asarray(Image.fromarray(a.astype(np.float32)).resize((4096, 2048), f)); proche = Image.Resampling.NEAREST; h = taille(t.h); x = np.maximum(h, 0)
    sol("", h, taille(t.lac, proche), taille(t.q, proche), taille(t.pl), taille(t.ro, proche), taille(t.tp), (np.roll(x, -1, 1) - np.roll(x, 1, 1)) / 2 / 9772 / np.maximum(np.sin((np.arange(2048) + .5) / 2048 * np.pi), .1)[:, None], -np.gradient(x, axis=0) / 9772, d["froid"])
    ou = list(ou or ancien.get("ou") or tempete(g, d) or choisit(t.h)); print("zone detaillee : latitude %g, longitude %g" % tuple(ou), flush=True)
    if ou != ancien.get("ou") or not os.path.exists(RENDU + "/zone.npy"):
        compile_("meso"); subprocess.run(["./meso", "zone", *map(str, ou)], check=True); m = np.fromfile("out/meso_zone.bin", np.float32); n = int(m[0]); m = m[4:].reshape(16, n, n)[:, 276:276 + 2048, 276:276 + 2048]      # 2048 km au milieu, a 1 km
        y, x = np.gradient(np.maximum(m[0], 0)); sol("Z", m[0], m[1], m[2] / 3.156e7, m[3], m[4], m[15], x / 1000, -y / 1000); ancien = dict(nom=g.terrain.nom, debut=planete.DEPART, soleil=[float(v) for v in d["soleil"]], ou=ou, zone=zone(g, d, *ou)); json.dump(ancien, open(note, "w"))
    import affine; c = affine.Carte(g.r, 180); v = affine.HEURES // PAS; releves = np.array([au_sol(c, d["ps"][v + i], d["Q"][v + i]) for i in range(FILM)]); fin = np.load(RENDU + "/zone.npy"); os.makedirs(donnees, exist_ok=True)      # pour Globe.cpp
    with open(donnees + "/globe.bin", "wb") as f: [np.asarray(x, np.float32).tofile(f) for x in ([FILM, PAS, VITESSE, depart(ancien), planete.DEPART + .5 + float(d["t0"]) / 86400 + 1, *ancien["zone"], 180, 128], releves, fin)]
    colonnes(g, d, ancien["zone"], donnees + "/colonnes.bin"); courants(g, d, donnees + "/courants.bin"); return ancien


def emballe(nom, chemin):
    """Les images d'un film, et leurs versions reduites, dans un seul fichier que le jeu lit tel quel (Visite.cpp) : 64 octets de texte, puis chaque taille, toutes les images a la suite. Les nuages en blocs BC7, quatre fois plus legers ; les vents, sans perte."""
    import numpy as np
    from PIL import Image
    from nuage import charge_c
    a = [Image.open(f"{RENDU}/{f}.png").convert("RGBA") for f in fichiers(nom)]; l, h = a[0].size; serre = nom.endswith("Nue"); n = int(math.log2(min(l, h))) - 1 if serre else 1; c = charge_c("affine")
    with open(chemin + ".tmp", "wb") as f:
        f.write(f"{l}|{h}|{len(a)}|{n}|{'bc7' if serre else 'bgra'}".encode().ljust(64))
        for k in range(n):
            for i, x in enumerate(a):
                if k: a[i] = x = x.resize((l >> k, h >> k), Image.Resampling.BOX)
                x = np.ascontiguousarray(np.asarray(x)); y = np.empty((l >> k) * (h >> k), np.uint8) if serre else x[..., [2, 1, 0, 3]]
                if serre: c.bc7(l >> k, h >> k, x.ctypes, y.ctypes)
                f.write(y.tobytes())
    os.replace(chemin + ".tmp", chemin)


def fichiers(nom): return [f"T_Globe{nom}_{i:02}" for i in range(FILM * (3 if "Vent" in nom else 1))] if nom.endswith(("Nue", "Vent")) else ["T_Globe" + nom]


def depart(note): return (math.atan2(*note["soleil"][1::-1]) - math.atan2(*note["zone"][1::-1])) * 12 / math.pi % 24 - 2.5      # heure du film ou il est 9 h 30 dans la zone


def apercu(note, film=False, n=1000):
    """Le meme dessin que dans Unreal, par la meme source Globe.ush. film : un tour de deux jours, dans globe.mp4."""
    import numpy as np, re, subprocess
    from PIL import Image
    sys.path.insert(0, os.path.join(RACINE, "nuages")); sys.path.insert(0, ICI); import carte; from apercu import glsl
    source = open(ICI + "/Nuages/Shaders/Globe.ush", encoding="utf-8").read().replace("#pragma once", ""); noms = "float3 centre, est, nord;\n" + "".join(f"Texture2D{'Array' if len(fichiers(k)) > 1 else ''} {k} : register(t{i}); SamplerState {k}S : register(s{i});\n" for i, k in enumerate(IMAGES))
    source = "#define Texture2DSampleLevel(T, S, u, l) T.SampleLevel(S, u, l)\n#define Texture3DSampleLevel(T, S, u, l) T.SampleLevel(S, u, l)\n#define Texture2DArraySampleLevel(T, S, u, l) T.SampleLevel(S, u, l)\n" + noms + "RWTexture2D<float4> Sortie : register(u4); float3 o, avant, droite, haut, s; float champ, heure;\n" + source + """[numthreads(8, 8, 1)] void Dessine(uint3 i : SV_DispatchThreadID) { uint X, Y; Sortie.GetDimensions(X, Y); float2 u = (i.xy + .5 - .5*float2(X, Y))/Y*2.*champ;
FGlobeFilm f; f.Temps = heure/PAS; f.Images = FILM; f.Duree = PAS*3600.; FGlobeZone z; z.Centre = centre; z.Est = est; z.Nord = nord; Sortie[i.xy] = GlobeVue(IMAGES, f, z, o, normalize(avant + u.x*droite - u.y*haut), GlobeTourne(s, heure), 2.*champ/Y); }""".replace("IMAGES", ", ".join(f"{k}, {k}S" for k in IMAGES)).replace("PAS", f"{PAS}.").replace("FILM", f"{FILM}.")
    ctx = carte.contexte(); p = ctx.compute_shader(re.sub(r"layout\(binding = \d+, rgba32f\)", "layout(binding = 4, rgba32f)", glsl(source, "Dessine"))); noms = {k.split(".")[-1]: k for k in p}; garde = []
    for i, k in enumerate(IMAGES):
        a = [np.asarray(Image.open(f"{RENDU}/{f}.png")) for f in fichiers(k)]; taille = a[0].shape[1::-1]; f2 = "Vent" in k; a = [(x / 255).astype("f2") if f2 else x for x in a]; t = ctx.texture_array((*taille, len(a)), 4, np.stack(a).tobytes(), dtype="f2" if f2 else "f1") if len(a) > 1 else ctx.texture(taille, 4, a[0].tobytes()); garde.append(t)
        t.build_mipmaps(); t.repeat_y = False; t.filter = 9987, 9729; p[next(v for q, v in noms.items() if q.startswith("SPIRV") and k + "S" in q)] = i; t.use(i)
    # f2 : la carte graphique simulee arrondit a 8 bits ce qu'elle lit entre deux points, et le vent ferait des carres dans les nuages
    sortie = ctx.texture((n, n), 4, dtype="f4"); sortie.bind_to_image(4, read=False, write=True)
    zone = dict(zip(("centre", "est", "nord"), np.reshape(note["zone"], (3, 3)).tolist())); lat, lon = note["ou"]
    def vue(lat, lon, loin, champ, heure, penche=0):      # penche : de la verticale vers l'horizon du nord, en degres
        a, b, i = np.radians([lat, lon, penche]); c = np.array([np.cos(a) * np.cos(b), np.cos(a) * np.sin(b), np.sin(a)]); droite = np.array([-np.sin(b), np.cos(b), 0]); haut = np.cross(c, droite); avant = -np.cos(i) * c + np.sin(i) * haut
        for k, v in dict(zone, o=tuple(c * loin), avant=tuple(avant), droite=tuple(droite), haut=tuple(np.cross(droite, avant)), s=tuple(note["soleil"]), champ=champ, heure=heure).items():
            if k in noms: p[noms[k]] = tuple(v) if isinstance(v, list) else v
        p.run((n + 7) // 8, (n + 7) // 8); ctx.finish(); x = np.frombuffer(sortie.read(), np.float32).reshape(n, n, 4)[..., :3]; assert np.isfinite(x).all() and x.max() > .1
        x = x * ECLAT; x = x * (2.51 * x + .03) / (x * (2.43 * x + .59) + .14); return (np.clip(x, 0, 1)**(1 / 2.2) * 255).astype(np.uint8)      # rendu de film (ACES), comme Unreal
    h = depart(note) % 24; Image.fromarray(np.concatenate([vue(lat, lon, 26000, .3, h), vue(lat, lon, 10500, .35, h), vue(lat, lon, 7700, .45, h), vue(lat - 6, lon, 6900, .5, h, 50)], 1)).save(f"{RENDU}/globe.png"); print("nuages/rendu/globe.png")
    if film:
        f = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{n}x{n}", "-r", "30", "-i", "-", "-pix_fmt", "yuv420p", "-crf", "20", f"{RENDU}/globe.mp4"], stdin=subprocess.PIPE)
        for i in range(900): f.stdin.write(vue(lat, lon, 26000, .3, i * FILM * PAS / 900).tobytes())
        f.stdin.close(); assert f.wait() == 0; print("nuages/rendu/globe.mp4")


def film_hlsl(): return f"FGlobeFilm f; f.Temps = heure/{PAS}.; f.Images = {FILM}.; f.Duree = {PAS * 3600}.; FGlobeZone z; "


def film_et_zone(zone): return film_hlsl() + " ".join(f"z.{k} = float3({a}, {b}, {c});" for k, a, b, c in zip(("Centre", "Est", "Nord"), zone[::3], zone[1::3], zone[2::3]))      # ce que Globe.ush veut savoir du film


def importe_film(unreal, outils, nom, images, dossier): return importe_images(unreal, outils, (nom,), lambda _: images, dossier, "")[nom]


def importe_images(unreal, outils, noms, fichiers=fichiers, dossier=RENDU, debut="T_Globe"):
    """Dans l'editeur : les images du globe deviennent des textures. outils : les fonctions de scene.py."""
    actif, regle, actifs, DOSSIER = (outils[k] for k in "actif regle actifs DOSSIER".split()); textures = {}; regle_image = lambda t, format: (t.set_editor_property("srgb", False), t.set_editor_property("compression_settings", format), regle(t, address_x=unreal.TextureAddress.TA_WRAP, address_y=unreal.TextureAddress.TA_CLAMP, never_stream=True, flip_green_channel=False), actifs.save_loaded_asset(t))
    def importe(nom):
        a = unreal.AssetImportTask(); [a.set_editor_property(k, v) for k, v in dict(filename=f"{dossier}/{nom}.png", destination_path=DOSSIER, destination_name=nom, replace_existing=True, automated=True, save=True).items()]
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([a]); t = actifs.load_asset(f"{DOSSIER}/{nom}")
        if not t: raise RuntimeError(f"image {nom} non importee")
        regle_image(t, unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP); return t
    for nom in noms:
        liste = [importe(f) for f in fichiers(nom)]; textures[nom] = t = liste[0]
        if len(liste) > 1:                                             # le film : toutes ses images dans une seule texture
            textures[nom] = t = actif(debut + nom, unreal.Texture2DArray, unreal.Texture2DArrayFactory()); t.set_editor_property("source_textures", liste); regle_image(t, unreal.TextureCompressionSettings.TC_BC7 if nom.endswith("Nue") else unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    return textures


def cree_carte():
    """Dans l'editeur : un grand cube autour de tout, dont le materiau trace le globe pour chaque pixel. Pas de facettes, et l'air deborde du bord."""
    import json, unreal
    if not hasattr(unreal, "NuagesJeuGlobe"): raise RuntimeError("plugin trop ancien : lance python3 nuages/unreal/installe.py")
    note = json.load(open(RENDU + "/globe.json")); zone = note["zone"]; outils = {"unreal": unreal}; exec(open(ICI + "/scene.py", encoding="utf-8").read().rsplit("\n\ncree_carte(", 1)[0], outils); actif, regle, dessin, actifs, niveaux, acteurs, DOSSIER = (outils[k] for k in "actif regle dessin actifs niveaux acteurs DOSSIER".split())      # les memes outils que la carte Ciel, sans la refaire
    textures = importe_images(unreal, outils, IMAGES)
    m = actif("M_Globe", unreal.Material, unreal.MaterialFactoryNew()); dessin.delete_all_material_expressions(m); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("two_sided", True)
    noeud = lambda classe, y, x=-800: dessin.create_material_expression(m, classe, x, y); entrees = {"WP": noeud(unreal.MaterialExpressionWorldPosition, 0), "Oeil": noeud(unreal.MaterialExpressionCameraPositionWS, 80), "Soleil": outils["couleur"](noeud, "Soleil", 160, tuple(note["soleil"])), "Heure": outils["nombre"](noeud, "Heure", 345, depart(note) % 24), "Eclat": outils["nombre"](noeud, "Eclat", 360, ECLAT), **{k: outils["image"](noeud, t, 450 + 100 * i) for i, (k, t) in enumerate(textures.items())}}
    # 1 cm d'Unreal = 1 km. Unreal compte y vers la droite : on le retourne, sinon les continents sont vus dans un miroir
    code = f"float3 y = float3(1., -1., 1.), d = normalize(WP - Oeil); float pixel = max(length(ddx(d)), length(ddy(d))), heure = Heure; " + film_et_zone(zone) + "\n" \
           f"return Eclat*GlobeVue({', '.join(f'{k}, {k}Sampler' for k in IMAGES)}, f, z, Oeil*y, d*y, GlobeTourne(normalize(Soleil), heure), pixel).rgb;"
    c = outils["calcule"](noeud, code, unreal.CustomMaterialOutputType.CMOT_FLOAT3, 300, entrees, ["/Plugin/Nuages/Globe.ush"])
    if not dessin.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR): raise RuntimeError("globe non branche")
    dessin.recompile_material(m); actifs.save_loaded_asset(m); carte = DOSSIER + "/Globe"
    if actifs.does_asset_exist(carte): niveaux.load_level(carte); [acteurs.destroy_actor(a) for a in acteurs.get_all_level_actors()]
    else: niveaux.new_level(carte)
    ciel = acteurs.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0)); g = ciel.static_mesh_component; g.set_static_mesh(actifs.load_asset("/Engine/BasicShapes/Cube")); g.set_material(0, m); g.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); regle(g, cast_shadow=False); regle(ciel, tags=["Globe"]); ciel.set_actor_scale3d(unreal.Vector(4000, 4000, 4000))
    x, y, z = (15000 * v for v in zone[:3])      # en face de la zone detaillee
    ou = unreal.Vector(x, -y, z); acteurs.spawn_actor_from_class(unreal.PlayerStart, ou, unreal.MathLibrary.find_look_at_rotation(ou, unreal.Vector(0, 0, 0)))
    p = acteurs.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0)); regle(p, unbound=True); r = p.get_editor_property("settings")
    for k in ("auto_exposure_min_brightness", "auto_exposure_max_brightness", "auto_exposure_bias"): regle(r, **{"override_" + k: True, k: 0.})      # lumiere fixe : le noir de l'espace ne doit pas eblouir la planete
    regle(p, settings=r); regle(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings(), default_game_mode=unreal.NuagesJeuGlobe)
    if not niveaux.save_current_level(): raise RuntimeError("carte non enregistree")
    unreal.log("GLOBE pret")


def main(args, ou):
    import subprocess
    sys.path.insert(0, ICI); import installe
    choix = [a for a in args if not a.startswith("--")]; projet, ue = installe.projet_et_moteur(choix); editeur = f"{ue}/Engine/Binaries/Linux/UnrealEditor"
    if ICI not in open(projet, encoding="utf-8-sig").read(): sys.exit("Lance d'abord : python3 nuages/unreal/installe.py")
    if not os.path.exists(RACINE + "/out/terre.bin"): sys.exit("Lance d'abord, a la racine : bash compile.sh planete terre && ./planete 8 && ./terre")
    images("--neuf" in sys.argv, ou); carte = os.path.join(os.path.dirname(projet), "Content/Nuages/Globe.umap"); avant = os.path.getmtime(carte) if os.path.exists(carte) else 0
    os.environ["NUAGES_ICI"] = ICI; installe.lance("Creation de la carte Globe (Unreal s'ouvre puis se referme)", editeur, projet, f"-ExecutePythonScript={ICI}/globe.py", "-stdout", "-FullStdOutLogOutput", "-nosplash")
    if not os.path.exists(carte) or os.path.getmtime(carte) == avant: sys.exit("La carte n'a pas ete creee. Envoie-moi les lignes contenant « Python » ci-dessus.")
    print("\n== Ouverture d'Unreal : appuie sur Play (Alt+P). ZQSD et souris pour voler, E et A pour monter et descendre, Maj pour aller plus vite, Echap pour quitter.", flush=True); subprocess.Popen([editeur, projet, "/Game/Nuages/Globe"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)


if __name__ == "__main__" or "NUAGES_ICI" in os.environ:
    args, ou = sys.argv[1:], None
    if "--zone" in args:
        i = args.index("--zone"); ou = [float(a) for a in args[i + 1:i + 3]]; del args[i:i + 3]
        if len(ou) < 2 or abs(ou[0]) > 18 or abs(ou[1]) > 180: sys.exit("--zone LATITUDE LONGITUDE, en degres, latitude entre -18 et 18")      # shortcut: le relief a 1 km s'arrete avant les poles, a revoir quand meso.cpp les couvrira
    if "NUAGES_ICI" in os.environ: cree_carte()                    # nous sommes dans Unreal
    elif "--apercu" in sys.argv:
        apercu(images("--neuf" in sys.argv, ou), "--film" in sys.argv)
    else: main(args, ou)
