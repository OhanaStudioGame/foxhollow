#include "foxhollow_gyro.h"
#include "foxhollow_quicksave.h"
#include <assert.h>
#include <dolphin/pad.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static float sRate[3];
static int sAvailable = 1;

BOOL PADGetSensorData(const u32 port, const PADSensorType sensor, f32* data, const int count) {
  assert(port == 0 && sensor == PAD_SENSOR_GYRO && count == 3);
  memcpy(data, sRate, sizeof(sRate));
  return sAvailable;
}

static void gyro(void) {
  float right, up, x, z;
  int i;
  fhGyroConfigure(0, 1.0f, 0);
  sRate[0] = 1.0f;
  assert(!fhGyroRead(1.0f, &right, &up) && right == 0.0f && up == 0.0f);
  fhGyroConfigure(1, 1.0f, 0);
  sRate[1] = -1.0f;
  assert(fhGyroRead(6.0f, &right, &up) && fabsf(right - 0.1f) < 1e-5f && fabsf(up - 0.1f) < 1e-5f);
  fhGyroConfigure(1, 2.0f, 1);
  assert(fhGyroRead(6.0f, &right, &up) && fabsf(right - 0.2f) < 1e-5f && fabsf(up + 0.2f) < 1e-5f);
  sRate[0] = NAN;
  sRate[1] = 0.01f;
  assert(fhGyroRead(6.0f, &right, &up) && right == 0.0f && up == 0.0f);
  assert(!fhGyroRead(0.0f, &right, &up));
  fhGyroConfigure(1, 1.0f, 0);
  fhGyroResetAim();
  sRate[0] = 3.0f;
  sRate[1] = -3.0f;
  for (i = 0; i < 100; i++) {
    x = z = 0.0f;
    fhGyroAim(1.0f, &x, &z);
  }
  assert(fabsf(x - 0.74f) < 1e-5f && z == -1.0f);
  sAvailable = 0;
  x = 1.0f;
  z = 0.5f;
  fhGyroAim(1.0f, &x, &z);
  assert(x == 1.0f && z == -0.5f);
  fhGyroResetAim();
  x = z = 0.25f;
  fhGyroAim(1.0f, &x, &z);
  assert(x == 0.25f && z == 0.25f);
}

static void quick(void) {
  char directory[] = "/tmp/foxhollow-quick-XXXXXX";
  char path[128];
  unsigned char data[64], read[64];
  FILE* file;
  memset(data, 7, sizeof(data));
  memset(read, 0, sizeof(read));
  assert(mkdtemp(directory) != NULL);
  fhQuickInit(directory);
  assert(!fhQuickExists() && !fhQuickWrite(data, sizeof(data)));
  fhQuickTrack(1);
  assert(!fhQuickExists() && !fhQuickRead(read, sizeof(read)));
  fhQuickRequest(FH_QUICK_LOAD);
  assert(fhQuickTake() == FH_QUICK_NONE);
  assert(fhQuickWrite(data, sizeof(data)) && fhQuickExists());
  fhQuickTrack(0);
  assert(!fhQuickExists());
  fhQuickInit(directory);
  fhQuickTrack(1);
  assert(fhQuickExists() && fhQuickRead(read, sizeof(read)) && memcmp(read, data, sizeof(data)) == 0);
  assert(!fhQuickRead(read, sizeof(read) - 1));
  snprintf(path, sizeof(path), "%s/quicksave-1.bin", directory);
  file = fopen(path, "r+b");
  assert(file != NULL && fseek(file, 30, SEEK_SET) == 0);
  fputc(99, file);
  fclose(file);
  memset(read, 3, sizeof(read));
  assert(!fhQuickRead(read, sizeof(read)) && read[0] == 3);
  fhQuickRequest(FH_QUICK_LOAD);
  assert(fhQuickTick(0.5f) == FH_NOTICE_NONE && fhQuickTake() == FH_QUICK_LOAD);
  fhQuickRequest(FH_QUICK_SAVE);
  assert(fhQuickTick(1.5f) == FH_NOTICE_REFUSED && fhQuickTake() == FH_QUICK_NONE);
  assert(fhQuickTick(3.0f) == FH_NOTICE_NONE);
  {
    FhQuickInfo info;
    char second[128];
    fhQuickSetMap(29);
    fhQuickSelect(1);
    assert(!fhQuickExists() && fhQuickWrite(data, sizeof(data)));
    fhQuickInit(directory);
    fhQuickTrack(1);
    fhQuickInfo(1, &info);
    assert(info.exists && info.map == 29 && info.time > 1000000);
    fhQuickInfo(0, &info);
    assert(info.exists && info.map == -1);
    fhQuickInfo(3, &info);
    assert(!info.exists);
    fhQuickSelect(1);
    memset(read, 0, sizeof(read));
    assert(fhQuickRead(read, sizeof(read)) && memcmp(read, data, sizeof(data)) == 0);
    snprintf(second, sizeof(second), "%s/quicksave-1-2.bin", directory);
    assert(truncate(second, 16 + (long)sizeof(data)) == 0);
    fhQuickInit(directory);
    fhQuickTrack(1);
    fhQuickInfo(1, &info);
    assert(info.exists && info.map == -1 && info.time > 1000000);
    fhQuickSelect(1);
    assert(fhQuickRead(read, sizeof(read)));
    unlink(second);
  }
  fhQuickTrack(7);
  assert(!fhQuickExists());
  unlink(path);
  rmdir(directory);
}

int main(void) {
  gyro();
  quick();
  return 0;
}
