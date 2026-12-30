#include "foxhollow_zones.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void) {
  char directory[] = "/tmp/foxhollow-zones-XXXXXX";
  char path[128];
  FhZonePoint point = {1.5f, -20.25f, 3000.125f, -1, -64, {0}};
  FhZonePoint read;
  FILE* file;
  int zone;
  assert(mkdtemp(directory) != NULL);
  snprintf(path, sizeof(path), "%s/arrivals.txt", directory);
  point.env[0] = 0xAB;
  point.env[FH_ZONE_ENV - 1] = 0xFF;
  fhZonesInit(directory);
  assert(fhZonesFind(7) == 0 && fhZonesFind(8) == 0 && fhZonesFind(-1) == -1 && fhZonesFind(100) == -1);
  for (zone = 0; zone < FH_ZONE_COUNT; zone++) assert(fhZonesName(zone)[0] != '\0' && !fhZonesAvailable(zone));
  assert(!fhZonesStay(0, 500.0f));
  fhZonesTrack(1, 0);
  assert(!fhZonesStay(0, 60.0f) && fhZonesStay(0, 60.0f));
  assert(!fhZonesStay(1, 60.0f) && !fhZonesStay(0, 60.0f));
  fhZonesVisit(0, &point);
  assert(fhZonesAvailable(0) && !fhZonesStay(0, 500.0f));
  read = point;
  read.x = NAN;
  fhZonesVisit(1, &read);
  assert(!fhZonesAvailable(1));
  fhZonesRequest(1);
  assert(fhZonesTake() == -1);
  fhZonesRequest(0);
  assert(fhZonesTake() == 0 && fhZonesTake() == -1);
  zone = fhZonesFind(19);
  assert(fhZonesUnlockBit(zone) == 0x3F9 && fhZonesWarp(zone) == 0);
  fhZonesTrack(1, 1 << zone);
  assert(fhZonesWarp(zone) == 0x77 && fhZonesAvailable(zone));
  fhZonesTrack(2, 0);
  assert(!fhZonesAvailable(0) && !fhZonesAvailable(zone));
  file = fopen(path, "a");
  assert(file != NULL);
  fputs("9 7 0 0 0 0 0 00\nbroken\n1 18 nan 0 0 0 0 00\n", file);
  fclose(file);
  fhZonesInit(directory);
  assert(!fhZonesAvailable(0));
  fhZonesTrack(1, 0);
  assert(fhZonesChoose(0, &read) == 0 && memcmp(&read, &point, sizeof(point)) == 0);
  assert(fhZonesChoose(1, &read) == -1 && fhZonesNext(1, &read) == -1);
  fhZonesTrack(2, 0);
  point.x = 1000.0f;
  fhZonesSetArrival(3, 12, &point);
  assert(!fhZonesAvailable(3) && fhZonesChoose(3, &read) == -1);
  fhZonesOpenAll(1);
  assert(fhZonesAvailable(3) && fhZonesChoose(3, &read) == 0 && read.x == 1000.0f && !fhZonesAvailable(4));
  point.x = 1100.0f;
  fhZonesSetArrival(3, 13, &point);
  assert(fhZonesOptions(3) == 1);
  fhZonesSetArrival(3, 5, &point);
  assert(fhZonesOptions(3) == 1 && fhZonesChoose(3, &read) == 0 && read.x == 1100.0f);
  point.x = 5000.0f;
  fhZonesSetArrival(3, 2, &point);
  assert(fhZonesOptions(3) == 2 && fhZonesChoose(3, &read) == 0 && read.x == 5000.0f);
  assert(fhZonesChoose(3, &read) == 0 && read.x == 5000.0f);
  fhZonesHold(3);
  assert(!fhZonesStay(3, 500.0f));
  assert(fhZonesChoose(3, &read) == 0 && read.x == 1100.0f);
  fhZonesInit(directory);
  fhZonesTrack(2, 0);
  assert(fhZonesChoose(3, &read) == 0 && read.x == 1100.0f);
  assert(fhZonesNext(3, &read) == 0 && read.x == 5000.0f);
  fhZonesHold(3);
  assert(!fhZonesStay(-1, 500.0f) && !fhZonesStay(3, 500.0f) && fhZonesStay(4, 500.0f) && fhZonesStay(3, 500.0f));
  for (zone = 0; zone < 40; zone++) {
    point.x = 10000.0f + 1000.0f * (float)zone;
    fhZonesSetArrival(3, 40 - zone, &point);
  }
  assert(fhZonesOptions(3) == 12);
  fhZonesOpenAll(0);
  assert(!fhZonesAvailable(3));
  assert(fhZonesRank(24) == 1 && fhZonesRank(7) == 0 && fhZonesRank(99) == -1);
  fhZonesInit(NULL);
  unlink(path);
  rmdir(directory);
  return 0;
}
