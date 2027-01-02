#!/usr/bin/env python3
"""Les matieres du sol et des rochers, calculees grain par grain : python3 unreal/sols.py ecrit Ton.film et Pente.film dans Nuages/Donnees. --image : une planche, dans apercu/sols.png.

Chaque matiere est un carre de 2 m qui se repete, en 2048 points : un millimetre par point. On calcule sa hauteur en millimetres et son ton (1 : la moyenne ; la vraie couleur vient de la roche, Sol.h) ;
les pentes, donc les reflets et les ombres fines, se deduisent de la hauteur. Par-dessus, a l'echelle de plusieurs metres, les vraies parois et les vrais eboulis : photos-perdiguere.zip et photos.zip, a cote du dossier nuages (images tirees des photos des Pyrenees et de Corse par matieres.py). Sans lui, les roches calculees les remplacent. Tailles de grains, proportions des mineraux et rides du sable : ordres de grandeur connus. Forces et contrastes : regles a l'oeil."""
import ctypes as C, os, sys
import numpy as np
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.dirname(ICI)); DONNEES = os.path.join(ICI, "Nuages/Donnees")
N, COTE = 2048, 2000.      # points, millimetres
NOMS = "granite lave calcaire gres gres_tranche schiste schiste_tranche gravier terre sable neige".split()      # l'ordre des couches : le meme dans Sol.h et Terrain.ush
PHOTOS = {"GranitePatine": (.42, "granite"), "RhyoliteParoi": (.50, "lave"), "CorneenneParoi": (.40, "schiste_tranche"), "Granite": (.28, "calcaire"), "GraniteEboulis": (.55, "gravier"), "RhyoliteEboulis": (.45, "gravier")}      # les couches suivantes : pente moyenne, reglee a l'oeil, et ce qui les remplace
ZIPS = [os.path.join(os.path.dirname(os.path.dirname(ICI)), f) for f in ("photos-apprises.zip", "photos-perdiguere.zip", "photos.zip")]      # le premier qui a la matiere l'emporte ; photos-apprises : matieres.py apprend


def rugueux(s, H, grand, petit=0., etire=(1, 1)):
    """Un relief au hasard qui se repete, d'ecart-type 1 : autant de detail a chaque echelle entre grand et petit (mm), plus doux si H est grand."""
    fx, fy = np.meshgrid(np.fft.rfftfreq(N, COTE / N) * etire[0], np.fft.fftfreq(N, COTE / N) * etire[1]); f = np.hypot(fx, fy); a = np.where(f > 0, (f**2 + grand**-2.) ** (-(H + 1) / 2), 0) * np.exp(-(f * petit)**2)
    z = np.fft.irfft2(a * np.fft.rfft2(np.random.default_rng(s).standard_normal((N, N))), (N, N)).astype(np.float32); return (z - z.mean()) / z.std()


def flou(z, mm): fx, fy = np.meshgrid(np.fft.rfftfreq(N, COTE / N), np.fft.fftfreq(N, COTE / N)); return np.fft.irfft2(np.fft.rfft2(z) * np.exp(-2 * (np.pi * mm)**2 * (fx**2 + fy**2)), (N, N)).astype(np.float32)


def grains(s, mm, aplat=1.):
    """Des cristaux serres, de mm de large : a quel cristal est chaque point, et sa distance au bord (mm)."""
    from scipy.spatial import cKDTree
    n = int((COTE / mm)**2 * aplat); p = np.random.default_rng(s).random((n, 2)) * [1, aplat]; x = (np.arange(N) + .5) / N; q = np.stack(np.meshgrid(x, x * aplat), -1).reshape(-1, 2); d, i = cKDTree(p, boxsize=[1, aplat]).query(q, k=2, workers=-1)
    return i[:, 0].reshape(N, N), ((d[:, 1] - d[:, 0]) / 2 * COTE).reshape(N, N).astype(np.float32), n


def tord(z, s, mm, grand, fin=0.):
    """Decale chaque point au hasard de quelques mm : plus rien n'est droit ni rond."""
    from scipy.ndimage import map_coordinates
    y, x = np.mgrid[:N, :N].astype(np.float32); return map_coordinates(z, [y + mm * N / COTE * rugueux(s, .9, grand, fin), x + mm * N / COTE * rugueux(s + 1, .9, grand, fin)], order=1, mode="grid-wrap")


def pierres(s, mm, part, rond=.5):
    """Des pierres posees au hasard, de mm de large, sur cette part du sol : hauteur au-dessus du sol (mm), et un numero de 0 a 1 pour chacune."""
    from nuage import charge_c
    c = max(int(COTE / (1.25 * mm)), 1); t = np.random.default_rng(s).random((6, c, c)).astype(np.float32); t[5] *= np.pi / 4 * .6 / 1.25**2 / part; h, qui = np.zeros((2, N, N), np.float32); charge_c("affine").pierres(N, c, C.c_float(COTE / N), C.c_float(mm), C.c_float(rond), t.ctypes, h.ctypes, qui.ctypes)
    return h, qui


def lits(s, mm, tord):
    """Des feuillets horizontaux de mm d'epaisseur, un peu tordus : le long de y."""
    g = np.random.default_rng(s); f = np.fft.rfftfreq(N, COTE / N); z = np.fft.irfft(np.fft.rfft(g.standard_normal(N)) * np.exp(-(f * mm)**2) * (f * mm), N); z = (z / z.std()).astype(np.float32); y = np.arange(N)[:, None] + tord * rugueux(s + 1, 1., 600., 30., (1, 2)) * N / COTE; i = np.floor(y).astype(int); t = (y - i).astype(np.float32); return z[i % N] * (1 - t) + z[(i + 1) % N] * t


def creux(h, mm, fort): d = h - flou(h, mm); return 1 + fort * np.clip(d / (d.std() * 2.5), -1, 1)      # les creux voient moins le ciel, et gardent la poussiere


def granite():
    i, bord, n = grains(1, 5.); g = np.random.default_rng(2); q = g.random(n); u = g.random(n); quartz, noir = q < .3, q > .9      # 30 % de quartz, 60 de feldspaths, 10 de mica noir et d'amphibole
    ton = np.where(noir, .42, np.where(quartz, .86, 1.12)) + .16 * (u - .5); h = 1.5 * rugueux(3, .75, 300.) + np.where(noir, -.5, np.where(quartz, .35, 0.))[i] * np.clip(bord / .8, 0, 1); return h, ton[i] * creux(h, 12, .10) * (1 + .05 * rugueux(4, .8, 400., 20.))


def lave():
    h = 1.1 * rugueux(11, .6, 200.); ton = 1 + .07 * rugueux(12, .7, 300., 6.)
    for k, (mm, part) in enumerate(((22, .03), (11, .05), (5, .06))): b, _ = pierres(13 + k, mm, part); h = h - .8 * b; ton = ton * (1 - .35 * np.clip(b / (.2 * mm), 0, 1))      # les bulles de gaz
    i, _, n = grains(17, 4.); return h, ton * creux(h, 10, .10) * np.where(np.random.default_rng(18).random(n) > .97, 1.45, 1.)[i]      # 3 % de cristaux clairs


def calcaire():
    b, c = (tord(pierres(21 + k, mm, .25, 1.5)[0], 26 + 2 * k, .22 * mm, 3 * mm) for k, mm in enumerate((90, 26))); v = np.abs(rugueux(23, 1.2, 500., 8.)); veine = np.exp(-(v / .012)**2); h = 1.4 * rugueux(24, .7, 250.) - .16 * b - .17 * c + .5 * veine; return h, (1 + .07 * rugueux(25, .9, 500., 15.)) * creux(h, 18, .12) * (1 + .28 * veine)      # la pluie creuse des cupules ; veines de calcite


def gres(tranche=False):
    g = np.random.default_rng(31).standard_normal((N, N)).astype(np.float32); h = 1.1 * rugueux(32, .7, 250.) + .22 * g; ton = 1 + .09 * g + .05 * rugueux(33, .8, 400., 10.)
    if tranche: l = lits(34, 28., 14.); m = lits(36, 7., 9.); h = h + 1.8 * l + .5 * m; ton = ton + .09 * l + .05 * m
    return h, ton * creux(h, 10, .10)


def schiste(tranche=False):
    if tranche: l, m, f = lits(41, 14., 8.), lits(43, 4., 5.), lits(45, 60., 20.); h = 1.3 * l + .7 * m + 2. * f + .4 * rugueux(47, .7, 150.); return h, (1 + .08 * l + .07 * m + .05 * f) * creux(h, 6, .16)
    h = np.zeros((N, N), np.float32); ton = np.ones((N, N), np.float32)
    for k, (mm, haut) in enumerate(((170., 1.6), (60., .8), (22., .4))): i, b, n = grains(48 + k, mm); u = np.random.default_rng(52 + k).random(n).astype(np.float32); u = tord(u[i], 57 + 2 * k, .09 * mm, .8 * mm); h += haut * 2 * u; ton += .14 * (u - .5)      # des ecailles
    h = flou(h, .8) + .25 * rugueux(56, .7, 200.); return h, ton * creux(h, 8, .14)


def gravier():
    h = .8 * rugueux(61, .6, 200.) + .25 * np.random.default_rng(62).standard_normal((N, N)); ton = np.full((N, N), .88, np.float32) + .06 * rugueux(63, .5, 60.)
    for k, (mm, part) in enumerate(((5, .3), (8, .3), (8, .3), (14, .3), (14, .3), (24, .27), (24, .2), (42, .2), (66, .07))): b, q = pierres(640 + k, mm, part); b, q = tord(b, 660 + 2 * k, .06 * mm, .9 * mm, .5 * mm), tord(q, 660 + 2 * k, .06 * mm, .9 * mm, .5 * mm); m = b * .7 > h; h = np.where(m, b * .7 + .12 * h, h); ton = np.where(m, .80 + .5 * q, ton)
    return h, ton * creux(h, 9, .22)


def terre():
    h = 2.5 * rugueux(71, .7, 250.)
    for k, (mm, part) in enumerate(((40, .07), (22, .12), (13, .2), (13, .2), (7, .3), (7, .3), (4, .3))): b = tord(pierres(720 + k, mm, part, .8)[0], 740 + 2 * k, .12 * mm, mm, .3 * mm); h = np.maximum(h, flou(h, mm / 3) + .6 * b)      # des mottes
    return h, (1 + .05 * rugueux(77, .6, 200.)) * creux(h, 9, .20)


def sable():
    x, y = np.meshgrid(*(np.arange(N) / N,) * 2); g = np.random.default_rng(81).standard_normal((N, N)).astype(np.float32); p = 20 * x + .3 * rugueux(82, 1.3, 900., 230., (1, .7)) + .05 * rugueux(83, 1., 200., 30.); f = p - np.floor(p)
    r = np.where(f < .68, f / .68, (1 - f) / .32); r = flou((r * r * (3 - 2 * r)).astype(np.float32), 3.); h = r * 6.5 * (1 + .12 * rugueux(84, 1.2, 500., 60.)) + .12 * g + .5 * rugueux(85, 1., 400., 20.); return h, 1 + .07 * g + .07 * (r - .5) + .03 * rugueux(86, .6, 300.)      # des rides tous les dix centimetres, hautes de 6 mm, raides d'un cote : le vent


def neige(): h = 3.5 * rugueux(91, 1.1, 500., 15.) + .25 * np.random.default_rng(92).standard_normal((N, N)); return h, 1 + .012 * rugueux(93, .6, 200.) + .02 * np.random.default_rng(94).standard_normal((N, N))


def matiere(nom):
    """Ton et hauteur de 0 a 1, puis l'inclinaison : x et y de la normale."""
    h, ton = (globals()[nom.split("_")[0]](*([True] if nom.endswith("tranche") else []))); h, ton = np.asarray(h, np.float32), np.asarray(ton, np.float32); ton = np.clip(ton / ton.mean(), 0, 2); d = 2 * COTE / N; sx, sy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / d, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / d
    bas, haut = np.percentile(h, (.2, 99.8)); l = np.sqrt(1 + sx * sx + sy * sy); return np.stack([ton / 2, np.clip((h - bas) / (haut - bas), 0, 1)], -1), np.stack([.5 - .5 * sx / l, .5 - .5 * sy / l], -1)


def cassure(s, bancs):
    """Le relief d'une paroi cassee, en largeurs d'image, et son ton : les memes faces et fissures que Facette (Sol.h), trop petites pour le maillage ; ou des bancs, coupes de cassures debout."""
    g = np.random.default_rng(s); x = np.arange(N, dtype=np.float32)[None] / N; y = x.T; h, ton = np.zeros((N, N), np.float32), np.ones((N, N), np.float32); tx, ty = (rugueux(s + k, 1.3, 700., 60.) * .003 for k in (1, 2))
    if bancs:
        for n, fort in ((9, .22), (31, .20), (97, .09)):
            v = (y + ty * 2) * n; i = np.floor(v).astype(int); t = v - i; a = g.random((n, 12)).astype(np.float32); u = (x + tx + a[i % n, 0]) * 5; j = np.floor(u).astype(int); b = np.minimum(u - j, 1 - u + j) * n / 5; z = (a[i % n, 1] - .5) + .6 * (a[i % n, 2 + j % 5] - .5) * np.clip(b / .06, 0, 1); c = 1 - np.clip(np.minimum(t, 1 - t) / .12, 0, 1)
            h += fort / n * (z * (1 - c) - .35 * c); ton += .16 * z - .18 * c
    from nuage import charge_c
    for n, fort in ((3, .32), (8, .42), (20, .45), (53, .45), (131, .32)): m = round(n * .75); q = g.random((m, n, 8)).astype(np.float32); u, v = ((a % 1 * b).astype(np.float32) for a, b in ((x + tx, n), (y + ty, m))); charge_c("affine").cassure(N, n, m, C.c_float(fort * (.6 if bancs else 1)), u.ctypes, v.ctypes, q.ctypes, h.ctypes, ton.ctypes)
    return h, np.clip(ton, .3, 1.8)


def photo(nom):
    """Une matiere photographiee : ton et hauteur, inclinaison, puis sa couleur, divisee par la moyenne (128 : la moyenne)."""
    import io, zipfile
    la = next((z for z in ZIPS if os.path.exists(z) and f"{nom}_Couleur.jpg" in zipfile.ZipFile(z).namelist()), None)
    from PIL import Image
    pente, sinon = PHOTOS[nom]; h0, t0 = cassure(200 + 7 * list(PHOTOS).index(nom), nom == "CorneenneParoi") if "Eboulis" not in nom else (np.zeros((N, N), np.float32), 1.); X, Y = ((np.roll(h0, -1, a) - np.roll(h0, 1, a)) * N / 2 for a in (1, 0))
    def pose(t, h, sx, sy): sx, sy = sx + X, sy + Y; l = np.sqrt(1 + sx * sx + sy * sy); return np.stack([np.clip(t * t0 / (t * t0).mean(), 0, 2) / 2, np.clip(h + (h0 - h0.mean()) * 5, 0, 1)], -1), np.stack([.5 - .5 * sx / l, .5 - .5 * sy / l], -1)
    if not la: t, p = matiere(sinon); n = p * 2 - 1; n = n * .5 / np.sqrt(np.maximum(1 - (n * n).sum(-1, keepdims=True), .05)); return *pose(t[..., 0] * 2, t[..., 1], -n[..., 0], -n[..., 1]), np.full((N // 2, N // 2, 4), 128 / 255, np.float32)
    with zipfile.ZipFile(la) as z: c, h = (np.asarray(Image.open(io.BytesIO(z.read(f"{nom}_{k}.jpg"))).convert(m), np.float32) / 255 for k, m in (("Couleur", "RGB"), ("Hauteur", "L")))
    assert c.shape == (N, N, 3) and h.shape == (N, N), nom
    c = np.where(c < .04045, c / 12.92, ((c + .055) / 1.055)**2.4); ton = c @ np.float32([.2126, .7152, .0722]); ton = np.clip(ton / ton.mean(), 0, 2); sx, sy = ((np.roll(h, -1, a) - np.roll(h, 1, a)) for a in (1, 0)); g = np.hypot(sx, sy); k = pente / g.mean() / np.sqrt(1 + (2 * g / g.mean() * pente)**2) * 1.35      # les aretes les plus vives s'adoucissent
    o = c.reshape(N // 2, 2, N // 2, 2, 3).mean((1, 3)); o = o / o.mean((0, 1)); o /= (o @ np.float32([.2126, .7152, .0722]))[..., None]; return *pose(ton, h, sx * k, sy * k), np.dstack([np.clip(o / 2, 0, 1), np.ones_like(o[..., :1])]).astype(np.float32)


def film(nom, couches, dossier):
    """Un fichier que le jeu lit tel quel (Visite.cpp, Deroule) : toutes les matieres, puis leurs versions reduites, deux valeurs par point en blocs BC5, ou quatre en blocs BC7."""
    from nuage import charge_c
    c, chemin, a = charge_c("affine"), f"{dossier}/{nom}.film", list(couches); N, sorte = len(a[0]), "bc7" if a[0].shape[2] == 4 else "bc5"; n = int(np.log2(N)) - 1
    with open(chemin + ".tmp", "wb") as f:
        f.write(f"{N}|{N}|{len(a)}|{n}|{sorte}".encode().ljust(64))
        for k in range(n):
            for i, x in enumerate(a):
                if k: a[i] = x = x.reshape(x.shape[0] // 2, 2, x.shape[1] // 2, 2, -1).mean((1, 3))
                o = np.ascontiguousarray((x * 255 + .5).clip(0, 255).astype(np.uint8)); y = np.empty(o.shape[0] * o.shape[1], np.uint8); getattr(c, sorte)(o.shape[1], o.shape[0], o.ctypes, y.ctypes); f.write(y.tobytes())
    os.replace(chemin + ".tmp", chemin)


def patine(dossier):
    """La couleur apprise de chaque roche, que Sol.h lit : patine.txt, a cote de sol.bin."""
    import zipfile
    os.makedirs(dossier, exist_ok=True); t = b""
    if os.path.exists(ZIPS[0]):
        with zipfile.ZipFile(ZIPS[0]) as z: t = z.read("patine.txt") if "patine.txt" in z.namelist() else b""
    open(dossier + "/patine.txt", "wb").write(t)


def cree(dossier=DONNEES):
    """Rien a refaire tant que ce fichier n'a pas change."""
    import concurrent.futures as cf, hashlib
    note, version = dossier + "/sols.txt", hashlib.sha1(open(__file__, "rb").read() + b"".join(open(z, "rb").read() for z in ZIPS if os.path.exists(z))).hexdigest()
    if os.path.exists(note) and open(note).read() == version and all(os.path.exists(f"{dossier}/{n}.film") for n in ("Ton", "Pente", "Teinte")): return
    patine(dossier); print("Les matieres du sol (deux minutes)" + ("" if os.path.exists(ZIPS[-1]) else " ; sans photos.zip, des parois restent calculees"), flush=True); os.makedirs(dossier, exist_ok=True)
    with cf.ThreadPoolExecutor(3) as ex: m = list(ex.map(matiere, NOMS)); v = list(ex.map(photo, PHOTOS))
    film("Ton", [x[0] for x in m + v], dossier); film("Pente", [x[1] for x in m + v], dossier); film("Teinte", [x[2] for x in v], dossier); open(note, "w").write(version)


def planche(chemin, NOMS=NOMS):
    """Chaque matiere, en gris, eclairee de biais : 70 cm de cote."""
    from PIL import Image
    l = []
    for nom in NOMS: t, p = (x[:720, :720] for x in matiere(nom)); n = np.dstack([p * 2 - 1, np.sqrt(np.clip(1 - ((p * 2 - 1)**2).sum(-1), 0, 1))]); l.append((.45 * t[..., 0] * 2 * np.clip(n @ [.6, -.35, .72], 0, None) / .72).clip(0, 1)**(1 / 2.2) * 255); print(nom, "pente moyenne %.2f, ton %.2f" % (np.tan(np.arccos(n[..., 2])).mean(), t[..., 0].std() * 2), flush=True)
    l += [l[0] * 0] * (-len(l) % 4); Image.fromarray(np.concatenate([np.concatenate(l[k:k + 4], 1) for k in range(0, len(l) - 3, 4)]).astype(np.uint8)).save(chemin)


def essaie():
    """Les images se repetent sans couture, restent neutres en moyenne, et les blocs BC5 rendent ce qu'on y met. La pente ecrite dans Terrain.ush est la bonne."""
    import re, tempfile
    ush = open(os.path.join(ICI, "Nuages/Shaders/Terrain.ush"), encoding="utf-8").read(); pentes = [float(x) for x in re.search(r"TERRAIN_PENTE\[11\] = {(.*?)}", ush)[1].split(",")]
    for nom in ("schiste", "gres_tranche", "sable"):
        t, p = matiere(nom); n = p * 2 - 1; vu = np.sqrt((n**2).sum(-1) / (1 - (n**2).sum(-1))).mean(); saut = [np.abs(np.take(t[..., 1], 0, a) - np.take(t[..., 1], -1, a)).mean() / np.abs(np.diff(t[..., 1], axis=a)).mean() for a in (0, 1)]
        print(f"{nom} : pente {vu:.2f}, ton moyen {2 * t[..., 0].mean():.3f}, saut au bord {max(saut):.2f} fois celui d'un point a l'autre"); assert abs(vu - pentes[NOMS.index(nom)]) < .03 and abs(t[..., 0].mean() - .5) < .01 and max(saut) < 1.6
    with tempfile.TemporaryDirectory() as d: film("x", [t], d); o = open(d + "/x.film", "rb").read()
    assert o[:64].rstrip(b"\0 ") == f"{N}|{N}|1|{int(np.log2(N)) - 1}|bc5".encode() and len(o) == 64 + sum((N >> k)**2 for k in range(int(np.log2(N)) - 1))
    b = np.frombuffer(o, np.uint8, N * N, 64).reshape(-1, 2, 8)[:, 0].astype(np.int64); q = sum(b[:, 2 + i] << (8 * i) for i in range(6)); e = b[:, :1], b[:, 1:2]; rang = (q[:, None] >> 3 * np.arange(16)) & 7; lu = np.where(rang == 0, e[0], np.where(rang == 1, e[1], ((8 - rang) * e[0] + (rang - 1) * e[1]) / 7)).reshape(N // 4, N // 4, 4, 4).transpose(0, 2, 1, 3).reshape(N, N)
    faux = np.abs(lu - t[..., 0] * 255); print(f"BC5 : ecart moyen {faux.mean():.2f} sur 255, au pire {faux.max():.1f}"); assert faux.mean() < 2 and faux.max() < 16; print("Tout est bon.")


if __name__ == "__main__": essaie() if "--test" in sys.argv else planche(os.path.join(ICI, "apercu/sols.png")) if "--image" in sys.argv else cree()
