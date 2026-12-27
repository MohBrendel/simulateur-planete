#!/usr/bin/env python3
"""Visiter la planete, de l'espace jusqu'au sol, a l'echelle reelle. Cree puis ouvre la carte /Game/Nuages/Visite.

  python3 nuages/unreal/visite.py [chemin/Nuage.uproject]      a la racine, apres ./planete 8, ./terre, ./poles et installe.py
  python3 nuages/unreal/visite.py --neuf                       recalcule le relief a 5 km (quelques minutes)"""
import os, shutil, sys
ICI = os.path.dirname(os.path.abspath(__file__)); RACINE = os.path.dirname(os.path.dirname(ICI)); SOL = ICI + "/Nuages/Donnees/sol.bin"


def cree_carte():
    """Dans l'editeur : les deux matieres, le soleil, l'air, et l'acteur qui pose le sol."""
    import unreal
    if not hasattr(unreal, "NuagesTerrain"): raise RuntimeError("plugin trop ancien : lance python3 nuages/unreal/installe.py")
    outils = {"unreal": unreal}; exec(open(ICI + "/scene.py", encoding="utf-8").read().rsplit("\n\ncree_carte(", 1)[0], outils); actif, regle, dessin, actifs, niveaux, acteurs, DOSSIER = (outils[k] for k in "actif regle dessin actifs niveaux acteurs DOSSIER".split())
    P = unreal.MaterialProperty; matieres = []
    for nom, rugueux, eclat in (("M_Terrain", .95, .2), ("M_Mer", .12, .5)):
        m = actif(nom, unreal.Material, unreal.MaterialFactoryNew()); dessin.delete_all_material_expressions(m); m.set_editor_property("two_sided", True); noeud = lambda classe, y, x=-800: dessin.create_material_expression(m, classe, x, y)
        code = "return TerrainCouleur(Teinte.rgb, UV, Loin/100.);" if nom == "M_Terrain" else "return pow(max(Teinte.rgb, 0.), 2.2)*.65;"
        c = outils["calcule"](noeud, code, unreal.CustomMaterialOutputType.CMOT_FLOAT3, 0, {"Teinte": noeud(unreal.MaterialExpressionVertexColor, 0), "UV": noeud(unreal.MaterialExpressionTextureCoordinate, 150), "Loin": noeud(unreal.MaterialExpressionPixelDepth, 300)}, ["/Plugin/Nuages/Terrain.ush"])
        r, s = (outils["nombre"](noeud, k, y, v) for k, y, v in (("Rugueux", 450, rugueux), ("Eclat", 550, eclat)))
        if not all(dessin.connect_material_property(e, "", p) for e, p in ((c, P.MP_BASE_COLOR), (r, P.MP_ROUGHNESS), (s, P.MP_SPECULAR))): raise RuntimeError(nom + " non branchee")
        dessin.recompile_material(m); actifs.save_loaded_asset(m); matieres.append(m)
    carte = DOSSIER + "/Visite"
    if actifs.does_asset_exist(carte): niveaux.load_level(carte); [acteurs.destroy_actor(a) for a in acteurs.get_all_level_actors()]
    else: niveaux.new_level(carte)
    pose = lambda classe, tourne=(0, 0, 0): acteurs.spawn_actor_from_class(classe, unreal.Vector(0, 0, 0), unreal.Rotator(*tourne)); mobile = unreal.ComponentMobility.MOVABLE
    t = pose(unreal.NuagesTerrain); t.set_editor_property("matiere_sol", matieres[0]); t.set_editor_property("matiere_eau", matieres[1])
    regle(pose(unreal.DirectionalLight, (0, -35, -60)).get_component_by_class(unreal.DirectionalLightComponent), mobility=mobile, intensity=10., atmosphere_sun_light=True, dynamic_shadow_distance_movable_light=500000.)      # Rotator : roulis, tangage, lacet. shortcut: le soleil suit le visiteur, il ne tourne pas encore autour de la planete ; a brancher avec l'heure du globe
    regle(pose(unreal.SkyAtmosphere).get_component_by_class(unreal.SkyAtmosphereComponent), mobility=mobile, bottom_radius=6371.)      # le haut de la planete est l'origine du monde : justement l'ancrage
    regle(pose(unreal.SkyLight).get_component_by_class(unreal.SkyLightComponent), mobility=mobile, real_time_capture=True); pose(unreal.PlayerStart)
    regle(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings(), default_game_mode=unreal.NuagesJeuVisite)
    if not niveaux.save_current_level(): raise RuntimeError("carte non enregistree")
    unreal.log("VISITE prete")


def main():
    import subprocess
    sys.path.insert(0, ICI); import installe
    projet, ue = installe.projet_et_moteur([a for a in sys.argv[1:] if not a.startswith("--")]); editeur = f"{ue}/Engine/Binaries/Linux/UnrealEditor"
    if ICI not in open(projet, encoding="utf-8-sig").read(): sys.exit("Lance d'abord : python3 nuages/unreal/installe.py")
    terre, relief = RACINE + "/out/terre.bin", RACINE + "/out/sol.bin"
    if not all(os.path.exists(f"{RACINE}/{f}") for f in ("out/terre.bin", "out/couches.bin", "out/vent.bin", "meso")): sys.exit("Lance d'abord, a la racine : bash compile.sh && ./planete 8 && ./terre && ./poles")
    if "--neuf" in sys.argv or not os.path.exists(relief) or os.path.getmtime(relief) < os.path.getmtime(terre):
        print("\n== Relief de toute la planete a 5 km (une a cinq minutes)", flush=True)
        if subprocess.run([sys.executable, "sol.py", "out/sol.tmp"], cwd=RACINE).returncode: sys.exit("Le relief n'a pas ete calcule. Envoie-moi les lignes ci-dessus.")
        os.replace(RACINE + "/out/sol.tmp", relief)      # jamais un fichier a moitie ecrit
    if not os.path.exists(SOL) or os.path.getmtime(SOL) < os.path.getmtime(relief): os.makedirs(os.path.dirname(SOL), exist_ok=True); shutil.copyfile(relief, SOL)
    carte = os.path.join(os.path.dirname(projet), "Content/Nuages/Visite.umap"); avant = os.path.getmtime(carte) if os.path.exists(carte) else 0
    os.environ["NUAGES_VISITE"] = "1"; installe.lance("Creation de la carte Visite (Unreal s'ouvre puis se referme)", editeur, projet, f"-ExecutePythonScript={ICI}/visite.py", "-stdout", "-FullStdOutLogOutput", "-nosplash")
    if not os.path.exists(carte) or os.path.getmtime(carte) == avant: sys.exit("La carte n'a pas ete creee. Envoie-moi les lignes contenant « Python » ci-dessus.")
    print("\n== Ouverture d'Unreal : appuie sur Play (Alt+P). ZQSD et souris pour voler, E et A pour monter et descendre, Maj pour aller quatre fois plus vite. Descends jusqu'au sol : tu marches. Echap pour quitter.", flush=True); del os.environ["NUAGES_VISITE"]
    subprocess.Popen([editeur, projet, "/Game/Nuages/Visite"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)


if __name__ == "__main__" or "NUAGES_VISITE" in os.environ:
    if "NUAGES_VISITE" in os.environ: cree_carte()      # nous sommes dans Unreal
    else: main()
