#!/bin/sh
# dist.sh <build dir> <python> <version> <what's new>: fills release/ with the channel, the Homebrew Channel version, and
# version.json, which tells Wiis there's something newer. They see it once release/ is on the main branch.
set -e
B=$1; V=$3; D=$B/dist/apps/the-arcade; N=$(sed -n 's/^BUILD *?= *//p' Makefile)
for f in boot.dol channel.dol; do
  grep -aqF "Version $V, build $N" "$B/$f" || { echo "$B/$f isn't version $V, build $N: set VERSION and BUILD in the Makefile and build again"; exit 1; }
done
rm -rf "$B/dist"; mkdir -p "$D"
cp "$B/boot.dol" "$D/"
cat > "$D/meta.xml" <<X
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<app version="1">
  <name>The Arcade</name>
  <coder>The Arcade</coder>
  <version>$V</version>
  <release_date>$(date +%Y%m%d)000000</release_date>
  <short_description>Games from The Arcade, online too</short_description>
  <long_description>Gamble Your Life Away, Card Royale, Russian Roulette, Cube Tower Defense, Sproutling, the Stocks Game, Space Strike, Snake Rush, UNO!, Chess and Checkers against the computer, a friend with their own Wii Remote, or people on the website and other Wiis. Krill Dive's daily dive, Blocktris, 2048, Social, private messages and the Global chat.</long_description>
</app>
X
"$2" - "$B/preview-banner.png" "$D/icon.png" <<'X'
import sys
from PIL import Image
im = Image.open(sys.argv[1]); k = im.width / 810
im.crop([int(v * k) for v in (140, 15, 670, 214)]).resize((128, 48), Image.LANCZOS).save(sys.argv[2])
X
(cd "$B/dist" && "$2" -m zipfile -c ../the-arcade-homebrew.zip apps)
mkdir -p release
cp "$B/the-arcade.wad" "$B/the-arcade-homebrew.zip" "$B/boot.dol" release/
"$2" - "$V" "$N" "$4" <<'X'
import hashlib, json, os, sys
def f(n):
    b = open('release/' + n, 'rb').read()
    return {'file': n, 'size': len(b), 'sha256': hashlib.sha256(b).hexdigest()}
json.dump({'version': int(sys.argv[1]), 'build': int(sys.argv[2]), 'notes': sys.argv[3], 'wad': f('the-arcade.wad'), 'dol': f('boot.dol')}, open('release/version.json', 'w'), indent=1)
X
