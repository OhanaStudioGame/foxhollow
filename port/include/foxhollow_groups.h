#ifndef FOXHOLLOW_GROUPS_H_
#define FOXHOLLOW_GROUPS_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void fhGroupsReset(void);
void fhGroupsTrigger(int map, const unsigned char* placement, size_t size);
unsigned int fhGroupsFor(int map);

#ifdef __cplusplus
}
#endif

#endif
