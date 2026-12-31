#!/bin/bash
# rapido.sh DIR : cambia en el C generado las operaciones repetidas por sus atajos (x64rapido.h). Se puede repetir sin danno.
AQUI=$(cd "$(dirname "$0")"; pwd); cd "$1" || exit 1
sed -i -E 's/=G_(1ac0|1b70|1910|9310|4700|36b0|35f0|37d0|194860|1a40|9010|9210|6600|1bee50|1bbacd0|1cd240|1c9e00|1ca2e0)\(/=R_\1(/g
s/=N_(2228a30|2228340|2226fa0|224d760|224e880|224f920|224fe00|224fb30|224f5a0|2250710|2242f30)\(/=RN_\1(/g
s/=N_(2240580|22404d0|2243470|223cc30|2256ac0|2258b70|225afe0)\([^;]*\);/=0;/g
s/=CALLN\((L64\(\(uint32_t\)\(\(uint32_t\)rax\+(8|16)\)\)),/=RVAR(\1,/g
s/^#include "protos.h"$/#include "protos.h"\n#include "x64rapido.h"/' f*.c
sed -i 'N;/^#include "x64rapido.h"\n#include "x64rapido.h"$/D;P;D' f*.c
PY=python3; python3 -c 1 2>/dev/null || PY=python; $PY "$AQUI/rapido.py" .
$PY "$AQUI/directos.py" .
# marcador: las franjas del cartel WARNING se calculan aunque esten fuera de la pantalla (360 piezas por fotograma)
# (el archivo en que cae cada etiqueta cambia con el reparto de la traduccion: se busca)
if ! grep -q r_avisoFuera f*.c; then f=$(grep -l '^L_1b799b0:;$' f*.c) || { echo "falta L_1b799b0"; exit 1; }
sed -i 's/^L_1b799b0:;$/L_1b799b0:;\n if(r_avisoFuera((uint32_t)L64((uint32_t)rbp+1576u),(uint32_t)L64((uint32_t)rbp+808u))) S64((uint32_t)rbp+808u,0x4000000000000000ull);/' $f; fi
grep -q r_avisoFuera f*.c || { echo "no entro r_avisoFuera"; exit 1; }
# dialogos: busqueda de simbolos redondos letra a letra
if ! grep -q r_sinSimbolo f*.c; then f=$(grep -l '^L_1640828:;$' f*.c) || { echo "falta L_1640828"; exit 1; }
sed -i 's/^L_1640828:;$/L_1640828:;\n r_sinSimbolo((uint32_t)L64((uint32_t)rbp+776u),(uint32_t)rbp);/' $f; fi
grep -q r_sinSimbolo f*.c || { echo "no entro r_sinSimbolo"; exit 1; }
