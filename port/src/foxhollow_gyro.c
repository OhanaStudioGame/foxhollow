#include "foxhollow_gyro.h"

#include <dolphin/pad.h>
#include <math.h>

#define STILL_RATE 0.02f
#define AIM_GAIN 2.6f
#define AIM_LIMIT_X 0.74f
#define AIM_LIMIT_Z 1.0f

static int sEnabled;
static float sSensitivity = 1.0f;
static float sSignY = 1.0f;
static float sAimX;
static float sAimZ;

static float clampf(float value, float low, float high) { return value < low ? low : value > high ? high : value; }

static float rate(float value) { return !isfinite(value) || fabsf(value) < STILL_RATE ? 0.0f : value; }

void fhGyroConfigure(int enabled, float sensitivity, int invertY) {
  sEnabled = enabled;
  sSensitivity = isfinite(sensitivity) ? clampf(sensitivity, 0.25f, 4.0f) : 1.0f;
  sSignY = invertY ? -1.0f : 1.0f;
}

int fhGyroRead(float frames, float* right, float* up) {
  float data[3] = {0.0f, 0.0f, 0.0f};
  float scale;
  *right = 0.0f;
  *up = 0.0f;
  if (!sEnabled || !(frames > 0.0f) || !PADGetSensorData(0, PAD_SENSOR_GYRO, data, 3)) {
    return 0;
  }
  scale = clampf(frames, 0.0f, 6.0f) / 60.0f * sSensitivity;
  *right = -rate(data[1]) * scale;
  *up = rate(data[0]) * scale * sSignY;
  return 1;
}

void fhGyroResetAim(void) {
  sAimX = 0.0f;
  sAimZ = 0.0f;
}

void fhGyroAim(float frames, float* x, float* z) {
  float right;
  float up;
  if (fhGyroRead(frames, &right, &up)) {
    sAimX = clampf(sAimX + right * AIM_GAIN, -AIM_LIMIT_X, AIM_LIMIT_X);
    sAimZ = clampf(sAimZ - up * AIM_GAIN, -AIM_LIMIT_Z, AIM_LIMIT_Z);
  }
  *x = clampf(*x + sAimX, -1.0f, 1.0f);
  *z = clampf(*z + sAimZ, -1.0f, 1.0f);
}
