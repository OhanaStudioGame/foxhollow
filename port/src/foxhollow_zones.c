#include "foxhollow_zones.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct Zone {
  const char* name;
  int maps[3];
  int warp;
  int unlockBit;
} Zone;

static const Zone sZones[FH_ZONE_COUNT] = {
    {"ThornTail Hollow", {7, 8, -1}, 0, 0},
    {"Moon Mountain Pass", {18, -1, -1}, 0, 0},
    {"Krazoa Palace", {11, -1, -1}, 0, 0},
    {"SnowHorn Wastes", {10, -1, -1}, 0, 0},
    {"Ice Mountain", {23, 24, 25}, 0, 0},
    {"DarkIce Mines", {19, -1, -1}, 0x77, 0x3F9},
    {"DarkIce Mines 2", {27, -1, -1}, 0, 0},
    {"LightFoot Village", {14, -1, -1}, 0, 0},
    {"Cape Claw", {29, -1, -1}, 0, 0},
    {"CloudRunner Fortress", {12, -1, -1}, 0x63, 0x3FA},
    {"Ocean Force Point", {50, -1, -1}, 0, 0},
    {"Walled City", {13, -1, -1}, 0x78, 0x3FB},
    {"Volcano Force Point", {4, -1, -1}, 0, 0},
    {"Dragon Rock", {2, 52, -1}, 0x79, 0x3FC},
};

static FhZonePoint sPoints[FH_ZONE_SLOTS][FH_ZONE_COUNT];
static unsigned char sKnown[FH_ZONE_SLOTS][FH_ZONE_COUNT];
static FhZonePoint sArrivals[FH_ZONE_COUNT];
static int sScores[FH_ZONE_COUNT];
static int sOpenAll;
static char sPath[1024];
static int sSlot = -1;
static int sUnlocked;
static int sRequest = -1;
static int sStayZone = -1;
static float sStayFrames;

static int validZone(int zone) { return zone >= 0 && zone < FH_ZONE_COUNT; }

static int validPoint(const FhZonePoint* point) {
  return isfinite(point->x) && isfinite(point->y) && isfinite(point->z) && fabsf(point->x) < 1e6f &&
         fabsf(point->y) < 1e6f && fabsf(point->z) < 1e6f && point->layer >= -128 && point->layer <= 127 &&
         point->angle >= -128 && point->angle <= 127;
}

static int save(void) {
  char temporary[sizeof(sPath) + 4];
  FILE* file;
  int slot, zone, i, failed;
  if (sPath[0] == '\0') {
    return 0;
  }
  snprintf(temporary, sizeof(temporary), "%s.tmp", sPath);
  file = fopen(temporary, "w");
  if (file == NULL) {
    return 0;
  }
  for (slot = 0; slot < FH_ZONE_SLOTS; slot++) {
    for (zone = 0; zone < FH_ZONE_COUNT; zone++) {
      const FhZonePoint* point = &sPoints[slot][zone];
      if (!sKnown[slot][zone]) {
        continue;
      }
      fprintf(file, "%d %d %.9g %.9g %.9g %d %d ", slot, sZones[zone].maps[0], point->x, point->y, point->z,
              point->layer, point->angle);
      for (i = 0; i < FH_ZONE_ENV; i++) {
        fprintf(file, "%02x", point->env[i]);
      }
      fputc('\n', file);
    }
  }
  failed = ferror(file);
  failed |= fclose(file);
  return !failed && rename(temporary, sPath) == 0;
}

static int parseEnv(const char* text, unsigned char* env) {
  int i;
  if (strlen(text) != FH_ZONE_ENV * 2) {
    return 0;
  }
  for (i = 0; i < FH_ZONE_ENV; i++) {
    unsigned int value;
    if (sscanf(text + i * 2, "%2x", &value) != 1) {
      return 0;
    }
    env[i] = (unsigned char)value;
  }
  return 1;
}

void fhZonesInit(const char* userPath) {
  char line[512];
  FILE* file;
  memset(sKnown, 0, sizeof(sKnown));
  sSlot = sRequest = sStayZone = -1;
  sUnlocked = 0;
  sPath[0] = '\0';
  if (userPath == NULL || snprintf(sPath, sizeof(sPath), "%s/zones.txt", userPath) >= (int)sizeof(sPath)) {
    sPath[0] = '\0';
    return;
  }
  file = fopen(sPath, "r");
  if (file == NULL) {
    return;
  }
  while (fgets(line, sizeof(line), file) != NULL) {
    FhZonePoint point;
    char env[FH_ZONE_ENV * 2 + 2];
    int slot, map, zone;
    if (sscanf(line, "%d %d %f %f %f %d %d %137s", &slot, &map, &point.x, &point.y, &point.z, &point.layer,
               &point.angle, env) != 8) {
      continue;
    }
    zone = fhZonesFind(map);
    if (slot >= 0 && slot < FH_ZONE_SLOTS && zone >= 0 && validPoint(&point) && parseEnv(env, point.env)) {
      sPoints[slot][zone] = point;
      sKnown[slot][zone] = 1;
    }
  }
  fclose(file);
}

const char* fhZonesName(int zone) { return validZone(zone) ? sZones[zone].name : ""; }

int fhZonesFind(int map) {
  int zone, i;
  for (zone = 0; map >= 0 && zone < FH_ZONE_COUNT; zone++) {
    for (i = 0; i < 3; i++) {
      if (sZones[zone].maps[i] == map) {
        return zone;
      }
    }
  }
  return -1;
}

int fhZonesWarp(int zone) {
  return validZone(zone) && (sUnlocked & (1 << zone)) != 0 ? sZones[zone].warp : 0;
}

int fhZonesUnlockBit(int zone) { return validZone(zone) ? sZones[zone].unlockBit : 0; }

void fhZonesTrack(int slot, int unlocked) {
  sSlot = slot >= 0 && slot < FH_ZONE_SLOTS ? slot : 0;
  sUnlocked = unlocked;
}

int fhZonesStay(int zone, float frames) {
  if (!validZone(zone) || sSlot < 0 || sKnown[sSlot][zone]) {
    sStayZone = -1;
    return 0;
  }
  if (zone != sStayZone) {
    sStayZone = zone;
    sStayFrames = 0.0f;
  }
  sStayFrames += frames;
  return sStayFrames >= 120.0f;
}

void fhZonesVisit(int zone, const FhZonePoint* point) {
  if (!validZone(zone) || sSlot < 0 || !validPoint(point)) {
    return;
  }
  sPoints[sSlot][zone] = *point;
  sKnown[sSlot][zone] = 1;
  save();
}

int fhZonesRank(int map) {
  const int zone = fhZonesFind(map);
  int i;
  for (i = 0; zone >= 0 && i < 3; i++) {
    if (sZones[zone].maps[i] == map) {
      return i;
    }
  }
  return -1;
}

void fhZonesOpenAll(int open) { sOpenAll = open != 0; }

void fhZonesSetArrival(int zone, int score, const FhZonePoint* point) {
  if (validZone(zone) && score > 0 && validPoint(point) && (sScores[zone] == 0 || score < sScores[zone])) {
    sArrivals[zone] = *point;
    sScores[zone] = score;
  }
}

int fhZonesAvailable(int zone) {
  return validZone(zone) && sSlot >= 0 &&
         (sKnown[sSlot][zone] || fhZonesWarp(zone) != 0 || (sOpenAll && sScores[zone] != 0));
}

void fhZonesRequest(int zone) {
  if (fhZonesAvailable(zone)) {
    sRequest = zone;
  }
}

int fhZonesTake(void) {
  const int zone = sRequest;
  sRequest = -1;
  return zone;
}

int fhZonesPoint(int zone, FhZonePoint* point) {
  if (!validZone(zone) || sSlot < 0) {
    return 0;
  }
  if (sKnown[sSlot][zone]) {
    *point = sPoints[sSlot][zone];
    return 1;
  }
  if (sOpenAll && sScores[zone] != 0) {
    *point = sArrivals[zone];
    return 1;
  }
  return 0;
}
