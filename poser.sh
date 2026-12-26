# poser.sh cx cy outN : pierrier fin sur 70 m, calibres moyens sur 420 m, gros blocs jusqu'à 700 m, pièces de crête
D=$3;(./blocs $1 $2 70 .035 0 $D/blocs_a.bin;./blocs crete 0 0 0 0 $D/blocs_d.bin)|tail -n 1 &
./blocs $1 $2 420 .14 68 $D/blocs_b.bin|tail -n 1;./blocs $1 $2 1450 .33 418 $D/blocs_c.bin|tail -n 1;wait
# Ordessa : corniches amincies par le calcul de paroi, on repose les blocs sur la roche telle qu'elle est maillée
if [ "$D" = out5 ] || { [ "$D" = out6 ] && grep -q "^0 " out6/site.txt; };then for q in a b c d;do ./paroi ${D#out} pose $D/blocs_$q.bin >/dev/null;done;fi
