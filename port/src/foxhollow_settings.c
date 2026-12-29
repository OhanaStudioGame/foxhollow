#include "foxhollow_settings.h"
#include "foxhollow_camera.h"
#include "foxhollow_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int setWidescreen(u8 value);
void fhAudioApplyGain(void);
void fhMusyxApplyGain(void);

typedef struct Setting {
  const char* name;
  int maximum;
} Setting;

static const Setting sSettings[FH_SET_COUNT] = {
    {"freeCamera", 1}, {"cameraSpeed", 4}, {"cameraInvertX", 1}, {"cameraInvertY", 1},
    {"fps", 1},        {"volume", 100},    {"aspect", 2},
};
static const char* const sSpeedNames[] = {"0.5", "0.75", "1", "1.5", "2"};
static const char* const sAspectNames[] = {"narrow", "wide", "full"};
static const float sSpeeds[] = {0.5f, 0.75f, 1.0f, 1.5f, 2.0f};

static int sValues[FH_SET_COUNT];
static int sSaved[FH_SET_COUNT];
static char sPath[1024];

static int flag(const char* name) {
  const char* value = getenv(name);
  return value != NULL && strcmp(value, "1") == 0;
}

static int choice(const char* name, const char* const* names, int count, int fallback) {
  const char* value = getenv(name);
  int i;
  for (i = 0; value != NULL && i < count; i++) {
    if (strcmp(value, names[i]) == 0) {
      return i;
    }
  }
  return fallback;
}

static int valid(int key, int value) {
  return key >= 0 && key < FH_SET_COUNT && value >= 0 && value <= sSettings[key].maximum;
}

static void apply(int key) {
  switch (key) {
  case FH_SET_FREE_CAMERA:
  case FH_SET_CAMERA_SPEED:
  case FH_SET_INVERT_X:
  case FH_SET_INVERT_Y:
    fhFreeCameraConfigure(sValues[FH_SET_FREE_CAMERA], sSpeeds[sValues[FH_SET_CAMERA_SPEED]],
                          sValues[FH_SET_INVERT_X], sValues[FH_SET_INVERT_Y]);
    break;
  case FH_SET_VOLUME:
    fhConfigSetAudioGain((f32)sValues[FH_SET_VOLUME] / 100.0f);
    fhAudioApplyGain();
    fhMusyxApplyGain();
    break;
  case FH_SET_ASPECT:
    fhConfigSetScreenStyle((FhScreenStyle)(FH_SCREEN_STYLE_NARROW + sValues[FH_SET_ASPECT]));
    setWidescreen((u8)fhConfigScreenStyleIsWide());
    break;
  default:
    break;
  }
}

static void readFile(void) {
  char line[64];
  FILE* file = fopen(sPath, "r");
  if (file == NULL) {
    return;
  }
  while (fgets(line, sizeof(line), file) != NULL) {
    char name[24];
    int value;
    int key;
    if (sscanf(line, "%23[A-Za-z]=%d", name, &value) != 2) {
      continue;
    }
    for (key = 0; key < FH_SET_COUNT; key++) {
      if (strcmp(name, sSettings[key].name) == 0 && valid(key, value)) {
        fhSettingsSet(key, value);
      }
    }
  }
  fclose(file);
}

void fhSettingsInit(const char* userPath) {
  sValues[FH_SET_FREE_CAMERA] = flag("FOXHOLLOW_FREE_CAMERA");
  sValues[FH_SET_CAMERA_SPEED] = choice("FOXHOLLOW_CAMERA_SENSITIVITY", sSpeedNames, 5, 2);
  sValues[FH_SET_INVERT_X] = flag("FOXHOLLOW_CAMERA_INVERT_X");
  sValues[FH_SET_INVERT_Y] = flag("FOXHOLLOW_CAMERA_INVERT_Y");
  sValues[FH_SET_FPS] = flag("FOXHOLLOW_SHOW_FPS");
  sValues[FH_SET_VOLUME] = (int)(fhConfigAudioGain() * 100.0f + 0.5f);
  sValues[FH_SET_ASPECT] = choice("FOXHOLLOW_SCREEN_STYLE", sAspectNames, 3, 0);
  sPath[0] = '\0';
  if (userPath != NULL && snprintf(sPath, sizeof(sPath), "%s/game-settings.txt", userPath) < (int)sizeof(sPath)) {
    readFile();
  } else {
    sPath[0] = '\0';
  }
  memcpy(sSaved, sValues, sizeof(sSaved));
}

int fhSettingsGet(int key) { return key >= 0 && key < FH_SET_COUNT ? sValues[key] : 0; }

int fhSettingsMaximum(int key) { return key >= 0 && key < FH_SET_COUNT ? sSettings[key].maximum : 0; }

void fhSettingsSet(int key, int value) {
  if (valid(key, value) && sValues[key] != value) {
    sValues[key] = value;
    apply(key);
  }
}

int fhSettingsSave(void) {
  char temporary[sizeof(sPath) + 4];
  FILE* file;
  int key;
  int ok;
  if (memcmp(sSaved, sValues, sizeof(sSaved)) == 0) {
    return 1;
  }
  if (sPath[0] == '\0') {
    return 0;
  }
  snprintf(temporary, sizeof(temporary), "%s.tmp", sPath);
  file = fopen(temporary, "w");
  if (file == NULL) {
    return 0;
  }
  for (key = 0; key < FH_SET_COUNT; key++) {
    fprintf(file, "%s=%d\n", sSettings[key].name, sValues[key]);
  }
  ok = !ferror(file);
  ok = fclose(file) == 0 && ok;
  if (!ok || rename(temporary, sPath) != 0) {
    remove(temporary);
    return 0;
  }
  memcpy(sSaved, sValues, sizeof(sSaved));
  return 1;
}
