#include "foxhollow_camera.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>

static float length(const float v[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

int main(void) {
  const float offset[3] = {0.0f, 40.0f, 100.0f};
  float result[3];
  int i;
  setenv("FOXHOLLOW_FREE_CAMERA", "1", 1);
  assert(!fhFreeCameraFilterStick(80, 0, 0, 0));
  assert(!fhFreeCameraUpdate(offset, 150.0f, 1.0f, 0, result));
  assert(fhFreeCameraFilterStick(0, 0, 0, 0));
  assert(!fhFreeCameraUpdate(offset, 150.0f, 1.0f, 0, result));
  assert(!fhFreeCameraFilterStick(80, 0, 1, 0));
  assert(!fhFreeCameraUpdate(offset, 150.0f, 1.0f, 0, result));
  assert(!fhFreeCameraFilterStick(80, 0, 0, 1));
  fhFreeCameraTouchStick(1);
  assert(!fhFreeCameraFilterStick(80, 0, 0, 0));
  fhFreeCameraTouchStick(0);
  assert(!fhFreeCameraUpdate(offset, 150.0f, 1.0f, 0, result));

  assert(fhFreeCameraFilterStick(80, 0, 0, 0));
  assert(fhFreeCameraUpdate(offset, 150.0f, 1.0f, 0, result));
  assert(result[0] < 0.0f && fabsf(length(result) - length(offset)) < 0.01f);
  for (i = 0; i < 2000; ++i) {
    fhFreeCameraFilterStick(80, 80, 0, 0);
    assert(fhFreeCameraUpdate(offset, 150.0f, 1.0f, 0, result));
    assert(isfinite(length(result)) && fabsf(length(result) - length(offset)) < 0.01f);
  }
  assert(result[1] < 0.0f && result[1] > -45.0f);
  fhFreeCameraFilterStick(0, 0, 0, 0);
  fhFreeCameraDrag(0.0f, 5.0f);
  assert(fhFreeCameraUpdate(offset, 150.0f, 1.0f, 0, result));
  assert(result[1] > 90.0f && result[1] < length(offset));
  assert(!fhFreeCameraUpdate(offset, 150.0f, 1.0f, 1, result));
  assert(!fhFreeCameraUpdate(offset, 150.0f, 1.0f, 0, result));
  for (i = 0; i < 5; ++i) fhFreeCameraFilterStick(0, 0, 0, 0);
  assert(!fhFreeCameraFilterStick(80, 0, 0, 0));
  return 0;
}
