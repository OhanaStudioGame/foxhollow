#include "foxhollow_photo.h"
#include <assert.h>
#include <math.h>

int main(void) {
  const float focus[3] = {0.0f, 0.0f, 0.0f};
  const FhPhotoView start = {{0.0f, 50.0f, -100.0f}, 0.0f, 0.0f, 60.0f};
  FhPhotoInput input = {0};
  FhPhotoView view;
  int i;
  assert(!fhPhotoActive() && !fhPhotoTake());
  fhPhotoHide(1);
  assert(!fhPhotoHidden());
  fhPhotoRequest();
  assert(fhPhotoTake() && !fhPhotoTake());
  fhPhotoBegin(&start, focus);
  assert(fhPhotoActive());
  fhPhotoMove(&input, 1.0f, &view);
  assert(view.eye[2] == -100.0f && view.yaw == 0.0f);
  input.moveY = 1.0f;
  fhPhotoMove(&input, 1.0f, &view);
  assert(view.eye[2] > -100.0f && fabsf(view.eye[0]) < 1e-4f && fabsf(view.eye[1] - 50.0f) < 1e-4f);
  input.moveY = 0.0f;
  input.moveX = 1.0f;
  fhPhotoMove(&input, 1.0f, &view);
  assert(view.eye[0] < 0.0f);
  input.moveX = 0.0f;
  fhPhotoDrag(0.1f, 0.1f);
  fhPhotoMove(&input, 1.0f, &view);
  assert(view.yaw > 0.0f && view.pitch > 0.0f);
  input.moveY = 1.0f;
  input.zoom = 1.0f;
  for (i = 0; i < 1000; i++) {
    fhPhotoMove(&input, 1.0f, &view);
  }
  assert(view.fov == 15.0f);
  assert(sqrtf(view.eye[0] * view.eye[0] + view.eye[1] * view.eye[1] + view.eye[2] * view.eye[2]) < 1201.0f);
  fhPhotoHide(1);
  assert(fhPhotoHidden());
  fhPhotoLeave();
  assert(!fhPhotoActive() && !fhPhotoHidden());
  return 0;
}
