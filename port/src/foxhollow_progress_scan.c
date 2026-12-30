#include "foxhollow_compat.h"
#include "foxhollow_progress.h"
#include "foxhollow_groups.h"
#include "foxhollow_zones.h"
#include "main/fileio.h"
#include "main/gamebits.h"
#include "main/map_romlist_page.h"
#include "main/mapEventTypes.h"
#include "main/mldf_fileid.h"
#include "main/shader.h"
#include "main/dll/savegame_env.h"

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
extern uintptr_t gShaderMapRomBuffers[];
extern f32 gMapBlockWorldSize;
int getDataFileSize(int id);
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

typedef struct Bounds {
  s16 minX, maxX, minZ, maxZ;
  s8 originX, originZ;
} Bounds;

enum { ARRIVE_LANDING = 1, ARRIVE_PASSAGE, ARRIVE_SAVE, ARRIVE_WARP, ARRIVE_CAVE, ARRIVE_MARK, ARRIVE_ITEM, WARP_LIMIT = 128 };

static u8 sWarps[WARP_LIMIT * 16] __attribute__((aligned(32)));
static int sWarpCount = -1;
enum { CAVE_LIMIT = 32 };
static f32 sCaves[CAVE_LIMIT][2];
static int sCaveCount;

static int mapAt(f32 x, f32 z, int layer) {
  const Bounds* bounds = (const Bounds*)gShaderMapRomBuffers[1];
  const s8* layers = (const s8*)gShaderMapRomBuffers[3];
  const u8* cells = (const u8*)gShaderMapRomBuffers[4];
  const int cellX = (int)floorf(x / gMapBlockWorldSize);
  const int cellZ = (int)floorf(z / gMapBlockWorldSize);
  int map;
  for (map = 0; map < 128; map++) {
    const Bounds* b = &bounds[map];
    if (layers[map] == layer && cellX >= b->minX && cellX <= b->maxX && cellZ >= b->minZ && cellZ <= b->maxZ) {
      const int index = (cellX - b->minX) + (cellZ - b->minZ) * (b->maxX - b->minX + 1);
      if ((cells[map * 64 + (index >> 3)] >> (index & 7)) & 1) {
        return map;
      }
    }
  }
  return -1;
}

static void basicEnvironment(FhZonePoint* point) {
  SaveGameEnvState environment;
  memset(&environment, 0, sizeof(environment));
  environment.skyEnvfxActIds[0] = environment.skyEnvfxActIds[1] = -1;
  environment.cloudActionEnvfxActId = environment.sky2EnvfxActId = -1;
  environment.cloudEnvfxActIds[0] = environment.cloudEnvfxActIds[1] = environment.cloudEnvfxActIds[2] = -1;
  environment.cloudStationary[0] = environment.cloudStationary[1] = environment.cloudStationary[2] = -1;
  environment.envFlags = 9;
  memcpy(point->env, &environment, sizeof(point->env));
}

static void arrive(int map, int kind, f32 x, f32 y, f32 z, int layer, int angle) {
  FhZonePoint point;
  const int rank = fhZonesRank(map);
  if (rank < 0 || !isfinite(x) || !isfinite(z) || fabsf(x) > 1e6f || fabsf(z) > 1e6f || mapAt(x, z, layer) != map) {
    return;
  }
  point.x = x;
  point.y = y;
  point.z = z;
  point.layer = layer;
  point.angle = angle;
  basicEnvironment(&point);
  fhZonesSetArrival(fhZonesFind(map), rank * 10 + kind, &point);
}

static void arriveByWarp(int warp, int kind, int onlyZone) {
  const u8* p = sWarps + warp * 16;
  f32 x, z;
  int layer, map;
  if (warp <= 0 || warp >= sWarpCount) {
    return;
  }
  x = fhReadBEF32(p);
  z = fhReadBEF32(p + 8);
  layer = fhReadBES16(p + 12);
  if (!isfinite(x) || !isfinite(z) || fabsf(x) > 1e6f || fabsf(z) > 1e6f) {
    return;
  }
  map = mapAt(x, z, layer);
  if (map >= 0 && (onlyZone < 0 || fhZonesFind(map) == onlyZone)) {
    arrive(map, kind, x, fhReadBEF32(p + 4), z, layer, (s8)fhReadBES16(p + 14));
  }
}

static void loadWarps(void) {
  int size = getDataFileSize(MLDF_FILEID_WARPTAB_BIN);
  int warp;
  size = size > (int)sizeof(sWarps) ? (int)sizeof(sWarps) : size & ~15;
  sWarpCount = 0;
  if (size <= 0) {
    return;
  }
  fileLoadToBufferOffset(MLDF_FILEID_WARPTAB_BIN, sWarps, 0, size);
  sWarpCount = size / 16;
  arriveByWarp(0x77, ARRIVE_LANDING, fhZonesFind(19));
  arriveByWarp(0x78, ARRIVE_LANDING, fhZonesFind(13));
  arriveByWarp(0x63, ARRIVE_LANDING, fhZonesFind(12));
  arriveByWarp(0x79, ARRIVE_LANDING, fhZonesFind(2));
  arriveByWarp(0x6C, ARRIVE_LANDING, fhZonesFind(7));
  for (warp = 1; warp < sWarpCount; warp++) {
    arriveByWarp(warp, ARRIVE_WARP, -1);
  }
}

static void findGroups(int map, const u8* data, size_t size) {
  size_t position = 0;
  while (position + 0x18 <= size) {
    const u8* p = data + position;
    const size_t step = (size_t)p[2] * 4;
    if (step < 0x18 || position + step > size) {
      return;
    }
    if (objectCode(fhReadBES16(p)) == 294) {
      fhGroupsTrigger(map, p, step);
    }
    position += step;
  }
}

int fhProgressNearCave(float x, float z) {
  int i;
  for (i = 0; i < sCaveCount; i++) {
    if (hypotf(sCaves[i][0] - x, sCaves[i][1] - z) < 200.0f) {
      return 1;
    }
  }
  return 0;
}

void fhProgressWakeZone(int warp, float x, float z, int layer) {
  unsigned int groups;
  int map, group;
  if (warp > 0 && warp < sWarpCount) {
    x = fhReadBEF32(sWarps + warp * 16);
    z = fhReadBEF32(sWarps + warp * 16 + 8);
    layer = fhReadBES16(sWarps + warp * 16 + 12);
  }
  map = mapAt(x, z, layer);
  groups = fhGroupsFor(map);
  fprintf(stderr, "[foxhollow] teleport: map=%d groups=%08x active=%08x act=%d\n", map, groups,
          map >= 0 ? (unsigned int)(*gMapEventInterface)->getObjGroups(map) : 0u,
          map >= 0 ? (int)(*gMapEventInterface)->getMapAct(map) : -1);
  for (group = 0; group < 32; group++) {
    if ((groups >> group) & 1) {
      (*gMapEventInterface)->setObjGroupStatus(map, group, 1);
    }
  }
}

static void findArrivals(int map, const u8* data, size_t size) {
  const Bounds* bounds = (const Bounds*)gShaderMapRomBuffers[1] + map;
  const f32 originX = gMapBlockWorldSize * (f32)(bounds->minX + bounds->originX);
  const f32 originZ = gMapBlockWorldSize * (f32)(bounds->minZ + bounds->originZ);
  const int layer = ((const s8*)gShaderMapRomBuffers[3])[map];
  const int zone = fhZonesFind(map);
  size_t position = 0;
  if (layer == -128) {
    return;
  }
  while (position + 0x18 <= size) {
    const u8* p = data + position;
    const size_t step = (size_t)p[2] * 4;
    const f32 x = fhReadBEF32(p + 8) + originX;
    const f32 y = fhReadBEF32(p + 12);
    const f32 z = fhReadBEF32(p + 16) + originZ;
    size_t command;
    if (step < 0x18 || position + step > size) {
      return;
    }
    if (mapAt(x, z, layer) == map) {
      const unsigned char acts[2] = {p[3], p[5]};
      fhProgressPlace(map, (int)position, x, y, z, layer, acts);
    }
    if (zone < 0) {
      position += step;
      continue;
    }
    switch (objectCode(fhReadBES16(p))) {
    case 240:
      if (step >= 0x1C) {
        arriveByWarp((s8)p[0x19], ARRIVE_PASSAGE, zone);
      }
      break;
    case 287:
      if (step >= 0x22) {
        arriveByWarp((s8)p[0x21], ARRIVE_CAVE, zone);
        if (sCaveCount < CAVE_LIMIT) {
          sCaves[sCaveCount][0] = x;
          sCaves[sCaveCount++][1] = z;
        }
      }
      break;
    case 294:
      for (command = 0x18; command < 0x38 && command + 4 <= step; command += 4) {
        const u8* c = p + command;
        if (c[1] == 0x1F && (c[3] & 1) == 0) {
          arrive(map, ARRIVE_SAVE, x, y, z, layer, step > 0x3D ? (s8)p[0x3D] : 0);
        } else if (c[1] == 0x23 && (c[2] == 0 || c[2] == 3)) {
          arrive(map, ARRIVE_MARK, x, y, z, layer, step > 0x3D ? (s8)p[0x3D] : 0);
        }
      }
      break;
    case 230:
      arrive(map, ARRIVE_MARK, x, y, z, layer, 0);
      break;
    case 280:
    case 291:
      arrive(map, ARRIVE_ITEM, x, y + 5.0f, z, layer, 0);
      break;
    default:
      break;
    }
    position += step;
  }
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
        findArrivals(map, data, stream.total_out);
        findGroups(map, data, stream.total_out);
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

static int visible(u8 first, u8 second, int act) {
  if (act == -1) {
    return 0;
  }
  if (act == 0) {
    return 1;
  }
  return act < 9 ? ((first >> (act - 1)) & 1) == 0 : ((second >> (16 - act)) & 1) == 0;
}

static int reachable(const FhFind* item) {
  return (item->gate <= 0 || readBit(item->gate)) &&
         visible(item->acts[0], item->acts[1], (*gMapEventInterface)->getMapAct(item->map));
}

int fhProgressTarget(int category, int map, float x, float z, FhZonePoint* point) {
  const FhFind* items;
  int index;
  if (!fhProgressReady()) {
    return 0;
  }
  fhProgressRefresh(readBit);
  fhProgressItems(&items);
  index = fhProgressNext(category, map, x, z, reachable);
  if (index < 0) {
    return 0;
  }
  point->x = items[index].x;
  point->y = items[index].y;
  point->z = items[index].z;
  point->layer = items[index].layer;
  point->angle = 0;
  basicEnvironment(point);
  return 1;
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
    if (placement->objectId != item->object || !visible(((const u8*)placement)[3], ((const u8*)placement)[5], act)) {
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
    fhGroupsReset();
    sCaveCount = 0;
    loadWarps();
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
