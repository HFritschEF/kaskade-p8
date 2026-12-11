#!/bin/bash
# Misst alle Presets mit der echten FM-1-Engine (Host-Build) und gleicht LEVEL an.
set -e
H=$(cd "$(dirname "$0")" && pwd); R=$H/../..; T=$(mktemp -d)
for pass in 1 2 3; do
  python3 $H/gen_presets.py >/dev/null
  gcc -O2 -std=c11 -DFM1_HOST_TEST -DKASKADE_NORMALIZE -I$R/app -I$R/sdk/include -I$R/app/synth $H/ktest.c $R/app/kaskade.c -lm -o $T/k
  $T/k measure > $T/m.txt
  python3 - $H $T/m.txt <<'PY'
import json,sys,os
h=sys.argv[1]; f=os.path.join(h,'fm_trim.json')
trim=json.load(open(f)) if os.path.exists(f) else {}
src=open(os.path.join(h,'..','..','app','kaskade_presets.inc')).read()
mp=json.load(open(os.path.join(h,'kp_map.json')))
for line in open(sys.argv[2]):
    i,db,pk=line.split(); i=mp[int(i)]; db=float(db); pk=float(pk)
    perc=pk>0 and db-20*__import__('math').log10(pk)>11   # hohe Spitzen = perkussiv
    target=-18.5 if perc else -16.5   # Ausgang seit dem Entfernen von SPREAD +3 dB
    d=target-db
    if pk*10**(d/20)>0.95: d=20*__import__('math').log10(0.95/pk)
    trim[str(i)]=round(trim.get(str(i),0)+d*0.9,1)
json.dump(trim,open(f,'w'),indent=0)
PY
done
python3 $H/gen_presets.py
$T/k | head -3
