# build.mk -- FUJIBLGS, the Apple IIgs's program on the Apple II's disk
# (cc65 and ca65, in the defoogi container: the Makefile's apple2/disk-post
# runs it). The game and the link to the server are the Apple II's; the
# screen, the clock and the sound are src/apple2gs. Memory: src/apple2gs/
# fujiblgs.cfg.

B      := build/apple2gs
G      := gen/apple2gs
FNLIB  := _cache/fujinet-lib/$(FUJINET_LIB)-apple2
PYTHON ?= python3

CFLAGS := -t apple2 -Os -Cl --cpu 6502 -DUSING_FUJINET_LIB=1 -DAPPLE2GS \
	-DPLAT_SEATS_WHEN_DRAWN -DPLAT_FAST_SEAT -DPLAT_MUSIC -DQUIT_ROOMS -DPLAT_EX_ASM \
	-I src -I src/platform-specific -I src/apple2gs -I gen -I $(G) -I $(FNLIB) $(XFLAGS)

SRC_C := $(wildcard src/*.c) src/apple2/input.c src/apple2/nstrans.c src/apple2gs/plat.c src/apple2gs/gfx.c
SRC_S := src/apple2gs/engine.s src/apple2gs/gslow.s src/apple2gs/snd.s src/mos6502/exwalk.s \
	$(G)/shr1.s $(G)/shr0.s $(G)/gssnd.s
HDR   := $(wildcard src/*.h src/platform-specific/*.h src/apple2gs/*.h) gen/config.h $(G)/gfxcodes.h
OBJ   := $(patsubst %,$(B)/%.o,$(SRC_C) $(SRC_S))
# what goes in the language card
LC_C  := src/apple2/input.c src/screens.c

all: $(B)/fujiblgs $(B)/fujiblst.icn

$(G)/shr1.s $(G)/shr0.s $(G)/gfxcodes.h &: tools/mkgfx_shr.py tools/png.py tools/artlayout.py gfx/namco.bin $(wildcard gfx/shr/*)
	$(PYTHON) tools/mkgfx_shr.py $(G)

$(G)/gssnd.s: tools/apple2gs/mksnd.py tools/mus.py music/play.txt
	@mkdir -p $(G)
	$(PYTHON) tools/apple2gs/mksnd.py music/play.txt $@

$(B)/%.c.o: %.c $(HDR) tools/apple2gs/build.mk
	@mkdir -p $(dir $@)
	cl65 $(CFLAGS) $(if $(filter $<,$(LC_C)),--code-name LC) -c -o $@ $<

$(B)/%.s.o: %.s src/apple2gs/gs.inc
	@mkdir -p $(dir $@)
	ca65 -g -t apple2 -I src/apple2gs -o $@ $<

$(B)/link.bin: $(OBJ) src/apple2gs/fujiblgs.cfg
	cl65 -t apple2 -C src/apple2gs/fujiblgs.cfg -vm -Ln $(B)/link.lbl -m $(B)/link.map -o $@ $(OBJ) \
	  --lib-path $(FNLIB) fujinet-apple2-$(FUJINET_LIB).lib
	@grep -A40 '^Segment list' $(B)/link.map | grep -E '^(B1MEN|B1CODE|B1DATA|B1BSS|LOWCODE|DATA|CODE|RODATA|B0ART|ONCE|LC|BSS) ' | awk '{printf "  %-8s %s-%s %s\n", $$1, $$2, $$3, $$4}'

$(B)/fujiblgs: $(B)/link.bin tools/apple2gs/pack.py
	$(PYTHON) tools/apple2gs/pack.py $@ $(B)/link.bin $(B)/link.bin.men $(B)/link.bin.eng

# the picture GS/OS's Finder shows for FUJIBLST.SYSTEM
$(B)/fujiblst.icn: gfx/finder-icon.txt tools/apple2gs/mkicon.py
	@mkdir -p $(B)
	$(PYTHON) tools/apple2gs/mkicon.py gfx/finder-icon.txt $@

.PHONY: all
