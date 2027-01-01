# simulateur-planete

Une planète née de ses plaques, avec sa météo et ses nuages, à visiter dans Unreal Engine 5.8.

```bash
pip install -r nuages/requirements.txt
bash compile.sh planete terre
./planete 8 && ./terre                      # la planète 8, dans out/terre.bin (3 à 5 minutes)
python3 nuages/planete.py 5 out/terre.bin   # cinq jours de météo dessus, dans nuages/rendu/planete.png
python3 nuages/unreal/installe.py           # tout le reste, dans Unreal (Unreal fermé), à relancer après chaque git pull
python3 nuages/unreal/installe.py --jeu     # le même programme, sans l'éditeur ni ce dépôt
```

Le programme s'ouvre sur un accueil : visiter la planète, en générer une autre, ou le simulateur de nuages. Il lance lui-même les calculs.

- **La planète** : les programmes de la racine. Mode d'emploi dans `LISEZMOI.md`, état du projet dans `REPRISE.md`.
- **Les nuages** : le dossier `nuages/`, repris de `nuage-simulation` avec son historique. Mode d'emploi dans `nuages/README.md`.

Les écarts avec la vraie Terre sont dans `REPRISE.md`.
