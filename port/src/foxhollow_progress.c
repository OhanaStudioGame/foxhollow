#include "foxhollow_progress.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ITEM_LIMIT 256
#define CODE_CELL 291
#define CODE_BAFOM 280
#define CODE_CAVE 287
#define BAFOM_DIRECT 0x6FE
#define BAFOM_OFFSET 0x64

typedef struct Known {
  int category;
  const char* english;
  const char* french;
  short bits[4];
} Known;

static const Known sKnown[] = {
    {FH_FIND_STAFF, "Fire Blaster", "Tir de feu", {0x2D}},
    {FH_FIND_STAFF, "Freeze Blast", "Souffle de glace", {0x5CE}},
    {FH_FIND_STAFF, "Staff Booster", "Propulseur", {0x957}},
    {FH_FIND_STAFF, "Open Portal", "Ouverture des portails", {0x5BD}},
    {FH_FIND_STAFF, "Ground Quake", "Secousse", {0x107, 0xC55}},
    {FH_FIND_STAFF, "Super Quake", "Super secousse", {0xC55}},
    {FH_FIND_STAFF, "SharpClaw Disguise", "Déguisement SharpClaw", {0x40}},
    {FH_FIND_TOKEN, "ThornTail shop", "boutique ThornTail", {0xDDC, 0xDE5, 0xF34}},
    {FH_FIND_TOKEN, "Cape Claw", "Cap Claw", {0xDE2, 0xDEB, 0xF3A}},
    {FH_FIND_TOKEN, "Ice Mountain", "Ice Mountain", {0xDDE, 0xDE7, 0xF36}},
    {FH_FIND_TOKEN, "Moon Mountain Pass", "Moon Mountain Pass", {0xDDD, 0xDE6, 0xF35}},
    {FH_FIND_TOKEN, "LightFoot Village", "LightFoot Village", {0xDE0, 0xDE9, 0xF38}},
    {FH_FIND_TOKEN, "Ocean Force Point", "Ocean Force Point", {0xDE3, 0xDEC, 0xF3B}},
    {FH_FIND_TOKEN, "Volcano Force Point", "Volcano Force Point", {0xDDF, 0xDE8, 0xF37}},
    {FH_FIND_TOKEN, "SnowHorn Wastes", "SnowHorn Wastes", {0xDE1, 0xDEA, 0xF39}},
    {FH_FIND_MAP, "ThornTail Hollow", "Vallée ThornTail", {0x5A3}},
    {FH_FIND_MAP, "Moon Pass", "Moon Pass", {0x835}},
    {FH_FIND_MAP, "Krazoa Palace", "Krazoa Palace", {0x7E5}},
    {FH_FIND_MAP, "SnowHorn Wastes", "SnowHorn Wastes", {0x5A0}},
    {FH_FIND_MAP, "DarkIce Mines", "DarkIce Mines", {0x59E}},
    {FH_FIND_MAP, "LightFoot Village", "LightFoot Village", {0x5A2}},
    {FH_FIND_MAP, "Cape Claw", "Cap Claw", {0x82F}},
    {FH_FIND_MAP, "CloudRunner", "CloudRunner", {0x5A1}},
    {FH_FIND_MAP, "Ocean Force Point", "Ocean Force Point", {0x7E9}},
    {FH_FIND_MAP, "Walled City", "Walled City", {0x82E}},
    {FH_FIND_MAP, "Volcano Force Point", "Volcano Force Point", {0x59D}},
    {FH_FIND_MAP, "Dragon Rock", "Dragon Rock", {0x7DD}},
    {FH_FIND_GEAR, "firefly lantern", "lanterne à lucioles", {0x13E}},
    {FH_FIND_GEAR, "BafomDad holder", "sac à BafomDads", {0xEB2}},
    {FH_FIND_GEAR, "viewfinder", "viseur", {0xC64}},
    {FH_FIND_GEAR, "Tricky's ball", "balle de Tricky", {0x25}},
    {FH_FIND_GEAR, "bigger scarab bag", "grand sac à scarabées", {0x13F, 0x91A, 0x91B}},
    {FH_FIND_SPIRIT, "1", "1", {0x277}},
    {FH_FIND_SPIRIT, "2", "2", {0x29A}},
    {FH_FIND_SPIRIT, "3", "3", {0x8A0}},
    {FH_FIND_SPIRIT, "4", "4", {0xC70}},
    {FH_FIND_SPIRIT, "5", "5", {0xC85, 0xCB5}},
    {FH_FIND_SPIRIT, "6", "6", {0x174, 0xCB7}},
    {FH_FIND_STONE, "1", "1", {0x123, 0x22B, 0x4E9}},
    {FH_FIND_STONE, "2", "2", {0x2E8, 0x5F3}},
    {FH_FIND_STONE, "3", "3", {0x83B, 0x63C}},
    {FH_FIND_STONE, "4", "4", {0x83C, 0x5F4}},
};
enum { KNOWN_COUNT = sizeof(sKnown) / sizeof(sKnown[0]) };

static FhFind sItems[ITEM_LIMIT];
static int sItemCount;
static int sKnownDone[KNOWN_COUNT];
static int sReady;
static int sSeek = -1;
static int sRadarOn;
static int sRadarValid;
static FhRadar sRadar;

static int readS16(const unsigned char* p) { return (int16_t)(uint16_t)((p[0] << 8) | p[1]); }

void fhProgressReset(void) {
  sItemCount = 0;
  sReady = 0;
  sSeek = -1;
  sRadarValid = 0;
  memset(sKnownDone, 0, sizeof(sKnownDone));
}

static void add(const FhFind* item) {
  int i;
  if (item->bit <= 0 || sItemCount == ITEM_LIMIT) {
    return;
  }
  for (i = 0; i < sItemCount; i++) {
    if (sItems[i].category == item->category && sItems[i].bit == item->bit) {
      return;
    }
  }
  sItems[sItemCount++] = *item;
}

void fhProgressParse(int map, int group, const unsigned char* data, size_t size, int (*code)(int object)) {
  size_t position = 0;
  while (position + 0x18 <= size) {
    const unsigned char* p = data + position;
    const size_t step = (size_t)p[2] * 4;
    FhFind item;
    memset(&item, 0, sizeof(item));
    item.group = group;
    item.map = map;
    item.offset = (int)position;
    item.object = readS16(p);
    item.gate = -1;
    if (step < 0x18 || position + step > size) {
      return;
    }
    switch (code(item.object)) {
    case CODE_CELL:
      if (step >= 0x22) {
        item.category = FH_FIND_CELL;
        item.bit = readS16(p + 0x1E);
        item.gate = readS16(p + 0x20);
        add(&item);
      }
      break;
    case CODE_BAFOM:
      if (step >= 0x26) {
        item.category = FH_FIND_BAFOM;
        item.bit = readS16(p + 0x24);
        if (item.bit > 0 && item.bit < BAFOM_DIRECT) {
          item.gate = item.bit;
          item.bit += BAFOM_OFFSET;
        }
        add(&item);
      }
      break;
    case CODE_CAVE:
      if (step >= 0x26) {
        item.category = FH_FIND_CAVE;
        item.bit = readS16(p + 0x24);
        add(&item);
      }
      break;
    default:
      break;
    }
    position += step;
  }
}

void fhProgressRefresh(int (*getBit)(int bit)) {
  int i, j;
  for (i = 0; i < sItemCount; i++) {
    sItems[i].done = getBit(sItems[i].bit) != 0;
  }
  for (i = 0; i < KNOWN_COUNT; i++) {
    sKnownDone[i] = 0;
    for (j = 0; j < 4 && sKnown[i].bits[j] != 0; j++) {
      sKnownDone[i] |= getBit(sKnown[i].bits[j]) != 0;
    }
  }
}

void fhProgressSetReady(int ready) { sReady = ready; }

int fhProgressReady(void) { return sReady; }

int fhProgressItems(const FhFind** items) {
  *items = sItems;
  return sItemCount;
}

void fhProgressPlace(int map, int offset, float x, float y, float z, int layer, const unsigned char acts[2]) {
  int i;
  for (i = 0; i < sItemCount; i++) {
    FhFind* item = &sItems[i];
    if (item->map == map && item->offset == offset) {
      item->placed = 1;
      item->x = x;
      item->y = y;
      item->z = z;
      item->layer = layer;
      item->acts[0] = acts[0];
      item->acts[1] = acts[1];
      return;
    }
  }
}

int fhProgressNext(int category, int map, float x, float z, int (*available)(const FhFind* item)) {
  int pass, i;
  for (pass = 0; pass < 2; pass++) {
    int best = -1;
    float nearest = 0.0f;
    for (i = 0; i < sItemCount; i++) {
      const FhFind* item = &sItems[i];
      const float dx = item->x - x;
      const float dz = item->z - z;
      const float distance = dx * dx + dz * dz;
      const int here = item->map == map;
      if (item->category != category || !item->placed || item->done || item->visited || !available(item)) {
        continue;
      }
      if (best < 0 || (here && (sItems[best].map != map || distance < nearest))) {
        best = i;
        nearest = distance;
      }
    }
    if (best >= 0) {
      sItems[best].visited = 1;
      return best;
    }
    for (i = 0; i < sItemCount; i++) {
      if (sItems[i].category == category) {
        sItems[i].visited = 0;
      }
    }
  }
  return -1;
}

void fhProgressSeek(int category) { sSeek = category; }

int fhProgressTakeSeek(void) {
  const int category = sSeek;
  sSeek = -1;
  return category;
}

void fhProgressCount(int category, int group, int* found, int* total) {
  int i;
  *found = 0;
  *total = 0;
  for (i = 0; i < sItemCount; i++) {
    if ((category < 0 || sItems[i].category == category) && (group < 0 || sItems[i].group == group)) {
      *found += sItems[i].done;
      ++*total;
    }
  }
  for (i = 0; group < 0 && i < KNOWN_COUNT; i++) {
    if (category < 0 || sKnown[i].category == category) {
      *found += sKnownDone[i];
      ++*total;
    }
  }
}

void fhProgressMissing(int category, int french, char* out, size_t capacity) {
  size_t used = 0;
  int i;
  out[0] = '\0';
  for (i = 0; i < KNOWN_COUNT; i++) {
    const char* name = french ? sKnown[i].french : sKnown[i].english;
    int length;
    if (sKnown[i].category != category || sKnownDone[i]) {
      continue;
    }
    length = snprintf(out + used, capacity - used, "%s%s", used == 0 ? "" : ", ", name);
    if (length < 0 || (size_t)length >= capacity - used) {
      out[used] = '\0';
      return;
    }
    used += (size_t)length;
  }
}

int fhRadarEnabled(void) { return sRadarOn; }

void fhRadarEnable(int enabled) {
  sRadarOn = enabled != 0;
  if (!sRadarOn) {
    sRadarValid = 0;
  }
}

void fhRadarSet(const FhRadar* target) {
  sRadarValid = target != NULL && sRadarOn;
  if (sRadarValid) {
    sRadar = *target;
  }
}

const FhRadar* fhRadarGet(void) { return sRadarValid ? &sRadar : NULL; }
