# Générateur de Terre : reprise dans un nouveau fil

À lire en premier. Tout le code est à côté de ce fichier. Rien d'autre n'est nécessaire pour continuer.

## Le but
Un générateur de Terre en C++ pour Unreal Engine 5.8.4. Il part du plus grand (plaques) et descend au plus petit (texture de roche). Le global se calcule au début ; le fin se calcule seulement là où l'on se trouve.


## Remise en route
1. `bash compile.sh` (g++ ; moins d'une minute). Ne jamais remettre `-ffast-math` : les arrondis changent à chaque retouche et l'érosion déplace les montagnes.
2. `mkdir -p out out1 out2 out3 out4 out5 out6 fin`
3. Python : `bpy` (Blender, pour les rendus), `opencv-python`, `scipy`, `pillow`. Pour `mesure.py` : `pvlib`, `h5py`, `global-land-mask`.
4. Textures : si les archives `Textures 1`, `2`, `3` sont là, `python3 textures_reprise.py dossier` les remet dans `mat/`. Sans elles, les cartes de la planète marchent, pas les rendus de granite, de rhyolite et de volcan.
5. La planète actuelle (tirage 8) : `./planete 8` (1 min 30), `./terre` (2 min), `./poles` (3 min), `python3 carte.py` → `fin/Terre relief.png`, `Terre globe.png`, `Terre poles.png`, `Terre plaques et massifs.png`.
6. `python3 mesure.py terre planete` compare à la vraie Terre. Pour mesurer la carte à 10 km, extraire le premier des 9 champs de `out/terre.bin` et donner ce fichier.

`LISEZMOI.md` donne le détail des commandes et la partie Unreal.

## Les étages
| Étage | Programme | Finesse |
|---|---|---|
| Plaques, 300 millions d'années, couches de chaque point | `planete.cpp` | 45 km |
| Planète entière : côtes, chaînes, dorsales, fosses, climat, fleuves | `terre.cpp` | 10 km |
| Glaces des pôles et banquise | `poles.cpp` | 10 km, zoom à 2 km |
| Une plaque : plis, cisaillement, cratons, fleuves, lacs | `meso.cpp` | 5 km |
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
| Terres émergées | 28,9 % | 29,0 % | 25,8 % |
| Altitude moyenne | 715 m | 683 m | 594 m |
| Sous 200 m | 28,7 % | 31,1 % | 32,0 % |
| Au-dessus de 2 000 m | 6,7 % | 6,9 % | 5,1 % |
| Au-dessus de 4 000 m | 2,5 % | 1,6 % | 0,6 % |
| Dimension des côtes (20 à 320 km) | 1,143 | 1,134 | 1,107 |
| Îles de plus de 2 000 km² | 169 | 210 | 143 |
| Écart d'altitude à 100 km | 241 m | 289 m | 230 m |
| Alignement des chaînes | 0,385 | 0,376 | 0,417 |
| Plus grands fleuves (milliers de m³/s) | 209, 41, 38, 38, 31 | 36, 22, 21, 17, 15 | 25, 21, 19, 17, 16 |
| Bassins fermés | un cinquième | 12 % | 29 % |

Les altitudes sont mesurées entre 60S et 60N : plus loin, la Terre compte les 3 000 m de glace de l'Antarctique, que `terre` ne contient pas (ils sont dans `poles`).

## À faire, dans l'ordre proposé
1. Trop peu de très hauts sommets : 1,6 et 0,6 % des terres au-dessus de 4 000 m, contre 2,5 %.
2. Relief de la planète 8 encore un peu accidenté à 100 km (289 m contre 241).
3. Bassins fermés trop nombreux sur la planète 7 (29 %) ; ses fleuves sont petits. Il coule trop d'eau en tout : 0,36 à 0,43 m par an contre 0,3.
4. Dunes et buttes de karst : plus fines que 10 km, donc seulement marquées par la roche ; à dessiner aux étages fins.
5. `meso N` suit la planète à 20 à 40 m près en altitude moyenne et à 94 à 98 % sur les côtes ; la version perdue faisait 2 à 5 m et 98 %.
6. Ensuite seulement, les détails : neige du volcan liée au climat (mise à la main vers 2 500 m), fumerolles et soufre, ravines du niveau méso en peigne, bords de coulée anguleux de loin, vue au sol d'un front de glace.

Les captures du volcan, des coulées et du glacier (massif 4) datent d'avant une correction de `scene.py` : les blocs y étaient calés sur le terrain d'un autre massif. Elles sont à refaire si on y revient.

Jamais testé : l'import dans Unreal. Stabilité au bit près vérifiée sur le massif 3 seulement.

## Études utilisées (surtout lues en résumé)
- Côtes et relief fractals : Mandelbrot 1975 ; Sapoval 2004 (côtes rocheuses, dimension proche de 4/3) ; Sasaki 2006 (dimension = 2/(1+H)) ; Gagnon, Lovejoy, Schertzer 2006 (H = 0,46 mers, 0,66 continents, 0,77 marges).
- Plaques : Bird 2003 ; Mallard 2016. Marges : Harris 2014 (plateau de 88 km côté calme, 31 km côté actif).
- Relief et rivières : Cordonnier 2016 ; Cortial 2019 (planètes tectoniques) ; Salles 2023. Sommets : Egholm 2009.
- Volcans : Porter 1972 et Wood 1980 (cônes de scories) ; Grosse 2014 ; Deardorff 2019 (rides des coulées).
