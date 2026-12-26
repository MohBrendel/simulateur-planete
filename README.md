# simulateur-planete

Une planète née de ses plaques, avec sa météo et ses nuages, à visiter dans Unreal Engine 5.8.

```bash
pip install -r nuages/requirements.txt
bash compile.sh planete terre
./planete 8 && ./terre                      # la planète 8, dans out/terre.bin (3 à 5 minutes)
python3 nuages/planete.py 5 out/terre.bin   # cinq jours de météo dessus, dans nuages/rendu/planete.png
python3 nuages/unreal/installe.py           # les nuages dans Unreal (Unreal fermé), à relancer après chaque git pull
```

- **La planète** : les programmes de la racine. Mode d'emploi dans `LISEZMOI.md`, état du projet dans `REPRISE.md`.
- **Les nuages** : le dossier `nuages/`, repris de `nuage-simulation` avec son historique. Mode d'emploi dans `nuages/README.md`.

Limites : Unreal ne montre pas encore la planète entière, seulement des scènes de nuages. Une partie du relief écrit après le 26 décembre, 1 h 57 est encore à refaire (points chauds, vieilles chaînes, anciennes calottes). `plus-recent/meso.cpp` attend un fichier `out/structure.bin` que `terre.cpp` n'écrit pas encore.
