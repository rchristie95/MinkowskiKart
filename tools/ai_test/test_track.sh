#!/bin/bash

for track in double_slit gedankenring karticle_kollider mobius_track penrose_descent spontaneous_breakdown_race wormhole_worlds; do
 echo "Testing $track"
   $1 --log=0 -R     \
       --aiNP=nolok,nolok,nolok,nolok,nolok,nolok,nolok,nolok,nolok,nolok,nolok,nolok,nolok,nolok,nolok \
       --track=$track --difficulty=3 --type=1 --test-ai=2   \
       --profile-laps=10  --no-graphics > stdout.$track
done
