#include "foxhollow_compat.h"
#include "foxhollow_progress.h"
#include "foxhollow_zones.h"
#include "main/fileio.h"
#include "main/gamebits.h"
#include "main/map_romlist_page.h"
#include "main/mapEventTypes.h"
#include "main/mldf_fileid.h"
#include "main/shader.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>

#define RADAR_RANGE 1000.0f
#define DATA_LIMIT (1u << 20)
#define OBJECT_LIMIT 4096

extern char* sMapFileNameTable[117];
extern s16* gObjSeqToObjIdTable;
extern int gObjSeqToObjIdMax;
extern int* gObjFileOffsetTable;
extern int gObjFileCount;
extern MapEventInterface** gMapEventInterface;
int fileLoadToBufferOffset(int id, void* buffer, int offset, int size);

static const unsigned char sMaps[] = {7,  8,  18, 11, 10, 23, 24, 25, 19, 27, 14, 29, 12, 15, 16, 50, 13,
                                      4,  2,  52, 9,  56, 57, 64, 66, 67, 68, 69, 70, 71, 72, 73, 74};
static s16 sCodes[OBJECT_LIMIT];
static int sNext = -1;
static float sSinceRefresh;

static int groupFor(int map) {
  const int zone = fhZonesFind(map);
  if (zone >= 0) {
    return zone;
  }
  return map == 15 || map == 16 ? fhZonesFind(12) : FH_FIND_OTHER;
}

static int readBit(int bit) { return (int)mainGetBit(bit); }

static int objectCode(int object) {
  u8 raw[0x60] __attribute__((aligned(32)));
  int id;
  if (object < 0 || object >= OBJECT_LIMIT || object > gObjSeqToObjIdMax) {
    return -1;
  }
  if (sCodes[object] == 0) {
    id = gObjSeqToObjIdTable[object];
    sCodes[object] = -1;
    if (id >= 0 && id < gObjFileCount && gObjFileOffsetTable[id + 1] - gObjFileOffsetTable[id] >= (int)sizeof(raw)) {
      fileLoadToBufferOffset(MLDF_FILEID_OBJECTS_BIN, raw, gObjFileOffsetTable[id], sizeof(raw));
      sCodes[object] = fhReadBES16(raw + 0x50);
    }
  }
  return sCodes[object];
}

static void scan(int map) {
  char path[96];
  DVDFileInfo file;
  u8* packed;
  u8* data;
  u32 length;
  z_stream stream;
  snprintf(path, sizeof(path), "%s.romlist.zlb", sMapFileNameTable[map]);
  if (!DVDOpen(path, &file)) {
    return;
  }
  length = file.length;
  packed = length > 0x10 && length < DATA_LIMIT ? aligned_alloc(32, (length + 63) & ~31u) : NULL;
  data = malloc(DATA_LIMIT);
  if (packed != NULL && data != NULL && DVDRead(&file, packed, (s32)length, 0) >= 0) {
    memset(&stream, 0, sizeof(stream));
    stream.next_in = packed + 0x10;
    stream.avail_in = length - 0x10;
    stream.next_out = data;
    stream.avail_out = DATA_LIMIT;
    if (inflateInit(&stream) == Z_OK) {
      const int status = inflate(&stream, Z_FINISH);
      if (status == Z_STREAM_END) {
        fhProgressParse(map, groupFor(map), data, stream.total_out, objectCode);
      } else {
        fprintf(stderr, "[foxhollow] progress: %s could not be read (%d)\n", path, status);
      }
      inflateEnd(&stream);
    }
  }
  DVDClose(&file);
  free(packed);
  free(data);
}

static int visible(const u8* placement, int act) {
  if (act == -1) {
    return 0;
  }
  if (act == 0) {
    return 1;
  }
  return act < 9 ? ((placement[3] >> (act - 1)) & 1) == 0 : ((placement[5] >> (16 - act)) & 1) == 0;
}

static void locate(int map, const float position[3], const float camera[3]) {
  const FhFind* items;
  const int count = fhProgressItems(&items);
  const MapRomListPage* page;
  FhRadar best;
  int found = 0;
  int act;
  int i;
  if (!fhRadarEnabled() || map < 0 || map >= ROM_LIST_PAGE_COUNT || (page = gLoadedRomListPages[map]) == NULL ||
      page->objects == NULL) {
    fhRadarSet(NULL);
    return;
  }
  act = (*gMapEventInterface)->getMapAct(map);
  for (i = 0; i < count; i++) {
    const FhFind* item = &items[i];
    const ObjPlacement* placement;
    float x, z, distance, forwardX, forwardZ;
    if (item->map != map || item->done || (item->gate > 0 && !readBit(item->gate))) {
      continue;
    }
    placement = (const ObjPlacement*)((const u8*)page->objects + item->offset);
    if (placement->objectId != item->object || !visible((const u8*)placement, act)) {
      continue;
    }
    x = placement->posX - position[0];
    z = placement->posZ - position[2];
    distance = sqrtf(x * x + z * z);
    if (distance > RADAR_RANGE || (found && distance >= best.distance)) {
      continue;
    }
    forwardX = position[0] - camera[0];
    forwardZ = position[2] - camera[2];
    best.category = item->category;
    best.distance = distance;
    best.height = placement->posY - position[1];
    best.angle = atan2f(z * forwardX - x * forwardZ, x * forwardX + z * forwardZ);
    found = 1;
  }
  fhRadarSet(found ? &best : NULL);
}

void fhProgressUpdate(int map, const float position[3], const float camera[3], float frames) {
  if (sNext < 0) {
    fhProgressReset();
    sNext = 0;
  }
  if (sNext < (int)sizeof(sMaps)) {
    scan(sMaps[sNext++]);
    if (sNext == (int)sizeof(sMaps)) {
      fhProgressSetReady(1);
      sSinceRefresh = 1000.0f;
    }
    return;
  }
  sSinceRefresh += frames;
  if (sSinceRefresh >= 30.0f) {
    sSinceRefresh = 0.0f;
    fhProgressRefresh(readBit);
  }
  locate(map, position, camera);
}
