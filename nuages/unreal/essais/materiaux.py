"""Les scripts qui font les cartes, avec un faux editeur : ils vont au bout, et chaque calcul de materiau se compile. Ce qu'Unreal en pense vraiment ne se voit que dans Unreal."""
import json, os, re, sys
from unittest import mock
ICI = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path[:0] = [ICI, os.path.dirname(ICI)]
import globe
from apercu import glsl


class Objet:
    """Un objet de l'editeur : il retient ses reglages et ce qu'on lui branche."""
    def __init__(self, classe): self.classe, self.r, self.e, self.sous = classe, {}, {}, {}
    def set_editor_property(self, k, v): self.r[k] = v
    def get_editor_property(self, k): return self.r.setdefault(k, Objet(k))
    def get_component_by_class(self, c): return self.sous.setdefault(str(c), Objet(c))
    def __getattr__(self, k): return mock.MagicMock(name=k)


def joue(script, appel):
    """Lance une fonction avec le faux editeur. Rend les calculs et les acteurs poses."""
    calculs, poses, u = [], [], mock.MagicMock(); nom = lambda c: c._mock_name or ""
    def cree(m, classe, x, y): o = Objet(nom(classe)); calculs.append(o); return o
    def branche(a, sa, b, sb): b.e[sb] = a; return True
    u.MaterialEditingLibrary.create_material_expression.side_effect = cree; u.MaterialEditingLibrary.connect_material_expressions.side_effect = branche; u.CustomInput.side_effect = lambda: Objet("entree")
    def pose(c, *_): o = Objet(nom(c)); poses.append(o); return o
    u.get_editor_subsystem.return_value.spawn_actor_from_class.side_effect = pose; u.get_editor_subsystem.return_value.get_all_level_actors.return_value = []
    with mock.patch.dict(sys.modules, unreal=u): appel()
    return [o for o in calculs if o.classe.endswith("Custom")], poses


def rendu(o): return "float" + o.r["output_type"]._mock_name[-1].replace("1", "")


def compile_(o):
    code, lus = o.r["code"], []
    def lit(f):      # chaque fichier une fois, comme #pragma once
        if f in lus: return ""
        lus.append(f); t = open(f"{ICI}/Nuages/Shaders/{f}", encoding="utf-8").read().replace("#pragma once", ""); return re.sub(r'#include "/Plugin/Nuages/(\w+\.ush)"', lambda m: lit(m[1]), t)
    source = "".join(lit(os.path.basename(f)) for f in o.r.get("include_file_paths", [])); types, args, appels = {"Scalar": "float", "Vector": "float3", "WorldPosition": "float3", "CameraPosition": "float3", "SceneDepth": "float", "PixelDepth": "float", "VertexColor": "float4", "TextureCoordinate": "float2", "VertexNormalWS": "float3", "PixelNormal": "float3"}, [], []
    for k, e in o.e.items():
        if "Texture" in e.classe and "Coordinate" not in e.classe:
            t = "Texture3D" if k in ("Im", "Gl", "Br", "Fi") else "Texture2DArray" if any(f in str(o.r.get("include_file_paths")) for f in ("Globe.ush", "Terrain.ush")) and k in ("Nue", "Vent", "ZNue", "ZVent", "Ton", "Pente", "Photo") else "Texture2D"; args += [f"{t} {k}", f"SamplerState {k}Sampler"]; appels.append(f"{t} g{k}; SamplerState g{k}S;"); continue
        args.append(f"{rendu(e) if e.classe.endswith('Custom') else next(v for c, v in types.items() if c in e.classe)} {k}"); appels.append(f"{args[-1].split()[0]} g{k};")
    rend = rendu(o); donne = ", ".join(x for k, e in o.e.items() for x in ([f"g{k}", f"g{k}S"] if f"SamplerState {k}Sampler" in args else [f"g{k}"]))
    macros = "struct FEcran { float4 SvPosition; }; static const FEcran Parameters = { float4(3.5, 7.5, 0., 1.) };\n" + "".join(f"#define Texture{d}SampleLevel(T, S, u, l) T.SampleLevel(S, u, l)\n#define Texture{d}Sample(T, S, u) T.SampleLevel(S, u, 0)\n" for d in ("2D", "3D", "2DArray")) + "#define ddx(x) ((x)*1e-3)\n#define ddy(x) ((x)*1e-3)\n"
    glsl(f"{macros}{source}\n{chr(10).join(appels)}\nRWTexture2D<float4> Sortie;\n{rend} Calcul({', '.join(args)}) {{\n{code}\n}}\n[numthreads(8, 8, 1)] void Dessine(uint3 i : SV_DispatchThreadID) {{ Sortie[i.xy] = Calcul({donne}){'.xxxx' if rend == 'float' else '.xyzz' if rend == 'float3' else ''}; }}", "Dessine")


if __name__ == "__main__":
    note = globe.RENDU + "/globe.json"; vrai = open
    faux = lambda f, *a, **k: __import__("io").StringIO(json.dumps({"zone": [1, 0, 0, 0, 1, 0, 0, 0, 1], "soleil": [1, 0, 0], "ou": [0, 0], "debut": 0})) if f == note else vrai(f, *a, **k)
    with mock.patch("builtins.open", faux):
        import visite
        os.environ |= {"NUAGES_MARQUE": os.devnull, "NUAGES_VERSION": ""}
        def cartes(): os.environ["NUAGES_ICI"] = ICI; exec(compile(vrai(ICI + "/cartes.py", encoding="utf-8").read(), "cartes.py", "exec"), {})
        for nom, appel in (("Les trois cartes", cartes), ("Visite", visite.cree_carte)):
            calculs, poses = joue(nom, appel); [compile_(o) for o in calculs]; print(f"{nom} : {len(calculs)} calculs compiles ; acteurs : {', '.join(o.classe.split('.')[-1] for o in poses)}"); assert calculs and poses
        v = next(o for o in poses if o.classe.endswith("NuagesVisite")); assert {"matiere", "matiere_ombre", "matiere_nuit", "matiere_film", "image", "glisse", "bruit", "nue", "nue_loin", "reflet"} <= set(v.r), sorted(v.r)
    print("Tout est bon.")
