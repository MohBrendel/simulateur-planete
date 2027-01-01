# Calcul strict : avec -ffast-math, la moindre retouche du code changeait les arrondis, que l'érosion amplifie jusqu'à déplacer les montagnes.
cd "$(dirname "$0")"; mkdir -p out fin; for p in ${@:-planete terre poles meso relief paroi glace blocs}; do g++ -O3 -march=${MARCH:-native} -fopenmp -std=c++20 -fno-math-errno -ffp-contract=off $p.cpp -o $p || exit 1; done
