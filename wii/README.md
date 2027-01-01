# The Arcade for Wii

The Arcade as a Wii channel: shelves of games, with Chess and Checkers playable online against people on the website,
Blocktris, 2048 and the Global chat. Native C for the Wii; it talks to the same Cloudflare server as the website.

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
   account (made on the website) from the round Arcade button on the shelves.

## Controls

Point and press A, or use the +Control Pad. Classic and GameCube controllers work too. Hold B and move, or press + and −,
to scroll the shelves. HOME leaves. Blocktris is played with the Wii Remote sideways.

## Building

Needs devkitPPC with libogc, libfat and the jansson portlib, Mbed TLS 2.28 source, and Python 3 with numpy, pillow,
fonttools, pycryptodome and libWiiPy.

```bash
make MBEDTLS=path/to/mbedtls-2.28
```

`build/boot.dol` is for the Homebrew Channel, `build/the-arcade.wad` is the channel. They differ: the WAD's program also
carries the code the Wii starts a channel with. After the website's games or update notes change, remake the shelves with
`node tools/catalog.mjs path/to/games.js > source/catalog.c`.

`tests/` compares the chess and checkers rules with the website's own engines, and plays the two puzzle games at random.

The Wii's clock is often wrong, so certificates are checked for who issued them and who they're for, not for their dates.

## Credits

M PLUS Rounded 1c (SIL Open Font License, `assets/fonts/OFL.txt`), libogc and libfat (zlib-style licences), Mbed TLS
(Apache 2.0), jansson (MIT). The tile's file layout follows the Homebrew Channel's. Not made or endorsed by Nintendo.
