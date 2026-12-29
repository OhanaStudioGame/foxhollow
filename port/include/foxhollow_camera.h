#ifndef FOXHOLLOW_CAMERA_H_
#define FOXHOLLOW_CAMERA_H_

#ifdef __cplusplus
extern "C" {
#endif

int fhFreeCameraEnabled(void);
void fhFreeCameraConfigure(int enabled, float sensitivity, int invertX, int invertY);
int fhFreeCameraFilterStick(int stickX, int stickY, int targeting, int menuOpen);
void fhFreeCameraDrag(float x, float y);
void fhFreeCameraTouchStick(int held);
int fhFreeCameraUpdate(const float offset[3], float maxDistance, float frames, int recenter, float result[3]);

#ifdef __cplusplus
}
#endif

#endif
