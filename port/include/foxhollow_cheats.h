#ifndef FOXHOLLOW_CHEATS_H_
#define FOXHOLLOW_CHEATS_H_

#ifdef __cplusplus
extern "C" {
#endif

enum { FH_CHEAT_HEALTH = 1, FH_CHEAT_MAGIC = 2, FH_CHEAT_ITEMS = 4, FH_CHEAT_ALL = 7 };

void fhCheatsSet(int flags);
int fhCheatsGet(void);
int fhCheatsDamage(int amount);
int fhCheatsRefill(int flag, int current, int maximum);
int fhCheatsKeepsItem(int gameBit);
int fhCheatsMoney(int amount);
void fhCheatsRequestMaximum(void);
int fhCheatsTakeMaximum(void);

#ifdef __cplusplus
}
#endif

#endif
