#ifndef FOXHOLLOW_SETTINGS_H_
#define FOXHOLLOW_SETTINGS_H_

#ifdef __cplusplus
extern "C" {
#endif

enum {
  FH_SET_FREE_CAMERA,
  FH_SET_CAMERA_SPEED,
  FH_SET_INVERT_X,
  FH_SET_INVERT_Y,
  FH_SET_FPS,
  FH_SET_VOLUME,
  FH_SET_ASPECT,
  FH_SET_COUNT
};

void fhSettingsInit(const char* userPath);
int fhSettingsGet(int key);
void fhSettingsSet(int key, int value);
int fhSettingsMaximum(int key);
int fhSettingsSave(void);

#ifdef __cplusplus
}
#endif

#endif
