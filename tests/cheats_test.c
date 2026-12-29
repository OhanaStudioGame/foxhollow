#include "foxhollow_cheats.h"
#include <assert.h>

int main(void) {
  assert(fhCheatsGet() == 0);
  assert(fhCheatsDamage(3) == 3 && fhCheatsDamage(-3) == -3);
  assert(fhCheatsRefill(FH_CHEAT_HEALTH, 2, 12) == 2);
  assert(fhCheatsMoney(-5) == -5 && !fhCheatsKeepsItem(0x66C));
  fhCheatsSet(FH_CHEAT_HEALTH);
  assert(fhCheatsDamage(3) == 0 && fhCheatsDamage(-3) == -3);
  assert(fhCheatsRefill(FH_CHEAT_HEALTH, 2, 12) == 12 && fhCheatsRefill(FH_CHEAT_MAGIC, 2, 12) == 2);
  assert(!fhCheatsKeepsItem(0x66C));
  fhCheatsSet(FH_CHEAT_MAGIC);
  assert(fhCheatsDamage(3) == 3 && fhCheatsRefill(FH_CHEAT_MAGIC, 0, 100) == 100);
  assert(fhCheatsRefill(FH_CHEAT_MAGIC, 0, 0) == 0);
  fhCheatsSet(FH_CHEAT_ITEMS);
  assert(fhCheatsMoney(-5) == 0 && fhCheatsMoney(5) == 5);
  assert(fhCheatsKeepsItem(0x66C) && fhCheatsKeepsItem(0x13D) && !fhCheatsKeepsItem(0x0A9) && !fhCheatsKeepsItem(0x698));
  fhCheatsSet(255);
  assert(fhCheatsGet() == FH_CHEAT_ALL);
  assert(!fhCheatsTakeRequest());
  fhCheatsRequest(FH_CHEAT_FILL);
  fhCheatsRequest(FH_CHEAT_UNLOCK | 8);
  assert(fhCheatsTakeRequest() == (FH_CHEAT_FILL | FH_CHEAT_UNLOCK) && !fhCheatsTakeRequest());
  return 0;
}
