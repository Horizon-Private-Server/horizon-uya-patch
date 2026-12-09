#include <libuya/pad.h>
#include "debug.h"

// -1 preserves the map's authored shapes; 0 forces squares, 1 circles.
static int shapeOverride = -1;
static int previousCombo;

void kothDebugReset(void)
{
	shapeOverride = -1;
	previousCombo = 0;
}

void kothDebugUpdate(void)
{
	int combo = padGetButton(0, PAD_L2 | PAD_DOWN) ? 2 :
		padGetButton(0, PAD_L2 | PAD_UP) ? 1 : 0;
	if (combo && combo != previousCombo) {
		if (combo == 2)
			shapeOverride = -1;
		else
			shapeOverride = shapeOverride == 1 ? 0 : 1;
	}
	previousCombo = combo;
}

int kothDebugShape(int original)
{
	return shapeOverride < 0 ? original : shapeOverride;
}
