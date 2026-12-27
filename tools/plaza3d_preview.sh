#!/bin/sh
# Builds and runs tools/plaza3d_preview.c: tools/plaza3d_preview.sh outdir [world] [d|n|dn] [views]
cd "$(dirname "$0")/.." || exit 1
O=${BUILD:-/tmp/plaza3d}; mkdir -p "$O" "$1"
F="-O2 -w -DSCENERY_PREVIEW -Itools -Isource"
SRC="cave3d amb3d worldsky skythings skyart_haven skyart_crimson skyart_frost skyart_fungal skyart_celestial boss3d cart3d mesh3d tex3d facades facades_scn facades_riv scenery riverside blockart blockart_cracks blockart_data
 blockart_hd deco3d celdeco3d places3d wares3d shard3d boards3d font_data vox3d actors3d portals3d wall3d pets3d wardrobe3d shopkeep3d shops3d
 toolmat3d trophy3d wx3d bigjob3d fishart rebmods bldg3d bldg3d_tex entrance3d petcorner3d shopkit3d shoptex3d shoprooms3d keyart
 plaza3d plaza3d_tex plaza3d_rim"
for f in $SRC; do [ -f source/$f.c ] && { [ "$O/$f.o" -nt source/$f.c ] || echo $f; }; done | xargs -r -P 4 -I{} gcc $F -c source/{}.c -o "$O"/{}.o || exit 1
gcc $F -DW=${PW:-800} -DH=${PH:-480} -c tools/plaza3d_preview.c -o "$O/main.o" && gcc "$O"/*.o -lm -lz -o "$O/run" 2>&1 | grep undefined | sort -u
"$O/run" "$@"
