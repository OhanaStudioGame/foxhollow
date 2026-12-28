#include "foxhollow_config.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
int main(int argc, char** argv) {
  const char* style = getenv("FOXHOLLOW_SCREEN_STYLE");
  assert(argc == 2);
  if (style != NULL) {
    assert(fhConfigScreenStyleIsForced() && fhConfigScreenStyleIsWide());
    assert(fabsf(fhConfigDisplayAspect() - strtof(argv[1], NULL)) < .001f);
    assert(fhConfigDisplayAspect() == fhConfigWideAspect());
    return 0;
  }
  assert(fabsf(fhConfigAudioGain() - strtof(argv[1], NULL)) < .0001f);
#if defined(__ANDROID__)
  assert(fhConfigBackend() == BACKEND_OPENGLES);
#endif
  return 0;
}
