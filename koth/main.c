/***************************************************
 * FILENAME :        main.c
 * DESCRIPTION :
 *      KOTH custom game mode entrypoints.
 */

#include <tamtypes.h>
#include <string.h>

#include <libuya/game.h>
#include <libuya/gamesettings.h>
#include <libuya/ui.h>
#include <libuya/uya.h>
#include "module.h"
#include "config.h"
#include "include/koth.h"

static int matchInitialized;
int isCustomMap = 0;
static PatchGameConfig_t lastGameConfig;

static void setLobbyGameOptions(void);

//--------------------------------------------------------------------------
void gameStart(struct GameModule * module, PatchConfig_t * config, PatchGameConfig_t * gameConfig, PatchStateContainer_t *gameState)
{
	GameSettings * gameSettings = gameGetSettings();

	uyaPreUpdate();

	// Ensure in game
	if (!gameSettings || !isInGame()) {
		// If we dropped out of a match, clear KOTH state so the next game starts fresh.
		if (matchInitialized) {
			kothReset();
			matchInitialized = 0;
		}
		uyaPostUpdate();
		return;
	}

	// Apply per-player visual preferences.
	kothSetUserConfig(config);

	// Apply config once per match or when game rules change.
	{
		int currentSeed = gameConfig ? gameConfig->grSeed : 0;
		if (!matchInitialized || currentSeed != lastGameConfig.grSeed || (gameConfig &&
		    (gameConfig->grKothHillSizeIdx != lastGameConfig.grKothHillSizeIdx ||
		     gameConfig->grKothContestedStopsScore != lastGameConfig.grKothContestedStopsScore ||
		     gameConfig->grKothPointStacking != lastGameConfig.grKothPointStacking))) {
			kothSetConfig(gameConfig);
			lastGameConfig.grSeed = currentSeed;
			if (gameConfig)
				memcpy(&lastGameConfig, gameConfig, sizeof(lastGameConfig));
			else
				memset(&lastGameConfig, 0, sizeof(lastGameConfig));
		}
	}

	// initialize
	if (!matchInitialized) {
		matchInitialized = 1;
		isCustomMap = gameConfig ? gameConfig->isCustomMap : 0;
		kothReset();
		// Reapply config after reset so size/seed stick on first init.
		kothSetConfig(gameConfig);
		uyaPostUpdate();
		return;
	}

	// tick
	kothTick();

	uyaPostUpdate();
	return;
}

//--------------------------------------------------------------------------
void lobbyStart(struct GameModule * module, PatchConfig_t * config, PatchGameConfig_t * gameConfig, PatchStateContainer_t *gameState)
{
	UiMenu_t *menu;

	// Lobby
	if (menu = uiGetActiveMenu(UI_MENU_STAGING, 0), menu != NULL) {
		// Ensure KOTH state is clean when entering staging for a new match.
		if (matchInitialized) {
			kothReset();
			matchInitialized = 0;
		}
		setLobbyGameOptions();
	} else if (menu = uiGetActiveMenu(UI_MENU_END_GAME_DETAILS, 0), menu != NULL) {
		// scoreboard spot if needed
	}
}

//--------------------------------------------------------------------------
void loadStart(struct GameModule * module, PatchStateContainer_t * gameState)
{
	setLobbyGameOptions();
}

static void setLobbyGameOptions(void)
{
	// set game options
	GameOptions * gameOptions = gameGetOptions();
	GameSettings* gameSettings = gameGetSettings();
	if (!gameOptions || !gameSettings || gameSettings->GameLoadStartTime <= 0)
		return;

	// Keep DM base rules but ensure frag limit is off; KOTH handles scoring.
	gameSettings->GameType = GAMETYPE_DM;
	gameOptions->GameFlags.MultiplayerGameFlags.FragLimit = 0;
	gameOptions->GameFlags.MultiplayerGameFlags.Chargeboots = 1;
	gameOptions->GameFlags.MultiplayerGameFlags.PlayerNames = 1;
}
