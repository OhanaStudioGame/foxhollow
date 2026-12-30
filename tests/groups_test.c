#include "foxhollow_groups.h"
#include <assert.h>
#include <string.h>

static unsigned char sTrigger[0x50];

static void command(int index, int flags, int code, int a, int b) {
  unsigned char* c = sTrigger + 0x18 + index * 4;
  c[0] = (unsigned char)flags;
  c[1] = (unsigned char)code;
  c[2] = (unsigned char)a;
  c[3] = (unsigned char)b;
}

int main(void) {
  fhGroupsReset();
  assert(fhGroupsFor(7) == 0x42Du && fhGroupsFor(18) == 0 && fhGroupsFor(-1) == 0 && fhGroupsFor(200) == 0);
  command(0, 1, 0x1A, 4, 18);
  command(1, 2, 0x1B, 4, 18);
  command(2, 2, 0x1A, 6, 10);
  command(3, 1, 0x1B, 6, 10);
  fhGroupsTrigger(56, sTrigger, sizeof(sTrigger));
  assert(fhGroupsFor(18) == 0x10u && fhGroupsFor(10) == 0x40u);
  memset(sTrigger, 0, sizeof(sTrigger));
  command(0, 1, 0x13, 0, 9);
  command(1, 2, 0x14, 0, 9);
  fhGroupsTrigger(18, sTrigger, sizeof(sTrigger));
  assert(fhGroupsFor(18) == 0x10u);
  command(2, 1, 0x27, 0, 14);
  fhGroupsTrigger(18, sTrigger, 0x20);
  assert(fhGroupsFor(18) == 0x10u);
  fhGroupsTrigger(18, sTrigger, sizeof(sTrigger));
  assert(fhGroupsFor(18) == 0x210u);
  memset(sTrigger, 0, sizeof(sTrigger));
  command(0, 1, 0x1A, 12, 4);
  command(1, 1, 0x1B, 0, 4);
  command(2, 0, 0x1A, 13, 4);
  command(3, 1, 0x1A, 40, 4);
  command(4, 1, 0x1A, 3, 250);
  fhGroupsTrigger(57, sTrigger, sizeof(sTrigger));
  assert(fhGroupsFor(4) == 0);
  return 0;
}
