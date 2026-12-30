#ifndef FOXHOLLOW_CHEATS_H_
#define FOXHOLLOW_CHEATS_H_

#ifdef __cplusplus
extern "C" {
#endif

enum { FH_CHEAT_HEALTH = 1, FH_CHEAT_MAGIC = 2, FH_CHEAT_ITEMS = 4, FH_CHEAT_ALL = 7 };
enum { FH_CHEAT_FILL = 1, FH_CHEAT_UNLOCK = 2, FH_CHEAT_LEAP = 4, FH_CHEAT_FLY = 8 };
enum { FH_FUN_JUMP = 1, FH_FUN_RUN = 2, FH_FUN_STRIKE = 4, FH_FUN_SPEED = 8, FH_FUN_ZONES = 16, FH_FUN_FLY = 32, FH_FUN_ALL = 63 };
enum { FH_SIZE_NORMAL, FH_SIZE_MINI, FH_SIZE_BIG, FH_SIZE_GIANT, FH_SIZE_COUNT };
enum { FH_CLOCK_NORMAL, FH_CLOCK_MORNING, FH_CLOCK_NOON, FH_CLOCK_NIGHT, FH_CLOCK_COUNT };

void fhCheatsSet(int flags);
int fhCheatsGet(void);
int fhCheatsDamage(int amount);
int fhCheatsRefill(int flag, int current, int maximum);
int fhCheatsKeepsItem(int gameBit);
int fhCheatsMoney(int amount);
void fhCheatsRequest(int actions);
int fhCheatsTakeRequest(void);
void fhFunSet(int flags);
int fhFunGet(void);
float fhFunRun(void);
int fhFunStrike(int damage, int hitPoints);
float fhFunFall(float height);
void fhFunCycleSpeed(void);
float fhFunSpeed(void);
void fhFunSetClock(int clock);
int fhFunGetClock(void);
float fhFunClock(float timeOfDay);
void fhFunSetSize(int size);
int fhFunGetSize(void);
float fhFunScale(void);
void fhFunSetFlying(int flying);
int fhFunFlying(void);

#ifdef __cplusplus
}
#endif

#endif
