#!/bin/sh
# Redraws the HOME Menu icon and banner picture and renders the jingle again.
# Run from anywhere on a PC: assets/tools/make_home_art.sh
# Needs gcc and python3 with numpy + Pillow. devkitPro is not needed.
set -e
cd "$(dirname "$0")/../.."
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT

FILES="cave3d amb3d boss3d cart3d mesh3d tex3d facades facades_scn facades_riv scenery riverside
blockart blockart_data blockart_hd blockart_cracks actors3d pets3d portals3d wardrobe3d places3d deco3d celdeco3d wall3d
boards3d font_data toolmat3d bossmech bigjob3d trophy3d shops3d shopkeep3d rebmods fishart itemart
cavefx vox3d wx3d wares3d"
for f in $FILES; do
    # home_art_dump.c stands in for these, to write down every body part the game draws
    case $f in
        vox3d) D=-DvoxDraw=voxDrawGame ;;
        actors3d) D=-DmeshBoxView=bannerSeesAll ;;
        cart3d) D="-DmeshBoxView=bannerSeesAll -Dc3pLight=bannerLight" ;;
        *) D= ;;
    esac
    echo "-O1 -w -DSCENERY_PREVIEW -Itools -Isource $D -c source/$f.c -o $T/$f.o"
done | xargs -P 4 -L 1 gcc
gcc -O1 -w -DSCENERY_PREVIEW -Itools -Isource tools/home_art_dump.c "$T"/*.o -lm -o "$T/dump"
"$T/dump" "$T"
python3 assets/tools/icon_art.py "$T" assets

gcc -O2 -o "$T/jingle" assets/tools/banner_jingle.c -lm
"$T/jingle" assets/banner_jingle.wav
