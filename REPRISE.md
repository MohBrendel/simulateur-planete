# Générateur de Terre : reprise dans un nouveau fil

À lire en premier. Tout le code est à côté de ce fichier. Rien d'autre n'est nécessaire pour continuer.

## Le but
Un générateur de Terre en C++ pour Unreal Engine 5.8.4. Il part du plus grand (plaques) et descend au plus petit (texture de roche). Le global se calcule au début ; le fin se calcule seulement là où l'on se trouve.


## Remise en route
1. `bash compile.sh` (g++ ; moins d'une minute). Ne jamais remettre `-ffast-math` : les arrondis changent à chaque retouche et l'érosion déplace les montagnes.
2. `mkdir -p out out1 out2 out3 out4 out5 out6 fin`
3. Python : `bpy` (Blender, pour les rendus), `opencv-python`, `scipy`, `pillow`. Pour `mesure.py` : `pvlib`, `h5py`, `global-land-mask`.
4. Textures : si les archives `Textures 1`, `2`, `3` sont là, `python3 textures_reprise.py dossier` les remet dans `mat/`. Sans elles, les cartes de la planète marchent, pas les rendus de granite, de rhyolite et de volcan ; un massif pris sur une plaque (6) se rend alors en couleurs unies.
5. La planète actuelle (tirage 8) : `./planete 8` (1 min 30), `./terre` (2 min), `./poles` (3 min), `python3 carte.py` → `fin/Terre relief.png`, `Terre globe.png`, `Terre poles.png`, `Terre plaques et massifs.png`.
6. `python3 carte_couches.py` → `out/couches.png` : carte des roches et coupe du sous-sol.
7. `python3 mesure.py terre planete` compare à la vraie Terre. Pour mesurer la carte à 10 km, extraire le premier des 9 champs de `out/terre.bin` et donner ce fichier.

`LISEZMOI.md` donne le détail des commandes et la partie Unreal.

## Les étages
| Étage | Programme | Finesse |
|---|---|---|
| Plaques, 300 millions d'années, couches de chaque point | `planete.cpp` | 45 km |
| Planète entière : côtes, chaînes, dorsales, fosses, climat, fleuves, couches du sol | `terre.cpp`, `roches.hpp` | 10 km |
| Glaces des pôles et banquise | `poles.cpp` | 10 km, zoom à 2 km |
| Une plaque : plis, cisaillement, cratons, fleuves, lacs, bandes de roche, alluvions, fjords | `meso.cpp` | 5 km (1 km avec `zone`) |
| Un point de la plaque donne un massif | `point.py` puis `relief.cpp` | 64 m à 1 m |
| Glaciers, crevasses, neige | `glace.cpp` | 16 m puis plus fin |
| Parois, blocs, veines | `paroi.cpp`, `blocs.cpp`, `geo.hpp` | jusqu'à 3 cm |
| Rendu | `scene.py`, `capture.sh`, `poser.sh`, `couleurs.py` | |

Massifs fixes : 0 calcaire, 1 Cinto (Corse), 2 Néouvielle, 3 Perdiguère, 4 le même cadré sur un glacier, 5 Ordesa et karst, 6 point de la plaque.

Le volcan de la plaque 39 et le massif à faille viennent de l'ancienne planète, qui n'est plus celle du tirage 8. Leur fiche est gardée dans `sites/` :
`cp "sites/volcan plaque 39.txt" out6/site.txt && ./relief 0 6 && rm -f out6/brut_*.bin && ./glace calcul out6/ 2950 2520`
Vue du cratère : `bash capture.sh 6 -300 380 90 -70 0 0 55 25 "Cratere" 34 -.3 cza=3000 tza=2705 brume=50000` (environ 7 minutes).

## Où en est la planète
| | Vraie Terre | Tirage 8 | Tirage 7 |
|---|---|---|---|
| Terres émergées | 28,9 % | 27,8 % | 24,9 % |
| Altitude moyenne | 715 m | 643 m | 915 m |
| Sous 200 m | 28,7 % | 29,3 % | 26,9 % |
| Au-dessus de 2 000 m | 6,7 % | 5,9 % | 12,2 % |
| Au-dessus de 4 000 m | 2,5 % | 1,3 % | 4,6 % |
| Dimension des côtes (20 à 320 km) | 1,143 | 1,129 | 1,105 |
| Îles de plus de 2 000 km² | 169 | 149 | 182 |
| Écart d'altitude à 100 km | 241 m | 246 m | 300 m |
| Alignement des chaînes | 0,385 | 0,377 | 0,364 |
| Plus grands fleuves (milliers de m³/s) | 209, 41, 38, 38, 31 | 23, 18, 17, 17, 16 | 32, 21, 16, 11, 11 |
| Bassins fermés | un cinquième | 26 % | 22 % |
| Sédiments, volcans, cristallin en surface | 65-73, 6-9, 20-25 % | 65, 10, 25 % | 65, 9, 26 % |
| Grands fleuves avec delta | 40 % | 52 % | 51 % |
| Côtes à falaise | 33 à 52 % | 40 % | 45 % |

La hauteur des montagnes n'est pas réglée sur la Terre : elle vient de la collision des plaques. Le tirage 7 a un grand plateau comme le Tibet, le tirage 8 non.

Les altitudes sont mesurées entre 60S et 60N : plus loin, la Terre compte les 3 000 m de glace de l'Antarctique, que `terre` ne contient pas (ils sont dans `poles`).

## À faire, dans l'ordre proposé
1. Textures par roche. Les couches vont maintenant du méso au massif : `point.py` lit `out/meso_N_sol.bin` (même format que `out/couches.bin`) et traduit les 41 roches de `roches.hpp` vers la table de `geo.hpp`. Les couleurs y sont unies et basiques. Un massif de 32 km ne prend qu'une pile, celle du point choisi.
2. Deux fois plus de golfes et de caps de plus de 1 000 km² que sur Terre (entre 60S et 60N) : les continents de ces deux tirages sont plus morcelés.
3. Il coule trop d'eau en tout : 0,35 à 0,37 m par an contre 0,3. Les fleuves restent petits ; ne pas les forcer.
4. Massif (64 m à 1 m) : certains lacs de vallée sortent en pointillé, et une plaine vue à 4 km montre encore quelques lignes droites de la grille.
5. Buttes de karst : à dessiner aux étages fins. Les dunes le sont, dans le massif (`dune` de `relief.cpp`) : `terre` écrit le vent des deux saisons dans `out/vent.bin`, `point.py` le donne au massif, et le type suit le vent et le sable (barkhanes, transversales, longitudinales, en étoile). Un tour complet du vent dans la journée n'est pas compté.
6. `meso N` suit la planète à 6 à 18 m près en altitude moyenne et à 92 à 98 % sur les côtes. Restent à reprendre : quelques deltas en galets ronds au pied des chaînes, des fleuves trop droits en plaine, et à 1 km de petits lacs en triangle le long des fleuves.
7. Ensuite seulement, les détails : neige du volcan liée au climat (mise à la main vers 2 500 m), fumerolles et soufre, bords de coulée anguleux de loin, vue au sol d'un front de glace.

Les captures du volcan, des coulées et du glacier (massif 4) datent d'avant une correction de `scene.py` : les blocs y étaient calés sur le terrain d'un autre massif. Elles sont à refaire si on y revient.

Jamais testé : l'import dans Unreal. Stabilité au bit près vérifiée sur le massif 3 seulement.

## Études utilisées (surtout lues en résumé)
- Côtes et relief fractals : Mandelbrot 1975 ; Sapoval 2004 (côtes rocheuses, dimension proche de 4/3) ; Sasaki 2006 (dimension = 2/(1+H)) ; Gagnon, Lovejoy, Schertzer 2006 (H = 0,46 mers, 0,66 continents, 0,77 marges).
- Plaques : Bird 2003 ; Mallard 2016. Marges : Harris 2014 (plateau de 88 km côté calme, 31 km côté actif).
- Relief et rivières : Cordonnier 2016 ; Cortial 2019 (planètes tectoniques) ; Salles 2023. Sommets : Egholm 2009.
- Volcans : Porter 1972 et Wood 1980 (cônes de scories) ; Grosse 2014 ; Deardorff 2019 (rides des coulées).
