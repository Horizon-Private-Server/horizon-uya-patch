#include "graphics.h"
#include "game.h"
#include "interop.h"
#include "player.h"
#include "gamesettings.h"
#include "gamesettings.h"
#include "hud.h"
#include "camera.h"

#if UYA_PAL
#define IS_PROGRESSIVE_SCAN					(*(int*)0x002413a0)
#else
#define IS_PROGRESSIVE_SCAN					(*(int*)0x00241520)
#endif

#define SHELL_CIRCLE_COS                    (0x00242920) // part of struct FXUtilsInterface
#define SHELL_CIRCLE_SIN                    (0x00242950) // part of struct FXUtilsInterface
#define VIEW_CONTEXT                        ((ViewContext*)GetAddress(&vaViewContext))
#define REGISTERED_DRAW_MOBIES              ((Moby*)GetAddress(&vaRegisteredDrawRoutine_MobyList))
#define REGISTERED_DRAW_FUNCTIONS           ((void*)GetAddress(&vaRegisteredDrawRoutine_FuncList))
#define REGISTERED_DRAW_COUNT               (GetAddress(&vaRegisteredDrawCount))

#if UYA_PAL
#define SHADOW_VU_PROGRAM (0x001a4060)
#define SHADOW_VIEWPORT (0x002286d0)
#define SHADOW_CULL_FLIP (0x002412f7)
#define SHADOW_POSITIVE_MASK (0x00243d8c)
#define SHADOW_NEGATIVE_MASK (0x00243d88)
#define SHADOW_FRAME (0x001fc454)
#else
#define SHADOW_VU_PROGRAM (0x001a41e0)
#define SHADOW_VIEWPORT (0x00228850)
#define SHADOW_CULL_FLIP (0x00241477)
#define SHADOW_POSITIVE_MASK (0x00243ef4)
#define SHADOW_NEGATIVE_MASK (0x00243ef0)
#define SHADOW_FRAME (0x001fc5d4)
#endif


int internal_drawFunc(float, float, float, float, float, float, u32, const char*, u64, u64, int, u32);
void internal_drawBox(void *, void *);
void internal_WorldSpaceToScreenSpace(VECTOR *, VECTOR);


// drawTextFunc -> widthFunc Offset: -0x2a0
// Native stencil-shadow helpers, verified against each retail multiplayer overlay.
static variableAddressCompact_t vaShadowProcess = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x004783a8),
	.Hoven = VA_COMPACT_OFFSET(0x004783a8, 0x00479f68),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004783a8, 0x00470d68),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004783a8, 0x0046e8e8),
	.Metropolis = VA_COMPACT_OFFSET(0x004783a8, 0x0046dc28),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004783a8, 0x0046b468),
	.CommandCenter = VA_COMPACT_OFFSET(0x004783a8, 0x0046bd28),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004783a8, 0x0046e5a8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004783a8, 0x0046d8a8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004783a8, 0x0046d228),
#else
	.Bakisi = VA_COMPACT_BASE(0x00476608),
	.Hoven = VA_COMPACT_OFFSET(0x00476608, 0x00478108),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00476608, 0x0046ef48),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00476608, 0x0046cb48),
	.Metropolis = VA_COMPACT_OFFSET(0x00476608, 0x0046be88),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00476608, 0x00469648),
	.CommandCenter = VA_COMPACT_OFFSET(0x00476608, 0x0046a0c8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00476608, 0x0046c908),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00476608, 0x0046bc48),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00476608, 0x0046b588),
#endif
};

static variableAddressCompact_t vaShadowProcessHook = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x00478948),
	.Hoven = VA_COMPACT_OFFSET(0x00478948, 0x0047a508),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00478948, 0x00471308),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00478948, 0x0046ee88),
	.Metropolis = VA_COMPACT_OFFSET(0x00478948, 0x0046e1c8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00478948, 0x0046ba08),
	.CommandCenter = VA_COMPACT_OFFSET(0x00478948, 0x0046c2c8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00478948, 0x0046eb48),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00478948, 0x0046de48),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00478948, 0x0046d7c8),
#else
	.Bakisi = VA_COMPACT_BASE(0x00476ba8),
	.Hoven = VA_COMPACT_OFFSET(0x00476ba8, 0x004786a8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00476ba8, 0x0046f4e8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00476ba8, 0x0046d0e8),
	.Metropolis = VA_COMPACT_OFFSET(0x00476ba8, 0x0046c428),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00476ba8, 0x00469be8),
	.CommandCenter = VA_COMPACT_OFFSET(0x00476ba8, 0x0046a668),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00476ba8, 0x0046cea8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00476ba8, 0x0046c1e8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00476ba8, 0x0046bb28),
#endif
};

static variableAddressCompact_t vaShadowMarker = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x002484a4),
	.Hoven = VA_COMPACT_OFFSET(0x002484a4, 0x002486a4),
	.OutpostX12 = VA_COMPACT_OFFSET(0x002484a4, 0x002485a4),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x002484a4, 0x00248424),
	.Metropolis = VA_COMPACT_OFFSET(0x002484a4, 0x002484a4),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x002484a4, 0x00248424),
	.CommandCenter = VA_COMPACT_OFFSET(0x002484a4, 0x00248024),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x002484a4, 0x00248124),
	.AquatosSewers = VA_COMPACT_OFFSET(0x002484a4, 0x00248124),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x002484a4, 0x00248124),
#else
	.Bakisi = VA_COMPACT_BASE(0x00248624),
	.Hoven = VA_COMPACT_OFFSET(0x00248624, 0x00248824),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00248624, 0x00248724),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00248624, 0x002485a4),
	.Metropolis = VA_COMPACT_OFFSET(0x00248624, 0x00248624),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00248624, 0x002485a4),
	.CommandCenter = VA_COMPACT_OFFSET(0x00248624, 0x002481a4),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00248624, 0x002482a4),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00248624, 0x002482a4),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00248624, 0x002482a4),
#endif
};


static void (*shadowDrawCallback)(void);

static variableAddressCompact_t vaShadowClear = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x004be7e0),
	.Hoven = VA_COMPACT_OFFSET(0x004be7e0, 0x004c08f8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004be7e0, 0x004b61d0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004be7e0, 0x004b3968),
	.Metropolis = VA_COMPACT_OFFSET(0x004be7e0, 0x004b2cb8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004be7e0, 0x004b0550),
	.CommandCenter = VA_COMPACT_OFFSET(0x004be7e0, 0x004b0548),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004be7e0, 0x004b2dc8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004be7e0, 0x004b20c8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004be7e0, 0x004b1a48),
#else
	.Bakisi = VA_COMPACT_BASE(0x004bc2c8),
	.Hoven = VA_COMPACT_OFFSET(0x004bc2c8, 0x004be320),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bc2c8, 0x004b3c38),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bc2c8, 0x004b1450),
	.Metropolis = VA_COMPACT_OFFSET(0x004bc2c8, 0x004b07a0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bc2c8, 0x004adfb8),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bc2c8, 0x004ae170),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bc2c8, 0x004b09b0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bc2c8, 0x004afcf0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bc2c8, 0x004af630),
#endif
};

static variableAddressCompact_t vaShadowSetup = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x004be678),
	.Hoven = VA_COMPACT_OFFSET(0x004be678, 0x004c0790),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004be678, 0x004b6068),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004be678, 0x004b3800),
	.Metropolis = VA_COMPACT_OFFSET(0x004be678, 0x004b2b50),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004be678, 0x004b03e8),
	.CommandCenter = VA_COMPACT_OFFSET(0x004be678, 0x004b03e0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004be678, 0x004b2c60),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004be678, 0x004b1f60),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004be678, 0x004b18e0),
#else
	.Bakisi = VA_COMPACT_BASE(0x004bc160),
	.Hoven = VA_COMPACT_OFFSET(0x004bc160, 0x004be1b8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bc160, 0x004b3ad0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bc160, 0x004b12e8),
	.Metropolis = VA_COMPACT_OFFSET(0x004bc160, 0x004b0638),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bc160, 0x004ade50),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bc160, 0x004ae008),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bc160, 0x004b0848),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bc160, 0x004afb88),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bc160, 0x004af4c8),
#endif
};

static variableAddressCompact_t vaShadowProject = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x004bf5d8),
	.Hoven = VA_COMPACT_OFFSET(0x004bf5d8, 0x004c16f0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bf5d8, 0x004b6fc8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bf5d8, 0x004b4760),
	.Metropolis = VA_COMPACT_OFFSET(0x004bf5d8, 0x004b3ab0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bf5d8, 0x004b1348),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bf5d8, 0x004b1340),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bf5d8, 0x004b3bc0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bf5d8, 0x004b2ec0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bf5d8, 0x004b2840),
#else
	.Bakisi = VA_COMPACT_BASE(0x004bd0c0),
	.Hoven = VA_COMPACT_OFFSET(0x004bd0c0, 0x004bf118),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bd0c0, 0x004b4a30),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bd0c0, 0x004b2248),
	.Metropolis = VA_COMPACT_OFFSET(0x004bd0c0, 0x004b1598),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bd0c0, 0x004aedb0),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bd0c0, 0x004aef68),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bd0c0, 0x004b17a8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bd0c0, 0x004b0ae8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bd0c0, 0x004b0428),
#endif
};

static variableAddressCompact_t vaShadowTransform = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x004bf860),
	.Hoven = VA_COMPACT_OFFSET(0x004bf860, 0x004c1978),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bf860, 0x004b7250),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bf860, 0x004b49e8),
	.Metropolis = VA_COMPACT_OFFSET(0x004bf860, 0x004b3d38),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bf860, 0x004b15d0),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bf860, 0x004b15c8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bf860, 0x004b3e48),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bf860, 0x004b3148),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bf860, 0x004b2ac8),
#else
	.Bakisi = VA_COMPACT_BASE(0x004bd348),
	.Hoven = VA_COMPACT_OFFSET(0x004bd348, 0x004bf3a0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bd348, 0x004b4cb8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bd348, 0x004b24d0),
	.Metropolis = VA_COMPACT_OFFSET(0x004bd348, 0x004b1820),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bd348, 0x004af038),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bd348, 0x004af1f0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bd348, 0x004b1a30),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bd348, 0x004b0d70),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bd348, 0x004b06b0),
#endif
};

static variableAddressCompact_t vaShadowVolume = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x004bfcd0),
	.Hoven = VA_COMPACT_OFFSET(0x004bfcd0, 0x004c1de8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bfcd0, 0x004b76c0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bfcd0, 0x004b4e58),
	.Metropolis = VA_COMPACT_OFFSET(0x004bfcd0, 0x004b41a8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bfcd0, 0x004b1a40),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bfcd0, 0x004b1a38),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bfcd0, 0x004b42b8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bfcd0, 0x004b35b8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bfcd0, 0x004b2f38),
#else
	.Bakisi = VA_COMPACT_BASE(0x004bd7b8),
	.Hoven = VA_COMPACT_OFFSET(0x004bd7b8, 0x004bf810),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bd7b8, 0x004b5128),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bd7b8, 0x004b2940),
	.Metropolis = VA_COMPACT_OFFSET(0x004bd7b8, 0x004b1c90),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bd7b8, 0x004af4a8),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bd7b8, 0x004af660),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bd7b8, 0x004b1ea0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bd7b8, 0x004b11e0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bd7b8, 0x004b0b20),
#endif
};

static variableAddressCompact_t vaShadowVolumeUnclipped = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x004bfb30),
	.Hoven = VA_COMPACT_OFFSET(0x004bfb30, 0x004c1c48),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bfb30, 0x004b7520),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bfb30, 0x004b4cb8),
	.Metropolis = VA_COMPACT_OFFSET(0x004bfb30, 0x004b4008),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bfb30, 0x004b18a0),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bfb30, 0x004b1898),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bfb30, 0x004b4118),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bfb30, 0x004b3418),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bfb30, 0x004b2d98),
#else
	.Bakisi = VA_COMPACT_BASE(0x004bd618),
	.Hoven = VA_COMPACT_OFFSET(0x004bd618, 0x004bf670),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bd618, 0x004b4f88),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bd618, 0x004b27a0),
	.Metropolis = VA_COMPACT_OFFSET(0x004bd618, 0x004b1af0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bd618, 0x004af308),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bd618, 0x004af4c0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bd618, 0x004b1d00),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bd618, 0x004b1040),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bd618, 0x004b0980),
#endif
};



static variableAddressCompact_t vaShadowClipPolygon = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x004bfa28),
	.Hoven = VA_COMPACT_OFFSET(0x004bfa28, 0x004c1b40),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bfa28, 0x004b7418),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bfa28, 0x004b4bb0),
	.Metropolis = VA_COMPACT_OFFSET(0x004bfa28, 0x004b3f00),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bfa28, 0x004b1798),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bfa28, 0x004b1790),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bfa28, 0x004b4010),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bfa28, 0x004b3310),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bfa28, 0x004b2c90),
#else
	.Bakisi = VA_COMPACT_BASE(0x004bd510),
	.Hoven = VA_COMPACT_OFFSET(0x004bd510, 0x004bf568),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bd510, 0x004b4e80),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bd510, 0x004b2698),
	.Metropolis = VA_COMPACT_OFFSET(0x004bd510, 0x004b19e8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bd510, 0x004af200),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bd510, 0x004af3b8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bd510, 0x004b1bf8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bd510, 0x004b0f38),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bd510, 0x004b0878),
#endif
};



static variableAddressCompact_t vaShadowFill = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x004be990),
	.Hoven = VA_COMPACT_OFFSET(0x004be990, 0x004c0aa8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004be990, 0x004b6380),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004be990, 0x004b3b18),
	.Metropolis = VA_COMPACT_OFFSET(0x004be990, 0x004b2e68),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004be990, 0x004b0700),
	.CommandCenter = VA_COMPACT_OFFSET(0x004be990, 0x004b06f8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004be990, 0x004b2f78),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004be990, 0x004b2278),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004be990, 0x004b1bf8),
#else
	.Bakisi = VA_COMPACT_BASE(0x004bc478),
	.Hoven = VA_COMPACT_OFFSET(0x004bc478, 0x004be4d0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004bc478, 0x004b3de8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004bc478, 0x004b1600),
	.Metropolis = VA_COMPACT_OFFSET(0x004bc478, 0x004b0950),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004bc478, 0x004ae168),
	.CommandCenter = VA_COMPACT_OFFSET(0x004bc478, 0x004ae320),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004bc478, 0x004b0b60),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004bc478, 0x004afea0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004bc478, 0x004af7e0),
#endif
};

static variableAddressCompact_t vaShadowBuffer = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x00248fe0),
	.Hoven = VA_COMPACT_OFFSET(0x00248fe0, 0x002491e0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00248fe0, 0x002490d0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00248fe0, 0x00248f50),
	.Metropolis = VA_COMPACT_OFFSET(0x00248fe0, 0x00248fd0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00248fe0, 0x00248f50),
	.CommandCenter = VA_COMPACT_OFFSET(0x00248fe0, 0x00248b50),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00248fe0, 0x00248c50),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00248fe0, 0x00248c50),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00248fe0, 0x00248c50),
#else
	.Bakisi = VA_COMPACT_BASE(0x00249160),
	.Hoven = VA_COMPACT_OFFSET(0x00249160, 0x00249360),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00249160, 0x00249250),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00249160, 0x002490d0),
	.Metropolis = VA_COMPACT_OFFSET(0x00249160, 0x00249150),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00249160, 0x002490d0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00249160, 0x00248cd0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00249160, 0x00248dd0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00249160, 0x00248dd0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00249160, 0x00248dd0),
#endif
};

static variableAddressCompact_t vaShadowPacketB = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x003c0c60),
	.Hoven = VA_COMPACT_OFFSET(0x003c0c60, 0x003c02a0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x003c0c60, 0x003b81a0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x003c0c60, 0x003b7f60),
	.Metropolis = VA_COMPACT_OFFSET(0x003c0c60, 0x003b7ce0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x003c0c60, 0x003b7f20),
	.CommandCenter = VA_COMPACT_OFFSET(0x003c0c60, 0x003c84a0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x003c0c60, 0x003c88a0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x003c0c60, 0x003c9020),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x003c0c60, 0x003c85a0),
#else
	.Bakisi = VA_COMPACT_BASE(0x003c0da0),
	.Hoven = VA_COMPACT_OFFSET(0x003c0da0, 0x003c03e0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x003c0da0, 0x003b82e0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x003c0da0, 0x003b80a0),
	.Metropolis = VA_COMPACT_OFFSET(0x003c0da0, 0x003b7e20),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x003c0da0, 0x003b8060),
	.CommandCenter = VA_COMPACT_OFFSET(0x003c0da0, 0x003c85e0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x003c0da0, 0x003c89e0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x003c0da0, 0x003c9160),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x003c0da0, 0x003c86e0),
#endif
};

static variableAddressCompact_t vaShadowVertexCount = {
#if UYA_PAL
	.Bakisi = VA_COMPACT_BASE(0x00248df0),
	.Hoven = VA_COMPACT_OFFSET(0x00248df0, 0x00248ff0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00248df0, 0x00248ee0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00248df0, 0x00248d60),
	.Metropolis = VA_COMPACT_OFFSET(0x00248df0, 0x00248de0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00248df0, 0x00248d60),
	.CommandCenter = VA_COMPACT_OFFSET(0x00248df0, 0x00248960),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00248df0, 0x00248a60),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00248df0, 0x00248a60),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00248df0, 0x00248a60),
#else
	.Bakisi = VA_COMPACT_BASE(0x00248f70),
	.Hoven = VA_COMPACT_OFFSET(0x00248f70, 0x00249170),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00248f70, 0x00249060),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00248f70, 0x00248ee0),
	.Metropolis = VA_COMPACT_OFFSET(0x00248f70, 0x00248f60),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00248f70, 0x00248ee0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00248f70, 0x00248ae0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00248f70, 0x00248be0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00248f70, 0x00248be0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00248f70, 0x00248be0),
#endif
};


variableAddressCompact_t vaFontPrintFunc = {
#if UYA_PAL
	.Lobby = 0x00592238,
	.Bakisi = VA_COMPACT_BASE(0x0045f4a8),
	.Hoven = VA_COMPACT_OFFSET(0x0045f4a8, 0x00461058),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045f4a8, 0x00457e58),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045f4a8, 0x004559e8),
	.Metropolis = VA_COMPACT_OFFSET(0x0045f4a8, 0x00454d28),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045f4a8, 0x00452558),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045f4a8, 0x00452e50),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045f4a8, 0x004556d0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045f4a8, 0x004549d0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045f4a8, 0x00454350),
#else
	.Lobby = 0x00590f90,
	.Bakisi = VA_COMPACT_BASE(0x0045e300),
	.Hoven = VA_COMPACT_OFFSET(0x0045e300, 0x0045fdf0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045e300, 0x00456c30),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045e300, 0x00454840),
	.Metropolis = VA_COMPACT_OFFSET(0x0045e300, 0x00453b80),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045e300, 0x00451330),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045e300, 0x00451de8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045e300, 0x00454628),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045e300, 0x00453968),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045e300, 0x004532a8),
#endif
};

variableAddressCompact_t vaFontPrintCenterFunc = {
#if UYA_PAL
	.Lobby = 0x005949b0,
	.Bakisi = VA_COMPACT_BASE(0x00461c20),
	.Hoven = VA_COMPACT_OFFSET(0x00461c20, 0x004637d0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00461c20, 0x0045a5d0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00461c20, 0x00458160),
	.Metropolis = VA_COMPACT_OFFSET(0x00461c20, 0x004574a0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00461c20, 0x00454cd0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00461c20, 0x004555c8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00461c20, 0x00457e48),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00461c20, 0x00457148),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00461c20, 0x00456ac8),
#else
	.Lobby = 0x00593700,
	.Bakisi = VA_COMPACT_BASE(0x00460a70),
	.Hoven = VA_COMPACT_OFFSET(0x00460a70, 0x00462560),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00460a70, 0x004593a0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00460a70, 0x00456fb0),
	.Metropolis = VA_COMPACT_OFFSET(0x00460a70, 0x004562f0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00460a70, 0x00453aa0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00460a70, 0x00454558),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00460a70, 0x00456d98),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00460a70, 0x004560d8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00460a70, 0x00455a18),
#endif
};

variableAddressCompact_t vaFontPrintWindowFunc = {
#if UYA_PAL
	.Lobby = 0x00593468,
	.Bakisi = VA_COMPACT_BASE(0x004606d8),
	.Hoven = VA_COMPACT_OFFSET(0x004606d8, 0x00462288),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004606d8, 0x00459088),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004606d8, 0x00456c18),
	.Metropolis = VA_COMPACT_OFFSET(0x004606d8, 0x00455f58),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004606d8, 0x00453788),
	.CommandCenter = VA_COMPACT_OFFSET(0x004606d8, 0x00454080),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004606d8, 0x00456900),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004606d8, 0x00455c00),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004606d8, 0x00455580),
#else
	.Lobby = 0x005921c0,
	.Bakisi = VA_COMPACT_BASE(0x0045f530),
	.Hoven = VA_COMPACT_OFFSET(0x0045f530, 0x00461020),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045f530, 0x00457e60),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045f530, 0x00455a70),
	.Metropolis = VA_COMPACT_OFFSET(0x0045f530, 0x00454db0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045f530, 0x00452560),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045f530, 0x00453018),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045f530, 0x00455858),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045f530, 0x00454b98),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045f530, 0x004544d8),
#endif
};

variableAddressCompact_t vaFontSet = {
#if UYA_PAL
	.Lobby = 0x00591ba0,
	.Bakisi = VA_COMPACT_BASE(0x0045ee10),
	.Hoven = VA_COMPACT_OFFSET(0x0045ee10, 0x004609c0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045ee10, 0x004577c0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045ee10, 0x00455350),
	.Metropolis = VA_COMPACT_OFFSET(0x0045ee10, 0x00454690),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045ee10, 0x00451ec0),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045ee10, 0x004527b8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045ee10, 0x00455038),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045ee10, 0x00454338),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045ee10, 0x00453cb8),
#else
	.Lobby = 0x005908f8,
	.Bakisi = VA_COMPACT_BASE(0x0045dc68),
	.Hoven = VA_COMPACT_OFFSET(0x0045dc68, 0x0045f758),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045dc68, 0x00456598),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045dc68, 0x004541a8),
	.Metropolis = VA_COMPACT_OFFSET(0x0045dc68, 0x004534e8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045dc68, 0x00450c98),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045dc68, 0x00451750),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045dc68, 0x00453f90),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045dc68, 0x004532d0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045dc68, 0x00452c10),
#endif
};
    
    

variableAddressCompact_t vaGetTextWidthFunc = {
#if UYA_PAL
	.Lobby = 0x00591f98,
	.Bakisi = VA_COMPACT_BASE(0x0045f208),
	.Hoven = VA_COMPACT_OFFSET(0x0045f208, 0x00460db8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045f208, 0x00457bb8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045f208, 0x00455748),
	.Metropolis = VA_COMPACT_OFFSET(0x0045f208, 0x00454a88),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045f208, 0x004522b8),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045f208, 0x00452bb0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045f208, 0x00455430),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045f208, 0x00454730),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045f208, 0x004540b0),
#else
	.Lobby = 0x00590cf0,
	.Bakisi = VA_COMPACT_BASE(0x0045e060),
	.Hoven = VA_COMPACT_OFFSET(0x0045e060, 0x0045fb50),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045e060, 0x00456990),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045e060, 0x004545a0),
	.Metropolis = VA_COMPACT_OFFSET(0x0045e060, 0x004538e0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045e060, 0x00451090),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045e060, 0x00451b48),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045e060, 0x00454388),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045e060, 0x004536c8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045e060, 0x00453008),
#endif
};

variableAddressCompact_t vaDrawBoxFunc = {
#if UYA_PAL
	.Lobby = 0x00617790,
	.Bakisi = VA_COMPACT_BASE(0x004e96b8),
	.Hoven = VA_COMPACT_OFFSET(0x004e96b8, 0x004eb7d0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004e96b8, 0x004e10a8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004e96b8, 0x004de840),
	.Metropolis = VA_COMPACT_OFFSET(0x004e96b8, 0x004ddb90),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004e96b8, 0x004db428),
	.CommandCenter = VA_COMPACT_OFFSET(0x004e96b8, 0x004db3f0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004e96b8, 0x004ddc70),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004e96b8, 0x004dcf70),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004e96b8, 0x004dc8f0),
#else
	.Lobby = 0x00615078,
	.Bakisi = VA_COMPACT_BASE(0x004e6ff8),
	.Hoven = VA_COMPACT_OFFSET(0x004e6ff8, 0x004e9050),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004e6ff8, 0x004de968),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004e6ff8, 0x004dc180),
	.Metropolis = VA_COMPACT_OFFSET(0x004e6ff8, 0x004db4d0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004e6ff8, 0x004d8ce8),
	.CommandCenter = VA_COMPACT_OFFSET(0x004e6ff8, 0x004d8e70),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004e6ff8, 0x004db6b0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004e6ff8, 0x004da9f0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004e6ff8, 0x004da330),
#endif
};

variableAddressCompact_t vaSetupGifPaging = {
#if UYA_PAL
	.Lobby = 0x00589538,
	.Bakisi = VA_COMPACT_BASE(0x00456450),
	.Hoven = VA_COMPACT_OFFSET(0x00456450, 0x00457fd0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00456450, 0x0044edd0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00456450, 0x0044c990),
	.Metropolis = VA_COMPACT_OFFSET(0x00456450, 0x0044bcd0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00456450, 0x004494d0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00456450, 0x0044a150),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00456450, 0x0044c9d0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00456450, 0x0044bcd0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00456450, 0x0044b650),
#else
	.Lobby = 0x005883c8,
	.Bakisi = VA_COMPACT_BASE(0x004553e0),
	.Hoven = VA_COMPACT_OFFSET(0x004553e0, 0x00456ea0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004553e0, 0x0044dce0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004553e0, 0x0044b920),
	.Metropolis = VA_COMPACT_OFFSET(0x004553e0, 0x0044ac60),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004553e0, 0x004483e0),
	.CommandCenter = VA_COMPACT_OFFSET(0x004553e0, 0x00449220),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004553e0, 0x0044ba60),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004553e0, 0x0044ada0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004553e0, 0x0044a6e0),
#endif
};

variableAddressCompact_t vaDoGifPaging = {
#if UYA_PAL
	.Lobby = 0x00589668,
	.Bakisi = VA_COMPACT_BASE(0x00456580),
	.Hoven = VA_COMPACT_OFFSET(0x00456580, 0x00458100),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00456580, 0x0044ef00),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00456580, 0x0044cac0),
	.Metropolis = VA_COMPACT_OFFSET(0x00456580, 0x0044be00),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00456580, 0x00449600),
	.CommandCenter = VA_COMPACT_OFFSET(0x00456580, 0x0044a280),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00456580, 0x0044cb00),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00456580, 0x0044be00),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00456580, 0x0044b780),
#else
	.Lobby = 0x005884f8,
	.Bakisi = VA_COMPACT_BASE(0x00455510),
	.Hoven = VA_COMPACT_OFFSET(0x00455510, 0x00456fd0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00455510, 0x0044de10),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00455510, 0x0044ba50),
	.Metropolis = VA_COMPACT_OFFSET(0x00455510, 0x0044ad90),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00455510, 0x00448510),
	.CommandCenter = VA_COMPACT_OFFSET(0x00455510, 0x00449350),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00455510, 0x0044bb90),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00455510, 0x0044aed0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00455510, 0x0044a810),
#endif
};

variableAddressCompact_t vaGetFrameTex = {
#if UYA_PAL
	.Lobby = 0x0059c910,
	.Bakisi = VA_COMPACT_BASE(0x00469300),
	.Hoven = VA_COMPACT_OFFSET(0x00469300, 0x0046aeb0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00469300, 0x00461cb0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00469300, 0x0045f840),
	.Metropolis = VA_COMPACT_OFFSET(0x00469300, 0x0045eb84),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00469300, 0x0045c3b0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00469300, 0x0045cca8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00469300, 0x0045f528),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00469300, 0x0045e828),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00469300, 0x0045e1a8),
#else
	.Lobby = 0x0059b580,
	.Bakisi = VA_COMPACT_BASE(0x00468070),
	.Hoven = VA_COMPACT_OFFSET(0x00468070, 0x00469b60),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00468070, 0x004609a0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00468070, 0x0045e5b0),
	.Metropolis = VA_COMPACT_OFFSET(0x00468070, 0x0045d8f0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00468070, 0x0045b0a0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00468070, 0x0045bb58),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00468070, 0x0045e398),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00468070, 0x0045d6d8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00468070, 0x0045d018),
#endif
};

variableAddressCompact_t vaGetEffectTex = {
#if UYA_PAL
	.Lobby = 0x00589890,
	.Bakisi = VA_COMPACT_BASE(0x004567a8),
	.Hoven = VA_COMPACT_OFFSET(0x004567a8, 0x00458328),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004567a8, 0x0044f128),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004567a8, 0x0044cce8),
	.Metropolis = VA_COMPACT_OFFSET(0x004567a8, 0x0044c028),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004567a8, 0x00449828),
	.CommandCenter = VA_COMPACT_OFFSET(0x004567a8, 0x0044a4a8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004567a8, 0x0044cd28),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004567a8, 0x0044c028),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004567a8, 0x0044b9a8),
#else
	.Lobby = 0x00588720,
	.Bakisi = VA_COMPACT_BASE(0x00455738),
	.Hoven = VA_COMPACT_OFFSET(0x00455738, 0x004571f8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00455738, 0x0044e038),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00455738, 0x0044bc78),
	.Metropolis = VA_COMPACT_OFFSET(0x00455738, 0x0044afb8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00455738, 0x00448738),
	.CommandCenter = VA_COMPACT_OFFSET(0x00455738, 0x00449578),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00455738, 0x0044bdb8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00455738, 0x0044b0f8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00455738, 0x0044aa38),
#endif
};

variableAddressCompact_t vaDrawSprite = {
#if UYA_PAL
	.Lobby = 0x0058b9f8,
	.Bakisi = VA_COMPACT_BASE(0x00458910),
	.Hoven = VA_COMPACT_OFFSET(0x00458910, 0x0045a490),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00458910, 0x00451290),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00458910, 0x0044ee50),
	.Metropolis = VA_COMPACT_OFFSET(0x00458910, 0x0044e190),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00458910, 0x0044b990),
	.CommandCenter = VA_COMPACT_OFFSET(0x00458910, 0x0044c610),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00458910, 0x0044ee90),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00458910, 0x0044e190),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00458910, 0x0044db10),
#else
	.Lobby = 0x0058a828,
	.Bakisi = VA_COMPACT_BASE(0x00457840),
	.Hoven = VA_COMPACT_OFFSET(0x00457840, 0x00459300),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00457840, 0x00450140),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00457840, 0x0044dd80),
	.Metropolis = VA_COMPACT_OFFSET(0x00457840, 0x0044d0c0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00457840, 0x0044a840),
	.CommandCenter = VA_COMPACT_OFFSET(0x00457840, 0x0044b680),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00457840, 0x0044dec0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00457840, 0x0044d200),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00457840, 0x0044cb40),
#endif
};

variableAddressCompact_t vaDrawEffect = {
#if UYA_PAL
	.Lobby = 0x0058c218,
	.Bakisi = VA_COMPACT_BASE(0x00459130),
	.Hoven = VA_COMPACT_OFFSET(0x00459130, 0x0045acb0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00459130, 0x00451ab0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00459130, 0x0044f670),
	.Metropolis = VA_COMPACT_OFFSET(0x00459130, 0x0044e9b0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00459130, 0x0044c1b0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00459130, 0x0044ce30),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00459130, 0x0044f6b0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00459130, 0x0044e9b0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00459130, 0x0044e330),
#else
	.Lobby = 0x0058b048,
	.Bakisi = VA_COMPACT_BASE(0x00458060),
	.Hoven = VA_COMPACT_OFFSET(0x00458060, 0x00459b20),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00458060, 0x00450960),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00458060, 0x0044e5a0),
	.Metropolis = VA_COMPACT_OFFSET(0x00458060, 0x0044d8e0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00458060, 0x0044b060),
	.CommandCenter = VA_COMPACT_OFFSET(0x00458060, 0x0044bea0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00458060, 0x0044e6e0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00458060, 0x0044da20),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00458060, 0x0044d360),
#endif
};

variableAddressCompact_t vaRegisterDrawFunction = {
#if UYA_PAL
	.Lobby = 0x0058a260,
	.Bakisi = VA_COMPACT_BASE(0x00457178),
	.Hoven = VA_COMPACT_OFFSET(0x00457178, 0x00458cf8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00457178, 0x0044faf8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00457178, 0x0044d6b8),
	.Metropolis = VA_COMPACT_OFFSET(0x00457178, 0x0044c9f8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00457178, 0x0044a1f8),
	.CommandCenter = VA_COMPACT_OFFSET(0x00457178, 0x0044ae78),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00457178, 0x0044d6f8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00457178, 0x0044c9f8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00457178, 0x0044c378),
#else
	.Lobby = 0x005890f0,
	.Bakisi = VA_COMPACT_BASE(0x00456108),
	.Hoven = VA_COMPACT_OFFSET(0x00456108, 0x00457bc8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00456108, 0x0044e8c8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00456108, 0x0044c648),
	.Metropolis = VA_COMPACT_OFFSET(0x00456108, 0x0044b988),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00456108, 0x00449108),
	.CommandCenter = VA_COMPACT_OFFSET(0x00456108, 0x00449f48),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00456108, 0x0044c788),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00456108, 0x0044bac8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00456108, 0x0044b408),
#endif
};

VariableAddress_t vaDrawBillboardQuad = {
#if UYA_PAL

    .Lobby = 0,
    .Hoven = 0x0045dab0,
    .OutpostX12 = 0x004548b0,
    .KorgonOutpost = 0x00452470,
    .Metropolis = 0x004517b0,
    .BlackwaterCity = 0x0044efb0,
    .CommandCenter = 0x0044fad8,
    .BlackwaterDocks = 0x00452358,
    .AquatosSewers = 0x00451658,
    .MarcadiaPalace = 0x00450fd8,
#else
    .Lobby = 0,
    .Bakisi = 0x0045ae68,
    .Hoven = 0x0045c928,
    .OutpostX12 = 0x00453768,
    .KorgonOutpost = 0x004513a8,
    .Metropolis = 0x004506e8,
    .BlackwaterCity = 0x0044de68,
    .CommandCenter = 0x0044eb50,
    .BlackwaterDocks = 0x00451390,
    .AquatosSewers = 0x004506d0,
    .MarcadiaPalace = 0x00450010,
#endif
};

variableAddressCompact_t vaFastDrawQuadReal = {
#if UYA_PAL
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x0045a058),
	.Hoven = VA_COMPACT_OFFSET(0x0045a058, 0x0045bbd8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045a058, 0x004529d8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045a058, 0x00450598),
	.Metropolis = VA_COMPACT_OFFSET(0x0045a058, 0x0044f8d8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045a058, 0x0044d0d8),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045a058, 0x0044dd58),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045a058, 0x004505d8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045a058, 0x0044f8d8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045a058, 0x0044f258),
#else
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00458f88),
	.Hoven = VA_COMPACT_OFFSET(0x00458f88, 0x0045aa48),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00458f88, 0x00451888),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00458f88, 0x0044f4c8),
	.Metropolis = VA_COMPACT_OFFSET(0x00458f88, 0x0044e808),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00458f88, 0x0044bf88),
	.CommandCenter = VA_COMPACT_OFFSET(0x00458f88, 0x0044cdc8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00458f88, 0x0044f608),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00458f88, 0x0044e948),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00458f88, 0x0044e288),
#endif
};

variableAddressCompact_t vaViewContext = {
#if UYA_PAL
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00259900),
	.Hoven = VA_COMPACT_OFFSET(0x00259900, 0x00259a40),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00259900, 0x00259940),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00259900, 0x002597c0),
	.Metropolis = VA_COMPACT_OFFSET(0x00259900, 0x00259800),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00259900, 0x002597c0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00259900, 0x00259380),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00259900, 0x002594c0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00259900, 0x00259500),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00259900, 0x00259480),
#else
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00259a80),
	.Hoven = VA_COMPACT_OFFSET(0x00259a80, 0x00259bc0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00259a80, 0x00259ac0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00259a80, 0x00259940),
	.Metropolis = VA_COMPACT_OFFSET(0x00259a80, 0x00259980),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00259a80, 0x00259940),
	.CommandCenter = VA_COMPACT_OFFSET(0x00259a80, 0x00259500),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00259a80, 0x00259640),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00259a80, 0x00259680),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00259a80, 0x00259600),
#endif
};

variableAddressCompact_t vaSetScissor = {
#if UYA_PAL
	.Lobby = 0x005fd128,
	.Bakisi = VA_COMPACT_BASE(0x004cf870),
	.Hoven = VA_COMPACT_OFFSET(0x004cf870, 0x004d1988),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004cf870, 0x004c7260),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004cf870, 0x004c49f8),
	.Metropolis = VA_COMPACT_OFFSET(0x004cf870, 0x004c3d48),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004cf870, 0x004c15e0),
	.CommandCenter = VA_COMPACT_OFFSET(0x004cf870, 0x004c15d8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004cf870, 0x004c3e58),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004cf870, 0x004c3158),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004cf870, 0x004c2ad8),
#else
	.Lobby = 0x005fa990,
	.Bakisi = VA_COMPACT_BASE(0x004cd130),
	.Hoven = VA_COMPACT_OFFSET(0x004cd130, 0x004cf188),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004cd130, 0x004c4aa0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004cd130, 0x004c22b8),
	.Metropolis = VA_COMPACT_OFFSET(0x004cd130, 0x004c1608),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004cd130, 0x004bee20),
	.CommandCenter = VA_COMPACT_OFFSET(0x004cd130, 0x004befd8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004cd130, 0x004c1818),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004cd130, 0x004c0b58),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004cd130, 0x004c0498),
#endif
};

variableAddressCompact_t vaLoadPalToGs = {
#if UYA_PAL
	.Lobby = 0x00589f40,
	.Bakisi = VA_COMPACT_BASE(0x00456e58),
	.Hoven = VA_COMPACT_OFFSET(0x00456e58, 0x004589d8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00456e58, 0x0044f7d8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00456e58, 0x0044d398),
	.Metropolis = VA_COMPACT_OFFSET(0x00456e58, 0x0044c6d8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00456e58, 0x00449ed8),
	.CommandCenter = VA_COMPACT_OFFSET(0x00456e58, 0x0044ab58),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00456e58, 0x0044d3d8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00456e58, 0x0044c6d8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00456e58, 0x0044c058),
#else
	.Lobby = 0x00588dd0,
	.Bakisi = VA_COMPACT_BASE(0x00455de8),
	.Hoven = VA_COMPACT_OFFSET(0x00455de8, 0x004578a8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00455de8, 0x0044e6e8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00455de8, 0x0044c328),
	.Metropolis = VA_COMPACT_OFFSET(0x00455de8, 0x0044b668),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00455de8, 0x00448de8),
	.CommandCenter = VA_COMPACT_OFFSET(0x00455de8, 0x00449c28),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00455de8, 0x0044c468),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00455de8, 0x0044b7a8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00455de8, 0x0044b0e8),
#endif
};

variableAddressCompact_t vaLoadTexToGs = {
#if UYA_PAL
	.Lobby = 0x00589e08,
	.Bakisi = VA_COMPACT_BASE(0x00456d20),
	.Hoven = VA_COMPACT_OFFSET(0x00456d20, 0x004588a0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00456d20, 0x0044f6a0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00456d20, 0x0044d260),
	.Metropolis = VA_COMPACT_OFFSET(0x00456d20, 0x0044c5a0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00456d20, 0x00449da0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00456d20, 0x0044aa20),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00456d20, 0x0044d2a0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00456d20, 0x0044c5a0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00456d20, 0x0044bf20),
#else
	.Lobby = 0x00588c98,
	.Bakisi = VA_COMPACT_BASE(0x00455cb0),
	.Hoven = VA_COMPACT_OFFSET(0x00455cb0, 0x00457770),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00455cb0, 0x0044e5b0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00455cb0, 0x0044c1f0),
	.Metropolis = VA_COMPACT_OFFSET(0x00455cb0, 0x0044b530),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00455cb0, 0x00448cb0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00455cb0, 0x00449af0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00455cb0, 0x0044c330),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00455cb0, 0x0044b670),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00455cb0, 0x0044afb0),
#endif
};

variableAddressCompact_t vaConstructEffectTex = {
#if UYA_PAL
	.Lobby = 0x01841508,
	.Bakisi = VA_COMPACT_BASE(0x00456f10),
	.Hoven = VA_COMPACT_OFFSET(0x00456f10, 0x00458a90),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00456f10, 0x0044f890),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00456f10, 0x0044d450),
	.Metropolis = VA_COMPACT_OFFSET(0x00456f10, 0x0044c790),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00456f10, 0x00449f90),
	.CommandCenter = VA_COMPACT_OFFSET(0x00456f10, 0x0044ac10),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00456f10, 0x0044d490),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00456f10, 0x0044c790),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00456f10, 0x0044c110),
#else
	.Lobby = 0x00588e88,
	.Bakisi = VA_COMPACT_BASE(0x00455ea0),
	.Hoven = VA_COMPACT_OFFSET(0x00455ea0, 0x00457960),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00455ea0, 0x0044e7a0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00455ea0, 0x0044c3e0),
	.Metropolis = VA_COMPACT_OFFSET(0x00455ea0, 0x0044b720),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00455ea0, 0x00448ea0),
	.CommandCenter = VA_COMPACT_OFFSET(0x00455ea0, 0x00449ce0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00455ea0, 0x0044c520),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00455ea0, 0x0044b860),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00455ea0, 0x0044b1a0),
#endif
};

variableAddressCompact_t vaWorldSpaceToScreenSpace = {
#if UYA_PAL
	.Lobby = 0x00585fc0,
	.Bakisi = VA_COMPACT_BASE(0x00452ed8),
	.Hoven = VA_COMPACT_OFFSET(0x00452ed8, 0x00454a58),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00452ed8, 0x0044b858),
	.Metropolis = VA_COMPACT_OFFSET(0x00452ed8, 0x00448758),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00452ed8, 0x00445f58),
	.CommandCenter = VA_COMPACT_OFFSET(0x00452ed8, 0x00446bd8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00452ed8, 0x00449458),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00452ed8, 0x00448758),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00452ed8, 0x004480d8),
#else
	.Lobby = 0x00585250,
	.Bakisi = VA_COMPACT_BASE(0x00452268),
	.Hoven = VA_COMPACT_OFFSET(0x00452268, 0x00453d28),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00452268, 0x0044ab68),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00452268, 0x004487a8),
	.Metropolis = VA_COMPACT_OFFSET(0x00452268, 0x00447ae8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00452268, 0x00445268),
	.CommandCenter = VA_COMPACT_OFFSET(0x00452268, 0x004460a8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00452268, 0x004488e8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00452268, 0x00447c28),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00452268, 0x00447568),
#endif
};

variableAddressCompact_t vaSpawnPart_059 = {
#if UYA_PAL
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x004a0508),
	.Hoven = VA_COMPACT_OFFSET(0x004a0508, 0x004a2620),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004a0508, 0x00497ef8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004a0508, 0x00495690),
	.Metropolis = VA_COMPACT_OFFSET(0x004a0508, 0x004949e0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004a0508, 0x00492278),
	.CommandCenter = VA_COMPACT_OFFSET(0x004a0508, 0x00492270),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004a0508, 0x00494af0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004a0508, 0x00493df0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004a0508, 0x00493770),
#else
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x0049e150),
	.Hoven = VA_COMPACT_OFFSET(0x0049e150, 0x004a01a8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0049e150, 0x00495ac0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0049e150, 0x004932d8),
	.Metropolis = VA_COMPACT_OFFSET(0x0049e150, 0x00492628),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0049e150, 0x0048fe40),
	.CommandCenter = VA_COMPACT_OFFSET(0x0049e150, 0x0048fff8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0049e150, 0x00492838),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0049e150, 0x00491b78),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0049e150, 0x004914b8),
#endif
};
    
variableAddressCompact_t vaDeletePart = {
#if UYA_PAL
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00496c58),
	.Hoven = VA_COMPACT_OFFSET(0x00496c58, 0x00498d70),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00496c58, 0x0048e648),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00496c58, 0x0048bd18),
	.Metropolis = VA_COMPACT_OFFSET(0x00496c58, 0x0048b130),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00496c58, 0x004889c8),
	.CommandCenter = VA_COMPACT_OFFSET(0x00496c58, 0x004889c0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00496c58, 0x0048b240),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00496c58, 0x0048a540),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00496c58, 0x00489ec0),
#else
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00494a60),
	.Hoven = VA_COMPACT_OFFSET(0x00494a60, 0x00496ab8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00494a60, 0x0048c3d0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00494a60, 0x00489b20),
	.Metropolis = VA_COMPACT_OFFSET(0x00494a60, 0x00488f38),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00494a60, 0x00486750),
	.CommandCenter = VA_COMPACT_OFFSET(0x00494a60, 0x00486908),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00494a60, 0x00489148),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00494a60, 0x00488488),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00494a60, 0x00487dc8),
#endif
};

variableAddressCompact_t vaOcclusionAddr = {
#if UYA_PAL
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00248094),
	.Hoven = VA_COMPACT_OFFSET(0x00248094, 0x00248294),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00248094, 0x00248194),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00248094, 0x00248014),
	.Metropolis = VA_COMPACT_OFFSET(0x00248094, 0x00248094),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00248094, 0x00248014),
	.CommandCenter = VA_COMPACT_OFFSET(0x00248094, 0x00247c14),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00248094, 0x00247d14),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00248094, 0x00247d14),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00248094, 0x00247d14),
#else
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x00248214),
	.Hoven = VA_COMPACT_OFFSET(0x00248214, 0x00248414),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00248214, 0x00248314),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00248214, 0x00248194),
	.Metropolis = VA_COMPACT_OFFSET(0x00248214, 0x00248214),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00248214, 0x00248194),
	.CommandCenter = VA_COMPACT_OFFSET(0x00248214, 0x00247d94),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00248214, 0x00247e94),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00248214, 0x00247e94),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00248214, 0x00247e94),
#endif
};

variableAddressCompact_t vaDrawScreenOverlay = {
#if UYA_PAL
	.Lobby = 0x0058b1b8,
	.Bakisi = VA_COMPACT_BASE(0x004580d0),
	.Hoven = VA_COMPACT_OFFSET(0x004580d0, 0x00459c50),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004580d0, 0x00450a50),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004580d0, 0x0044e610),
	.Metropolis = VA_COMPACT_OFFSET(0x004580d0, 0x0044d950),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004580d0, 0x0044b150),
	.CommandCenter = VA_COMPACT_OFFSET(0x004580d0, 0x0044bdd0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004580d0, 0x0044e650),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004580d0, 0x0044d950),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004580d0, 0x0044d2d0),
#else
	.Lobby = 0x00589fe8,
	.Bakisi = VA_COMPACT_BASE(0x00457000),
	.Hoven = VA_COMPACT_OFFSET(0x00457000, 0x00458ac0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00457000, 0x0044f900),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00457000, 0x0044d540),
	.Metropolis = VA_COMPACT_OFFSET(0x00457000, 0x0044c880),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00457000, 0x0044a000),
	.CommandCenter = VA_COMPACT_OFFSET(0x00457000, 0x0044ae40),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00457000, 0x0044d680),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00457000, 0x0044c9c0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00457000, 0x0044c300),
#endif
};

VariableAddress_t vaRegisteredDrawCount = {
#if UYA_PAL
    .Lobby = 0,
    .Bakisi = 0,
    .Hoven = 0,
    .OutpostX12 = 0,
    .KorgonOutpost = 0,
    .Metropolis = 0,
    .BlackwaterCity = 0,
    .CommandCenter = 0,
    .BlackwaterDocks = 0,
    .AquatosSewers = 0,
    .MarcadiaPalace = 0,
#else
    .Lobby = 0,
    .Bakisi = 0x0024808c,
    .Hoven = 0,
    .OutpostX12 = 0,
    .KorgonOutpost = 0,
    .Metropolis = 0,
    .BlackwaterCity = 0,
    .CommandCenter = 0,
    .BlackwaterDocks = 0,
    .AquatosSewers = 0,
    .MarcadiaPalace = 0,
#endif
};

variableAddressCompact_t vaRegisteredDrawRoutine_FuncList = {
#if UYA_PAL
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x0025aa00),
	.Hoven = VA_COMPACT_OFFSET(0x0025aa00, 0x0025ab40),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0025aa00, 0x0025ac40),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0025aa00, 0x0025a8c0),
	.Metropolis = VA_COMPACT_OFFSET(0x0025aa00, 0x0025a900),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0025aa00, 0x0025a8c0),
	.CommandCenter = VA_COMPACT_OFFSET(0x0025aa00, 0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0025aa00, 0x0025a7c0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0025aa00, 0x0025a600),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0025aa00, 0x0025a580),
#else
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x0025ab80),
	.Hoven = VA_COMPACT_OFFSET(0x0025ab80, 0x0025acc0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0025ab80, 0x0025abc0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0025ab80, 0x0025aa40),
	.Metropolis = VA_COMPACT_OFFSET(0x0025ab80, 0x0025aa80),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0025ab80, 0x0025aa40),
	.CommandCenter = VA_COMPACT_OFFSET(0x0025ab80, 0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0025ab80, 0x0025a740),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0025ab80, 0x0025a780),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0025ab80, 0x0025a700),
#endif
};

variableAddressCompact_t vaRegisteredDrawRoutine_MobyList = {
#if UYA_PAL
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x0025ab00),
	.Hoven = VA_COMPACT_OFFSET(0x0025ab00, 0x0025ac40),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0025ab00, 0x0025ab40),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0025ab00, 0x0025a9c0),
	.Metropolis = VA_COMPACT_OFFSET(0x0025ab00, 0x0025aa00),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0025ab00, 0x0025a9c0),
	.CommandCenter = VA_COMPACT_OFFSET(0x0025ab00, 0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0025ab00, 0x0025a6c0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0025ab00, 0x0025a700),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0025ab00, 0x0025a680),
#else
	.Lobby = 0,
	.Bakisi = VA_COMPACT_BASE(0x0025ac80),
	.Hoven = VA_COMPACT_OFFSET(0x0025ac80, 0x0025adc0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0025ac80, 0x0025acc0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0025ac80, 0x0025ab40),
	.Metropolis = VA_COMPACT_OFFSET(0x0025ac80, 0x0025ab80),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0025ac80, 0x0025ab40),
	.CommandCenter = VA_COMPACT_OFFSET(0x0025ac80, 0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0025ac80, 0x0025a840),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0025ac80, 0x0025a880),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0025ac80, 0x0025a800),
#endif
};

variableAddressCompact_t vaSetupEffectTex = {
#if UYA_PAL
	.Lobby = 0x0058e3d8,
	.Bakisi = VA_COMPACT_BASE(0x0045b2f0),
	.Hoven = VA_COMPACT_OFFSET(0x0045b2f0, 0x0045ce70),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045b2f0, 0x00453c70),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045b2f0, 0x00451830),
	.Metropolis = VA_COMPACT_OFFSET(0x0045b2f0, 0x00450b70),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045b2f0, 0x0044e370),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045b2f0, 0x0044eff0),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045b2f0, 0x00451870),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045b2f0, 0x00450b70),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045b2f0, 0x004504f0),
#else
	.Lobby = 0x0058d208,
	.Bakisi = VA_COMPACT_BASE(0x0045a220),
	.Hoven = VA_COMPACT_OFFSET(0x0045a220, 0x0045bce0),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045a220, 0x00452b20),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045a220, 0x00450760),
	.Metropolis = VA_COMPACT_OFFSET(0x0045a220, 0x0044faa0),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045a220, 0x0044d220),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045a220, 0x0044e060),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045a220, 0x004508a0),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045a220, 0x0044fbe0),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045a220, 0x0044f520),
#endif
};

variableAddressCompact_t vaFastDrawStrip = {
#if UYA_PAL
	.Lobby = 0x0058ddc4,
	.Bakisi = VA_COMPACT_BASE(0x0045acdc),
	.Hoven = VA_COMPACT_OFFSET(0x0045acdc, 0x0045c85c),
	.OutpostX12 = VA_COMPACT_OFFSET(0x0045acdc, 0x0045365c),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x0045acdc, 0x0045121c),
	.Metropolis = VA_COMPACT_OFFSET(0x0045acdc, 0x0045055c),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x0045acdc, 0x0044dd5c),
	.CommandCenter = VA_COMPACT_OFFSET(0x0045acdc, 0x0044e9dc),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x0045acdc, 0x0045125c),
	.AquatosSewers = VA_COMPACT_OFFSET(0x0045acdc, 0x0045055c),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x0045acdc, 0x0044fedc),
#else
	.Lobby = 0x0058cbf4,
	.Bakisi = VA_COMPACT_BASE(0x00459c0c),
	.Hoven = VA_COMPACT_OFFSET(0x00459c0c, 0x0045b6cc),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00459c0c, 0x0045250c),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00459c0c, 0x0045014c),
	.Metropolis = VA_COMPACT_OFFSET(0x00459c0c, 0x0044f48c),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00459c0c, 0x0044cc0c),
	.CommandCenter = VA_COMPACT_OFFSET(0x00459c0c, 0x0044da4c),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00459c0c, 0x0045028c),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00459c0c, 0x0044f5cc),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00459c0c, 0x0044ef0c),
#endif
};

variableAddressCompact_t vaDrawStripInit = {
#if UYA_PAL
	.Lobby = 0x0058c940,
	.Bakisi = VA_COMPACT_BASE(0x00459858),
	.Hoven = VA_COMPACT_OFFSET(0x00459858, 0x0045b3d8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00459858, 0x004521d8),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00459858, 0x0044fd98),
	.Metropolis = VA_COMPACT_OFFSET(0x00459858, 0x0044f0d8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00459858, 0x0044c8d8),
	.CommandCenter = VA_COMPACT_OFFSET(0x00459858, 0x0044d558),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00459858, 0x0044fdd8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00459858, 0x0044f0d8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00459858, 0x0044ea58),
#else
	.Lobby = 0x0058b770,
	.Bakisi = VA_COMPACT_BASE(0x00458788),
	.Hoven = VA_COMPACT_OFFSET(0x00458788, 0x0045a248),
	.OutpostX12 = VA_COMPACT_OFFSET(0x00458788, 0x00451088),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x00458788, 0x0044ecc8),
	.Metropolis = VA_COMPACT_OFFSET(0x00458788, 0x0044e008),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x00458788, 0x0044b788),
	.CommandCenter = VA_COMPACT_OFFSET(0x00458788, 0x0044c5c8),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x00458788, 0x0044ee08),
	.AquatosSewers = VA_COMPACT_OFFSET(0x00458788, 0x0044e148),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x00458788, 0x0044da88),
#endif
};

variableAddressCompact_t vaVU1_addGSRegister = {
#if UYA_PAL
	.Lobby = 0x005fd068,
	.Bakisi = VA_COMPACT_BASE(0x004cf7b0),
	.Hoven = VA_COMPACT_OFFSET(0x004cf7b0, 0x004d18c8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004cf7b0, 0x004c71a0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004cf7b0, 0x004c4938),
	.Metropolis = VA_COMPACT_OFFSET(0x004cf7b0, 0x004c3c88),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004cf7b0, 0x004c1520),
	.CommandCenter = VA_COMPACT_OFFSET(0x004cf7b0, 0x004c1518),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004cf7b0, 0x004c3d98),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004cf7b0, 0x004c3098),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004cf7b0, 0x004c2a18),
#else
	.Lobby = 0x005fa8d0,
	.Bakisi = VA_COMPACT_BASE(0x004cd070),
	.Hoven = VA_COMPACT_OFFSET(0x004cd070, 0x004cf0c8),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004cd070, 0x004c49e0),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004cd070, 0x004c21f8),
	.Metropolis = VA_COMPACT_OFFSET(0x004cd070, 0x004c1548),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004cd070, 0x004bed60),
	.CommandCenter = VA_COMPACT_OFFSET(0x004cd070, 0x004bef18),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004cd070, 0x004c1758),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004cd070, 0x004c0a98),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004cd070, 0x004c03d8),
#endif
};

variableAddressCompact_t vaWorldSpaceToMapSpaceFromPosition = {
#if UYA_PAL
	.Lobby = 0x005dc338,
	.Bakisi = VA_COMPACT_BASE(0x004aea20),
	.Hoven = VA_COMPACT_OFFSET(0x004aea20, 0x004b0b38),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004aea20, 0x004a6410),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004aea20, 0x004a3ba8),
	.Metropolis = VA_COMPACT_OFFSET(0x004aea20, 0x004a2ef8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004aea20, 0x004a0790),
	.CommandCenter = VA_COMPACT_OFFSET(0x004aea20, 0x004a0788),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004aea20, 0x004a3008),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004aea20, 0x004a2308),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004aea20, 0x004a1c88),
#else
	.Lobby = 0x005d9d90,
	.Bakisi = VA_COMPACT_BASE(0x004ac4d0),
	.Hoven = VA_COMPACT_OFFSET(0x004ac4d0, 0x004ae528),
	.OutpostX12 = VA_COMPACT_OFFSET(0x004ac4d0, 0x004a3e40),
	.KorgonOutpost = VA_COMPACT_OFFSET(0x004ac4d0, 0x004a1658),
	.Metropolis = VA_COMPACT_OFFSET(0x004ac4d0, 0x004a09a8),
	.BlackwaterCity = VA_COMPACT_OFFSET(0x004ac4d0, 0x0049e1c0),
	.CommandCenter = VA_COMPACT_OFFSET(0x004ac4d0, 0x0049e378),
	.BlackwaterDocks = VA_COMPACT_OFFSET(0x004ac4d0, 0x004a0bb8),
	.AquatosSewers = VA_COMPACT_OFFSET(0x004ac4d0, 0x0049fef8),
	.MarcadiaPalace = VA_COMPACT_OFFSET(0x004ac4d0, 0x0049f838),
#endif
};

//--------------------------------------------------------
int gfxScreenSpaceText(float x, float y, float scaleX, float scaleY, u32 color, const char * string, int length, int alignment, int font)
{
    gfxSetFont(font);
    // float x, float y, float scaleX, float scaleY, float shadowX, float shadowY, u32 color, const char* string, u64 length, u64 alignment, int bold, u32 shadowColor
    internal_drawFunc(x, y, scaleX, scaleY, 1, 1, color, string, length, alignment, 1, 0x80000000);
    return x + gfxGetFontWidth(string, length, scaleX);
}

//--------------------------------------------------------
void gfxScreenSpaceQuad(RECT * rect, u32 colorTL, u32 colorTR, u32 colorBL, u32 colorBR)
{
    // crop (xOff, yOff, width, height)
    float arg2[4] = {
        0, 0, 1, 1
    };
    u32 buffer[25];

    float centerX = (rect->TopLeft[0] + rect->BottomRight[0]) * 0.5;
    float centerY = (rect->TopLeft[1] + rect->BottomRight[1]) * 0.5;
    float width = rect->BottomRight[0] - rect->TopLeft[0];
    float height = rect->BottomRight[1] - rect->TopLeft[1];

    buffer[0] = 1;
    buffer[1] = 0;
#if UYA_PAL
    buffer[2] = 0x00245D08;
#else
    buffer[2] = 0x00245E88;
#endif
    buffer[3] = 0x00009E0D;
    buffer[4] = *(u32*)(&centerX);
    buffer[5] = *(u32*)(&centerY);
    buffer[6] = *(u32*)(&width);
    buffer[7] = *(u32*)(&height);
    buffer[8] = 0;
    buffer[9] = 0;
    buffer[10] = 0x40000000;
    buffer[11] = 0;
    buffer[12] = 0;
    buffer[13] = 0;
    buffer[14] = colorTL;
    buffer[15] = colorTR;
    buffer[16] = colorBL;
    buffer[17] = colorBR;
    buffer[18] = 0;
    buffer[19] = 10;
    buffer[20] = 0; //0x002B5960;
    buffer[21] = 0;
    buffer[22] = 0;
    buffer[23] = 0;
    buffer[24] = 0;

    internal_drawBox(buffer, arg2);
}

//--------------------------------------------------------
void gfxScreenSpaceBox(float x, float y, float w, float h, u32 color)
{
    // crop (xOff, yOff, width, height)
    float arg2[4] = {
        0, 0, 1, 1
    };
    u32 buffer[25];

    float centerX = x + w*0.5;
    float centerY = y + h*0.5;

    buffer[0] = 1;
    buffer[1] = 0;
#if UYA_PAL
    buffer[2] = 0x00245D08;
#else
    buffer[2] = 0x00245E88;
#endif
    buffer[3] = 0x00009E0D;
    buffer[4] = *(u32*)(&centerX);
    buffer[5] = *(u32*)(&centerY);
    buffer[6] = *(u32*)(&w);
    buffer[7] = *(u32*)(&h);
    buffer[8] = 0;
    buffer[9] = 0;
    buffer[10] = 0x40000000;
    buffer[11] = 0;
    buffer[12] = 0;
    buffer[13] = 0;
    buffer[14] = color;
    buffer[15] = color;
    buffer[16] = color;
    buffer[17] = color;
    buffer[18] = 0;
    buffer[19] = 10;
    buffer[20] = 0; //0x002B5960;
    buffer[21] = 0;
    buffer[22] = 0;
    buffer[23] = 0;
    buffer[24] = 0;

    internal_drawBox(buffer, arg2);
}

void gfxPixelSpaceBox(float x, float y, float w, float h, u32 color)
{
    x /= SCREEN_WIDTH;
    y /= SCREEN_HEIGHT;
    w /= SCREEN_WIDTH;
    h /= SCREEN_HEIGHT;
    
    gfxScreenSpaceBox(x, y, w, h, color);
}

int gfxGetIsProgressiveScan(void)
{
    return IS_PROGRESSIVE_SCAN;
}

void gfxSetIsProgressiveScan(int on)
{
    IS_PROGRESSIVE_SCAN = on;
}

void gfxOcclusion(int OnOff)
{
    // int OnOff = (OnOff == 1) ? 2 : OnOff;
    *(u32*)GetAddress(&vaOcclusionAddr) = OnOff;
}

ViewContext* gfxViewContext(void)
{
    return VIEW_CONTEXT;
}

PartInstance_t * gfxSpawnParticle(VECTOR position, u32 texId, u32 color, char opacity, float rotation)
{
	return internal_SpawnPart_059(position, color, opacity, texId, 0, 2, 0, 0, rotation);
}

void gfxHelperAlign(float* pX, float* pY, float w, float h, enum TextAlign alignment)
{
  float x = 0, y = 0;
	if (pX) x = *pX;
	if (pY) y = *pY;

	switch (alignment) {
		case TEXT_ALIGN_TOPLEFT: break;
		case TEXT_ALIGN_TOPCENTER: x -= w * 0.5; break;
		case TEXT_ALIGN_TOPRIGHT: x -= w; break;
		case TEXT_ALIGN_MIDDLELEFT: y -= h * 0.5; break;
		case TEXT_ALIGN_MIDDLECENTER: x -= w * 0.5; y -= h * 0.5; break;
		case TEXT_ALIGN_MIDDLERIGHT: x -= w; y -= h * 0.5; break;
		case TEXT_ALIGN_BOTTOMLEFT: y -= h; break;
		case TEXT_ALIGN_BOTTOMCENTER: x -= w * 0.5; y -= h; break;
		case TEXT_ALIGN_BOTTOMRIGHT: x -= w; y -= h; break;
	}
	if (pX) *pX = x;
	if (pY) *pY = y;
}

int gfxIsInView(Player *player, VECTOR position)
{
    int output = 0;
    asm __volatile__ (
        "addiu      $sp, $sp, -0x40     \n"
        "sq         $ra, 0x00($sp)      \n"
        "sq         $s0, 0x10($sp)      \n"
        "sq         $s1, 0x20($sp)      \n"
        "swc1       $f20, 0x30($sp)     \n"

        // check we're facing the position
        "vmaxw.xyzw $vf6, $vf0, $vf0w   \n"
        "lqc2       $vf2, 0x00(%0)  \n"
        "lqc2       $vf1, 0x00(%2)      \n"
        "vsub.xyz   $vf1, $vf1, $vf2    \n"
        "vmul.xyzw  $vf2, $vf1, $vf1    \n"
        "vadday.x   ACC, $vf2, $vf2y    \n"
        "vmaddz.x   $vf2, $vf6, $vf2z   \n"
        "vrsqrt     Q, $vf0w, $vf2x     \n"
        "vwaitq                         \n"
        "vmulq.xyz  $vf1, $vf1, Q       \n"
        "lqc2       $vf3, 0x00(%1)  \n"
        "li.s       $f0, 0.0            \n"
        "vmul.xyzw  $vf1, $vf3, $vf1    \n"
        "vadday.x   ACC, $vf1, $vf1y    \n"
        "vmaddz.x   $vf1, $vf6, $vf1z   \n"
        "qmfc2.I    $v0, $vf1           \n"
        "mtc1       $v0, $f1            \n"
        "nop                            \n"
        "c.lt.s     $f1, $f0            \n"
        "nop                            \n"
        "bc1t       fail                \n"
        "li         %3, 1               \n"
        "b          exit                \n"

        "fail:                          \n"
        "li         %3, 0               \n"

        "exit:                          \n"
        "lq         $ra, 0x00($sp)      \n"
        "lq         $s0, 0x10($sp)      \n"
        "lq         $s1, 0x20($sp)      \n"
        "lwc1       $f20, 0x30($sp)     \n"
        "addiu      $sp, $sp, 0x40      \n"
        : : "r" (&player->camera->uMtx.v0), "r" (&player->camera->pos), "r" (position), "r" (output)
    );
    return output;
}

/*
 * NAME : gfxWorldSpaceToScreenSpace
 * DESCRIPTION : Project a visible world position into screen pixels.
 * NOTES : Use the render camera, matching the native projection routine.
 * ARGS : position: world position; x, y: output pixel coordinates.
 * RETURN : One when the point is in front and within the screen margin.
 * AUTHOR : Troy "Metroynome" Pruitt
 */
int gfxWorldSpaceToScreenSpace(VECTOR position, int * x, int * y)
{
	Camera_t* camera;
	VECTOR screenPos;
	float dx, dz, dy, depth;
	float screenX, screenY;
	if (!position || !x || !y || !isInGame() || !GetAddress(&vaWorldSpaceToScreenSpace))
		return 0;
	camera = cameraGetCamera();
	if (!camera)
		return 0;

	// Native projection uses fMtx and (position - render camera position).
	// Its homogeneous W is negative in front; do not bias it by world height.
	dx = position[0] - camera->pos[0];
	dz = position[1] - camera->pos[1];
	dy = position[2] - camera->pos[2];
	depth = dx * camera->fMtx.v0[3] + dz * camera->fMtx.v1[3] + dy * camera->fMtx.v2[3];
	if (!(depth < -0.00001f))
		return 0;

	internal_WorldSpaceToScreenSpace(&screenPos, position);
	screenX = (screenPos[0] - SCREEN->ofs_x) * 0.0625f;
	screenY = (screenPos[1] - SCREEN->ofs_y) * 0.0625f;
	// Check floats before converting, including invalid projection results.
	if (!(screenX >= -64 && screenX <= SCREEN->lim_x + 64) ||
		!(screenY >= -64 && screenY <= SCREEN->lim_y + 64))
		return 0;
	*x = (int)screenX;
	*y = (int)screenY;
	return 1;
}

void gfxHelperDrawSprite_WS(VECTOR worldPosition, float w, float h, int texId, u32 color, enum TextAlign alignment)
{
	if (!isInGame())
		return;

	int x, y;
	if(gfxWorldSpaceToScreenSpace(worldPosition, &x, &y)) {
		float fx = x, fy = y;
		gfxHelperAlign(&fx, &fy, w, h, alignment);
		gfxSetupGifPaging(0);
		gfxDrawSprite(fx, fy, w, h, 0, 0, 32, 32, color, gfxGetFrameTex(texId));
        // gfxDrawEffect(fx, fy, w , h, 63, 63, gfxGetEffectTex(0x20), 0xfffff3, color, 1, 0);
        gfxDoGifPaging();
	}
}

//------------------------------------------------------------------------------
void gfxHelperDrawTextWindow(float x, float y, float width, float height, float textOffsetX, float textOffsetY, float scale, u32 color, char* str, int length, enum TextAlign alignment, enum FontWindowFlags flags)
{
  if (alignment >= TEXT_ALIGN_MIDDLELEFT && alignment <= TEXT_ALIGN_MIDDLERIGHT)
    flags |= FONT_WINDOW_FLAGS_V_ALIGN_CENTER;
  if ((alignment % 3) == 1)
    flags |= FONT_WINDOW_FLAGS_H_ALIGN_CENTER;

  struct FontWindow fontWindow = {
    .windowLeft = x,
    .windowRight = x + width,
    .windowTop = y,
    .windowBottom = y + height,
    .textX = x + textOffsetX,
    .textY = y + textOffsetY,
    .maxWidth = 0,
    .maxHeight = 0,
    .lineSpacing = 16 * scale,
    .flags = flags,
    //.subPixelX = (short)((x + textOffsetX)*2) % 2,
    //.subPixelY = (short)((y + textOffsetY)*2) % 2,
    .shadowOffsetX = 1,
    .shadowOffsetY = 1
  };

  if ((flags & FONT_WINDOW_FLAGS_V_ALIGN_CENTER)) {
    fontWindow.windowTop = y - height*0.5;
    fontWindow.windowBottom = y + height*0.5;
  }

  if ((flags & FONT_WINDOW_FLAGS_H_ALIGN_CENTER)) {
    fontWindow.windowLeft = x - width*0.5;
    fontWindow.windowRight = x + width*0.5;
  }

  // draw
  gfxScreenSpaceTextWindow(&fontWindow, scale, scale, color, str, length, 0x80000000);
}

void gfxDrawHUDIcon(int spriteId, float x, float y, float scale, u64 color)
{
    gfxSetupGifPaging(0);
    u64 getSprite = gfxGetFrameTex(spriteId);
    gfxDrawSprite(x,   y,   scale, scale, 0, 0, 32, 32, color, getSprite);
    gfxDoGifPaging();
}

Moby *gfxGetRegisteredDrawMobyList(void)
{
    return REGISTERED_DRAW_MOBIES;
}

void *gfxGetRegisteredDrawCalbackList(void)
{
    return REGISTERED_DRAW_FUNCTIONS;
}

int gfxGetRegisteredDrawCount(void)
{
    return REGISTERED_DRAW_COUNT;
}

void gfxMapSpaceFromMoby(Moby *pMoby, float *output_x, float *output_y)
{
    gfxWStoMapSpace(pMoby->position, output_x, output_y);
}

void gfxGetMapSpaceFromMobyIndex(int mobyIndex, float *output_x, float *output_y)
{
    gfxMapSpaceFromMoby(&((Moby*)mobyListGetStart())[mobyIndex], output_x, output_y);
}

/*
 * NAME : gfxDrawShadowPass
 * DESCRIPTION : Insert custom shadow commands at the native shadow marker.
 * NOTES : The main command chain skips the added shadow subchain.
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
static void gfxDrawShadowPass(void)
{
	u32** buffer = (u32**)GetAddress(&vaShadowBuffer);
	u32* before = *buffer;
	u32* marker;
	u32* nativeReturn;
	u32* skip;
	u32* start;
	u32* tail;

	((void (*)(void))GetAddress(&vaShadowProcess))();
	marker = *(u32**)GetAddress(&vaShadowMarker);
	if (!shadowDrawCallback || !marker)
		return;
	nativeReturn = *buffer != before ? *buffer - 4 : NULL;
	skip = *buffer;
	*buffer += 4;
	start = *buffer;
	shadowDrawCallback();
	tail = *buffer;
	tail[0] = 0x20000000;
	tail[1] = (u32)(marker + 4);
	tail[2] = tail[3] = 0;
	*buffer = tail + 4;
	skip[0] = 0x20000000;
	skip[1] = (u32)*buffer;
	skip[2] = skip[3] = 0;
	if (nativeReturn) {
		nativeReturn[1] = (u32)start;
	} else {
		marker[0] = 0x20000000;
		marker[1] = (u32)start;
		marker[2] = marker[3] = 0;
	}
}

/*
 * NAME : gfxRegisterShadowDrawFunction
 * DESCRIPTION : Set a callback for the native world-shadow stage.
 * NOTES : One callback is supported. Pass NULL before unloading its owner.
 * ARGS : callback, or NULL to restore the native call.
 * RETURN : Nonzero when the native callsite is available and compatible.
 * AUTHOR : Troy "Metroynome" Pruitt
 */
int gfxRegisterShadowDrawFunction(void (*callback)(void))
{
	u32 address = GetAddress(&vaShadowProcessHook);
	u32 process = GetAddress(&vaShadowProcess);
	u32 original = 0x0c000000 | (process >> 2);
	u32 replacement = 0x0c000000 | ((u32)&gfxDrawShadowPass >> 2);
	if (!address || !process) {
		shadowDrawCallback = NULL;
		return 0;
	}
	if (*(u32*)address != original && *(u32*)address != replacement)
		return 0;
	shadowDrawCallback = callback;
	if (*(u32*)address != (callback ? replacement : original))
		*(u32*)address = callback ? replacement : original;
	return 1;
}


/*
 * NAME : gfxDrawShadowCapPolygon
 * DESCRIPTION : Clip a cap on the CPU and submit it directly to the GS.
 * NOTES : Leaves the VU1 program and draw-context cache untouched.
 * ARGS : Convex world-space boundary and count.
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
static void gfxDrawShadowCapPolygon(const VECTOR* points, int count)
{
	Camera_t* camera = cameraGetCamera();
	ViewContext* view = VIEW_CONTEXT;
	VECTOR clip[GFX_SHADOW_POLYGON_MAX_POINTS + 8];
	const VECTOR* matrix;
	u32* packet;
	u32** buffer;
	u64* registers;
	int i, component, axis;
	if (!camera || !view || count < 3 || count > GFX_SHADOW_POLYGON_MAX_POINTS + 2)
		return;
	matrix = (const VECTOR*)&camera->hMtx;
	for (i = 0; i < count; ++i) {
		for (component = 0; component < 4; ++component) {
			float value = matrix[3][component];
			for (axis = 0; axis < 3; ++axis)
				value += 1024.0f * matrix[axis][component] * (points[i][axis] - camera->pos[axis]);
			clip[i][component] = value;
		}
	}
	count = ((int (*)(VECTOR*, int))GetAddress(&vaShadowClipPolygon))(clip, count);
	if (count < 3 || count > GFX_SHADOW_POLYGON_MAX_POINTS + 8)
		return;
	for (i = 0; i < count; ++i)
		if (!(clip[i][3] > 0.000001f))
			return;
	gfxAddRegister(0x4c, ((u64)0x00ffffff << 32) | (*(u32*)SHADOW_FRAME >> 13) | 0x80000);
	gfxAddRegister(0x47, 0x51001);
	gfxAddRegister(0x42, 0x8000000044);
	buffer = (u32**)GetAddress(&vaShadowBuffer);
	packet = *buffer;
	packet[0] = 0x10000000 | (count + 3);
	packet[1] = 0;
	packet[2] = 0x13000000;
	packet[3] = 0x50000000 | (count + 3);
	packet[4] = 0x8000 | (count + 2);
	packet[5] = 0x10000000;
	packet[6] = 0x0e;
	packet[7] = 0;
	registers = (u64*)(packet + 8);
	registers[0] = 0x145; // Untextured triangle fan, alpha blending, context 1.
	registers[1] = 0x00; // PRIM
	registers[2] = ((u64)0x3f800000 << 32) | *(u32*)SHADOW_NEGATIVE_MASK;
	registers[3] = 0x01; // RGBAQ
	for (i = 0; i < count; ++i) {
		union { float value; u32 bits; } x, y;
		float inverseW = 1.0f / clip[i][3];
		float z = clip[i][2] * view->ihmgScale[2] * inverseW + view->hvdf[2];
		x.value = clip[i][0] * view->ihmgScale[0] * inverseW + view->hvdf[0] +
			*(short*)SHADOW_VIEWPORT * 0.5f - 2048.0f + 786431.5f;
		y.value = clip[i][1] * view->ihmgScale[1] * inverseW + view->hvdf[1] +
			*(short*)(SHADOW_VIEWPORT + 2) * 0.5f - 2048.0f + 786431.5f;
		if (z < 0)
			z = 0;
		else if (z > 16777215.0f)
			z = 16777215.0f;
		registers[4 + i * 2] = (x.bits & 0xffff) | ((u64)(y.bits & 0xffff) << 16) | ((u64)(u32)z << 32);
		registers[5 + i * 2] = 0x05; // XYZ2
	}
	*buffer = packet + (count + 4) * 4;
}

/*
 * NAME : gfxDrawShadowCaps
 * DESCRIPTION : Close finite volume ends and the camera near-plane intersection.
 * NOTES : Includes end-face edges, which the native side-only cap omits.
 * ARGS : Boundary, count, axis, center, half-depth and frustum flags.
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
static void gfxDrawShadowCaps(const VECTOR* points, int count, VECTOR normal, float center, float halfDepth, u32 flags)
{
	Camera_t* camera = cameraGetCamera();
	VECTOR ends[2][GFX_SHADOW_POLYGON_MAX_POINTS];
	VECTOR cut[GFX_SHADOW_POLYGON_MAX_POINTS + 2];
	float angles[GFX_SHADOW_POLYGON_MAX_POINTS + 2];
	VECTOR nearNormal, midpoint = {0, 0, 0, 1}, right, up;
	float planeOffset, length, height;
	const VECTOR* matrix;
	int row, i, j, component, cutCount = 0;
	if (!camera)
		return;
	for (row = 0; row < 2; ++row) {
		float plane = center + (row ? -halfDepth : halfDepth);
		for (i = 0; i < count; ++i) {
			float offset = plane - vector_innerproduct_unscaled(points[i], normal);
			for (component = 0; component < 3; ++component)
				ends[row][i][component] = points[i][component] + normal[component] * offset;
			ends[row][i][3] = 1;
		}
	}
	height = vector_innerproduct_unscaled(camera->pos, normal);
	if (height > center + halfDepth)
		gfxDrawShadowCapPolygon(ends[0], count);
	else if (height < center - halfDepth)
		gfxDrawShadowCapPolygon(ends[1], count);
	if (!(flags & 0x20))
		return;
	// Match the native transform: 1024 * hMtx * (point - camera) + translation.
	matrix = (const VECTOR*)&camera->hMtx;
	for (component = 0; component < 3; ++component)
		nearNormal[component] = 1024.0f * (matrix[component][2] + matrix[component][3]);
	nearNormal[3] = 0;
	length = vector_length(nearNormal);
	if (!(length > 0.0001f))
		return;
	vector_scale(nearNormal, nearNormal, 1.0f / length);
	planeOffset = (matrix[3][2] + matrix[3][3]) / length;
	// Intersect all prism edges, including both finite end faces.
	for (i = 0; i < count; ++i) {
		for (row = 0; row < 3; ++row) {
			const float* a = ends[row == 2 ? 0 : row][i];
			const float* b = row == 2 ? ends[1][i] : ends[row][(i + 1) % count];
			VECTOR delta, point;
			float da, db, t;
			vector_subtract(delta, a, camera->pos);
			da = vector_innerproduct_unscaled(delta, nearNormal) + planeOffset;
			vector_subtract(delta, b, camera->pos);
			db = vector_innerproduct_unscaled(delta, nearNormal) + planeOffset;
			if ((da < 0 && db < 0) || (da > 0 && db > 0) || fabsf(da - db) < 0.000001f)
				continue;
			t = da / (da - db);
			for (component = 0; component < 3; ++component)
				point[component] = a[component] + (b[component] - a[component]) * t;
			point[3] = 1;
			for (j = 0; j < cutCount; ++j) {
				vector_subtract(delta, point, cut[j]);
				if (vector_innerproduct_unscaled(delta, delta) < 0.000001f)
					break;
			}
			if (j < cutCount)
				continue;
			if (cutCount >= GFX_SHADOW_POLYGON_MAX_POINTS + 2)
				return;
			vector_copy(cut[cutCount++], point);
		}
	}
	if (cutCount < 3)
		return;
	for (i = 0; i < cutCount; ++i)
		for (component = 0; component < 3; ++component)
			midpoint[component] += cut[i][component] / cutCount;
	vector_subtract(right, cut[0], midpoint);
	vector_normalize(right, right);
	vector_outerproduct(up, nearNormal, right);
	for (i = 0; i < cutCount; ++i) {
		VECTOR delta;
		vector_subtract(delta, cut[i], midpoint);
		angles[i] = atan2f(vector_innerproduct_unscaled(delta, up), vector_innerproduct_unscaled(delta, right));
	}
	for (i = 1; i < cutCount; ++i) {
		VECTOR point;
		float angle = angles[i];
		vector_copy(point, cut[i]);
		for (j = i; j > 0 && angles[j - 1] > angle; --j) {
			angles[j] = angles[j - 1];
			vector_copy(cut[j], cut[j - 1]);
		}
		angles[j] = angle;
		vector_copy(cut[j], point);
	}
	// Keep the cut face just inside the view so the strip clipper retains it.
	for (i = 0; i < cutCount; ++i)
		for (component = 0; component < 3; ++component)
			cut[i][component] += nearNormal[component] * 0.001f;
	gfxDrawShadowCapPolygon(cut, cutCount);
}

/*
 * NAME : gfxDrawShadowPolygon
 * DESCRIPTION : Tint scene surfaces inside a projected polygon using native shadow stencils.
 * NOTES : Call from a shadow-stage callback. Points describe a convex, ordered boundary.
 * ARGS : points, count, projection direction, half-depth and RGBA color (alpha 0-128).
 * RETURN : Nonzero when the projection was submitted.
 * AUTHOR : Troy "Metroynome" Pruitt
 */
int gfxDrawShadowPolygon(const VECTOR* points, int count, VECTOR direction, float halfDepth, u32 color)
{
	VECTOR normal, plane0, plane1, extrusion;
	VECTOR* scratch = (VECTOR*)0x70000000;
	float area = 0, center = 0;
	int i, component;
	u32 flags;
	void (*drawVolume)(int, u32);
	u32 alpha = color >> 24;
	u32** buffer;
	u32* packet;
	u32* volumePacket;
	u32* end;
	u32* vertexCount;
	int positive, negative;
	float length;
	if (!isInGame() || !points || count < 3 || count > GFX_SHADOW_POLYGON_MAX_POINTS ||
		!(halfDepth > 0) || !(color >> 24))
		return 0;
	length = vector_length(direction);
	if (!(length > 0.0001f))
		return 0;
	vector_scale(normal, direction, 1.0f / length);
	for (i = 0; i < count; ++i) {
		VECTOR a, b, cross;
		vector_subtract(a, points[i], points[0]);
		vector_subtract(b, points[(i + 1) % count], points[0]);
		vector_outerproduct(cross, a, b);
		area += vector_innerproduct_unscaled(cross, normal);
		center += vector_innerproduct_unscaled(points[i], normal);
	}
	if (!(fabsf(area) > 0.0001f))
		return 0;
	center /= count;
	buffer = (u32**)GetAddress(&vaShadowBuffer);
	if (!buffer)
		return 0;
	vertexCount = (u32*)GetAddress(&vaShadowVertexCount);
	positive = *(u8*)SHADOW_CULL_FLIP ? 2 : 1;
	negative = *(u8*)SHADOW_CULL_FLIP ? 1 : 2;

	// The native shadow stage protects RGB before clearing its alpha stencil.
	// FX callbacks may arrive with ordinary framebuffer writes enabled.
	gfxAddRegister(0x4c, ((u64)0x00ffffff << 32) | (*(u32*)SHADOW_FRAME >> 13) | 0x80000);
	((void (*)(void))GetAddress(&vaShadowClear))();
	packet = *buffer;
	packet[0] = 0x30000007;
	packet[1] = SHADOW_VU_PROGRAM;
	packet[2] = 0x13000000;
	packet[3] = 0x50000007;
	packet[4] = 0x30000003;
	packet[5] = GetAddress(&vaShadowPacketB);
	packet[6] = 0x13000000;
	packet[7] = 0x50000003;
	// Keep both DMA reference packets intact, then reserve the volume count tag.
	volumePacket = packet + 8;
	*buffer = packet + 12;
	// The view offsets immediately precede the native shadow vertex count.
	((float*)vertexCount)[-4] = *(short*)SHADOW_VIEWPORT * 0.5f - 2048.0f;
	((float*)vertexCount)[-3] = *(short*)(SHADOW_VIEWPORT + 2) * 0.5f - 2048.0f;
	((void (*)(float, VECTOR))GetAddress(&vaShadowSetup))(1000.0f, normal);
	vector_copy(plane0, normal);
	vector_copy(plane1, normal);
	plane0[3] = -center - halfDepth;
	plane1[3] = -center + halfDepth;
	vector_scale(extrusion, normal, -1000.0f);
	// The upper/lower volume pairs use a clockwise boundary around the plane normal.
	for (i = 0; i <= count; ++i) {
		int index = area > 0 ? (count - i) % count : i % count;
		for (component = 0; component < 3; ++component) {
			scratch[i * 2][component] = points[index][component];
			scratch[i * 2 + 1][component] = points[index][component] + extrusion[component];
		}
		scratch[i * 2][3] = scratch[i * 2 + 1][3] = 1;
	}
	*vertexCount = count + 1;
	((void (*)(VECTOR, VECTOR))GetAddress(&vaShadowProject))(plane0, plane1);
	flags = ((u32 (*)(VECTOR*, int))GetAddress(&vaShadowTransform))(scratch, count + 1);
	drawVolume = (void (*)(int, u32))GetAddress(flags ? &vaShadowVolume : &vaShadowVolumeUnclipped);
	drawVolume(positive, *(u32*)SHADOW_POSITIVE_MASK);
	drawVolume(negative, *(u32*)SHADOW_NEGATIVE_MASK);
	end = *buffer;
	volumePacket[0] = 0x10000000 | ((end - volumePacket) / 4 - 1);
	volumePacket[1] = 0;
	volumePacket[2] = 0;
	volumePacket[3] = 0x50000000 | ((end - volumePacket) / 4 - 1);
	gfxDrawShadowCaps(points, count, normal, center, halfDepth, flags);
	gfxAddRegister(0x4c, (*(u32*)SHADOW_FRAME >> 13) | 0x80000);
	gfxAddRegister(0x42, ((u64)(alpha > 128 ? 128 : alpha) << 32) | 0x64);
	((void (*)(u64))GetAddress(&vaShadowFill))(color & 0x00ffffff);
	gfxAddRegister(0x47, 0x5360b);
	gfxAddRegister(0x42, 0x8000000044);
	return 1;
}
