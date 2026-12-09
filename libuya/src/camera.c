#include "string.h"
#include "player.h"
#include "team.h"
#include "camera.h"
#include "interop.h"

#define CAMERA								((Camera_t*)GetAddress(&vaCAMERA));
#define GAME_CAMERA                         ((GameCamera*)GetAddress(&vaGAME_CAMERA))

variableAddressCompact_t vaGAME_CAMERA = {
#if UYA_PAL
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00249fc0),
	.Hoven = VA_COMPACT_OFFSET(0x00249fc0, 0x0024a100),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00249fc0, 0x0024a000),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00249fc0, 0x00249e80),
	.Metropolis = VA_COMPACT_OFFSET(0x00249fc0, 0x00249ec0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00249fc0, 0x00249e80),
	.CommandCenter = VA_COMPACT_OFFSET(0x00249fc0, 0x00249a40),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00249fc0, 0x00249b80),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00249fc0, 0x00249bc0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00249fc0, 0x00249b40),
#else
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x0024a140),
	.Hoven = VA_COMPACT_OFFSET(0x0024a140, 0x0024a280),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0024a140, 0x0024a180),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0024a140, 0x0024a000),
	.Metropolis = VA_COMPACT_OFFSET(0x0024a140, 0x0024a040),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0024a140, 0x0024a000),
	.CommandCenter = VA_COMPACT_OFFSET(0x0024a140, 0x00249bc0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0024a140, 0x00249d00),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0024a140, 0x00249d40),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0024a140, 0x00249cc0),
#endif
};

variableAddressCompact_t vaCAMERA = {
#if UYA_PAL
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00249e00),
	.Hoven = VA_COMPACT_OFFSET(0x00249e00, 0x00249f40),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00249e00, 0x00249e40),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00249e00, 0x00249cc0),
	.Metropolis = VA_COMPACT_OFFSET(0x00249e00, 0x00249d00),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00249e00, 0x00249cc0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00249e00, 0x00249880),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00249e00, 0x002499c0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00249e00, 0x00249a00),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00249e00, 0x00249980),
#else
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00249f80),
	.Hoven = VA_COMPACT_OFFSET(0x00249f80, 0x0024a0c0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00249f80, 0x00249fc0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00249f80, 0x00249e40),
	.Metropolis = VA_COMPACT_OFFSET(0x00249f80, 0x00249e80),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00249f80, 0x00249e40),
	.CommandCenter = VA_COMPACT_OFFSET(0x00249f80, 0x00249a00),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00249f80, 0x00249b40),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00249f80, 0x00249b80),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00249f80, 0x00249b00),
#endif
};

VariableAddress_t vaCameraSetFOV = {
#if UYA_PAL
	.Lobby = 0x005789e0,
	.Bakisi = 0x004452e0,
	.Hoven = 0x00446e60,
	.OutpostX12 = 0x0043dc60,
	.KorgonOutpost = 0x0043b820,
	.CommandCenter = 0x0173a554,
	.BlackwaterDocks = 0x0043b860,
	.AquatosSewers = 0x016e30b0,
	.MarcadiaPalace = 0x0043a4e0,
#else
	.Lobby = 0x00577a68,
	.Bakisi = 0x00444468,
	.Hoven = 0x00445f28,
	.OutpostX12 = 0x0043cd68,
	.KorgonOutpost = 0x0043a9a8,
	.Metropolis = 0x00439ce8,
	.BlackwaterCity = 0x00437468,
	.CommandCenter = 0x004382a8,
	.BlackwaterDocks = 0x0043aae8,
	.AquatosSewers = 0x00439e28,
#endif
};
	
	

//--------------------------------------------------------------------------------
Camera_t *cameraGetCamera()
{
	return CAMERA;
}

GameCamera* cameraGetGameCamera(int cameraIndex)
{
    return GAME_CAMERA + cameraIndex;
}
