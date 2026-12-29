#ifndef FOXHOLLOW_CONFIG_H_
#define FOXHOLLOW_CONFIG_H_

#include <aurora/aurora.h>
#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  FH_SCREEN_STYLE_AUTO = 0,
  FH_SCREEN_STYLE_NARROW,
  FH_SCREEN_STYLE_WIDE,
  FH_SCREEN_STYLE_FULL
} FhScreenStyle;

FhScreenStyle fhConfigScreenStyle(void);
int fhConfigScreenStyleIsForced(void);
int fhConfigScreenStyleIsWide(void);
f32 fhConfigDisplayAspect(void);
f32 fhConfigWideAspect(void);
int fhConfigFullscreen(void);
int fhConfigVsync(void);
int fhConfigFrameLimit(void);
f32 fhConfigRenderScale(void);
f32 fhConfigAudioGain(void);
AuroraBackend fhConfigBackend(void);
int fhConfigRevision(void);
int fhConfigLanguage(void);
const char* fhConfigMemoryCardPath(void);
const char* fhConfigAutosavePath(void);
const char* fhConfigUserPath(void);
const char* fhConfigCachePath(void);
void fhConfigSetAudioGain(f32 gain);
void fhConfigSetScreenStyle(FhScreenStyle style);

#ifdef __cplusplus
}
#endif

#endif /* FOXHOLLOW_CONFIG_H_ */
