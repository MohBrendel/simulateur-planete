# simulateur-planete

Une planète née de ses plaques, avec sa météo et ses nuages, à visiter dans Unreal Engine 5.8.

```bash
pip install -r nuages/requirements.txt
bash compile.sh planete terre
./planete 8 && ./terre                      # la planète 8, dans out/terre.bin (3 à 5 minutes)
python3 nuages/planete.py 5 out/terre.bin   # cinq jours de météo dessus, dans nuages/rendu/planete.png
python3 nuages/unreal/installe.py           # les nuages dans Unreal (Unreal fermé), à relancer après chaque git pull
python3 nuages/unreal/genere.py             # le menu « Générer ma planète », dans Unreal
python3 nuages/unreal/visite.py             # la visite, de l'espace jusqu'au sol
```

- **La planète** : les programmes de la racine. Mode d'emploi dans `LISEZMOI.md`, état du projet dans `REPRISE.md`.
- **Les nuages** : le dossier `nuages/`, repris de `nuage-simulation` avec son historique. Mode d'emploi dans `nuages/README.md`.

Les écarts avec la vraie Terre sont dans `REPRISE.md`.
