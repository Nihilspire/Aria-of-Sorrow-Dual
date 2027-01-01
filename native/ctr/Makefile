# Aria of Sorrow Dual 3DS (alpha): mGBA (libretro fork @ 7a12d6d + ../mgba-dual.patch) + gbacore3ds.c + the 3DS frontend -> .3dsx. From Fusion Dual 3DS's Makefile.
#   make -C native/ctr -j8 MGBA=$HOME/src/mgba-aos OUT=$HOME/aos-work/ctr/build
# Needs devkitPro's 3ds-dev and python3. The Link page's tables come from app/assets/link/aosgfx.js at build time (gen_tables.py), so they have one source.
DEVKITPRO	?= /opt/devkitpro
DEVKITARM	?= $(DEVKITPRO)/devkitARM
MGBA		?= $(HOME)/src/mgba-aos
OUT		?= $(HOME)/aos-work/ctr/build
OBJDIR		?= $(OUT)/obj
VERSION		:= 0.3-alpha
ASSETS		:= ../../app/assets/link
NAME		:= Aria of Sorrow Dual 3DS

PREFIX		:= $(DEVKITARM)/bin/arm-none-eabi-
CC		:= $(PREFIX)gcc
ARCH		:= -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

MDEFS		:= -D__3DS__ -DCOLOR_16_BIT -DCOLOR_5_6_5 -DENABLE_DIRECTORIES -DENABLE_VFS -DENABLE_VFS_FD -DHAVE_LOCALE -DHAVE_NEWLOCALE -DHAVE_FREELOCALE -DHAVE_USELOCALE -DHAVE_STRTOF_L -DHAVE_STRDUP -DHAVE_STRLCPY -DHAVE_STRNDUP -DHAVE_VASPRINTF \
		   -DMGBA_STANDALONE -DM_CORE_GB -DM_CORE_GBA -DM_PI=3.14159265358979323846 -D_GNU_SOURCE -D__LIBRETRO__ -DNDEBUG -DSMA_CTR -DLOG_SILENT
MINCS		:= -I$(DEVKITPRO)/libctru/include -I../mgba_include -I$(MGBA)/src -I$(MGBA)/include -I$(MGBA)/src/platform/libretro -I. -I..
MFLAGS		:= -O3 -fomit-frame-pointer -ffast-math -fwrapv -std=gnu11 -ffunction-sections -fdata-sections -w $(ARCH) $(MDEFS) $(MINCS)
CFLAGS		:= -O2 -ffunction-sections -fdata-sections $(ARCH) -D__3DS__ -DWIDE_FAST -DVERSION_3DS=\"$(VERSION)\" -I$(DEVKITPRO)/libctru/include -I$(OBJDIR) -I. -I.. -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-format-truncation -Wno-misleading-indentation -std=gnu11 $(EXTRA)
LDFLAGS		:= -specs=3dsx.specs $(ARCH) -Wl,--gc-sections -L$(DEVKITPRO)/libctru/lib

SKIP		:= src/platform/libretro/libretro.c src/platform/posix/memory.c src/gba/renderers/gl.c src/arm/arm.c src/gba/dma.c
SRCS		:= $(filter-out $(SKIP),$(shell cat ../mgba_sources.txt)) src/util/memory.c src/feature/video-logger.c src/gba/extra/proxy.c src/gb/extra/proxy.c src/core/input.c
MINE		:= main top sound3ds capture store keys3ds rewind3ds looks3ds ra3ds canvas aosgfx aosart aoslink aosmenu aosscene aoskit
SHARED		:= aoswide aoswatch extract
# RetroAchievements: rcheevos as ../Makefile builds it, its sources named relative so that no build path is in it
RC		:= ../rcheevos
RC_SRCS		:= $(shell cd $(RC)/src && find . -name '*.c' | sed 's|^\./||' | sort)
RC_INCS		:= -I$(RC)/include -I$(RC)/src
PORTLIBS	:= $(DEVKITPRO)/portlibs/3ds
RCFLAGS		:= -O2 -ffunction-sections -fdata-sections $(ARCH) -D__3DS__ -fwrapv -std=gnu99 -w -Wno-incompatible-pointer-types -DRC_DISABLE_LUA=1 -DRC_HASH_NO_DISC -DRC_HASH_NO_ENCRYPTED -DRC_HASH_NO_ZIP -DNDEBUG $(RC_INCS)
OBJS		:= $(patsubst %.c,$(OBJDIR)/core/%.o,$(SRCS)) $(OBJDIR)/mgba_version.o $(OBJDIR)/gbacore3ds.o $(OBJDIR)/armfast.o $(OBJDIR)/dmafast.o $(OBJDIR)/proxyfast.o $(OBJDIR)/quad_shbin.o $(OBJDIR)/look_shbin.o $(patsubst %,$(OBJDIR)/%.o,$(MINE)) $(patsubst %,$(OBJDIR)/shared/%.o,$(SHARED)) $(OBJDIR)/ra.o $(patsubst %.c,$(OBJDIR)/rc/%.o,$(RC_SRCS))

all: $(OUT)/aosdual3ds.3dsx

$(OBJDIR)/core/%.o: $(MGBA)/%.c
	@mkdir -p $(dir $@)
	@$(CC) $(MFLAGS) -c $< -o $@
$(OBJDIR)/mgba_version.o: ../mgba_version.c
	@mkdir -p $(dir $@)
	@$(CC) $(MFLAGS) -c $< -o $@
$(OBJDIR)/gbacore3ds.o: gbacore3ds.c gbacore3ds.h ../gbacore.h ../aoswide.h ../aoswatch.h
	@mkdir -p $(dir $@)
	$(CC) $(MFLAGS) -DWIDE_FAST -c $< -o $@
# these take in mGBA's own arm.c, dma.c and thread-proxy.c
$(OBJDIR)/armfast.o $(OBJDIR)/dmafast.o $(OBJDIR)/proxyfast.o: $(OBJDIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(MFLAGS) -c $< -o $@
$(OBJDIR)/%_shbin.o: %.v.pica
	@mkdir -p $(dir $@)
	$(DEVKITPRO)/tools/bin/picasso -o $(OBJDIR)/$*.shbin $<
	cd $(OBJDIR) && $(DEVKITPRO)/tools/bin/bin2s $*.shbin > $*_shbin.s
	$(CC) $(ARCH) -x assembler -c $(OBJDIR)/$*_shbin.s -o $@
$(OBJDIR)/aostables.h: gen_tables.py $(ASSETS)/aosgfx.js
	@mkdir -p $(dir $@)
	python3 gen_tables.py $(ASSETS)/aosgfx.js $@
# the wide picture is drawn line by line against the clock
$(OBJDIR)/shared/aoswide.o: ../aoswide.c ../aoswide.h widefast.inc wideplanes.inc Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -O3 -fomit-frame-pointer -c $< -o $@
$(OBJDIR)/shared/%.o: ../%.c Makefile $(wildcard ../*.h)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
$(OBJDIR)/rc/%.o: $(RC)/src/%.c Makefile
	@mkdir -p $(dir $@)
	@$(CC) $(RCFLAGS) -c $< -o $@
$(OBJDIR)/ra.o: ../ra.c ../ra.h ../gbacore.h Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(RC_INCS) -c $< -o $@
$(OBJDIR)/ra3ds.o: ra3ds.c cacert.inc $(wildcard *.h) Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I$(PORTLIBS)/include -c $< -o $@
$(OBJDIR)/%.o: %.c $(wildcard *.h) ../rewind.c ../titlemusic.c Makefile $(OBJDIR)/aostables.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/aosdual3ds.elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -L$(PORTLIBS)/lib -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lpng -lz -lcitro3d -lctru -lm -o $@

$(OUT)/icon.png: ../../app/res/mipmap-xxxhdpi/ic_launcher.png
	convert "$<" -filter box -resize 48x48 $@

# remade when the Makefile changes too (VERSION is here)
$(OUT)/aosdual3ds.smdh: $(OUT)/icon.png Makefile
	$(DEVKITPRO)/tools/bin/smdhtool --create "Aria of Sorrow Dual" "$(VERSION): a wide picture + a Link screen" "Fan port" $< $@

$(OUT)/aosdual3ds.3dsx: $(OUT)/aosdual3ds.elf $(OUT)/aosdual3ds.smdh
	$(DEVKITPRO)/tools/bin/3dsxtool $< "$@" --smdh=$(OUT)/aosdual3ds.smdh
	cp "$@" "$(OUT)/$(NAME).3dsx"
	@ls -la "$@"

clean:
	rm -rf $(OBJDIR) $(OUT)/*.elf $(OUT)/*.3dsx $(OUT)/*.smdh $(OUT)/icon.png

.PHONY: all clean
