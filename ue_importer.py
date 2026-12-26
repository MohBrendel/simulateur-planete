"""Import dans Unreal 5.8 (éditeur). Modules à activer : Python Editor Script Plugin, Editor Scripting Utilities.
Outils > Exécuter un script Python > importer.py. Les deux terrains s'importent à la main (voir LISEZMOI) : l'API Python ne crée pas de Landscape."""
import unreal, os, csv, json
SITE = 'Perdiguere'  # 'Perdiguere', 'Cinto', 'Neouvielle', 'Glacier', 'Ordessa' ou 'Calcaire'
ICI = os.path.dirname(os.path.abspath(__file__)); RACINE = '/Game/Terre'
outils = unreal.AssetToolsHelpers.get_asset_tools(); lib = unreal.EditorAssetLibrary

def importer(fichiers, dossier, options=None):
    t = []
    for f in fichiers:
        a = unreal.AssetImportTask(); a.filename = f; a.destination_path = dossier; a.automated = True; a.replace_existing = True; a.save = True
        if options: a.options = options
        t.append(a)
    outils.import_asset_tasks(t)

# les options ci-dessous sont celles de l'import FBX classique : on met de côté le nouvel import (Interchange) pour les FBX
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
lister = lambda d, ext: [os.path.join(ICI, d, f) for f in sorted(os.listdir(os.path.join(ICI, d))) if f.endswith(ext)]
# --- textures : la couleur en sRGB, le reste en données brutes
TX = lister('Textures', '.png') + lister('Textures', '.jpg')
importer(TX, RACINE + '/Textures')
for f in TX:
    nom = os.path.splitext(os.path.basename(f))[0]; t = lib.load_asset(f'{RACINE}/Textures/{nom}')
    if nom.endswith('Normale'): t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP); t.set_editor_property('srgb', False)
    elif nom.endswith('ORH'): t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS); t.set_editor_property('srgb', False)
    lib.save_loaded_asset(t)
# --- roches en Nanite
o = unreal.FbxImportUI(); o.import_mesh = True; o.import_as_skeletal = False; o.import_materials = False; o.import_textures = False; o.static_mesh_import_data.combine_meshes = True
importer(lister('Roches', '.fbx'), RACINE + '/Roches', o)
# --- parois : couleurs par sommet et normales du fichier
o = unreal.FbxImportUI(); o.import_mesh = True; o.import_as_skeletal = False; o.import_materials = False; o.import_textures = False
d = o.static_mesh_import_data; d.combine_meshes = True; d.vertex_color_import_option = unreal.VertexColorImportOption.REPLACE; d.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS; d.generate_lightmap_u_vs = False; d.auto_generate_collision = False
importer(lister(SITE + '/Parois', '.fbx'), f'{RACINE}/{SITE}/Parois', o)
# --- matière des blocs : couleur, normale, rugosité, avec les UV des roches
ml = unreal.MaterialEditingLibrary; P = unreal.MaterialProperty; S = unreal.MaterialSamplerType
VEINE = """float a = min(abs(A.x), abs(B.x)); return 1 - smoothstep(0.85, 1.15, a);"""
reg = json.load(open(os.path.join(ICI, SITE, 'Terrain', 'reglages.json')))
# matière de la roche : photo du massif, et photo de la roche rouillée là où l'alpha des sommets vaut 0. Calcaire garde le grain neutre.
MA = reg.get('matiere'); GRIS = dict(couleur='T_Grain_Couleur', autre='T_Calcaire', metres=6.4, moyenne=[.2140] * 3)
def source(k): return dict(couleur=f"T_{MA[k]['texture']}_Couleur", autre=f"T_{MA[k]['texture']}", metres=MA[k]['metres'], moyenne=MA[k]['moyenne']) if MA else GRIS
def matiere(nom, veines):
    """Couleur calculée x photo ramenée à une moyenne de 1, normale, rugosité, ombre des creux. Parois : couleur et rouille dans les sommets, veines dans les UV 1 et 2. Blocs : paramètres Teinte et Rouille."""
    chemin = f'{RACINE}/{SITE}/{nom}'
    if lib.does_asset_exist(chemin): lib.delete_asset(chemin)
    mat = outils.create_asset(nom, f'{RACINE}/{SITE}', unreal.Material, unreal.MaterialFactoryNew()); mat.set_editor_property('used_with_instanced_static_meshes', True); mat.set_editor_property('used_with_nanite', True)
    neuf = lambda cl, x, y: ml.create_material_expression(mat, getattr(unreal, 'MaterialExpression' + cl), x, y)
    lier = ml.connect_material_expressions; sorties = []
    if veines: c = neuf('VertexColor', -1300, -300); ro = neuf('OneMinus', -1100, -200); lier(c, 'A', ro, '')
    else: c = neuf('VectorParameter', -1300, -300); c.parameter_name = 'Teinte'; ro = neuf('ScalarParameter', -1100, -200); ro.parameter_name = 'Rouille'; ro.default_value = 0
    for n, k in enumerate(('roche', 'rouille')):
        t = source(k); uv = neuf('TextureCoordinate', -1300, 900 * n); uv.u_tiling = uv.v_tiling = (6.4 if veines else 2) / t['metres']; r = []
        for m, (f, typ) in enumerate([(t['couleur'], S.SAMPLERTYPE_COLOR), (t['autre'] + '_Normale', S.SAMPLERTYPE_NORMAL), (t['autre'] + '_ORH', S.SAMPLERTYPE_MASKS)]):
            x = neuf('TextureSample', -1000, 900 * n + m * 260); x.texture = lib.load_asset(f'{RACINE}/Textures/{f}'); x.sampler_type = typ; lier(uv, '', x, 'UVs'); r.append(x)
        g = neuf('Constant3Vector', -1000, 900 * n - 120); g.constant = unreal.LinearColor(*[1 / v for v in t['moyenne']]); u = neuf('Multiply', -760, 900 * n); lier(r[0], 'RGB', u, 'A'); lier(g, '', u, 'B'); r[0] = u; sorties.append(r)
    def melange(m, canal):
        x = neuf('LinearInterpolate', -520, m * 260); lier(sorties[0][m], canal, x, 'A'); lier(sorties[1][m], canal, x, 'B'); lier(ro, '', x, 'Alpha'); return x
    fin = neuf('Multiply', -300, 0); lier(melange(0, ''), '', fin, 'A'); lier(c, '', fin, 'B')
    if veines:
        h = neuf('Custom', -600, -500); h.code = VEINE; h.output_type = unreal.CustomMaterialOutputType.CMOT_FLOAT1; h.inputs = [unreal.CustomInput(input_name='A'), unreal.CustomInput(input_name='B')]
        for k in (1, 2): uv = neuf('TextureCoordinate', -900, -600 + 90 * k); uv.coordinate_index = k; lier(uv, '', h, 'AB'[k - 1])
        q = neuf('Constant3Vector', -420, -400); q.constant = unreal.LinearColor(.61, .59, .55); b = fin; fin = neuf('LinearInterpolate', -100, 0); lier(b, '', fin, 'A'); lier(q, '', fin, 'B'); lier(h, '', fin, 'Alpha')
    ml.connect_material_property(fin, '', P.MP_BASE_COLOR); ml.connect_material_property(melange(1, 'RGB'), '', P.MP_NORMAL); ml.connect_material_property(melange(2, 'G'), '', P.MP_ROUGHNESS); ml.connect_material_property(melange(2, 'R'), '', P.MP_AMBIENT_OCCLUSION)
    ml.recompile_material(mat); lib.save_loaded_asset(mat); return mat
mat = matiere('M_Bloc', False); paroi = matiere('M_Paroi', True); roches = {}
for u, c in reg['couleurs'].items():
    nom = 'MI_Bloc_' + c['masque']
    if lib.does_asset_exist(f'{RACINE}/{SITE}/{nom}'): lib.delete_asset(f'{RACINE}/{SITE}/{nom}')
    x = outils.create_asset(nom, f'{RACINE}/{SITE}', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); ml.set_material_instance_parent(x, mat); ml.set_material_instance_vector_parameter_value(x, 'Teinte', unreal.LinearColor(*c['lineaire'])); ml.set_material_instance_scalar_parameter_value(x, 'Rouille', 1 if int(u) in (10, 17) else 0); lib.save_loaded_asset(x); roches[int(u)] = x
def nanite(m, x):
    n = m.get_editor_property('nanite_settings'); n.enabled = True; m.set_editor_property('nanite_settings', n); m.set_material(0, x); lib.save_loaded_asset(m)
acteurs = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for nom, l in reg['Parois']['limites_cm'].items():
    m = lib.load_asset(f'{RACINE}/{SITE}/Parois/{nom}'); nanite(m, paroi); b = m.get_bounding_box(); lu = [b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z]
    if max(abs(p - q) for p, q in zip(lu, l)) > 5: unreal.log_warning(f'{nom} : axes ou échelle différents de ceux attendus {lu} / {l}')
    a = acteurs.spawn_actor_from_object(m, unreal.Vector(*reg['Parois']['position_cm'])); a.set_actor_label(nom)
# --- lacs : eau opaque simple, à remplacer par ta matière d'eau. Plus il y a de glacier en amont, plus elle est laiteuse et bleu pâle
fa = min(1, max(0, reg.get('farine_glaciaire', 0) - .02) / .7); EAU = unreal.LinearColor(*[a + (b - a) * fa ** .5 for a, b in zip((.006, .035, .045), (.215, .47, .575))])
if os.path.exists(os.path.join(ICI, SITE, 'SM_Lacs.fbx')):
    importer([os.path.join(ICI, SITE, 'SM_Lacs.fbx')], f'{RACINE}/{SITE}', o); chemin = f'{RACINE}/{SITE}/M_Eau'
    if lib.does_asset_exist(chemin): lib.delete_asset(chemin)
    x = outils.create_asset('M_Eau', f'{RACINE}/{SITE}', unreal.Material, unreal.MaterialFactoryNew()); q = ml.create_material_expression(x, unreal.MaterialExpressionConstant3Vector, -300, 0); q.constant = EAU; g = ml.create_material_expression(x, unreal.MaterialExpressionConstant, -300, 200); g.r = .06
    ml.connect_material_property(q, '', P.MP_BASE_COLOR); ml.connect_material_property(g, '', P.MP_ROUGHNESS); ml.recompile_material(x); lib.save_loaded_asset(x)
    m = lib.load_asset(f'{RACINE}/{SITE}/SM_Lacs'); m.set_material(0, x); lib.save_loaded_asset(m); acteurs.spawn_actor_from_object(m, unreal.Vector(*reg['Parois']['position_cm'])).set_actor_label('Lacs')
# --- glacier et neige : R neige, G profondeur dans la crevasse, B pierres, A bandes
GLACE = """float3 neige = float3(.80,.83,.86), glace = lerp(float3(.43,.53,.58), float3(.63,.68,.69), saturate(C.a)), bleu = lerp(float3(.16,.42,.60), float3(.012,.10,.22), saturate(C.g*1.1));
float3 c = lerp(glace, neige, smoothstep(.16,.34,C.r)); c = lerp(c, bleu, smoothstep(.03,.27,C.g)); return lerp(c, E*.6, smoothstep(.30,.52,C.b + (E.g-.28)*.8));"""
if 'Glace' in reg:
    d.vertex_color_import_option = unreal.VertexColorImportOption.REPLACE; importer(lister(SITE + '/Glace', '.fbx'), f'{RACINE}/{SITE}/Glace', o); chemin = f'{RACINE}/{SITE}/M_Glace'
    if lib.does_asset_exist(chemin): lib.delete_asset(chemin)
    x = outils.create_asset('M_Glace', f'{RACINE}/{SITE}', unreal.Material, unreal.MaterialFactoryNew()); x.set_editor_property('used_with_nanite', True); neuf = lambda cl, a, b: ml.create_material_expression(x, getattr(unreal, 'MaterialExpression' + cl), a, b)
    h = neuf('Custom', -400, 0); h.code = GLACE; h.output_type = unreal.CustomMaterialOutputType.CMOT_FLOAT3; h.inputs = [unreal.CustomInput(input_name='C'), unreal.CustomInput(input_name='E')]
    v = neuf('VertexColor', -900, 0); w = neuf('AppendVector', -640, 0); ml.connect_material_expressions(v, '', w, 'A'); ml.connect_material_expressions(v, 'A', w, 'B'); uv = neuf('TextureCoordinate', -1100, 300); uv.u_tiling = uv.v_tiling = 6.4 / MA['eboulis']['metres']
    e = neuf('TextureSample', -900, 300); e.texture = lib.load_asset(f"{RACINE}/Textures/T_{MA['eboulis']['texture']}_Couleur"); ml.connect_material_expressions(uv, '', e, 'UVs'); ml.connect_material_expressions(w, '', h, 'C'); ml.connect_material_expressions(e, 'RGB', h, 'E')
    ru = neuf('Constant', -400, 300); ru.r = .55; ml.connect_material_property(h, '', P.MP_BASE_COLOR); ml.connect_material_property(ru, '', P.MP_ROUGHNESS); ml.recompile_material(x); lib.save_loaded_asset(x)
    for nom in reg['Glace']['limites_cm']: m = lib.load_asset(f'{RACINE}/{SITE}/Glace/{nom}'); nanite(m, x); acteurs.spawn_actor_from_object(m, unreal.Vector(*reg['Glace']['position_cm'])).set_actor_label(nom)
meshes = {}
for i in range(32):
    m = lib.load_asset(f'{RACINE}/Roches/SM_Roche_{i:02d}'); nanite(m, mat); meshes[i] = m
# --- instances
lots = {}
with open(os.path.join(ICI, SITE, 'blocs.csv')) as f:
    for r in csv.DictReader(f):
        s = float(r['echelle']); lots.setdefault((int(r['roche']), int(r['matiere'])), []).append(unreal.Transform(location=[float(r['x']), float(r['y']), float(r['z'])], rotation=unreal.Quat(float(r['qx']), float(r['qy']), float(r['qz']), float(r['qw'])).rotator(), scale=[s, s, s]))
sous = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem); blib = unreal.SubobjectDataBlueprintFunctionLibrary
with unreal.ScopedSlowTask(len(lots), 'Pose des blocs') as barre:
    barre.make_dialog(True)
    for (i, u), t in sorted(lots.items()):
        if barre.should_cancel(): break
        barre.enter_progress_frame(1, f'Roche {i}, {reg["couleurs"][str(u)]["nom"]}')
        a = acteurs.spawn_actor_from_class(unreal.Actor, [0, 0, 0]); a.set_actor_label(f'Blocs_{reg["couleurs"][str(u)]["masque"]}_{i:02d}'); racine = sous.k2_gather_subobject_data_for_instance(a)[0]
        h, err = sous.add_new_subobject(unreal.AddNewSubobjectParams(parent_handle=racine, new_class=unreal.HierarchicalInstancedStaticMeshComponent))
        comp = blib.get_object(blib.get_data(h)); comp.set_static_mesh(meshes[i]); comp.set_material(0, roches[u]); comp.set_mobility(unreal.ComponentMobility.STATIC); comp.add_instances(t, False, True)
unreal.log('Import terminé : ' + str(sum(len(t) for t in lots.values())) + ' blocs. Réglages des terrains : ' + json.dumps({k: reg[k] for k in ('Proche', 'Large')}))
