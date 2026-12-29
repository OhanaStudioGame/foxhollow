#include "foxhollow_cheats.h"

static int sFlags;
static int sRequest;

void fhCheatsSet(int flags) { sFlags = flags & FH_CHEAT_ALL; }

int fhCheatsGet(void) { return sFlags; }

int fhCheatsDamage(int amount) { return (sFlags & FH_CHEAT_HEALTH) != 0 && amount > 0 ? 0 : amount; }

int fhCheatsRefill(int flag, int current, int maximum) {
  return (sFlags & flag) != 0 && current < maximum ? maximum : current;
}

int fhCheatsMoney(int amount) { return (sFlags & FH_CHEAT_ITEMS) != 0 && amount < 0 ? 0 : amount; }

void fhCheatsRequest(int actions) { sRequest |= actions & (FH_CHEAT_FILL | FH_CHEAT_UNLOCK); }

int fhCheatsTakeRequest(void) {
  const int requested = sRequest;
  sRequest = 0;
  return requested;
}

int fhCheatsKeepsItem(int gameBit) {
  if ((sFlags & FH_CHEAT_ITEMS) == 0) {
    return 0;
  }
  switch (gameBit) {
  case 0x0C1:
  case 0x13D:
  case 0x3F5:
  case 0x5D6:
  case 0x66C:
  case 0x86A:
    return 1;
  default:
    return 0;
  }
}
