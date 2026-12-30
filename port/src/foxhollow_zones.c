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
enum { ARRIVAL_LIMIT = 12 };
static FhZonePoint sArrivals[FH_ZONE_COUNT][ARRIVAL_LIMIT];
static int sScores[FH_ZONE_COUNT][ARRIVAL_LIMIT];
static int sArrivalCount[FH_ZONE_COUNT];
static unsigned char sChoice[FH_ZONE_SLOTS][FH_ZONE_COUNT];
static int sHeld = -1;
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
      if (sChoice[slot][zone] != 0) {
        fprintf(file, "c %d %d %d\n", slot, sZones[zone].maps[0], sChoice[slot][zone]);
      }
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
  memset(sChoice, 0, sizeof(sChoice));
  sSlot = sRequest = sStayZone = sHeld = -1;
  sUnlocked = 0;
  sPath[0] = '\0';
  if (userPath == NULL || snprintf(sPath, sizeof(sPath), "%s/arrivals.txt", userPath) >= (int)sizeof(sPath)) {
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
    int slot, map, zone, choice;
    if (sscanf(line, "c %d %d %d", &slot, &map, &choice) == 3) {
      zone = fhZonesFind(map);
      if (slot >= 0 && slot < FH_ZONE_SLOTS && zone >= 0 && choice > 0 && choice < 32) {
        sChoice[slot][zone] = (unsigned char)choice;
      }
      continue;
    }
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
  if (sHeld >= 0 && zone >= 0) {
    if (zone == sHeld) {
      return 0;
    }
    sHeld = -1;
  }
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
  sChoice[sSlot][zone] = 0;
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
  int count, i;
  if (!validZone(zone) || score <= 0 || !validPoint(point)) {
    return;
  }
  count = sArrivalCount[zone];
  for (i = 0; i < count; i++) {
    const float x = sArrivals[zone][i].x - point->x;
    const float z = sArrivals[zone][i].z - point->z;
    if (x * x + z * z < 90000.0f) {
      if (sScores[zone][i] <= score) {
        return;
      }
      for (count--; i < count; i++) {
        sArrivals[zone][i] = sArrivals[zone][i + 1];
        sScores[zone][i] = sScores[zone][i + 1];
      }
      i = -1;
    }
  }
  for (i = 0; i < count && sScores[zone][i] <= score; i++) {
  }
  if (i < ARRIVAL_LIMIT) {
    int last;
    if (count == ARRIVAL_LIMIT) {
      count--;
    }
    for (last = count; last > i; last--) {
      sArrivals[zone][last] = sArrivals[zone][last - 1];
      sScores[zone][last] = sScores[zone][last - 1];
    }
    sArrivals[zone][i] = *point;
    sScores[zone][i] = score;
    count++;
  }
  sArrivalCount[zone] = count;
}

int fhZonesOptions(int zone) {
  if (!validZone(zone) || sSlot < 0) {
    return 0;
  }
  return sKnown[sSlot][zone] + (fhZonesWarp(zone) != 0) + (sOpenAll ? sArrivalCount[zone] : 0);
}

static int option(int zone, FhZonePoint* point) {
  const int count = fhZonesOptions(zone);
  int index;
  if (count == 0) {
    return -1;
  }
  if (sChoice[sSlot][zone] >= count) {
    sChoice[sSlot][zone] = 0;
  }
  index = sChoice[sSlot][zone];
  if (sKnown[sSlot][zone] && index-- == 0) {
    *point = sPoints[sSlot][zone];
    return 0;
  }
  if (fhZonesWarp(zone) != 0 && index-- == 0) {
    return fhZonesWarp(zone);
  }
  *point = sArrivals[zone][index];
  return 0;
}

int fhZonesNext(int zone, FhZonePoint* point) {
  const int count = fhZonesOptions(zone);
  if (count == 0) {
    return -1;
  }
  sChoice[sSlot][zone] = (unsigned char)((sChoice[sSlot][zone] + 1) % count);
  save();
  return option(zone, point);
}

int fhZonesChoose(int zone, FhZonePoint* point) {
  return validZone(zone) && zone == sHeld ? fhZonesNext(zone, point) : option(zone, point);
}

void fhZonesHold(int zone) { sHeld = zone; }

int fhZonesAvailable(int zone) {
  return fhZonesOptions(zone) != 0;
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
