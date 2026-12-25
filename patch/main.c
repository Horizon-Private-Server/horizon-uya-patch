/***************************************************
 * FILENAME :		main.c
 * DESCRIPTION :
 * 		Manages and applies all UYA patches.
 * NOTES :
 * 		Each offset is determined per game region.
 * 		This is to ensure compatibility between versions of UYA PAL/NTSC.
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */

#include <tamtypes.h>
#include <libuya/string.h>
#include <libuya/stdlib.h>
#include <libuya/random.h>
#include <libuya/game.h>
#include <libuya/gamesettings.h>
#include <libuya/pad.h>
#include <libuya/stdio.h>
#include <libuya/uya.h>
#include <libuya/math3d.h>
#include <libuya/ui.h>
#include <libuya/graphics.h>
#include <libuya/time.h>
#include <libuya/collision.h>
#include <libuya/net.h>
#include <libuya/interop.h>
#include <libuya/utils.h>
#include <libuya/player.h>
#include <libuya/map.h>
#include <libuya/moby.h>
#include <libuya/guber.h>
#include <libuya/music.h>
#include <libuya/team.h>
#include <libuya/hud.h>
#include "module.h"
#include "messageid.h"
#include "config.h"
#include "interop/patch.h"
#include "interop/playersync.h"
#include "include/config.h"
#include "include/cheats.h"
#include "include/exception_protocol.h"

#define GLOBAL_GAME_MODULES_START							((GameModule*)0x000cf000)
#define EXCEPTION_HANDLER									(0x000c8000)
#define GAME_UPDATE_SENDRATE								(5 * TIME_SECOND)
#define NW_PLAYER_STRIDE (0xc70)

#if UYA_PAL
#define STAGING_START_BUTTON_STATE							(*(short*)0x006c2d80)
#define RANK_TABLE                              			((u32)0x001a6a64)
#define UI_PTR_FUNC_CREATE_GAME								(0x0047cfec)
#define UI_PTR_FUNC_ADVANCED_OPTIONS						(0x0047d124)
#define UI_PTR_FUNC_STAGING									(0x0047e9ac)
#define UI_PTR_FUNC_GAME_DETAILS (0x0047d86c)
// #define UI_PTR_FUNC_BUDDIES									(0x0047c834)
// #define UI_PTR_FUNC_PLAYER_DETAILS							(0x0047e44c)
// #define UI_PTR_FUNC_STATS									(0x0047eab4)
#define UI_PTR_FUNC_KEYBOARD								(0x0047dbac)
#define STAGING_JALR_HEADSET_SET_COLOR						(0x006c234c)
#define nwVoiceUpdateFunc									(0x0019c2c0)
#define NW_PLAYER_ARRAY (0x0022f3d0)
#define NW_COMPLETE_REMOTE_PLAYER (0x00199878)
#define NW_PLAYER_LEAVE_CALLBACK (0x00240654)
#define NW_GUI_POINTER (0x0024d760)
#else
#define STAGING_START_BUTTON_STATE							(*(short*)0x006C0268)
#define RANK_TABLE                              			((u32)0x001a6Be4)
#define UI_PTR_FUNC_CREATE_GAME								(0x0047d0ac)
#define UI_PTR_FUNC_ADVANCED_OPTIONS						(0x0047d1e4)
#define UI_PTR_FUNC_STAGING									(0x0047ea6c)
#define UI_PTR_FUNC_GAME_DETAILS (0x0047d92c)
// #define UI_PTR_FUNC_BUDDIES									(0x0047c8f4)
// #define UI_PTR_FUNC_PLAYER_DETAILS							(0x0047e50c)
// #define UI_PTR_FUNC_STATS									(0x0047eb74)
#define UI_PTR_FUNC_KEYBOARD								(0x0047dc6c)
#define STAGING_JALR_HEADSET_SET_COLOR						(0x006bf834)
#define nwVoiceUpdateFunc									(0x0019c400)
#define NW_PLAYER_ARRAY (0x0022f550)
#define NW_COMPLETE_REMOTE_PLAYER (0x001999b8)
#define NW_PLAYER_LEAVE_CALLBACK (0x002407d4)
#define NW_GUI_POINTER (0x0024d860)
#endif

void onConfigOnlineMenu(void);
void onConfigGameMenu(void);
void onConfigUpdate(void);
void configMenuEnable(void);
void configMenuDisable(void);

void runMapLoader(void);
#ifdef JOIN_IN_PROGRESS
void joinTick(void);
void joinSetSelectedMap(const char* name);
#endif
void onMapLoaderOnlineMenu(void);
int getCustomMapDefCount(void);
CustomMapDef_t* getCustomMapDef(int index);
int mapReadCurrentCustomMapExtraData(void* dst, int len);
int mapReadCustomMapExtraData(char* mapFilename, void* dst, int dstLen, int customModeId);
void refreshCustomMapList(void);
int patchGameDetailsUI_ParseGameName(char* string, char** customMap, int* customMode);

int patchCreateGame(void *ui, long pad);
int patchStaging(void * ui, long pad);
int patchGameDetails(UiMenu_t* ui, int pad);
void patchGameDetailsOpen(UiMenu_t* ui);
// int patchBuddies(void * ui, long pad);
// int patchPlayerDetails(void * ui, long pad);
// int patchStats(void * ui, int pad);
int patchKeyboard(void * ui, int pad);

void grGameStart(void);
void grLobbyStart(void);
void grLoadStart(void);

// void runPing(void);
#ifdef SPECTATE
void runSpectate(void);
#endif

void patchControllerDeadzone(void);
void patchInputLag(int isMultiplayer);

#ifdef SCAVENGER_HUNT
void scavHuntRun(void);
#endif

int hasInitialized = 0;
int lastMenuInvokedTime = 0;
int lastGameState = 0;
int sentGameStart = 0;
int isInStaging = 0;
int location = LOCATION_NULL;
int hasInstalledExceptionHandler = 0;
int mapOverrideResponse = 9001;
int expectedMapVersion = -1;
char showNoMapPopup = 0;
int isConfigMenuActive = 0;
int redownloadCustomModeBinaries = 0;
char weaponOrderBackup[2][3] = { {0,0,0}, {0,0,0} };
float lastFps = 0;
float averageRenderTimeMs = 0;
float averageUpdateTimeMs = 0;
const char * patchStr = "PATCH CONFIG";
#if UYA_PAL
const char * regionStr = "PAL:  ";
#else
const char * regionStr = "NTSC: ";
#endif
int lastLodLevel = 2;
short int QuickSelectTimeCurrent = 0;
int flagTrackedLastCarrierIdx[2] = {-1, -1};

#if DSCRPRINT
#define MAX_DEBUG_SCR_PRINT_LINES       (16)
#define MAX_DEBUG_SCR_PRINT_LINE_LEN    (64)
char dscrprintlines[MAX_DEBUG_SCR_PRINT_LINES][MAX_DEBUG_SCR_PRINT_LINE_LEN];
int dscrprintlinescount = 0;
#endif

extern float _lodScale;
extern void* _correctTieLod;
extern int _correctTieLod_Jump;
extern variableAddressCompact_t vaPlayerRespawnFunc;
extern variableAddressCompact_t vaPlayerSetPosRotFunc;
extern variableAddressCompact_t vaFlagUpdate_Func;
extern void FlushCache(int);
extern MenuElem_VerticalListData_t dataCustomMaps;
extern MenuElem_OrderedListData_t dataCustomModes;
#ifdef SCAVENGER_HUNT
extern scavHuntEnabled;
extern scavHuntShownPopup;
#endif

// int isUnloading __attribute__((section(".config"))) = 0;
PatchConfig_t config __attribute__((section(".config"))) = {
	.enableAutoMaps = 0,
	.disableCameraShake = 0,
	.levelOfDetail = 2,
	.enableFpsCounter = 0,
	.playerFov = 0,
	.enableSpectate = 0,
	.mapScoreToggle_MapBtn = 0,
	.mapScoreToggle_ScoreBtn = 0,
	.disableScavengerHunt = 0,
	.enableSingleplayerMusic = 0,
	.quickSelectTimeDelay = 0,
	.aimAssist = 0,
	.hypershotEquipButton = 0,
	.disableDpadMovement = 0,
	.hideFluxReticle = 0,
	.fluxShotColor = 0,
	.fluxGlowColor = 0,
	.fluxOtherColors = 1,
	.inputLag = 0,
	.dlStyleFlips = 0,
	.enableTeamInfo = 0,
	.preferredGameServer = 0,
	.kothScrollSpeed = 0,
	.kothHillTransparency = 0,
	.kothHillFxId = FX_VISIBOMB_HORIZONTAL_LINES,
	.playerSyncRate = 0,
	.controllerDeadzone = 0,
	.wrenchAimAssist = 0,
};

static void (*nativeBotPlayerLeave)(struct tNW_Player*);
static int remoteBotMask;

PatchGameConfig_t gameConfig;
PatchGameConfig_t gameConfigHostBackup;
PatchPatches_t patched;
VoteToEndState_t voteToEndState;

PatchStateContainer_t patchStateContainer = {
	.config = &config,
	.gameConfig = &gameConfig,
	.readExtraDataFunc = mapReadCurrentCustomMapExtraData
};

PatchInterop_t patchInterop = {
	.config = &config,
	.gameConfig = &gameConfig,
	.patchStateContainer = &patchStateContainer,
	.client = CLIENT_TYPE_NORMAL,
	.month = 0,
	.mapLoaderFilename = (char*)MapLoaderState.MapFileName,
	.getCustomMapDefCount = getCustomMapDefCount,
	.getCustomMapDef = getCustomMapDef,
	.readCustomMapExtraData = mapReadCustomMapExtraData,
	.refreshCustomMapDefs = refreshCustomMapList,
};

#if DSCRPRINT
//------------------------------------------------------------------------------
void clearScrPrintLine(void)
{
  memset(dscrprintlines, 0, sizeof(dscrprintlines));
  dscrprintlinescount = 0;
}

//------------------------------------------------------------------------------
void pushScrPrintLine(char* str)
{
  int i = dscrprintlinescount;
  
  if (i >= MAX_DEBUG_SCR_PRINT_LINES) {

    memmove(&dscrprintlines[0], &dscrprintlines[1], (MAX_DEBUG_SCR_PRINT_LINES - 1) * MAX_DEBUG_SCR_PRINT_LINE_LEN * sizeof(char));
    i = MAX_DEBUG_SCR_PRINT_LINES - 1;
  }

  strncpy(dscrprintlines[i], str, MAX_DEBUG_SCR_PRINT_LINE_LEN);
  dscrprintlinescount = i + 1;
}
#endif

#if BENCHMARK
static long TestBegan = 0;
static long TestEnd = 0;

long getMsSinceTestBegan(void)
{
	return (timerGetSystemTime() - TestBegan) / SYSTEM_TIME_TICKS_PER_MS;
}
void benchmark_timePrint(char *title)
{
	printf("%s: %dms\n", title, (int)getMsSinceTestBegan());
	// reset time begun after each new printf
	TestBegan = timerGetSystemTime();
}
#endif

//------------------------------------------------------------------------------
int getMACAddress(u8 output[6])
{
	int i;
	static int hasMACAddress = 0;
	static u8 macAddress[6];
	u8 buf[16];

#if UYA_PAL
	void* cd = (void*)0x001D3CC0;
	void* net_buf = (void*)0x001D3D00;
#else
	void* cd = (void*)0x001D3E40;
	void* net_buf = (void*)0x001D3E80;
#endif

	// use cached result
	// since the MAC address isn't going to change in the lifetime of the patch
	if (hasMACAddress) {
		memcpy(output, macAddress, 6);
		return 1;
	}

	// sceInetInterfaceControl get physical address
	int r = netInterfaceControl(cd, net_buf, 1, 13, buf, sizeof(buf));
	if (r) {
		memset(output, 0, 6);
		return 0;
	}

	//
	memcpy(macAddress, buf, 6);
	memcpy(output, buf, 6);
	DPRINTF("mac %02X:%02X:%02X:%02X:%02X:%02X\n", buf[0], buf[1], buf[2], buf[3], buf[4], buf[5]);
	return hasMACAddress = 1;
}


//------------------------------------------------------------------------------
int hasSonyMACAddress(void)
{
	int i;
	static int hasSonyMACAddressResult = -1;
	u8 mac[6];

	// use cached result
	// since the MAC address isn't going to change in the lifetime of the patch
	if (hasSonyMACAddressResult >= 0) return hasSonyMACAddressResult;

	// if we can't get the mac address, then assume we're on a PS2
	// but don't save result so that we run again
	if (!getMACAddress(mac)) return 1;

	// latest PCSX2 uses fixed 4 bytes (00:04:1F:82) followed by 2 bytes generated from the host net adapter
	// we'll assume that any client matching the first 4 bytes are on pcsx2
	// could have false positives
	// this must be checked before the sony list, which contains 00:04:1F
	if (mac[0] == 0x00 && mac[1] == 0x04 && mac[2] == 0x1F && mac[3] == 0x82)
		return hasSonyMACAddressResult = 0;

	// check if the first half of our mac address
	// matches any known sony mac addresses
	u32 firstHalfMacAddress = (mac[0] << 16) | (mac[1] << 8) | (mac[2] << 0);
	for (i = 0; i < SONY_MAC_ADDRESSES_COUNT; ++i) {
		if (SONY_MAC_ADDRESSES[i] == firstHalfMacAddress) return hasSonyMACAddressResult = 1;
	}

	return hasSonyMACAddressResult = 0;
}

//------------------------------------------------------------------------------
void sendClientType(void)
{
	// Horizon Lancher Client checks.
	#define CLIENT_HZN_ADDR (0x000cffa0)
	#define CLIENT_HZN_MAGIC (0x314e5a48)
	static int sent = 0;
	static int stall = 0;
	ClientSetClientTypeRequest_t msg;

	void * connection = netGetLobbyServerConnection();
	if (!connection) { sent = 0; return; }

	if (sent) return;
	// if (!getMACAddress(msg.mac)) return;

	// stall
	if (stall) { stall--; return; }

	// a real PS2 has a sony network adapter, horizon launcher usese special magic bytes, anything else is pcsx2.
	int the_type = CLIENT_TYPE_PCSX2;
	if (hasSonyMACAddress()) {
		the_type = CLIENT_TYPE_NORMAL;
	} else if (*(u32*)CLIENT_HZN_ADDR == CLIENT_HZN_MAGIC) {
		the_type = CLIENT_TYPE_HZN;
	}
	msg.ClientType = the_type;
	patchInterop.client = msg.ClientType;

	// send
	if (netSendCustomAppMessage(connection, NET_LOBBY_CLIENT_INDEX, CUSTOM_MSG_ID_CLIENT_SET_CLIENT_TYPE, sizeof(ClientSetClientTypeRequest_t), &msg)) { stall = 60; return; }
	sent = 1;
	DPRINTF("sent client type %d\n", msg.ClientType);
}

//------------------------------------------------------------------------------
void requestServerTime(void)
{
	void* connection = netGetLobbyServerConnection();
	if (!connection) return;
	
	netSendCustomAppMessage(connection, NET_LOBBY_CLIENT_INDEX, CUSTOM_MSG_ID_CLIENT_REQUEST_DATE_SETTINGS, 0, NULL);
}

//------------------------------------------------------------------------------
void onServerTimeResponse(void* connection, void* data)
{
	DateResponse_t response;
	if (!connection) return;

	memcpy(&response, data, sizeof(DateResponse_t));
	DPRINTF("\nDate: %d/%d\nTime: %02d:%02d", response.Month, response.Day, response.Hour, response.Minute);
	patchInterop.month = response.Month;
	// not adding 1 to the date broke things on January 31st.
	patchInterop.day = response.Day;
}

//------------------------------------------------------------------------------
char * checkGameType(void)
{
	if (isInMenus() || isInGame()) {
		GameSettings * gs = gameGetSettings();
		if (gs) {
			switch(gs->GameType) {
				case GAMETYPE_SIEGE: return "Siege at ";
				case GAMETYPE_CTF:  return "CTF at ";
				case GAMETYPE_DM:  return "DM at ";
			}
		}
	}
	// if Not in in game or menus or gamesettings not found.
	return "";
}
char * checkMap(void)
{
	if (isInMenus()) {
		if (isInStaging) {
			location = LOCATION_STAGING;
			return "Staging";
		} else {
			location = LOCATION_ONLINE_LOBBY;
			return "Online Lobby";
		}
	} else if (isInGame()) {
		location = LOCATION_IN_GAME;
		// if (patchStateContainer.customMapId > 0)
		// 	return MapLoaderState.MapName;

		return mapGetName(gameGetCurrentMapId());
	} else {
		location = LOCATION_LOADING;
		return "Loading";
	}
}
/*
 * NAME : runExceptionHandler
 * DESCRIPTION : Install the exception display and refresh its map/video context.
 * NOTES : Legacy payloads retain their original text and instruction offsets.
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
void runExceptionHandler(void)
{
	if (*(u32*)EXCEPTION_HANDLER == 0)
		return;

	exceptionPayload_t* payload = (exceptionPayload_t*)EXCEPTION_HANDLER;
	if (payload->magic == EXCEPTION_DISPLAY_MAGIC) {
		if (payload->version != EXCEPTION_DISPLAY_VERSION ||
			(u32)payload->context < EXCEPTION_HANDLER + sizeof(exceptionPayload_t) ||
			(u32)payload->context > 0x000cb000 - sizeof(exceptionContext_t) ||
			payload->memoryEnd > 0x000cb000)
			return;
		if (!hasInstalledExceptionHandler) {
			if (!((int (*)(void))EXCEPTION_HANDLER)())
				return;
			hasInstalledExceptionHandler = 1;
		}

		volatile exceptionContext_t* context = payload->context;
		if (netGetLobbyServerConnection() || netGetDmeServerConnection()) {
			strncpy((char*)context->region, regionStr, sizeof(context->region) - 1);
			context->region[sizeof(context->region) - 1] = 0;
			strncpy((char*)context->map, checkMap(), sizeof(context->map) - 1);
			context->map[sizeof(context->map) - 1] = 0;
		} else {
			context->region[0] = 0;
			context->map[0] = 0;
		}
		context->progressive = gfxGetIsProgressiveScan() != 0;
		return;
	}

	if (!hasInstalledExceptionHandler) {
		((void (*)(void))EXCEPTION_HANDLER)();
		hasInstalledExceptionHandler = 1;
	}
	if (netGetLobbyServerConnection() || netGetDmeServerConnection()) {
		strncpy((char*)(EXCEPTION_HANDLER + 0x794), regionStr, 6);
		strncpy((char*)(EXCEPTION_HANDLER + 0x79a), checkMap(), 20);
	} else {
		strncpy((char*)(EXCEPTION_HANDLER + 0x794), "A fatal error has occured.", 26);
	}

	// change display to match progressive scan resolution
	if (gfxGetIsProgressiveScan()) {
		*(u16*)(EXCEPTION_HANDLER + 0x9f4) = 0x0083;
		*(u16*)(EXCEPTION_HANDLER + 0x9f8) = 0x210e;
	} else {
		*(u16*)(EXCEPTION_HANDLER + 0x9f4) = 0x0183;
		*(u16*)(EXCEPTION_HANDLER + 0x9f8) = 0x2278;
	}
}

/*
 * NAME :		botsInGame
 * DESCRIPTION :Returns 1 if bots are in game. returns 0 if not.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
int botsInGame(void)
{
	GameSettings *gs = gameGetSettings();
	if (!gs)
		return 0;

	int i;
	for (i = 1; i < GAME_MAX_PLAYERS; ++i) {
		int account_id = gs->PlayerAccountIds[i];
		if (account_id >= 883 && account_id <= 1880) {
			DPRINTF("\nBOTS IN GAME! UH OH, AI COMIN' FOR YA!\n");
			return 1;
		}
	}
	return 0;
}

/*
 * NAME :		runCameraSpeedPatch
 * DESCRIPTION :
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void runCameraSpeedPatch(void)
{
	char buf[12];
	const short MAX_CAMERA_SPEED = 300;
	if (isInMenus()) {
		// overwrite menu camera controls max cam speed
		// also display speed text next to input
		u32 ui = uiGetMenu(UI_MENU_EDIT_PROFILE_CONTROLS);
		if (ui && uiGetActiveMenu(UI_MENU_EDIT_PROFILE, 0)) {
			u32 cameraRotationUIPtr = *(u32*)(ui + 0x11C);
			if (cameraRotationUIPtr) {
				// max speed
				*(u32*)(cameraRotationUIPtr + 0x7C) = MAX_CAMERA_SPEED;

				// draw %
				if (uiGetActiveMenu(UI_MENU_EDIT_PROFILE_CONTROLS, 1)) {
					sprintf(buf, "%d%%", *(u32*)(cameraRotationUIPtr + 0x80));
					gfxScreenSpaceText(340, 310, 1, 1, 0x8069cbf2, buf, -1, 2, FONT_BOLD);
				}
			}
		}
	} else if (isInGame()) {
		// replaces limiter function so that input can go past default 100
		u32 updateCameraSpeedIGFunc = GetAddress(&vaUpdateCameraSpeedIGFunc);
		*(u16*)(updateCameraSpeedIGFunc + 0x130) = MAX_CAMERA_SPEED;
		*(u16*)(updateCameraSpeedIGFunc + 0x154) = MAX_CAMERA_SPEED+1;

		// if start menu isn't open
		int p = playerGetFromSlot(0)->pauseOn;
		if (!p)
			return;

		// if not on correct pause screen
		u32 img = gfxGetPreLoadedImageBufferSource(0);
		if (img && *(int*)(img + 0xc) == 5) {
			// replace drawing function denominator to scale input down to 0 to our MAX
			u32 drawCameraSpeedInputIGFunc = GetAddress(&vaDrawCameraSpeedInputIGFunc);
			if (drawCameraSpeedInputIGFunc) {
				asm __volatile(
						"mtc1 %0, $f12\n"
						"cvt.s.w $f12, $f12\n"
						"mfc1 $t0, $f12\n"
						"srl $t0, $t0, 16\n"
						"sh $t0, 0(%1)"
						: : "r" (MAX_CAMERA_SPEED), "r" (drawCameraSpeedInputIGFunc)
				);
			}

			// Draw peercentage
			char buf[12];
			#ifdef UYA_PAL
				int PLAYER_ROTATION = 0x001a5894;
			#else
				int PLAYER_ROTATION = 0x001a5a14;
			#endif
			sprintf(buf, "%d%%", *(int*)PLAYER_ROTATION);
			gfxScreenSpaceText(273, 0.504 * SCREEN_WIDTH, 1, 1, 0x8069cbf2, buf, -1, 2, FONT_BOLD);
		}
	}
}

/*
 * NAME :		patchKillStealing_Hook
 * DESCRIPTION :
 * 			Filters out hits when player is already dead.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
int patchKillStealing_Hook(Player * target, Moby * damageSource, u64 a2)
{
	// if player is already dead return 0
	if (target->pNetPlayer->pNetPlayerData->hitPoints <= 0)
		return 0;

	// pass through
	return ((int (*)(Player *, Moby *, u64))GetAddress(&vaWhoHitMeFunc))(target, damageSource, a2);
}
/*
 * NAME :		patchKillStealing
 * DESCRIPTION :
 * 			Patches who hit me on weapon hit with patchKillStealing_Hook.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchKillStealing(void)
{
	if (patched.killStealing)
		return;

	HOOK_JAL(GetAddress(&vaWhoHitMeHook), &patchKillStealing_Hook);
	patched.killStealing = 1;
}

/*
 * NAME :		patchDeadJumping
 * DESCRIPTION :
 * 			Patches Dead Jumping by setting the can't move timer.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchDeadJumping(void)
{
	Player ** players = playerGetAll();
	int i;
	for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
    	if (!players[i])
    		continue;

		Player * player = players[i];
		if (player->isLocal && (playerIsDead(player) || playerGetHealth(player) <= 0)) {
			// get current player state
			int PlayerState = playerDeobfuscate((u32)&player->state, DEOBFUSCATE_MODE_STATE);
			// if player is on bolt crank, set player state to idle.
			if (PlayerState == PLAYER_STATE_BOLT_CRANK)
				playerSetPlayerState(player, PLAYER_STATE_IDLE);

			player->timers.noInput = 10;
		}
	}
}

/*
 * NAME :		patchDeadShooting_Hook
 * DESCRIPTION :
 * 			If player is dead, don't let them shoot.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
int patchDeadShooting_Hook(int pad)
{
	// Get player struct from pad
	int pStruct = (*(u32*)((u32)pad + 0x570)) - 0x430c;
	Player * p = (Player*)pStruct;
	// if player health is zero or less, return 0.
	if (p->pNetPlayer->pNetPlayerData->hitPoints <= 0)
		return 0;

	// If not dead, run normal function.
	return ((int (*)(int))GetAddress(&vaPatchDeadShooting_ShootingFunc))(pad);
}

/*
 * NAME :		patchDeathShooting
 * DESCRIPTION :
 * 			Patches the shooting hook with patchDeadShooting_Hook
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchDeadShooting(void)
{
	if (patched.deadShooting)
		return;

	HOOK_JAL(GetAddress(&vaPatchDeadShooting_ShootingHook), &patchDeadShooting_Hook);
	patched.deadShooting = 1;
}

int patchSniperWallSniping_Hook(VECTOR from, VECTOR to, Moby* shotMoby, Moby* moby, u64 t0)
{
	if (shotMoby && shotMoby->pVar) {
		Player* shooter = *(Player**)((u32)shotMoby->pVar + 0x3C);
		Moby* declaredTarget = *(Moby**)((u32)shotMoby->pVar + 0x4C);
		if (shooter && !shooter->isLocal && declaredTarget) {
			return CollLine_Fix(from, to, 1, moby, t0);
		}
	}

	// pass through
	return CollLine_Fix(from, to, 0, moby, t0);
}

/*
 * NAME :		patchSniperWallSniping
 * DESCRIPTION :
 * 			Send Weapon Shots more reliably.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchSniperNiking_Hook(float f12, VECTOR out, VECTOR in, void * event)
{
	// call base
	((void (*)(float, VECTOR, VECTOR))GetAddress(&vaGetSniperShotDirectionFunc))(f12 * 0.01666666666, out, in);

#if UYA_PAL
	Moby** collHitMoby = (Moby**)0x0025b898;
#else
	Moby** collHitMoby = (Moby**)0x0025ba18;
#endif

	if (event) {
		int hitGuberId = *(int*)(event + 0x3C);
		int sourceId = *(u8*)(event + 0x36) & 0xF;
		if (sourceId != gameGetMyClientId()) {
			DPRINTF("sniper hit %08X\n", hitGuberId);

			if (hitGuberId != -1) {
				// hit something
				Moby* hitMoby = mobyGetByGuberUid(hitGuberId);
				if (hitMoby) {
					DPRINTF("sniper hit %08X\n", (u32)hitMoby);
					VECTOR temp = {0,0,0,0};
					VECTOR correction = {0.5,0.5,0.5,1.0};
					vector_subtract(out, hitMoby->position, (float*)event);
					vector_multiply(temp, hitMoby->rMtx.v2, correction);
					vector_add(out, out, temp);

					return;
				}
			}
		}
	}
}
void patchSniperWallSniping(void)
{
	if (patched.wallSniping)
		return;

	u32 hookAddr = GetAddress(&vaSniperShotCollLineFixHook);
	if (hookAddr) {
		POKE_U32(hookAddr + 0x04, 0x0260302D);
		HOOK_JAL(hookAddr, &patchSniperWallSniping_Hook);
		patched.wallSniping = 1;
	}
}

/*
 * NAME :		patchSniperNiking
 * DESCRIPTION :
 * 			Send Weapon Shots more reliably.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchSniperNiking(void)
{
	if (patched.fixNiking)
		return;

	u32 hookAddr = GetAddress(&vaGetSniperShotDirectionHook);
	if (hookAddr) {
		POKE_U32(hookAddr - 0x0C, 0x46000306);
		POKE_U32(hookAddr + 0x04, 0x02803021);
		HOOK_JAL(hookAddr, &patchSniperNiking_Hook);
		patched.fixNiking = 1;
	}
}

/*
 * NAME :		patchWeaponShotLag
 * DESCRIPTION :
 * 			Send Weapon Shots more reliably.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchWeaponShotLag(void)
{
	if (patched.weaponShotLag)
		return;

	int TCP = 0x24040040;

	// Send all weapon shots reliably (Use TCP instead of UDP)
	// int AllWeaponsAddr = GetAddress(&vaAllWeaponsUDPtoTCP);
	// if (*(u32*)AllWeaponsAddr == 0x906407D4)
	// 	*(u32*)AllWeaponsAddr = TCP;

	// Send Flux shots reliably (Use TCP instead of UDP)
	int FluxAddr = GetAddress(&vaFluxUDPtoTCP);
	if (*(u32*)FluxAddr == 0x90A407D4)
		*(u32*)FluxAddr = TCP;

	patched.weaponShotLag = 1;
}

/*
 * NAME :		patchFluxIllumination
 * DESCRIPTION :
 * 			Removes the red point light the flux rifle puts at its muzzle when it fires.
 * 			The game stores the new light's id over the old one without deleting it, so two
 * 			shots inside the light's 30 frame life (remote players, shots arriving in a burst)
 * 			can leave a light on the ground for good, which also lags players near it.
 * NOTES :
 * 			First address: "jal CreatePointLight" becomes "li v0, -1" (no light id).
 * 			Second address: "li v1, 0x1e" (NTSC; "li v1, 0x19" on PAL) becomes "li v1, 0" (no light timer).
 * ARGS : 
 * RETURN :
 * AUTHOR :
 */
void patchFluxIllumination(void)
{
	u32 createAddr = GetAddress(&vaFluxIllumination1_Addr);
	u32 timerAddr = GetAddress(&vaFluxIllumination2_Addr);
	if (!createAddr || !timerAddr)
		return;

	// only when both still hold the game's own instructions (jal, li v1, timer)
#if UYA_PAL
	u32 timerOp = 0x24030019; // li v1, 0x19 (25 frames at 50 fps)
#else
	u32 timerOp = 0x2403001E; // li v1, 0x1e (30 frames at 60 fps)
#endif
	if ((*(u32*)createAddr >> 26) == 0x03 && *(u32*)timerAddr == timerOp) {
		POKE_U32(createAddr, 0x2402FFFF); // li v0, -1
		POKE_U32(timerAddr, 0x24030000); // li v1, 0
	}
}

/*
 * NAME :		patchLevelOfDetail
 * DESCRIPTION :
 * 			Sets the level of detail.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchLevelOfDetail(void)
{
	if (!patched.config.levelOfDetail) {
		u32 hook = GetAddress(&vaLevelOfDetail_Hook);
		if (*(u32*)hook == 0x02c3b020) {
			HOOK_J(hook, &_correctTieLod);
			// patch jump instruction in correctTieLod to jump back to needed address.
			u32 val = ((u32)hook + 0x8);
			*(u32*)(&_correctTieLod_Jump) = 0x08000000 | (val / 4);
		}

		patched.config.levelOfDetail = 1;
	}

	int lod = config.levelOfDetail;
	int lodChanged = lod != lastLodLevel;
	int terrainTiesDistance;
	int shrubDistance;
	switch (lod) {
		case 0: // Potato
			_lodScale = 0.2;
			terrainTiesDistance = 320;
			shrubDistance = 500;
			break;
		case 1: // Low
			_lodScale = 0.4;
			terrainTiesDistance = 480;
			shrubDistance = 250;
			break;
		case 2: // Normal
			_lodScale = 1.0;
			terrainTiesDistance = 960;
			shrubDistance = 500;
			break;
		case 3: // High
			_lodScale = 5.0;
			terrainTiesDistance = 4800;
			shrubDistance = 2500;
			break;
		default:
			lastLodLevel = config.levelOfDetail;
			return;
	}

	if (lodChanged) {
		u32 shrubs = GetAddress(&vaLevelOfDetail_Shrubs);
		u32 ties = GetAddress(&vaLevelOfDetail_Ties);
		u32 terrain = GetAddress(&vaLevelOfDetail_Terrain);
		*(float*)shrubs = shrubDistance;
		*(u32*)ties = terrainTiesDistance;
		*(float*)terrain = terrainTiesDistance * 1024;
	}
	lastLodLevel = config.levelOfDetail;
}

/*
 * NAME :		patchResurrectWeaponOrdering_HookWeaponStripMe
 * DESCRIPTION :
 * 			Invoked during the resurrection process, when the game wishes to remove all weapons from the given player.
 * 			Before we continue to remove the player's weapons, we backup the list of equipped weapons.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchResurrectWeaponOrdering_HookWeaponStripMe(Player * player)
{
	int i;
	// backup currently equipped weapons
	if (player->isLocal) {
		int index = player == playerGetFromSlot(1);
		for (i = 0; i < 3; ++i)
			weaponOrderBackup[index][i] = playerGetGadgetId(player, i);
	}

	// call hooked WeaponStripMe function after backup
	playerStripWeapons(player);
}

/*
 * NAME : setDefaultWeaponOrder
 * DESCRIPTION : Order the standard trio as Gravity Bomb, Blitz, then Flux.
 * NOTES : Only reorders weapons already assigned by the game.
 * ARGS : player
 * RETURN : Nonzero when the standard trio was ordered.
 * AUTHOR : Troy "Metroynome" Pruitt
 */
static int setDefaultWeaponOrder(Player* player)
{
	int i;
	u8 weapons = 0;
	for (i = 0; i < 3; ++i) {
		switch (playerGetGadgetId(player, i)) {
			case GADGET_ID_GBOMB: weapons |= 1; break;
			case GADGET_ID_BLITZ: weapons |= 2; break;
			case GADGET_ID_FLUX: weapons |= 4; break;
		}
	}
	if (weapons != 7)
		return 0;

	playerEquipWeapon(player, GADGET_ID_FLUX);
	playerEquipWeapon(player, GADGET_ID_BLITZ);
	playerEquipWeapon(player, GADGET_ID_GBOMB);
	return 1;
}

/*
 * NAME : patchResurrectWeaponOrdering_HookGiveMeRandomWeapons
 * DESCRIPTION : Restore the local player's weapon order when the assigned set matches.
 * NOTES : Native assignment controls available weapons; the standard trio uses its default order.
 * ARGS : player, weaponCount
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
void patchResurrectWeaponOrdering_HookGiveMeRandomWeapons(Player* player, int weaponCount)
{
	playerGiveRandomWeapons(player, weaponCount);
	if (!player->isLocal || setDefaultWeaponOrder(player))
		return;

	int index = player == playerGetFromSlot(1);
	int i, j;
	u8 matched = 0;
	for (i = 0; i < 3; ++i) {
		u8 weapon = weaponOrderBackup[index][i];
		if (!weapon)
			return;
		for (j = 0; j < 3; ++j) {
			if (!(matched & (1 << j)) && weapon == playerGetGadgetId(player, j)) {
				matched |= 1 << j;
				break;
			}
		}
		if (j == 3)
			return;
	}

	for (i = 2; i >= 0; --i)
		playerEquipWeapon(player, weaponOrderBackup[index][i]);
}

/*
 * NAME :		patchResurrectWeaponOrdering
 * DESCRIPTION :
 * 			Installs necessary hooks such that when respawning with same weapons,
 * 			they are equipped in the same order.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchResurrectWeaponOrdering(void)
{
	if (patched.resurrectWeaponOrdering)
		return;

	u32 hook_StripMe = ((u32)GetAddress(&vaPlayerRespawnFunc) + 0x40);
	u32 hook_RandomWeapons = hook_StripMe + 0x1c;
	HOOK_JAL(hook_StripMe, &patchResurrectWeaponOrdering_HookWeaponStripMe);
	HOOK_JAL(hook_RandomWeapons, &patchResurrectWeaponOrdering_HookGiveMeRandomWeapons);

	// Apply the same order at initial spawn without reassigning weapons.
	int i;
	for (i = 0; i < 2; ++i) {
		Player* player = playerGetFromSlot(i);
		if (player && player->isLocal)
			setDefaultWeaponOrder(player);
	}

	patched.resurrectWeaponOrdering = 1;
}

/*
 * NAME :		runFpsCounter_Logic
 * DESCRIPTION :
 * 			Logic for the FPS counter and drawing the text to screen.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void runFpsCounter_Logic(void)
{
	char buf[64];
	static int lastGameTime = 0;
	static int tickCounter = 0;

	// initialize time
	if (tickCounter == 0 && lastGameTime == 0)
		lastGameTime = gameGetTime();
	
	// update fps every FPS frames
	++tickCounter;
	if (tickCounter >= GAME_FPS)
	{
		int currentTime = gameGetTime();
		lastFps = tickCounter / ((currentTime - lastGameTime) / (float)TIME_SECOND);
		lastGameTime = currentTime;
		tickCounter = 0;
	}

	// render if enabled
	if (config.enableFpsCounter)
	{
		if (averageRenderTimeMs > 0) {
			snprintf(buf, 64, "EE: %.1fms GS: %.1fms FPS: %.2f", averageUpdateTimeMs, averageRenderTimeMs, lastFps);
		} else {
			snprintf(buf, 64, "FPS: %.2f", lastFps);
		}

		gfxScreenSpaceText(SCREEN_WIDTH - 5, 5, 0.75, 0.75, 0x80FFFFFF, buf, -1, 2, FONT_BOLD);
	}
}

typedef struct frameTiming {
	/* 0x00 */ int elapsedMs;
	/* 0x04 */ int frames;
	/* 0x08 */ long intervalStart;
} frameTiming_t;

/*
 * NAME : measureFrameTiming
 * DESCRIPTION : Measure a native frame callback and update its 500 ms average.
 * NOTES : Each hook supplies independent timing state.
 * ARGS : Native function address, timing state, and output average.
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
static void measureFrameTiming(variableAddressCompact_t* function, frameTiming_t* timing, float* average)
{
	long start = timerGetSystemTime();
	((void (*)(void))GetAddress(function))();
	long end = timerGetSystemTime();
	int elapsedMs = (end - start) / SYSTEM_TIME_TICKS_PER_MS;
	timing->elapsedMs += elapsedMs;
	++timing->frames;
	if (end - timing->intervalStart > SYSTEM_TIME_TICKS_PER_MS * 500) {
		*average = timing->elapsedMs / (float)timing->frames;
		timing->elapsedMs = 0;
		timing->frames = 0;
		timing->intervalStart = end;
	}
}

/*
 * NAME : runFpsCounter_drawHook
 * DESCRIPTION : Measure GS frame timing.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
void runFpsCounter_drawHook(void)
{
	static frameTiming_t timing;
	measureFrameTiming(&vaFpsCounter_DrawFunc, &timing, &averageRenderTimeMs);
}

/*
 * NAME : runFpsCounter_updateHook
 * DESCRIPTION : Measure EE frame timing.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
void runFpsCounter_updateHook(void)
{
	static frameTiming_t timing;
	measureFrameTiming(&vaFpsCounter_UpdateFunc, &timing, &averageUpdateTimeMs);
}

/*
 * NAME :		runFpsCounter
 * DESCRIPTION :
 * 			Hooks functions for showing the EE, GS and FPS.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void runFpsCounter(void)
{
	u32 hook = GetAddress(&vaFpsCounter_Hooks);
	HOOK_JAL(hook, &runFpsCounter_updateHook);
	HOOK_JAL(((u32)hook + 0x60), &runFpsCounter_drawHook);

	runFpsCounter_Logic();
}

/*
 * NAME :		patchFov
 * DESCRIPTION :
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchFov(void)
{
	float normalFOV = 1.11;
	float newFOV = normalFOV + (config.playerFov / 10.0) * 1;
	Player *p = playerGetFromSlot(0);
	// if not in FPS View, set
	if (p->fps.active == 1) {
		p->camera->fov.ideal = newFOV;
		// set Patched FOV to false
		patched.config.playerFov = 0;
	} else {
		// if in FPS and not holding Flux, use new FOV, else use normal FOV.
		if (p->weaponHeldId != GADGET_ID_FLUX) {
			// set to new FOV
			p->camera->fov.ideal = newFOV;
			patched.config.playerFov = 0;
		// if in FPS and patched.config.playerFov is false
		// or if the ideal camera is greater than the normal FOV.
		} else if (!patched.config.playerFov || p->camera->fov.ideal > normalFOV) {
			// set to normal FOV.
			p->camera->fov.ideal = normalFOV;
			patched.config.playerFov = 1;
		}
	}
	p->camera->fov.changeType = 3;
	p->camera->fov.state = 1;
}

/*
 * NAME :		patchDeathBarrierBug
 * DESCRIPTION :
 * 				Patches death barrier bug/teleport glitch
 * 				that let players fall off the map into the base.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchDeathBarrierBug(void)
{
	int i;
	Player *player = playerGetFromSlot(0);
	GameSettings *gameSettings = gameGetSettings();
	// if Map doesn't match Metroplis, exit.
	if (gameSettings->GameLevel != MAP_ID_METROPOLIS)
		return;

	// if player is local
	if (player && player->isLocal) {
		float deathbarrier = gameGetDeathHeight();
		float pY = player->playerPosition[2];
		//DPRINTF("deathheight: %d\nplayery: %d\ninbasehack: %d\n", (int)deathbarrier, (int)pY, player->inBaseHack);
		// if player is above death barrier and inBaseHack equals 1.
		if (player->inBaseHack && deathbarrier < pY) {
			player->inBaseHack = 0;
		} else if (!player->inBaseHack && deathbarrier > pY) {
			player->inBaseHack = 1;
		}
	}
}



/*
 * NAME :		patchMapAndScoreboardToggle
 * DESCRIPTION :
 * 				Lets the player choose how they want to open the
 * 				Scoreboard or Map (via Select, L3 or R3)
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchMapAndScoreboardToggle(void)
{
	static int ShowScoreboard = 1;
	static int ShowMap = 1;
	int ScoreboardToggle = 0;
	int MapToggle = 0;
	GameSettings * gameSettings = gameGetSettings();
	if (!gameSettings)
		return;

	if (!config.mapScoreToggle_ScoreBtn && !config.mapScoreToggle_MapBtn)
		return;

	static const s8 buttons[] = { -1, PAD_SELECT, PAD_L3, PAD_R3 };
	if ((u8)config.mapScoreToggle_ScoreBtn < COUNT_OF(buttons))
		ScoreboardToggle = buttons[(u8)config.mapScoreToggle_ScoreBtn];
	if ((u8)config.mapScoreToggle_MapBtn < COUNT_OF(buttons))
		MapToggle = buttons[(u8)config.mapScoreToggle_MapBtn];

	// Disable Select Button for Toggling original Map/Scoreboard
	if (MapToggle != -1 && ScoreboardToggle != -1)
		POKE_U32(GetAddress(&vaMapScore_SelectBtn_Addr), 0);
	else
		POKE_U32(GetAddress(&vaMapScore_SelectBtn_Addr), GetAddress(&vaMapScore_SelectBtn_Val));

	// If Scoreboard Button Toggle isn't set to "Default"
	if (ScoreboardToggle != -1) {
		// Run Scoreboard Main Logic
		((void (*)(int, int))GetAddress(&vaMapScore_SeigeCTFScoreboard_AlwaysRun))(0, 10);
	
		// if Scoreboard's chosen button is pressed
		if (padGetButtonDown(0, ScoreboardToggle) > 0) {
			((void (*)(int, int))GetAddress(&vaMapScore_ScoreboardToggle))(0, ShowScoreboard);
			ShowScoreboard = !ShowScoreboard;
		}
	}
	// Check to see if Level ID is less than or equal to blackwater docks, or if not on custom map.
	// This is due to Aquatos and Marcadia not having a mini-map.
	if (gameSettings->GameLevel <= MAP_ID_BLACKWATER_DOCKS || patchStateContainer.customMapId > 0) {
		// If Maps Button Toggle isn't set to "Default"
		if (MapToggle != -1) {
			// Run Map Main Logic only if gametype is deathmatch.
			if (gameSettings->GameType == GAMETYPE_DM)
				((void (*)(int, int))GetAddress(&vaMapScore_SeigeCTFMap_AlwaysRun))(0, 10);

			// if Maps chosen button is pressed
			if (padGetButtonDown(0, MapToggle) > 0) {
				((void (*)(int, int))GetAddress(&vaMapScore_MapToggle))(0, ShowMap);
				ShowMap = !ShowMap;
			}
		}
	}
}

/*
 * NAME :		flagGetTrackerIndex
 * DESCRIPTION :
 * NOTES :
 * ARGS : 
 * RETURN :
 * AUTHOR :		
 */
int flagGetTrackerIndex(Moby* flagMoby)
{
	if (!flagMoby)
		return -1;

	switch (flagMoby->oClass) {
		case MOBY_ID_CTF_RED_FLAG: return 0;
		case MOBY_ID_CTF_BLUE_FLAG: return 1;
		default: return -1;
	}
}

/*
 * NAME :		flagClearTrackedLastCarrier
 * DESCRIPTION :
 * NOTES :
 * ARGS : 
 * RETURN :
 * AUTHOR :		
 */
void flagClearTrackedLastCarrier(Moby* flagMoby)
{
	int flagIdx = flagGetTrackerIndex(flagMoby);
	if (flagIdx >= 0)
		flagTrackedLastCarrierIdx[flagIdx] = -1;
}

/*
 * NAME :		flagTrackCarrier
 * DESCRIPTION :
 * NOTES :
 * ARGS : 
 * RETURN :
 * AUTHOR :		
 */
void flagTrackCarrier(Moby* flagMoby, flagPVars_t* pvars)
{
	int flagIdx = flagGetTrackerIndex(flagMoby);
	if (flagIdx < 0 || !pvars)
		return;

	if (pvars->carrierIdx >= 0 && pvars->carrierIdx < GAME_MAX_PLAYERS) {
		flagTrackedLastCarrierIdx[flagIdx] = pvars->carrierIdx;
		return;
	}

	if (flagIsAtBase(flagMoby))
		flagTrackedLastCarrierIdx[flagIdx] = -1;
}

/*
 * NAME :		flagGetLastCarrierIdx
 * DESCRIPTION :
 * NOTES :
 * ARGS : 
 * RETURN :
 * AUTHOR :		
 */
int flagGetLastCarrierIdx(Moby* flagMoby)
{
	int flagIdx = flagGetTrackerIndex(flagMoby);
	if (flagIdx >= 0 && flagTrackedLastCarrierIdx[flagIdx] >= 0)
		return flagTrackedLastCarrierIdx[flagIdx];

	return -1;
}

/*
 * NAME :		flagHandlePickup
 * DESCRIPTION :
 * NOTES :
 * ARGS : 
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void flagHandlePickup(Moby* flagMoby, int pIdx)
{
	Player** players = playerGetAll();
	Player* player = players[pIdx];
	if (!player || !flagMoby)
		return;
	
	flagPVars_t* pvars = (flagPVars_t*)flagMoby->pVar;
	if (!pvars)
		return;

	// fi flag state isn't 1
	if (flagMoby->state != 1)
		return;

	// flag is currently returning
	if (flagIsReturning(flagMoby))
		return;

	// flag is currently being picked up
	if (flagIsBeingPickedUp(flagMoby))
		return;

	// only allow actions by living players
	if (playerIsDead(player))
		return;

	// Handle pickup/return
	if (player->mpTeam == pvars->team) {
		// flag is already home, nothing to save.
		// every flagReturnToBase adds a save for pIdx (the game's flag event handler never checks
		// where the flag was), and requests from other clients can arrive after the flag is back.
		// same test customFlagLogic does before it sends the request.
		VECTOR toBase;
		vector_subtract(toBase, pvars->basePos, flagMoby->position);
		if (vector_sqrmag(toBase) <= 0.1) {
			DPRINTF("ignored return of flag %X by player %d, already at base\n", flagMoby->oClass, pIdx);
			return;
		}

		flagReturnToBase(flagMoby, 0, pIdx);
		flagClearTrackedLastCarrier(flagMoby);
	} else {
		int flagIdx = flagGetTrackerIndex(flagMoby);
		if (flagIdx >= 0)
			flagTrackedLastCarrierIdx[flagIdx] = pIdx;
		flagPickup(flagMoby, pIdx);
		player->flagMoby = flagMoby;
	}
	DPRINTF("player %d picked up flag %X at %d\n", player->mpIndex, flagMoby->oClass, gameGetTime());
}

/*
 * NAME :		flagRequestPickup
 * DESCRIPTION :
 * 			Requests to either pickup or return the given flag.
 * 			If host, this request is automatically passed to the handler.
 * 			If not host, this request is sent over the net to the host.
 * NOTES :
 * ARGS : 
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void flagRequestPickup(Moby* flagMoby, int pIdx)
{
	static int requestCounters[GAME_MAX_PLAYERS] = {0,0,0,0,0,0,0,0};
	Player** players = playerGetAll();
	Player* player = players[pIdx];
	if (!player || !flagMoby)
		return;
	
	flagPVars_t* pvars = (flagPVars_t*)flagMoby->pVar;
	if (!pvars)
		return;

	if (gameAmIHost()) {
		// handle locally
		flagHandlePickup(flagMoby, pIdx);
	} else if (requestCounters[pIdx] == 0) {
		// send request to host
		void* dmeConnection = netGetDmeServerConnection();
		if (dmeConnection) {
			ClientRequestPickUpFlag_t msg;
			msg.GameTime = gameGetTime();
			msg.PlayerId = player->mpIndex;
			msg.FlagUID = guberGetUID(flagMoby);
			netSendCustomAppMessage(dmeConnection, gameGetHostId(), CUSTOM_MSG_ID_FLAG_REQUEST_PICKUP, sizeof(ClientRequestPickUpFlag_t), &msg);
			requestCounters[pIdx] = 10;
			DPRINTF("sent request flag pickup %d\n", gameGetTime());
		}
	}
	else
	{
		requestCounters[pIdx]--;
	}
}

static int flagPickupDelayReady(Moby* flagMoby, flagPVars_t* pvars, Player* player, int gameTime)
{
	int lastCarrierIdx;

	if (!flagMoby || !pvars || !player)
		return 0;

	if (gameConfig.customModeId == CUSTOM_MODE_MIDFLAG) // Logic doesnt work for midflag
		return 1;

	if (flagIsAtBase(flagMoby))
		return 1;

	lastCarrierIdx = flagGetLastCarrierIdx(flagMoby);
	if (player->mpIndex == lastCarrierIdx) {
		// self: player who dropped the flag
		if ((pvars->timeFlagDropped + (TIME_SECOND * 1.5)) > gameTime)
			return 0;
	} else if (player->mpTeam != pvars->team) {
		// team: dropper's teammates
		if ((pvars->timeFlagDropped + (TIME_SECOND * 0.5)) > gameTime)
			return 0;
	} else {
		// enemy: flag's own team returning it
		if ((pvars->timeFlagDropped + (TIME_SECOND * 0.5)) > gameTime)
			return 0;
	}

	return 1;
}

/*
 * NAME :		customFlagLogic
 * DESCRIPTION :
 * 			Reimplements flag pickup logic but runs through our host authoritative logic.
 * NOTES :
 * ARGS : 
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void customFlagLogic(Moby* flagMoby)
{
	VECTOR t;
	int i;
	Player** players = playerGetAll();
	int gameTime = gameGetTime();
	GameOptions* gameOptions = gameGetOptions();
	flagPVars_t* pvars = (flagPVars_t*)flagMoby->pVar;

	// if flag moby or pvars don't exist, stop.
	if (!flagMoby || !pvars)
		return;

	flagTrackCarrier(flagMoby, pvars);

    // if flag state is not 1 (being picked up) and if flag is returning to base
    if (flagMoby->state != 1 || flagIsReturning(flagMoby))
        return;

    // flag is being picked up
    if (flagIsBeingPickedUp(flagMoby))
        return;
    
	// return to base if flag has been idle for 40 seconds and not already at base.
	if ((pvars->timeFlagDropped + (TIME_SECOND * 40)) < gameTime && !flagIsAtBase(flagMoby) && !flagIsAtBase(flagMoby)) {
		flagReturnToBase(flagMoby, 0, 0xff);
		flagClearTrackedLastCarrier(flagMoby);
		return;
	}

    for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
        Player* player = players[i];
        if (!player)
            continue;

        // Don't allow input from players whom are dead
        if (playerDeobfuscate((u32)&player->stateType, DEOBFUSCATE_MODE_STATE) == PLAYER_TYPE_DEATH)
            continue;

        // skip player if they've only been alive for < 180ms
        if (player->timers.timeAlive < 180)
            continue;

        // skip if player state is in vehicle and critterMode is on
		if (player->camera && player->camera->camHeroData.critterMode)
			continue;

    	// skip player if in vehicle
		if (player->vehicle && playerDeobfuscate((u32)&player->state, DEOBFUSCATE_MODE_STATE) == PLAYER_STATE_VEHICLE)
			continue;

        // skip if player is on teleport pad
		// AQuATOS BUG: player->ground.pMoby points to wrong area
		if (player->ground.pMoby && player->ground.pMoby->oClass == MOBY_ID_TELEPORT_PAD)
			continue;

		// player must be within 2 units of flag
		vector_subtract(t, flagMoby->position, player->playerPosition);
		float sqrDistance = vector_sqrmag(t);
		if (sqrDistance > (2*2))
			continue;

		if (!flagPickupDelayReady(flagMoby, pvars, player, gameTime))
			continue; // Gate here for flag pickup delay

		// player is on different team than flag and player isn't already holding flag
		if (player->mpTeam != pvars->team) {
			if (!player->flagMoby) {
				flagRequestPickup(flagMoby, player->mpIndex);
				return;
			}
		} else {
			// if player is on same team as flag and close enough to return it
			vector_subtract(t, pvars->basePos, flagMoby->position);
			float sqrDistanceToBase = vector_sqrmag(t);
			if (sqrDistanceToBase > 0.1) {
				flagRequestPickup(flagMoby, player->mpIndex);
				return;
			}
		}
	}
}

/*
 * NAME :		onRemoteClientRequestPickUpFlag
 * DESCRIPTION :
 * 			Handles when a remote client sends the CUSTOM_MSG_ID_FLAG_REQUEST_PICKUP message.
 * NOTES :
 * ARGS : 
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
int onRemoteClientRequestPickUpFlag(void * connection, void * data)
{
	int i;
	ClientRequestPickUpFlag_t msg;
	Player** players;
	memcpy(&msg, data, sizeof(msg));

	// ignore if not in game
	if (!isInGame() || !gameAmIHost())
		return sizeof(ClientRequestPickUpFlag_t);

	DPRINTF("remote player %d requested pick up flag %X at %d\n", msg.PlayerId, msg.FlagUID, msg.GameTime);

	// get list of players
	players = playerGetAll();

	// get remote player or ignore message
	Player** allRemote = playerGetAll();
	Player* remotePlayer = allRemote[msg.PlayerId];
	if (!remotePlayer)
		return sizeof(ClientRequestPickUpFlag_t);

	// get flag
	GuberMoby* gm = (GuberMoby*)guberGetObjectByUID(msg.FlagUID);
	if (gm && gm->Moby) {
		Moby* flagMoby = gm->Moby;
		flagPVars_t* pvars = (flagPVars_t*)flagMoby->pVar;
		if (pvars && flagPickupDelayReady(flagMoby, pvars, remotePlayer, gameGetTime()))
			flagHandlePickup(flagMoby, msg.PlayerId);
	}
	return sizeof(ClientRequestPickUpFlag_t);
}
/*
 * NAME :		patchCTFFlag
 * DESCRIPTION :
 * 			Patch CTF Flag update function with our own
 * NOTES :
 * ARGS : 
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchCTFFlag(void)
{
	if (!isInGame())
		return;

	VECTOR t;
	int i = 0;
	Player** players = playerGetAll();


	u32 flagFunc = 0;
	if (!patched.ctfLogic) {
		netInstallCustomMsgHandler(CUSTOM_MSG_ID_FLAG_REQUEST_PICKUP, &onRemoteClientRequestPickUpFlag);
		if (!flagFunc)
			flagFunc = GetAddress(&vaFlagUpdate_Func);
		
		if (flagFunc) {
			*(u32*)flagFunc = 0x03e00008;
			*(u32*)(flagFunc + 0x4) = 0x0000102D;
			FlushCache(0); // ensure execution does not use stale cached code
			FlushCache(2);
		}
		patched.ctfLogic = 1;
	}

	GuberMoby* gm = guberMobyGetFirst();
	while (gm) {
		if (gm->Moby) {
			switch (gm->Moby->oClass) {
				case MOBY_ID_CTF_RED_FLAG:
				case MOBY_ID_CTF_BLUE_FLAG:
				{
					customFlagLogic(gm->Moby);
					// Master * master = masterGet(gm->Guber.Id.UID);
					// if (master)
					// 	masterDelete(master);

					break;
				}
			}
		}
		gm = (GuberMoby*)gm->Guber.Next;
	}
}

/*
 * NAME :		gadgetMobyCreateHook
 * DESCRIPTION :
 * 			Replaces the hero gadget code's CreateMoby calls (hand slot, and both slot 1 mobys).
 * 			CreateMoby still returns a moby when its class is not loaded in this level: init_moby
 * 			leaves pClass NULL. The joint update then calls PostUpdateMoby on it, which reads
 * 			pClass + 0x48 with no check: blue screen, BadVAddr 0x48 (seen in Marcadia Palace,
 * 			EPC 0x0046ce54, hand slot of hero 0x003278c0).
 * 			Such a moby is deleted here and NULL returned, which the game already treats as
 * 			"could not spawn, retry later". A class that failed is not tried again this game,
 * 			so the slot does not create and delete a moby every frame.
 * NOTES :
 * 			Bakisi: equipgadgetmaybe 0x0050f488, calls at 0x0050f7a8, 0x0050fc60, 0x0050fcf0.
 * ARGS :
 * RETURN :
 * AUTHOR :
 */
#define GADGET_MOBY_MISSING_CLASSES_MAX		(16)
short gadgetMobyMissingClasses[GADGET_MOBY_MISSING_CLASSES_MAX];
int gadgetMobyMissingClassCount = 0;

Moby* gadgetMobyCreateHook(int oclass, int pvarSize)
{
	int i;

	for (i = 0; i < gadgetMobyMissingClassCount; ++i)
		if (gadgetMobyMissingClasses[i] == (short)oclass)
			return NULL;

	Moby* moby = mobySpawn(oclass, pvarSize);
	if (moby && !moby->pClass) {
		DPRINTF("gadget moby class %04X not loaded in this level, not spawned\n", oclass & 0xFFFF);
		mobyDestroy(moby);
		if (gadgetMobyMissingClassCount < GADGET_MOBY_MISSING_CLASSES_MAX)
			gadgetMobyMissingClasses[gadgetMobyMissingClassCount++] = (short)oclass;
		return NULL;
	}

	return moby;
}

/*
 * NAME :		patchGadgetMobyClassGuard
 * DESCRIPTION :
 * 			Hooks the hero gadget CreateMoby calls with gadgetMobyCreateHook.
 * NOTES :
 * 			The calls sit at fixed offsets from vaForceGadgetMobyCreation_Addr (same function).
 * 			Each one is checked to be a jal to CreateMoby before it is replaced.
 * ARGS :
 * RETURN :
 * AUTHOR :
 */
void patchGadgetMobyClassGuard(void)
{
	static const u32 offsets[] = { 0x2d4, 0x78c, 0x81c };
	int i;

	if (!isInGame() || patched.gadgetMobyClassGuard)
		return;

	u32 base = GetAddress(&vaForceGadgetMobyCreation_Addr);
	u32 createFunc = GetAddress(&vaMobyCreateFunc);
	if (!base || !createFunc)
		return;

	u32 jalCreate = 0x0C000000 | (createFunc >> 2);
	u32 jalHook = 0x0C000000 | ((u32)&gadgetMobyCreateHook >> 2);

	// only over the game's own calls (or our hook, if this level's code was already patched)
	for (i = 0; i < 3; ++i) {
		u32 op = *(u32*)(base + offsets[i]);
		if (op != jalCreate && op != jalHook)
			return;
	}

	gadgetMobyMissingClassCount = 0;
	for (i = 0; i < 3; ++i)
		HOOK_JAL(base + offsets[i], &gadgetMobyCreateHook);

	FlushCache(0);
	FlushCache(2);
	patched.gadgetMobyClassGuard = 1;
}

/*
 * NAME :		healthBoxRadar
 * DESCRIPTION :
 * 			Placeholder: draws a dot on the radar map at each health box, taken or not.
 * NOTES :
 * 			Same HUD widget pattern as radarInit in koth/game.c: one container under the radar root,
 * 			one rectangle per box, created once and reused. Boxes past HEALTH_BOX_RADAR_MAX are not drawn.
 * 			A box moby lives for the whole match: a pickup moves it to state 6, the respawn event back to 4
 * 			(FUN_00422c58 / event handler FUN_00422850, bakisi NTSC); it is only deleted at load (state 0)
 * 			when the mode has no health boxes, and mobyFindNextByOClass skips deleted mobies.
 * ARGS : 
 * RETURN :
 * AUTHOR :
 */
#define HEALTH_BOX_RADAR_MAX			(16)
#define HEALTH_BOX_RADAR_CONTAINER_ID	(0x48504200) // "HPB" -- unique vs KOTH/Juggernaut ids
#define HEALTH_BOX_RADAR_SPRITE			(SPRITE_HUD_DOT)
#define HEALTH_BOX_RADAR_COLOR			(0x8000ff00) // green (ABGR, as TEAM_COLORS)
#define HEALTH_BOX_RADAR_SIZE			(0.015)

static int healthBoxRadarInitialized = 0;

static void healthBoxRadarInit(void)
{
	int i;

	// Reuse the widgets once they exist; recreating them can corrupt the HUD tree.
	// Checked even when not initialized: after a patch reload mid-game the widgets from the old patch
	// are still in the HUD. Rebuild only when the HUD was torn down underneath us (map load/reset).
	if (hudSetFlags(HEALTH_BOX_RADAR_CONTAINER_ID, 1, true)) {
		healthBoxRadarInitialized = 1;
		return;
	}
	healthBoxRadarInitialized = 0;

	hudCreateContainer(HEALTH_BOX_RADAR_CONTAINER_ID);
	hudSetFlags(HEALTH_BOX_RADAR_CONTAINER_ID, 1, true);
	hudAddToContainer(HUD_RADAR_ROOT, HEALTH_BOX_RADAR_CONTAINER_ID);
	for (i = 0; i < HEALTH_BOX_RADAR_MAX; ++i) {
		HANDLE_ID id = HEALTH_BOX_RADAR_CONTAINER_ID + 1 + i;
		if (hudCreateRectangle(0.05, 0.05, HEALTH_BOX_RADAR_SIZE, HEALTH_BOX_RADAR_SIZE, id, HEALTH_BOX_RADAR_COLOR, HEALTH_BOX_RADAR_SPRITE))
			hudAddToContainer(HEALTH_BOX_RADAR_CONTAINER_ID, id);
		hudSetFlags(id, 1, false);
	}

	healthBoxRadarInitialized = 1;
}

void healthBoxRadar(void)
{
	float x, y;
	int count = 0;

	if (!isInGame()) {
		healthBoxRadarInitialized = 0;
		return;
	}

	healthBoxRadarInit();

	// one dot per box for the whole match
	Moby* moby = mobyListGetStart();
	while (count < HEALTH_BOX_RADAR_MAX && (moby = mobyFindNextByOClass(moby, MOBY_ID_HEALTH_BOX_MP))) {
		if (!mobyIsDestroyed(moby)) {
			HANDLE_ID id = HEALTH_BOX_RADAR_CONTAINER_ID + 1 + count;
			gfxWStoMapSpace(moby->position, &x, &y);
			if (x < 0) x = 0; else if (x > 1) x = 1;
			if (y < 0) y = 0; else if (y > 1) y = 1;
			hudSetPosition(x, y, id);
			hudSetFlags(id, 1, true);
			++count;
		}
		++moby;
	}

	// hide the slots without a box
	for (; count < HEALTH_BOX_RADAR_MAX; ++count)
		hudSetFlags(HEALTH_BOX_RADAR_CONTAINER_ID + 1 + count, 1, false);
}

/*
 * NAME :		patchQuickSelectTimer
 * DESCRIPTION :	Uses a timer for quick select, so I can fine tune the delay of opening it.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
int quickSelectTimer(int a0)
{
	if (config.quickSelectTimeDelay > 0) {
		if (QuickSelectTimeCurrent < config.quickSelectTimeDelay)
			++QuickSelectTimeCurrent;

		return QuickSelectTimeCurrent == config.quickSelectTimeDelay;
	}

	// return if quickSelectTimeDelay is off. 
	return ((int (*)(int))GetAddress(&vaQuickSelectCheck_Func))(a0);
}
void patchQuickSelectTimer(void)
{
	if (!patched.config.quickSelectTimeDelay) {
		HOOK_JAL(GetAddress(&vaQuickSelectCheck_Hook), &quickSelectTimer);
		patched.config.quickSelectTimeDelay = 1;
	}
	if (config.quickSelectTimeDelay) {
		Player* p = playerGetFromSlot(0);
		if (playerPadGetButtonUp(p, PAD_TRIANGLE))
			QuickSelectTimeCurrent = 0;
	}
}

extern void internal_wadGetSectors(int sector, int count, void* destination);

/*
 * NAME : runCampaignMusic
 * DESCRIPTION : Add campaign tracks using temporary heap conversion storage.
 * NOTES : Native music table storage is retained; publish only complete results.
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
void runCampaignMusic(void)
{
	static u16 totalTracks;
	static u8 retryFrames;
	const int customSector = 0x1d8a;
	const int multiplayerTracks = 14;
	static const u16 wadArray[][2] = {
		// wad, song per wad
		// Commented tracks/sectors are due to them being dialoge or messed up.
		{0x54d, 14}, // Multiplayer
		{0x3f9, 2}, // Veldin
		{0x403, 3}, // Florana
		{0x40d, 3}, // Starship Phoenix
		{0x417, 3}, // Marcadia
		{0x421, 4}, // Daxx (This doesn't have padding between music and dialog)
		{0x42b, 1}, // 
		{0x435, 4}, // Annihilation Nation
		{0x43f, 1}, // Aquatos
		{0x449, 1}, // Tyhrranosis
		{0x453, 1}, // Zeldrin Starport
		{0x45d, 1}, // Obani Gemini
		{0x467, 1}, // Blackwater City
		{0x471, 2}, // Holostar Studios
		{0x47b, 1}, // Koros
		{0x485, 1}, // Metropolis
		{0x48f, 1}, // Crash Site
		{0x499, 1}, // Aridia
		{0x4a3, 1}, // Quark's Hideout
		{0x4ad, 1}, // Mylon - Bioliterator
		{0x4b7, 2}, // Obani Draco
		{0x4c1, 1}, // Mylon - Command Center
		{0x4cb, 1}, // 
		{0x4d5, 1}, // Insomniac Museum
		// {0x4df, 0}, // 
		{0x4e9, 1}, // 
		{0x4f3, 1}, // 
		{0x4fd, 1}, // 
		{0x507, 1}, //
		{0x511, 1}, // 
		{0x51b, 1}, // 
		{0x525, 1}, // 
		{0x52f, 1}, // 
		{0x539, 1}, // 
		{0x543, 1}  // 
	};

	// Do not read disc headers repeatedly in the lobby or during overlay loading.
	if (!isInGame()) {
		retryFrames = 0;
		return;
	}
	int sector = musicGetSector();
	if (!sector)
		return;
	// Native level loading replaces the table/sector; rebuild for that new table.
	if (sector != customSector)
		totalTracks = 0;
	if (!config.enableSingleplayerMusic && !totalTracks)
		return;

	if (config.enableSingleplayerMusic && !totalTracks) {
		if (retryFrames) {
			--retryFrames;
			return;
		}
		retryFrames = 60;
		int i;
		int capacity = 0;
		for (i = 0; i < sizeof(wadArray) / sizeof(wadArray[0]); ++i)
			capacity += wadArray[i][1];
		// 0x1818 was the old scratch reservation at 0x00269300. Allocate it
		// instead, with a separate staging table so failed reads change nothing.
		u8* workspace = malloc(0x1818 + capacity * 0x10);
		if (!workspace)
			return;
		u32* converted = (u32*)(workspace + 0x1818);
		int count = 0;
		for (i = 0; i < sizeof(wadArray) / sizeof(wadArray[0]); ++i) {
			memset(workspace, 0, 0x1818);
			internal_wadGetSectors(wadArray[i][0], 1, workspace);
			u32 wadSector = ((u32*)workspace)[1];
			if (wadSector < customSector)
				break;
			int j;
			for (j = 0; j < wadArray[i][1]; ++j) {
				int offset = (i == 0 ? 0x8 : 0x18) + j * (i == 0 ? 0x10 : 0x20);
				// These WADs contain padding/mono entries between stereo songs.
				if (wadArray[i][0] == 0x403 && j == 2)
					offset = 0x60;
				if (wadArray[i][0] == 0x421 && j >= 2)
					offset = j == 2 ? 0x78 : 0xa8;
				u32* song = (u32*)(workspace + offset);
				if (!song[0] || !song[2] || !song[1] || song[1] != song[3])
					break;
				memcpy(converted + count * 4, song, 0x10);
				converted[count * 4] += wadSector - customSector;
				converted[count * 4 + 2] += wadSector - customSector;
				++count;
			}
			if (j != wadArray[i][1])
				break;
		}
		if (count == capacity) {
			memcpy(musicGetTrackTable(), converted, count * 0x10);
			musicSetSector(customSector);
			totalTracks = count;
		}
		free(workspace);
		if (!totalTracks)
			return;
		retryFrames = 0;
	}

	// The native maximum field is a count, not an inclusive upper bound.
	int trackCount = config.enableSingleplayerMusic ? totalTracks : multiplayerTracks;
	*(int*)musicTrackRangeMin() = 4;
	*(int*)musicTrackRangeMax() = trackCount - 4;
	music_Globals* music = musicGetGlobals();
	if (music->play.track == -1 && music->play.status == 0 && !music->off) {
		int track = randRangeInt(4, trackCount - 1);
		musicPlayTrack(track * 2, MUSIC_FLAG_KEEP_PLAYING_AFTER, 1024);
	}
	int skipTrack = 0;
	if (config.enableSingleplayerMusic) {
		// Campaign bodies loop; queue another song through the native fade path.
		skipTrack = music->play.track >= multiplayerTracks * 2 &&
			music->play.remain <= 0x3000 &&
			music->play.queuelen == MUSIC_QUEUELEN_PLAYING &&
			music->play.status == MUSIC_STATUS_KEEP_PLAYING_AFTER;
		if (padGetButtonDown(0, PAD_UP | PAD_R3) > 0)
			skipTrack = 1;
	} else {
		skipTrack = music->play.track >= multiplayerTracks * 2;
	}
	if (skipTrack && music->transition_track == -1 && music->transition == 0) {
		int track = randRangeInt(4, trackCount - 1);
		if (track * 2 == music->play.track)
			track = track + 1 < trackCount ? track + 1 : 4;
		musicQueueTrack(track * 2, -1);
	}
}

/*
 * NAME :		patchCameraPull
 * DESCRIPTION :	Disables Camera Pull for player weapons
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchCameraPull(void)
{

	Player* p = playerGetFromSlot(0);
	// p->fps.vars.cameraZ.target_slowness_factor_quick = 0; // doesn't do anything
	// p->fps.vars.cameraZ.target_slowness_factor_aim = 0; // how much aim assist "locks onto" enemies X/horizontally
	// p->fps.vars.cameraY.target_slowness_factor = 0; // how much aim assist "locks onto" enemies Y/vertically
	p->fps.vars.cameraY.strafe_turn_factor = 0; // camera pull var 1
	p->fps.vars.cameraY.strafe_tilt_factor = 0; //camera pull var 2
}

/*
 * NAME :		patchDisableWrenchAimAssist
 * DESCRIPTION :	Apply or restore the wrench aim-assist instruction.
 * NOTES : Only modify the verified native instruction or its disabled NOP.
 * ARGS : 
 * RETURN :
 * AUTHOR :			JelloGiant
 */
void patchDisableWrenchAimAssist(void)
{
	u32 address = GetAddress(&vaDisableWrenchAimAssist_Addr);
	if (!address)
		return;

	u32 original = 0xae111064; // sw s1,0x1064(s0), verified in both regions.
	u32 current = *(u32*)address;
	u32 replacement = config.wrenchAimAssist ? 0 : original;
	if ((current == original || current == 0) && current != replacement) {
		POKE_U32(address, replacement);
		FlushCache(0);
		FlushCache(2);
	}
}

/*
 * NAME :		teamInfo
 * DESCRIPTION :	Displays teamate health and cycle weapon upgrade status
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			JelloGiant
 */
void teamInfo(void)
{
	float height_start = SCREEN_HEIGHT;
	float height_step = SCREEN_HEIGHT / 18;
	float width_start = SCREEN_WIDTH / 20;
	int misc_pad = 3; // misc aligning and spacing
	u32 icon_colors[2] = {0x80C0C0C0, 0x50d04040}; //v1, v2
	Player* localPlayer = playerGetFromSlot(0);
	GameSettings * gameSettings = gameGetSettings();
	if (!localPlayer || !localPlayer->isLocal || !localPlayer->pMoby)
		return;
	int teamColor = localPlayer->mpTeam;
	Player ** players = playerGetAll();
	int i;
	float height_spacing = 1; // teamates listed vertically
	char name [5]; // first 4 chars of name will be displayed
	char buf[9]; // 4 chars + space + 1-3 digits of health + null terminator
	for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
		Player* p = players[i];
		if (p && !p->isLocal && p->mpTeam == teamColor && p->pNetPlayer && p->pNetPlayer->pNetPlayerData) {
			int raw_upgrades = p->pNetPlayer->pNetPlayerData->rank[1];
			int flux_color  = icon_colors[(raw_upgrades & 0x080000 ? 1 : 0)];
			int blitz_color = icon_colors[(raw_upgrades & 0x040000 ? 1 : 0)];
			int gbomb_color = icon_colors[(raw_upgrades & 0x200000 ? 1 : 0)];
			strncpy(name, gameSettings->PlayerNames[p->mpIndex], 4);
			name[4] = '\0';
			sprintf(buf, "%s %d", name, playerMapHealth(p->pNetPlayer->pNetPlayerData->hitPoints));
			gfxScreenSpaceText(misc_pad,height_start - (height_step * height_spacing) + misc_pad, .8, .8, 0x8069cbf2, buf, -1, 0, FONT_BOLD);
			gfxDrawHUDIcon(SPRITE_WEAPON_GRAVITY_BOMB, width_start * 3, height_start - (height_step * height_spacing), 16, gbomb_color);
			gfxDrawHUDIcon(SPRITE_WEAPON_GLITZ_GUN, width_start * 4 , height_start - (height_step * height_spacing), 16, blitz_color);
			gfxDrawHUDIcon(SPRITE_WEAPON_FLUX_RIFLE_4, width_start * 5, height_start - (height_step * height_spacing), 16, flux_color);
			if (p->flagMoby) {
				gfxDrawHUDIcon(SPRITE_FLAG, width_start * 6, height_start - (height_step * height_spacing), 16, icon_colors[0]);
			}
			height_spacing +=1;
		}
	}
}

/*
 * NAME :		onClientVoteToEndStateUpdateRemote
 * DESCRIPTION :
 * 			Receives when the host updates the vote to end state.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
int onClientVoteToEndStateUpdateRemote(void * connection, void * data)
{
	memcpy(&voteToEndState, data, sizeof(voteToEndState));
	return sizeof(voteToEndState);
}

/*
 * NAME :		onClientVoteToEndRemote
 * DESCRIPTION :
 * 			Receives when another client has voted to end.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
int onClientVoteToEndRemote(void * connection, void * data)
{
	int playerId;
	memcpy(&playerId, data, sizeof(playerId));
	onClientVoteToEnd(playerId);
	return sizeof(playerId);
}

/*
 * NAME :		onClientVoteToEnd
 * DESCRIPTION :
 * 			Handles when a client votes to end.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void onClientVoteToEnd(int playerId)
{
	int i;
	GameSettings* gs = gameGetSettings();
	if (!gs) return;
	if (!gameAmIHost()) return;

	// set
	voteToEndState.Votes[playerId] = 1;

	// tally votes
	voteToEndState.Count = 0;
	for (i = 0; i < GAME_MAX_PLAYERS; ++i)
		if (voteToEndState.Votes[i]) voteToEndState.Count += 1;

	// set timeout
	if (voteToEndState.TimeoutTime <= 0)
		voteToEndState.TimeoutTime = gameGetTime() + TIME_SECOND*30;

	// send update
	netBroadcastCustomAppMessage(netGetDmeServerConnection(), CUSTOM_MSG_ID_VOTE_TO_END_STATE_UPDATED, sizeof(voteToEndState), &voteToEndState);
	DPRINTF("End player:%d timeout:%d\n", playerId, voteToEndState.TimeoutTime - gameGetTime());
}

/*
 * NAME :		sendClientVoteForEnd
 * DESCRIPTION :
 * 			Broadcasts to all other clients in lobby that this client has voted to end.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void sendClientVoteForEnd(void)
{
	Player* p1 = playerGetFromSlot(0);
	if (!p1) return;

	int playerId = p1->mpIndex;
	if (!gameAmIHost()) {
		netSendCustomAppMessage(netGetDmeServerConnection(), -1, CUSTOM_MSG_ID_PLAYER_VOTED_TO_END, 4, &playerId);
	} else {
		onClientVoteToEnd(playerId);
	}
}

/*
 * NAME :		voteToEndNumberOfVotesRequired
 * DESCRIPTION :
 * 			Returns the number of votes required for the vote to pass.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
int voteToEndNumberOfVotesRequired(void)
{
	GameSettings* gs = gameGetSettings();
	GameData* gameData = gameGetData();
	int i;
	int playerCount = 0;

	for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
		if (gs->PlayerClients[i] >= 0) playerCount += 1;
	}

	// if (gameData->NumTeams > 2)
	// 	return playerCount;
	// else
	return (int)(playerCount * 0.60);
}

/*
 * NAME :		runVoteToEndLogic
 * DESCRIPTION :
 * 			Handles all logic related to when a team Ends.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void runVoteToEndLogic(void)
{
	if (!isInGame()) { patchStateContainer.voteToEndPassed = 0; memset(&voteToEndState, 0, sizeof(voteToEndState)); return; }
	if (gameHasEnded()) return;
	if (voteToEndState.Count <= 0 || voteToEndState.TimeoutTime <= 0) return;

	int i;
	int gameTime = gameGetTime();
	GameData* gameData = gameGetData();
	GameSettings* gs = gameGetSettings();
	Player* player = playerGetFromSlot(0);
	char buf[64];

	int votesNeeded = voteToEndNumberOfVotesRequired();
	if (voteToEndState.Count >= votesNeeded && gameAmIHost()) {
		// reset
		// pass to modules
		patchStateContainer.voteToEndPassed = 1;
		// end game
		gameEnd(4);
		return;
	}
	
	if (voteToEndState.TimeoutTime > gameTime) {
		int haveVoted = 0;
		if (player)
			haveVoted = voteToEndState.Votes[player->mpIndex];

		// draw
		int secondsLeft = (voteToEndState.TimeoutTime - gameTime) / TIME_SECOND;
		char* buttonCombo = "(\x18+\x19) ";
		snprintf(buf, sizeof(buf), "%sVote to End (%d/%d)    %d...", haveVoted ? "" : buttonCombo, voteToEndState.Count, votesNeeded, secondsLeft);
		gfxScreenSpaceText(12, SCREEN_HEIGHT - 18, 1, 1, 0x80000000, buf, -1, 0, FONT_BOLD);
		gfxScreenSpaceText(10, SCREEN_HEIGHT - 20, 1, 1, 0x80FFFFFF, buf, -1, 0, FONT_BOLD);
			
		// vote to end
		if (!haveVoted && padGetButtonDown(0, PAD_L3 | PAD_R3) > 0)
    		sendClientVoteForEnd();
	
	} else if (gameAmIHost() && voteToEndState.TimeoutTime < gameTime) {
		// reset
		memset(&voteToEndState, 0, sizeof(voteToEndState));
		netBroadcastCustomAppMessage(netGetDmeServerConnection(), CUSTOM_MSG_ID_VOTE_TO_END_STATE_UPDATED, sizeof(voteToEndState), &voteToEndState);
	}
}

/*
 * NAME :		handleGadgetEvent
 * DESCRIPTION :
 * 			Reads gadget events and patches them if needed.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void handleGadgetEvents(int player, char gadgetEventType, int dispatchTime, short gadgetId, int gadgetType, struct tNW_GadgetEventMessage * message)
{
	// Force all incoming weapon shot events to happen immediately.
	const int MAX_DELAY = TIME_SECOND * 0;

	if (message) {
		// put clamp on max delay
		// (message->ActiveTime is the real time field now, see tNW_GadgetEventMessage. before the struct was
		// fixed this wrote the time over the message's TargetUID, which is why the flux needed a special case.)
		int delta = dispatchTime - gameGetTime();
		if (delta > MAX_DELAY) {
			dispatchTime = gameGetTime() + MAX_DELAY;
			message->ActiveTime = dispatchTime;
		} else if (delta < 0) {
			dispatchTime = gameGetTime() - 1;
			message->ActiveTime = dispatchTime;
		}
	} else if (dispatchTime < 0) {
		dispatchTime = gameGetTime() - TIME_SECOND;
	}

/*
	DPRINTF("handleGadgetEvents called with:\n");
	DPRINTF("  player: %08x\n", player);
	DPRINTF("  gadgetEventType: %d\n", (int)gadgetEventType);
	DPRINTF("  dispatchTime: %d\n", dispatchTime);
	DPRINTF("  gadgetId: %d\n", gadgetId);
	DPRINTF("  gadgetType: %d\n", gadgetType);

	if (message) {
			DPRINTF("  message:\n");
			DPRINTF("    GadgetId: %d\n", message->GadgetId);
			DPRINTF("    PlayerIndex: %d\n", (int)message->PlayerIndex);
			DPRINTF("    GadgetEventType: %d\n", (int)message->GadgetEventType);
			DPRINTF("    ActiveTime: %d\n", message->ActiveTime);
			DPRINTF("    TargetUID: %u\n", message->TargetUID);
			DPRINTF("    FiringLoc: [%.2f, %.2f, %.2f]\n",
							message->FiringLoc[0], message->FiringLoc[1], message->FiringLoc[2]);
			DPRINTF("    TargetDir: [%.2f, %.2f, %.2f]\n",
							message->TargetDir[0], message->TargetDir[1], message->TargetDir[2]);
			DPRINTF("Broadcasting message from: %p\n", (void*)handleGadgetEvents);
	} else {
			DPRINTF("  message: NULL\n");
	}
*/
	// run base command
	((void (*)(int, char, int, short, int, struct tNW_GadgetEventMessage*))GetAddress(&vaGadgetEventFunc))(player, gadgetEventType, dispatchTime, gadgetId, gadgetType, message);
}

void patchGadgetEvents(void)
{
	if (patched.gadgetEvents)
		return;

	HOOK_JAL(GetAddress(&vaGadgetEventHook), &handleGadgetEvents);
	patched.gadgetEvents = 1;
}

/*
 * NAME :		hypershotGetButton
 * DESCRIPTION :
 * 				Retruns the needed value for the hysershot button config
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
int hypershotGetButton(void)
{
	static const u16 buttons[] = { PAD_CIRCLE, PAD_LEFT, PAD_DOWN, PAD_RIGHT, PAD_UP, PAD_L3, PAD_R3 };
	int setting = config.hypershotEquipButton;
	return setting >= 1 && setting <= COUNT_OF(buttons) ? buttons[setting - 1] : 0;
}

/*
 * NAME :		hypershotEquipBehavior
 * DESCRIPTION :
 * 				Handles the hypershot equip behavior
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void hypershotEquipButton(void)
{
	// Force weaposn to only be taken out with only R1, and not both R1 or Circle.
	if (!patched.config.hypershotEquipButton && hypershotGetButton() == PAD_CIRCLE) {
		u32 a = GetAddress(&vaHypershotEquipButton_bits);
		u32 pad = 0x24020000 | 0x8;
		POKE_U32(a, pad);
		POKE_U32(a + 0x4, pad);
		patched.config.hypershotEquipButton = 1;
	}
	// get Player 1 struct
	Player *p = playerGetFromSlot(0);
	// if player is found and presses needed button, equip hypershot.
	if (p && playerPadGetButtonDown(p, hypershotGetButton()) > 0)
		playerEquipWeapon(p, GADGET_ID_SWINGSHOT);
}

int remapButtons(pad)
{
	// disable the default action for the chosen hypershot button.
	if (config.hypershotEquipButton) {
		u16 hypershot = hypershotGetButton();
		if (hypershotGetButton() != PAD_CIRCLE) {
			if ((pad & hypershot) == 0)
				return 0xffff & (pad | hypershot);
		}
	}

	if (config.disableDpadMovement) {
		// Make a mask of the bits we want to filter
		u16 mask = (PAD_LEFT | PAD_RIGHT | PAD_UP | PAD_DOWN);
		// only grab the mask filter from the pad
		u16 dpad = (pad ^ mask) & 0x00f0;
		// if any dpad button is pressed, return data as if it's not pressed.
		if ((dpad & pad) == 0)
			return 0xffff & (pad | dpad);
	}


	switch (pad ^ 0xffff) {
		// EXAMPLE: if Presssing X, return by telling it to press circle instead.
		// case PAD_CROSS:
		// 	return PAD_CIRCLE ^ (0xffff & (pad | PAD_CROSS));

		default: return pad;

	}
}

void patchSceReadPad_memcpy(void * destination, void * source, int num)
{
	Player * player = playerGetFromSlot(0);
	// make sure the pause menu is not open.  this way the pause menu can still be used.
	// Also check to see is player is alive, if not, don't run.  (used for Siege if picking node to spawn at)
	if (player && !player->pauseOn  && !playerIsDead(player)) {
		u32 paddata = (void*)((u32)source + 0x2);
		// edit the pad data.
		*(u16*)paddata = remapButtons(*(u16*)paddata);
	}
	// finish up by running the original function we took over.
	memcpy(destination, source, num);
}

/*
 * NAME :		patchLoadingPopup_isConfigMenuOpen
 * DESCRIPTION :
 * 				If patch menu is open, do not show the loading popup.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
int patchLoadingPopup_isConfigMenuOpen(void* a0, long a1)
{
	// if patch menu is open, return 0 to not show the loading popup.
	if (isConfigMenuActive)
		return 0;

	// return base if config menu isn't open.
	#if UYA_PAL
	int r = ((int (*)(void *, long))0x006cea18)(a0, a1);
	#else
	int r = ((int (*)(void *, long))0x006cc290)(a0, a1);
	#endif
	return r;
}
/*
 * NAME :		patchLoadingPopup
 * DESCRIPTION :
 * 				Hooks "patchLoadingPopup_isConfigMenuOpen"
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchLoadingPopup(void)
{
	if (patched.loadingPopup)
		return;

	#if UYA_PAL
	HOOK_JAL(0x006c40e0, &patchLoadingPopup_isConfigMenuOpen);
	#else
	HOOK_JAL(0x006c15c8, &patchLoadingPopup_isConfigMenuOpen);
	#endif

	patched.loadingPopup = 1;
}

/*
 * NAME :		runPlayerPositionSmooth
 * DESCRIPTION :
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void runPlayerPositionSmooth(void)
{
	static VECTOR smoothVelocity[GAME_MAX_PLAYERS];
	static int applySmoothVelocityForFrames[GAME_MAX_PLAYERS];

	Player ** players = playerGetAll();
	int i;
	for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
		Player* p = players[i];
		if (p && !p->isLocal && p->pMoby) {
			// determine if the player has strayed too far from the remote player's position
			// it is critical that we run this each frame, regardless if we're already smoothing the player's velocity
			// in case something has changed, we want to recalcuate the smooth velocity instantly
			// instead of waiting for the (possibly) 10 smoothing frames to complete
    		if (p->pNetPlayer && p->pNetPlayer->pNetPlayerData) {
				VECTOR dt = {0, 0, 0, 0};
				VECTOR rPos = {0, 0, 0, 0};
				VECTOR lPos = {0, 0, 1, 0};
				vector_copy(dt, (float*)(p->RemoteHero.syncPosDifference));
				vector_copy(rPos, (float*)(p->RemoteHero.receivedSyncPos));

				// apply when remote player's simulated position
				// is more than 2 units from the received position
				// at the time of receipt
				// meaning, this value only updates when receivedSyncPos (0x4d40) is updated
				// not every tick
				float dist = vector_length(dt);
				if (dist > 2) {
					// reset syncPosDifference
					// since it updates every 4 frames (I think)
					// and we don't want to run this 4 times in a row on the same data
					vector_write((float*)(p->RemoteHero.syncPosDifference), 0);

					// we want to apply this delta over multiple frames for the smoothest result
					// however there are cases where we want to teleport
					// in cases where the player has fallen under the ground on our screen
					// we want to teleport them back up, since gravity will counteract our interpolation
					int applyOverTicks = 10;
					rPos[2] += 1;
					vector_add(lPos, lPos, p->playerPosition);
					if (dt[2] > 0 && (dt[2] / dist) > 0.8 && CollLine_Fix(lPos, rPos, 2, p->pMoby, 0)) {
						applyOverTicks = 1;
					}

					// indicate number of ticks to apply additives over
					// scale dt by number of ticks to add
					// so that we add exactly dt over those frames
					applySmoothVelocityForFrames[i] = applyOverTicks;
					vector_scale(smoothVelocity[i], dt, 1.0 / applyOverTicks);
				}
			}
			// apply adds
			if (applySmoothVelocityForFrames[i] > 0) {
				vector_add(p->playerPosition, p->playerPosition, smoothVelocity[i]);
				vector_copy(p->pMoby->position, p->playerPosition);
				--applySmoothVelocityForFrames[i];
			}
		}
	}
}

/*
 * NAME :		runPlayerSync
 * DESCRIPTION: Runs various functions to help smooth players movements.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void runPlayerSync(void)
{
	runPlayerPositionSmooth();
}

/*
 * NAME :		patchHideFluxReticle
 * DESCRIPTION :
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchHideFluxReticle(void)
{
	if (patched.config.hideFluxReticle == config.hideFluxReticle)
		return;
 
	Moby* mobyStart = mobyListGetStart();
	Moby* mobyEnd = mobyListGetEnd();
	while (mobyStart < mobyEnd) {
		if (mobyStart->oClass == MOBY_ID_WEAPON_FLUX_RIFLE) {
			int reticule = ((u32)mobyStart->pUpdate + 0x3ac);
			if (mobyStart->pUpdate && *(u32*)reticule != 0) {
				*(u32*)reticule = 0x24040000 | config.hideFluxReticle;
				patched.config.hideFluxReticle = config.hideFluxReticle;
			}
			break;
		}
		++mobyStart;
	}
}

static u32 fluxColorList[15] = {
	0x00804000,     // Vanilla      (128,64,0)
	0x000000FA,     // Red          (250,0,0)
	0x0000F200,     // Green        (0,242,0)
	0x00FF0000,     // Blue         (0,0,255)
	0x00000000,     // Black        (0,0,0)
	0x00FFFFFF,     // White        (255,255,255)
	0x00800080,     // Purple       (128,0,128)
	0x00AC5AFF,     // Pink         (255,90,172)
	0x0000FFFF,     // Yellow       (255,255,0)
	0x00FFA000,     // Light Blue   (0,160,255)
	0x0035C835,     // Light Green  (53,200,53)
	0x004747FF,     // Light Red    (255,71,71)
	0x0000007D,     // Dark Red     (125,0,0)
	0x00005A00,     // Dark Green   (0,90,0)
	0x008B0000,     // Dark Blue    (0,0,139)
};

/*
 * NAME :		applyFluxBeamColor
 * DESCRIPTION :	Writes a colour into the beam trail's three colour pairs.
 * NOTES :
 *          The trail builds the colour from two immediates; only the immediate halves
 *          are replaced because the register numbers differ between builds.
 * ARGS :
 *          anchor: the base `lui` of the beam renderer
 *          color:  0x00RRGGBB
 * RETURN :
 * AUTHOR :			Philip762
 */
static void applyFluxBeamColor(u32 anchor, u32 color)
{
	u32 want;

	want = (*(u32*)(anchor + 0x00) & 0xFFFF0000) | (color >> 16);
	POKE_U32(anchor + 0x00, want);

	want = (*(u32*)(anchor + 0x0C) & 0xFFFF0000) | (color & 0xFFFF);
	POKE_U32(anchor + 0x0C, want);

	want = (*(u32*)(anchor + 0x38) & 0xFFFF0000) | (color >> 16);
	POKE_U32(anchor + 0x38, want);

	want = (*(u32*)(anchor + 0x40) & 0xFFFF0000) | (color & 0xFFFF);
	POKE_U32(anchor + 0x40, want);

	want = (*(u32*)(anchor + 0x44) & 0xFFFF0000) | (color >> 16);
	POKE_U32(anchor + 0x44, want);

	want = (*(u32*)(anchor + 0x4C) & 0xFFFF0000) | (color & 0xFFFF);
	POKE_U32(anchor + 0x4C, want);
}

/*
 * NAME :		applyFluxGlowColor
 * DESCRIPTION :	Writes a colour into the beam's four glow colour pairs.
 * ARGS :
 *          anchor: the base `lui` of the beam renderer
 *          color:  0x00RRGGBB
 * RETURN :
 * AUTHOR :			Philip762
 */
static void applyFluxGlowColor(u32 anchor, u32 color)
{
	static const u16 sites[4][2] = {
		{ 0x668, 0x66C },
		{ 0x754, 0x760 },
		{ 0x844, 0x850 },
		{ 0x9A0, 0x9AC },
	};
	u32 want;
	int i;

	for (i = 0; i < 4; ++i) {
		want = (*(u32*)(anchor + sites[i][0]) & 0xFFFF0000) | (color >> 16);
		POKE_U32(anchor + sites[i][0], want);

		want = (*(u32*)(anchor + sites[i][1]) & 0xFFFF0000) | (color & 0xFFFF);
		POKE_U32(anchor + sites[i][1], want);
	}
}

/*
 * NAME :		fluxMapInScope
 * DESCRIPTION :	Returns 1 when this build has a verified beam anchor.
 */
static int fluxMapInScope(void)
{
	return GetAddress(&vaFluxBeamColor) != 0;
}

#define FLUX_SHOT_OWNER_OFFSET (0x3C)

static const u32 fluxBeamVanilla = 0x00804000;
static const u32 fluxGlowVanilla = 0x00804020;

static char fluxPlayerBeam[GAME_MAX_PLAYERS];
static char fluxPlayerGlow[GAME_MAX_PLAYERS];

/* Last colours sent; -1 forces the first in-game tick to broadcast. */
static int fluxColorLastBeam = -1;
static int fluxColorLastGlow = -1;

/*
 * NAME :		fluxColorResolve
 * DESCRIPTION :	Resolves beam and glow preset indices into colour words.
 * NOTES :
 *          Index 0 (or an out of range index) is the engine's vanilla colour.
 * ARGS :
 *          beam/glow:        preset indices
 *          outBeam/outGlow:  receive the colour words
 * RETURN :
 * AUTHOR :			Philip762
 */
static void fluxColorResolve(int beam, int glow, u32 *outBeam, u32 *outGlow)
{
	if (beam < 0 || beam >= 14)
		beam = 0;
	else if (beam >= 4)
		beam++; /* the shot list skips the palette's Black entry */

	*outBeam = (beam > 0 && beam < 15) ? fluxColorList[beam] : fluxBeamVanilla;
	*outGlow = (glow > 0 && glow < 15) ? fluxColorList[glow] : fluxGlowVanilla;
}

/*
 * NAME :		fluxPlayerIndexFromPtr
 * DESCRIPTION :	Maps a Player to the id its colours are stored under.
 * NOTES :
 *          The id is the engine's camera settings index (PlayerId), the same value
 *          the send path broadcasts. It is range checked because it comes from a
 *          moby's pVar block.
 * ARGS :
 *          owner: the player to identify
 * RETURN :		player id (0..GAME_MAX_PLAYERS-1), or -1
 * AUTHOR :			Philip762
 */
static int fluxPlayerIndexFromPtr(Player *owner)
{
	int id;

	if (owner == 0)
		return -1;

	id = (int)owner->fps.vars.camSettingsIndex;

	if (id < 0 || id >= GAME_MAX_PLAYERS)
		return -1;

	return id;
}

/*
 * NAME :		onFluxColorsRemote
 * DESCRIPTION :	Stores a broadcast colour choice for one player.
 * ARGS :
 *          connection: unused
 *          data:       PlayerFluxColors_t
 * RETURN :		payload size
 * AUTHOR :			Philip762
 */
int onFluxColorsRemote(void *connection, void *data)
{
	PlayerFluxColors_t *msg = (PlayerFluxColors_t*)data;

	(void)connection;

	if (data == 0)
		return sizeof(PlayerFluxColors_t);

	if (msg->PlayerIdx < 0 || msg->PlayerIdx >= GAME_MAX_PLAYERS)
		return sizeof(PlayerFluxColors_t);

	fluxPlayerBeam[(int)msg->PlayerIdx] = msg->Beam;
	fluxPlayerGlow[(int)msg->PlayerIdx] = msg->Glow;

	return sizeof(PlayerFluxColors_t);
}

/*
 * NAME :		patchFluxColorSync
 * DESCRIPTION :	Broadcasts the local player's Flux colours to the other clients.
 * NOTES :
 *          Sent when the config changes; the sender identifies itself with its
 *          camera settings index (PlayerId).
 * ARGS :
 * RETURN :
 * AUTHOR :			Philip762
 */
void patchFluxColorSync(void)
{
	void *connection = netGetDmeServerConnection();
	Player *local = playerGetFromSlot(0);
	PlayerFluxColors_t msg;
	int beam = config.fluxShotColor;
	int glow = config.fluxGlowColor;
	int playerId;

	if (!isInGame())
		return;

	if (!fluxMapInScope())
		return;

	if (connection == 0 || local == 0)
		return;

	if (beam == fluxColorLastBeam && glow == fluxColorLastGlow)
		return;

	fluxColorLastBeam = beam;
	fluxColorLastGlow = glow;

	playerId = (int)local->fps.vars.camSettingsIndex;
	if (playerId < 0 || playerId >= GAME_MAX_PLAYERS)
		return;

	msg.PlayerIdx = (char)playerId;
	msg.Beam = (char)beam;
	msg.Glow = (char)glow;
	netBroadcastCustomAppMessage(connection, CUSTOM_MSG_ID_PLAYER_FLUX_COLORS,
	                             sizeof(msg), &msg);
}

#define FLUX_REG_MAX 0x40
#define FLUX_REGDRAW_ARR_GAP     (0x100)
#define FLUX_REGDRAW_MAX     (0x40)

/* Destination of the RunDrawRoutines call the dispatch hook replaced. */
static u32 fluxDispatchTarget = 0;

typedef struct {
	Moby *moby;
	void (*callback)(Moby*);
} FluxRegEntry_t;

static FluxRegEntry_t fluxRegTable[FLUX_REG_MAX];

static FluxRegEntry_t *fluxRegSlot(Moby *moby)
{
	return &fluxRegTable[((u32)moby >> 4) & (FLUX_REG_MAX - 1)];
}

/* The original draw callback for a moby we wrapped, or 0. */
static void (*fluxRegLookup(Moby *moby))(Moby*)
{
	FluxRegEntry_t *e;

	if (moby == 0)
		return 0;

	e = fluxRegSlot(moby);
	if (e->moby != moby)
		return 0;

	return e->callback;
}

/* Set while a remote shot's colours are in the immediates. */
static int fluxColorSwapped = 0;

/*
 * Per-frame snapshot of the addresses the draw phase needs, taken in the update phase
 * (GetAddress is indexed by the current map and must not be called from the draw phase).
 */
static int fluxScopeCached = 0;
static u32 fluxShotDrawCached = 0;
static u32 fluxBeamAnchorCached = 0;
static u32 fluxRegDrawCached = 0;
static u32 fluxRegDrawFuncsCached = 0;

/*
 * NAME :		fluxApplyOwnerColors
 * DESCRIPTION :	Writes a shot owner's colours into the beam and glow immediates.
 * NOTES :
 *          Returns 1 if it wrote, 0 for a local or unknown owner (the configured
 *          colours are already in the immediates then).
 * ARGS :
 *          anchor: address of the beam colour immediates
 *          owner:  the player who fired the shot
 * RETURN :		1 if the immediates were changed
 * AUTHOR :			Philip762
 */
static int fluxApplyOwnerColors(u32 anchor, Player *owner)
{
	u32 beam;
	u32 glow;
	int slot;

	if (anchor == 0 || owner == 0 || owner->isLocal)
		return 0;

	if (!config.fluxOtherColors)
		return 0;

	slot = fluxPlayerIndexFromPtr(owner);
	if (slot < 0)
		return 0;

	fluxColorResolve(fluxPlayerBeam[slot], fluxPlayerGlow[slot], &beam, &glow);
	applyFluxBeamColor(anchor, beam);
	applyFluxGlowColor(anchor, glow);
	fluxColorSwapped = 1;

	return 1;
}

/*
 * NAME :		fluxRestoreLocalIfSwapped
 * DESCRIPTION :	Puts the local player's colours back after a remote shot has drawn.
 * NOTES :
 *          Must run after the original draw call: the beam and glow renderers are
 *          called from inside it.
 * ARGS :
 * RETURN :
 * AUTHOR :			Philip762
 */
static void fluxRestoreLocalIfSwapped(void)
{
	u32 anchor;
	u32 beam;
	u32 glow;

	if (!fluxColorSwapped)
		return;

	fluxColorSwapped = 0;

	anchor = fluxBeamAnchorCached;
	if (anchor == 0)
		return;

	fluxColorResolve(config.fluxShotColor, config.fluxGlowColor, &beam, &glow);
	applyFluxBeamColor(anchor, beam);
	applyFluxGlowColor(anchor, glow);
}

/*
 * NAME :		onFluxShotDraw
 * DESCRIPTION :	Draws the Flux shot, with the firing player's colours when remote.
 * NOTES :
 *          Writes the owner's colours into the immediates before the original draw
 *          call and restores the local colours after it. A local shot is left alone.
 * ARGS :
 *          moby:     the shot
 *          original: the engine's own shot draw callback
 * RETURN :
 * AUTHOR :			Philip762
 */
static void onFluxShotDraw(Moby *moby, void (*original)(Moby*))
{
	int swapped = 0;

	if (moby == 0) {
		if (original != 0)
			original(moby);
		return;
	}

	if (moby->pVar != 0) {
		Player *owner = *(Player**)((char*)moby->pVar + FLUX_SHOT_OWNER_OFFSET);
		if (owner != 0 && !owner->isLocal)
			swapped = fluxApplyOwnerColors(fluxBeamAnchorCached, owner);
	}

	if (original != 0)
		original(moby);

	if (swapped)
		fluxRestoreLocalIfSwapped();
}

/*
 * NAME :		onFluxDrawWrapper
 * DESCRIPTION :	The draw callback the engine calls instead of the shot's own one.
 * ARGS :
 *          moby: the shot
 * RETURN :
 * AUTHOR :			Philip762
 */
static void onFluxDrawWrapper(Moby *moby)
{
	void (*original)(Moby*) = fluxRegLookup(moby);

	if (original == 0) {
		original = (void (*)(Moby*))fluxShotDrawCached;
		if (original == 0)
			return;

		{
			FluxRegEntry_t *e = fluxRegSlot(moby);
			e->moby = moby;
			e->callback = original;
		}
	}

	onFluxShotDraw(moby, original);
}

/*
 * NAME :		fluxRunDrawScan
 * DESCRIPTION :	Redirects the registered Flux shot draw callbacks to onFluxDrawWrapper.
 * NOTES :
 *          Called right before the engine dispatches the registered draw table: the
 *          table is rebuilt (count zeroed, entries re-registered) every frame, so a
 *          write made from the update phase does not survive.
 * ARGS :
 * RETURN :
 * AUTHOR :			Philip762
 */
static void fluxRunDrawScan(void)
{
	volatile u32 *funcs;
	volatile u32 *mobys;
	u32 shotDraw = fluxShotDrawCached;
	u32 base = fluxRegDrawCached;
	u32 funcsAddr = fluxRegDrawFuncsCached;
	u32 count;
	u32 i;

	if (!fluxScopeCached || shotDraw == 0 || base == 0 || funcsAddr == 0)
		return;

	if (!config.fluxOtherColors)
		return;

	count = *(volatile u32*)base;
	if (count > FLUX_REGDRAW_MAX)
		count = FLUX_REGDRAW_MAX;

	funcs = (volatile u32*)funcsAddr;
	mobys = (volatile u32*)(funcsAddr + FLUX_REGDRAW_ARR_GAP);

	for (i = 0; i < count; ++i) {
		FluxRegEntry_t *e;

		if (funcs[i] != shotDraw)
			continue;

		e = fluxRegSlot((Moby*)mobys[i]);
		e->moby = (Moby*)mobys[i];
		e->callback = (void (*)(Moby*))shotDraw;
		funcs[i] = (u32)&onFluxDrawWrapper;
	}
}

/*
 * NAME :		onFluxPreDrawDispatch
 * DESCRIPTION :	Runs before the engine dispatches the registered draw table.
 * NOTES :
 *          Replaces `jal RunDrawRoutines` at the two dispatch sites. Refreshes the
 *          shot callbacks and then calls the original dispatcher.
 * ARGS :
 * RETURN :
 * AUTHOR :			Philip762
 */
static void onFluxPreDrawDispatch(void)
{
	void (*runDrawRoutines)(void) = (void (*)(void))fluxDispatchTarget;

	fluxRunDrawScan();

	if (runDrawRoutines != 0)
		runDrawRoutines();
}

/*
 * NAME :		fluxInstallDrawDispatchHook
 * DESCRIPTION :	Redirects the two RunDrawRoutines call sites at onFluxPreDrawDispatch.
 * NOTES :
 *          Each site is a `jal` with a nop delay slot; every precondition is checked
 *          before the word is replaced.
 * ARGS :
 * RETURN :
 * AUTHOR :			Philip762
 */
static void fluxInstallDrawDispatchHook(void)
{
	u32 sites[2];
	u32 selfJal = ADDR2JAL((u32)&onFluxPreDrawDispatch);
	u32 i;

	sites[0] = GetAddress(&vaFluxDrawDispatchA);
	sites[1] = GetAddress(&vaFluxDrawDispatchB);

	for (i = 0; i < 2; ++i) {
		u32 site = sites[i];
		volatile u32 *slot;
		u32 insn;
		u32 target;

		if (site == 0)
			continue;

		slot = (volatile u32*)site;
		insn = *slot;

		if (insn == selfJal)
			continue;

		if ((insn >> 26) != 0x03)
			continue;

		if (*(volatile u32*)(site + 4) != 0x00000000)
			continue;

		target = JAL2ADDR(insn);
		if (target < 0x00100000 || target >= 0x02000000)
			continue;

		fluxDispatchTarget = target;
		HOOK_JAL(site, &onFluxPreDrawDispatch);
		FlushCache(0);
		FlushCache(2);
	}
}

/*
 * NAME :		patchFluxShotColor
 * DESCRIPTION :	Applies the configured Flux beam and glow colours.
 * NOTES :
 *          Writes only when the config changed; the values are the immediates of the
 *          per-map beam renderer.
 * ARGS :
 * RETURN :
 * AUTHOR :			Philip762
 */
void patchFluxShotColor(void)
{
	u32 anchor = GetAddress(&vaFluxBeamColor);
	u32 beam;
	u32 glow;
	int changedBeam;
	int changedGlow;

	if (!isInGame())
		return;

	if (!fluxMapInScope())
		return;

	if (anchor == 0)
		return;

	changedBeam = config.fluxShotColor != patched.fluxShotColor;
	changedGlow = config.fluxGlowColor != patched.fluxGlowColor;

	/* out of range preset indices would index out of bounds in fluxColorResolve */
	if (config.fluxShotColor < 0 || config.fluxShotColor >= 14) {
		config.fluxShotColor = 0;
		changedBeam = 1;
		patched.fluxShotColor = -1;
	}

	if (config.fluxGlowColor < 0 || config.fluxGlowColor >= 15) {
		config.fluxGlowColor = 0;
		changedGlow = 1;
		patched.fluxGlowColor = -1;
	}

	if (!changedBeam && !changedGlow)
		return;

	fluxColorResolve(config.fluxShotColor, config.fluxGlowColor, &beam, &glow);

	if (changedBeam) {
		patched.fluxShotColor = config.fluxShotColor;
		applyFluxBeamColor(anchor, beam);
	}

	if (changedGlow) {
		patched.fluxGlowColor = config.fluxGlowColor;
		applyFluxGlowColor(anchor, glow);
	}
}


/*
 * NAME :		patchControllerDeadzone
 * DESCRIPTION : Applies the configured analog stick deadzone.
 * NOTES :
 *          Analog stick input is a value from 0 to 255 with 127 being considered the center.
 *          The deadzone value is an int where everything below it is ignored.
 * 			The input itself is processed in 3 steps:
 * 				1. Compare the input value to the deadzone value. If the input is less than the deadzone value, it is ignored.
 * 				2. If the input is greater than the deadzone value, it is re-origined by subtracting the deadzone value from it.
 * 				3. The re-origined value is then divided by (127 - deadzone value) to scale it to the range of 0 to 1.0. This is done to ensure that the full range of the stick is still usable after applying the deadzone.
 * 			At each of these steps (CompareInput, OffsetInput and ScaleInput), a word is changed to adjust the deadzone.
 * ARGS :
 * RETURN :
 * AUTHOR :			Philip762
 */
void patchControllerDeadzone(void)
{
	if (!isInGame())
		return;

	int radius;
	switch (config.controllerDeadzone)
	{
		case 0: radius = 48; break;
		case 1: radius = 38; break;
		case 2: radius = 25; break;
		case 3: radius = 19; break;
		case 4: radius = 13; break;
		case 5: radius = 10; break;
		case 6: radius = 6; break;
		case 7: radius = 4; break;
		case 8: radius = 3; break;
		case 9: radius = 1; break;
		case 10: radius = 0; break;
		default: radius = 48; break;
	}

	u32 compareAddress = GetAddress(&vaPadDeadzone_CompareInput);
	u32 offsetAddress = GetAddress(&vaPadDeadzone_OffsetInput);
	u32 scaleAddress = GetAddress(&vaPadDeadzone_ScaleInput);

	// The divisor must be 127 - radius for full travel to reach the 1.0 clamp.
	float divisor = 127.0f - (float)radius;
	u32 divisorWord = 0x3C010000 | (*(u32*)&divisor >> 16);

	// The immediates are the low halfword of an I-type instruction.
	POKE_U16(compareAddress, (u16)radius);
	POKE_U16(offsetAddress, (u16)(-radius));
	POKE_U32(scaleAddress, divisorWord);
}

/*
 * NAME :		patchInputLag
 * DESCRIPTION :	Applies the configured controller input delay (the pad lag ring depth).
 * NOTES :
 *          PAD+0x568 (lagFrames) is the depth of the 7 slot history ring the pad
 *          processor publishes analog[]/bits/digitalBits from:
 *          slot (lagIndex - lagFrames + 7) % 7.
 *
 *          Only CreateandSetupHeroMoby sets it: the 3+ local player path passes 2,
 *          the other path passes a global the multiplayer level init sets to 5.
 *          Both call the setter through a jal whose delay slot writes a1, so the
 *          delay slots are rewritten to li a1,<frames> and the engine stores our value.
 *          Single player never runs that level init (PAD starts at lagFrames 0),
 *          which is why the delay only exists in multiplayer.
 *
 *          The engine's setter only clears the ring state when lagFrames grows, so
 *          the local pads are reset here whenever the depth changes.
 * ARGS :
 *			isMultiplayer:	1 when the multiplayer player config moby exists.
 * RETURN :
 * AUTHOR :			Philip762
 */
void patchInputLag(int isMultiplayer)
{
	static int appliedFrames = -1;
	int value = config.inputLag;
	int frames;
	u32 site;
	u32 li;
	PAD* pads[4];
	int padCount = 0;
	int i;

	if (!isInGame())
		return;

	if (value < 0 || value > INPUTLAG_MAX_FRAMES + 1)
		value = 0;

	site = GetAddress(&vaPadLagFrames_SetCall);
	if (site == 0)
		return;

	// P1_PAD..P3_PAD in libuya's pad.h do not match the live PAD objects
	// (they point 0x80 into them); the engine's own PAD_POINTER table does.
	// Entries repeat, so keep only the distinct plausible pointers.
	for (i = 0; i < 7; ++i)
	{
		PAD* pad = PAD_POINTER[i];
		int j;

		if ((u32)pad < 0x00100000 || (u32)pad >= 0x02000000)
			continue;
		if (pad->lagFrames < 0 || pad->lagFrames > INPUTLAG_MAX_FRAMES)
			continue;

		for (j = 0; j < padCount; ++j)
		{
			if (pads[j] == pad)
				break;
		}
		if (j == padCount)
			pads[padCount++] = pad;
	}

	if (padCount == 0)
		return;

	if (!isMultiplayer || value == 0)
	{
		// Vanilla: restore the two engine arguments.
		if (*(u32*)(site + 4) != 0x24050002)
			POKE_U32(site + 4, 0x24050002);
		if (*(u32*)(site + 0x14) != 0x8F8591A0)
			POKE_U32(site + 0x14, 0x8F8591A0);

		if (appliedFrames < 0)
			return;

		// Undo our own pad writes. Single player never sets the depth;
		// multiplayer's default is 5 for 1-2 local players and 2 for 3+.
		if (!isMultiplayer)
			frames = 0;
		else
			frames = GAME_NET_INFO->numLocalPlayers < 3 ? 5 : 2;

		if (frames == appliedFrames)
			return;
	}
	else
	{
		frames = value - 1;
		li = 0x24050000 | (u32)frames;

		if (*(u32*)(site + 4) != li)
			POKE_U32(site + 4, li);
		if (*(u32*)(site + 0x14) != li)
			POKE_U32(site + 0x14, li);

		if (frames == appliedFrames)
			return;
	}

	for (i = 0; i < padCount; ++i)
	{
		pads[i]->lagFrames = frames;
		pads[i]->lagIndex = 0;
		pads[i]->lagValidSize = 0;
	}

	appliedFrames = frames;

	DPRINTF("INPUTLAG: %d frame(s)\n", frames);
}

/*
 * NAME :		patchSideFlipJoystickVal
 * DESCRIPTION :Patches joystick offset value for checking if to side flip or not.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchSideFlipJoystickVal(void)
{
	if (!gameConfig.prDisableDlStyleFlips && patched.config.dlStyleFlips == config.dlStyleFlips)
		return;

	u16 val = config.dlStyleFlips ? 0x3f80 : 0x3f66;
	POKE_U16(GetAddress(&vaSideFlipJoystickVal), val);
	patched.config.dlStyleFlips = config.dlStyleFlips;
}

/*
 * NAME :		patchSwingshotGunBug
 * DESCRIPTION :Changes how close/far a player needs to be to a swingshot for the gadget to be taken out.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
int patchSwingshotGunBug_Logic(VECTOR from, VECTOR to, int hitFlag, Moby *pMoby, int *collDamage)
{
	float offset = 0.7f;
	VECTOR fromVec, toVec, dir, offsetVec;
	vector_copy(fromVec, from);
	vector_copy(toVec, to);

	// get direction, and normalize.
	vector_subtract(dir, toVec, fromVec);
	vector_normalize(dir, dir);
	// generate offset
	vector_scale(offsetVec, dir, offset);
	// subtract offset
	vector_subtract(fromVec, fromVec, offsetVec);

	// keep original height.
	toVec[2] = fromVec[2];

	return CollLine_Fix(fromVec, toVec, hitFlag, pMoby, collDamage);
}
void patchSwingshotGunBug(void)
{
	if (patched.swingshotGunBug == 1 || patchStateContainer.customMapId == 0)
		return;

	HOOK_JAL(GetAddress(&vaPatchSwingshotGunBug_Hook), &patchSwingshotGunBug_Logic);
	patched.swingshotGunBug = 1;
}

/* Keep native hero/equipment cleanup and the named departure notification,
 * but a bot leaving must not tear down its shared human host's objects. */
static void remoteBotPlayerLeave(struct tNW_Player* netPlayer)
{
	int slot = ((u32)netPlayer - NW_PLAYER_ARRAY) / NW_PLAYER_STRIDE;
	u32* leave = (u32*)nativeBotPlayerLeave;
	if (slot >= 0 && slot < GAME_MAX_PLAYERS && (remoteBotMask & (1 << slot)) &&
	    netPlayer->netClientIndex == GAME_HOST_ID) {
		u32 clientLeave = leave[0xcc / 4];
		leave[0xcc / 4] = 0;
		FlushCache(0);
		FlushCache(2);
		nativeBotPlayerLeave(netPlayer);
		leave[0xcc / 4] = clientLeave;
		FlushCache(0);
		FlushCache(2);
		remoteBotMask &= ~(1 << slot);
	} else {
		nativeBotPlayerLeave(netPlayer);
	}
}

static void updateRemoteBots(void)
{
	GameSettings* settings = gameGetSettings();
	Player** players = playerGetAll();
	if (!settings || !players || gameAmIHost() || GAME_NET_INFO->onlyLocalPlayers)
		return;

	void (**callback)(struct tNW_Player*) = (void*)NW_PLAYER_LEAVE_CALLBACK;
	if (*callback != remoteBotPlayerLeave) {
		u32* leave = (u32*)*callback;
		if (!leave || leave[0] != 0x27bdffd0 || leave[1] != 0x3c02001a ||
		    (leave[0xcc / 4] & 0xfc000000) != 0x0c000000 || leave[0xd0 / 4] != 0x0280202d)
			return;
		nativeBotPlayerLeave = *callback;
		remoteBotMask = 0;
		*callback = remoteBotPlayerLeave;
	}

	/* Native object reception only queues a player. The normal game completes
	 * that creation during loading, so host-owned bots added later need this
	 * same callback during gameplay. Existing actors are never replaced. */
	int i;
	for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
		if (players[i] || settings->PlayerClients[i] != GAME_HOST_ID || settings->PlayerAccountIds[i] != -1)
			continue;
		struct tNW_Player* netPlayer = (struct tNW_Player*)(NW_PLAYER_ARRAY + i * NW_PLAYER_STRIDE);
		struct tNW_PlayerData* data = netPlayer->pNetPlayerData;
		if (!data || data->playerIndex != i || data->accountId != -1 ||
		    netPlayer->netClientIndex != GAME_HOST_ID || !netPlayer->bSpawned ||
		    netPlayer->bCallbackCalled || netPlayer->bUnk_1a4)
			continue;

		/* Resident regional wrapper; its registered constructor belongs to the
		 * current map. This creates a remote hero, not a local controller/HUD. */
		((void (*)(struct tNW_Player*))NW_COMPLETE_REMOTE_PLAYER)(netPlayer);
		if (players[i])
			remoteBotMask |= 1 << i;
	}
}

/*
 * NAME :		onMobyUpdate
 * DESCRIPTION :Patches the player packets for smoother movement.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			json
 */
void onMobyUpdate(Moby* moby)
{
	playerSyncTick();
	if (gameConfig.grNewPlayerSync) {
		// KOTH already runs through the normal main-loop module pass. Skip the
		// extra NPS-side dispatch so KOTH doesn't tick twice per frame.
		if (gameConfig.customModeId != CUSTOM_MODE_KOTH)
			processGameModules();

		((void (*)(Moby*))GetAddress(&vaOnMobyUpdate_Func))(moby);

		playerSyncPostTick();
	} else {
		((void (*)(Moby*))GetAddress(&vaOnMobyUpdate_Func))(moby);
		playerSyncPostTick();
	}
}		


/*
 * NAME :		runHolidays
 * DESCRIPTION :
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void runHolidays(void)
{
	if (!PATCH_INTEROP || patched.holidays)
		return;

	int i;
	int month = PATCH_INTEROP->month;
	int day = PATCH_INTEROP->day;
	int skin = -1;
	switch(month) {
		case 10: {
			if (day == 31)
				skin = SKIN_BONES;

			break;
		}
		case 12: {
			if (day >= 24  && day <= 26)
				skin = SKIN_SNOWMAN;

			break;
		}
	}

	// DPRINTF("\nLocation/Month/Day/Skin: l:%d/m:%d/d:%d/s:%d/", location, month, day, skin);
	// DPRINTF("\nDate: %02d/%02d\nTime: %02d:%02d:%02d", PATCH_INTEROP->month,  PATCH_INTEROP->day,  PATCH_INTEROP->ServerTimeHour, PATCH_INTEROP->ServerTimeMinute, PATCH_INTEROP->ServerTimeSecond);

	if (location == LOCATION_LOADING) {
		if (skin > -1) {
			GameSettings *gs = gameGetSettings();
			for (i = 0; i < gs->PlayerCount; ++i) {
				gs->PlayerSkins[i] = skin;
			}
			// patched.holidays = 1;
		}
	}

}

/*
 * NAME :		patchColors
 * DESCRIPTION : Patches color extended table for new colors
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchColors(void)
{
	if (patched.colorsExtTable)
		return;

	COLOR_EXT_TABLE->white = 0x80ffffff;
	COLOR_EXT_TABLE->gray = 0x80808080; // Patch Gray in game due to it being black in game.
	COLOR_EXT_TABLE->black2 = 0x80e0e040; // Aqua

	patched.colorsExtTable = 1;
}

/*
 * NAME :		runGameStartMessager
 * DESCRIPTION :
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void runGameStartMessager(void)
{
	GameSettings * gameSettings = gameGetSettings();
	if (!gameSettings)
		return;

	// in staging
	if (uiGetActiveMenu(UI_MENU_STAGING, 0) != 0) {
		// check if game started
		if (!sentGameStart && gameSettings->GameLoadStartTime > 0) {
			// check if host
			if (gameAmIHost())
				netSendCustomAppMessage(netGetLobbyServerConnection(), NET_LOBBY_CLIENT_INDEX, CUSTOM_MSG_ID_GAME_LOBBY_STARTED, 0, gameSettings);

			// request server time
			// requestServerTime();

			#ifdef SCAVENGER_HUNT
			// request latest scavenger hunt settings
      		scavHuntQueryForRemoteSettings();
			#endif

			sentGameStart = 1;
		}
	} else {
		sentGameStart = 0;
	}
}

/*
 * NAME :		patchHeadsetSprite
 * DESCRIPTION: Patches staging sprite for custom map detection
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void patchHeadsetSprite(GameSettings* gs, int clientId)
{
	UiMenu_t* ui = uiGetActiveMenu(UI_MENU_STAGING, 0);
	if (!ui)
		return;
	
    UiStagingElements_t* child = &ui->pChildren;
    // hide voice header
    child->voiceHeadingSprite->state = 0;
	// check state and set color
	u32 color = 0;
	u32 sprite = SPRITE_HUD_X;
	if (clientId >= 0) {
		switch (gs->PlayerStates[clientId]) {
			case GS_PLAYER_STATE_MAP_NONE: {
				sprite = SPRITE_HUD_X;
				color = 0x80000000 | TEAM_COLORS[TEAM_AQUA];
				break;
			}
			case GS_PLAYER_STATE_MAP_VERSION_OLDER: {
				sprite = SPRITE_HUD_X; //SPRITE_HUD_BASE;
				color = 0x80000000 | TEAM_COLORS[TEAM_RED];
				break;
			}
			case GS_PLAYER_STATE_MAP_VERSION_NEWER: {
				sprite = SPRITE_HUD_X; // SPRITE_HUD_BASE;
				color = 0x80000000 | TEAM_COLORS[TEAM_GREEN];
				break;
			}
		}
		// If state is not MAP_NONE, color remains 0 (transparent) - has correct version
	}
	child->voiceSprite[clientId]->sprite = sprite;
	child->voiceSprite[clientId]->vTable->setColor(child->voiceSprite[clientId], color);
}

/*
 * NAME :		runCheckGameMapInstalled
 * DESCRIPTION : Check custom-map availability in active staging only.
 * NOTES : -3 means no override and must not trigger the missing-map popup.
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void runCheckGameMapInstalled(void)
{
	int i;
	GameSettings* gs = gameGetSettings();
	void* connection = netGetLobbyServerConnection();
	if (!gs || !isInMenus() || !connection || !uiGetActiveMenu(UI_MENU_STAGING, 0)) {
		showNoMapPopup = 0;
		return;
	}

	// -3 means no custom override, not a missing map.
	int missingMap = mapOverrideResponse < 0 && mapOverrideResponse != -3;
	if (!missingMap)
		showNoMapPopup = 0;
	if (gameAmIHost()) {
		if (missingMap) {
			if (STAGING_START_BUTTON_STATE == 3) {
				STAGING_START_BUTTON_STATE = 2;
				showNoMapPopup = 1;
			}
		} else {
			STAGING_START_BUTTON_STATE = 3;
		}
	}

	int clientId = gameGetMyClientId();
	for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
		if (gs->PlayerClients[i] == clientId && i > 0) {
			int state = gs->PlayerStates[i];
			int requestOverride = 0;
			if (state == GS_PLAYER_STATE_UNREADY || state == GS_PLAYER_STATE_READY) {
				if (missingMap) {
					gameSetClientState(i, GS_PLAYER_STATE_MAP_NONE);
					if (state == GS_PLAYER_STATE_READY)
						showNoMapPopup = 1;
					requestOverride = 1;
				} else if (mapOverrideResponse >= 0 && expectedMapVersion >= 0 &&
					mapOverrideResponse != expectedMapVersion) {
					gameSetClientState(i, mapOverrideResponse > expectedMapVersion ?
						GS_PLAYER_STATE_MAP_VERSION_NEWER : GS_PLAYER_STATE_MAP_VERSION_OLDER);
					requestOverride = 1;
				}
			} else if (state == GS_PLAYER_STATE_MAP_NONE || state == GS_PLAYER_STATE_MAP_VERSION_OLDER ||
				state == GS_PLAYER_STATE_MAP_VERSION_NEWER) {
				if (mapOverrideResponse >= 0 || mapOverrideResponse == -3 || mapOverrideResponse == expectedMapVersion) {
					gameSetClientState(i, GS_PLAYER_STATE_UNREADY);
					requestOverride = 1;
				}
			} else if (state == GS_PLAYER_STATE_KICK) {
				showNoMapPopup = 0;
			}
			if (requestOverride)
				netSendCustomAppMessage(connection, NET_LOBBY_CLIENT_INDEX, CUSTOM_MSG_ID_REQUEST_MAP_OVERRIDE, 0, NULL);
		}
		patchHeadsetSprite(gs, i);
	}
}

bool setPlayerHudTexture(HANDLE_ID container, SpriteTex_Hud_e texture) {
	// 0x50013 maps to current player's icon, 14 the 2nd player, 15 the 3rd, and so on
	int playerNum = container - 0x50013;
	Player ** players = playerGetAll();
	Player* player = players[playerNum]; 
	SpriteTex_Hud_e tex = texture;
	if (player->flagMoby) {
		tex = SPRITE_HUD_FLAG;
	}
	return hudSetSprite(container, tex);
}


/*
 * NAME :		setupPatchConfigInGame
 * DESCRIPTION :
 * 				Changes the "CONTINUE" start option to "PATCH MENU"
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Troy "Metroynome" Pruitt
 */
void setupPatchConfigInGame(void)
{
	// u32 ConfigEnableFunc = 0x0C000000 | ((u32)&configMenuEnable >> 2);
	// Original If: *(u32*)(Addr + 0x8) != ConfigEnableFunc
	if (!patched.configStartOption) {
		u32 Addr = GetAddress(&vaPauseMenuAddr);
		// Insert needed ID, returns string.
		int str = uiMsgString(0x1115); // Washington, D.C. string ID
		// Replace "Washington, D.C." string with ours.
		strncpy((char*)str, patchStr, 13);
		// Set "CONTINUE" string ID to our ID.
		*(u32*)Addr = 0x1115;
		// Pointer to "CONTINUE" function
		u32 ReturnFunction = *(u32*)(Addr + 0x8);
		// Hook Patch Config into end of "CONTINUE" function.
		HOOK_J((ReturnFunction + 0x54), &configMenuEnable);
		patched.configStartOption = 1;
	}
}

/*
 * NAME : patchGameDetailsUI_SetTextInput
 * DESCRIPTION : Set a details label through its native widget method.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
void patchGameDetailsUI_SetTextInput(UiElementTextInput_t *element, char *string)
{
	char* text = string ? string : "";

	if (!element)
		return;

	void (*setText)(UiElementTextInput_t*, const char*) =
	    *(void**)((u8*)element->vTable + 0xb8);
	setText(element, text);
}

/*
 * NAME : patchGameDetailsUI_GetPackedGameName
 * DESCRIPTION : Find current packed metadata by the selected game world ID.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
char* patchGameDetailsUI_GetPackedGameName(void)
{
	UiMenu_t* ui = uiGetMenu(UI_MENU_GAME_DETAILS);
	if (!ui)
		return NULL;

	/* A search result may predate the patch download. Prefer fresh details
	 * metadata when available; retain the search lookup for plain replies. */
	void* game = *(void**)((u8*)ui + 0x2b8);
	char* name = game ? (char*)game + 0x134 : NULL;
	char* customMap = NULL;
	int customMode = 0;
	int flags = patchGameDetailsUI_ParseGameName(name, &customMap, &customMode);
	if (flags &&
	    (customMap || customMode || (flags & GAME_NAME_FLAGS_VALID)))
		return name;

	/* Like Deadlocked, use the search result's packed name. Match the world
	 * ID rather than the visible name, which is shortened for display. */
	int world = *(int*)((u8*)ui + 0x2a8);
	u8* root = *(u8**)NW_GUI_POINTER;
	u8* search = root ? *(u8**)(root + 0x70) : NULL;
	if (search) {
		int index = *(int*)(search + 0x18);
		if (index >= 0 && index < *(int*)(search + 0x28)) {
			u8* page = search + 0x2c + index * 12;
			int count = *(int*)(page + 4);
			u8** records = *(u8***)(page + 8);
			int i;
			for (i = 0; records && i < count; ++i) {
				if (records[i] && *(int*)(records[i] + 0x1c) == world)
					return (char*)records[i] + 0x4c;
			}
		}
	}

	/* Buddy/invite details may have no search result. */
	return name;
}

/*
 * NAME : patchGameDetailsUI_ParseGameName
 * DESCRIPTION : Read map/mode metadata and return validity plus availability flags.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
int patchGameDetailsUI_ParseGameName(char *string, char** customMap, int* customMode)
{
	if (customMap)
		*customMap = NULL;
	if (customMode)
		*customMode = 0;

	if (string) {
		int len = 0;
		while (len < 16 && string[len])
			++len;

		if (len <= 15) {
			u8 modeHigh = *(u8*)(string + len + 1);
			u8 modeLow = *(u8*)(string + len + 2);
			char* packedMap = string + len + 3;

			if (modeHigh <= 0x7f && modeLow <= 0xf) {
				int end = len + 3;
				while (end < 64 && string[end])
					++end;
				if (end == 64)
					return 0;
				if (customMode)
					*customMode = ((modeHigh & 0xf) << 4) | modeLow;


				if (customMap && packedMap[0])
					*customMap = packedMap;

				return 1 | (modeHigh & 0x70);
			}
		}
	}

	return 0;
}

/*
 * NAME : patchGameDetailsUI_Map
 * DESCRIPTION : Show the custom map name with the retail name as fallback.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
void patchGameDetailsUI_Map(UiElementTextInput_t *element, char *string)
{
	char* customMap = NULL;

	patchGameDetailsUI_ParseGameName(patchGameDetailsUI_GetPackedGameName(), &customMap, NULL);

#ifdef JOIN_IN_PROGRESS
	joinSetSelectedMap(customMap);
#endif
	patchGameDetailsUI_SetTextInput(element, customMap ? customMap : string);
}

/*
 * NAME : patchGameDetailsUI_Mode
 * DESCRIPTION : Show the custom mode name with the native mode as fallback.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
void patchGameDetailsUI_Mode(UiElementTextInput_t *element, char *string)
{
	int i;
	int customMode = 0;
	char* customModeName = NULL;

	patchGameDetailsUI_ParseGameName(patchGameDetailsUI_GetPackedGameName(), NULL, &customMode);

	if (customMode) {
		for (i = 0; i < dataCustomModes.count; ++i) {
			if (dataCustomModes.items[i].value == customMode) {
				customModeName = dataCustomModes.items[i].name;
				break;
			}
		}
	}

	patchGameDetailsUI_SetTextInput(element, customModeName ? customModeName : string);
}

/*
 * NAME : patchGameDetailsUI
 * DESCRIPTION : Install regional details hooks and preserve packed search names.
 * NOTES : Flush the instruction changes once for real PS2 hardware.
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
void patchGameDetailsUI(void)
{
#ifdef UYA_PAL
	/* Native display code truncates the source record at 18 bytes, which
	 * destroys the metadata after its first NUL. Its display copies already
	 * stop at that NUL, so leave the source intact. */
	POKE_U32(0x006a2d50, 0); // sb zero,0x5e(s1): search result
	POKE_U32(0x006a4694, 0); // sb zero,0x146(v1): game info
	HOOK_JAL(0x006a47bc, &patchGameDetailsUI_Map);
	HOOK_JAL(0x006a4978, &patchGameDetailsUI_Mode);
	HOOK_JAL(0x006a49a0, &patchGameDetailsUI_Mode);
#else
	POKE_U32(0x006a0540, 0);
	POKE_U32(0x006a1e84, 0);
	HOOK_JAL(0x006a1fac, &patchGameDetailsUI_Map);
	HOOK_JAL(0x006a2168, &patchGameDetailsUI_Mode);
	HOOK_JAL(0x006a2190, &patchGameDetailsUI_Mode);
#endif
	// Real PS2s must see both the new hooks and metadata-preserving instructions.
	FlushCache(0);
	FlushCache(2);
}
/*
 * NAME : getBaseHealthPercent
 * DESCRIPTION : Read base health as a percentage for the server game-state report.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
int getBaseHealthPercent(LocalPlayerYourBaseGameData * baseGameData, int team)
{
	if (team < 0 || team >= GAME_MAX_PLAYERS)
		return 0;
	if (!baseGameData)
		return 100;

	float totalHealth = baseGameData->totalHudHealth[team];
	if (totalHealth <= 0)
		return 100;

	int percent = (int)(((float)baseGameData->baseHealth[team] / totalHealth) * 100.0f + 0.5f);
	if (percent < 0)
		return 0;
	if (percent > 100)
		return 100;

	return percent;
}

/*
 * NAME : runSendGameUpdate
 * DESCRIPTION : Collect the host game-state summary for Helga.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
int runSendGameUpdate(void)
{
	static int lastGameUpdate = 0;
	static int newGame = 0;
	GameSettings * gameSettings = gameGetSettings();
	GameOptions * gameOptions = gameGetOptions();
	GameData * gameData = gameGetData();
	Player** players = playerGetAll();
	int gameTime = gameGetTime();
	int i;
	void * connection = netGetLobbyServerConnection();

	// skip if not online, in lobby, or the game host
	if (!connection || !gameSettings || !gameOptions || !gameAmIHost()) {
		lastGameUpdate = -GAME_UPDATE_SENDRATE;
		newGame = 1;
		return 0;
	}

	// skip if time since last update is less than sendrate
	if ((gameTime - lastGameUpdate) < GAME_UPDATE_SENDRATE)
		return 0;

	// update last sent time
	lastGameUpdate = gameTime;

	// construct
	patchStateContainer.gameStateUpdate.TeamsEnabled = gameOptions->GameFlags.MultiplayerGameFlags.Teams;
	patchStateContainer.gameStateUpdate.Version = 1;

	// copy over active client ids
	memset(patchStateContainer.gameStateUpdate.ClientIds, -1, sizeof(patchStateContainer.gameStateUpdate.ClientIds));
	memset(patchStateContainer.gameStateUpdate.Teams, -1, sizeof(patchStateContainer.gameStateUpdate.Teams));
	// Departures leave gaps; a migrated host can occupy a higher player slot.
	for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
		patchStateContainer.gameStateUpdate.ClientIds[i] = gameSettings->PlayerClients[i];
		patchStateContainer.gameStateUpdate.Teams[i] = gameSettings->PlayerTeams[i];
	}

	// reset some stuff whenever we enter a new game
	if (newGame) {
		memset(patchStateContainer.gameStateUpdate.TeamScores, 0, sizeof(patchStateContainer.gameStateUpdate.TeamScores));
		newGame = 0;
	}

	if (gameSettings->GameType == GAMETYPE_SIEGE && gameConfig.customModeId != CUSTOM_MODE_KOTH) {
		patchStateContainer.gameStateUpdate.TeamScores[0] = 100;
		patchStateContainer.gameStateUpdate.TeamScores[1] = 100;
	}

	// 
	if (isInGame()) {
		int i;
		memset(patchStateContainer.gameStateUpdate.Nodes, 0, sizeof(patchStateContainer.gameStateUpdate.Nodes));
		/* KOTH publishes hill points through the same shared score fields. */
		if (gameConfig.customModeId == CUSTOM_MODE_KOTH)
			return 1;
		memset(patchStateContainer.gameStateUpdate.TeamScores, 0, sizeof(patchStateContainer.gameStateUpdate.TeamScores));

		if (gameSettings->GameType == GAMETYPE_SIEGE) {	
			for (i = 0; i < 8; ++i) {
				if (gameData->allYourBaseGameData->nodeTeam[i] == 0)
					++patchStateContainer.gameStateUpdate.Nodes[0];
				else if (gameData->allYourBaseGameData->nodeTeam[i] == 1)
					++patchStateContainer.gameStateUpdate.Nodes[1];
			}
			patchStateContainer.gameStateUpdate.TeamScores[0] = getBaseHealthPercent(gameData->allYourBaseGameData, 0);
			patchStateContainer.gameStateUpdate.TeamScores[1] = getBaseHealthPercent(gameData->allYourBaseGameData, 1);
		} else if (gameSettings->GameType == GAMETYPE_CTF) {
			// Check if nodes are on
			if (gameOptions->GameFlags.MultiplayerGameFlags.Nodes) {
				for (i = 0; i < 8; ++i) {
					if (gameData->allYourBaseGameData->nodeTeam[i] == 0)
						++patchStateContainer.gameStateUpdate.Nodes[0];
					else if (gameData->allYourBaseGameData->nodeTeam[i] == 1)
						++patchStateContainer.gameStateUpdate.Nodes[1];
				}	
			} else {
				// Nodes are turned off
				patchStateContainer.gameStateUpdate.Nodes[0] = -1;
				patchStateContainer.gameStateUpdate.Nodes[1] = -1;
			}
			patchStateContainer.gameStateUpdate.TeamScores[0] = gameData->CTFGameData->blueTeamCaptures;
			patchStateContainer.gameStateUpdate.TeamScores[1] = gameData->CTFGameData->redTeamCaptures;
		} else if (gameSettings->GameType == GAMETYPE_DM) {
			for (i = 0; i < gameSettings->PlayerCount; ++i) {
				int team = gameSettings->PlayerTeams[i];
				int kills = gameData->playerStats.frag[i].kills;
				int deaths = gameData->playerStats.frag[i].deaths;
				patchStateContainer.gameStateUpdate.TeamScores[team] += kills - deaths;
			}
		}
	}
	return 1;
}

/*
 * NAME :		processGameModules
 * DESCRIPTION :
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void processGameModules()
{
	// Start at the first game module
	GameModule * module = GLOBAL_GAME_MODULES_START;

	// Game settings
	GameSettings * gamesettings = gameGetSettings();

	// Iterate through all the game modules until we hit an empty one
	while (module->GameEntrypoint || module->LobbyEntrypoint) {
		// Ensure we have game settings
		if (gamesettings) {
			// Check the module is enabled
			if (module->State > GAMEMODULE_OFF) {
				// If in game, run game entrypoint
				if (isInGame()) {
					// Invoke module
					if (module->GameEntrypoint)
						module->GameEntrypoint(module, &config, &gameConfig);
				} else if (isInMenus()) {
					// Invoke lobby module if still active
					if (module->LobbyEntrypoint) {
						module->LobbyEntrypoint(module, &config, &gameConfig);
					}
				}
			}
		}
		// If we aren't in a game then try to turn the module off
		// ONLY if it's temporarily enabled
		else if (module->State == GAMEMODULE_TEMP_ON) {
			module->State = GAMEMODULE_OFF;
		} else if (module->State == GAMEMODULE_ALWAYS_ON) {
			// Invoke lobby module if still active
			if (isInMenus() && module->LobbyEntrypoint) {
				module->LobbyEntrypoint(module, &config, &gameConfig);
			}
		}

		++module;
	}
}
/*
 * NAME :		onOnlineMenu
 * DESCRIPTION :
 * 			Called every ui update.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
void onOnlineMenu(void)
{
  int i;

	// call normal draw routine
#ifdef UYA_PAL
    ((void (*)(void))0x0067C9C0)();
#else
	((void (*)(void))0x00679f08)();
#endif

	if (uiGetActiveMenu(UI_MENU_ONLINE_AGREEMENT, 0) != 0) return;
	if (uiGetActiveMenu(UI_MENU_ANNOUNCEMENTS, 0) != 0) return;

	lastMenuInvokedTime = gameGetTime();
	if (hasInitialized == 1) {
		uiShowOkDialog("System", "Patch has been successfully loaded.");
		hasInitialized = 2;
	}

	// map loader
	onMapLoaderOnlineMenu();

	// settings
	onConfigOnlineMenu();

	// 
	if (showNoMapPopup) {
		showNoMapPopup = 0;
		if (uiGetActiveMenu(UI_MENU_STAGING, 0)) {
			if (mapOverrideResponse == -1) {
				uiShowOkDialog("Custom Maps", "You have not installed the map modules.");
			} else if (MapLoaderState.MapName[0]) {
				char buf[64];
				snprintf(buf, sizeof(buf), "Please install %.32s to play.", MapLoaderState.MapName);
				uiShowOkDialog("Custom Maps", buf);
			}
		}
	}
	#ifdef SCAVENGER_HUNT
	if (!scavHuntShownPopup && !config.disableScavengerHunt && scavHuntEnabled){
		uiShowOkDialog("Scavenger Hunt", "The Horizon Scavenger Hunt is live! Hunt for Horizon Bolts for a chance to win prizes! Join our discord for more info: discord.gg/horizonps");
    	scavHuntShownPopup = 1;
	}
	#endif
  //
  #if DSCRPRINT
  float y = 10;
  for (i = 0; i < MAX_DEBUG_SCR_PRINT_LINES; ++i) {
    gfxScreenSpaceText(10, y, 1, 1, 0x80FFFFFF, dscrprintlines[i], -1, 0, FONT_BOLD);
    y += 20;
  }
  #endif
}

/*
 * NAME :		main
 * DESCRIPTION :
 * 			Applies all patches and modules.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */
int main(void)
{
	// Call this first
	uyaPreUpdate();

	//
	#if DSCRPRINT
	int i;
	float y = 10;
	for (i = 0; i < MAX_DEBUG_SCR_PRINT_LINES; ++i) {
		gfxScreenSpaceText(10, y, 1, 1, 0x80FFFFFF, dscrprintlines[i], -1, 0, FONT_BOLD);
		y += 20;
	}
	#endif

	// update patch pointers
	PATCH_INTEROP = &patchInterop;

	if (!hasInitialized) {
		padEnableInput();
		onConfigInitialize();
		// error location for loading maps: 000d45dc
		// refreshCustomMapList();
		memset(&voteToEndState, 0, sizeof(voteToEndState));
		// In-game reloads already displayed download progress; consume the lobby notice.
		hasInitialized = isInGame() ? 2 : 1;
	}


	// auto enable pad input to prevent freezing when popup shows
	if (isInMenus() && lastMenuInvokedTime > 0 && (gameGetTime() - lastMenuInvokedTime) > TIME_SECOND) {
		padEnableInput();
		lastMenuInvokedTime = 0;
	}

	//
  	// netInstallCustomMsgHandler(CUSTOM_MSG_ID_CLIENT_RESPONSE_DATE_SETTINGS, &onServerTimeResponse);
	netInstallCustomMsgHandler(CUSTOM_MSG_ID_PLAYER_VOTED_TO_END, &onClientVoteToEndRemote);
	netInstallCustomMsgHandler(CUSTOM_MSG_ID_VOTE_TO_END_STATE_UPDATED, &onClientVoteToEndStateUpdateRemote);
	netInstallCustomMsgHandler(CUSTOM_MSG_ID_PLAYER_FLUX_COLORS, &onFluxColorsRemote);

	fluxScopeCached = fluxMapInScope();
	fluxShotDrawCached = fluxScopeCached ? GetAddress(&vaFluxShotDrawFunc) : 0;
	fluxBeamAnchorCached = fluxScopeCached ? GetAddress(&vaFluxBeamColor) : 0;
	fluxRegDrawCached = fluxScopeCached ? GetAddress(&vaFluxRegDrawCount) : 0;
	fluxRegDrawFuncsCached = fluxScopeCached ? GetAddress(&vaFluxRegDrawFuncs) : 0;

	fluxInstallDrawDispatchHook();
	fluxRunDrawScan();

	
	healthBoxTick();

	// Run map loader
	runMapLoader();
#ifdef JOIN_IN_PROGRESS
	joinTick();
#endif

	// run exception handler
	runExceptionHandler();

	// run game start check
	// sends game started message to server
	// when host (us) start the game
	runGameStartMessager();

	// 
	runCheckGameMapInstalled();

	// Run Ping.  (onRemote doesn't respond :( )
	// runPing();

	#ifdef SCAVENGER_HUNT
	// Run Scavenger Hunt
	scavHuntRun();
	#endif

	// Run Send Gameupdate for Helga
	patchStateContainer.updateGameState = runSendGameUpdate();

	// 
	runCameraSpeedPatch();

	// 
	onConfigUpdate();

	// 
	sendClientType();

	// find and hook multiplayer moby to hook
	static Moby* mpMoby = NULL;
	if (!isInGame()) {
		mpMoby = NULL;
	} else if (!mpMoby) {
		mpMoby = mobyFindNextByOClass(mobyListGetStart(), 0x106A);
		if (mpMoby) {
			DPRINTF("mpmoby hooked!: %08x\n", mpMoby);
			mpMoby->pUpdate = &onMobyUpdate;
		}
	}
	// else if (isUnloading && mpMoby) {
	// 	DPRINTF("mpmoby unhooked from unloading\n!");
	// 	mpMoby->pUpdate = NULL;
	// } // dont understand this well enough to keep

	// Adds Single Player Music to Multiplayer
	runCampaignMusic();

	// 
	runVoteToEndLogic();

	// Holiday easter eggs!
	// runHolidays();

	patchColors();

	if(isInGame()) {
		updateRemoteBots();

		// Patch remap buttons configuration
		HOOK_JAL(0x0013cae0, &patchSceReadPad_memcpy);

		// fix weird overflow caused by player sync
		// also randomly (rarely) triggered by other things too
		POKE_U32(GetAddress(&vaPlayerSyncFixOverflow1), 0x00622023); // unique address only in uya
		POKE_U32(GetAddress(&vaPlayerSyncFixOverflow2), 0x00412023); // collline_fix 004b8078 in DL
		POKE_U32(GetAddress(&vaPlayerSyncFixOverflow3), 0x00612023); // collline_fix 004b8084 in DL
		POKE_U32(GetAddress(&vaPlayerSyncFixOverflow4), 0x00622023);  //collline_fix  0x004b80a0 in DL

		POKE_U32(GetAddress(&vaPlayerSyncFixLagout1), 0x24020000); // fix lagout when pnetPlayer lastRecievedPacket becomes too old

		POKE_U32(GetAddress(&vaPlayerSyncFixTurretDelay), 0); // fix turret delays when net time is out fo sync

		POKE_U32(GetAddress(&vaWaitingForResponse_Addr), 0x24020001); // patch out artificial "waiting for response" lag out

		HOOK_JAL(GetAddress(&vaGameTimeUpdate_Hook), GetAddress(&vaNWUpdate_Func)); // poll nwupdate instead of updatepad for consistent game time

		// replace player arrow with flag sprite on map when someone is holding flag
		HOOK_JAL(GetAddress(&vaSetTextureArrow_Hook), &setPlayerHudTexture);

		// Patch Dead Jumping/Crouching
		patchDeadJumping();

		// Patch Emulator Lag
		patchGadgetEvents();

		// Patch Dead Shooting
		patchDeadShooting();

		// Run Game Rules if in game.
		grGameStart();

		// Patch Flux Niking
		patchSniperNiking();

		// Patch Flux Wall Sniping
		patchSniperWallSniping();

		// Patch bug if too close to swingshot, weaepons don't appear/shoot.
		// patchSwingshotGunBug();

		// Patches FOV to let it be user selectable.
		if (config.playerFov != 0)
			patchFov();

		// Patch Quick Select to use custom timer.
		patchQuickSelectTimer();

		// Patch Kill Stealing
		patchKillStealing();

		// Patch sending weapon shots via UDB to TCP.
		patchWeaponShotLag();

		// Remove the flux muzzle light (it can get stuck on the ground for remote players).
		patchFluxIllumination();

		// Patch Death Barrier Bug/Teleporter Glitch
		patchDeathBarrierBug();

		// Patch CTF Flag Logic with our own.
		patchCTFFlag();



		// Placeholder: mark spawned health boxes on the radar map.
		healthBoxRadar();

		// Never let a hero gadget moby exist without its class (PostUpdateMoby blue screen).
		patchGadgetMobyClassGuard();

		// Patch Level of Detail
		patchLevelOfDetail();

		// Patch Analog Stick Deadzone
		patchControllerDeadzone();

		// Patch Input Lag
		patchInputLag(mpMoby != NULL);

		// Patch Weapon Ordering when Respawning
		patchResurrectWeaponOrdering();

		// Runs FPS Counter
		runFpsCounter();

		// Run Spectate
#ifdef SPECTATE
		if (config.enableSpectate)
			runSpectate();
#endif


		if (config.enableTeamInfo)
			teamInfo();

		// Patches the Map and Scoreboard for player toggalability!
		patchMapAndScoreboardToggle();

		if (config.aimAssist)
			patchCameraPull();

		patchDisableWrenchAimAssist();

		// Patch hiding of Flux Reticle
		patchHideFluxReticle();

		patchFluxColorSync();
		patchFluxShotColor();

		if (config.hypershotEquipButton)
			hypershotEquipButton();

		// Patch Side Flipping joystick offset value
		// patchSideFlipJoystickVal();

		// close config menu on transition to lobby
		if (lastGameState != 1)
			configMenuDisable();

		// Updates Start Menu to have "Patch Config" option.
		// Logic for opening menu as well.
		setupPatchConfigInGame();

		// trigger config menu update
		onConfigGameMenu();

		lastGameState = 1;
	} else if (isInMenus()) {
		// If in Lobby, run these game rules.
		grLobbyStart();

		// Patches loading popup from not showing if patch menu is open.
		patchLoadingPopup();

		playerSyncTick();
		
		// Patch Menus (Staging, create game, ect.)
		// The lobby overlay restores native vtables when returning from gameplay.
		if (patched.uiModifiers == 0 ||
			*(u32*)UI_PTR_FUNC_GAME_DETAILS != (u32)&patchGameDetails ||
			*(u32*)(UI_PTR_FUNC_GAME_DETAILS + 0xd8) != (u32)&patchGameDetailsOpen ||
			*(u32*)UI_PTR_FUNC_STAGING != (u32)&patchStaging) {
			// POKE_U32(UI_PTR_FUNC_CREATE_GAME, &patchCreateGame);
			// POKE_U32(UI_PTR_FUNC_ADVANCED_OPTIONS, &patchAdvancedOptions);
			POKE_U32(UI_PTR_FUNC_STAGING, &patchStaging);
			POKE_U32(UI_PTR_FUNC_GAME_DETAILS, &patchGameDetails);
			// Native menu-open callback (vtable + 0xec).
			POKE_U32(UI_PTR_FUNC_GAME_DETAILS + 0xd8, &patchGameDetailsOpen);
			// POKE_U32(UI_PTR_FUNC_BUDDIES, &patchBuddies);
			// POKE_U32(UI_PTR_FUNC_PLAYER_DETAILS, &patchPlayerDetails);
			// POKE_U32(UI_PTR_FUNC_STATS, &patchStats);
			POKE_U32(UI_PTR_FUNC_KEYBOARD, &patchKeyboard);
			POKE_U32(STAGING_JALR_HEADSET_SET_COLOR, 0);
			patchGameDetailsUI();
			patched.uiModifiers = 1;
		}

		// Patch Rank Table
		if (!patched.rankTable) {
			// Sets deviation rank higher than that of player deviation, this way it goes by rank, not deviation.
			int rangeMultiplier = 1;
			*(float*)RANK_TABLE = 1000000000.00; // Deviation 1 (275.0)
			*(float*)(RANK_TABLE + 0x4) = 0; // Deviation 2 (250.0)
			*(float*)(RANK_TABLE + 0x8) = 0; // Deviation 3 (100.0)
			*(float*)(RANK_TABLE + 0xc) = 1000 * rangeMultiplier; // Rank Rage 1 (0.0 - 1000.0 - 1349.0) (2 bolts)
			*(float*)(RANK_TABLE + 0x10) = 1300 * rangeMultiplier; // Rank Rage 2 (1350.0 - 1699.0) (3 bolts)
			*(float*)(RANK_TABLE + 0x14) = 1700 * rangeMultiplier; // Rank Range 3 (1700.0 and Above) (4 bolts)
			patched.rankTable = 1;
		}

		// Reset Level of Detail to -1
		lastLodLevel = -1;

#ifdef UYA_PAL
		if (*(u32*)0x00576120 == 0) {
			*(u32*)0x005760E4 = 0x0C000000 | ((u32)(&onOnlineMenu) / 4);
			*(u32*)0x0057611C = 0x0C000000 | ((u32)(&onOnlineMenu) / 4);
		}

		// popup is visible
		if (*(u32*)0x002467dc == 1) {
			configMenuDisable();
			padEnableInput();
		}
#else
		if (*(u32*)0x005753E0 == 0) {
			*(u32*)0x005753A4 = 0x0C000000 | ((u32)(&onOnlineMenu) / 4);
			*(u32*)0x005753DC = 0x0C000000 | ((u32)(&onOnlineMenu) / 4);
		}

		// popup is visible
		if (*(u32*)0x0024693C == 1) {
			configMenuDisable();
			padEnableInput();
		}
#endif

		// send patch game config on create game
		GameSettings * gameSettings = gameGetSettings();
		if (gameSettings && gameSettings->GameLoadStartTime < 0) {
			// if host and just entered staging, send patch game config
			if (gameAmIHost() && !isInStaging) {
				// copy over last game config as host
				memcpy(&gameConfig, &gameConfigHostBackup, sizeof(PatchGameConfig_t));
				// Reset patchStateContainer.customMapId to none
				patchStateContainer.customMapId = 0;

				// send
				configTrySendGameConfig();
			}

			if (!isInStaging) {
				memset(&patched, 0, sizeof(PatchPatches_t));
				patched.fluxShotColor = -1;
				patched.fluxGlowColor = -1;
			}


			isInStaging = 1;
		} else {
			isInStaging = 0;
		}
	}

	// process modules
	processGameModules();

	if (patchStateContainer.updateGameState) {
		patchStateContainer.updateGameState = 0;
		netSendCustomAppMessage(netGetLobbyServerConnection(), NET_LOBBY_CLIENT_INDEX, CUSTOM_MSG_ID_CLIENT_SET_GAME_STATE, sizeof(UpdateGameStateRequest_t), &patchStateContainer.gameStateUpdate);
	}

	// Call this last
	uyaPostUpdate();

	return 0;
}
