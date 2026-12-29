#include "foxhollow_camera.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CAMERA_GRACE 4
#define STICK_DEADZONE 12.0f
#define STICK_RANGE 72.0f
#define STICK_YAW 0.045f
#define STICK_PITCH 0.030f
#define DRAG_YAW 3.0f
#define DRAG_PITCH 2.0f
#define PITCH_MIN -0.35f
#define PITCH_MAX 1.10f
#define DISTANCE_MIN 70.0f

static int sLoaded;
static int sEnabled;
static float sSensitivity = 1.0f;
static float sSignX = 1.0f;
static float sSignY = 1.0f;
static int sActive;
static int sEngaged;
static int sTouchStick;
static float sStickX;
static float sStickY;
static float sDragX;
static float sDragY;
static float sYaw;
static float sPitch;
static float sDistance;

static int flag(const char* name) {
  const char* value = getenv(name);
  return value != NULL && strcmp(value, "1") == 0;
}

static void load(void) {
  const char* sensitivity;
  if (sLoaded) {
    return;
  }
  sLoaded = 1;
  sEnabled = flag("FOXHOLLOW_FREE_CAMERA");
  sSignX = flag("FOXHOLLOW_CAMERA_INVERT_X") ? 1.0f : -1.0f;
  sSignY = flag("FOXHOLLOW_CAMERA_INVERT_Y") ? -1.0f : 1.0f;
  sensitivity = getenv("FOXHOLLOW_CAMERA_SENSITIVITY");
  if (sensitivity != NULL) {
    float value = strtof(sensitivity, NULL);
    if (isfinite(value) && value >= 0.25f && value <= 4.0f) {
      sSensitivity = value;
    }
  }
}

static float clampf(float value, float low, float high) {
  return value < low ? low : value > high ? high : value;
}

static float axis(int value) {
  float magnitude = fabsf((float)value);
  if (magnitude <= STICK_DEADZONE) {
    return 0.0f;
  }
  magnitude = clampf((magnitude - STICK_DEADZONE) / (STICK_RANGE - STICK_DEADZONE), 0.0f, 1.0f);
  return value < 0 ? -magnitude : magnitude;
}

int fhFreeCameraEnabled(void) {
  load();
  return sEnabled;
}

void fhFreeCameraConfigure(int enabled, float sensitivity, int invertX, int invertY) {
  sLoaded = 1;
  sEnabled = enabled;
  sSensitivity = isfinite(sensitivity) ? clampf(sensitivity, 0.25f, 4.0f) : 1.0f;
  sSignX = invertX ? 1.0f : -1.0f;
  sSignY = invertY ? -1.0f : 1.0f;
}

int fhFreeCameraFilterStick(int stickX, int stickY, int targeting, int menuOpen) {
  load();
  sStickX = 0.0f;
  sStickY = 0.0f;
  if (sActive > 0) {
    sActive--;
  } else {
    sDragX = 0.0f;
    sDragY = 0.0f;
  }
  if (!sEnabled || sActive == 0 || sTouchStick || targeting || menuOpen) {
    return 0;
  }
  sStickX = axis(stickX);
  sStickY = axis(stickY);
  return 1;
}

void fhFreeCameraDrag(float x, float y) {
  if (sActive > 0 && isfinite(x) && isfinite(y)) {
    sDragX += x;
    sDragY += y;
  }
}

void fhFreeCameraTouchStick(int held) {
  sTouchStick = held;
}

int fhFreeCameraUpdate(const float offset[3], float maxDistance, float frames, int recenter, float result[3]) {
  float yaw;
  float pitch;
  float horizontal;
  load();
  if (!sEnabled) {
    return 0;
  }
  if (sActive == 0) {
    sEngaged = 0;
  }
  sActive = CAMERA_GRACE;
  yaw = (sStickX * STICK_YAW * frames + sDragX * DRAG_YAW) * sSensitivity * sSignX;
  pitch = (-sStickY * STICK_PITCH * frames + sDragY * DRAG_PITCH) * sSensitivity * sSignY;
  sDragX = 0.0f;
  sDragY = 0.0f;
  if (recenter) {
    sEngaged = 0;
    return 0;
  }
  if (!sEngaged) {
    if (yaw == 0.0f && pitch == 0.0f) {
      return 0;
    }
    horizontal = hypotf(offset[0], offset[2]);
    sDistance = clampf(hypotf(horizontal, offset[1]), DISTANCE_MIN, fmaxf(maxDistance, DISTANCE_MIN));
    sYaw = atan2f(offset[0], offset[2]);
    sPitch = atan2f(offset[1], horizontal);
    sEngaged = 1;
  }
  sYaw = remainderf(sYaw + yaw, 6.2831853f);
  sPitch = clampf(sPitch + pitch, PITCH_MIN, PITCH_MAX);
  result[0] = sinf(sYaw) * cosf(sPitch) * sDistance;
  result[1] = sinf(sPitch) * sDistance;
  result[2] = cosf(sYaw) * cosf(sPitch) * sDistance;
  return 1;
}
