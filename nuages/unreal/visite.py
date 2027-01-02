#!/usr/bin/env python3
"""La visite de la planete, de l'espace jusqu'au sol, a l'echelle reelle : ce qu'elle lit, et sa carte Unreal (installe.py la cree).

  python3 nuages/unreal/visite.py            prepare la planete de out/ : glaces, relief, meteo. Le bouton « Preparer la visite » fait la meme chose
  python3 nuages/unreal/visite.py --neuf     refait le relief a 5 km
La meteo, elle, vient de vie.py, et avance pendant que l'on joue"""
import os, shutil, sys
ICI = os.path.dirname(os.path.abspath(__file__)); RACINE = os.path.dirname(os.path.dirname(ICI)); FILMS = ("Nue", "Vent", "ZNue", "ZVent")      # les deux derniers, la region detaillee de globe.py, restent vides ici


FILM = """float3 v = WP - Oeil; float l = length(v); v /= l; float3 d = v.x*Est + v.y*Sud + v.z*Dessus; float pixel = max(length(ddx(d)), length(ddy(d))), heure = Heure; ZONE z.Centre = ZCentre; z.Est = ZEst; z.Nord = cross(ZCentre, ZEst);
return GlobeCouches(Nue, NueSampler, Vent, VentSampler, ZNue, ZNueSampler, ZVent, ZVentSampler, Br, BrSampler, f, z, normalize(Ou), Alt, d, GlobeTourne(normalize(Soleil), 0.), pixel, Fond/Prof*l/1e5, Local);"""      # Fond : ce qu'il y a derriere ; les longueurs de Globe.ush sont en km


def images_vides(outils):
    """Dans l'editeur : de quoi poser dans une matiere une image que le jeu remplacera au depart. Deux images noires en tiennent lieu."""
    import globe, struct, tempfile, unreal, zlib
    morceau = lambda n, d: struct.pack(">I", len(d)) + n + d + struct.pack(">I", zlib.crc32(n + d)); png = b"\x89PNG\r\n\x1a\n" + morceau(b"IHDR", struct.pack(">2I5B", 4, 4, 8, 6, 0, 0, 0)) + morceau(b"IDAT", zlib.compress((b"\0" + b"\0\0\0\xff" * 4) * 4)) + morceau(b"IEND", b"")      # noir, 4 x 4 : le Python de l'editeur n'a pas PIL
    with tempfile.TemporaryDirectory() as d: [open(f"{d}/T_Vide_{i}.png", "wb").write(png) for i in (0, 1)]; vide = globe.importe_film(unreal, outils, "T_Vide", ["T_Vide_0", "T_Vide_1"], d)
    def pose(noeud, nom, y): e = noeud(unreal.MaterialExpressionTextureObjectParameter, y); [e.set_editor_property(k, v) for k, v in dict(parameter_name=nom, texture=vide, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR).items()]; return e
    return pose


def cree_film(outils, bruit, image):
    """Dans l'editeur : les nuages de la meteo, vus de haut et jusqu'a l'horizon. Les images viennent de la planete visitee : Visite.cpp les lit au depart."""
    import unreal, vie; dessin, nombre = outils["dessin"], outils["nombre"]
    m = outils["actif"]("M_Film", unreal.Material, unreal.MaterialFactoryNew()); dessin.delete_all_material_expressions(m); noeud = lambda classe, y, x=-800: dessin.create_material_expression(m, classe, x, y)
    for k, v in dict(blend_mode=unreal.BlendMode.BLEND_ALPHA_COMPOSITE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, disable_depth_test=True).items(): m.set_editor_property(k, v)
    outils["regle"](m, use_translucency_vertex_fog=False)          # l'air devant ces nuages est compte dans Globe.ush
    e = {"WP": noeud(unreal.MaterialExpressionWorldPosition, 0), "Oeil": noeud(unreal.MaterialExpressionCameraPositionWS, 80), "Fond": noeud(unreal.MaterialExpressionSceneDepth, 160), "Prof": noeud(unreal.MaterialExpressionPixelDepth, 240), "Alt": nombre(noeud, "Alt", 320, 9000.), "Heure": nombre(noeud, "Heure", 380, 0.), "Local": nombre(noeud, "Local", 440, 0.), "Br": outils["image"](noeud, bruit, 500)}
    e |= {k: outils["couleur"](noeud, k, 600 + 200 * i, v) for i, (k, v) in enumerate(dict(Ou=(1, 0, 0), ZCentre=(1, 0, 0), ZEst=(0, 1, 0), Est=(0, 1, 0), Sud=(0, 0, -1), Dessus=(1, 0, 0), Soleil=(1, 0, 0)).items())} | {k: image(noeud, k, 2100 + 100 * i) for i, k in enumerate(FILMS)}
    c = outils["calcule"](noeud, FILM.replace("ZONE", f"FGlobeFilm f; f.Temps = heure/{vie.PAS}.; f.Images = {vie.FILM}.; f.Duree = {vie.PAS * 3600}.; FGlobeZone z; "), unreal.CustomMaterialOutputType.CMOT_FLOAT4, 300, e, ["/Plugin/Nuages/Globe.ush"]); outils["branche"](noeud, c, unreal.MaterialProperty.MP_EMISSIVE_COLOR, unreal.MaterialProperty.MP_OPACITY); dessin.recompile_material(m); outils["actifs"].save_loaded_asset(m); return m


def cree_terrain(outils, image):
    """Dans l'editeur : la matiere du sol. Ses images viennent de sols.py, lues au depart par Terrain.cpp ; sans elles, Fin reste a 0 et le sol n'a que ses couleurs."""
    import unreal
    dessin, P, F = outils["dessin"], unreal.MaterialProperty, unreal.CustomMaterialOutputType; m = outils["actif"]("M_Terrain", unreal.Material, unreal.MaterialFactoryNew()); dessin.delete_all_material_expressions(m); noeud = lambda classe, y, x=-800: dessin.create_material_expression(m, classe, x, y)
    def uv(k, y): e = noeud(unreal.MaterialExpressionTextureCoordinate, y); e.set_editor_property("coordinate_index", k); return e
    outils["regle"](m, two_sided=True, tangent_space_normal=False)
    e = {"Ton": image(noeud, "Ton", 0), "Pente": image(noeud, "Pente", 200), "Photo": image(noeud, "Teinte", 300), "WP": noeud(unreal.MaterialExpressionWorldPosition, 400), "Oeil": noeud(unreal.MaterialExpressionCameraPositionWS, 480), "N": noeud(unreal.MaterialExpressionVertexNormalWS, 560), "Teinte": noeud(unreal.MaterialExpressionVertexColor, 640), "Bleu": (noeud(unreal.MaterialExpressionVertexColor, 700), "A"), "A": uv(0, 800), "B": uv(1, 880), "D": uv(2, 960), "Roche": uv(3, 1040), "Fin": outils["nombre"](noeud, "Fin", 1120, 0.)}
    code = "FTerrain t = TerrainMatiere(Ton, TonSampler, Pente, PenteSampler, Photo, PhotoSampler, WP/100., (Oeil - WP)/100., N, Teinte.rgb, A, B, D, float3(Roche, Bleu), Fin); return "; couleur, normale = (outils["calcule"](noeud, code + rend, sortie, y, e, ["/Plugin/Nuages/Terrain.ush"]) for rend, sortie, y in (("float4(t.Teinte, t.Rugueux);", F.CMOT_FLOAT4, 200), ("t.Normale;", F.CMOT_FLOAT3, 600)))
    outils["branche"](noeud, couleur, P.MP_BASE_COLOR, P.MP_ROUGHNESS)
    if not dessin.connect_material_property(normale, "", P.MP_NORMAL): raise RuntimeError("relief du sol non branche")
    dessin.recompile_material(m); outils["actifs"].save_loaded_asset(m); return m


def cree_mer(outils, bruit):
    """Dans l'editeur : l'eau. Unreal dessine sa transparence (Single Layer Water) : il lit le fond derriere elle et compte la lumiere absorbee en route. Coefficients par centimetre."""
    import unreal
    dessin, P, F = outils["dessin"], unreal.MaterialProperty, unreal.CustomMaterialOutputType; m = outils["actif"]("M_Mer", unreal.Material, unreal.MaterialFactoryNew()); dessin.delete_all_material_expressions(m); noeud = lambda classe, y, x=-800: dessin.create_material_expression(m, classe, x, y)
    outils["regle"](m, shading_model=unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER, two_sided=True, tangent_space_normal=False)
    e = {"Br": outils["image"](noeud, bruit, 0), "WP": noeud(unreal.MaterialExpressionWorldPosition, 200), "Oeil": noeud(unreal.MaterialExpressionCameraPositionWS, 280), "N": noeud(unreal.MaterialExpressionVertexNormalWS, 360), "E": noeud(unreal.MaterialExpressionTextureCoordinate, 440), "D": noeud(unreal.MaterialExpressionTextureCoordinate, 480), "Vent": outils["couleur"](noeud, "Vent", 520, (1, 0, 5)), "Glisse": outils["couleur"](noeud, "Glisse", 600), "Risee": outils["couleur"](noeud, "Risee", 640), "Temps": outils["nombre"](noeud, "Temps", 700, 0.)}
    e["D"].set_editor_property("coordinate_index", 1); trains = {f"T{i}": outils["couleur"](noeud, f"T{i}", 200 * i) for i in range(12)} | {f"F{i}": outils["couleur"](noeud, f"F{i}", 200 * i) for i in range(4)}      # T : onde et force de chaque train ; F : leurs phases, trois par trois ; C : les vagues courtes
    courtes = {f"C{i}": outils["couleur"](noeud, f"C{i}", 200 * i + 100) for i in range(4)}
    lit = "float4 T[12] = {" + ", ".join(f"float4(T{i}.xyz, F{i // 3}.{'xyz'[i % 3]})" for i in range(12)) + "}; "
    code = lit + "float C[12] = {" + ", ".join(f"C{i // 3}.{'xyz'[i % 3]}" for i in range(12)) + "}; float3 v = (Oeil - WP)/100.; float d = length(v); FMer r = MerVue(Br, BrSampler, T, WP.xy/100., d, abs(dot(v, N))/max(d, .01), N, E, D, Vent.xyz, Glisse.xyz, Risee.xyz, C, Temps); return "; une = lambda rend, sortie, y, **plus: outils["calcule"](noeud, code + rend, sortie, y, {**e, **trains, **courtes, **plus}, ["/Plugin/Nuages/Mer.ush"])
    vue = une("float4(r.Ecume.xxx*.8, r.Rugueux);", F.CMOT_FLOAT4, 0); outils["branche"](noeud, vue, P.MP_BASE_COLOR, P.MP_ROUGHNESS)
    monte = outils["calcule"](noeud, lit + "return float3(0., 0., (E.y > 0. ? 0. : 100.)*Houle(T, WP.x/100., WP.y/100., E.x, D.x, D.y, length(Oeil - WP)/12800.).x);", F.CMOT_FLOAT3, 900, {k: e[k] for k in ("WP", "Oeil", "E", "D")} | trains, ["/Plugin/Nuages/Houle.ush"])      # un carre de sol a 64 mailles et deux fois son cote de recul
    if not all(dessin.connect_material_property(a, "", p) for a, p in ((une("r.Normale;", F.CMOT_FLOAT3, 300), P.MP_NORMAL), (une("r.Ecume;", F.CMOT_FLOAT1, 600), P.MP_OPACITY), (monte, P.MP_WORLD_POSITION_OFFSET))): raise RuntimeError("M_Mer non branchee")
    # Eau pure : Pope et Fry 1997. Ce qu'elle porte est regle a l'oeil (plancton, sable souleve par les vagues au bord de la mer), ou sur des photos de lacs du Perdiguere : claire au bord, bleu-vert au large, a cause de la farine de roche
    corps = noeud(unreal.MaterialExpressionSingleLayerWaterMaterialOutput, 1200, 0)
    for nom, rend, y in (("ScatteringCoefficients", "return lerp(float3(.004, .007, .009)*(1. + 4.*exp(-max(E.x, 0.)/2.)), float3(.020, .040, .035), E.y)/100.;", 1200), ("AbsorptionCoefficients", "return (float3(.340, .062, .020) + lerp(float3(.01, .012, .03), float3(.03, .025, .035), E.y))/100.;", 1400)):
        if not dessin.connect_material_expressions(outils["calcule"](noeud, rend, F.CMOT_FLOAT3, y, {"E": e["E"]}), "", corps, nom): raise RuntimeError("transparence de l'eau non branchee : " + nom)
    dessin.recompile_material(m); outils["actifs"].save_loaded_asset(m); return m


def cree_carte():
    """Dans l'editeur : les deux matieres, le soleil, l'air, l'acteur qui pose le sol et celui qui fait les nuages."""
    import unreal
    sys.path.insert(0, ICI)
    if not hasattr(unreal, "NuagesVisite"): raise RuntimeError("plugin trop ancien : lance python3 nuages/unreal/installe.py")
    outils = {"unreal": unreal}; exec(open(ICI + "/scene.py", encoding="utf-8").read().rsplit("\n\ncree_carte(", 1)[0], outils); actif, regle, dessin, actifs, niveaux, acteurs, DOSSIER = (outils[k] for k in "actif regle dessin actifs niveaux acteurs DOSSIER".split())
    image = images_vides(outils); terrain = cree_terrain(outils, image)
    carte = DOSSIER + "/Visite"
    if actifs.does_asset_exist(carte): niveaux.load_level(carte); [acteurs.destroy_actor(a) for a in acteurs.get_all_level_actors()]
    else: niveaux.new_level(carte)
    pose = lambda classe, x=0., y=0., z=0., **r: acteurs.spawn_actor_from_class(classe, unreal.Vector(x, y, z), unreal.Rotator(**r)); mobile = unreal.ComponentMobility.MOVABLE
    t = pose(unreal.NuagesTerrain); t.set_editor_property("matiere_sol", terrain)
    *matieres_, images = outils["cree_materiau"](); t.set_editor_property("matiere_eau", cree_mer(outils, images["Bruit"])); n = outils["nuages"](pose, unreal.NuagesVisite, *matieres_, images); n.set_editor_property("matiere_film", cree_film(outils, images["Bruit"], image))
    outils["lumieres"](pose, cast_shadows=True, dynamic_shadow_distance_movable_light=500000., dynamic_shadow_cascades=4, cascade_distribution_exponent=5., contact_shadow_length=.01, shadow_bias=.8, shadow_slope_bias=.9, per_pixel_atmosphere_transmittance=True); outils["regle_vue"](pose, local_exposure_shadow_contrast_scale=.7)      # Visite.cpp tourne le soleil autour de la planete. Par pixel : de l'orbite, le soleil se couche sur l'horizon de chaque lieu, pas sur celui de l'oeil. Quatre ombres de plus en plus larges, la premiere sur une trentaine de metres : trois centimetres par point au pied. Biais plus forts que d'origine (.5) : au ras du soleil, chaque triangle incline de l'autre cote s'assombrissait
    regle(pose(unreal.SkyAtmosphere).get_component_by_class(unreal.SkyAtmosphereComponent), mobility=mobile, bottom_radius=6371.)      # le haut de la planete est l'origine du monde : justement l'ancrage
    regle(pose(unreal.SkyLight).get_component_by_class(unreal.SkyLightComponent), mobility=mobile, real_time_capture=True, lower_hemisphere_is_black=False); pose(unreal.PlayerStart)      # le sol eclaire aussi par en dessous : noir par defaut, il rendait les parois a l'ombre toutes noires
    regle(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings(), default_game_mode=unreal.NuagesJeuVisite)
    if not niveaux.save_current_level(): raise RuntimeError("carte non enregistree")
    unreal.log("VISITE prete")


def prepare(donnees=ICI + "/Nuages/Donnees", dit=lambda part, texte: print(texte, flush=True), neuf=False):
    """Tout ce que la visite lit, pour la planete de out/. Ce qui est deja calcule est garde. Rien ne demande Unreal."""
    import subprocess, threading
    sys.path.insert(0, ICI); import globe, vie; terre, relief, sol = RACINE + "/out/terre.bin", RACINE + "/out/sol.bin", donnees + "/sol.bin"; vieux = lambda f, source: not os.path.exists(f) or os.path.getmtime(f) < os.path.getmtime(source)
    if not all(os.path.exists(f"{RACINE}/out/{f}.bin") for f in ("terre", "couches", "vent")): raise RuntimeError("aucune planète, génère-la d'abord")
    def lance(quoi, *commande):
        if subprocess.run(commande, cwd=RACINE).returncode: raise RuntimeError(quoi + " : le calcul s'est arrêté")
    os.makedirs(donnees, exist_ok=True); dit(0, "Préparation"); globe.compile_("poles", "meso")
    def meteo():
        try: vie.Vie(donnees, dit=lambda part, texte: suit(1, part, texte))
        except BaseException as e: rate.append(e)
    def suit(qui, part, texte): ou[qui] = part; dit(.4 * ou[1] + .6 * ou[0], texte)
    ou, rate = [0., 0.], []; fil = threading.Thread(target=meteo); fil.start()      # la meteo ne lit que la carte : elle se calcule pendant le relief
    if any(vieux(f"{RACINE}/out/pole_{p}.bin", terre) for p in ("nord", "sud")): suit(0, .01, "Les glaces des pôles : trois minutes"); lance("glaces des pôles", "./poles")
    if neuf or vieux(relief, terre) or open(relief, "rb").read(4) != b"SOL2": suit(0, .45, "Le relief de toute la planète à 5 km : une à cinq minutes"); lance("relief", sys.executable, "sol.py", "out/sol.tmp"); os.replace(RACINE + "/out/sol.tmp", relief)      # jamais un fichier a moitie ecrit
    ou[0] = 1.; fil.join()
    if rate: raise RuntimeError(f"la météo s'est arrêtée : {rate[0]}")
    if vieux(sol, relief): shutil.copyfile(relief, sol + ".tmp"); os.replace(sol + ".tmp", sol)


if __name__ == "__main__": import genere; genere.visite(genere.DOSSIER, "--neuf" in sys.argv)
