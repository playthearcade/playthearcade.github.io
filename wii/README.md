# The Arcade for Wii

The Arcade as a Wii channel: shelves of games, with Chess, Checkers, UNO! and Snake Rush playable online against people on the website,
Krill Dive with the website's own daily dive, leaderboard (earlier days too) and lobbies, the Stocks Game with the website's daily
market, Card Royale with ranked battles, 2v2, clans, replays and a split screen for two people on one Wii, Space Strike, Sproutling with its course maker, gallery and online co-op, Cube Tower Defense with co-op and Versus, Russian Roulette with both its modes and up to
three players online, Gamble Your Life Away with all 44 of its casino games, Blocktris, 2048, Social with friends and private
messages, and the Global chat. Native C for the Wii; it talks to the same Cloudflare server as the website.

It's part of who's online on the website: it shows how many people are on The Arcade and what they're playing, and the website's
Players page shows "Playing Chess" and so on for someone on a Wii. The games' update notes come straight from the website.

## Several Wii Remotes

With a second remote connected, Chess and Checkers give each one a side: only that remote can move its pieces, and the board turns
round for each go. Krill Dive has a mode for two to four remotes, each with its own keys on its own part of the screen. Snake Rush's
Versus puts up to four remotes on one board, with bots to make six. Space Strike lets them fly together, and Sproutling lets them run through its story together. These are only on the Wii.

Social is the website's, without calls and screen sharing. Videos show their picture and voice notes their length; they
play on the website. Posts written on the Wii are text. Uploading pictures and making group chats is done on the website.

## Before installing the WAD

- Make a NAND backup with BootMii, and have Priiloader (or BootMii in boot2) installed. A fault in any custom channel's tile
  can stop the Wii Menu from starting, and those two are how you get back in. This one has been checked and run in an
  emulator, not on every Wii.
- The Wii needs IOS58, which a Wii on system 4.3 has.
- Never put custom WADs on a vWii (Wii U) without knowing how to recover it.

## Installing

1. **Try it first from the Homebrew Channel:** unzip `the-arcade-homebrew.zip` onto the SD card, so there is
   `SD:/apps/the-arcade/boot.dol`, and start it there. This installs nothing.
2. **Then the channel:** put `the-arcade.wad` in `SD:/wad/` and install it with a WAD manager. To remove it, uninstall the same WAD.
3. **Online:** the server needs one small change first, see [server/README.md](server/README.md). Sign in with an Arcade
   account (made on the website) in Settings.

## Controls

Point and press A, or use the +Control Pad. Classic and GameCube controllers work too. Hold B and move, or press + and −,
to scroll the shelves. HOME leaves. Blocktris is played with the Wii Remote sideways, or pointing at the TV.
Snake Rush is steered with the +Control Pad, the remote held sideways, or with a stick (Nunchuk, Classic or GameCube); + pauses.
Sproutling runs with the +Control Pad or a stick, jumps with A (2 when sideways) and runs and fires with B (1 when sideways);
in its course maker A places, B erases and − opens the blocks.
Card Royale: point at a card and press A, then A where it should go (or hold A and drag it); with a remote held sideways, a Classic or a GameCube controller, the pad or stick moves the spot, 1, L, R or B changes the card, and 2 or A places it. − is for emotes and + for the menu.
Russian Roulette: point at a choice, or pick it with the +Control Pad, and press A; to pull the trigger, hold A until the ring is full.
With nothing pointed at the TV, the first press of 2 (or A on a controller) brings the hand up on the main button; the next one presses it.
Gamble Your Life Away: point at a game and press A to sit down; B stands up, + or HOME opens the menu, and holding B (or a stick) looks around. Without pointing, the pad moves the hand from button to button. Signed in, its money is the account's, the same as on the website.

## Settings

Force desktop UI (the website's dark desktop look with its menu down the left, made simpler for a TV), music, sound effects,
bigger text, pointer size, animations, rumble, a swear word filter (the website's list), and looking for updates at the start.

## Updates

The Arcade looks at `release/version.json` on this repository's `main` branch each time it starts. From the Homebrew Channel
it replaces its own `boot.dol`. The channel saves the new WAD to `SD:/wad/the-arcade.wad`, to install with a WAD manager: a
channel that overwrites itself can break if the power goes. A file whose checksum is wrong is thrown away.

To release: raise `VERSION` in the `Makefile`, build, run `sh tools/dist.sh build python3 <version> "<what's new>"`, and
commit `release/`. Wiis see it once that is on `main`.

## Building

Needs devkitPPC with libogc, libfat, the jansson and libjpeg-turbo portlibs, Mbed TLS 2.28 source, and Python 3 with numpy, pillow,
fonttools, pycryptodome and libWiiPy.

```bash
make MBEDTLS=path/to/mbedtls-2.28
```

`build/boot.dol` is for the Homebrew Channel, `build/the-arcade.wad` is the channel. They differ: the WAD's program also
carries the code the Wii starts a channel with. After the website's games or update notes change, remake the shelves with
`node tools/catalog.mjs path/to/games.js > source/catalog.c`.
Krill Dive's prompts and answers are packed from the website's page with `node tools/krill.cjs path/to/krill-dive/index.html
assets/packs/krill/prompts.bin`. Run it whenever the website's prompts change: each day's seven are picked from the whole list,
so a Wii with an older list would get a different dive.

Snake Rush's pictures, sounds and two fonts come from the website's page with `node tools/snakeart.cjs path/to/snake-rush/index.html
assets/packs/snake` (it needs Playwright). Its rules, in `snakegame.c`, must make the same random choices as the website's: everyone gets
the same daily challenge, and online games are played on both.

Space Strike's pictures are drawn by the website's page with `INTER900=inter-900.woff2 node tools/spaceart.cjs
path/to/space-strike/index.html assets/packs/space`; its rules are in `spacegame.c`.

Cube Tower Defense's models, colours, units and pictures come from the website's page with `node tools/cubeart.cjs <page>
assets/packs/cube source/cubedata.c source/cubedata.h`; its rules are in `cubegame.c`. Co-op and Versus are the website's own.

Card Royale's units, towers, cards, arenas and chests are drawn by the website's own code with `node tools/crart.cjs <page> <Lilita One .woff2> assets/packs/cr <python with Pillow and numpy>` (it runs `tools/crspr.py`), and its numbers come from `node tools/crdata.cjs`.
Russian Roulette's room, people, guns, hands, light and sounds come from the website's page with `node tools/rrart.cjs <page> assets/packs/rr
source/rrdata.c source/rrdata.h`; `rrgame.c` is its script, `rrnet.c` its online tables (the website's own) and `rr3d.c` its picture.

Gamble Your Life Away is the website's own page: `tools/gylaart.py <page> assets/packs/gyla` takes its casino, games and rules out of it, puts stand-ins for
the browser before them (`tools/gyla/before.js`) and the panels, menus and controls for a TV after them (`after.js`), and adds its fonts' outlines, emoji and sounds.
On the Wii that code runs in QuickJS (`quickjs/`), and draws through `gycv.c` (canvases) and `gy3d.c` (the 3D); `gyjs.c` joins them up and `gysync.c` keeps the save with the account.

The Stocks Game's emoji come from `node tools/emoji.cjs`; its rules, in `stockgame.c`, make the same market as the website's page.

The pointer is drawn by `tools/hand.py`, the tile by `tools/banner.py`. The screens: `shop.c` shelves, game page and settings,
`desk.c` the desktop look, `social.c`, `chat.c`, `board.c` chess and checkers, `puzzles.c`,
`krill.c`, `uno.c`, `snake.c`, `stocks.c`, `space.c`, `cube.c` (its 3D in `cube3d.c`), `rr.c`, `sprout.c` (its panels and course maker in `sproutui.h`), `gyla.c`.

Sproutling's pictures are drawn by the website's page with `node tools/sproutart.cjs <page> assets/packs/sprout`, its worlds come from
`node tools/sproutworlds.cjs <page>`, and its tunes are made on the Wii from the website's notes (`sproutmusic.c`).

`tests/` compares the chess, checkers, Snake Rush, Stocks Game, Space Strike, Sproutling, Cube Tower Defense, Russian Roulette and Card Royale rules with the website's own, and plays the two puzzle games at random.

The Wii's clock is often wrong, so certificates are checked for who issued them and who they're for, not for their dates.

## Credits

M PLUS Rounded 1c, and Lilita One and Nunito in Snake Rush and Card Royale, and Inter in the Stocks Game and Space Strike, and Press Start 2P in Sproutling, and Barlow in Russian Roulette and Gamble Your Life Away, and Russo One in the latter (SIL Open Font License, `assets/fonts/OFL*.txt`), Noto Color Emoji in Snake Rush, Card Royale, Gamble Your Life Away and the Stocks Game
(Apache 2.0 and SIL Open Font License), libogc and libfat (zlib-style licences), Mbed TLS
(Apache 2.0), jansson (MIT), QuickJS by Fabrice Bellard and Charlie Gordon (MIT, in each of its files), libjpeg-turbo (IJG and BSD). The tile's file layout follows the Homebrew Channel's. Not made or endorsed by Nintendo.
