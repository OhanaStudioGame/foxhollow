#ifndef FOXHOLLOW_PROGRESS_H_
#define FOXHOLLOW_PROGRESS_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
  FH_FIND_CELL, FH_FIND_BAFOM, FH_FIND_CAVE, FH_FIND_STAFF, FH_FIND_TOKEN, FH_FIND_MAP, FH_FIND_GEAR,
  FH_FIND_SPIRIT, FH_FIND_STONE, FH_FIND_COUNT
};
enum { FH_FIND_PLACED = 3, FH_FIND_OTHER = 14, FH_FIND_GROUPS = 15 };

typedef struct FhFind {
  int category, group, map, offset, object, bit, gate, done;
  int placed, layer, visited;
  unsigned char acts[2];
  float x, y, z;
} FhFind;

typedef struct FhRadar {
  int category;
  float distance, angle, height;
} FhRadar;

void fhProgressReset(void);
void fhProgressParse(int map, int group, const unsigned char* data, size_t size, int (*code)(int object));
void fhProgressRefresh(int (*getBit)(int bit));
void fhProgressSetReady(int ready);
int fhProgressReady(void);
int fhProgressItems(const FhFind** items);
void fhProgressPlace(int map, int offset, float x, float y, float z, int layer, const unsigned char acts[2]);
int fhProgressNext(int category, int map, float x, float z, int (*available)(const FhFind* item));
void fhProgressSeek(int category);
int fhProgressTakeSeek(void);
struct FhZonePoint;
int fhProgressTarget(int category, int map, float x, float z, struct FhZonePoint* point);
void fhProgressCount(int category, int group, int* found, int* total);
void fhProgressMissing(int category, int french, char* out, size_t capacity);
int fhRadarEnabled(void);
void fhRadarEnable(int enabled);
void fhRadarSet(const FhRadar* target);
const FhRadar* fhRadarGet(void);
int fhProgressNearCave(float x, float z);
void fhProgressWakeZone(int warp, float x, float z, int layer);
void fhProgressUpdate(int map, const float position[3], const float camera[3], float frames);

#ifdef __cplusplus
}
#endif

#endif
