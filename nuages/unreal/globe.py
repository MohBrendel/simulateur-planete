#!/usr/bin/env python3
"""La planete entiere vue de l'espace, dans Unreal : relief et climat de out/terre.bin, nuages de la meteo affines par le vent.
Avant : ./planete 8 && ./terre a la racine, et unreal/installe.py une fois.

  python3 nuages/unreal/globe.py                       calcule la meteo, cree la carte Nuages/Globe et l'ouvre. ZQSD pour voler
  python3 nuages/unreal/globe.py chemin/Nuage.uproject autre projet
  python3 nuages/unreal/globe.py --apercu              sans Unreal : dessine le globe dans nuages/rendu/globe.png
  python3 nuages/unreal/globe.py --neuf                refait la meteo (elle est gardee dans nuages/rendu)

Unreal lance aussi ce fichier, pour creer la carte."""
import os, sys
ICI = os.environ.get("NUAGES_ICI") or os.path.dirname(os.path.abspath(__file__)); RACINE = os.path.dirname(os.path.dirname(ICI)); RENDU = os.path.join(RACINE, "nuages/rendu")
IMAGES = ("Sol", "Pente", "Nue"); ECLAT = 1.1; SOLEIL = (-35., 15.)          # longitude et latitude ou le soleil est au zenith


def meteo(neuf, large=32, fin=96):
    """Vingt jours en mailles de 290 km, puis quatre en mailles de 96 km, puis les nuages affines."""
    import numpy as np, planete, affine
    chemin = os.path.join(RENDU, "globe.npz"); terrain = planete.Releve(os.path.join(RACINE, "out/terre.bin"))
    if not neuf and os.path.exists(chemin):
        d = np.load(chemin)
        if str(d["nom"]) == terrain.nom: return d["nues"], d["froid"]
    monde = lambda n: planete.Planete(n, 6371e3, 24., terrain); p = monde(large)
    for j in range(20): p.avance(86400.); print(f"meteo : jour {j + 1} sur 24", flush=True)
    f = monde(fin); resserre(p, f)
    for j in range(3): f.avance(86400.); print(f"meteo : jour {j + 21} sur 24", flush=True)
    passe = affine.vit(f); print("nuages affines (quelques minutes)", flush=True); nues, c = affine.affine(f, passe, 2048); froid = c.lit(f.Ts).reshape(2048, 4096)
    os.makedirs(RENDU, exist_ok=True); np.savez(chemin, nom=terrain.nom, nues=nues, froid=froid); return nues, froid


def resserre(p, f):
    """Donne a la planete f, aux mailles plus fines, l'etat de la planete p."""
    import numpy as np
    from scipy.spatial import cKDTree
    w, i = cKDTree(p.r).query(f.r, k=8); w = np.exp(-1.1 * w**2 * p.C / (4 * np.pi)); w /= w.sum(1, keepdims=True); lit = lambda a: (a[..., i] * w).sum(-1); g = 9.81 / (287 * 280)
    f.ps[:] = lit(p.ps * np.exp(p.haut * g)) * np.exp(-f.haut * g); f.Q[:] = lit(p.Q); f.Q[2:] -= np.einsum("ikc,ci->kc", f.Q[2:], f.r) * f.r.T[:, None]; f.t = p.t
    f.Ts[:] = lit(p.Ts + .0065 * p.haut) - .0065 * f.haut; f.fond[:] = lit(p.fond); f.sol[:] = lit(p.sol) * (f.terre > .5); f.etages[:] = lit(p.etages); f.eaux[:] = lit(p.eaux); f.courants.vent[:] = lit(p.courants.vent) * f.courants.eau; f.courants.poids = p.courants.poids


def images(neuf=False):
    """Trois images de 4096 x 2048. Sol : couleur (racine) et part de mer. Pente : vers l'est et le nord. Nue : nuages bas, moyens, hauts."""
    import cv2, numpy as np
    os.chdir(RACINE); [sys.path.insert(0, d) for d in (RACINE, os.path.join(RACINE, "nuages"))]; nues, froid = meteo(neuf); import carte_terre as t
    taille = lambda a: cv2.resize(a.astype(np.float32), (4096, 2048), interpolation=cv2.INTER_AREA); sol = taille((t.c / t.o[..., None]) / 255)**2.2; mer = taille((t.h <= 0) | (t.eau & (t.tp > -12)))
    sol *= (.65 - .4 * mer)[..., None]      # couleurs de carte ramenees a ce que renvoient un vrai desert (40 %) et une vraie mer (5 %)
    glace = np.clip((271.6 - froid) / 1.2, 0, 1) * (taille(t.h) <= 0); sol = sol * (1 - glace[..., None]) + np.array([.62, .68, .72]) * glace[..., None]; mer = mer * (1 - glace); h = np.maximum(taille(t.h), 0)
    est = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2 / 9772 / np.maximum(np.sin((np.arange(2048) + .5) / 2048 * np.pi), .1)[:, None]; nord = -np.gradient(h, axis=0) / 9772; code = lambda a: np.sign(a) * np.sqrt(np.clip(abs(a) * 2, 0, 1)) / 2 + .5
    os.makedirs(RENDU, exist_ok=True); liste = [np.dstack([np.sqrt(np.clip(sol, 0, 1)), np.maximum(mer, 1 / 255)]), np.dstack([code(est), code(nord), 0 * h, 0 * h + 1]), np.dstack([*nues, 0 * h + 1])]
    # jamais 0 dans le canal alpha : a l'import, Unreal repeint les pixels transparents
    for nom, a in zip(IMAGES, liste): cv2.imwrite(f"{RENDU}/T_Globe{nom}.png", (np.clip(a, 0, 1)[..., [2, 1, 0, 3]] * 255 + .5).astype(np.uint8))
    return liste


def soleil(lon, lat): from math import cos, radians, sin; a, b = radians(lon), radians(lat); return cos(b) * cos(a), cos(b) * sin(a), sin(b)


def apercu(n=1000):
    """Le meme dessin que dans Unreal, par la meme source Globe.ush."""
    import cv2, numpy as np
    sys.path.insert(0, os.path.join(RACINE, "nuages")); sys.path.insert(0, ICI); import carte; from apercu import glsl
    source = open(ICI + "/Nuages/Shaders/Globe.ush", encoding="utf-8").read().replace("#pragma once", ""); noms = "".join(f"Texture2D {k} : register(t{i}); SamplerState {k}S : register(s{i});\n" for i, k in enumerate(IMAGES))
    source = "#define Texture2DSampleLevel(T, S, u, l) T.SampleLevel(S, u, l)\n" + noms + "RWTexture2D<float4> Sortie : register(u3); float3 o, avant, droite, haut, s; float champ;\n" + source + "[numthreads(8, 8, 1)] void Dessine(uint3 i : SV_DispatchThreadID) { uint X, Y; Sortie.GetDimensions(X, Y); float2 u = (i.xy + .5 - .5*float2(X, Y))/Y*2.*champ; Sortie[i.xy] = GlobeVue(Sol, SolS, Pente, PenteS, Nue, NueS, o, normalize(avant + u.x*droite - u.y*haut), s, 2.*champ/Y); }"
    ctx = carte.contexte(); import re; code = glsl(source, "Dessine"); code = re.sub(r"layout\(binding = \d+, rgba32f\)", "layout(binding = 3, rgba32f)", code); p = ctx.compute_shader(code); noms = {k.split(".")[-1]: k for k in p}
    for i, k in enumerate(IMAGES):
        a = cv2.cvtColor(cv2.imread(f"{RENDU}/T_Globe{k}.png", -1), cv2.COLOR_BGRA2RGBA); t = ctx.texture((4096, 2048), 4, a.tobytes()); t.build_mipmaps(); t.repeat_y = False; t.filter = 9987, 9729; x = next(v for q, v in noms.items() if k + "S" in q.replace("SPIRV_Cross_Combined", "") and q.startswith("SPIRV")); p[x] = i; t.use(i)
    vues = []
    for lon, lat, loin, champ in ((-60., 15., 26000., .30), (60., 25., 26000., .30), (-90., -35., 9500., .55)):
        c = np.array(soleil(lon, lat)); avant = -c; droite = np.cross(avant, [0, 0, 1.]); droite /= np.linalg.norm(droite); haut = np.cross(droite, avant); sortie = ctx.texture((n, n), 4, dtype="f4"); sortie.bind_to_image(3, read=False, write=True)
        for k, v in dict(o=tuple(c * loin), avant=tuple(avant), droite=tuple(droite), haut=tuple(haut), s=soleil(lon + 35., SOLEIL[1]), champ=champ).items(): p[noms[k]] = v
        p.run((n + 7) // 8, (n + 7) // 8); ctx.finish(); a = np.frombuffer(sortie.read(), np.float32).reshape(n, n, 4)[..., :3]; assert np.isfinite(a).all() and a.max() > .1; vues.append(a)
    x = np.concatenate(vues, 1) * ECLAT; x = x * (2.51 * x + .03) / (x * (2.43 * x + .59) + .14)      # rendu de film (ACES), comme Unreal
    cv2.imwrite(f"{RENDU}/globe.png", (np.clip(x, 0, 1)**(1 / 2.2) * 255).astype(np.uint8)[..., ::-1]); print("nuages/rendu/globe.png")


def cree_carte():
    """Dans l'editeur : un grand cube autour de tout, dont le materiau trace le globe pour chaque pixel. Pas de facettes, et l'air deborde du bord."""
    import unreal
    outils = {"unreal": unreal}; exec(open(ICI + "/scene.py", encoding="utf-8").read().rsplit("\n\ncree_carte(", 1)[0], outils); actif, regle, dessin, actifs, niveaux, acteurs, DOSSIER = (outils[k] for k in "actif regle dessin actifs niveaux acteurs DOSSIER".split())      # les memes outils que la carte Ciel, sans la refaire
    textures = {}
    for nom in IMAGES:
        a = unreal.AssetImportTask(); [a.set_editor_property(k, v) for k, v in dict(filename=f"{RENDU}/T_Globe{nom}.png", destination_path=DOSSIER, destination_name="T_Globe" + nom, replace_existing=True, automated=True, save=True).items()]
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([a]); t = textures[nom] = actifs.load_asset(f"{DOSSIER}/T_Globe{nom}")
        if not t: raise RuntimeError(f"image {nom} non importee")
        t.set_editor_property("srgb", False); t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP); regle(t, address_y=unreal.TextureAddress.TA_CLAMP, never_stream=True, flip_green_channel=False); actifs.save_loaded_asset(t)
    m = actif("M_Globe", unreal.Material, unreal.MaterialFactoryNew()); dessin.delete_all_material_expressions(m); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("two_sided", True)
    noeud = lambda classe, y, x=-800: dessin.create_material_expression(m, classe, x, y); entrees = {"WP": noeud(unreal.MaterialExpressionWorldPosition, 0), "Oeil": noeud(unreal.MaterialExpressionCameraPositionWS, 80), "Soleil": outils["couleur"](noeud, "Soleil", 160, soleil(*SOLEIL)), "Eclat": outils["nombre"](noeud, "Eclat", 360, ECLAT), **{k: outils["image"](noeud, t, 450 + 100 * i) for i, (k, t) in enumerate(textures.items())}}
    # 1 cm d'Unreal = 1 km. Unreal compte y vers la droite : on le retourne, sinon les continents sont vus dans un miroir
    code = "float3 f = float3(1., -1., 1.), d = normalize(WP - Oeil); float pixel = max(length(ddx(d)), length(ddy(d))); return Eclat*GlobeVue(Sol, SolSampler, Pente, PenteSampler, Nue, NueSampler, Oeil*f, d*f, normalize(Soleil), pixel).rgb;"
    c = outils["calcule"](noeud, code, unreal.CustomMaterialOutputType.CMOT_FLOAT3, 300, entrees, ["/Plugin/Nuages/Globe.ush"])
    if not dessin.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR): raise RuntimeError("globe non branche")
    dessin.recompile_material(m); actifs.save_loaded_asset(m); carte = DOSSIER + "/Globe"
    if actifs.does_asset_exist(carte): niveaux.load_level(carte); [acteurs.destroy_actor(a) for a in acteurs.get_all_level_actors()]
    else: niveaux.new_level(carte)
    ciel = acteurs.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0)); g = ciel.static_mesh_component; g.set_static_mesh(actifs.load_asset("/Engine/BasicShapes/Cube")); g.set_material(0, m); g.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION); regle(g, cast_shadow=False); ciel.set_actor_scale3d(unreal.Vector(4000, 4000, 4000))
    x, y, z = (15000 * v for v in soleil(SOLEIL[0] - 35, SOLEIL[1])); ou = unreal.Vector(x, -y, z); acteurs.spawn_actor_from_class(unreal.PlayerStart, ou, unreal.MathLibrary.find_look_at_rotation(ou, unreal.Vector(0, 0, 0)))
    p = acteurs.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0)); regle(p, unbound=True); r = p.get_editor_property("settings")
    for k in ("auto_exposure_min_brightness", "auto_exposure_max_brightness", "auto_exposure_bias"): regle(r, **{"override_" + k: True, k: 0.})      # lumiere fixe : le noir de l'espace ne doit pas eblouir la planete
    regle(p, settings=r); regle(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings(), default_game_mode=unreal.NuagesJeu)
    if not niveaux.save_current_level(): raise RuntimeError("carte non enregistree")
    unreal.log("GLOBE pret")


def main():
    import subprocess
    sys.path.insert(0, ICI); import installe
    choix = [a for a in sys.argv[1:] if not a.startswith("--")]; projet, ue = installe.projet_et_moteur(choix); editeur = f"{ue}/Engine/Binaries/Linux/UnrealEditor"
    if ICI not in open(projet, encoding="utf-8-sig").read(): sys.exit("Lance d'abord : python3 nuages/unreal/installe.py")
    if not os.path.exists(RACINE + "/out/terre.bin"): sys.exit("Lance d'abord, a la racine : bash compile.sh planete terre && ./planete 8 && ./terre")
    images("--neuf" in sys.argv); carte = os.path.join(os.path.dirname(projet), "Content/Nuages/Globe.umap"); avant = os.path.getmtime(carte) if os.path.exists(carte) else 0
    os.environ["NUAGES_ICI"] = ICI; installe.lance("Creation de la carte Globe (Unreal s'ouvre puis se referme)", editeur, projet, f"-ExecutePythonScript={ICI}/globe.py", "-stdout", "-FullStdOutLogOutput", "-nosplash")
    if not os.path.exists(carte) or os.path.getmtime(carte) == avant: sys.exit("La carte n'a pas ete creee. Envoie-moi les lignes contenant « Python » ci-dessus.")
    print("\n== Ouverture d'Unreal : appuie sur Play (Alt+P). ZQSD et souris pour voler, Echap pour quitter.", flush=True); subprocess.Popen([editeur, projet, "/Game/Nuages/Globe"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)


if __name__ == "__main__" or "NUAGES_ICI" in os.environ:
    if "NUAGES_ICI" in os.environ: cree_carte()                    # nous sommes dans Unreal
    elif "--apercu" in sys.argv:
        if "--neuf" in sys.argv or not os.path.exists(f"{RENDU}/T_GlobeNue.png"): images("--neuf" in sys.argv)
        apercu()
    else: main()
