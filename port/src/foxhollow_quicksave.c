#include "foxhollow_quicksave.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#define SLOT_COUNT 3
#define REQUEST_SECONDS 1.0f
#define NOTICE_SECONDS 2.5f

static const char sMagic[8] = {'F', 'H', 'Q', 'S', 'A', 'V', 'E', '1'};

static const char sTrailer[4] = {'F', 'H', 'Q', 'I'};

typedef struct Trailer {
  char magic[4];
  int32_t map;
  int64_t time;
} Trailer;

static char sRoot[1024];
static int sSlot = -1;
static FhQuickInfo sInfo[FH_QUICK_PLACES];
static int sSelected;
static int sMap = -1;
static int sRequest;
static float sRequestAge;
static int sNotice;
static float sNoticeAge;

static int pathFor(int place, char* out, size_t capacity, const char* suffix) {
  char number[8] = "";
  if (sRoot[0] == '\0' || sSlot < 0) {
    return 0;
  }
  if (place > 0) {
    snprintf(number, sizeof(number), "-%d", place + 1);
  }
  return snprintf(out, capacity, "%s/quicksave-%d%s.bin%s", sRoot, sSlot, number, suffix) < (int)capacity;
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
  int place;
  memset(sInfo, 0, sizeof(sInfo));
  sSelected = 0;
  for (place = 0; place < FH_QUICK_PLACES; place++) {
    FhQuickInfo* info = &sInfo[place];
    char path[1100];
    char magic[sizeof(sMagic)];
    uint32_t header[2];
    struct stat status;
    Trailer trailer;
    FILE* file;
    info->map = -1;
    if (!pathFor(place, path, sizeof(path), "") || (file = fopen(path, "rb")) == NULL) {
      continue;
    }
    info->exists = 1;
    if (stat(path, &status) == 0) {
      info->time = (long long)status.st_mtime;
    }
    if (fread(magic, sizeof(magic), 1, file) == 1 && fread(header, sizeof(header), 1, file) == 1 &&
        header[0] < 0x100000u && fseek(file, (long)header[0], SEEK_CUR) == 0 &&
        fread(&trailer, sizeof(trailer), 1, file) == 1 && memcmp(trailer.magic, sTrailer, sizeof(sTrailer)) == 0) {
      info->map = trailer.map;
      info->time = trailer.time;
    }
    fclose(file);
    if (!sInfo[sSelected].exists || info->time > sInfo[sSelected].time) {
      sSelected = place;
    }
  }
}

void fhQuickInit(const char* userPath) {
  sRoot[0] = '\0';
  sSlot = -1;
  sRequest = sNotice = sSelected = 0;
  memset(sInfo, 0, sizeof(sInfo));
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

int fhQuickExists(void) { return sInfo[sSelected].exists; }

void fhQuickInfo(int place, FhQuickInfo* info) { *info = sInfo[place]; }

void fhQuickSelect(int place) {
  if (place >= 0 && place < FH_QUICK_PLACES) {
    sSelected = place;
  }
}

int fhQuickSelected(void) { return sSelected; }

void fhQuickSetMap(int map) { sMap = map; }

int fhQuickWrite(const void* data, size_t size) {
  char path[1100];
  char temporary[1100];
  uint32_t header[2];
  Trailer trailer;
  FILE* file;
  int ok;
  if (!pathFor(sSelected, path, sizeof(path), "") || !pathFor(sSelected, temporary, sizeof(temporary), ".tmp")) {
    return 0;
  }
  file = fopen(temporary, "wb");
  if (file == NULL) {
    return 0;
  }
  header[0] = (uint32_t)size;
  header[1] = checksum(data, size);
  memcpy(trailer.magic, sTrailer, sizeof(sTrailer));
  trailer.map = sMap;
  trailer.time = (int64_t)time(NULL);
  ok = fwrite(sMagic, sizeof(sMagic), 1, file) == 1 && fwrite(header, sizeof(header), 1, file) == 1 &&
       fwrite(data, 1, size, file) == size && fwrite(&trailer, sizeof(trailer), 1, file) == 1;
  ok = fclose(file) == 0 && ok;
  if (!ok || rename(temporary, path) != 0) {
    remove(temporary);
    return 0;
  }
  sInfo[sSelected].exists = 1;
  sInfo[sSelected].map = sMap;
  sInfo[sSelected].time = trailer.time;
  return 1;
}

int fhQuickRead(void* data, size_t size) {
  char path[1100];
  char magic[sizeof(sMagic)];
  uint32_t header[2];
  unsigned char* buffer;
  FILE* file;
  int ok;
  if (!pathFor(sSelected, path, sizeof(path), "")) {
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
  sRequest = action == FH_QUICK_SAVE || (action == FH_QUICK_LOAD && fhQuickExists()) ? action : FH_QUICK_NONE;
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
