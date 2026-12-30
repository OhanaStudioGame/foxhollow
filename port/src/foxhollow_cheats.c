#include "foxhollow_cheats.h"

static int sFlags;
static int sRequest;
static int sFun;
static int sClock;
static int sSize;
static int sFlying;
static float sSpeed = 1.0f;

void fhCheatsSet(int flags) { sFlags = flags & FH_CHEAT_ALL; }

int fhCheatsGet(void) { return sFlags; }

int fhCheatsDamage(int amount) { return (sFlags & FH_CHEAT_HEALTH) != 0 && amount > 0 ? 0 : amount; }

int fhCheatsRefill(int flag, int current, int maximum) {
  return (sFlags & flag) != 0 && current < maximum ? maximum : current;
}

int fhCheatsMoney(int amount) { return (sFlags & FH_CHEAT_ITEMS) != 0 && amount < 0 ? 0 : amount; }

void fhCheatsRequest(int actions) { sRequest |= actions & (FH_CHEAT_FILL | FH_CHEAT_UNLOCK | FH_CHEAT_LEAP | FH_CHEAT_FLY); }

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

void fhFunSet(int flags) {
  sFun = flags & FH_FUN_ALL;
  if ((sFun & FH_FUN_SPEED) == 0) {
    sSpeed = 1.0f;
  }
}

int fhFunGet(void) { return sFun; }

float fhFunRun(void) { return (sFun & FH_FUN_RUN) != 0 ? 1.8f : 1.0f; }

int fhFunStrike(int damage, int hitPoints) {
  return (sFun & FH_FUN_STRIKE) != 0 && damage > 0 && damage < hitPoints ? hitPoints : damage;
}

float fhFunFall(float height) { return (sFun & (FH_FUN_JUMP | FH_FUN_FLY)) != 0 && height > 0.0f ? 0.0f : height; }

void fhFunCycleSpeed(void) {
  if ((sFun & FH_FUN_SPEED) != 0) {
    sSpeed = sSpeed == 1.0f ? 2.0f : sSpeed == 2.0f ? 0.5f : 1.0f;
  }
}

float fhFunSpeed(void) { return sSpeed; }

void fhFunSetClock(int clock) { sClock = clock >= 0 && clock < FH_CLOCK_COUNT ? clock : FH_CLOCK_NORMAL; }

int fhFunGetClock(void) { return sClock; }

void fhFunSetSize(int size) { sSize = size >= 0 && size < FH_SIZE_COUNT ? size : FH_SIZE_NORMAL; }

int fhFunGetSize(void) { return sSize; }

float fhFunScale(void) {
  static const float scales[FH_SIZE_COUNT] = {1.0f, 0.5f, 1.6f, 2.5f};
  return scales[sSize];
}

void fhFunSetFlying(int flying) { sFlying = flying != 0; }

int fhFunFlying(void) { return sFlying; }

float fhFunClock(float timeOfDay) {
  switch (sClock) {
  case FH_CLOCK_MORNING:
    return 23400.0f;
  case FH_CLOCK_NOON:
    return 46800.0f;
  case FH_CLOCK_NIGHT:
    return 82800.0f;
  default:
    return timeOfDay;
  }
}
