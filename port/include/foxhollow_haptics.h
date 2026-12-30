#ifndef FOXHOLLOW_HAPTICS_H_
#define FOXHOLLOW_HAPTICS_H_

#ifdef __cplusplus
extern "C" {
#endif

enum { FH_RUMBLE_OFF, FH_RUMBLE_SOFT, FH_RUMBLE_NORMAL, FH_RUMBLE_STRONG, FH_RUMBLE_COUNT };

void fhHapticsConfigure(int rumble, int buttons);
int fhHapticsRumble(void);
int fhHapticsButtons(void);
void fhHapticsApply(void);
void fhHapticsRefresh(void);
void fhHapticsTap(void);
void fhHapticsStop(void);

#ifdef __cplusplus
}
#endif

#endif
