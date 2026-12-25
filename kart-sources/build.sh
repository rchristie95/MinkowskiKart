#!/bin/bash
# build.sh kart...  Builds in the background Blender, waits, shows the logs.
cd "$(dirname "$0")/../BlenderConversionScripts"
B="${BLENDER:-$(command -v blender-launcher.exe || command -v blender)}"
for k in "$@"; do : > ../kart-sources/$k/build.log; "$B" --background --factory-startup --python run_build.py -- $k >/dev/null 2>&1 & done
for k in "$@"; do
  for i in $(seq 90); do grep -q "^finished\|^Traceback" ../kart-sources/$k/build.log && break; sleep 1; done
  echo "== $k"; sleep 0.3; grep -v 'INFO\|^WARNING .* target' ../kart-sources/$k/build.log; grep '^WARNING .* target' ../kart-sources/$k/build.log | awk -F'[: ]+' '{d=$5-$8; k=$2" "$3; n[k]++; if(d>m[k])m[k]=d} END{for(k in n)print "  short:",k,n[k],m[k]}'
done
for k in "$@"; do case $k in einstein|maxwell|feynman) python add_hair.py $k;; esac; done
