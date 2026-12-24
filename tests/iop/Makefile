# Built with ps2dev (PS2DEV and PS2SDK set as it asks for) and genisoimage. What can be run lies in out/, and what those programs
# load in the folders below.
IOP = mipsel-none-elf-gcc -D_IOP -O2 -G0 -Wall -fno-builtin -fno-toplevel-reorder -msoft-float -mno-explicit-relocs -Wa,-mno-pdr -I$(PS2SDK)/iop/include -I$(PS2SDK)/common/include -I.
LINK = -nostdlib -r -T$(PS2SDK)/iop/startup/linkfile -Wl,-e,_start
EE = mips64r5900el-ps2-elf-gcc -D_EE -O2 -G0 -Wall -I$(PS2SDK)/ee/include -I$(PS2SDK)/common/include -I. -L$(PS2SDK)/ee/lib -T$(PS2SDK)/ee/startup/linkfile -Wl,-zmax-page-size=128
P = out/parts
PARTS = part1 part2 part3 other
all: out/loader.irx out/loader-newer.irx out/exceptions.irx out/slots.elf out/slots-mixed.elf out/slots-ps2sdk.elf out/slots-early.elf out/slots-early-mixed.elf out/slots-early-ps2sdk.elf out/sound.elf out/sound-ps2sdk.elf out/disc-two-layers.iso out/models/many-voices.elf out/models/many-voices-ps2sdk.elf out/models/effects.elf
.SECONDARY:

# The first 16 bytes of a module stay empty, because srxfixup takes a function at address 0 for one of another module.
$(P)/start.o:
	mkdir -p $(P) out/newer
	echo '__asm__(".section .text; .word 0, 0, 0, 0; .previous");' | $(IOP) -x c -c - -o $@
$(P)/%.imports.c: %.c imports.py | $(P)/start.o
	python3 imports.py $< > $@
$(P)/%.whole: %.c $(P)/%.imports.c say.h $(P)/start.o
	$(IOP) $(LINK) $(P)/start.o $< $(P)/$*.imports.c -o $@
$(P)/part%.whole: part.c $(P)/part.imports.c say.h $(P)/start.o
	$(IOP) -DV=$* $(LINK) $(P)/start.o $< $(P)/part.imports.c -o $@
# The same as part2, but it wants version 3.2 of a library whose version is 1.
$(P)/other.whole: part.c $(P)/part.imports.c say.h $(P)/start.o
	sed 's/IMPORT_TABLE(loadcore, 1, .*)/IMPORT_TABLE(loadcore, 3, 2)/' $(P)/part.imports.c > $(P)/other.imports.c
	$(IOP) -DV=2 $(LINK) $(P)/start.o $< $(P)/other.imports.c -o $@
$(P)/loader.whole: IOP += -DFROM='"parts"'
$(P)/loader-newer.whole: loader.c $(P)/loader.imports.c say.h $(P)/start.o
	$(IOP) -DFROM='"newer"' $(LINK) $(P)/start.o $< $(P)/loader.imports.c -o $@
$(P)/%.irx: $(P)/%.whole
	srxfixup --rb --irx1 -o $@ $<

out/newer/%.irx: $(P)/%.irx newer.py
	python3 newer.py $< $@
out/loader-newer.irx: $(P)/loader-newer.irx newer.py $(PARTS:%=out/newer/%.irx)
	python3 newer.py $< $@
out/loader.irx: $(P)/loader.irx $(PARTS:%=$(P)/%.irx)
	cp $< $@
out/exceptions.irx: $(P)/exceptions.irx
	cp $< $@
# The same questions to three sets of drivers.
ROM = "rom0:XSIO2MAN", "rom0:XMTAPMAN", "rom0:XPADMAN", "rom0:XMCMAN", "rom0:XMCSERV"
MIXED = "rom0:XSIO2MAN", "host:parts/freemtap.irx", "host:parts/freepad.irx", "host:parts/mcman.irx", "host:parts/mcserv.irx"
OWN = "host:parts/freesio2.irx", "host:parts/freemtap.irx", "host:parts/freepad.irx", "host:parts/mcman.irx", "host:parts/mcserv.irx"
SDK = freesio2 freemtap freepad mcman mcserv freesd sio2man-old padman-old mcman-old mcserv-old
$(SDK:%=$(P)/%.irx): $(P)/start.o
	cp $(PS2SDK)/iop/irx/$(@F) $@
EARLY_ROM = "rom0:SIO2MAN", "rom0:PADMAN", "rom0:MCMAN", "rom0:MCSERV"
EARLY_MIXED = "rom0:SIO2MAN", "host:parts/padman-old.irx", "host:parts/mcman-old.irx", "host:parts/mcserv-old.irx"
EARLY_OWN = "host:parts/sio2man-old.irx", "host:parts/padman-old.irx", "host:parts/mcman-old.irx", "host:parts/mcserv-old.irx"
SLOTS = $(EE) $< -o $@ -lmtap -lpadx -lmc
EARLY = $(EE) $< -o $@ -lpad -lmc -DEARLY
out/slots.elf: slots.c say.h $(P)/serial.irx
	$(SLOTS) -DSERIAL -DDRIVERS='$(ROM)'
out/slots-mixed.elf: slots.c say.h $(SDK:%=$(P)/%.irx)
	$(SLOTS) -DDRIVERS='$(MIXED)'
out/slots-ps2sdk.elf: slots.c say.h $(SDK:%=$(P)/%.irx)
	$(SLOTS) -DDRIVERS='$(OWN)'
out/slots-early.elf: slots.c say.h
	$(EARLY) -DDRIVERS='$(EARLY_ROM)'
out/slots-early-mixed.elf: slots.c say.h $(SDK:%=$(P)/%.irx)
	$(EARLY) -DDRIVERS='$(EARLY_MIXED)'
out/slots-early-ps2sdk.elf: slots.c say.h $(SDK:%=$(P)/%.irx)
	$(EARLY) -DDRIVERS='$(EARLY_OWN)'
out/sound.elf: start.c say.h $(P)/sound.irx
	$(EE) $< -o $@ -DMODULES='"rom0:LIBSD", "host:parts/sound.irx"'
out/sound-ps2sdk.elf: start.c say.h $(P)/sound.irx $(P)/freesd.irx
	$(EE) $< -o $@ -DMODULES='"host:parts/freesd.irx", "host:parts/sound.irx"'
# These play, and a model works out how that has to sound: see sound-models.sh.
$(P)/sample.h: sample.py sound_model.py $(P)/start.o
	cd ../.. && python3 tests/iop/sample.py tests/iop/$(P)/sample.bin tests/iop/$(P)/sample.h
$(P)/many-voices.whole $(P)/effects.whole: $(P)/sample.h
out/models/%.irx: $(P)/%.irx
	mkdir -p out/models
	cp $< $@
out/models/many-voices.elf: start.c say.h out/models/many-voices.irx
	$(EE) $< -o $@ -DMODULES='"rom0:LIBSD", "host:many-voices.irx"'
out/models/many-voices-ps2sdk.elf: start.c say.h out/models/many-voices.irx out/models/freesd.irx
	$(EE) $< -o $@ -DMODULES='"host:freesd.irx", "host:many-voices.irx"'
out/models/effects.elf: start.c say.h out/models/effects.irx
	$(EE) $< -o $@ -DMODULES='"rom0:LIBSD", "host:effects.irx"'
$(P)/disc/MAIN.ELF: disc-ee.c say.h
	mkdir -p $(P)/disc
	$(EE) $< -o $@ -lcdvd
out/disc-two-layers.iso: disc.sh $(P)/disc.irx $(P)/part1.irx $(P)/part3.irx $(P)/disc/MAIN.ELF
	cp $(P)/part1.irx $(P)/disc/PART1.IRX
	cp $(P)/part3.irx $(P)/disc/PART3.IRX
	cp $(PS2SDK)/iop/irx/sifcmd.irx $(P)/disc/SIFCMD
	cp $(P)/disc.irx $(P)/disc/DISC.IRX
	cp $(PS2SDK)/iop/irx/fileio.irx $(P)/disc/FILEIO
	cp $(PS2SDK)/iop/irx/loadfile.irx $(P)/disc/LOADFILE
	./disc.sh $(P)/disc
clean:
	rm -rf out
