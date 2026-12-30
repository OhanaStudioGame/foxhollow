#ifndef FOXHOLLOW_GAMEPAD_H_
#define FOXHOLLOW_GAMEPAD_H_

#ifdef __cplusplus
extern "C" {
#endif

enum {
  FH_PAD_A, FH_PAD_B, FH_PAD_X, FH_PAD_Y, FH_PAD_Z, FH_PAD_START, FH_PAD_L, FH_PAD_R,
  FH_PAD_JUMP, FH_PAD_SPEED, FH_PAD_SAVE, FH_PAD_MENU, FH_PAD_COUNT
};
enum { FH_PAD_DEFAULT = -2, FH_PAD_NONE = -1, FH_PAD_TRIGGER = 1000 };

void fhPadUpdate(void);
int fhPadConnected(void);
const char* fhPadName(void);
const char* fhPadLabel(int action);
int fhPadStored(int action);
void fhPadStore(int action, int code);
void fhPadApply(void);
void fhPadReset(void);
void fhPadListen(int action);
int fhPadListening(void);
int fhPadTakePressed(void);
int fhPadUsed(void);

#ifdef __cplusplus
}
#endif

#endif
