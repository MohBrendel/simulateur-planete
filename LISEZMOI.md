# Terre : fichiers pour Unreal Engine 5.8

Cinq massifs, un dossier chacun :
- `Perdiguere/` : granite d'altitude à panneaux rouille (cornéennes), marbre plissé, crêtes en lame, brèches, couloirs, petits lacs.
- `Cinto/` : rhyolite de Corse. Groupes de tours, aiguilles, brèches, tafoni, roche gris-brun, éboulis mêlés.
- `Neouvielle/` : lac de 9 ha au pied d'une cime rouille, marbre et granite.
- `Glacier/` : langue double à front épais, porche, chute de séracs, crevasses, moraines du petit âge glaciaire, torrent et lac laiteux.
- `Calcaire/` : calcaire et dolomie sur marnes, grès, conglomérat, andésite.

## 1. Les terrains (à la main, deux minutes)
Mode Paysage > Importer depuis un fichier. Quads 63, sections 2 x 2, taille 1009 x 1009.

| Terrain | Fichier | Un pixel | Côté |
|---|---|---|---|
| Proche | `Terrain/Proche_hauteur.png` | 1 m | 1 km |
| Large | `Terrain/Large_hauteur.png` | 4 m | 4 km |

Les réglages sont dans `Terrain/reglages.json` : `echelle_xy` va dans X et Y, `echelle_z` dans Z, `position_cm` dans Position.
Les masques sont des couches de peinture, une par roche ; leur somme vaut 1. La couleur de chaque roche est dans `reglages.json`, rubrique `couleurs` : multiplie-la par `T_Grain`.
Plus simple : `Proche_couleur.png` est la carte de couleur du terrain proche, à poser telle quelle.
Sous les parois en 3D, le terrain proche est abaissé exprès : importe toujours les deux ensemble.

## 2. Parois, roches et blocs (automatique)
Active « Python Editor Script Plugin » et « Editor Scripting Utilities ».
En haut de `importer.py`, choisis `SITE = 'Perdiguere'`, `'Cinto'`, `'Neouvielle'`, `'Glacier'` ou `'Calcaire'`, puis Outils > Exécuter un script Python.
Il importe les textures, met les parois et les 32 roches en Nanite, puis pose le tout au bon endroit.
S'il écrit « axes ou échelle différents », envoie-moi la ligne.

Les parois couvrent 400 m de côté, avec un détail d'environ 1 m (2 m pour Calcaire). Leur couleur est dans les sommets : roche, joints, zones broyées, tafoni, poli glaciaire, coulées d'eau.
Les veines sont dans les UV 1 et 2 : distance au centre de la veine, divisée par sa demi-épaisseur. La matière `M_Paroi` les dessine nettes, même fines de 1 cm.
Pour Perdiguere, Cinto et Neouvielle, le carré central est entièrement en 3D : dalles fendues, parois et fond des lacs. Les lacs de Perdiguere et de Neouvielle sont dans `SM_Lacs.fbx`, avec une eau simple à remplacer par la tienne.
Chaque bloc a la couleur de la paroi dont il vient (`MI_Bloc_...`).

### Le glacier
`Glacier/Glace/` : la glace a un dessus, une tranche et un dessous, en 10 dalles Nanite qui se recouvrent autour du porche (pas une coque soudée), avec la galerie du porche. `M_Glace` lit la couleur des sommets :
rouge = neige, vert = profondeur dans la crevasse, bleu = pierres en surface, alpha = bandes de la glace.
`crevasses.csv` : chaque crevasse avec sa position, sa direction, sa taille et son type (transversale, longitudinale, marginale, rimaye).
La couleur de l'eau suit `farine_glaciaire` dans `reglages.json` : 0 eau claire et sombre, 0,7 et plus eau laiteuse bleu pâle.

## 3. Textures
Matières tirées de tes photos : Rhyolite (Paroi, Lichen, Eboulis), Granite, GranitePatine, GraniteEboulis, Corneenne (Paroi, Eboulis). Leur taille réelle est dans `tailles.json`. L'alpha des sommets des parois vaut 0 là où la roche est rouillée.
Textures dessinées, pour Calcaire :
Couleur : sRGB. Normale : format DirectX. ORH : rouge = ombre des creux, vert = rugosité, bleu = hauteur.
Taille réelle : Calcaire et Grain 6,4 m ; Marne 4 m ; Éboulis 3,2 m. Grain est un gris neutre, à teinter.

### Visiter toute la planète
`python3 nuages/unreal/installe.py`, puis « Visiter la planète » à l'accueil : de l'espace jusqu'au sol, partout. Voir `nuages/README.md`.

## 4. Le calcul
`Calcul/` : programmes C++ sans dépendance.
`bash compile.sh` (ou `g++ -O3 -march=native -fopenmp -std=c++20 -fno-math-errno -ffp-contract=off fichier.cpp -o programme`). Ne pas remettre `-ffast-math` : les arrondis changent alors à chaque retouche du code, et l'érosion déplace les montagnes. Sous Visual Studio : `/fp:precise`.
1. `planete 8` : plaques et couches de chaque point (autre nombre : autre planète).
   Puis `terre` : toute la planète à 10 km d'un seul tenant (côtes, chaînes, dorsales, fosses, climat, fleuves), dans `out/terre.bin` : 4320 x 2160 en latitude-longitude, 9 champs. `mesure.py terre planete` compare à la vraie Terre (demande les paquets pvlib, h5py et global-land-mask). `out/couches.bin` donne, sur la même grille, le sol meuble, la nature de la côte et 8 couches de haut en bas ; les 41 roches et sols sont décrits dans `roches.hpp`, et `carte_couches.py` en dessine la carte et une coupe. `out/structure.bin` (10 champs : plis, failles, boucliers, écoulement, lacs fermés, roche raclée) sert à `meso`, qui demande aussi `poles`. `out/vent.bin` donne la direction du vent au sol (est, nord) pour les deux saisons, tous les 0,5° : elle oriente les dunes du massif.
   Puis `poles` : calottes, barrières flottantes et banquise. `poles zone sud 0 2300` : zoom à 2 km. `carte.py` dessine les cartes, `pole3d.py` la vue en volume.
   Puis `meso N` : toute la plaque N à 5 km (`meso` seul : liste des plaques), et `meso_carte.py N [x0 y0 côté]` pour la carte ou un détail, avec une seconde image des roches. `out/meso_N_sol.bin` donne le sol et les 8 couches de chaque maille, au format de `out/couches.bin`. `meso zone LATITUDE LONGITUDE` fait un carré de 2 600 km à 1 km.
   Puis `point.py N` propose des points par genre (chaîne plissée, granite, calcaire, basalte, dunes, moraine…) et `point.py N i j` prépare le massif à cet endroit, avec les couches et le sol meuble du méso (`N` peut être `zone`) ; ensuite `relief 0 6` (`relief 2 6 x y` déplace la fenêtre fine de 1,5 km, en mètres autour du point), `glace calcul out6/ ELA zn`, `vuepoint.py out6` pour les points de vue, et `capture.sh 6 ...`.
2. `relief 0 site` : de 32 km à 1 m (0 calcaire, 1 Cinto, 2 Néouvielle, 3 Perdiguère, 4 le même massif cadré sur un glacier : `C4=1936,-6672 C1=1984,-7792 ./relief 0 4`), environ 2 minutes. Plis, failles, filons et table des roches sont dans `geo.hpp` : pour ajouter une roche, ajoute une ligne à la table.
3. `blocs x y côté pas exclu sortie` : formes de roches et empilement.
4. `paroi site zone x y demi-côté détail sortie` : parois en 3D, n'importe où dans le terrain proche.
5. `glace calcul outN altitude [altitude_neves]` : glaciers, crevasses, moraines, lacs, neige. L'altitude est celle où la neige gagnée égale la glace fondue : la baisser fait grandir les glaciers. `glace zone outN x y côté pas sortie` donne le maillage.
