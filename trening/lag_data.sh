#!/bin/bash
# lag_data.sh <runde> <antall per prosess> <noder> <stockfish med "merk"-kommando>
# Selvspill -> fasit fra Stockfish sin statiske vurdering -> binærfil.
set -e
cd "$(dirname "$0")/.."
K=$(nproc)
for p in $(seq $K); do
  ( T=data/r$1_$p
    ./motor/gambitsjakk datagen data/trening.fen $2 $(($1 * 100 + p)) $3 $T.txt
    printf "merk $T.txt $T.m\nquit\n" | "$4" > /dev/null
    ./motor/gambitsjakk pakk $T.m $T.bin
    rm $T.txt $T.m ) &
done
wait
