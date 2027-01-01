#!/bin/sh
# dist.sh <build dir> <python>: the two things to hand out
set -e
B=$1; D=$B/dist/apps/the-arcade
rm -rf "$B/dist"; mkdir -p "$D"
cp "$B/boot.dol" "$D/"
cat > "$D/meta.xml" <<X
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<app version="1">
  <name>The Arcade</name>
  <coder>The Arcade</coder>
  <version>1.0</version>
  <release_date>20270101000000</release_date>
  <short_description>Games from The Arcade, online too</short_description>
  <long_description>Chess and Checkers against the computer, a friend, or people on the website and other Wiis. Blocktris, 2048 and the Global chat.</long_description>
</app>
X
"$2" - "$B/preview-banner.png" "$D/icon.png" <<'X'
import sys
from PIL import Image
im = Image.open(sys.argv[1]); k = im.width / 810
im.crop([int(v * k) for v in (100, 46, 710, 275)]).resize((128, 48), Image.LANCZOS).save(sys.argv[2])
X
(cd "$B/dist" && "$2" -m zipfile -c ../the-arcade-homebrew.zip apps)
