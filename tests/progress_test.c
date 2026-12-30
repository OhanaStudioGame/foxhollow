#include "foxhollow_progress.h"
#include <assert.h>
#include <string.h>

static unsigned char sData[0x400];
static size_t sSize;
static int sSet[3] = {-1, -1, -1};

static void put(int offset, int value) {
  sData[sSize + offset] = (unsigned char)(value >> 8);
  sData[sSize + offset + 1] = (unsigned char)value;
}
static void object(int id, int field, int bit, int gateField, int gate) {
  put(0, id);
  sData[sSize + 2] = 0x28 / 4;
  put(field, bit);
  if (gateField) put(gateField, gate);
  sSize += 0x28;
}
static int code(int id) { return id == 1 ? 291 : id == 2 ? 280 : id == 3 ? 287 : -1; }
static int getBit(int bit) { return bit == sSet[0] || bit == sSet[1] || bit == sSet[2]; }

static int blocked = -1;
static int available(const FhFind* item) { return item->bit != blocked; }

int main(void) {
  const FhFind* items;
  int found, total;
  char text[64];
  FhRadar radar = {FH_FIND_CELL, 10.0f, 0.0f, 0.0f};
  fhProgressReset();
  object(1, 0x1E, 0x416, 0x20, -1);
  object(9, 0x1E, 0x500, 0, 0);
  object(1, 0x1E, 0x416, 0x20, -1);
  object(1, 0x1E, -1, 0x20, -1);
  object(2, 0x24, 0x700, 0, 0);
  object(2, 0x24, 0x100, 0, 0);
  object(3, 0x24, 0x1AE, 0, 0);
  sData[sSize + 2] = 1;
  fhProgressParse(7, 0, sData, sizeof(sData), code);
  assert(fhProgressItems(&items) == 4);
  assert(items[0].bit == 0x416 && items[0].offset == 0 && items[0].gate == -1);
  assert(items[1].bit == 0x700 && items[1].gate == -1 && items[2].bit == 0x164 && items[2].gate == 0x100);
  assert(items[3].category == FH_FIND_CAVE && items[3].offset == 0x28 * 6);
  fhProgressParse(8, 1, sData, 0x30, code);
  assert(fhProgressItems(&items) == 4);
  sSet[0] = 0x416;
  sSet[1] = 0xC55;
  sSet[2] = 0xF34;
  fhProgressRefresh(getBit);
  fhProgressCount(FH_FIND_CELL, 0, &found, &total);
  assert(found == 1 && total == 1);
  fhProgressCount(FH_FIND_BAFOM, -1, &found, &total);
  assert(found == 0 && total == 2);
  fhProgressCount(FH_FIND_STAFF, -1, &found, &total);
  assert(found == 2 && total == 7);
  fhProgressCount(FH_FIND_TOKEN, -1, &found, &total);
  assert(found == 1 && total == 8);
  fhProgressCount(FH_FIND_TOKEN, 0, &found, &total);
  assert(total == 0);
  fhProgressMissing(FH_FIND_STONE, 0, text, sizeof(text));
  assert(strcmp(text, "1, 2, 3, 4") == 0);
  fhProgressMissing(FH_FIND_STAFF, 1, text, 20);
  assert(strcmp(text, "Tir de feu") == 0);
  fhRadarSet(&radar);
  assert(fhRadarGet() == NULL);
  fhRadarEnable(1);
  fhRadarSet(&radar);
  assert(fhRadarGet() != NULL && fhRadarGet()->distance == 10.0f);
  fhRadarEnable(0);
  assert(fhRadarGet() == NULL);
  {
    const unsigned char acts[2] = {1, 2};
    fhProgressReset();
    memset(sData, 0, sizeof(sData));
    sSize = 0;
    object(1, 0x1E, 0x201, 0x20, -1);
    object(1, 0x1E, 0x202, 0x20, -1);
    object(1, 0x1E, 0x203, 0x20, -1);
    fhProgressParse(7, 0, sData, sSize, code);
    sSize = 0;
    object(1, 0x1E, 0x204, 0x20, -1);
    fhProgressParse(8, 1, sData, sSize, code);
    assert(fhProgressNext(FH_FIND_CELL, 7, 0.0f, 0.0f, available) == -1);
    fhProgressPlace(7, 0, 500.0f, 0.0f, 0.0f, 0, acts);
    fhProgressPlace(7, 0x28, 100.0f, 0.0f, 0.0f, 0, acts);
    fhProgressPlace(7, 0x50, 10.0f, 0.0f, 0.0f, 0, acts);
    fhProgressPlace(8, 0, 1.0f, 0.0f, 0.0f, 0, acts);
    blocked = 0x203;
    assert(fhProgressNext(FH_FIND_BAFOM, 7, 0.0f, 0.0f, available) == -1);
    assert(fhProgressNext(FH_FIND_CELL, 7, 0.0f, 0.0f, available) == 1);
    assert(fhProgressNext(FH_FIND_CELL, 7, 0.0f, 0.0f, available) == 0);
    assert(fhProgressNext(FH_FIND_CELL, 7, 0.0f, 0.0f, available) == 3);
    assert(fhProgressNext(FH_FIND_CELL, 8, 0.0f, 0.0f, available) == 3);
    assert(items[3].acts[1] == 2);
    fhProgressSeek(FH_FIND_BAFOM);
    assert(fhProgressTakeSeek() == FH_FIND_BAFOM && fhProgressTakeSeek() == -1);
  }
  return 0;
}
