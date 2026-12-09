#include "hills.h"
#include <libuya/game.h>
#include <libuya/map.h>
#include <libuya/moby.h>
#include <libuya/string.h>
#include <libuya/utils.h>
#include <libuya/math.h>

#define KOTH_SIEGE_USE_BOLT_CRANK (1)

typedef struct customHillVars {
	/* 0x00 */ int cuboidRefs[KOTH_MAX_HILLS];
} customHillVars_t;

// Retail hill origins sit 0.0125 units above collision, matching KOTH Testbed.
// Metropolis hills 2/3 retain their previous base until their platforms are verified.
// Indexed by MAP_ID_* - MAP_ID_BAKISI.
static const Cuboid VANILLA_HILLS_BAKISI[] = {
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 20, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {373.6029, 414.3022, 201.30858f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 30, 0, 0},
			{0, 0, 1, 0}
		},
		.pos = {519.58356, 398.7586, 200.29375f, 1},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{35, 0, 0, 0},
			{0, 35, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {409.012, 567.944, 200.0125f, 1},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{18, 0, 0, 0},
			{0, 18, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {281.9309, 429.3058, 200.29375f, 1},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{30, 0, 0, 0},
			{0, 30, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {325.4687, 298.8129, 200.26867f, 1},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 20, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {567.0633, 259.2868, 200.17257f, 1},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
};

static const Cuboid VANILLA_HILLS_HOVEN[] = {
	{
		.matrix = {
			{30, 0, 0, 0},
			{0, 30, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {352.0844, 334.7871, 65.93918f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{25, 0, 0, 0},
			{0, 25, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {339.51, 240.437, 65.34078f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{30, 0, 0, 0},
			{0, 30, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {260.38, 251.191, 62.59602f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{25, 0, 0, 0},
			{0, 25, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {172.397, 251.956, 66.2f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 20, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {166.521, 164.01, 65.12518f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
};

static const Cuboid VANILLA_HILLS_OUTPOST[] = {
	{
		.matrix = {
			{25, 0, 0, 0},
			{0, 25, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {327.71, 257.880, 100.15549f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{35, 0, 0, 0},
			{0, 35, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {478.67, 191.556, 101.0125f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 20, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {509.34, 248.783, 100.0125f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{30, 0, 0, 0},
			{0, 30, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {389.9045, 236.870, 101.0125f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{25, 0, 0, 0},
			{0, 25, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {373.82, 285.54, 100.0125f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
};

static const Cuboid VANILLA_HILLS_KORGON[] = {
	{
		.matrix = {
			{33, 0, 0, 0},
			{0, 33, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {359.3894, 427.6866, 95.79375f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{25, 0, 0, 0},
			{0, 25, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {322.8834, 337.7596, 96.0125f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 20, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {395.0782, 298.7676, 95.99688f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{27, 0, 0, 0},
			{0, 27, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {424.8894, 335.7746, 96.02313f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{30, 0, 0, 0},
			{0, 30, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {215.4736, 338.2934, 96.02812f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{15, 0, 0, 0},
			{0, 15, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {283.20, 291.9809, 96.21562f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
};

static const Cuboid VANILLA_HILLS_METRO[] = {
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 11, 0, 0},
			{0, 0, 1, 0}
		},
		.pos = {755.4391, 339.3310, 337.71562f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0.8125, 0}
	},
	{
		.matrix = {
			{66.915, 0, 0, 0},
			{0, 66.915, 0, 0},
			{0, 0, 1, 0}
		},
		.pos = {797.5479, 296.7849, 334.597f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{66.915, 0, 0, 0},
			{0, 66.915, 0, 0},
			{0, 0, 1, 0}
		},
		.pos = {712.8783, 381.7458, 334.597f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{18, 0, 0, 0},
			{0, 18, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {773.9068, 445.8956, 335.37188f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{18, 0, 0, 0},
			{0, 18, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {737.2782, 231.7361, 335.37188f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 20, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {707.1735, 290.8173, 328.98125f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 20, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {803.4766, 387.5046, 328.98125f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
};

static const Cuboid VANILLA_HILLS_BWCITY[] = {
	{
		.matrix = {
			{25, 0, 0, 0},
			{0, 25, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {226.9902, 366.6711, 80.575f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{25, 0, 0, 0},
			{0, 25, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {209.0136, 171.8414, 80.575f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{30, 0, 0, 0},
			{0, 30, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {219.9686, 235.8673, 86.40312f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{30, 0, 0, 0},
			{0, 30, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {219.6191, 297.8083, 86.40312f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
};

static const Cuboid VANILLA_HILLS_COMMAND[] = {
	{
		.matrix = {
			{40, 0, 0, 0},
			{0, 40, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {330.1714, 365.327, 33.93437f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
};

static const Cuboid VANILLA_HILLS_BWDOCKS[] = {
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 20, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {211.7765, 191.4453, 99.29375f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{15, 0, 0, 0},
			{0, 15, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {261.8332, 191.4044, 99.66875f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{15, 0, 0, 0},
			{0, 15, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {261.8378, 263.7712, 97.23125f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{30, 0, 0, 0},
			{0, 30, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {212, 263.6, 105.21562f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
};

static const Cuboid VANILLA_HILLS_AQUATOS[] = {
	{
		.matrix = {
			{16, 0, 0, 0},
			{0, 16, 0, 0},
			{0, 0, 1, 0}
		},
		.pos = {400.9128, 336.8955, 941.2625f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
};

static const Cuboid VANILLA_HILLS_MARCADIA[] = {
	{
		.matrix = {
			{10, 0, 0, 0},
			{0, 10, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {538.2250, 843.2510, 115.07489f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{20, 0, 0, 0},
			{0, 20, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {502.108, 864.6436, 114.95f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{15, 0, 0, 0},
			{0, 15, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {478.471, 869.456, 115.84062f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{15, 0, 0, 0},
			{0, 15, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {450.248, 889.508, 115.84062f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	},
	{
		.matrix = {
			{15, 0, 0, 0},
			{0, 15, 0, 0},
			{0, 0, 2, 0}
		},
		.pos = {433.1663, 862.41, 115.84062f, 0},
		.imatrix = 0,
		.rot = {0, 0, 0, 0}
	}
};

const retailHillSet_t retailHills[] = {
	{ VANILLA_HILLS_BAKISI,   (int)(sizeof(VANILLA_HILLS_BAKISI) / sizeof(VANILLA_HILLS_BAKISI[0])) },
	{ VANILLA_HILLS_HOVEN,    (int)(sizeof(VANILLA_HILLS_HOVEN) / sizeof(VANILLA_HILLS_HOVEN[0])) },
	{ VANILLA_HILLS_OUTPOST,  (int)(sizeof(VANILLA_HILLS_OUTPOST) / sizeof(VANILLA_HILLS_OUTPOST[0])) },
	{ VANILLA_HILLS_KORGON,   (int)(sizeof(VANILLA_HILLS_KORGON) / sizeof(VANILLA_HILLS_KORGON[0])) },
	{ VANILLA_HILLS_METRO,    (int)(sizeof(VANILLA_HILLS_METRO) / sizeof(VANILLA_HILLS_METRO[0])) },
	{ VANILLA_HILLS_BWCITY,   (int)(sizeof(VANILLA_HILLS_BWCITY) / sizeof(VANILLA_HILLS_BWCITY[0])) },
	{ VANILLA_HILLS_COMMAND,  (int)(sizeof(VANILLA_HILLS_COMMAND) / sizeof(VANILLA_HILLS_COMMAND[0])) },
	{ VANILLA_HILLS_BWDOCKS,  (int)(sizeof(VANILLA_HILLS_BWDOCKS) / sizeof(VANILLA_HILLS_BWDOCKS[0])) },
	{ VANILLA_HILLS_AQUATOS,  (int)(sizeof(VANILLA_HILLS_AQUATOS) / sizeof(VANILLA_HILLS_AQUATOS[0])) },
	{ VANILLA_HILLS_MARCADIA, (int)(sizeof(VANILLA_HILLS_MARCADIA) / sizeof(VANILLA_HILLS_MARCADIA[0])) },
};


static void createCuboid(Cuboid* cube, VECTOR position)
{
	memset(cube, 0, sizeof(*cube));
	vector_copy(cube->pos, position);
	cube->matrix.v0[0] = KOTH_RING_RADIUS;
	cube->matrix.v1[1] = KOTH_RING_RADIUS;
	cube->matrix.v2[2] = 2;
}

int getHillCuboids(int customMap, int (*addHill)(const Cuboid*), int* hillClass)
{
	int i, count = 0;
	Moby* moby;
	Moby* end;
	*hillClass = 0;
	if (!customMap) {
		int map = GAME_MAP_ID - MAP_ID_BAKISI;
		if (map >= 0 && map < COUNT_OF(retailHills)) {
			const retailHillSet_t* set = &retailHills[map];
			for (i = 0; i < set->count && count < KOTH_MAX_HILLS; ++i) {
				Cuboid cube = set->cuboids[i];
				// Retail tables store full widths; map-authored cuboids store half-extents.
				vector_scale(cube.matrix.v0, cube.matrix.v0, 0.5f);
				vector_scale(cube.matrix.v1, cube.matrix.v1, 0.5f);
				// Retail tables store yaw separately; custom-map matrices already include it.
				if (cube.rot[2] != 0) {
					float c = cosf(cube.rot[2]), s = sinf(cube.rot[2]);
					float x = cube.matrix.v0[0], z = cube.matrix.v1[1];
					cube.matrix.v0[0] = c * x;
					cube.matrix.v0[1] = s * x;
					cube.matrix.v1[0] = -s * z;
					cube.matrix.v1[1] = c * z;
				}
				count += addHill(&cube);
			}
		}
	} else {
		int spawnCount = spawnPointGetCount();
		moby = mobyListGetStart();
		end = mobyListGetEnd();
		for (; moby < end && count < KOTH_MAX_HILLS; ++moby) {
			if (moby->oClass != KOTH_OCLASS_CUSTOM || !moby->pVar)
				continue;
			*hillClass = KOTH_OCLASS_CUSTOM;
			customHillVars_t* vars = moby->pVar;
			for (i = 0; i < KOTH_MAX_HILLS && count < KOTH_MAX_HILLS; ++i) {
				int index = vars->cuboidRefs[i];
				if (index < 0 || index >= spawnCount)
					continue;
				Cuboid* cube = spawnPointGet(index);
				if (cube)
					count += addHill(cube);
			}
		}
	}
	if (!count) {
		moby = mobyListGetStart();
		end = mobyListGetEnd();
		for (; moby < end && count < KOTH_MAX_HILLS; ++moby) {
			if (moby->oClass != MOBY_ID_SIEGE_NODE)
				continue;
			Cuboid cube;
			createCuboid(&cube, moby->position);
#if KOTH_SIEGE_USE_BOLT_CRANK
			if (moby->pVar) {
				int index = *(int*)((u8*)moby->pVar + 0x3c);
				Moby* start = mobyListGetStart();
				if (index >= 0 && index < end - start && start[index].oClass == MOBY_ID_BOLT_CRANK)
					vector_copy(cube.pos, start[index].position);
			}
#endif
			count += addHill(&cube);
		}
	}
	return count;
}
