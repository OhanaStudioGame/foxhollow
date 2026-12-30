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
  fhCheatsRequest(FH_CHEAT_UNLOCK | 16);
  assert(fhCheatsTakeRequest() == (FH_CHEAT_FILL | FH_CHEAT_UNLOCK) && !fhCheatsTakeRequest());
  assert(fhFunGet() == 0 && fhFunRun() == 1.0f && fhFunSpeed() == 1.0f);
  assert(fhFunStrike(1, 5) == 1 && fhFunFall(300.0f) == 300.0f && fhFunClock(123.0f) == 123.0f);
  fhFunCycleSpeed();
  assert(fhFunSpeed() == 1.0f);
  fhFunSet(FH_FUN_ALL | 128);
  assert(fhFunGet() == FH_FUN_ALL && fhFunRun() > 1.0f);
  assert(fhFunStrike(1, 5) == 5 && fhFunStrike(0, 5) == 0 && fhFunStrike(7, 5) == 7);
  assert(fhFunFall(300.0f) == 0.0f && fhFunFall(-20.0f) == -20.0f);
  fhFunCycleSpeed();
  assert(fhFunSpeed() == 2.0f);
  fhFunCycleSpeed();
  assert(fhFunSpeed() == 0.5f);
  fhFunSet(FH_FUN_JUMP);
  assert(fhFunSpeed() == 1.0f);
  fhFunSetClock(FH_CLOCK_NIGHT);
  assert(fhFunClock(10.0f) == 82800.0f);
  fhFunSetClock(99);
  assert(fhFunGetClock() == FH_CLOCK_NORMAL);
  fhCheatsRequest(FH_CHEAT_LEAP);
  assert(fhCheatsTakeRequest() == FH_CHEAT_LEAP);
  fhCheatsRequest(FH_CHEAT_FLY);
  assert(fhCheatsTakeRequest() == FH_CHEAT_FLY);
  fhFunSet(FH_FUN_FLY);
  assert(fhFunFall(300.0f) == 0.0f);
  assert(fhFunScale() == 1.0f);
  fhFunSetSize(FH_SIZE_MINI);
  assert(fhFunScale() < 1.0f);
  fhFunSetSize(FH_SIZE_GIANT);
  assert(fhFunScale() > 2.0f);
  fhFunSetSize(9);
  assert(fhFunGetSize() == FH_SIZE_NORMAL);
  fhFunSetFlying(5);
  assert(fhFunFlying() == 1);
  return 0;
}
