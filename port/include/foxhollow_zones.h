#ifndef FOXHOLLOW_ZONES_H_
#define FOXHOLLOW_ZONES_H_

#ifdef __cplusplus
extern "C" {
#endif

enum { FH_ZONE_COUNT = 14, FH_ZONE_SLOTS = 4, FH_ZONE_ENV = 0x44 };

typedef struct FhZonePoint {
  float x, y, z;
  int layer, angle;
  unsigned char env[FH_ZONE_ENV];
} FhZonePoint;

void fhZonesInit(const char* userPath);
const char* fhZonesName(int zone);
int fhZonesFind(int map);
int fhZonesWarp(int zone);
int fhZonesUnlockBit(int zone);
void fhZonesTrack(int slot, int unlocked);
int fhZonesStay(int zone, float frames);
void fhZonesVisit(int zone, const FhZonePoint* point);
int fhZonesRank(int map);
void fhZonesOpenAll(int open);
void fhZonesSetArrival(int zone, int score, const FhZonePoint* point);
int fhZonesAvailable(int zone);
void fhZonesRequest(int zone);
int fhZonesTake(void);
int fhZonesOptions(int zone);
int fhZonesChoose(int zone, FhZonePoint* point);
int fhZonesNext(int zone, FhZonePoint* point);
void fhZonesHold(int zone);

#ifdef __cplusplus
}
#endif

#endif
