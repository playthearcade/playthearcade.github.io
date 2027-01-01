# Builds The Arcade for the Wii. Needs devkitPPC with libogc, libfat and the jansson portlib; Python 3 with numpy, pillow and fonttools;
# and the source of Mbed TLS 2.28 (MBEDTLS=path).
include $(DEVKITPPC)/wii_rules
MBEDTLS ?= mbedtls
PYTHON  ?= python3
B       ?= build
DEFS    ?=
CFLAGS  := -O2 -g -Wall -Wno-format-truncation -ffunction-sections -fdata-sections $(MACHDEP) -I$(LIBOGC_INC) -I$(PORTLIBS_PATH)/ppc/include -I$(PORTLIBS_PATH)/wii/include \
           -I$(MBEDTLS)/include -Isource -I$(B)/gen -DMBEDTLS_CONFIG_FILE='"mbedtls_config.h"' $(DEFS)
LDFLAGS := -g $(MACHDEP) -Wl,--gc-sections -Wl,-Map,$(B)/the-arcade.map
LIBS    := -L$(PORTLIBS_PATH)/ppc/lib -L$(PORTLIBS_PATH)/wii/lib -L$(LIBOGC_LIB) -ljansson -lfat -lwiiuse -lbte -lasnd -logc -lm
SRC     := $(wildcard source/*.c)
OBJ     := $(SRC:source/%.c=$(B)/%.o) $(patsubst $(MBEDTLS)/library/%.c,$(B)/tls/%.o,$(wildcard $(MBEDTLS)/library/*.c)) $(B)/gen/assets.o $(B)/stub.o

all: $(B)/boot.dol
$(B)/boot.dol: $(B)/the-arcade.elf
	elf2dol $< $@
$(B)/the-arcade.elf: $(OBJ)
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(OBJ) $(LDFLAGS) $(LIBS) -o $@
$(B)/gen/assets.s: tools/assets.py $(wildcard assets/*/* assets/*.pem)
	@mkdir -p $(B)/gen
	$(PYTHON) tools/assets.py assets $(B)/gen
$(B)/gen/assets.o: $(B)/gen/assets.s
	cd $(B)/gen && $(DEVKITPPC)/bin/powerpc-eabi-gcc $(MACHDEP) -c assets.s -o assets.o
$(B)/stub.o: source/stub.S
	@mkdir -p $(B)
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(MACHDEP) -c $< -o $@
$(B)/%.o: source/%.c $(wildcard source/*.h) | $(B)/gen/assets.s
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(CFLAGS) -c $< -o $@
$(B)/tls/%.o: $(MBEDTLS)/library/%.c source/mbedtls_config.h
	@mkdir -p $(B)/tls
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(CFLAGS) -w -c $< -o $@
clean:
	rm -rf $(B)
.PHONY: all clean
