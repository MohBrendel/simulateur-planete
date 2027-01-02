# Les nuages

Toutes les commandes de cette page se lancent depuis le dossier `nuages/`, sauf mention contraire.

Simulation de nuages (air humide, condensation, chaleur latente, pluie, glace, orage), à visiter en temps réel dans Unreal Engine,
avec une lumière calculée d'après la densité d'eau du nuage et des éclairs qui l'illuminent de l'intérieur.

## Installer

```bash
sudo apt install gcc
pip install -r requirements.txt
```

## Tornades et cyclones

Ils ne sont pas dessinés d'avance : change les conditions et ils n'apparaissent plus.

- **Cyclone** : au départ, un air humide qui tourne déjà (32 m/s à 190 km du centre), sans un nuage, sur une mer à 30 °C. Le reste vient du calcul : l'air monte en anneau, le cœur se réchauffe de 10 °C, la pression chute, l'air redescend au centre et ouvre l'œil, les bandes de pluie s'enroulent. Sur une mer à 22 °C, il reste presque deux fois plus faible.
  Trois effets le nourrissent ou le limitent : la mer s'évapore davantage sous la basse pression ; le frottement réchauffe l'air (Bister et Emanuel 1998) ; la turbulence horizontale empêche le mur de se refermer sur l'œil (`BRASSE` dans `nuage.comp`, d'après Bryan et Rotunno 2009).
  Il est **réduit deux fois** : un domaine de 400 km, des mailles de 470 m dans l'œil et de 1,5 km à 60 km, des couches de 470 m près de la mer (à 280 m, l'air entrait trop près du centre et le mur se refermait sur l'œil). La carte graphique le forme à l'installation, pendant six heures de météo : la scène s'ouvre sur un œil déjà creusé. Des mailles plus larges autour de l'œil y laissent naître moins d'orages, donc moins de murs. Il dure tant que la mer le nourrit : son vent la brasse et la refroidit sous le mur, jusqu'à 2,5 °C (0,8 à 2 °C mesurés sous le cœur des ouragans, Cione et Uhlhorn 2003), ce qui l'empêche de forcir sans fin. Limite connue : la mer se réchauffe dès que le vent tombe, le cyclone n'y laisse pas de sillage froid.
  Le frottement de la mer plafonne à 0,0025 au-delà de 26 m/s (mesuré par Donelan et al. 2004), et la turbulence mélange sur 1 000 m (Bryan 2012, calé sur des vols dans des ouragans).
  L'œil dérive : le domaine le suit, pour que les mailles fines restent dessus. Vu de si loin, le nuage n'a pas de surface : son opacité vient directement de l'eau et de la glace calculées, un voile mince laisse voir la mer, un mur épais renvoie la lumière. Plus fin que les mailles, son relief est un bruit que le vent calculé emporte et étire : en haut des stries s'enroulent autour de l'œil, près de la mer des cumulus (`NuageRides`). Sa force est partie de six ouragans (Dorian, Florence, Ian, Larry, Lee, Sam) mesurés dans les images publiques du satellite GOES-16, à 500 m par pixel, entre 28 et 70 km de l'œil : la clarté y varie d'environ 1 % à chaque taille, de 1 à 16 km. La scène est volontairement plus marquée autour du mur, là où l'air monte, et l'opacité y grimpe plus vite que l'eau calculée : les mailles étalent le bord d'un mur sur un kilomètre, un vrai est net. Aucune image n'est utilisée comme texture. `python3 nuage.py cyclone` garde l'ancienne version, réduite dix fois et sans œil.
- **Tornade** : on regarde de près sous un orage qui tourne. L'air instable et cette rotation large (12 m/s à 1,5 km) sont donnés, le resserrement ne l'est pas.
  Hors d'Unreal, l'entonnoir est plus fin que la grille : sa place et sa largeur sont tirées du tourbillon simulé, là où la pression baisse assez pour que l'air se condense.
- **Supercellule** : l'orage entier, avec le vent qui change en montant. Il tourne, mais une tornade y reste rare, comme en vrai.

## Un monde entier

```bash
python3 monde.py             # deux heures au-dessus d'une terre chaude
python3 monde.py 12 45       # ailleurs : latitude, longitude
python3 planete.py           # la météo de toute la planète, dans rendu/planete.png
```

Sur une planète née de ses plaques (les programmes à la racine du dépôt), en taille réelle, depuis la racine :

```bash
bash compile.sh planete terre            # une seule fois
./planete 8 && ./terre                   # 300 millions d'années de plaques, puis côtes, chaînes et fleuves à 10 km (3 à 5 minutes). Un autre nombre donne une autre planète
python3 nuages/planete.py 15 out/terre.bin  # quinze jours de météo dessus, dans nuages/rendu/planete.png. Les dépressions mettent une dizaine de jours à naître
python3 nuages/affine.py out/terre.bin      # un jour de plus, puis des nuages plus fins que les mailles, dans nuages/rendu/affine.png
```

- **La planète** est une vraie sphère, sans pôle ni couture. L'air et l'eau y passent d'une maille à l'autre sans perte : pluie, évaporation, sol, rivières, mer.
- **Autour de toi**, un domaine fin fait naître les nuages d'après cette météo. Il te suit et rend sa pluie à la planète, qui tient les comptes.
- Elle est dix fois plus petite que la Terre (4 000 km de tour) et tourne dix fois plus vite sur elle-même, pour garder les mêmes tempêtes. Le jour dure 24 h.
  `RAYON`, `ROTATION`, `JOUR`, `SAISON`, `DEPART`, `INCLINE`, `COURANTS` et `MERS` se règlent en tête de `planete.py`.
- **Les saisons** tournent avec la date : l'axe est incliné de 23,44°, et le premier jour est le 3 août, au début de la saison des cyclones. `SAISON` peut figer une date.
- **Les courants marins** naissent des vents calculés (`Mer`). Les grands tourbillons des océans suivent Stommel (1948), la dérive de surface et l'eau froide qui remonte suivent Codron (2012). Ils déplacent la chaleur sans en créer ni en perdre. Limites : fond plat, pas de sel, pas de courant profond.
- **Les nuages** de la planète ont trois étages (`etages`, bas, moyens, hauts) et leur eau (`eaux`). Ils renvoient le soleil et retiennent la chaleur ; `espace` compte ce que la planète prend au soleil et rend à l'espace.
- **Les nuages affinés** (`affine.py`) : chaque point remonte le vent calculé des dernières 24 heures et prend l'humidité qui s'y trouvait. Les fronts et les spirales s'étirent alors en bandes plus fines que les mailles, et chaque grande maille garde sa part de nuages. Limite : l'air reste dans sa couche pendant ces 24 heures, et les averses des tropiques restent floues.
- Sans fichier `terre.bin`, le relief est provisoire. Pour mettre le tien, il suffit d'une fonction `altitude` qui rend toujours la même hauteur au même endroit.

## En ligne de commande

```bash
python3 nuage.py             # calcule un cumulus -> nuage.npz et nuage.png
python3 nuage.py orage       # ou un orage, avec enclume de glace, pluie et éclairs
python3 nuage.py foehn       # ou un vent humide qui franchit une chaîne
python3 nuage.py journee     # ou 24 heures : soleil qui tourne, brises de pente, nuages d'après-midi, nuit
python3 nuage.py tornade     # ou supercellule, ou cyclone
```

Les réglages sont en haut de `nuage.py` (humidité, chaleur, stabilité, pluie, relief, résolution). Aucun vent n'est imposé par défaut :
il naît des écarts de température et d'humidité. `RESOLUTION` doit être un multiple de 16.

## Dans Unreal Engine 5.8

```bash
python3 unreal/installe.py                         # Unreal fermé ; à relancer après chaque git pull
python3 unreal/installe.py --jeu                   # compile un vrai jeu, sans l'éditeur, dans le dossier Jeu du projet
python3 unreal/installe.py "chemin/Nuage.uproject" # si le projet n'est pas trouvé tout seul
```

Le script inscrit le plugin dans ton projet C++, le compile, prépare les scènes, crée les trois cartes (accueil, nuages, visite) et ouvre l'éditeur sur l'accueil. Appuie sur Play.

**L'accueil.** Ta planète tourne à droite ; à gauche, « Visiter la planète », « Générer ma planète », « Simulateur de nuages » et « Quitter ». De partout, Tab, M ou Échap ouvre un menu qui ramène à l'accueil (dans l'éditeur, Échap arrête le jeu). Un calcul lancé continue quand on change de partie, et s'arrête quand on quitte.

**Le jeu compilé** (`--jeu`) emporte ses calculs dans `Content/NuagesDonnees/Calcul` : leur Python et leurs bibliothèques (PyInstaller, 240 Mo) et les programmes déjà compilés (`calculs.py`). Rien à installer, et il peut aller sur un autre PC Linux au processeur d'après 2013 et au système aussi récent que le tien. Ta planète part avec lui si sa visite est prête. Seul l'atelier du simulateur de nuages a encore besoin de ce dépôt. Windows : pas encore.

**Dans les nuages.**
ZQSD et souris pour voler, Maj pour aller 6 fois plus vite, E ou Espace pour monter, A ou Ctrl pour descendre, molette pour régler la vitesse. Menu ouvert, garde un bouton de la souris appuyé sur le ciel pour regarder autour. **Tab** (ou M) ouvre le menu. À gauche : la scène, la vitesse du temps et le son. À droite, quatre onglets : ciel, vue scientifique, atelier, bac à sable.

### Générer ma planète

À l'accueil, « Générer ma planète ». À gauche, le tirage et dix réglages : plaques, continents, surface des continents, durée de l'histoire, vitesse des plaques, érosion, niveau de la mer, soleil, durée d'un tour, inclinaison. « Générer ma planète » lance `genere.py`, qui montre les plaques en mouvement, puis le relief, puis la météo. Glisse pour tourner le globe, molette pour approcher ; le lieu et la valeur sous la souris s'affichent en bas à droite.
Neuf vues, sur le globe ou à plat : satellite, relief, plaques, type de sol, pluie, température, pression, vent, humidité. Le vent est à une centaine de mètres du sol ; la pression est ramenée au niveau de la mer, une ligne tous les 4 hPa ; l'humidité est relative.

Chaque réglage agit par sa cause : `./planete` et `./terre` les lisent (`out/reglages.txt`, écrit par `./planete 8 mer=40 tour=12`), et la météo aussi. Un pour cent de soleil vaut 1,8 °C (GIEC AR6). Un tour plus court serre les ceintures de vent et de pluie (Held 2000) et renforce Coriolis dans la météo. L'inclinaison change les saisons et l'écart entre équateur et pôles (North 1975).
Le calcul se fait dans `out_essai/` : ta planète actuelle ne bouge pas. « Garder cette planète » la remplace dans `out/` ; « Préparer la visite », à l'accueil, calcule ensuite les glaces, le relief à 5 km et le début de la météo (`visite.py`).

Une météo calculée avant le 1er janvier 2027 a des vents d'est partout près du sol : `globe.py --neuf` la refait (environ 40 minutes). Une planète nouvelle a la bonne d'office.

Limites : la météo du menu a des mailles de 290 km, elle montre les vents et les dépressions, pas les cyclones. Le jour et la nuit gardent 24 h quel que soit le tour. Les calottes des pôles n'apparaissent qu'à la visite.

### Visiter la planète, jusqu'au sol

À l'accueil, « Préparer la visite » (une dizaine de minutes, une seule fois par planète ; on peut jouer avec les nuages pendant ce temps), puis clique une terre sur le globe et « Arriver à pied ici », ou « Visiter depuis l'espace ». `python3 nuages/unreal/visite.py` prépare la même chose sans ouvrir Unreal. Seul ce qui concerne toute la planète est calculé d'avance : le relief à 5 km, le climat, les vents. Le reste se calcule là où tu es, pendant que tu joues.

**Perdiguère** (`perdiguere.py`) : le bouton mène à pied dans le vrai massif du Perdiguère, posé sur la planète à la latitude des Pyrénées. Sur 6 km, le sol a un point mesuré tous les 2 m, et tous les 30 m jusqu'à 19 km. Les touches 1 à 4 vont là où quatre photos ont été prises, la touche 5 survole le petit glacier du Seil de la Baque, tracé à la main sur le relief mesuré (`GlacePerdi`). C'est le terrain d'essai : si l'image y est fausse, c'est la roche ou la lumière, pas la forme. Le fond des lacs et la place des éboulis sont déduits du relief, pas mesurés. Sources : IGN, LiDAR HD (licence ouverte 2.0) ; Instituto Geográfico Nacional, MDT02 (CC-BY 4.0, scne.es) ; Copernicus DEM GLO-30, © DLR e.V. 2010-2014 et © Airbus Defence and Space GmbH 2014-2018, fourni par l'Union européenne et l'ESA.

**Les grandes vallées et les grands sommets** (`Etend` et `Etage`, dans `Erosion.h`). La carte n'a qu'un point tous les 5 km. En arrivant, le jeu en tire d'abord le relief de tout le pays, jusqu'à 110 km, par carreaux de 156 km avec un point tous les 520 m : moins d'une seconde par carreau et par cœur. Il ne creuse pas au hasard : dans quatorze vraies chaînes (Alpes, Himalaya, Andes, Caucase…, Copernicus DEM), la pente d'un cours d'eau ne dépend que de la taille de son bassin et de la raideur du pays, et la règle est partout la même. Chaque point se tient donc au-dessus de ce qu'il a en aval avec cette pente, et les crêtes viennent toutes seules entre les vallées. L'altitude moyenne sur douze kilomètres reste celle de la carte, et l'horizon montre ce relief.

**Le relief fin** (`Taille_`, dans `Erosion.h`). De là partent des carreaux de 20 km, avec un point tous les 33 m : 3 à 4 secondes par carreau et par cœur, puis le jeu continue en arrière-plan jusqu'à 40 km pendant que tu marches. La même règle y creuse les petites vallées, et les rivières y descendent par paliers. Ensuite l'eau entaille selon son débit et la dureté de la roche, et les versants glissent au-delà de leur pente limite. Sous les falaises, les éboulis s'entassent à 34 degrés, sur 45 m au plus. Deux carreaux voisins se rejoignent à un mètre près. Douze endroits ont été comparés à douze vrais massifs : la hauteur des formes larges de 1 à 40 km, la dénivelée et la pente sont à 20 % près, et même à 10 % entre 1 et 16 km. Les formes plus petites sont encore trop basses d'un quart, et il y a 3 % de sol presque plat au lieu de 5. `python3 nuages/unreal/massifs.py --grand dossier nuages/unreal/Nuages/Donnees/sol.bin` refait la comparaison.

**La charpente de la roche** (`Trame`, `Pendage`, `Couches` et `Faille`, dans `Sol.h`). Sous les montagnes, les couches sont plissées : des plis de 4 à 9 km de large, bien plus longs, dont la direction tourne d'un pays à l'autre. Un banc dur tient une pente plus raide qu'un banc tendre, du kilomètre à la barre de 45 m. Les couches pèsent le plus dans le calcaire, puis le grès, et peu dans le schiste ; le granite n'en a pas. Le long des failles, la roche est broyée : les rivières s'y installent. Près des neiges, des fractures debout découpent le granite et le gneiss en couloirs et en arêtes (`Aiguise`, dans `Erosion.h`). Les plis et les failles ne viennent pas des plaques de la carte : leur direction est tirée au hasard.

**Une grille tordue** (`Tord`, dans `Erosion.h`). L'eau passe d'une case à l'autre : sur une grille droite, les vallées et les crêtes n'iraient que dans huit directions. Les deux premiers étages sont donc calculés sur une grille déformée, qu'on redresse ensuite.

**Les vallées glaciaires** (`Auge`, dans `Erosion.h`). Au dernier âge de glace, la limite des neiges était 1000 m plus bas (Porter 2001). Le jeu calcule combien de glace passait dans chaque vallée, et y creuse une auge d'autant plus large et profonde : les petites vallées restent perchées au-dessus de la grande. La neige tient plus bas sur les versants à l'ombre, où il y a donc plus de cirques. La largeur des fonds et la forme des auges sont proches de celles de cinq massifs englacés ; les lits descendent encore deux fois trop vite.

**Les fonds plats** (`Comble`, dans `Erosion.h`). Là où une rivière descend doucement, ses graviers remplissent le fond de la vallée, jusqu'à une quarantaine de mètres. Un torrent qui y débouche bâtit un cône. Les grandes cuvettes laissées par la glace sont comblées, les petites gardent leur lac.

**L'étage à 4 m** (`Affine`, dans `Erosion.h`). Dans les 4 km autour de toi, les montagnes sont reprises avec un point tous les 4 m : trois secondes par carreau de 2,4 km et par cœur. La roche saine se groupe en parois, surtout sur ce qui dépasse du versant. Entre les fractures, chaque bloc penche à sa façon et finit en marche : ce sont les pans du granite. L'eau ouvre des couloirs dans les fractures. Dans le calcaire et le grès, chaque banc dur fait une barre (`Gradin`, dans `Sol.h`). Les pierres qui tombent font des cônes au pied des parois, à 34 degrés ; au-dessus de 40 degrés, la roche reste nue. Rivières, lacs et glaciers restent à leur place. Chaque famille de roche a son réglage (`Taillant`, dans `Sol.h`), cherché sur la moyenne de vrais massifs et non sur un seul : vingt-trois morceaux de 6 km des Pyrénées, des Alpes, du Massif central et de Corse, mesurés au LiDAR HD de l'IGN (licence ouverte). On compare pentes, arêtes, creux, éboulis, et si la roche est groupée en parois. Le réglage part de quatre montagnes calculées ; ailleurs, l'accord n'est pas mesuré.
- Ajouter un massif français : `python3 nuages/unreal/massifs.py dossier nom lat lon roche`, puis `python3 nuages/unreal/massifs.py --regle roche dossier nuages/unreal/Nuages/Donnees/sol.bin` donne, en trois minutes, la ligne à mettre dans `Taillant`. Elle part du réglage du jeu et s'en éloigne peu : de bons chiffres peuvent cacher une montagne fausse, alors regarde avant d'adopter.
- Apprendre de photos : `python3 matieres.py apprend roche dossier`, avec roche parmi granite, calcaire, lave, gres, schiste. Toutes les photos du dossier donnent la couleur. Une photo ne dit pas son échelle : la texture ne vient que des gros plans, à mettre dans les sous-dossiers `paroi` (pris à 3 ou 5 m) et `eboulis` (à 10 ou 20 m). Le résultat, `photos-apprises.zip`, reste chez toi ; l'image `appris-roche.jpg` montre ce qui a été retenu. Relance ensuite l'installation. Une photo n'a pas d'exposition connue : la teinte est apprise en entier, la clarté à moitié. Grès et schiste partagent la même texture de paroi.

**La météo** (`vie.py`) repart de celle calculée avec la carte, puis avance à côté du jeu, trois heures à la fois, avec une demi-journée d'avance. Trois heures de toute la planète en mailles de 96 km demandent moins d'une minute sur quatre cœurs, surtout pour détailler les nuages vus de loin ; près du sol, tu mets neuf minutes à les vivre. Vu de l'orbite, tu la rattrapes : le temps ralentit alors. Elle ne revient jamais en arrière et se garde d'une visite à l'autre (`vie.npz`).

L'échelle est réelle : un centimètre d'Unreal vaut un centimètre. ZQSD ou flèches et souris pour voler, E et A pour monter et descendre, Maj pour aller quatre fois plus vite. La vitesse suit la hauteur. F descend se poser tout seul.

**Les lieux marquants** sortent de la roche et du climat, pas d'une liste.
- **Granite.** Il est coupé en compartiments, massifs ou broyés (Twidale 1982). L'eau emporte les seconds, les premiers restent en dômes lisses qui s'écaillent en dalles courbes. Entre les dômes, la roche fracturée laisse ses noyaux en chaos de boules, sauf là où les anciens glaciers ont balayé.
- **Grès, calcaire.** Là où les couches sont restées à plat, les rivières y taillent des canyons : un banc dur fait falaise, un banc tendre fait talus. Les bancs du calcaire sont plus épais. Dans les chaînes, les couches sont plissées et les crêtes reprennent.
- **Volcans.** Un sommet de lave de la carte devient un cône avec son cratère. Autour, des cônes de scories : hauteur 0,18 et cratère 0,4 fois la largeur (Porter 1972, Wood 1980).

Limites : la taille des compartiments, l'épaisseur des bancs et la place des cônes sont réglées à l'œil ; aucune coulée de lave récente ; un cratère ne garde pas d'eau.

**L'eau douce** (`Arrose`, dans `Erosion.h`). La pluie moins l'évaporation (Turc 1954) s'écoule d'un point à l'autre : elle remplit les cuvettes, qui font des lacs, et donne à chaque cours d'eau son débit. Largeur et profondeur suivent le débit (Leopold et Maddock 1953), la vitesse suit la pente (Manning) et l'écume la vitesse. Un grand fleuve garde le débit de la carte.

**À pied.** Un écran de chargement attend que le sol et les nuages du lieu soient là (Espace : entrer sans attendre les nuages). Puis ZQSD pour marcher (1,4 m/s), Maj pour courir (5 m/s), Espace pour sauter, E pour s'envoler. La pente ralentit comme de vrais marcheurs (Tobler 1993) : moitié moins vite à 20 %, presque arrêté à 45 degrés. On enjambe ce qui fait moins de 50 cm, on contourne le reste, on nage dans l'eau profonde. Les vitesses et l'œil à 1,75 m sont en haut de `Terrain.cpp`.
**Les pierres** naissent du lieu, toujours les mêmes au même endroit : leur nombre selon la taille suit une loi mesurée sur le terrain (Golombek et Rapp 1997), leur taille s'arrête à deux fois l'écart des fractures de la roche, l'ardoise donne des plaques et le granite des blocs, la moraine et les rivières des galets. Un éboulis se forme entre 15 et 40 degrés de pente. La part du sol qu'elles couvrent (`Pierres`, dans `Sol.h`) est réglée à l'œil.
**Les parois** sortent du versant au lieu de suivre une simple altitude (`Pousse`, dans `Sol.h`) : des faces cassées de 66 m à 17 cm, des bancs pour les roches en couches, des couloirs, des vires. Dans le granite, le gneiss et la lave, ce sont des dalles et des piliers, deux à trois fois plus hauts que larges, tous tournés selon les fractures du massif (`Tombe`). Les crêtes sont des blocs empilés dans le sens des fractures, avec des lames restées debout. Les tailles et les forces sont réglées à l'œil.
**Les glaciers** (`Gele`, dans `Erosion.h`) ont leur épaisseur : plus leur dessus est plat, plus ils sont épais (Nye 1951), et d'une rive à l'autre le dessus est de niveau. La glace se fend en travers là où la pente l'étire, se brise en séracs aux ruptures de pente, là où elle dépasse de ses alentours, reste lisse ailleurs, et se salit de moraine au bord. La neige couvre le dessus, la glace bleue se voit au fond des fentes.
**Les matières** sont calculées aussi (`sols.py`, deux minutes, une seule fois) : granite, lave, calcaire, grès, schiste, gravier, terre, sable et neige, chacune sur deux mètres de côté à un millimètre près. Les cristaux, les bulles, les lits, les cailloux et les rides du sable ont leur vraie taille ; reflets et contrastes sont réglés à l'œil. La carte des roches et des sols choisit la matière. Elle se pose d'après la place dans le monde, donc rien ne s'étire sur une pente ou une pierre, et un décalage d'une tache à l'autre cache la répétition. Là où deux matières se touchent, la plus haute l'emporte : la terre comble entre les cailloux, la neige tient d'abord dans les creux. Le sol mouillé, au bord de l'eau ou sous plus de 1,5 m de pluie par an, est plus sombre et plus lisse. Les parois et les éboulis ajoutent, sur plusieurs mètres, de vraies roches photographiées dans les Pyrénées et en Corse : leurs images sont dans `photos.zip`, à poser à côté du dossier `nuages`. Ce fichier n'est pas dans le dépôt ; sans lui, des roches calculées les remplacent. Au loin, les images des parois, agrandies à 60, 230 et 1100 m, séparent encore la roche, la terre et la neige. `python3 nuages/unreal/sols.py --image` en fait une planche. `photos-perdiguere.zip`, au même endroit, remplace le granite par celui du Perdiguère ; `python3 matieres.py perdiguere dossier` le refait depuis les photos. La roche rouille en bandes, le long de contacts penchés ; le lichen couvre d'abord les arêtes ; sous la limite des neiges, la neige reste dans les creux et sur les versants à l'ombre. Les seuils sont réglés à l'œil sur les photos.
**L'eau** (`Mer.ush`) laisse voir le fond au bord et prend sa couleur de la profondeur (`MerCorps`), avec l'absorption de l'eau pure mesurée par Pope et Fry (1997). Chaque lac tire sa part de farine de roche (`Farine`, dans `Sol.h`) : sans elle il est presque noir au large, avec elle d'un bleu très pâle. Les deux extrêmes, et le sable soulevé au bord de la mer, sont réglés à l'œil. Elle reflète ce qui est à l'écran, et le ciel ailleurs. La matière est opaque, percée au bord de trous que l'anticrénelage fond : la matière spéciale d'Unreal (Single Layer Water) semblait ne pas s'afficher en SM5. Si Unreal refuse une matière, `installe.py` en donne la raison.
**Les vagues** (`Mer.h`) viennent de la météo de la planète. Là où l'on est, vingt-quatre directions remontent la mer jusqu'à la côte ou jusqu'à 5000 km, avec le vent qu'il faisait quand la vague y est passée. Le modèle est celui de Kudryavtsev, Yurovskaya et Chapron (2021) : le vent pousse la vague d'autant mieux qu'il va plus vite qu'elle, les déferlantes lui reprennent presque tout, le reste l'allonge. Sa cambrure se règle en moins d'une heure, il ne reste donc qu'une inconnue par direction, sa longueur, et la croissance se résout d'un trait : le modèle complet coûte 0,02 ms par image. Par 10 m/s en pleine mer : 40 cm au bout d'une demi-heure, 90 cm en 3 heures, 2,4 m et 7,5 s en une journée, la mer formée de Pierson et Moskowitz (1964).

- **Naissance.** Sous 1,9 m/s, la viscosité éteint les rides : la mer est lisse. Au-dessus, chaque taille de vague croît à son rythme (Plant 1982) : les rides en quelques secondes, un clapot d'un mètre de long en un quart d'heure, le reste en heures. Les rafales passent sur l'eau et la rident par plaques ; sous un nuage calculé, c'est son propre vent qui compte.
- **Houle.** Quand le vent tombe ou tourne, les vagues continuent sans lui. Elles déferlent tant qu'elles sont cambrées, puis ne perdent que ce que l'air leur frotte (Ardhuin 2010), et de nouvelles vagues naissent par-dessus. Chacune voyage à sa propre vitesse.
- **Écume.** Sa part suit les mesures de Callaghan (2008), rien sous 3,7 m/s, et elle naît sur les crêtes où l'eau va le plus vite par rapport à la vague (Barthelemy 2018).

Il en sort de lui-même qu'une terre abrite et qu'un lac reste calme. Douze trains de vagues, tirés dans ce mélange, se relaient toutes les deux minutes. Près du bord (`Houle.ush`), le fond les ralentit : elles se resserrent, tournent vers la plage, grandissent, puis déferlent quand leur hauteur passe 0,78 fois le fond (McCowan 1894) et montent sur le sable (Stockdon 2006). L'écume du large suit Monahan (1980).
**Le courant** est celui qui déplace déjà la chaleur dans le climat de la planète (`Mer`, dans `planete.py`) : les grands tourbillons que le vent entretient et la dérive d'Ekman. `vie.py` l'écrit dans `courants.bin`. Il décale les vagues, emporte l'écume et le nageur ; le vent y ajoute 2 % de sa vitesse. À la nage, on monte et descend avec l'eau. Près de la mer, le coin en haut à droite donne la hauteur et la période des vagues et de la houle, et le courant.
`sol.py` réunit toutes les plaques de `./meso` dans `out/sol.bin` (270 Mo, maille de 5 km). Là où `Erosion.h` n'est pas encore passé, et pour tout ce qui est plus fin que lui, `Sol.h` calcule pendant le vol, en chaque point et toujours de la même façon : collines, arêtes, ravins, rochers qui affleurent, dunes selon le vent et le sable, lacs, plages, pierres, jusqu'à 15 cm. Le sol est découpé en carrés de 64 × 64 mailles, fins près de l'œil et larges au loin (`Terrain.cpp`, réglage `Finesse`). Sans Unreal, `essais/sol.cpp` dessine la même chose et mesure le temps : 3 à 5 ms par carré et par cœur, 900 à 1100 carrés au sol.
**Les nuages.** De haut, ce sont ceux de la météo de la planète, détaillés à mesure qu'on s'approche sans changer la part de ciel couverte. Sous 400 km d'altitude, d'autres naissent pour de bon là où tu es : `Colonne.h` lit l'air du lieu (température, humidité, vent, sol), et la simulation s'en sert sur 48 km de côté, avec le relief et la mer du dessous. Ils apparaissent entre 60 et 30 km d'altitude, restent posés au-dessus du même sol quand tu avances, et suivent l'heure et le temps de la planète. À partir de 95 km de distance, on revoit ceux de la météo.
Le temps passe vingt fois plus vite qu'en vrai près des nuages, et jusqu'à 720 fois vu de l'orbite. En haut à droite : FPS, heure, date, température, vent, pression.

**Ce qui limite le calcul.** Rien n'est simulé au-dessus de 400 km. Pendant qu'ils se forment, les nuages prennent un quart de pas par image. Ensuite, le calcul ralentit dès qu'une image dépasse 22 ms : c'est le temps qui passe moins vite, pas l'image qui saute.

Limites : une seule houle par direction ; la taille et la force des rafales sont réglées à l'œil ; les vagues se resserrent comme sur une plage à 5 %, quelle que soit la vraie pente, et ne contournent pas les îles ; il n'y a ni marées ni courants de plage ; rien n'est troublé sous l'eau quand on plonge ; les lits du grès et du schiste sont toujours horizontaux, la pluie qui tombe ne mouille pas encore le sol. Les rivières n'ont pas de vraie chute d'eau : une marche les fait seulement blanchir, et leur débit est celui d'une année moyenne. Le jeu garde 300 carreaux de relief fin par visite, puis n'en creuse plus. Ni éclairs, ni reflet des nuages dans l'eau, ni ombre des nuages lointains sur le sol. Le domaine de 48 km se répète jusqu'à 95 km. La météo des nuages proches vient des mailles de 96 km de la planète.

### La planète vue de l'espace

```bash
python3 nuages/unreal/globe.py              # depuis la racine, après ./planete 8 && ./terre et installe.py
python3 nuages/unreal/globe.py --apercu     # sans Unreal : du globe entier à 500 km du sol, dans nuages/rendu/globe.png. Avec --film, deux jours en vidéo
python3 nuages/unreal/globe.py --zone 14 -106   # latitude (de -18 à 18) et longitude de la zone détaillée
```

Le script calcule 24 jours de météo, puis un film de deux jours : les nuages affinés, une image toutes les 3 heures. Il crée et ouvre ensuite la carte `Nuages/Globe`. La première fois prend environ 40 minutes ; ensuite la météo est gardée, et `--neuf` la refait.
Un matériau (`Globe.ush`) trace la planète pour chaque pixel : relief, mer et reflet du soleil, trois étages de nuages avec leur ombre, air bleu au bord. Un centimètre d'Unreal vaut un kilomètre. Entre deux images, le vent calculé porte les nuages, et le soleil fait le tour en un jour. L'œil tourne avec la planète, pour pouvoir s'approcher du sol. `Soleil` et `Eclat` se règlent dans `M_Globe` ; `VITESSE` (heures de météo par seconde) en haut de `globe.py`.

**Voler autour du globe.** ZQSD ou flèches, souris pour regarder, E ou Espace pour monter, A ou Ctrl pour descendre, Maj pour aller trois fois plus vite. La vitesse suit l'altitude, et le vol s'arrête à 30 km du sol. En haut à droite : FPS, puis l'heure solaire, la date, la température, le vent (vers 100 m) et la pression, au sol sous toi (`Globe.cpp`).

Limites : le film reprend au début après deux jours, avec un fondu, et le détail s'arrête à 10 km hors de la zone.

**La zone détaillée.** Autour d'un point (par défaut la plus forte tempête tropicale du moment, sinon une côte montagneuse), sur 1000 km de rayon, le relief passe à 1 km (`./meso zone`) et la météo à 22 km : les mêmes mailles que le globe, resserrées à cet endroit (Schmidt 1977). Elle part de la même météo que le globe, trois jours avant le film, et la suit par ses bords. En son centre elle est libre. Le dessin passe de l'un à l'autre en fondu. Changer de zone garde la météo du globe et ne refait que la zone (une dizaine de minutes).

**Les cyclones de la planète.** Personne ne les pose. Un orage avale en montant un peu de l'air voisin (`MELE` dans `planete.c`) : il ne tient que dans l'air humide, les orages se groupent, et une dépression au-dessus d'une mer chaude peut grandir (Zhao, Held et Lin 2012). Sur les mailles de 96 km du globe elle reste une tempête tropicale ; dans la zone, à 22 km, elle se creuse davantage. Il n'y en a pas toujours une : cela dépend de la mer, de l'humidité et du vent en altitude.

**Le ciel.** Règle le soleil à la main (sous l'horizon : étoiles, Voie lactée, lune), ou coche « Heure et saisons ». L'heure, la date et la latitude placent alors le soleil, et la lune en face. Un jour dure d'une minute à une heure, ou suit l'heure du nuage ; une saison dure de 1 à 30 jours, ou la date ne bouge pas.
La saison change l'air du calcul lui-même : chaque scène est prise au plus chaud de l'année, et l'hiver lui ôte jusqu'à 22 °C à 45° de latitude, à humidité relative égale (`SAISON` dans `nuage.comp`). S'il gèle près du sol, il neige. Les bois roussissent en automne, la neige tient au-dessus d'une altitude qui descend avec le froid.

**Neige, grésil, grêle.** Une seule glace tombe dans le calcul ; sa vitesse suit ce qu'elle est : des flocons à 1 m/s là où elle est rare et l'air sous zéro, du grésil à 4 ou 5 m/s, des grêlons à 12 m/s au cœur des orages (Lin et al. 1983, `tombe` dans `nuage.comp`). Autour de toi, les flocons se balancent et grossissent près de 0 °C, les grêlons rebondissent. Le sol blanchit puis fond, et au-delà de 7 m/s le vent relève la neige.
La neige ne fait pas de bruit : elle étouffe les aigus du vent et du tonnerre. Le blizzard, lui, crisse. La grêle est un vrai enregistrement.

**Points de vue, lumières, vol.** L'onglet « Ciel » t'emmène près du nuage, dessous, dedans, au-dessus, loin ou très loin, et pose six lumières toutes prêtes. La vitesse de vol se règle au menu ou à la molette, jusqu'à 20 km/s ; Maj la multiplie par 6.

**Emporté par le vent** : la case « Emporté et secoué par le vent » du menu lâche la caméra dans le vent calculé là où elle est. Une brise la pousse doucement, une ascendance la soulève, une tornade l'arrache et la fait tourner autour d'elle. Près du sol, elle tient jusqu'à 90 km/h de vent. On peut toujours voler contre lui. La case est décochée au départ.

**Remonter le temps** : garde R appuyé, ou coche « Revenir en arrière ». Le jeu garde les images déjà calculées, dans 1,2 Go de mémoire vidéo : quelques minutes de météo, moins si les mailles sont fines. La vue scientifique, elle, reste au présent.

**La pluie** est faite de vraies gouttes en trois dimensions (`Pluie.usf`), là où le calcul en a. Leur nombre et leur taille suivent l'intensité (Marshall et Palmer), leur vitesse de chute suit leur taille, et le vent calculé les emporte. Une goutte vibre en tombant, donc son trait est fait de perles ; trop près de l'objectif, elle devient une tache floue. Un grêlon est éclairé d'en haut, un flocon est un paquet de cristaux irrégulier. Les gouttes éclaboussent, la grêle rebondit, la terre fonce et garde des flaques.

Le menu a cinq scènes (`MENU` dans `unreal/catalogue.py`). Toutes s'ouvrent à l'instant zéro, sans un nuage, sauf le cyclone, déjà formé :
- **cumulonimbus**, **supercellule** : une grosse bulle d'air tiède dans un air instable ; pour la supercellule, un vent qui change avec l'altitude ;
- **tornade** : la même chose sous une large rotation, 12 m/s à 1,5 km ;
- **cyclone** : une mer à 30 °C et une dépression tropicale, menées six heures à l'installation. L'œil, son mur, les bandes de pluie et l'air sec entre elles viennent du calcul ;
- **mer chaude** : une mer à 30 °C sous un air calme.

Les autres types de nuages (cumulus, stratus, cirrus…) restent dans `catalogue.py` pour les essais et l'atelier : ajoute leur clé à `MENU` pour les revoir. 

**La finesse du calcul** se règle dans l'onglet « Ciel », avec deux curseurs, puis « Refaire la scène » : elle repart de zéro sur les nouvelles mailles et s'ajoute à « Mes scènes ».
- **Forme des nuages** : la plus petite maille, au milieu de la scène. Celles du bord s'élargissent d'autant, 27 fois au plus : pour descendre encore, ajoute des mailles.
- **Phénomènes** : le nombre de mailles par côté. Plus il y en a, plus les orages, les bandes de pluie et le mur se dessinent loin du centre.

Le menu affiche la largeur des mailles, la mémoire et le coût par rapport à la scène d'origine. Au-delà de 12 millions de mailles il refuse. Si la carte ne suit plus, le temps ralentit, pas l'image.

`FINESSE=1.5 python3 unreal/installe.py` resserre toutes les mailles 1,5 fois ; `FINESSE=0.75` allège si l'image rame.

**L'atelier**, dans le menu, crée tes propres scènes. Pars d'une scène, change son air (température, humidité, stabilité, vent, rotation…) et la finesse du calcul, donne un nom, puis « Générer ». Le jeu lance `unreal/atelier.py`, qui calcule le nuage sur ta carte pendant que la scène ouverte continue ; la nouvelle s'ouvre ensuite toute seule, avec ton point de vue et ton soleil du moment. Les réglages d'aspect (relief, bords, opacité) agissent tout de suite, sans rien recalculer.
Chaque recette est gardée dans `unreal/mes_scenes` et survit aux mises à jour ; le même nom remplace la scène, effacer le fichier la retire à la prochaine installation. « Ébauche rapide » fait naître le nuage sur des mailles 1,5 fois plus larges avant de les resserrer : c'est ainsi que la tornade garde sa trompe avec des mailles fines.

**Le bac à sable** a son onglet. Choisis un outil, clique sur le sol pour poser l'objet, garde appuyé pour le déplacer, règle-le à droite (force, longueur, largeur, orientation, épaisseur d'air), Suppr pour l'enlever, « Remettre » pour le retrouver. Clic droit : regarder. Tout agit pendant que l'air tourne :
- chaleur, froid, air humide, air sec : l'air de la zone est mené vers cette température ou cette humidité en 5 minutes de scène ;
- dépression, anticyclone : une poussée horizontale près du sol, qui s'éteint avec l'altitude ; l'air converge et monte, ou descend et s'écarte ;
- montagne : l'air la contourne et la franchit, et ses versants au soleil chauffent plus que les autres ;
- eau : elle évapore et reste plus fraîche que la terre, d'où des brises ;
- vent : force et direction, pour tout le domaine.

Le bac fait 20 km de côté, avec des mailles de 128 m : pour l'air, une montagne est un escalier de marches de 128 m. Il est gardé dans `Saved/nuages_bac.txt` du projet ; une scène de l'atelier qui en vient a son propre fichier. Les textures du sol et de l'eau sont provisoires, et la vue scientifique coupe à travers le relief sans le montrer.

**V** ouvre la vue scientifique. Elle montre tout le volume calculé, pas seulement une tranche, et ses couches se superposent :
- la couleur de l'air : température (avec une surface tous les quelques degrés), écart de température, vent, pression, humidité, montée de l'air ou eau ;
- les lignes de vent, partout, qui avancent dans le sens du vent ; leur couleur donne la vitesse, et elles sont plus vives là où l'air monte ou descend ;
- des surfaces de même pression, violettes où elle est basse, blanches où elle est haute. C'est l'écart avec l'air au repos : la pression totale ne montrerait que l'altitude ;
- le bord du nuage. Le nuage lui-même, avec son ombre, se garde ou se cache (« Garder le nuage ») ; il revient quand on ferme la vue.

Elle se pose dans le ciel, ou à part sur la moitié droite de l'écran, où tout le domaine tient dans une boîte. « Des coupes » rend les deux tranches, plus précises pour lire une valeur (`Nuages/Shaders/Science.usf`).

Les éclairs suivent la charge calculée dans le nuage. Leur forme vient du modèle de claquage diélectrique (`Foudre.h`) : la décharge avance là où le champ est le plus fort, avec une part de hasard. Les branches ne brillent qu'au premier coup, les suivants repassent par le tronc.
Ce modèle donne aussi les formes rares : vers un autre nuage, vers l'air, positif, par ciel bleu, ascendant, araignée, en chapelet, en boule. Au-dessus de l'orage, la nuit : farfadets, halo, elfe, jet bleu, jet géant. Un gros éclair positif déclenche parfois les trois premiers, comme en vrai. L'onglet « Ciel » les lance à la demande.
Leur couleur est celle de l'azote, donc de la pression de l'air : violette près du sol, bleue au-dessus des nuages, rouge seulement au-delà de 50 km, où l'air est trop rare pour éteindre son rouge. Un farfadet ou un jet géant change donc de couleur sur sa hauteur (`Azote` dans `Foudre.h`). Un coup au sol reste presque blanc au cœur, et tire vers ce violet quand son courant est fort.
Un farfadet dure 10 ms et un elfe 1 ms : ils sont étirés pour être visibles.
Leur couleur va du blanc doré (courant faible) au bleu violet (courant fort), rougit quand le canal refroidit, et vire à l'orange au loin, quand l'air a mangé le bleu.
Le tonnerre (`Son.h`) est fait à partir de cette forme : chaque bout de canal envoie son onde, qui arrive à 340 m/s. Sa pression part de 10 Pa à 1 km (114 dB) et baisse de 20 log10 de la distance ; l'air en prend 1 dB par km. Le volume suit cette pression et se ferme en douceur à 20 km (`Entendu`, `PORTEE`). Chaque tonnerre garde son niveau : plusieurs s'ajoutent, aucun n'en coupe un autre. De loin, les claquements se fondent dans le roulement. La pluie et le vent s'effacent un moment derrière un coup. De vrais enregistrements lui donnent sa matière.
Le projet passe en niveau graphique SM5 sous Linux, car SM6 exige une carte plus récente que les RX 5000 (sans SM6, pas de Nanite).

Le rendu est le nôtre (`Nuages/Shaders/Rendu.ush`), d'après *Nubis Cubed* (Schneider, SIGGRAPH 2023) : grands pas dans le vide, petits pas près de la surface, lumière calculée d'avance dans la grille.
À chaque image, un pixel de nuage sur quatre est recalculé et les autres suivent la caméra (`Vue.usf`). Les orages ont des mailles fines au centre et quatre fois plus larges aux bords (`ETIRE` dans `catalogue.py`) ; le domaine les suit.

Pour aller plus vite, le pas de temps est le plus long qui reste stable (1,2 maille parcourue ; il diverge à 1,53), et les rayons traversent l'air clair d'un bond grâce à une carte de distances rangée dans l'image du nuage (`NuageVide`).

La surface des nuages simulés est calculée deux fois plus finement que leur cœur : dans une mince peau, et autour des poches, chaleur et eau suivent le vent sur des mailles deux fois plus petites, puis sont recalées sur la grille (`FIN`, `RECOLLE` et `PEAU` dans `Montre.ush`). Le vent, lui, reste celui de la grille. Le cyclone n'a pas de peau. `python3 unreal/apercu.py --test` vérifie que l'eau s'y conserve.

La texture du nuage dépend de l'air, jamais de la scène (`humeur` dans `Montre.ush`). À chaque endroit, le calcul donne quatre valeurs :
- la taille des plus gros bourgeons : elle grandit avec les remous et avec la hauteur que l'air a déjà gravie. La base reste donc lisse et le sommet bourgeonne ;
- la force des stries : des couches d'air soulevées sans être brassées s'empilent en assiettes. Leur dessin suit l'altitude d'où vient l'air, retrouvée grâce à son eau ;
- la part de glace, qui adoucit les bords ;
- cette altitude d'origine.

L'arcus et le nuage-mur ne sont pas dessinés. La pluie refroidit l'air et le charge d'eau. Cet air s'étale au sol et soulève devant lui l'air chaud : c'est l'étagère. Quand l'orage le ravale, il condense plus bas que le reste : c'est le nuage-mur. Il faut pour cela un air humide à 2 km (réglage `ASSECHE`, profil de Weisman et Klemp, 1982).

La scène « Passage du front » (hors du menu : `supercellule-front`) laisse la caméra posée au sol (`pose=1` dans `catalogue.py`) : l'étagère arrive, la rafale souffle, la température chute, puis la pluie tombe.

La scène « Tornade » du menu (`mesocyclone`) s'ouvre sous une supercellule entière, déjà formée. À l'installation, l'orage vit d'abord 30 minutes sur des mailles larges, avec le vent des supercellules à tornade mesurées par la campagne VORTEX2 (Coffer et Parker, 2017) : il tourne sur les 800 premiers mètres (`TOURNANT`). Le calcul cherche ensuite où l'air monte et tourne le plus, resserre ses mailles à 19 m à cet endroit et laisse la tornade se nouer pendant cinq minutes. La caméra se pose à 1,6 km, du côté où la pluie la cache le moins.

Une chose est donnée au passage : `circulation`, un supplément de rotation près du sol, sous l'ascendance (6 × 10⁴ m²/s, environ 10 m/s de vent à 700 m du centre). Les mailles de 100 m de la première étape en perdent trop : sans ce supplément, les tourbillons essayés n'ont pas dépassé 25 m/s. Le resserrement, la chute de pression, le nuage-mur, l'entonnoir et la poussière sont calculés. `circulation=0` dans `catalogue.py` laisse l'orage se débrouiller seul.

La supercellule existe en trois airs de départ : classique, sèche (peu de pluie, base haute) et noyée (pluie partout, dessous bleu-vert). Seuls l'humidité, la stabilité et le vent changent.

Avec les mêmes réglages, un lenticulaire sort lisse et feuilleté, une tour d'orage en chou-fleur. Il reste des réglages d'aspect par scène pour les couches minces (`vapeur`, `relief`, `bourgeons` dans `catalogue.py`).

Sous un orage épais, l'eau retient le rouge et laisse passer le bleu-vert (`NuageEau`, absorption mesurée par Pope et Fry en 1997) : la teinte vient seule, là où le nuage est assez épais. L'air et le sol à l'ombre s'assombrissent aussi (`NuageOmbre`, `NuageVoute`).

Dans Unreal, la trompe de la tornade n'est pas dessinée : c'est le nuage calculé. Les mailles font 20 m au cœur, en largeur comme en hauteur (`ETIRE`, `ETIRE_Z`), et la condensation tient compte de la baisse de pression du tourbillon (`CREUX`). Elle naît, se tord et disparaît selon le vent et l'humidité, donc sa forme n'est jamais garantie. `python3 unreal/exporte.py --test` vérifie que l'eau se conserve et que la baisse de pression fait descendre le nuage.
La lumière qui rebondit dans le nuage suit une formule rapide, calée sur un lancer de photons dans nos propres congestus et orages ; les gouttes diffusent d'après la théorie de Mie (Jendersie et d'Eon, SIGGRAPH 2023). L'exposition se règle sur les hautes lumières, sans brûler un nuage en plein soleil.
Le son du vent est calculé en direct à partir du vent du nuage, jamais de tes déplacements. Huit sources entourent la tête : les rafales passent de l'une à l'autre, le souffle monte, puis les obstacles hurlent et sifflent de plus en plus haut. Une tornade gronde du côté où elle se trouve, jusqu'à quelques kilomètres. Au casque, on entend bien d'où ça vient.
`python3 unreal/ecoute.py` écrit ces sons et des formes d'éclairs dans `unreal/apercu`, sans Unreal et avec le même code.

**L'eau.** La mer, les lacs et les flaques renvoient les vrais nuages : un rayon sur seize pixels rebondit sur la surface dans le même nuage calculé (`Vue.usf`, passe 3), puis les vagues déforment ce reflet. Le vent donne leur pente (Cox et Munk 1954), leur vitesse et la part d'écume (Monahan et Muircheartaigh 1980). C'est une nappe : on ne plonge pas. Les montagnes du bac à sable et l'horizon lointain ne s'y reflètent pas encore, et le cap des vagues ne suit pas celui du vent.

**L'horizon lointain.** Un orage est calculé en détail sur une cinquantaine de kilomètres. Autour, un second calcul prend le même air sur 120 km, avec des mailles de 625 m, et avance en même temps (`lointain` dans `exporte.py`, un fichier `.loin.bin` par scène). Ses orages naissent d'où l'air le permet, sous des taches de sol chaud posées au hasard. Le jeu répète ce domaine trois fois dans chaque sens, soit 180 km de vue. Les cumulus et les couches, eux, se répètent jusqu'à l'horizon. La Terre est ronde : à 200 km, les 3 premiers kilomètres d'un orage sont cachés. Limites : les nuages lointains ne font ni éclair ni ombre au sol, et ce qui passe d'un domaine à l'autre ne s'y retrouve pas.

Lumière : rayons entre les nuages, bases plus rouges que les sommets au couchant, liserés à contre-jour, arc-en-ciel à 42° dans la pluie (dans le ciel seulement, pas sous l'horizon), halo à 22° dans la glace, éclairs vus à travers le nuage.
`python3 unreal/apercu.py orage 30 144` (scène, minutes, mailles) montre une scène sans Unreal, avec exactement ces shaders, et mesure le grain.
Tonnerres, pluie et grêle sont de vrais enregistrements, libres de droits (`unreal/sons/SOURCES.md` dit d'où ils viennent et comment en ajouter). Chaque éclair en joue un entier, choisi selon sa distance. Rien n'est écrêté : un limiteur baisse le volume quand tout s'additionne. Le menu règle à part « Son », « Tonnerre » et « Vent ».

Le soleil du menu chauffe aussi le sol des scènes qui en vivent (cumulus, congestus, cumulonimbus, tornade) : la nuit, les cumulus ne sont plus nourris. Au-delà de 20 m/s au ras du sol, le vent calculé soulève la poussière, et les ascendances la portent plus haut.

Pour l'instant : sol plat (champs, bois ou mer dessinés par `Nuages/Shaders/Sol.ush`, avec cimes, touffes et mottes de près ; la pente des vagues suit la loi de Cox et Munk, pour un vent de 7 m/s), et la montagne du lenticulaire agit sur l'air mais ne se voit pas (celles du bac à sable, si).

## Vérifier

```bash
python3 unreal/essaie.py     # tout le plugin, sans Unreal : C++ compilé avec un faux moteur, shaders, sons (« rapide » saute les simulations)
python3 nuage.py --test      # base du nuage, eau et énergie conservées, air au repos
python3 nuage.py --equilibre # à la longue, pluie = évaporation (quelques minutes)
python3 planete.py --test ; python3 monde.py --test   # conservation, tour du monde
python3 unreal/installe.py --test   # la vraie installation, essayée à blanc
python3 unreal/reprise.py    # dessin partiel des nuages compare au dessin complet, apres apercu.py orage et stratocumulus
python3 carte.py             # la carte graphique trouve-t-elle le meme resultat que le processeur, et combien de fois plus vite
```

## Fichiers

- `nuage.py`, `nuage.c` : simulation de l'air, de l'eau, de la pluie et de la glace
- `simd.h` : calcul vectoriel AVX2 ou AVX-512 (processeur de 2015 ou plus récent)
- `carte.py`, `nuage.comp` : la même simulation sur la carte graphique (OpenGL 4.3), utilisée d'office si elle est là ; `CARTE = 0` garde le processeur
- `planete.py`, `planete.c` : la planète ; `monde.py` : le domaine fin qui suit le joueur
- `unreal/` : plugin Unreal ; `traduit.py` tire ses shaders de `nuage.comp`, `exporte.py` prépare les départs, `bruitages.py` les sons, `sols.py` les matières du sol, `scene.py` crée la carte

