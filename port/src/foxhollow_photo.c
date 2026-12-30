#include "foxhollow_photo.h"

#include <math.h>

#define REACH 1200.0f
#define MOVE_SPEED 6.0f
#define RISE_SPEED 4.0f
#define TURN_SPEED 0.035f
#define ZOOM_SPEED 0.5f
#define DRAG_YAW 2.4f
#define DRAG_PITCH 1.6f
#define PITCH_LIMIT 1.45f

static int sRequest;
static int sActive;
static int sHidden;
static float sDragX, sDragY;
static float sFocus[3];
static FhPhotoView sView;

static float clampf(float value, float low, float high) {
  return value < low ? low : value > high ? high : value;
}

void fhPhotoRequest(void) { sRequest = 1; }

int fhPhotoTake(void) {
  const int request = sRequest;
  sRequest = 0;
  return request;
}

void fhPhotoBegin(const FhPhotoView* view, const float focus[3]) {
  int i;
  sView = *view;
  sView.pitch = clampf(sView.pitch, -PITCH_LIMIT, PITCH_LIMIT);
  for (i = 0; i < 3; i++) {
    sFocus[i] = focus[i];
  }
  sActive = 1;
  sHidden = 0;
  sDragX = sDragY = 0.0f;
}

int fhPhotoActive(void) { return sActive; }

void fhPhotoLeave(void) { sActive = sHidden = 0; }

void fhPhotoHide(int hidden) { sHidden = sActive && hidden; }

int fhPhotoHidden(void) { return sHidden; }

void fhPhotoDrag(float x, float y) {
  if (sActive && isfinite(x) && isfinite(y)) {
    sDragX += x;
    sDragY += y;
  }
}

void fhPhotoMove(const FhPhotoInput* input, float frames, FhPhotoView* view) {
  const float detail = sView.fov / 60.0f;
  float forward[3], offset[3];
  float distance, sine, cosine;
  int i;
  sView.yaw = remainderf(sView.yaw + (input->turnX * TURN_SPEED * frames + sDragX * DRAG_YAW) * detail, 6.2831853f);
  sView.pitch = clampf(sView.pitch + (-input->turnY * TURN_SPEED * frames + sDragY * DRAG_PITCH) * detail, -PITCH_LIMIT,
                       PITCH_LIMIT);
  sDragX = sDragY = 0.0f;
  sView.fov = clampf(sView.fov - input->zoom * ZOOM_SPEED * frames, 15.0f, 85.0f);
  sine = sinf(sView.yaw);
  cosine = cosf(sView.yaw);
  forward[0] = -sine * cosf(sView.pitch);
  forward[1] = -sinf(sView.pitch);
  forward[2] = cosine * cosf(sView.pitch);
  for (i = 0; i < 3; i++) {
    sView.eye[i] += forward[i] * input->moveY * MOVE_SPEED * frames;
  }
  sView.eye[0] -= cosine * input->moveX * MOVE_SPEED * frames;
  sView.eye[1] += input->rise * RISE_SPEED * frames;
  sView.eye[2] -= sine * input->moveX * MOVE_SPEED * frames;
  for (i = 0; i < 3; i++) {
    offset[i] = sView.eye[i] - sFocus[i];
  }
  distance = sqrtf(offset[0] * offset[0] + offset[1] * offset[1] + offset[2] * offset[2]);
  for (i = 0; distance > REACH && i < 3; i++) {
    sView.eye[i] = sFocus[i] + offset[i] * REACH / distance;
  }
  *view = sView;
}
