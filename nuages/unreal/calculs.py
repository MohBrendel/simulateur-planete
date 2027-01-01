"""Les calculs du jeu compile, avec leur Python, leurs bibliotheques et leurs programmes deja compiles : rien a installer, et le jeu se passe de ce depot. installe.py --jeu l'appelle.

  python3 nuages/unreal/calculs.py dossier     les range dans dossier"""
import glob, os, shutil, subprocess, sys, tempfile
ICI = os.path.dirname(os.path.abspath(__file__)); RACINE = os.path.dirname(os.path.dirname(ICI))
PROGRAMMES = ("planete", "terre", "poles", "meso")

# L'executable que PyInstaller fabrique : il lance n'importe quel script, comme python. Les imports du haut sont ceux dont les scripts ont besoin
LANCEUR = """import colorsys, ctypes, glob, json, math, os, re, runpy, shutil, struct, subprocess, sys, tempfile, time, types, zlib
import matplotlib, numpy, PIL.Image, PIL.ImageDraw, PIL.ImageFont, scipy.fft, scipy.ndimage, scipy.sparse, scipy.spatial
if __name__ == "__main__": sys.argv = sys.argv[1:]; sys.path.insert(0, os.path.dirname(os.path.abspath(sys.argv[0]))); runpy.run_path(sys.argv[0], run_name="__main__")
"""
METEO = "import sys; sys.path.insert(0, 'nuages'); import affine, planete; from nuage import charge_c; [charge_c(n) for n in ('nuage', 'planete', 'affine')]"


def range_(ou):
    """ou/ devient un petit depot : les scripts, les programmes, et calcul/calcul a la place de python3. Ce que le jeu y a deja genere (out/) reste."""
    def lance(quoi, *commande, **env):
        if subprocess.run(commande, cwd=ou, env={**os.environ, **env}).returncode: sys.exit(f"Echec : {quoi}. Envoie-moi les lignes ci-dessus.")
    sources = [f for m in ("carte_terre.py", "sol.py", "compile.sh", "*.hpp", *(p + ".cpp" for p in PROGRAMMES), "nuages/*.py", "nuages/*.c", "nuages/*.h", "nuages/unreal/genere.py", "nuages/unreal/globe.py", "nuages/unreal/visite.py", "nuages/unreal/vie.py") for f in glob.glob(m, root_dir=RACINE)]
    for f in sources: os.makedirs(os.path.dirname(f"{ou}/{f}") or ou, exist_ok=True); shutil.copyfile(f"{RACINE}/{f}", f"{ou}/{f}")
    # Pour tout processeur d'apres 2013 (AVX2), et pas seulement celui qui compile
    lance("compilation des programmes", "bash", "compile.sh", *PROGRAMMES, MARCH="x86-64-v3"); lance("compilation de la meteo", sys.executable, "-c", METEO, MARCH="x86-64-v3")
    [os.remove(f"{ou}/{f}") for f in sources if f.endswith((".sh", ".cpp", ".c", ".h"))]      # sans les sources, rien n'essaie de recompiler. roches.hpp reste : genere.py y lit le nom des roches
    with tempfile.TemporaryDirectory() as d:
        with open(d + "/calcul.py", "w") as f: f.write(LANCEUR)
        lance("installation de PyInstaller", sys.executable, "-m", "pip", "install", "-q", "--target", d + "/outil", "pyinstaller")
        lance("emballage de Python", sys.executable, "-m", "PyInstaller", "--noconfirm", "--log-level=WARN", "--name=calcul", f"--distpath={d}/fait", f"--workpath={d}/travail", f"--specpath={d}", *(f"--exclude-module={m}" for m in ("tkinter", "IPython", "setuptools", "pkg_resources")), d + "/calcul.py", PYTHONPATH=d + "/outil")
        shutil.rmtree(ou + "/calcul", ignore_errors=True); shutil.copytree(d + "/fait/calcul", ou + "/calcul", symlinks=True)
        with open(d + "/meteo.py", "w") as f: f.write(METEO)
        lance("essai des calculs emballes", ou + "/calcul/calcul", d + "/meteo.py")


if __name__ == "__main__": range_(os.path.abspath(sys.argv[1]))
