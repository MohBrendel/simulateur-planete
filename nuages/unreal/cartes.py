"""Lance par installe.py dans l'editeur : refait les trois parties du jeu, l'accueil (Generation), le simulateur de nuages (Ciel) et la visite (Visite)."""
import os, sys, unreal
ICI = os.environ.pop("NUAGES_ICI"); sys.path.insert(0, ICI)


def accueil():
    """Une carte vide, dont le jeu ouvre le menu."""
    niveaux, carte = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem), "/Game/Nuages/Generation"
    if not (niveaux.load_level(carte) if unreal.EditorAssetLibrary.does_asset_exist(carte) else niveaux.new_level(carte)): raise RuntimeError("carte Generation non creee")
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings().set_editor_property("default_game_mode", unreal.NuagesJeuGeneration)
    if not niveaux.save_current_level(): raise RuntimeError("carte Generation non enregistree")


exec(compile(open(ICI + "/scene.py", encoding="utf-8").read(), "scene.py", "exec"), {"__name__": "scene"})
import visite; visite.cree_carte(); accueil(); open(os.environ["NUAGES_MARQUE"], "w").write(os.environ["NUAGES_VERSION"]); unreal.log("NUAGES les trois cartes sont pretes")      # la marque : tout est alle au bout
