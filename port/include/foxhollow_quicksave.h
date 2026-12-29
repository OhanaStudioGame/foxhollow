#ifndef FOXHOLLOW_QUICKSAVE_H_
#define FOXHOLLOW_QUICKSAVE_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { FH_QUICK_NONE, FH_QUICK_SAVE, FH_QUICK_LOAD };
enum { FH_NOTICE_NONE, FH_NOTICE_SAVED, FH_NOTICE_LOADED, FH_NOTICE_REFUSED, FH_NOTICE_FAILED };

void fhQuickInit(const char* userPath);
void fhQuickTrack(int slot);
int fhQuickExists(void);
int fhQuickWrite(const void* data, size_t size);
int fhQuickRead(void* data, size_t size);
void fhQuickRequest(int action);
int fhQuickTake(void);
void fhQuickNotice(int notice);
int fhQuickTick(float seconds);

#ifdef __cplusplus
}
#endif

#endif
