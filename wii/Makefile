# Builds The Arcade for the Wii. Needs devkitPPC with libogc, libfat and the jansson, libjpeg-turbo and zlib portlibs; Python 3 with numpy, pillow and fonttools;
# pycryptodome and libWiiPy; and the source of Mbed TLS 2.28 (MBEDTLS=path).
include $(DEVKITPPC)/wii_rules
MBEDTLS ?= mbedtls
PYTHON  ?= python3
B       ?= build
DEFS    ?=
VERSION ?= 10
BUILD   ?= 12
CFLAGS  := -O2 -g -Wall -Wno-format-truncation -ffunction-sections -fdata-sections $(MACHDEP) -I$(LIBOGC_INC) -I$(PORTLIBS_PATH)/ppc/include -I$(PORTLIBS_PATH)/wii/include \
           -I$(MBEDTLS)/include -Isource -Iquickjs -I$(B)/gen -DMBEDTLS_CONFIG_FILE='"mbedtls_config.h"' -DAPP_VERSION=$(VERSION) -DAPP_BUILD=$(BUILD) $(DEFS)
LDFLAGS := -g $(MACHDEP) -Wl,--gc-sections -Wl,-Map,$@.map
LIBS    := -L$(PORTLIBS_PATH)/ppc/lib -L$(PORTLIBS_PATH)/wii/lib -L$(LIBOGC_LIB) -ljansson -ljpeg -lz -lfat -lwiiuse -lbte -lasnd -logc -lm
SRC     := $(wildcard source/*.c)
OBJ     := $(SRC:source/%.c=$(B)/%.o) $(patsubst $(MBEDTLS)/library/%.c,$(B)/tls/%.o,$(wildcard $(MBEDTLS)/library/*.c)) $(patsubst quickjs/%.c,$(B)/js/%.o,$(wildcard quickjs/*.c)) $(B)/gen/assets.o

LINK     = $(DEVKITPPC)/bin/powerpc-eabi-gcc $^ $(LDFLAGS) $(LIBS) -o $@

all: $(B)/boot.dol $(B)/the-arcade.wad
# boot.dol is for the Homebrew Channel. The channel's own copy also carries the code the Wii starts it with, which the
# Homebrew Channel won't load.
$(B)/%.dol: $(B)/%.elf
	elf2dol $< $@
$(B)/boot.elf: $(OBJ)
	$(LINK)
$(B)/channel.elf: $(OBJ) $(B)/stub.o
	$(LINK)
$(B)/banner.app: tools/banner.py
	$(PYTHON) tools/banner.py assets $@ $(B)/preview
$(B)/the-arcade.wad: $(B)/channel.dol $(B)/banner.app tools/mkwad.py
	$(PYTHON) tools/mkwad.py assets/channel/certs.bin $(B)/banner.app $(B)/channel.dol $@ $(VERSION)
$(B)/gen/assets.s: tools/assets.py tools/hand.py $(wildcard assets/*/* assets/packs/*/* assets/*.pem)
	@mkdir -p $(B)/gen
	$(PYTHON) tools/assets.py assets $(B)/gen
$(B)/gen/assets.o: $(B)/gen/assets.s
	cd $(B)/gen && $(DEVKITPPC)/bin/powerpc-eabi-gcc $(MACHDEP) -c assets.s -o assets.o
$(B)/stub.o: source/stub.S
	@mkdir -p $(B)
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(MACHDEP) -c $< -o $@
$(B)/%.o: source/%.c $(wildcard source/*.h) | $(B)/gen/assets.s
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(CFLAGS) -c $< -o $@
$(B)/stockgame.o $(B)/snakegame.o $(B)/sproutgame.o $(B)/cubegame.o $(B)/crsim.o: CFLAGS += -ffp-contract=off          # the same sums as a browser does
$(B)/crdraw.o $(B)/crfight.o $(B)/crnet.o $(B)/crmeta.o $(B)/crmenu.o $(B)/crclan.o $(B)/crmodes.o: CFLAGS += -Wno-misleading-indentation
$(B)/update.o $(B)/the-arcade.wad: Makefile             # they carry the version
$(B)/tls/%.o: $(MBEDTLS)/library/%.c source/mbedtls_config.h
	@mkdir -p $(B)/tls
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(CFLAGS) -w -c $< -o $@
$(B)/js/%.o: quickjs/%.c                              # QuickJS, for Gamble Your Life Away
	@mkdir -p $(B)/js
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(CFLAGS) -D_GNU_SOURCE -DNDEBUG -DWORDS_BIGENDIAN -DCONFIG_VERSION='"2021-03-27"' -w -c $< -o $@
$(B)/gyjs.o $(B)/gycv.o $(B)/gy3d.o: CFLAGS += -Wno-misleading-indentation
clean:
	rm -rf $(B)
.PHONY: all clean
