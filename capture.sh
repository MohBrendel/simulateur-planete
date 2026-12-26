# capture.sh site cx cy tx ty tz oeil cote_soleil focale nom hauteur_soleil expo [options de scene.py] -> fin/nom.png
S=$1 D=out${1#0} N=${10} E=${12};bash poser.sh $2 $3 $D >/dev/null
python3 scene.py site=$S cx=$2 cy=$3 tx=$4 ty=$5 tz=$6 eye=$7 cote=$8 lens=$9 el=${11} exp=$E brume=16000 w=1280 h=860 spp=24 k=.0036 lmin=.035 "out=fin/$N.png" "${@:13}" > /tmp/capture.log 2>&1;grep -E "rror|Ko [0-9]" /tmp/capture.log
