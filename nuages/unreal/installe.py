#!/usr/bin/env python3
"""Installe le plugin dans ton projet Unreal, le compile, prepare les trois cartes (accueil, nuages, visite) et ouvre l'editeur sur l'accueil. Ferme Unreal avant.

  python3 unreal/installe.py                              projet et moteur aux endroits habituels
  python3 unreal/installe.py chemin/Nuage.uproject        autre projet (moteur ailleurs : UE=chemin python3 ...)
  python3 unreal/installe.py --jeu                        compile un vrai jeu, sans l'editeur, et le lance (10 a 30 minutes la premiere fois)
  python3 unreal/installe.py --scene                      recree les cartes (fait d'office si leurs scripts ont change ; l'ancienne carte Ciel va dans Saved)

A relancer apres chaque git pull. Le plugin reste dans ce depot : rien n'est copie dans ton projet."""
import tempfile, glob, hashlib, json, os, shutil, subprocess, sys, time
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, ICI)


def inscrit(texte, dossier):
    """Le .uproject, avec le plugin et ce dont scene.py a besoin. Ne touche a rien d'autre."""
    p = json.loads(texte); lieux = p["AdditionalPluginDirectories"] = [d for d in p.get("AdditionalPluginDirectories", []) if d == dossier or not os.path.isfile(d + "/Nuages/Nuages.uplugin")]; lieux.append(dossier) if dossier not in lieux else None      # un ancien depot garderait le meme plugin en double
    plugins = p.setdefault("Plugins", [])
    for nom in ("Nuages", "PythonScriptPlugin", "EditorScriptingUtilities"):
        deja = next((x for x in plugins if x["Name"] == nom), None)
        if deja: deja["Enabled"] = True
        else: plugins.append({"Name": nom, "Enabled": True})
    return json.dumps(p, indent="\t", ensure_ascii=False) + "\n"


def sm5(texte):
    """DefaultEngine.ini, en niveau graphique SM5 sous Linux : SM6 exige les « mesh shaders », absents des cartes RX 5000. Exposition en EV100, l'unite dans laquelle Nuages.cpp fixe son minimum."""
    cle = "r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange"; texte = ini(texte, "[/Script/Engine.RendererSettings]", cle + "=", [cle + "=True"])
    return ini(texte, "[/Script/LinuxTargetPlatform.LinuxTargetSettings]", "TargetedRHIs=", ["-TargetedRHIs=SF_VULKAN_SM6", "+TargetedRHIs=SF_VULKAN_SM5"])


def accueil(texte):
    """DefaultEngine.ini : le jeu compile s'ouvre sur l'accueil."""
    # Unreal 5.8 prepare d'avance un shader que le pilote AMD de Linux ne sait pas compiler, et le jeu s'arrete (ACO ERROR store_deref) : forums.unrealengine.com/t/2771073
    texte = ini(texte, "[ConsoleVariables]", "r.PSOPrecaching", ["r.PSOPrecaching=0"])
    return ini(texte, "[/Script/EngineSettings.GameMapsSettings]", "GameDefaultMap=", ["GameDefaultMap=/Game/Nuages/Generation.Generation"])


def ini(texte, section, cle, regle):
    """Remplace une cle d'une section, ou l'ajoute. Ne touche a rien d'autre."""
    dedans, lignes = False, []
    for l in texte.splitlines():
        if l.strip().startswith("["): dedans = l.strip() == section
        if not (dedans and l.strip().lstrip("+-!.").startswith(cle)): lignes.append(l)
    if section not in map(str.strip, lignes): lignes += ["", section]
    i = [l.strip() for l in lignes].index(section) + 1
    return "\n".join(lignes[:i] + regle + lignes[i:]) + "\n"


def change(chemin, fonction, quoi):
    """Modifie un fichier du projet, en gardant l'original a cote la premiere fois."""
    avant = open(chemin, encoding="utf-8-sig").read(); apres = fonction(avant)
    if avant == apres: return
    if not os.path.exists(chemin + ".avant-nuages"): shutil.copy2(chemin, chemin + ".avant-nuages")
    open(chemin, "w", encoding="utf-8").write(apres); print(quoi, ":", chemin)


def moteur(maison):
    """Le dossier qui contient Engine : celui de UE s'il est donne, sinon le plus recent des endroits habituels."""
    choix = os.environ.get("UE"); lieux = [os.path.expanduser(choix), os.path.dirname(os.path.expanduser(choix).rstrip("/"))] if choix else [d for r in (maison, "") for m in ("UnrealEngine", "UnrealEngine/*") for d in sorted(glob.glob(f"{r}/{m}"), reverse=True)]
    return next((d.rstrip("/") for d in lieux if os.path.isfile(f"{d}/Engine/Binaries/Linux/UnrealEditor")), None)


def lance(quoi, *commande):
    print(f"\n== {quoi}", flush=True); r = subprocess.run(commande)
    if r.returncode: sys.exit(f"\nEchec : {quoi}. Envoie-moi les 40 dernieres lignes ci-dessus.")


def refus(projet, quand):
    """Une matiere qu'Unreal refuse devient grise, sans un mot a l'ecran : la raison n'est que dans son dernier journal."""
    journaux = sorted(glob.glob(os.path.join(os.path.dirname(projet), "Saved/Logs/*.log")), key=os.path.getmtime)
    lignes = open(journaux[-1], encoding="utf-8", errors="replace").read().splitlines() if journaux else []; r = []
    for i, l in enumerate(lignes):
        if "Failed to compile Material" in l and "/Nuages/" in l: r += [x for x in lignes[i:i + 6] if x not in r]
    if r: print(f"\nATTENTION, {quand}, Unreal a refuse une matiere. Envoie-moi ces lignes :\n" + "\n".join(r[:40]), flush=True)
    return r


def pose(de, vers):
    """Les donnees du jeu. La planete ne part avec lui que si sa visite est prete ; sinon il garde la sienne, ou en genere une."""
    lit = lambda f: open(f"{de}/Generation/{f}.txt").read() if os.path.exists(f"{de}/Generation/{f}.txt") else ""; prete = lit("planete") and lit("planete") == lit("visite")
    print("Ta planete part avec le jeu." if prete else "La visite de ta planete n'est pas preparee : elle ne part pas avec le jeu, qui peut en generer une autre."); os.makedirs(vers + "/Generation", exist_ok=True)
    shutil.copytree(de, vers, dirs_exist_ok=True, ignore=None if prete else shutil.ignore_patterns("Generation", "sol.bin", "globe.bin", "colonnes.bin", "courants.bin", "vie.npz*", "besoin.txt", "*Nue.film", "*Vent.film"))


def jeu(projet, ue):
    """Compile le jeu dans le dossier Jeu du projet, y pose les scenes, puis le lance."""
    d = os.path.dirname(projet); change(os.path.join(d, "Config/DefaultEngine.ini"), accueil, "Reglages du jeu"); sortie = os.path.join(d, "Jeu")
    lance("Compilation du jeu (10 a 30 minutes la premiere fois)", f"{ue}/Engine/Build/BatchFiles/RunUAT.sh", "BuildCookRun", f"-project={projet}", "-noP4", "-utf8output", "-platform=Linux", "-clientconfig=Development", "-build", "-cook", "-map=/Game/Nuages/Generation+/Game/Nuages/Ciel+/Game/Nuages/Visite", "-stage", "-pak", "-archive", f"-archivedirectory={sortie}")
    lanceur = sorted(glob.glob(f"{sortie}/Linux*/*.sh")); contenu = glob.glob(f"{sortie}/Linux*/*/Content")
    if not lanceur or not contenu: sys.exit(f"Le jeu compile est introuvable dans {sortie}. Envoie-moi les 40 dernieres lignes ci-dessus.")
    donnees = os.path.join(contenu[0], "NuagesDonnees"); pose(f"{ICI}/Nuages/Donnees", donnees)
    print("\n== Les calculs, avec leur Python (quelques minutes)", flush=True); import calculs; calculs.range_(donnees + "/Calcul")
    with open(donnees + "/Generation/lance.txt", "w") as f: f.write("Calcul/calcul/calcul|Calcul/nuages/unreal/genere.py")
    print(f"\n== Jeu pret. Pour le relancer sans rien recompiler :\n\"{lanceur[0]}\"", flush=True)
    subprocess.Popen([lanceur[0]], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)


def projet_et_moteur(choix):
    maison = os.path.expanduser("~")
    projets = choix or [p for d in ("Documents/Unreal Projects", "Documents/UnrealProjects", "UnrealProjects", "Unreal Projects", "Documents") for p in glob.glob(f"{maison}/{d}/*/*.uproject")]
    if len(projets) != 1 or not os.path.isfile(projets[0]): sys.exit("Donne le chemin du projet : python3 unreal/installe.py \"chemin/Nuage.uproject\"" + "".join("\n  trouve : " + p for p in projets if os.path.isfile(p)))
    projet = os.path.abspath(projets[0]); ue = moteur(maison)
    if not ue: sys.exit("Unreal introuvable. Lance : UE=/chemin/du/moteur python3 unreal/installe.py   (le dossier qui contient Engine)")
    if subprocess.run(["pgrep", "-x", "UnrealEditor"], capture_output=True).returncode == 0: sys.exit("Unreal est ouvert : enregistre, ferme-le, puis relance.")
    return projet, ue


def main():
    projet, ue = projet_et_moteur([a for a in sys.argv[1:] if not a.startswith("--")])
    editeur = f"{ue}/Engine/Binaries/Linux/UnrealEditor"; print("Projet :", projet, "\nUnreal :", ue); refus(projet, "la derniere fois")
    cibles = glob.glob(os.path.join(os.path.dirname(projet), "Source/*Editor.Target.cs"))
    if not cibles: sys.exit("Ce projet n'a pas de code C++ : dans Unreal, Tools > New C++ Class, puis relance.")

    change(projet, lambda a: inscrit(a, ICI), "Plugin inscrit"); change(os.path.join(os.path.dirname(projet), "Config/DefaultEngine.ini"), sm5, "Niveau graphique SM5")
    print("\n== Scenes (la carte graphique forme les nuages d'avance : quelques minutes, une seule fois)", flush=True); import bruitages, exporte, sols; bruitages.sons(); sols.cree(); exporte.exporte_tout()
    lance("Compilation du plugin (quelques minutes la premiere fois)", f"{ue}/Engine/Build/BatchFiles/Linux/Build.sh", os.path.basename(cibles[0])[:-len(".Target.cs")], "Linux", "Development", f"-project={projet}", "-waitmutex")
    import genere; genere.accueil(); cartes = [os.path.join(os.path.dirname(projet), f"Content/Nuages/{c}.umap") for c in ("Ciel", "Visite", "Generation")]; carte = cartes[0]
    # Les cartes sont refaites quand leurs scripts ont change ; l'ancienne carte Ciel est gardee dans Saved
    marque, version = os.path.join(os.path.dirname(projet), "Saved/nuages_scene.txt"), hashlib.sha1(b"".join(open(f"{ICI}/{f}.py", "rb").read() for f in ("scene", "visite", "cartes"))).hexdigest()
    if "--scene" in sys.argv or not all(map(os.path.isfile, cartes)) or not os.path.isfile(marque) or open(marque).read() != version:
        os.makedirs(os.path.dirname(marque), exist_ok=True); os.environ |= {"NUAGES_ICI": ICI, "NUAGES_MARQUE": marque, "NUAGES_VERSION": version}; [os.remove(f) for f in [marque] if os.path.isfile(f)]
        if os.path.isfile(carte): shutil.move(carte, os.path.join(os.path.dirname(marque), time.strftime("Ciel_%Y%m%d_%H%M%S.umap")))
        lance("Creation des cartes (Unreal s'ouvre puis se referme ; long la premiere fois)", editeur, projet, f"-ExecutePythonScript={ICI}/cartes.py", "-stdout", "-FullStdOutLogOutput", "-nosplash")
        if not os.path.isfile(marque): sys.exit("Les cartes n'ont pas ete creees. Envoie-moi les lignes contenant « Python » ou « Nuages » ci-dessus.")
        [os.environ.pop(k) for k in ("NUAGES_ICI", "NUAGES_MARQUE", "NUAGES_VERSION")]; refus(projet, "pendant la creation des cartes")
    if "--jeu" in sys.argv: return jeu(projet, ue)
    print("\n== Ouverture d'Unreal : appuie sur Play (Alt+P), l'accueil s'affiche. ZQSD et souris pour voler ou marcher, Maj pour aller vite, E et A pour monter et descendre, Tab pour le menu, Echap pour quitter.", flush=True)
    subprocess.Popen([editeur, projet, "/Game/Nuages/Generation"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)


if __name__ == "__main__":
    if "--test" in sys.argv:
        a = inscrit('{"FileVersion": 3, "Modules": [{"Name": "Nuage"}], "Plugins": [{"Name": "ModelingToolsEditorMode", "Enabled": true}]}', "/x"); assert inscrit(a, "/x") == a and '"Name": "Nuage"' in a and a.count("Enabled") == 4
        with tempfile.TemporaryDirectory() as d: os.makedirs(d + "/Nuages"); open(d + "/Nuages/Nuages.uplugin", "w").close(); a = inscrit(json.dumps({"AdditionalPluginDirectories": [d, "/autre"]}), "/x"); assert json.loads(a)["AdditionalPluginDirectories"] == ["/autre", "/x"]
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(d + "/Saved/Logs"); assert not refus(d + "/a.uproject", "essai"); open(d + "/Saved/Logs/a.log", "w").write("x\nLogMaterial: Error: /P/Content/Nuages/M_Mer.uasset: Failed to compile Material for platform SF_VULKAN_SM5\nraison\n"); r = refus(d + "/a.uproject", "essai"); assert len(r) == 2 and r[1] == "raison"
        for x in ("", "[A]\nb=1\n", "[/Script/LinuxTargetPlatform.LinuxTargetSettings]\n+TargetedRHIs=SF_VULKAN_SM6\nc=2\n[/Script/WindowsTargetPlatform.WindowsTargetSettings]\n+TargetedRHIs=PCD3D_SM6\n"):
            b = sm5(x); assert sm5(b) == b and b.count("+TargetedRHIs=SF_VULKAN_SM5") == b.count("ExtendDefaultLuminanceRange=True") == 1 and "+TargetedRHIs=SF_VULKAN_SM6" not in b and all(l in b for l in x.splitlines() if "VULKAN" not in l)
        for x in ("", "[/Script/EngineSettings.GameMapsSettings]\nGameDefaultMap=/Engine/Maps/X\nEditorStartupMap=/Game/Y\n"): b = accueil(x); assert accueil(b) == b and b.count("GameDefaultMap=") == b.count("r.PSOPrecaching=0") == 1 and ("EditorStartupMap=/Game/Y" in b) == ("Editor" in x)
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(d + "/a/Generation"); ecrit = lambda f, t: open(f"{d}/{f}", "w").write(t); [ecrit("a/" + f, "A") for f in ("orage.bin", "sol.bin", "Nue.film", "Generation/planete.txt")]; pose(d + "/a", d + "/b"); assert sorted(os.listdir(d + "/b")) == ["Generation", "orage.bin"] and not os.listdir(d + "/b/Generation")
            ecrit("b/sol.bin", "B"); pose(d + "/a", d + "/b"); assert open(d + "/b/sol.bin").read() == "B"; ecrit("a/Generation/visite.txt", "A"); pose(d + "/a", d + "/b"); assert open(d + "/b/sol.bin").read() == "A" and os.path.exists(d + "/b/Nue.film")
        print("Tout est bon.")
    else: main()
