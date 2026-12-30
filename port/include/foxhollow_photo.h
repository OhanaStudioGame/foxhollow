#ifndef FOXHOLLOW_PHOTO_H_
#define FOXHOLLOW_PHOTO_H_

#ifdef __cplusplus
extern "C" {
#endif

typedef struct FhPhotoView {
  float eye[3];
  float yaw, pitch, fov;
} FhPhotoView;

typedef struct FhPhotoInput {
  float moveX, moveY, turnX, turnY, rise, zoom;
} FhPhotoInput;

void fhPhotoRequest(void);
int fhPhotoTake(void);
void fhPhotoBegin(const FhPhotoView* view, const float focus[3]);
int fhPhotoActive(void);
void fhPhotoLeave(void);
void fhPhotoHide(int hidden);
int fhPhotoHidden(void);
void fhPhotoDrag(float x, float y);
void fhPhotoMove(const FhPhotoInput* input, float frames, FhPhotoView* view);

#ifdef __cplusplus
}
#endif

#endif
