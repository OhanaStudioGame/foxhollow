#include "foxhollow_quicksave.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SLOT_COUNT 3
#define REQUEST_SECONDS 1.0f
#define NOTICE_SECONDS 2.5f

static const char sMagic[8] = {'F', 'H', 'Q', 'S', 'A', 'V', 'E', '1'};

static char sRoot[1024];
static int sSlot = -1;
static int sExists;
static int sRequest;
static float sRequestAge;
static int sNotice;
static float sNoticeAge;

static int pathFor(char* out, size_t capacity, const char* suffix) {
  if (sRoot[0] == '\0' || sSlot < 0) {
    return 0;
  }
  return snprintf(out, capacity, "%s/quicksave-%d.bin%s", sRoot, sSlot, suffix) < (int)capacity;
}

static uint32_t checksum(const unsigned char* data, size_t size) {
  uint32_t value = 2166136261u;
  size_t i;
  for (i = 0; i < size; i++) {
    value = (value ^ data[i]) * 16777619u;
  }
  return value;
}

static void probe(void) {
  char path[1100];
  FILE* file;
  sExists = 0;
  if (!pathFor(path, sizeof(path), "")) {
    return;
  }
  file = fopen(path, "rb");
  if (file != NULL) {
    sExists = 1;
    fclose(file);
  }
}

void fhQuickInit(const char* userPath) {
  sRoot[0] = '\0';
  sSlot = -1;
  sExists = sRequest = sNotice = 0;
  if (userPath != NULL && strlen(userPath) < sizeof(sRoot)) {
    strcpy(sRoot, userPath);
  }
}

void fhQuickTrack(int slot) {
  slot = slot >= 0 && slot < SLOT_COUNT ? slot : -1;
  if (slot != sSlot) {
    sSlot = slot;
    probe();
  }
}

int fhQuickExists(void) { return sExists; }

int fhQuickWrite(const void* data, size_t size) {
  char path[1100];
  char temporary[1100];
  uint32_t header[2];
  FILE* file;
  int ok;
  if (!pathFor(path, sizeof(path), "") || !pathFor(temporary, sizeof(temporary), ".tmp")) {
    return 0;
  }
  file = fopen(temporary, "wb");
  if (file == NULL) {
    return 0;
  }
  header[0] = (uint32_t)size;
  header[1] = checksum(data, size);
  ok = fwrite(sMagic, sizeof(sMagic), 1, file) == 1 && fwrite(header, sizeof(header), 1, file) == 1 &&
       fwrite(data, 1, size, file) == size;
  ok = fclose(file) == 0 && ok;
  if (!ok || rename(temporary, path) != 0) {
    remove(temporary);
    return 0;
  }
  sExists = 1;
  return 1;
}

int fhQuickRead(void* data, size_t size) {
  char path[1100];
  char magic[sizeof(sMagic)];
  uint32_t header[2];
  unsigned char* buffer;
  FILE* file;
  int ok;
  if (!pathFor(path, sizeof(path), "")) {
    return 0;
  }
  file = fopen(path, "rb");
  if (file == NULL) {
    return 0;
  }
  buffer = malloc(size);
  ok = buffer != NULL && fread(magic, sizeof(magic), 1, file) == 1 && memcmp(magic, sMagic, sizeof(magic)) == 0 &&
       fread(header, sizeof(header), 1, file) == 1 && header[0] == size && fread(buffer, 1, size, file) == size &&
       checksum(buffer, size) == header[1];
  fclose(file);
  if (ok) {
    memcpy(data, buffer, size);
  }
  free(buffer);
  return ok;
}

void fhQuickRequest(int action) {
  sRequest = action == FH_QUICK_SAVE || (action == FH_QUICK_LOAD && sExists) ? action : FH_QUICK_NONE;
  sRequestAge = 0.0f;
}

int fhQuickTake(void) {
  const int action = sRequest;
  sRequest = FH_QUICK_NONE;
  return action;
}

void fhQuickNotice(int notice) {
  sNotice = notice;
  sNoticeAge = 0.0f;
}

int fhQuickTick(float seconds) {
  if (sRequest != FH_QUICK_NONE) {
    sRequestAge += seconds;
    if (sRequestAge > REQUEST_SECONDS) {
      sRequest = FH_QUICK_NONE;
      fhQuickNotice(FH_NOTICE_REFUSED);
    }
  }
  if (sNotice != FH_NOTICE_NONE) {
    sNoticeAge += seconds;
    if (sNoticeAge > NOTICE_SECONDS) {
      sNotice = FH_NOTICE_NONE;
    }
  }
  return sNotice;
}
