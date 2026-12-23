# Programs that draw, read their picture back and print it. Needs ps2dev (PS2SDK set).
# On a console: ps2client execee host:pixels.elf > pixels.txt
NAMES = pixels values textures colors depth paths heavy
CC = mips64r5900el-ps2-elf-gcc

all: $(NAMES:=.elf)
%.elf: %.c gs.h
	$(CC) -D_EE -G0 -O2 -Wall -I$(PS2SDK)/ee/include -I$(PS2SDK)/common/include $< -T$(PS2SDK)/ee/startup/linkfile -L$(PS2SDK)/ee/lib -o $@
clean:
	rm -f $(NAMES:=.elf)
