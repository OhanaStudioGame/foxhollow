#include "foxhollow_groups.h"

#include <string.h>

#define MAP_LIMIT 80
#define COMMAND_FIRST 0x18
#define COMMAND_LAST 0x38
#define BIT(group) (1u << (group))

enum {
  COMMAND_OWN_ON = 0x13,
  COMMAND_OWN_OFF = 0x14,
  COMMAND_ON = 0x1A,
  COMMAND_OFF = 0x1B,
  COMMAND_LOAD = 0x27,
  COMMAND_FREE = 0x28,
  COMMAND_LOCK = 0x2A,
  COMMAND_UNLOCK = 0x2B
};

static unsigned int sGroups[MAP_LIMIT];

void fhGroupsReset(void) {
  memset(sGroups, 0, sizeof(sGroups));
  sGroups[2] = BIT(15) | BIT(16);
  sGroups[7] = BIT(0) | BIT(2) | BIT(3) | BIT(5) | BIT(10);
  sGroups[12] = BIT(0);
  sGroups[13] = BIT(0) | BIT(1) | BIT(5) | BIT(10) | BIT(11);
  sGroups[19] = BIT(0) | BIT(22);
  sGroups[29] = BIT(0) | BIT(31);
}

static int runs(const unsigned char* command, int leg) {
  const int direction = command[0] & 3;
  return (direction & leg) != 0 || (direction == 0 && (command[0] & 0x10) != 0);
}

void fhGroupsTrigger(int map, const unsigned char* placement, size_t size) {
  int leg;
  for (leg = 1; leg <= 2; leg++) {
    unsigned int on[8];
    int maps[8];
    int off[8];
    int onCount = 0, offCount = 0, crossing = 0;
    size_t position;
    int i, j;
    for (position = COMMAND_FIRST; position < COMMAND_LAST && position + 4 <= size; position += 4) {
      const unsigned char* c = placement + position;
      const int value = (c[2] << 8) | c[3];
      if (!runs(c, leg)) {
        continue;
      }
      switch (c[1]) {
      case COMMAND_OWN_ON:
        if (value < 32) {
          maps[onCount] = map;
          on[onCount++] = BIT(value);
        }
        break;
      case COMMAND_ON:
        if (c[2] < 32) {
          maps[onCount] = c[3];
          on[onCount++] = BIT(c[2]);
          crossing |= c[3] != map;
        }
        break;
      case COMMAND_OWN_OFF:
        off[offCount++] = map;
        break;
      case COMMAND_OFF:
        off[offCount++] = c[3];
        crossing |= c[3] != map;
        break;
      case COMMAND_LOAD:
      case COMMAND_FREE:
      case COMMAND_LOCK:
      case COMMAND_UNLOCK:
        crossing = 1;
        break;
      default:
        break;
      }
    }
    for (i = 0; i < onCount; i++) {
      int keep = maps[i] < MAP_LIMIT && (maps[i] != map || crossing);
      for (j = 0; j < offCount; j++) {
        keep &= off[j] != maps[i];
      }
      if (keep) {
        sGroups[maps[i]] |= on[i];
      }
    }
  }
}

unsigned int fhGroupsFor(int map) { return map >= 0 && map < MAP_LIMIT ? sGroups[map] : 0; }
