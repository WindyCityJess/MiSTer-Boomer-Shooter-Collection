#!/bin/sh
# Console Mode art for the _Other entries (QOL.txt "Launcher GUI Game Screenshot Thumbnail"): each entry's screenshot
# from art66.list as /media/fat/_Other/media/<entry>.png (the thumbnail) and <entry>-BG.png (the background), the
# names Console Mode's own scraper uses next to a system's games (e.g. games/Saturn/media). A picture already there
# that this script did not put is kept.
M=/media/fat/_Other/media; mkdir -p $M
n=0
while IFS='	' read -r mgl shot; do
    [ -n "$shot" ] && [ -f "$shot" ] || continue
    stem=${mgl%.mgl}
    for f in "$M/$stem.png" "$M/$stem-BG.png"; do
        if [ -f "$f" ] && [ ! -f "$f.qol" ]; then continue; fi
        cp "$shot" "$f" && touch "$f.qol"
    done
    n=$((n+1))
done < /media/fat/qol_test/art66.list
echo "art for $n entries in $M"; ls $M | grep -c 'png$'
