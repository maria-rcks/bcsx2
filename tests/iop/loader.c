// The module loader and the list of libraries, seen from a module: the functions that ps2sdk's own programs never call.
// Built twice, and `loader-newer` is of the newer kind of module, as are the ones it loads.
// No console has printed these lines yet: what is right comes from ps2sdk's headers and its own modload and loadcore.
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <sysmem.h>
#include <sysclib.h>
#include <xmodload.h>
#include <ioman.h>
#include <thbase.h>
#include "say.h"
IRX_ID("tmain", 1, 1);
#define PART(name) "host:" FROM "/" name

// Import tables that the loader must not find by itself: `late` is linked by hand further down, and `newfn` has a number that
// no version of the library has.
extern struct irx_import_table late;
extern int answer(void);
__asm__(".section .text\n.set push\n.set noreorder\n.globl late\n.globl answer\n"
	"late: .word 0x11e00000, 0, 0x101\n.ascii \"tlib\\0\\0\\0\\0\"\nanswer: jr $31\n li $0, 4\n.word 0, 0\n.set pop\n.previous\n");
extern int newfn(void);
__asm__(".section .text\n.set push\n.set noreorder\n.globl newfn\n"
	".word 0x41e00000, 0, 0x109\n.ascii \"vblank\\0\\0\"\nnewfn: jr $31\n li $0, 77\n.word 0, 0\n.set pop\n.previous\n");

static int is(int id, const char *name, int version, int flags) {
	ModuleStatus s;
	memset(&s, 0x55, sizeof s);
	return ReferModuleStatus(id, &s) == 0 && !strcmp(s.name, name) && s.version == version && s.flags == flags && s.id == id && s.text_size > 0 && s.data_size > 0 && s.bss_size >= 300;
}
static int where(int id) {
	ModuleStatus s;
	return ReferModuleStatus(id, &s) == 0 ? (int)s.text_addr : 0;
}

// The global pointer that this code was started with, and the module's own.
extern char _gp[];
static inline unsigned gp(void) { unsigned x; __asm__ volatile("move %0, $28" : "=r"(x)); return x; }

int _start(int argc, char **argv) {
	int res = 0, r, all, ids[64];
	unsigned mine = gp();

	int one = LoadModule(PART("part1.irx"));
	SAY("a module is loaded and not started", one > 0 && is(one, "tmod1", 0x101, 1));
	SAY("so it can't be stopped", StopModule(one, 0, 0, &res) == -207);
	r = StartModule(one, "path", 8, "one\0two", &res);
	SAY("then it is started, and can be removed", r == one && res == 2 && is(one, "tmod1", 0x101, 0x13));
	SAY("a module begins with its own global pointer, and keeps it when it starts another", mine == (unsigned)_gp && gp() == mine);
	SAY("not twice", StartModule(one, "path", 0, 0, &res) == -206);
	SAY("and not removed while it runs", UnloadModule(one) == -210);
	*(unsigned *)&late = 0x41e00000;
	SAY("a table is linked by hand", LinkLibraryEntries(&late, 64) == 0 && answer() == 101);

	int three = LoadStartModule(PART("part3.irx"), 0, 0, &res);
	SAY("a newer library takes over the older one's users", three > 0 && res == 2 && answer() == 103);
	SAY("modules are found by name", SearchModuleByName("tmod3") == three && SearchModuleByName("tmod2") == -202);
	r = GetModuleIdListByName("tmod1", ids, 64, &all);
	SAY("and listed by name", r == 1 && all == 1 && ids[0] == one);
	r = GetModuleIdList(ids, 2, &all);
	SAY("a short list says how many there are", r == 2 && all > 20);

	r = StopModule(one, 3, "no", &res);
	SAY("a module can refuse to stop", r == -209 && res == 2);
	r = StopModule(one, 4, "yes", &res);
	SAY("or stop", r == one && res == 1 && is(one, "tmod1", 0x101, 0x16));
	SAY("not twice", StopModule(one, 0, 0, &res) == -208);
	SAY("then it can be removed", UnloadModule(one) == one && SearchModuleByName("tmod1") == -202);
	SAY("the system's own can't be stopped, and one that isn't there neither", StopModule(SearchModuleByName("Stdio"), 0, 0, &res) == -211 && StopModule(9999, 0, 0, &res) == -202);
	r = LoadStartModule(PART("part1.irx"), 6, "leave", &res);
	SAY("a module that doesn't want to stay is gone", r > 0 && res == 1 && SearchModuleByName("tmod1") == -202);

	// Asked by a thread that isn't urgent, as the loader's is that serves the main processor.
	iop_thread_info_t me;
	ChangeThreadPriority(0, 88);
	r = LoadStartModule(PART("part1.irx"), 5, "late", &res);
	SAY("a module's start comes to its end before the threads that it makes run", r > 0 && res == 2 && ReferThreadStatus(0, &me) == 0 && me.currentPriority == 88);
	ChangeThreadPriority(0, 8);
	SAY("and it can go", StopModule(r, 4, "yes", &res) == r && UnloadModule(r) == r);

	LMWOoption o;
	char *area = AllocLoadMemory(1, 0x4000, 0);
	memset(&o, 0, sizeof o);
	o.position = 2; o.access = 1; o.distaddr = area; o.distoffset = 0x100;
	int two = LoadModuleWithOption(PART("part2.irx"), &o);
	SAY("a module goes to its place in a load area", area && is(two, "tmod2", 0x102, 0x21) && where(two) >= (int)area + 0x100 && where(two) < (int)area + 0x200);
	SAY("where another one is, there is no place", LoadModuleWithOption(PART("part2.irx"), &o) == -205);
	o.distoffset = 7;
	SAY("an uneven place is wrong", LoadModuleWithOption(PART("part2.irx"), &o) == -217);
	o.distoffset = 1;
	int next = LoadModuleWithOption(PART("part2.irx"), &o);
	SAY("1 means any place in the area", next > 0 && where(next) > (int)area && where(next) < (int)area + 0x4000);
	SAY("an area in use stays", FreeLoadMemory(area) == -205);
	SAY("only known flags can be set", SetModuleFlags(next, 0x40) == 0 && SetModuleFlags(next, 1) == -220);
	SAY("the area can go when both are gone", UnloadModule(next) == next && UnloadModule(two) == two && FreeLoadMemory(area) == 0 && FreeLoadMemory(area) == -1);
	o.position = 5;
	r = LoadModuleWithOption(PART("part2.irx"), &o);
	o.position = 1; o.access = 3;
	SAY("wrong wishes have errors of their own", r == -218 && LoadModuleWithOption(PART("part2.irx"), &o) == -219);
	o.access = 1;
	two = LoadModuleWithOption(PART("part2.irx"), &o);
	SAY("a module goes to the end of the memory", where(two) > 0x180000);
	UnloadModule(two);
	void *at = AllocSysMemory(1, 0x2000, 0);
	FreeSysMemory(at);
	two = LoadModuleAddress(PART("part2.irx"), at, 0);
	SAY("or to an address, behind its record", where(two) == (int)at + 0x30);
	UnloadModule(two);

	// The same by hand, as programs with a loader of their own do it.
	FileInfo_t f;
	char *file = AllocSysMemory(1, 0x4000, 0);
	int fd = open(PART("part2.irx"), 1);
	read(fd, file, 0x4000);
	close(fd);
	r = ProbeExecutableObject(file, &f);
	SAY("a file is recognised as a module that can be moved", r == 4 && f.text_size > 0 && f.MemSize > f.text_size);
	char *to = AllocSysMemory(0, f.MemSize + 0x30, 0);
	ModuleInfo_t *info = (void *)to;
	f.text_start = to + 0x30;
	r = LoadExecutableObject(file, &f);
	SAY("and put into memory", r == 0 && !strcmp(info->name, "tmod2") && info->entry >= (u32)to && info->entry < (u32)to + f.MemSize);
	r = LinkLibraryEntries(f.text_start, f.text_size);
	RegisterModule(info);
	SAY("and linked and listed", r == 0 && SearchModuleByName("tmod2") == info->id);
	ReleaseModule(info);
	SAY("and taken from the list", SearchModuleByName("tmod2") == -202);
	file[0] = 0;
	SAY("what isn't a module is refused", ProbeExecutableObject(file, &f) == -1 && LoadModuleBuffer(file) == -201);
	SAY("a file that isn't there too", LoadModule(PART("none.irx")) == -203);
	SAY("and a module that needs another version of a library", LoadModule(PART("other.irx")) == -200);
	SAY("a function that no version has answers with an error", newfn() == -1);
	printf("done\n");
	return MODULE_NO_RESIDENT_END;
}
