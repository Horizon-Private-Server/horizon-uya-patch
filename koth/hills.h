#ifndef KOTH_HILLS_H
#define KOTH_HILLS_H

#include <libuya/spawnpoint.h>

#define KOTH_MAX_HILLS (32)
#define KOTH_RING_RADIUS (10.0f)
#define KOTH_OCLASS_CUSTOM (0x3000)

/* Pointer offsets describe the 32-bit EE ABI. */
typedef struct retailHillSet {
	/* 0x00 */ const Cuboid* cuboids;
	/* 0x04 */ int count;
} retailHillSet_t;

/* Retail map order: Bakisi Isles through Marcadia Palace. */
extern const retailHillSet_t retailHills[10];

int getHillCuboids(int customMap, int (*addHill)(const Cuboid*), int* hillClass);

#endif
