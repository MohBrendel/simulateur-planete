#!/usr/bin/env python3
"""Le menu « Generer ma planete » : cree puis ouvre la carte /Game/Nuages/Generation.

  python3 nuages/unreal/genere.py [chemin/Nuage.uproject]      a la racine, apres installe.py, Unreal ferme
Le menu (Generation.cpp) lance ensuite lui-meme ce fichier, et lit les cartes a mesure :
  python3 genere.py --calcule dossier 8 plaques=12 mer=30      plaques, relief, climat, puis vingt jours de meteo en mailles de 290 km, sans toucher a la planete actuelle
  python3 genere.py --garde dossier                            la planete calculee remplace l'actuelle, dans out/"""
import os, shutil, subprocess, sys
ICI = os.path.dirname(os.path.abspath(__file__)); RACINE = os.path.dirname(os.path.dirname(ICI)); DOSSIER, ESSAI = ICI + "/Nuages/Donnees/Generation", RACINE + "/out_essai"
W, H, JOURS = 2048, 1024, 20
SORTIES = ("planete", "colonnes", "panaches", "terre", "structure", "couches", "vent")      # ce que ./planete et ./terre ecrivent, et que la suite relit

# Une couleur par grandeur : une teinte du sombre au clair pour ce qui va de peu a beaucoup, deux teintes autour d'un gris pour ce qui a un milieu (0 degC, 1002 hPa : la pression moyenne de cette planete)
FROID_CHAUD = [(24, 44, 110), (48, 104, 178), (128, 172, 208), (204, 204, 200), (222, 158, 104), (196, 86, 44), (118, 26, 22)]
TEINTES = {"temperature": ([-60, -40, -20, 0, 15, 30, 45], FROID_CHAUD, "°C"), "pression": ([960, 974, 988, 1002, 1014, 1026, 1038], [(66, 30, 104), (112, 76, 156), (164, 142, 188), (204, 204, 200), (214, 176, 112), (186, 128, 44), (122, 76, 14)], "hPa"),
           "vent": ([0, 5, 10, 20, 30], [(16, 44, 54), (22, 102, 112), (52, 156, 152), (144, 214, 194), (238, 250, 232)], "m/s"), "humidite": ([0, 25, 50, 75, 100], [(38, 30, 24), (40, 62, 88), (44, 100, 150), (104, 160, 204), (222, 238, 248)], "%"),
           "pluie": ([0, .25, .5, 1, 2, 4], [(50, 44, 36), (48, 70, 66), (40, 102, 92), (44, 140, 112), (118, 190, 140), (222, 244, 208)], "m/an")}
RELIEF = ([-8000, -5500, -4000, -2500, -200, -1, 0, 200, 700, 1500, 2800, 4500, 7000], [(8, 18, 40), (16, 36, 72), (30, 62, 104), (52, 96, 138), (104, 156, 180), (132, 180, 194), (92, 122, 84), (136, 148, 98), (178, 166, 116), (168, 134, 94), (136, 100, 78), (170, 160, 154), (246, 246, 246)])
SOLS = [("Granite, gneiss", (196, 120, 116)), ("Volcanique", (86, 70, 92)), ("Calcaire", (112, 160, 200)), ("Grès, argiles", (150, 128, 84)), ("Sable, sel", (236, 208, 128)), ("Alluvions", (128, 172, 104)), ("Glaciaire", (206, 212, 220)), ("Latérite", (184, 76, 40))]
ROCHES = {0: "GRANITE DIORITE GABBRO SERPENTINITE QUARTZITE GNEISS AMPHIBOLITE MICASCHISTE ARDOISE MARBRE", 1: "RHYOLITE ANDESITE BASALTE BASALTE_BUL IGNIMBRITE TUF", 2: "CALCAIRE DOLOMIE CRAIE", 4: "GYPSE SEL_GEMME DUNES SABLES_COTE", 5: "ALLUVIONS LOESS ARGILE_LAC TOURBE", 6: "MORAINE SABLES_GLACE", 7: "ROCHE_POURRIE LATERITE"}      # le reste : gres et argiles


def rampe(v, x, c): import numpy as np; c = np.array(c, np.float32); return np.stack([np.interp(v, x, c[:, k]) for k in range(3)], -1).astype(np.float32)


def ecrit(chemin, octets):      # jamais un fichier a moitie ecrit : le menu lit pendant ce temps
    with open(chemin + ".tmp", "wb") as f: f.write(octets)
    os.replace(chemin + ".tmp", chemin)


def dit(dossier, part, texte): ecrit(dossier + "/etat.txt", f"{part:.3f}|{texte}".encode("utf-8")); print(f"{part:4.0%} {texte}", flush=True)


def couche(dossier, nom, couleur, valeur, bas, haut, unite, legende):
    """Une carte pour le menu : 256 octets de texte, l'image (bleu, vert, rouge, et la valeur sur 255), puis sa legende."""
    import numpy as np
    v = np.clip((valeur - bas) / (haut - bas) * 255, 0, 255).astype(np.uint8); l = np.asarray(legende, np.uint8); tete = "|".join(map(str, (W, H, l.shape[1], l.shape[0], bas, haut, unite))).encode("utf-8"); assert len(tete) < 256
    ecrit(f"{dossier}/{nom}.carte", tete.ljust(256) + np.dstack([np.clip(couleur, 0, 255).astype(np.uint8)[..., ::-1], v]).tobytes() + np.dstack([l[..., ::-1], np.full(l.shape[:2], 255, np.uint8)]).tobytes())


def legende(x=None, c=None, unite="", noms=None):
    """Une bande de couleurs et ses nombres, ou une pastille par nom."""
    import numpy as np
    from PIL import Image, ImageDraw, ImageFont
    import matplotlib
    i = Image.new("RGB", (900, 56), (9, 9, 10)); d = ImageDraw.Draw(i); police = ImageFont.truetype(matplotlib.get_data_path() + "/fonts/ttf/DejaVuSans.ttf", 13); gris = (196, 196, 194)
    if noms:
        ou = 16
        for n, teinte in noms: d.rounded_rectangle((ou, 21, ou + 14, 35), 3, teinte); d.text((ou + 19, 28), n, gris, police, "lm"); ou += 19 + d.textlength(n, police) + 14
        return i.crop((0, 0, int(ou + 4), 56))
    p = np.linspace(0, len(x) - 1, 620); i.paste(Image.fromarray(np.broadcast_to(rampe(p, np.arange(len(x)), c), (14, 620, 3)).astype(np.uint8)), (30, 10))      # chaque repere a la meme place, meme si les nombres ne sont pas reguliers
    for k, v in enumerate(x): d.text((30 + 620 * k / (len(x) - 1), 40), f"{v:g}".replace(".", ",").replace("-", "−"), gris, police, "mm")
    d.text((664, 17), unite, gris, police, "lm"); return i.crop((0, 0, 720, 56))


def agrandit(a, proche=False):
    import numpy as np
    from PIL import Image
    return np.asarray(Image.fromarray(np.asarray(a, np.float32)).resize((W, H), Image.Resampling.NEAREST if proche else Image.Resampling.BOX if a.shape[1] > W else Image.Resampling.BICUBIC))


def ombre(h):
    """Le relief eclaire du nord-ouest."""
    import numpy as np
    k = np.maximum(np.sin((np.arange(H) + .5) / H * np.pi), .15)[:, None]; return np.clip(1 + ((np.roll(h, 1, 1) - np.roll(h, -1, 1)) / 2 / k * -1 - np.gradient(h, axis=0)) * np.where(h > 0, -1 / 1400, -1 / 5000), .55, 1.4)[..., None]


def cotes(h): import numpy as np; t = h > 0; return ((t != np.roll(t, 1, 1)) | (t != np.roll(t, 1, 0)))[..., None]


def relief(dossier, h): couche(dossier, "relief", rampe(h, *RELIEF) * ombre(h), h, -9000, 9000, "m", legende([-8000, -4000, -200, 0, 700, 2800, 7000], [RELIEF[1][RELIEF[0].index(x)] for x in (-8000, -4000, -200, 0, 700, 2800, 7000)], "m"))


def plaques(dossier, h, p):
    """Chaque plaque sa teinte, attribuee par son numero : elle la garde pendant tout son voyage."""
    import colorsys, numpy as np
    from PIL import Image
    teintes = np.array([colorsys.hls_to_rgb(k * .618 % 1, .36 + .1 * (k % 3), .34) for k in range(128)]) * 255; n = np.rint(p).astype(int) % 128; bord = ((n != np.roll(n, 1, 1)) | (n != np.roll(n, 1, 0)))[..., None]; bord = bord | np.roll(bord, 1, 0) | np.roll(bord, 1, 1)
    c = np.where(bord, 236, teintes[n] * np.where(h > 0, 1.45, .8)[..., None] * ombre(h)); couche(dossier, "plaques", c, h, -9000, 9000, "m", legende(noms=[("limite entre deux plaques", (236, 236, 236)), ("teinte claire : terres", (170, 128, 110)), ("teinte sombre : mers", (88, 62, 52))]))


def terrain(dossier, planete_):
    """Les cartes que ./terre vient de permettre. Rend l'altitude, a la taille des cartes."""
    import re, numpy as np
    from PIL import Image
    avant = os.getcwd(); os.chdir(planete_); sys.modules.pop("carte_terre", None); sys.path.insert(0, RACINE); import carte_terre as t; os.chdir(avant)      # carte_terre lit out/terre.bin du dossier courant
    h = agrandit(t.h); satellite = np.asarray(Image.fromarray(t.c.astype(np.uint8)).resize((W, H), Image.Resampling.LANCZOS)); couche(dossier, "satellite", satellite, h, -9000, 9000, "m", np.full((1, 1, 3), 9))
    relief(dossier, h); plaques(dossier, h, agrandit(t.pa, True)); cote = cotes(h); pluie = agrandit(t.pl); mer = (h <= 0)[..., None]
    x, c, u = TEINTES["pluie"]; couche(dossier, "pluie", np.where(cote, 12, np.where(mer, (18, 22, 30), rampe(pluie, x, c) * ombre(h))), np.where(h > 0, pluie, 0), 0, 7, u, legende(x, c, u))
    noms = re.search(r"enum Ro:unsigned char\{([\w,]+)\}", open(RACINE + "/roches.hpp", encoding="utf-8").read())[1].split(",")[:-1]; classe = np.full(256, 3); [classe.__setitem__(noms.index(n), k) for k, l in ROCHES.items() for n in l.split()]
    sol = np.fromfile(planete_ + "/out/couches.bin", np.dtype([("sol", "u1"), ("cote", "u1"), ("ep", "<u2"), ("fal", "<u2"), ("l", [("r", "u1"), ("a", "u1"), ("e", "<u2")], 8)])).reshape(2160, 4320); dessus = classe[np.where((sol["sol"] == 255) | (sol["ep"] < 10), sol["l"]["r"][..., 0], sol["sol"])]      # moins d'un metre de terre : c'est la roche qu'on voit
    k = agrandit(dessus, True).astype(int); couche(dossier, "sol", np.where(mer, (18, 24, 34), np.array([c for _, c in SOLS])[k] * ombre(h)), np.where(h > 0, k + 1, 0), 0, 255, ";".join(["Mer"] + [n for n, _ in SOLS]), legende(noms=SOLS)); return h


class Atlas:
    """La meteo, mise a plat sur les cartes."""
    def __init__(self, p, h):
        import numpy as np
        from scipy.spatial import cKDTree
        la, lo = np.meshgrid((.5 - (np.arange(H // 4) + .5) / (H // 4)) * np.pi, ((np.arange(W // 4) + .5) / (W // 4) * 2 - 1) * np.pi, indexing="ij"); d = np.stack([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)], -1); e, self.i = cKDTree(p.r).query(d, k=12)
        w = np.exp(-1.6 * (e / p.pas_h)**2); self.w = w / w.sum(-1, keepdims=True); self.est, self.nord = np.stack([-np.sin(lo), np.cos(lo), 0 * lo], -1), np.stack([-np.sin(la) * np.cos(lo), -np.sin(la) * np.sin(lo), np.cos(la)], -1); self.h, self.cote = h, cotes(h)
        self.grain = np.random.default_rng(1).random((H // 2, W // 2), np.float32)

    def lit(self, a): return agrandit((a[self.i] * self.w).sum(-1))

    def dessine(self, dossier, p):
        import numpy as np, planete
        T = p.Q[0, 0] * (p.ps / planete.P0)**(planete.RD / 1005); t = self.lit(T + .0065 * p.haut) - .0065 * np.maximum(self.h, 0) - 273.15; v = [self.lit(p.Q[2:, 0].T @ np.eye(3)[k]) for k in range(3)]; grand = lambda a: agrandit(a); est, nord = (sum(v[k] * grand(b[..., k]) for k in range(3)) for b in (self.est, self.nord)); force = np.hypot(est, nord)
        mer = self.lit(p.ps * np.exp(planete.G * p.haut / (planete.RD * (T + .00325 * p.haut)))) / 100; humide = self.lit(100 * np.clip(p.Q[1, 0] * p.ps / .622 / (610.94 * np.exp(17.625 * (T - 273.15) / (T - 30.11))), 0, 1))      # au niveau de la mer, comme sur une carte meteo ; humidite relative
        lignes = np.floor(mer / 4); ligne = ((lignes != np.roll(lignes, 1, 1)) | (lignes != np.roll(lignes, 1, 0)))[..., None]
        for nom, x, bas, haut in (("temperature", t, -80, 60), ("pression", mer, 920, 1060), ("vent", force, 0, 60), ("humidite", humide, 0, 100)):
            r, teintes, u = TEINTES[nom]; c = rampe(x, r, teintes)
            if nom == "vent": c = c * self.coule(est, nord, force)
            if nom == "pression": c = np.where(ligne, c * .62, c)
            if nom == "temperature": c = c * (.5 + .5 * ombre(np.maximum(self.h, 0)))
            couche(dossier, nom, np.where(self.cote, 12, c), x, bas, haut, u, legende(r, teintes, u))

    def coule(self, est, nord, force):
        """Des filets couches dans le sens du vent (Cabral et Leedom 1993), et des fleches pour dire de quel cote il va."""
        import numpy as np
        from PIL import Image, ImageDraw
        h, w = self.grain.shape; y0, x0 = np.mgrid[:h, :w].astype(np.float32); u, v = est[::2, ::2] / np.maximum(np.sin((np.arange(h) + .5) / h * np.pi), .15)[:, None], -nord[::2, ::2]; l = np.maximum(np.hypot(u, v), .1); u, v = u / l, v / l; somme = self.grain.copy()
        for s in (1, -1):
            x, y = x0.copy(), y0.copy()
            for _ in range(14): j, i = np.clip(y, 0, h - 1).astype(np.int32), x.astype(np.int32) % w; x += s * u[j, i]; y += s * v[j, i]; somme += self.grain[np.clip(y, 0, h - 1).astype(np.int32), x.astype(np.int32) % w]
        c = agrandit(np.clip(1 + (somme / 29 - .5) * 3.2, .55, 1.5)); i = Image.new("L", (W, H), 0); d = ImageDraw.Draw(i)
        for y in range(40, H - 24, 48):
            for x in range(24 + 24 * (y // 48 % 2), W, 48):
                if force[y, x] < 2: continue
                a = np.arctan2(-nord[y, x], est[y, x]); p = lambda r, b: (x + r * np.cos(a + b), y + r * np.sin(a + b)); d.polygon([p(9, 0), p(7, 2.5), p(7, -2.5)], fill=255)
        return np.where(np.asarray(i) > 127, 1.9, c)[..., None]


def meteo(dossier, planete_, h, suit=lambda jour: None):
    sys.path.insert(0, RACINE + "/nuages"); import planete
    p = planete.Planete(32, 6371e3, 24., planete.Releve(planete_ + "/out/terre.bin")); atlas = Atlas(p, h)
    for j in range(JOURS):
        p.avance(86400.); suit(j + 1)
        if j % 4 == 3: atlas.dessine(dossier, p)
    assert abs(p.ps).max() < 2e5, "la meteo s'est emballee"; return p


def calcule(dossier, tirage):
    """Une planete neuve, dans out_essai : l'actuelle ne bouge pas."""
    import time, numpy as np
    os.makedirs(ESSAI + "/out", exist_ok=True); os.makedirs(dossier, exist_ok=True); [os.remove(f"{dossier}/{f}") for f in os.listdir(dossier) if f.endswith(".carte")]; dit(dossier, 0, "Préparation")
    if subprocess.run(["bash", "compile.sh", "planete", "terre"], cwd=RACINE).returncode: raise RuntimeError("compilation impossible, lance bash compile.sh")
    etape = ESSAI + "/out/etape.bin"; vu = 0; [os.remove(f) for f in [etape] if os.path.exists(f)]; t = subprocess.Popen([RACINE + "/planete", *tirage], cwd=ESSAI)
    while t.poll() is None:
        time.sleep(.5)
        if os.path.exists(etape) and os.path.getmtime(etape) != vu:
            vu = os.path.getmtime(etape); e = np.fromfile(etape, np.float32); h, p = (a.reshape(360, 720) for a in np.split(e[2:], 2)); h = agrandit(h); plaques(dossier, h, agrandit(p, True)); relief(dossier, h); dit(dossier, .4 * e[0] / e[1], f"Les plaques : il y a {e[1] - e[0]:.0f} millions d'années")
    if t.returncode: raise RuntimeError("le calcul des plaques s'est arrêté")
    dit(dossier, .4, "Côtes, chaînes, fleuves et climat : environ deux minutes")
    if subprocess.run([RACINE + "/terre"], cwd=ESSAI).returncode: raise RuntimeError("le calcul du relief s'est arrêté")
    dit(dossier, .8, "Les cartes du sol"); h = terrain(dossier, ESSAI); dit(dossier, .84, "La météo"); meteo(dossier, ESSAI, h, lambda j: dit(dossier, .84 + .15 * j / JOURS, f"La météo : jour {j} sur {JOURS}")); dit(dossier, 1, "Planète prête")


def garde(dossier):
    """La planete du menu devient celle de la visite."""
    manque = [f for f in SORTIES if not os.path.exists(f"{ESSAI}/out/{f}.bin")]
    if manque: raise RuntimeError("aucune planète à garder, génère-la d'abord")
    os.makedirs(RACINE + "/out", exist_ok=True); note = "/out/reglages.txt"
    if os.path.exists(RACINE + note): os.remove(RACINE + note)
    for f in [*(s + ".bin" for s in SORTIES), "journal.csv", "reglages.txt"]:
        if os.path.exists(f"{ESSAI}/out/{f}"): os.replace(f"{ESSAI}/out/{f}", f"{RACINE}/out/{f}")
    dit(dossier, 1, "Gardée. Pour la visiter : ferme Unreal, puis python3 nuages/unreal/visite.py")


def cree_carte():
    """Dans l'editeur : une carte vide, dont le jeu ouvre le menu."""
    import unreal
    if not hasattr(unreal, "NuagesGeneration"): raise RuntimeError("plugin trop ancien : lance python3 nuages/unreal/installe.py")
    niveaux, carte = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem), "/Game/Nuages/Generation"
    if not (niveaux.load_level(carte) if unreal.EditorAssetLibrary.does_asset_exist(carte) else niveaux.new_level(carte)): raise RuntimeError("carte non creee")
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings().set_editor_property("default_game_mode", unreal.NuagesJeuGeneration)
    if not niveaux.save_current_level(): raise RuntimeError("carte non enregistree")
    unreal.log("GENERATION prete")


def main():
    sys.path.insert(0, ICI); import installe
    projet, ue = installe.projet_et_moteur([a for a in sys.argv[1:] if not a.startswith("--")]); editeur = f"{ue}/Engine/Binaries/Linux/UnrealEditor"
    if ICI not in open(projet, encoding="utf-8-sig").read(): sys.exit("Lance d'abord : python3 nuages/unreal/installe.py")
    os.makedirs(DOSSIER, exist_ok=True); ecrit(DOSSIER + "/lance.txt", f"{sys.executable}|{os.path.abspath(__file__)}".encode("utf-8"))
    if not os.path.exists(DOSSIER + "/satellite.carte") and all(os.path.exists(f"{RACINE}/out/{f}.bin") for f in SORTIES): print("\n== Cartes de la planete actuelle (une minute)", flush=True); meteo(DOSSIER, RACINE, terrain(DOSSIER, RACINE), lambda j: print(f"jour {j} sur {JOURS}", flush=True)); dit(DOSSIER, 1, "Ta planète actuelle")
    carte = os.path.join(os.path.dirname(projet), "Content/Nuages/Generation.umap"); avant = os.path.getmtime(carte) if os.path.exists(carte) else 0
    os.environ["NUAGES_GENERATION"] = "1"; installe.lance("Creation de la carte Generation (Unreal s'ouvre puis se referme)", editeur, projet, f"-ExecutePythonScript={ICI}/genere.py", "-stdout", "-FullStdOutLogOutput", "-nosplash")
    if not os.path.exists(carte) or os.path.getmtime(carte) == avant: sys.exit("La carte n'a pas ete creee. Envoie-moi les lignes contenant « Python » ci-dessus.")
    print("\n== Ouverture d'Unreal : appuie sur Play (Alt+P). Le menu s'ouvre tout seul.", flush=True); del os.environ["NUAGES_GENERATION"]
    subprocess.Popen([editeur, projet, "/Game/Nuages/Generation"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)


if __name__ == "__main__" or "NUAGES_GENERATION" in os.environ:
    if "NUAGES_GENERATION" in os.environ: cree_carte()      # nous sommes dans Unreal
    elif sys.argv[1:2] in (["--calcule"], ["--garde"]):
        try: calcule(sys.argv[2], sys.argv[3:]) if sys.argv[1] == "--calcule" else garde(sys.argv[2])
        except Exception as e: dit(sys.argv[2], -1, str(e) or type(e).__name__); raise
    else: main()
