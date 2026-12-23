// The serial port's library in version 1.2, with and without functions of a multitap's driver. `slots.c` loads it.
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <sysclib.h>
#include <xsio2man.h>
#include "say.h"
IRX_ID("serial", 1, 1);
static int asked, updated;
static int change(s32 *a) { asked = a[0]; a[4] = 1; return 7; }
static int most(int port) { return port + 40; }
static int most2(int port) { return port + 50; }
static void update(void) { updated++; }
static u8 in[256], out[256];
static sio2_transfer_data_t t;
static void order(int i, int port, int device, int what, int size) {
	t.regdata[i] = port | 0x40 | (size << 8) | (size << 18);
	t.port_ctrl1[port] = 0xff020505;
	t.port_ctrl2[port] = 0x00030064;
	in[t.in_size] = device;
	in[t.in_size + 1] = what;
	t.in_size += size;
	t.out_size += size;
}

int _start(int argc, char **argv) {
	s32 a[8] = { 0, -1, 0, -1 };
	SAY("  the first slot of every port can be chosen", sio2_mtap_change_slot(a) == 1 && a[4] == 1 && a[5] == 1 && a[6] == 1 && a[7] == 1);
	a[2] = 1;
	SAY("  the second can't", sio2_mtap_change_slot(a) == 0 && a[4] == 1 && a[6] == 0);
	SAY("  a port has one slot", sio2_mtap_get_slot_max(0) == 1 && sio2_mtap_get_slot_max2(1) == 1);
	sio2_mtap_change_slot_set(change);
	sio2_mtap_get_slot_max_set(most);
	sio2_mtap_get_slot_max2_set(most2);
	sio2_mtap_update_slots_set(update);
	a[0] = 3;
	sio2_mtap_update_slots();
	SAY("  a driver's own functions are called", sio2_mtap_change_slot(a) == 7 && asked == 3 && sio2_mtap_get_slot_max(1) == 41 && sio2_mtap_get_slot_max2(1) == 51 && updated == 1);
	sio2_mtap_change_slot_set(NULL);
	sio2_mtap_get_slot_max_set(NULL);
	sio2_mtap_get_slot_max2_set(NULL);
	sio2_mtap_update_slots_set(NULL);
	SAY("  and then no longer", sio2_mtap_get_slot_max(1) == 1);

	// A controller, a multitap, and the controller again: every order has a bit that says whether anyone answered.
	t.in = in;
	t.out = out;
	order(0, 0, 0x01, 0x42, 5);
	order(1, 2, 0x21, 0x12, 6);
	order(2, 0, 0x01, 0x42, 5);
	sio2_mtap_transfer_init();
	sio2_transfer2(&t);
	sio2_transfer_reset2();
	SAY("  only the multitap doesn't answer", (t.stat6c >> 16) == 2);
	SAY("  the controller does, before and after it", out[1] == out[12] && (out[1] & 0xf0) != 0xf0 && out[2] == 0x5a && out[13] == 0x5a);
	return MODULE_NO_RESIDENT_END;
}
