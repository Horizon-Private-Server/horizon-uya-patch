#include <tamtypes.h>

#include <libuya/stdio.h>
#include <libuya/string.h>
#include <libuya/player.h>
#include <libuya/utils.h>
#include <libuya/game.h>
#include <libuya/interop.h>
#include <libuya/moby.h>
#include <libuya/graphics.h>
#include <libuya/gamesettings.h>
#include <libuya/spawnpoint.h>
#include <libuya/ui.h>
#include <libuya/time.h>
#include <libuya/net.h>
#include <libuya/team.h>
#include <libuya/math.h>
#include <libuya/map.h>
#include <libuya/hud.h>
#include "messageid.h"
#include "config.h"
#include "include/koth.h"
#include "hills.h"
#ifdef KOTH_DEBUG_HILLS
#include "debug.h"
#endif

#define KOTH_ENABLE_HILL_SYNC 1
#define KOTH_FADE_WARNING 1
#define KOTH_FADE_MIN_TRANSPARENCY 0.2f
#define KOTH_FADE_FREQUENCY 0.6f
#define KOTH_SIZE_OPTIONS 7

#define KOTH_HUD_SPRITE (SPRITE_HUD_BOLT)
#define KOTH_TIMER_ICON_SPRITE (0x63) // clock_widget
#define KOTH_HUD_CONTAINER_ID (0xacdc0000)
#define KOTH_HUD_FRAME_ID (KOTH_HUD_CONTAINER_ID + 1)


// Set to 1 to enable verbose KOTH debugging at compile time.
#define KOTH_DEBUG 0
#if KOTH_DEBUG
#define KOTH_LOG(fmt, args...) printf(fmt, ##args)
#else
#define KOTH_LOG(fmt, args...) ((void)0)
#endif

#ifndef TEAM_MAX
#define TEAM_MAX 8
#endif


#define KOTH_SCORE_TICK_MS     (TIME_SECOND)
#define KOTH_HILL_ACTIVE_MS    (TIME_SECOND * 60)
#define KOTH_NAME_MAX_LEN      (7)

#ifndef KOTH_RING_WALL_FX
#define KOTH_RING_WALL_FX FX_TIRE_TRACKS
#endif

//TODO 1.1 is best at default scaling, but is a bit much if scaled 4x. Using less but may want to dynamically adjust 
#define KOTH_SCORE_MARGIN_CIRCLE 1.0f // TODO: restore small margin (was 1.07f) if boundary leniency is desired

// Toggle how the active hill is selected each rotation window
// Define KOTH_RANDOM_ORDER to cycle hills in a deterministic randomized order without replacement.
// Leave undefined to rotate in fixed index order.
#define KOTH_RANDOM_ORDER

// Exposed from koth/main.c for map source selection.
extern int isCustomMap;

typedef struct kothHill {
	/* 0x00 */ VECTOR position;
	/* 0x10 */ float radiusX;
	/* 0x14 */ float radiusY;
	/* 0x18 */ float footprintRx;
	/* 0x1c */ float footprintRy;
	/* 0x20 */ VECTOR axisX;
	/* 0x30 */ VECTOR axisY;
	/* 0x40 */ VECTOR axisUp;
	/* 0x50 */ float height;
	/* 0x54 */ int isCircle;
	/* 0x60 */ VECTOR inverseX;
	/* 0x70 */ VECTOR inverseZ;
	/* 0x80 */ VECTOR inverseUp;
} kothHill_t;

typedef struct hillVars {
	/* 0x00 */ int index;
} hillVars_t;

static Moby* hillMoby;
static int hillClass;
static int lastHillMap;
static float hillScroll;
static int syncedHillIndex = -1;
static int syncedHillWindow;
static int kothTeamScores[TEAM_MAX];
static int scoreAccounts[GAME_MAX_PLAYERS];
static int scoreClients[GAME_MAX_PLAYERS];
static int scoreTeams[GAME_MAX_PLAYERS];
static int scoreRosterReady;

typedef struct KothScoreRow {
    int team;
    int score;
} KothScoreRow_t;

typedef struct KothHudCache {
    int scoreboardDirty;
    int lastScoreboardRefreshSecond;
    int numRows;
    int maxScore;
    KothScoreRow_t rows[GAME_MAX_PLAYERS];
    int timerSeconds;
    int timerTextWidth;
    char timerBuf[32];
} KothHudCache_t;

static kothHill_t hills[KOTH_MAX_HILLS];
static int hillCount = 0;
static int initialized = 0;
static int gameEndHookInstalled = 0;
static int gameEndHandled = 0;
static int handlerInstalled = 0;
static int nextScoreTickTime = 0;
static int gameOverTriggered = 0;
static int hillCycleStartTime = 0;
static int lastTimeStart = -1;
#if KOTH_ENABLE_HILL_SYNC
static int lastActiveHillIdx = -1;
#endif
static int hillSizeIdx = 0; // synced hill size index
static const float KOTH_HILL_SCALE_TABLE[KOTH_SIZE_OPTIONS] = {1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f};
static float hillScale = 1.0f; // default scale (idx 0)
static int kothContestedStopsScore = 0;
static int kothPointStacking = 0;
static float kothScrollStep = 0.007f;
static int kothAlphaNearBase = 0x40;
static int kothAlphaFarBase = 0;
static int kothAlphaFloorBase = 0x28;
static int kothRingWallFx = KOTH_RING_WALL_FX;
static int kothUserCfgPollTimeMs = -TIME_SECOND;
static int radarInitialized = 0;
static KothHudCache_t kothHudCache = {
    .scoreboardDirty = 1,
    .lastScoreboardRefreshSecond = -1,
    .timerSeconds = -1,
};
#ifdef KOTH_RANDOM_ORDER
static int hillOrder[KOTH_MAX_HILLS];
static int hillOrderCount = 0;

// simple LCG for deterministic shuffling
static u32 kothRngNext(u32 *state)
{
    *state = (*state * 1664525u + 1013904223u);
    return *state;
}

static int kothRandRange(u32 *state, int min, int max)
{
    if (max <= min)
        return min;
    u32 r = kothRngNext(state);
    return min + (int)(r % (u32)(max - min));
}
#endif

static void kothApplyScaleToHill(kothHill_t* hill)
{
	if (!hill)
		return;
	hill->footprintRx = hill->radiusX * hillScale;
	hill->footprintRy = hill->radiusY * hillScale;
}

static void kothOnHillSizeUpdated(void)
{
    if (hillScale <= 0)
        hillScale = 1.0f;

    int i;
    for (i = 0; i < hillCount; ++i) {
        kothApplyScaleToHill(&hills[i]);
    }
}
static int kothScores[GAME_MAX_PLAYERS];
static PatchGameConfig_t *kothConfig = NULL;
static int lastSeed = 0;
#if KOTH_DEBUG
static int kothInitLogged;
#endif

VariableAddress_t vaResurrectSpawnDistance = {
#if UYA_PAL
    .Lobby = 0x00671760,
    .Bakisi = 0x00545108,
    .Hoven = 0x005472d0,
    .OutpostX12 = 0x0053cba8,
    .KorgonOutpost = 0x0053a290,
    .Metropolis = 0x00539690,
    .BlackwaterCity = 0x00536e78,
    .CommandCenter = 0x005366d0,
    .BlackwaterDocks = 0x00538f50,
    .AquatosSewers = 0x00538250,
    .MarcadiaPalace = 0x00537bd0,
#else
    .Lobby = 0x0066ee10,
    .Bakisi = 0x005427f8,
    .Hoven = 0x00544900,
    .OutpostX12 = 0x0053a218,
    .KorgonOutpost = 0x00537980,
    .Metropolis = 0x00536d80,
    .BlackwaterCity = 0x005344e8,
    .CommandCenter = 0x00533f18,
    .BlackwaterDocks = 0x00536758,
    .AquatosSewers = 0x00535a98,
    .MarcadiaPalace = 0x005353d8,
#endif
};

// TIME_UP gameEnd callsites shared by team and FFA modes.
static VariableAddress_t vaGameTimerEndHook = {
#if UYA_PAL
	.Lobby = 0x0067063c,
	.Bakisi = 0x00543fe4,
	.Hoven = 0x005461ac,
	.OutpostX12 = 0x0053ba84,
	.KorgonOutpost = 0x0053916c,
	.Metropolis = 0x0053856c,
	.BlackwaterCity = 0x00535d54,
	.CommandCenter = 0x005355ac,
	.BlackwaterDocks = 0x00537e2c,
	.AquatosSewers = 0x0053712c,
	.MarcadiaPalace = 0x00536aac,
#else
	.Lobby = 0x0066dcec,
	.Bakisi = 0x005416d4,
	.Hoven = 0x005437dc,
	.OutpostX12 = 0x005390f4,
	.KorgonOutpost = 0x0053685c,
	.Metropolis = 0x00535c5c,
	.BlackwaterCity = 0x005333c4,
	.CommandCenter = 0x00532df4,
	.BlackwaterDocks = 0x00535634,
	.AquatosSewers = 0x00534974,
	.MarcadiaPalace = 0x005342b4,
#endif
};


static float clampf(float value, float min, float max)
{
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

static int clampi(int value, int min, int max)
{
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

static int kothValidPlayerIdx(int idx)
{
    return idx >= 0 && idx < GAME_MAX_PLAYERS;
}

static int kothFloatIsSane(float value)
{
    // Reject NaN and obviously bogus HUD coordinates before they reach UI code.
    return value == value && value > -10000.0f && value < 10000.0f;
}

static int kothVectorIsSane(VECTOR value)
{
    return kothFloatIsSane(value[0]) && kothFloatIsSane(value[1]) && kothFloatIsSane(value[2]);
}

static void kothEnsureCycleStart(void);
static int kothGetActiveHillIndex(void);
static int kothUseTeams(void);
#if KOTH_ENABLE_HILL_SYNC
static void kothBroadcastHillIndex(int hillIdx);
#endif
static void kothOnHillSizeUpdated(void);
static int kothRespawnDistanceIsCustom(void);
static float kothGetInsideRespawnDistance(void);
static float kothGetOutsideRespawnDistance(void);
static float kothSelectRespawnDistance(Player *player);
static void kothUpdateRespawnDistance(Player *player);
static void kothUpdateRespawnDistanceForLocals(void);
typedef struct KothOccupancyResult {
    int occupantTeam;
    int controllingPlayerIdx;
    int contested;
    int occupantCount;
    int accumR;
    int accumG;
    int accumB;
} KothOccupancyResult_t;
static void kothScanHillOccupants(KothOccupancyResult_t *out, int accumulateColor);
static int kothHillIsContested(void);
static u32 kothGetActiveHillColor(void);
static float kothGetBlinkScale(void);
static int kothGetCurrentHillTimeLeftMs(void);
static void kothInvalidateTimerDisplayCache(void);
static void kothInvalidateScoreboardCache(void);
static void kothUpdateTimerDisplayCache(void);
void radarUpdate(void);
static void kothRefreshScoreboardCache(GameSettings *s, GameOptions *o, int maxScore, int *scores);

static float kothMapScrollSpeed(char value)
{
    static const float options[] = {1.0f, 0.5f, 0.25f, 0.0f};
    int idx = value;
    if (idx < 0 || idx >= (int)(sizeof(options) / sizeof(options[0])))
        idx = 0;
    return options[idx];
}

static float kothMapHillAlphaScale(char value)
{
    static const float options[] = {1.0f, 0.75f, 0.5f, 0.25f, 0.10f};
    int idx = value;
    if (idx < 0 || idx >= (int)(sizeof(options) / sizeof(options[0])))
        idx = 0;
    return options[idx];
}

void kothSetUserConfig(PatchConfig_t *config)
{
    int now = gameGetTime();
    if (now - kothUserCfgPollTimeMs < (TIME_SECOND >> 1))
        return;
    kothUserCfgPollTimeMs = now;

	kothScrollStep = 0.007f * kothMapScrollSpeed(config ? config->kothScrollSpeed : 0);

	float alphaScale = kothMapHillAlphaScale(config ? config->kothHillTransparency : 0);
    kothAlphaNearBase = (int)(0x40 * alphaScale);
    kothAlphaFarBase = 0;
    kothAlphaFloorBase = (int)(0x28 * alphaScale);
    if (kothAlphaNearBase > 0xFF) kothAlphaNearBase = 0xFF;
    if (kothAlphaFarBase > 0xFF) kothAlphaFarBase = 0xFF;
    if (kothAlphaFloorBase > 0xFF) kothAlphaFloorBase = 0xFF;

    // Clamp FX id; fall back to default wall effect on invalid values.
    int fxId = config ? (int)config->kothHillFxId : KOTH_RING_WALL_FX;
    if (fxId < 0 || fxId > 105)
        fxId = KOTH_RING_WALL_FX;
#ifdef KOTH_DEBUG_HILLS
	// Use the tested texture while validating hill geometry and UVs.
	fxId = KOTH_RING_WALL_FX;
#endif
    kothRingWallFx = fxId;
}

void kothSetConfig(PatchGameConfig_t *config)
{
    kothConfig = config;
    int seedRaw = config ? config->grSeed : 0;
    // Hill size is now sent explicitly.
    int sizeIdx = config ? config->grKothHillSizeIdx : 0;
    if (sizeIdx < 0 || sizeIdx >= KOTH_SIZE_OPTIONS)
        sizeIdx = 0;
    hillSizeIdx = sizeIdx;
    hillScale = KOTH_HILL_SCALE_TABLE[hillSizeIdx];
    // Seed no longer carries size; keep lower bits for randomness if needed.
    lastSeed = seedRaw & 0x0FFFFFFF;
    kothContestedStopsScore = config ? config->grKothContestedStopsScore : 0;
    kothPointStacking = config ? config->grKothPointStacking : 0;
    kothOnHillSizeUpdated();
    kothInvalidateTimerDisplayCache();
    kothInvalidateScoreboardCache();
#if KOTH_DEBUG
    KOTH_LOG("[KOTH][DBG] config set sizeIdx=%d scale=%d seedLow=0x%X\n", hillSizeIdx, (int)hillScale, lastSeed);
#endif
}

static void kothCopyName(char *dst, const char *src)
{
    int i = 0;
    for (i = 0; i < KOTH_NAME_MAX_LEN && src[i]; ++i)
        dst[i] = src[i];
    dst[i] = 0;
}

static int kothUseTeams(void)
{
    GameOptions *go = gameGetOptions();
    return go && go->GameFlags.MultiplayerGameFlags.Teams;
}


static int kothAddHill(const Cuboid* cuboid)
{
	kothHill_t* hill;
	float x, z, up;
	if (hillCount >= KOTH_MAX_HILLS)
		return 0;
	hill = &hills[hillCount];
	vector_copy(hill->axisX, cuboid->matrix.v0);
	vector_copy(hill->axisY, cuboid->matrix.v1);
	vector_copy(hill->axisUp, cuboid->matrix.v2);
	x = vector_length(hill->axisX);
	z = vector_length(hill->axisY);
	up = vector_length(hill->axisUp);
	if (x <= 0 || z <= 0 || up <= 0)
		return 0;
	vector_copy(hill->position, cuboid->pos);
	hill->position[3] = 1;
	hill->radiusX = x;
	hill->radiusY = z;
	hill->isCircle = up > 1.0001f;
	hill->height = up;
	vector_normalize(hill->axisX, hill->axisX);
	vector_normalize(hill->axisY, hill->axisY);
	vector_normalize(hill->axisUp, hill->axisUp);
	// Reciprocal basis converts world-space deltas into the drawn hill's local axes.
	vector_outerproduct(hill->inverseX, hill->axisY, hill->axisUp);
	float determinant = vector_innerproduct_unscaled(hill->axisX, hill->inverseX);
	if (!(fabsf(determinant) > 0.0001f))
		return 0;
	vector_outerproduct(hill->inverseZ, hill->axisUp, hill->axisX);
	vector_outerproduct(hill->inverseUp, hill->axisX, hill->axisY);
	vector_scale(hill->inverseX, hill->inverseX, 1.0f / determinant);
	vector_scale(hill->inverseZ, hill->inverseZ, 1.0f / determinant);
	vector_scale(hill->inverseUp, hill->inverseUp, 1.0f / determinant);
	++hillCount;
	kothApplyScaleToHill(hill);
	return 1;
}

static void scanHillsOnce(void)
{
	if (initialized)
		return;
	getHillCuboids(isCustomMap, kothAddHill, &hillClass);
	if (!hillCount)
		return;
#ifdef KOTH_RANDOM_ORDER
	int i;
	hillOrderCount = hillCount;
	u32 hillOrderSeed = kothConfig ? (u32)kothConfig->grSeed : 1;
	if (!hillOrderSeed)
		hillOrderSeed = 1;
	for (i = 0; i < hillCount; ++i)
		hillOrder[i] = i;
	for (i = hillCount - 1; i > 0; --i) {
		int j = kothRandRange(&hillOrderSeed, 0, i + 1);
		int temp = hillOrder[i];
		hillOrder[i] = hillOrder[j];
		hillOrder[j] = temp;
	}
#endif
	initialized = 1;
}

static int kothHillContains(int index, Player* player)
{
	VECTOR delta;
	float x, z, y;
	if (!player || index < 0 || index >= hillCount)
		return 0;
	kothHill_t* hill = &hills[index];
	vector_subtract(delta, player->playerPosition, hill->position);
	x = vector_innerproduct_unscaled(delta, hill->inverseX);
	z = vector_innerproduct_unscaled(delta, hill->inverseZ);
	y = vector_innerproduct_unscaled(delta, hill->inverseUp);
	if (y < -1.25f || y > hill->height + 6)
		return 0;
	int isCircle = hill->isCircle;
#ifdef KOTH_DEBUG_HILLS
	isCircle = kothDebugShape(isCircle);
#endif
	if (isCircle) {
		x /= hill->footprintRx * KOTH_SCORE_MARGIN_CIRCLE;
		z /= hill->footprintRy * KOTH_SCORE_MARGIN_CIRCLE;
		if (x * x + z * z > 1)
			return 0;
	} else if (fabsf(x) > hill->footprintRx || fabsf(z) > hill->footprintRy) {
		return 0;
	}
	return 1;
}

static int playerInsideHill(Player* player)
{
	return kothHillContains(kothGetActiveHillIndex(), player);
}

static void kothUpdateRoster(void)
{
	GameSettings* settings = gameGetSettings();
	int i;
	if (!settings)
		return;
	for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
		int client = settings->PlayerClients[i];
		int account = client >= 0 ? settings->PlayerAccountIds[i] : -1;
		if (!scoreRosterReady || scoreClients[i] != client || scoreAccounts[i] != account) {
			kothScores[i] = 0;
			kothInvalidateScoreboardCache();
		}
		scoreClients[i] = client;
		scoreAccounts[i] = account;
		scoreTeams[i] = client >= 0 ? settings->PlayerTeams[i] : -1;
	}
	scoreRosterReady = 1;
}

static void kothSetScore(int index, int score)
{
	if (!kothValidPlayerIdx(index) || score <= kothScores[index])
		return;
	int team = scoreTeams[index];
	if (gameAmIHost() && team >= 0 && team < TEAM_MAX)
		kothTeamScores[team] += score - kothScores[index];
	kothScores[index] = score;
	kothInvalidateScoreboardCache();
}

static void broadcastScore(int playerIdx)
{
    if (!kothValidPlayerIdx(playerIdx))
        return;

    void *connection = netGetDmeServerConnection();
    if (!connection)
        return;

    kothScoreUpdate_t msg;
    msg.PlayerIdx = (char)playerIdx;
    msg.Team = scoreTeams[playerIdx];
	msg.Reserved = 0;
	msg.Score = kothScores[playerIdx];
	msg.AccountId = scoreAccounts[playerIdx];
	msg.ClientId = scoreClients[playerIdx];

    netBroadcastCustomAppMessage(connection, CUSTOM_MSG_ID_KOTH_SCORE_UPDATE, sizeof(msg), &msg);
}

static void kothAwardHillScoreForLocals(void)
{
    int i;
    for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
        Player *p = playerGetFromSlot(i);
        if (!p || playerIsDead(p) || p->vehicle || !p->isLocal)
            continue;

        int playerIdx = p->mpIndex;
        if (!kothValidPlayerIdx(playerIdx))
            continue;

        if (playerInsideHill(p)) {
            kothSetScore(playerIdx, kothScores[playerIdx] + 1);
            broadcastScore(playerIdx);
        }
    }
}

static int kothHillIsContested(void)
{
    KothOccupancyResult_t occ;
    kothScanHillOccupants(&occ, 0);
    return occ.contested;
}

static void kothScanHillOccupants(KothOccupancyResult_t *out, int accumulateColor)
{
    if (!out)
        return;
    out->occupantTeam = -1;
    out->controllingPlayerIdx = -1;
    out->contested = 0;
    out->occupantCount = 0;
    out->accumR = out->accumG = out->accumB = 0;

    int teamsMode = kothUseTeams();
    int i;
    for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
        Player *p = playerGetFromSlot(i);
        if (!p || playerIsDead(p) || p->vehicle)
            continue;
        if (!playerInsideHill(p))
            continue;

        ++out->occupantCount;
        if (accumulateColor) {
            int colorIdx = teamsMode ? p->mpTeam : p->mpIndex;
            if (colorIdx < 0)
                colorIdx = 0;
            u32 color = TEAM_COLORS[colorIdx % TEAM_MAX];
            out->accumR += (color >> 16) & 0xFF;
            out->accumG += (color >> 8) & 0xFF;
            out->accumB += color & 0xFF;
        }

        if (teamsMode) {
            int team = p->mpTeam;
            int playerIdx = p->mpIndex;
            if (!kothValidPlayerIdx(playerIdx))
                continue;
            if (out->occupantTeam < 0) {
                out->occupantTeam = team;
                out->controllingPlayerIdx = playerIdx; // first occupant is authoritative scorer
            } else if (team != out->occupantTeam) {
                out->contested = 1;
            } else if (playerIdx < out->controllingPlayerIdx) {
                out->controllingPlayerIdx = playerIdx; // keep lowest mpIndex for determinism
            }
        } else {
            if (out->occupantCount > 1)
                out->contested = 1;
            if (out->controllingPlayerIdx < 0 && kothValidPlayerIdx(p->mpIndex))
                out->controllingPlayerIdx = p->mpIndex;
        }
    }
}

static void updateScores(void)
{

    // Optional host-owned flat team rate: award exactly one tick per team regardless of stacked teammates.
    if (kothPointStacking && kothUseTeams()) {
        // Let host own the award to keep totals deterministic and reduce duplicate broadcasts.
        if (!gameAmIHost())
            return;

        KothOccupancyResult_t occ;
        kothScanHillOccupants(&occ, 0);
        if (kothContestedStopsScore) {
            // Respect contested-off flag; otherwise skip scoring when multiple teams are present.
            if (occ.contested)
                return;

            int scorerIdx = occ.controllingPlayerIdx;
            if (occ.occupantTeam < 0 || scorerIdx < 0)
                return;

            kothSetScore(scorerIdx, kothScores[scorerIdx] + 1);
            broadcastScore(scorerIdx);
        } else {
            // Contested scoring allowed: award one tick per team with at least one occupant.
            int teamScorer[TEAM_MAX];
            memset(teamScorer, 0xFF, sizeof(teamScorer));

			int i;
            for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
                Player *p = playerGetFromSlot(i);
                if (!p || playerIsDead(p) || p->vehicle)
                    continue;
                if (!playerInsideHill(p))
                    continue;
                int team = p->mpTeam;
                int playerIdx = p->mpIndex;
                if (team < 0 || team >= TEAM_MAX)
                    continue;
                if (!kothValidPlayerIdx(playerIdx))
                    continue;
                if (teamScorer[team] < 0 || playerIdx < teamScorer[team])
                    teamScorer[team] = playerIdx;
            }

            for (i = 0; i < TEAM_MAX; ++i) {
                int scorerIdx = teamScorer[i];
                if (scorerIdx < 0)
                    continue;
                kothSetScore(scorerIdx, kothScores[scorerIdx] + 1);
                broadcastScore(scorerIdx);
            }
        }
        return;
    }

    // Fast path: legacy behavior when contested scoring is disabled.
    if (!kothContestedStopsScore) {
        kothAwardHillScoreForLocals();
        return;
    }

    // Contested mode: block scoring if more than one team (or more than one body in FFA) occupies the hill.
    if (kothHillIsContested())
        return;

    // Award points to locals only when uncontested.
    kothAwardHillScoreForLocals();
}

static int kothGetScoreLimit(void)
{
    static const int SCORE_LIMIT_OPTIONS[] = {
        0, 50, 100, 150, 200, 250, 300, 350, 400, 450, 500, 750, 1000, 2000
    };

    int idx = kothConfig ? (int)kothConfig->grKothScoreLimit : 0;
    if (idx < 0 || idx >= (int)COUNT_OF(SCORE_LIMIT_OPTIONS))
        return SCORE_LIMIT_OPTIONS[0];

    return SCORE_LIMIT_OPTIONS[idx];
}

static int kothGetHillDurationMs(void)
{
    static const int HILL_DURATION_OPTIONS_MS[] = {
        KOTH_HILL_ACTIVE_MS,        // 60
        TIME_SECOND * 90,
        TIME_SECOND * 120,
        TIME_SECOND * 180,
        TIME_SECOND * 240,
        TIME_SECOND * 300,
		0 // Fixed at the first authored hill.
    };

    int idx = kothConfig ? (int)kothConfig->grKothHillDuration : 0;
    if (idx < 0 || idx >= (int)COUNT_OF(HILL_DURATION_OPTIONS_MS))
        idx = 0;

    return HILL_DURATION_OPTIONS_MS[idx];
}

static int kothFindLeader(int *outScore, int *outTie)
{
    GameSettings *gs = gameGetSettings();
    if (!gs)
        return -1;

    int useTeams = kothUseTeams();
    int leaderIdx = -1;
    int leaderScore = 0;
    int isTie = 0;
    GameData *gd = gameGetData();

    if (useTeams) {
        int teamScores[TEAM_MAX];
        char teamSeen[TEAM_MAX];
        memcpy(teamScores, kothTeamScores, sizeof(teamScores));
        memset(teamSeen, 0, sizeof(teamSeen));
        int teamKills[TEAM_MAX];
        memset(teamKills, 0, sizeof(teamKills));

        int i;
        for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
            Player *p = playerGetFromSlot(i);
            if (!p)
                continue;
            int playerIdx = p->mpIndex;
            if (!kothValidPlayerIdx(playerIdx))
                continue;
            int team = gs->PlayerTeams[playerIdx];
            if (team < 0 || team >= TEAM_MAX)
                continue;
            teamSeen[team] = 1;

            teamKills[team] += gd ? gd->playerStats.frag[playerIdx].kills : 0;
        }

        int t;
        for (t = 0; t < TEAM_MAX; ++t) {
            if (!teamSeen[t] && !teamScores[t])
                continue;
            int score = teamScores[t];
            if (leaderIdx < 0 || score > leaderScore) {
                leaderIdx = t;
                leaderScore = score;
                isTie = 0;
            } else if (score == leaderScore) {
                // tie-break on kills between tied top teams only
                if (teamKills[t] > teamKills[leaderIdx]) {
                    leaderIdx = t;
                    leaderScore = score;
                    isTie = 0;
                } else if (teamKills[t] == teamKills[leaderIdx]) {
                    isTie = 1;
                }
            }
        }
    } else {
            char seen[GAME_MAX_PLAYERS];
        int i;

        memset(seen, 0, sizeof(seen));
        for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
            Player *p = playerGetFromSlot(i);
            if (!p)
                continue;

            int idx = p->mpIndex;
            if (idx < 0 || idx >= GAME_MAX_PLAYERS)
                continue;
            if (seen[idx])
                continue;
            if (!gs->PlayerNames[idx][0])
                continue;

            seen[idx] = 1;
            int score = kothScores[idx];
            int kills = gd ? gd->playerStats.frag[idx].kills : 0;
            if (leaderIdx < 0 || score > leaderScore) {
                leaderIdx = idx;
                leaderScore = score;
                isTie = 0;
            } else if (score == leaderScore) {
                // tie-break on kills between tied top players only
                int leaderKills = gd ? gd->playerStats.frag[leaderIdx].kills : 0;
                if (kills > leaderKills) {
                    leaderIdx = idx;
                    leaderScore = score;
                    isTie = 0;
                } else if (kills == leaderKills) {
                    isTie = 1;
                }
            }
        }
    }

    if (outScore)
        *outScore = leaderScore;
    if (outTie)
        *outTie = isTie;
    return leaderIdx;
}

static int kothSetWinnerFields(int winnerIdx, int reason, int endGame)
{
    GameSettings *gs = gameGetSettings();
    GameOptions *go = gameGetOptions();
    GameData *gd = gameGetData();
    if (!gs || !go || !gd)
        return 0;

    int useTeams = go->GameFlags.MultiplayerGameFlags.Teams;
    int winnerId = winnerIdx;
    if (useTeams) {
        if (winnerId < 0 || winnerId >= TEAM_MAX)
            return 0;
    } else {
        if (winnerId < 0 || winnerId >= GAME_MAX_PLAYERS)
            return 0;
    }
    if (winnerId < 0)
        return 0;

    gd->gameEndReason = reason;
    gameSetWinner(winnerId, useTeams);
    if (endGame)
        gameEnd(reason);
    gameOverTriggered = 1;
    return 1;
}

static void kothDeclareWinner(int winnerIdx, int reason)
{
    if (!kothSetWinnerFields(winnerIdx, reason, 1))
        return;
}

static void runGameEnd(int reason)
{
    /*
     * Hooked gameEnd callsite: run custom logic once, then forward to the real gameEnd.
     */
    int forwardReason = reason;
#if KOTH_DEBUG
    GameData *gd = gameGetData();
    int timeNow = gameGetTime();
    int timeStart = gd ? gd->timeStart : -1;
    int timeEnd = gd ? gd->timeEnd : -1;
    KOTH_LOG("[KOTH][DBG] runGameEnd reason=%d timeNow=%d timeStart=%d timeEnd=%d handled=%d\n", reason, timeNow, timeStart, timeEnd, gameEndHandled);
#endif

    if (!gameEndHandled) {
        gameEndHandled = 1;
        if (reason == GAME_END_TIME_UP) {
            int leaderScore = 0;
            int isTie = 0;
            int leaderIdx = kothFindLeader(&leaderScore, &isTie);
            KOTH_LOG("[KOTH][DBG] runGameEnd TIME_UP leaderIdx=%d leaderScore=%d isTie=%d\n", leaderIdx, leaderScore, isTie);
            if (leaderIdx >= 0 && !isTie) {
                // Mirror score-limit path to avoid base TIME_UP overriding the winner.
                kothSetWinnerFields(leaderIdx, GAME_END_TEAM_WIN, 0);
                KOTH_LOG("[KOTH][DBG] runGameEnd set winner idx=%d reason=%d (TEAM_WIN)\n", leaderIdx, GAME_END_TEAM_WIN);
                forwardReason = GAME_END_TEAM_WIN;
            }
        }
    }

    // Forward to original gameEnd.
    gameEnd(forwardReason);
}

static void kothCheckVictory(void)
{
    if (gameOverTriggered)
        return;
    if (!gameAmIHost())
        return;

    GameData *gd = gameGetData();
    if (!gd)
        return;

    int leaderScore = 0;
    int isTie = 0;
    int leaderIdx = kothFindLeader(&leaderScore, &isTie);

    int timeStart = gd ? gd->timeStart : 0;
    int timeEndRaw = gd ? gd->timeEnd : 0;
    // Treat timeEnd as a duration from timeStart; base game appears to keep duration rather than absolute end.
    int resolvedEnd = (timeStart > 0 && timeEndRaw > 0) ? (timeStart + timeEndRaw) : -1;
    int timerActive = resolvedEnd > timeStart;

    if (timerActive) {
        int now = gameGetTime();
        int timeLeft = resolvedEnd - now;
        static int lastTimerDebugSec = -1;
        int nowSec = now / 1000;
        if (timeLeft <= 2000 && nowSec != lastTimerDebugSec) {
#if KOTH_DEBUG
            KOTH_LOG("[KOTH][DBG] timer expire check timeNow=%d timeStart=%d timeEndRaw=%d resolvedEnd=%d timeLeft=%d leaderIdx=%d leaderScore=%d isTie=%d\n", now, timeStart, timeEndRaw, resolvedEnd, timeLeft, leaderIdx, leaderScore, isTie);
            lastTimerDebugSec = nowSec;
            // Dump scoreboard snapshot to verify host view of scores and teams.
            GameSettings *gsDbg = gameGetSettings();
            if (gsDbg) {
                int p;
                for (p = 0; p < GAME_MAX_PLAYERS; ++p) {
                    if (!gsDbg->PlayerNames[p][0])
                        continue;
                    int team = gsDbg->PlayerTeams[p];
                    char dbgName[KOTH_NAME_MAX_LEN + 1];
                    kothCopyName(dbgName, gsDbg->PlayerNames[p]);
                    KOTH_LOG("[KOTH][DBG] scoreboard idx=%d team=%d name=%s score=%d\n", p, team, dbgName, kothScores[p]);
                }
            }
            if (!isTie && leaderIdx >= 0) {
                KOTH_LOG("[KOTH][DBG] timer expire would set winner idx=%d reason=%d (TEAM_WIN)\n", leaderIdx, GAME_END_TEAM_WIN);
            } else if (leaderIdx < 0) {
                KOTH_LOG("[KOTH][DBG] timer expired but no leader found\n");
            } else {
                // TODO: decide tie behavior (end game without winner vs. wait for hook)
            }
#endif
        }
        if (timeLeft <= 0)
            return;
    }

    if (leaderIdx < 0)
        return;

    int scoreLimit = kothGetScoreLimit();
    if (scoreLimit > 0 && leaderScore >= scoreLimit && !isTie) {
        kothDeclareWinner(leaderIdx, GAME_END_TEAM_WIN);
        return;
    }
}

static float fmodf(float x, float y)
{
    float quotient = x / y;
    int truncated = (int)quotient;
    return x - ((float)truncated * y);
}

#if KOTH_FADE_WARNING
// Fade/pulse as we approach hill rotation.
static float kothGetBlinkScale(void)
{
    float fadeScale = 1.0f;
    const int warnMs = 10 * TIME_SECOND;
    int timeLeft = kothGetCurrentHillTimeLeftMs();

    if (timeLeft > 0 && timeLeft < warnMs) {
        float t = (float)timeLeft / (float)TIME_SECOND;

        // Convert time into an angle (radians) for a periodic wave
        float angle = t * KOTH_FADE_FREQUENCY * 2.0f * MATH_PI;

        // Wrap angle into [0, 2π) so cosf() operates on a sane range
        // and floating point precision doesn't degrade over large angles.
        angle = fmodf(angle, 2.0f * MATH_PI);
        if (angle < 0.0f) {
            angle += 2.0f * MATH_PI;
        }

        float wave = 0.5f + 0.5f * cosf(angle);

        // Remap the 0–1 wave into [KOTH_FADE_MIN_TRANSPARENCY, 1.0]
        fadeScale = KOTH_FADE_MIN_TRANSPARENCY + (1.0f - KOTH_FADE_MIN_TRANSPARENCY) * wave;
    }
    
    return fadeScale;
}
#else
static float kothGetBlinkScale(void) { return 1.0f; }
#endif

static int kothGetCurrentHillTimeLeftMs(void)
{
    int duration = kothGetHillDurationMs();
    if (duration <= 0)
        return 0;

    if (hillCount <= 0)
        return duration;

    kothEnsureCycleStart();
    if (hillCycleStartTime == 0)
        return duration;

    int elapsed = gameGetTime() - hillCycleStartTime;
    if (elapsed < 0)
        elapsed = 0;

    int cycElapsed = elapsed % duration;
    int timeLeft = duration - cycElapsed;
    if (timeLeft < 0)
        timeLeft = 0;
    if (timeLeft > duration)
        timeLeft = duration;

    return timeLeft;
}

static void kothInvalidateTimerDisplayCache(void)
{
    kothHudCache.timerSeconds = -1;
    kothHudCache.timerTextWidth = 0;
    kothHudCache.timerBuf[0] = 0;
}

static void kothInvalidateScoreboardCache(void)
{
    kothHudCache.scoreboardDirty = 1;
    kothHudCache.lastScoreboardRefreshSecond = -1;
    kothHudCache.numRows = 0;
    kothHudCache.maxScore = 1;
}

static void kothUpdateTimerDisplayCache(void)
{
    int timeLeftMs = kothGetCurrentHillTimeLeftMs();
    int timeLeftSeconds = 0;
    if (timeLeftMs > 0)
        timeLeftSeconds = (timeLeftMs + TIME_SECOND - 1) / TIME_SECOND;

    if (kothHudCache.timerSeconds == timeLeftSeconds)
        return;

    kothHudCache.timerSeconds = timeLeftSeconds;
    snprintf(kothHudCache.timerBuf, sizeof(kothHudCache.timerBuf), "%d", timeLeftSeconds);
    kothHudCache.timerTextWidth = gfxGetFontWidth(kothHudCache.timerBuf, -1, 1.0f);
    if (kothHudCache.timerTextWidth < 0)
        kothHudCache.timerTextWidth = 0;
}

static void kothRefreshScoreboardCache(GameSettings *s, GameOptions *o, int maxScore, int *scores)
{
    if (!s || !o || !scores)
        return;

    int nowSecond = gameGetTime() / TIME_SECOND;
    if (!kothHudCache.scoreboardDirty && kothHudCache.lastScoreboardRefreshSecond == nowSecond)
        return;

    KothScoreRow_t rows[GAME_MAX_PLAYERS];
    int numRows = 0;
    int maxRows = 0;

    if (o->GameFlags.MultiplayerGameFlags.Teams) {
        maxRows = TEAM_MAX;

        int teamScores[TEAM_MAX];
        char teamSeen[TEAM_MAX];
        memcpy(teamScores, kothTeamScores, sizeof(teamScores));
        memset(teamSeen, 0, sizeof(teamSeen));

        int i;
        for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
            Player *p = playerGetFromSlot(i);
            if (!p)
                continue;
            int playerIdx = p->mpIndex;
            int team = p->mpTeam;
            if (!kothValidPlayerIdx(playerIdx))
                continue;
            if (team < 0 || team >= TEAM_MAX)
                continue;
            teamSeen[team] = 1;

        }

        int t;
        for (t = 0; t < TEAM_MAX && numRows < maxRows; ++t) {
            if (!teamSeen[t] && !teamScores[t])
                continue;
            rows[numRows].team = t;
            rows[numRows].score = teamScores[t];
            ++numRows;
        }
    } else {
        maxRows = GAME_MAX_PLAYERS;

        char seen[GAME_MAX_PLAYERS];
        memset(seen, 0, sizeof(seen));
        int i;
        for (i = 0; i < GAME_MAX_PLAYERS && numRows < maxRows; ++i) {
            Player *p = playerGetFromSlot(i);
            if (!p)
                continue;
            int idx = p->mpIndex;
            if (idx < 0 || idx >= GAME_MAX_PLAYERS)
                continue;
            if (seen[idx])
                continue;
            if (!s->PlayerNames[idx][0])
                continue;
            seen[idx] = 1;
            rows[numRows].team = idx;
            rows[numRows].score = scores[idx];
            ++numRows;
        }
    }

    int i, j;
    for (i = 0; i < numRows - 1; ++i) {
        int maxIdx = i;
        for (j = i + 1; j < numRows; ++j) {
            if (rows[j].score > rows[maxIdx].score)
                maxIdx = j;
        }
        if (maxIdx != i) {
            KothScoreRow_t tmp = rows[i];
            rows[i] = rows[maxIdx];
            rows[maxIdx] = tmp;
        }
    }

    int topScore = numRows > 0 ? rows[0].score : 0;
    if (maxScore <= 0)
        maxScore = topScore;
    if (maxScore <= 0)
        maxScore = 1;

    if (numRows > 0)
        memcpy(kothHudCache.rows, rows, sizeof(KothScoreRow_t) * numRows);
    kothHudCache.numRows = numRows;
    kothHudCache.maxScore = maxScore;
    kothHudCache.scoreboardDirty = 0;
    kothHudCache.lastScoreboardRefreshSecond = nowSecond;
}

/*
 * NAME : kothGetHillDrawColor
 * DESCRIPTION : Choose the active or debug hill color.
 * NOTES :
 * ARGS : index
 * RETURN : RGB color.
 * AUTHOR : Troy "Metroynome" Pruitt
 */
static u32 kothGetHillDrawColor(int index)
{
#ifdef KOTH_DEBUG_HILLS
	int slot;
	for (slot = 0; slot < GAME_MAX_PLAYERS; ++slot) {
		Player* player = playerGetFromSlot(slot);
		if (player && !playerIsDead(player) && kothHillContains(index, player))
			return TEAM_COLORS[player->mpTeam & 7] & 0x00ffffff;
	}
	return 0x00ffffff;
#else
	return kothGetActiveHillColor() & 0x00ffffff;
#endif
}

/*
 * NAME : drawHillFloors
 * DESCRIPTION : Project hill floors during the native shadow stage.
 * NOTES : Keep alpha-stencil work ahead of normal effects.
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
static void drawHillFloors(void)
{
	int first = kothGetActiveHillIndex();
	int end = first + 1;
	int index;
	if (first < 0)
		return;
#ifdef KOTH_DEBUG_HILLS
	if (kothGetHillDurationMs() > 0) {
		first = 0;
		end = hillCount;
	}
#endif
	for (index = first; index < end; ++index) {
		kothHill_t* hill = &hills[index];
		VECTOR points[GFX_SHADOW_POLYGON_MAX_POINTS];
		int isCircle = hill->isCircle;
#ifdef KOTH_DEBUG_HILLS
		isCircle = kothDebugShape(isCircle);
#endif
		int count = isCircle ? 32 : 4;
		int i, component;
		for (i = 0; i < count; ++i) {
			float x, z;
			if (isCircle) {
				float angle = clampAngle(MATH_TAU * i / count);
				x = cosf(angle);
				z = sinf(angle);
			} else {
				x = i == 0 || i == 3 ? -1 : 1;
				z = i < 2 ? -1 : 1;
			}
			for (component = 0; component < 3; ++component)
				points[i][component] = hill->position[component] + hill->axisX[component] * hill->footprintRx * x +
					hill->axisY[component] * hill->footprintRy * z;
			points[i][3] = 1;
		}
		gfxDrawShadowPolygon(points, count, hill->axisUp, 6.0f,
			((u32)(kothAlphaFloorBase * kothGetBlinkScale()) << 24) | kothGetHillDrawColor(index));
	}
}

static void drawHill(Moby* moby)
{
	hillVars_t* vars = moby->pVar;
	if (!vars || vars->index < 0 || vars->index >= hillCount)
		return;
	int hillIndex;
	int firstHill = vars->index;
	int endHill = firstHill + 1;
#ifdef KOTH_DEBUG_HILLS
	if (kothGetHillDurationMs() > 0) {
		firstHill = 0;
		endHill = hillCount;
	}
#endif
	for (hillIndex = firstHill; hillIndex < endHill; ++hillIndex) {
		kothHill_t* hill = &hills[hillIndex];
		int isCircle = hill->isCircle;
#ifdef KOTH_DEBUG_HILLS
		isCircle = kothDebugShape(isCircle);
#endif
		vec3 positions[2][130];
		u32 colors[2][130];
		UV_t uvs[2][130];
		VECTOR halfX, halfZ;
		int segments = isCircle ? clampi((int)(2 * MATH_PI * maxf(hill->footprintRx, hill->footprintRy) / 2), 4, 64) :
			clampi((int)(hill->footprintRx + hill->footprintRy), 4, 64);
		int edgeSegments[4];
		float perimeter = 2 * (hill->footprintRx + hill->footprintRy);
		edgeSegments[0] = edgeSegments[2] = (int)(hill->footprintRx / perimeter * segments);
		edgeSegments[1] = edgeSegments[3] = (int)(hill->footprintRy / perimeter * segments);
		edgeSegments[0] += segments - edgeSegments[0] - edgeSegments[1] - edgeSegments[2] - edgeSegments[3];
		int i, layer, component;
		float fade = kothGetBlinkScale();
		u32 rgb = kothGetHillDrawColor(hillIndex);
		vector_scale(halfX, hill->axisX, hill->footprintRx);
		vector_scale(halfZ, hill->axisY, hill->footprintRy);
		for (i = 0; i <= segments; ++i) {
			VECTOR point;
			if (isCircle) {
				// Native fast trig expects angles in [-pi, pi].
				float angle = clampAngle(i == segments ? 0 : (MATH_TAU * i / segments));
				float c = cosf(angle), s = sinf(angle);
				for (component = 0; component < 3; ++component)
					point[component] = hill->position[component] + halfX[component] * c + halfZ[component] * s;
			} else {
				int edge = 0, local = i;
				while (edge < 3 && (local > edgeSegments[edge] || !edgeSegments[edge])) {
					local -= edgeSegments[edge];
					++edge;
				}
				float t = edgeSegments[edge] ? (float)local / edgeSegments[edge] : 1;
				float x = edge == 0 ? -1 + 2 * t : edge == 1 ? 1 : edge == 2 ? 1 - 2 * t : -1;
				float z = edge == 0 ? -1 : edge == 1 ? -1 + 2 * t : edge == 2 ? 1 : 1 - 2 * t;
				for (component = 0; component < 3; ++component)
					point[component] = hill->position[component] + halfX[component] * x + halfZ[component] * z;
			}
			for (layer = 0; layer < 2; ++layer) {
				int index = i * 2;
				float bottom = layer ? 3 : -1;
				float top = 1;
				for (component = 0; component < 3; ++component) {
					positions[layer][index][component] = point[component] + hill->axisUp[component] * bottom;
					positions[layer][index + 1][component] = point[component] + hill->axisUp[component] * top;
				}
				colors[layer][index] = ((int)((layer ? 0 : kothAlphaFarBase) * fade) << 24) | rgb;
				colors[layer][index + 1] = ((int)(kothAlphaNearBase * fade) << 24) | rgb;
				float v = 0.25f + (i * 0.5f - floorf(i * 0.5f)) * 0.5f;
				uvs[layer][index] = (UV_t){hillScroll, v};
				uvs[layer][index + 1] = (UV_t){hillScroll + (layer ? 0.3f : -0.3f), v};
			}
		}
		gfxDrawStripInit();
		gfxAddRegister(8, 0);
		gfxAddRegister(0x14, 0xff9000000260);
		gfxAddRegister(6, gfxGetEffectTex(kothRingWallFx));
		gfxAddRegister(0x47, 0x513f1);
		gfxAddRegister(0x42, 0x8000000044);
		gfxDrawStrip((segments + 1) * 2, positions[0], colors[0], uvs[0], 1);
		gfxDrawStrip((segments + 1) * 2, positions[1], colors[1], uvs[1], 1);

	}
}

static void hillUpdate(Moby* moby)
{
	gfxRegisterDrawFunction(&drawHill, moby);
}

static void kothEnsureCycleStart(void)
{
    if (hillCycleStartTime == 0 && hillCount > 0) {
        GameData *gd = gameGetData();
        if (gd && gd->timeStart > 0)
            hillCycleStartTime = gd->timeStart;
        else
            hillCycleStartTime = gameGetTime();
    }
}

static int kothGetActiveHillIndex(void)
{
    if (hillCount <= 0)
        return -1;

    kothEnsureCycleStart();

    int duration = kothGetHillDurationMs();
    if (duration <= 0)
        return 0;

    int elapsed = gameGetTime() - hillCycleStartTime;
    if (elapsed < 0)
        elapsed = 0;

    int window = elapsed / duration;
	int idx = window % hillCount;
	if (!gameAmIHost() && syncedHillIndex >= 0 && syncedHillIndex < hillCount) {
		int position = syncedHillIndex;
		int steps = window - syncedHillWindow;
		if (steps < 0)
			steps = 0;
#ifdef KOTH_RANDOM_ORDER
		for (position = 0; position < hillOrderCount; ++position)
			if (hillOrder[position] == syncedHillIndex)
				break;
		if (position >= hillOrderCount)
			return syncedHillIndex;
		return hillOrder[(position + steps) % hillOrderCount];
#else
		return (position + steps) % hillCount;
#endif
	}
#ifdef KOTH_RANDOM_ORDER
    if (hillOrderCount <= 0 || idx >= hillOrderCount)
        return idx;
    return hillOrder[idx];
#else
    return idx;
#endif
}

static void drawHills(void)
{
	int index = kothGetActiveHillIndex();
	if (index < 0 || index >= hillCount)
		return;
#if KOTH_ENABLE_HILL_SYNC
	if (index != lastActiveHillIdx && gameAmIHost()) {
		kothBroadcastHillIndex(index);
		lastActiveHillIdx = index;
	}
#endif
	if (!hillMoby) {
		hillMoby = mobySpawn(hillClass ? hillClass : MOBY_ID_TEST, sizeof(hillVars_t));
		if (!hillMoby && hillClass)
			hillMoby = mobySpawn(MOBY_ID_TEST, sizeof(hillVars_t));
		lastHillMap = GAME_MAP_ID;
		if (!hillMoby)
			return;
		hillMoby->modeBits = 5;
		hillMoby->group = 0xff;
		hillMoby->updateDist = -1;
		hillMoby->drawDist = 0x7fff;
		hillMoby->alpha = 0;
		hillMoby->drawn = 1;
		hillMoby->pUpdate = &hillUpdate;
		gfxRegisterShadowDrawFunction(&drawHillFloors);
	}
	((hillVars_t*)hillMoby->pVar)->index = index;
	vector_copy(hillMoby->position, hills[index].position);
	hillScroll += kothScrollStep;
	if (hillScroll >= 1)
		hillScroll -= floorf(hillScroll);
}

void scoreboard(int maxScore, int* scores)
{
    GameSettings *s = gameGetSettings();
    GameOptions *o = gameGetOptions();
    if (!s || !o || !scores)
        return;

    kothUpdateTimerDisplayCache();
    kothRefreshScoreboardCache(s, o, maxScore, scores);

    const int opacity = 0x60;
    const u32 bgColor = 0x18608f;
    const u32 textColor = 0x69cbf2;

    // Layout constants (top-right, matched to uya-cheats test HUD).
    const float anchorX = 0.8105f;
    const float anchorY = 0.03f;
    const float width = 0.1621f;
    const float height = 0.05055f;
    const float padding = 0.0025f;
    const float scoreBarW = (width * 0.5f) - (padding * 3.0f);
    const float scoreBarH = (height * 0.3333f) * 2.0f;
    const float scoreBarX = anchorX + (width * 0.5f) + padding;
    const float textX = anchorX + (width * 0.5f);
    const int reservedRows = kothGetHillDurationMs() > 0;

    // Draw rows.
    // Flush state once before HUD drawing to reduce GS/GIF bleed risk.
    gfxDoGifPaging();
    char buf[32];

    if (reservedRows) {
        float rowYnorm = anchorY;
        float textYnorm = rowYnorm + (height * 0.5f) - 0.005f;
        float slotX = anchorX * SCREEN_WIDTH;
        float slotY = rowYnorm * SCREEN_HEIGHT;
        float slotW = width * SCREEN_WIDTH;
        float slotH = height * SCREEN_HEIGHT;
        // SPRITE_STOPWATCH not yet supported on PAL, and gfxGetFrameTex() returns bad entry for this idx
        int showIcon = 1;
#if UYA_PAL
        showIcon = 0;
#endif
        float iconScale = slotH * 0.6f;
        float iconGap = 4.0f;
        int textWidth = kothHudCache.timerTextWidth;
        float groupWidth = (showIcon ? (iconScale + iconGap) : 0.0f) + textWidth;
        float groupX = slotX + (slotW - groupWidth) * 0.5f;
        float iconX = groupX;
        float iconY = slotY + (slotH - iconScale) * 0.5f;
        float timerTextX = showIcon ? (iconX + iconScale + iconGap) : groupX;

        gfxScreenSpaceBox(anchorX, rowYnorm, width, height, (opacity << 24) | bgColor);
        if (showIcon)
            gfxDrawHUDIcon(KOTH_TIMER_ICON_SPRITE, iconX, iconY, iconScale, (opacity << 24) | textColor);
        gfxScreenSpaceText(timerTextX, textYnorm * SCREEN_HEIGHT, 1.0f, 1.0f, (opacity << 24) | textColor, kothHudCache.timerBuf, -1, TEXT_ALIGN_MIDDLELEFT, FONT_BOLD);
    }

    if (kothHudCache.numRows <= 0)
        return;

    int i;
    for (i = 0; i < kothHudCache.numRows; ++i) {
        int currentScore = kothHudCache.rows[i].score;
        int currentTeam = kothHudCache.rows[i].team;

        float rowYnorm = anchorY + (i + reservedRows) * (height + padding);
        float scoreBarYnorm = rowYnorm + (height - scoreBarH) * 0.5f;
        float textYnorm = rowYnorm + (height * 0.5f) - 0.005f;
        float fill = clampf((float)currentScore / (float)kothHudCache.maxScore, 0.0f, 1.0f);
        //float fill = 0.5f; 
        //KOTH_LOG("[KOTH][DBG] scoreboard row=%d/%d team=%d score=%d maxScore=%d fillNum=%d fillRaw=%d\n",
        //         i, kothHudCache.numRows, currentTeam, currentScore, kothHudCache.maxScore, (int)(fill * 1000), currentScore ? (int)((currentScore * 1000) / kothHudCache.maxScore) : 0);

        float textScale = currentScore > 9999 ? 0.5f : (currentScore > 999 ? 0.75f : 1.0f);
        //float textScale = 1.0f; 


        //// Log inputs for each draw to trace bad state (ints for PCSX2 log visibility).
        //KOTH_LOG("[KOTH][DBG] scoreboard row=%d pos=%d,%d size=%d,%d fill=%d scoreBarY=%d textY=%d textScale=%d\\n",
        //         i,
        //         (int)(anchorX * 1000), (int)(rowYnorm * 1000),
        //         (int)(width * 1000), (int)(height * 1000),
        //         (int)(fill * 1000),
        //         (int)(scoreBarYnorm * 1000),
        //         (int)(textYnorm * 1000),
        //         (int)(textScale * 1000));

        // Normalized screen-space boxes to align with font pipeline.
        gfxScreenSpaceBox(anchorX, rowYnorm, width, height, (opacity << 24) | bgColor);
        u32 teamColor = (currentTeam >= 0 && currentTeam < TEAM_MAX) ? TEAM_COLORS[currentTeam] : 0x00FFFFFF;
        // Solid color for bg (no lerp) to avoid NaN/inf.
        // Slightly lighter background for the bar track.
        int trackOpacity = opacity >> 1;
        gfxScreenSpaceBox(scoreBarX, scoreBarYnorm, scoreBarW, scoreBarH, (trackOpacity << 24) | (teamColor & 0x00FFFFFF));
        gfxScreenSpaceBox(scoreBarX, scoreBarYnorm, scoreBarW * fill, scoreBarH, (opacity << 24) | teamColor);

        snprintf(buf, sizeof(buf), "%d", currentScore);
        gfxScreenSpaceText(textX * SCREEN_WIDTH, textYnorm * SCREEN_HEIGHT, textScale, textScale, (opacity << 24) | textColor, buf, -1, TEXT_ALIGN_MIDDLERIGHT, FONT_BOLD);

    }

}

/*
 * NAME : kothPublishTeamScores
 * DESCRIPTION : Share hill totals with host reporting and late-join team selection.
 * NOTES :
 * ARGS :
 * RETURN :
 * AUTHOR : Troy "Metroynome" Pruitt
 */
static void kothPublishTeamScores(void)
{
	PatchInterop_t* interop = PATCH_INTEROP;
	GameSettings* settings = gameGetSettings();
	if (!gameAmIHost() || !settings || !interop || !interop->patchStateContainer)
		return;
	int* scores = interop->patchStateContainer->gameStateUpdate.TeamScores;
	if (kothUseTeams())
		memcpy(scores, kothTeamScores, sizeof(kothTeamScores));
	else {
		memset(scores, 0, sizeof(int) * GAME_MAX_PLAYERS);
		int i;
		for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
			int team = settings->PlayerTeams[i];
			if (settings->PlayerClients[i] >= 0 && team >= 0 && team < TEAM_MAX)
				scores[team] += kothScores[i];
		}
	}
}

static void drawHud(void)
{
    scoreboard(kothGetScoreLimit(), kothScores);
    radarUpdate();
}

int kothOnReceiveScore(void *connection, void *data)
{
    kothScoreUpdate_t *msg = (kothScoreUpdate_t*)data;
    int idx = msg->PlayerIdx;
    if (idx < 0 || idx >= GAME_MAX_PLAYERS)
        return sizeof(kothScoreUpdate_t);

	kothUpdateRoster();
	if (scoreClients[idx] < 0 || msg->ClientId != scoreClients[idx] || msg->AccountId != scoreAccounts[idx] ||
	    msg->Team != scoreTeams[idx])
		return sizeof(*msg);
	kothSetScore(idx, msg->Score);
    kothPublishTeamScores();
    kothInvalidateScoreboardCache();
    return sizeof(kothScoreUpdate_t);
}

#if KOTH_ENABLE_HILL_SYNC
static int kothOnReceiveHillSync(void *connection, void *data)
{
    kothHillSync_t *msg = (kothHillSync_t*)data;
    int idx = msg->HillIdx;
    if (gameAmIHost() || idx < 0 || idx >= hillCount)
        return sizeof(kothHillSync_t);

    // Size index comes from padding[0]; default to 0 if out of range.
    int incomingSizeIdx = msg->HillSizeIdx;
    if (incomingSizeIdx < 0 || incomingSizeIdx >= KOTH_SIZE_OPTIONS)
        incomingSizeIdx = 0;
    if (incomingSizeIdx != hillSizeIdx) {
        hillSizeIdx = incomingSizeIdx;
        hillScale = KOTH_HILL_SCALE_TABLE[hillSizeIdx];
        kothOnHillSizeUpdated();
#if KOTH_DEBUG
        KOTH_LOG("[KOTH][DBG] hill size updated from sync idx=%d scale=%d\n", hillSizeIdx, (int)hillScale);
#endif
    }

    // Always snap to host's hill index/time; host is authoritative to recover from drift (ahead or behind).
    // Use elapsed time so we don't depend on host absolute clock.
    int elapsed = msg->ElapsedMs;
    if (elapsed < 0)
        elapsed = 0;
    hillCycleStartTime = gameGetTime() - elapsed;
	/* A newcomer may have a younger local clock than the game's elapsed
	 * time. Negative origins are valid; only zero means uninitialized. */
	if (hillCycleStartTime == 0)
		hillCycleStartTime = -1;
	syncedHillIndex = idx;
	int duration = kothGetHillDurationMs();
	syncedHillWindow = duration > 0 ? elapsed / duration : 0;
	int team;
	for (team = 0; team < TEAM_MAX; ++team)
		if (msg->TeamScores[team] >= 0)
			kothTeamScores[team] = msg->TeamScores[team];
	kothInvalidateScoreboardCache();
    lastActiveHillIdx = idx;
    kothInvalidateTimerDisplayCache();
    KOTH_LOG("[KOTH][DBG] hill sync received idx=%d localIdx=%d seed=%d timeStart=%d elapsed=%d", idx, kothGetActiveHillIndex(), (kothConfig ? kothConfig->grSeed : -1), gameGetData() ? gameGetData()->timeStart : -1, elapsed);
    return sizeof(kothHillSync_t);
}
#endif

void kothReset(void)
{
	gfxRegisterShadowDrawFunction(NULL);
#ifdef KOTH_DEBUG_HILLS
	kothDebugReset();
#endif
	if (hillMoby) {
		if (isInGame() && GAME_MAP_ID == lastHillMap)
			mobyDestroy(hillMoby);
		hillMoby = NULL;
	}
	hillScroll = 0;
	hillClass = 0;
	syncedHillIndex = -1;
	syncedHillWindow = 0;
	scoreRosterReady = 0;
	memset(kothTeamScores, 0, sizeof(kothTeamScores));

    initialized = 0;
    handlerInstalled = 0;
    gameEndHookInstalled = 0;
    hillCount = 0;
    nextScoreTickTime = 0;
    gameOverTriggered = 0;
    gameEndHandled = 0;
    hillCycleStartTime = 0;
    lastTimeStart = -1;
#if KOTH_ENABLE_HILL_SYNC
    lastActiveHillIdx = -1;
#endif
    lastSeed = 0;
#if KOTH_DEBUG
	kothInitLogged = 0;
#endif
    hillSizeIdx = 0;
    hillScale = KOTH_HILL_SCALE_TABLE[hillSizeIdx];
#ifdef KOTH_RANDOM_ORDER
    hillOrderCount = 0;
#endif
    memset(hills, 0, sizeof(hills));
    memset(kothScores, 0, sizeof(kothScores));
    memset(&kothHudCache, 0, sizeof(kothHudCache));
    kothHudCache.scoreboardDirty = 1;
    kothHudCache.lastScoreboardRefreshSecond = -1;
    kothHudCache.timerSeconds = -1;
    kothHudCache.maxScore = 1;

    // Hide the radar marker between matches, but keep the widget alive so we
    // don't recreate/re-add it every frame or every round.
    hudSetFlags(KOTH_HUD_FRAME_ID, 1, false);
    hudSetFlags(KOTH_HUD_CONTAINER_ID, 1, false);
}

static int radarSetVisible(int visible)
{
    int hasFrame = hudSetFlags(KOTH_HUD_FRAME_ID, 1, visible);
    int hasContainer = hudSetFlags(KOTH_HUD_CONTAINER_ID, 1, visible);
    return hasFrame || hasContainer;
}

void radarInit(void)
{
    // Reuse the HUD widget once it exists. Recreating and re-adding it every
    // tick can corrupt the HUD tree and manifests like a soft freeze.
    if (radarInitialized) {
        if (radarSetVisible(1))
            return;

        // HUD state was torn down underneath us (map load/reset), so rebuild it.
        radarInitialized = 0;
    }

    // Create container first
    hudCreateContainer(KOTH_HUD_CONTAINER_ID);
    // Make container visible
    hudSetFlags(KOTH_HUD_CONTAINER_ID, 1, true);
    // Add container to radar root (0x50000) so it renders
    hudAddToContainer(HUD_RADAR_ROOT, KOTH_HUD_CONTAINER_ID);
    // create rectangle widget
    if (hudCreateRectangle(0.05, 0.05, 0.05, 0.05, KOTH_HUD_FRAME_ID, 0x80ffffff, KOTH_HUD_SPRITE)) {
        // add rectrangle frame to main container
        hudAddToContainer(KOTH_HUD_CONTAINER_ID, KOTH_HUD_FRAME_ID);
    }

    hudSetFlags(KOTH_HUD_FRAME_ID, 1, true);
    radarInitialized = 1;
}

void radarUpdate(void)
{
    float x, y;
    int id = KOTH_HUD_FRAME_ID;
    int a = kothGetActiveHillIndex();
    if (a < 0 || a >= hillCount) {
        radarSetVisible(0);
        return;
    }

    if (!kothVectorIsSane(hills[a].position)) {
        radarSetVisible(0);
        return;
    }

    radarSetVisible(1);
    gfxWStoMapSpace(hills[a].position, &x, &y);
    if (!kothFloatIsSane(x) || !kothFloatIsSane(y)) {
        radarSetVisible(0);
        return;
    }
    x = clampf(x, 0.0f, 1.0f);
    y = clampf(y, 0.0f, 1.0f);
    hudSetPosition(x, y, id);
    // Alpha overlay tinted by current hill occupant team (if any) and blinked with hill warning.
    float fadeScale = kothGetBlinkScale();
    int alpha = (int)(0x80 * fadeScale);
    if (alpha > 0xFF) alpha = 0xFF;
    hudSetColor(id, (alpha << 24) | (kothGetActiveHillColor() & 0x00FFFFFF));
}

static float kothDecodeRespawnValue(char idx)
{
    static const float OPTIONS[] = {40.0f, 60.0f, 80.0f, 120.0f, 500.0f, 10.0f, 20.0f, 30.0f};
    int count = (int)(sizeof(OPTIONS) / sizeof(OPTIONS[0]));
    if (idx < 0 || idx >= count)
        return OPTIONS[0];
    return OPTIONS[(int)idx];
}

static float kothGetOutsideRespawnDistance(void)
{
    // Default to index 0 (40.0f) if config is missing.
    return kothDecodeRespawnValue(kothConfig ? kothConfig->grKothRespawnOutside : 0);
}

static float kothGetInsideRespawnDistance(void)
{
    // Default to index 0 (40.0f) if config is missing.
    return kothDecodeRespawnValue(kothConfig ? kothConfig->grKothRespawnInside : 0);
}

static int kothRespawnDistanceIsCustom(void)
{
    // Skip touching the spawn distance when both options are left at default 40.
    return !(kothGetOutsideRespawnDistance() == 40.0f && kothGetInsideRespawnDistance() == 40.0f);
}

static void setSpawnDistance(float distance)
{
    u32 addr = GetAddress(&vaResurrectSpawnDistance);
    if (!addr)
        return;

    if (distance < 0)
        distance = 0;

    union {
        float f;
        u32 u;
    } bits = { distance };

    // The target is a LUI immediate loading the high 16 bits of the float constant.
    u16 s = (u16)(bits.u >> 16);
    POKE_U16(addr, s);

#if KOTH_DEBUG
    u16 confirm = *(u16*)addr;
    if (confirm != s) {
        KOTH_LOG("[KOTH][DBG] spawn distance poke mismatch want=%u got=%u addr=0x%08X\n", s, confirm, addr);
    }
#endif
}

static int kothTeamHasPlayerInHill(int team)
{
    if (team < 0)
        return 0;

    int i;
    for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
        Player *p = playerGetFromSlot(i);
        if (!p || playerIsDead(p) || p->vehicle)
            continue;
        if (p->mpTeam != team)
            continue;
        if (playerInsideHill(p))
            return 1;
    }

    return 0;
}

static float kothSelectRespawnDistance(Player *player)
{
    float outsideDist = kothGetOutsideRespawnDistance();

    if (!player)
        return outsideDist;

    if (!kothUseTeams())
        return outsideDist;

    if (kothTeamHasPlayerInHill(player->mpTeam))
        return kothGetInsideRespawnDistance();

    return outsideDist;
}

static void kothUpdateRespawnDistance(Player *player)
{
    static char lastPrintWaiting[GAME_MAX_PLAYERS];
    static int lastPrintDistance[GAME_MAX_PLAYERS];

    if (!player)
        return;

    float distance = kothSelectRespawnDistance(player);
    if (distance < 0)
        distance = 0;
    int idx = player->mpIndex;
    int waiting = player->timers.resurrectWait != 0;
    int distInt = (int)distance;

    if (idx >= 0 && idx < GAME_MAX_PLAYERS) {
        if (waiting) {
            if (!lastPrintWaiting[idx] || lastPrintDistance[idx] != distInt) {
                printf("KOTH respawn distance %d\n", distInt);
                lastPrintDistance[idx] = distInt;
            }
        } else {
            lastPrintWaiting[idx] = 0;
        }
        lastPrintWaiting[idx] = waiting;
    }

    setSpawnDistance(distance);
}

static void kothUpdateRespawnDistanceForLocals(void)
{
    if (!kothRespawnDistanceIsCustom())
        return;

    int i;
    for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
        Player *p = playerGetFromSlot(i);
        if (!p || !p->isLocal)
            continue;
        if (!p->timers.resurrectWait)
            continue;
        kothUpdateRespawnDistance(p);
    }
}

static u32 kothGetActiveHillColor(void)
{
    // Default white; tint/blend to the colors of anyone occupying the hill.
    const u32 defaultColor = 0x00FFFFFF;
    static u32 cachedColor = defaultColor;
    static int lastPollTime = 0;

    int now = gameGetTime();
    // Update at most twice per second to reduce per-frame scanning cost.
    // Use shift instead of divide for ~half-second cadence.
    if (now - lastPollTime < (TIME_SECOND >> 1))
        return cachedColor;
    lastPollTime = now;

    int activeIdx = kothGetActiveHillIndex();
    if (activeIdx < 0)
        return (cachedColor = defaultColor);

    KothOccupancyResult_t occ;
    kothScanHillOccupants(&occ, 1);

    // If the hill is contested and contested mode is enabled, force white to reflect neutral state.
    if (kothContestedStopsScore && occ.contested)
        return (cachedColor = defaultColor);

    if (kothUseTeams() && occ.occupantTeam >= 0 && !occ.contested) {
        return (cachedColor = TEAM_COLORS[occ.occupantTeam % TEAM_MAX]);
    }

    if (occ.occupantCount <= 0)
        return (cachedColor = defaultColor);

    u32 blended = ((occ.accumR / occ.occupantCount) << 16) | ((occ.accumG / occ.occupantCount) << 8) | (occ.accumB / occ.occupantCount);
    return (cachedColor = blended);
}

void kothInit(void)
{
    if (!handlerInstalled) {
        netInstallCustomMsgHandler(CUSTOM_MSG_ID_KOTH_SCORE_UPDATE, &kothOnReceiveScore);
#if KOTH_ENABLE_HILL_SYNC
        netInstallCustomMsgHandler(CUSTOM_MSG_ID_KOTH_HILL_SYNC, &kothOnReceiveHillSync);
#endif
        handlerInstalled = 1;
    }

    // Disable base-game frag limit so KOTH doesn't end on kills.
    GameOptions *go = gameGetOptions();
    if (go) {
        go->GameFlags.MultiplayerGameFlags.FragLimit = 0;
    }

    if (!gameEndHookInstalled) {
		u32 hook = GetAddress(&vaGameTimerEndHook);
        if (hook) {
            HOOK_JAL(hook, &runGameEnd);
            gameEndHookInstalled = 1;
        }
    }

    scanHillsOnce();

    radarInit();

#if KOTH_DEBUG
    // Log once per init call (not every frame) when we actually set up hills/handlers.
    if (!kothInitLogged) {
        KOTH_LOG("[KOTH][DBG] init complete handler=%d gameEndHook=%d hills=%d seed=%d scoreLimit=%d hillMs=%d\n",
                 handlerInstalled, gameEndHookInstalled, hillCount, (kothConfig ? kothConfig->grSeed : -1),
                 kothGetScoreLimit(), kothGetHillDurationMs());
        kothInitLogged = 1;
    }
#endif
}

void kothTick(void)
{
    if (!isInGame())
        return;

    // Detect a new match via timeStart and fully reset state (scores, hills, seed).
    {
        GameData *gd = gameGetData();
        int timeStart = gd ? gd->timeStart : -1;
        int seedNowRaw = kothConfig ? kothConfig->grSeed : 0;
        int seedNow = seedNowRaw & 0x0FFFFFFF;
        if ((timeStart > 0 && timeStart != lastTimeStart) || seedNow != lastSeed) {
            kothReset();
            // Reapply latest config so size/seed persist across match resets.
            kothSetConfig(kothConfig);
            lastTimeStart = timeStart;
            lastSeed = seedNow;
        }
    }

    kothUpdateRoster();
    kothInit();
    if (kothRespawnDistanceIsCustom())
        kothUpdateRespawnDistanceForLocals();

#ifdef KOTH_DEBUG_HILLS
	kothDebugUpdate();
#endif
    drawHills();
    drawHud();

    int gameTime = gameGetTime();
    if (nextScoreTickTime == 0)
        nextScoreTickTime = gameTime + KOTH_SCORE_TICK_MS;

    if (gameTime >= nextScoreTickTime) {
        updateScores();
		kothPublishTeamScores();
		/* A late joiner missed earlier changes. Resend each score from its
		 * existing owner, including when nobody is currently scoring. */
		int hostOwned = kothPointStacking && kothUseTeams();
		int i;
		for (i = 0; i < GAME_MAX_PLAYERS; ++i) {
			Player *player = playerGetFromSlot(i);
			if (player && (hostOwned ? gameAmIHost() : player->isLocal))
				broadcastScore(player->mpIndex);
		}
#if KOTH_ENABLE_HILL_SYNC
		if (gameAmIHost())
			kothBroadcastHillIndex(kothGetActiveHillIndex());
#endif
        kothInvalidateScoreboardCache();
#if KOTH_DEBUG
        // KOTHDBUG: trace timer every tick (host only) to see countdown activity
        if (gameAmIHost()) {
            GameData *gdDbg = gameGetData();
            int hasGd = gdDbg != NULL;
            int startSet = gdDbg && (gdDbg->timeStart > 0);
            int endSet = gdDbg && (gdDbg->timeEnd > 0);
            // Treat timeEnd as a duration in ms from timeStart (base game may store duration, not absolute end).
            int resolvedEnd = (startSet && endSet) ? (gdDbg->timeStart + gdDbg->timeEnd) : -1;
            int endAfterStart = resolvedEnd > (startSet ? gdDbg->timeStart : 0);
            int timerActive = hasGd && startSet && endAfterStart;
            int dbgTimeStart = gdDbg ? gdDbg->timeStart : -1;
            int dbgTimeEnd = gdDbg ? gdDbg->timeEnd : -1;
            int dbgTimeLeft = timerActive ? (resolvedEnd - gameTime) : -1;
            KOTH_LOG("[KOTH][DBG] tick timerActive=%d timeNow=%d hasGd=%d startSet=%d endSet=%d endAfterStart=%d timeStart=%d timeEnd=%d resolvedEnd=%d timeLeft=%d seed=%d hillIdx=%d\n",
                     timerActive, gameTime, hasGd, startSet, endSet, endAfterStart, dbgTimeStart, dbgTimeEnd, resolvedEnd, dbgTimeLeft,
                     (kothConfig ? kothConfig->grSeed : -1), kothGetActiveHillIndex());
        }
#endif
        nextScoreTickTime = gameTime + KOTH_SCORE_TICK_MS;
    }

    kothCheckVictory();
}

#if KOTH_ENABLE_HILL_SYNC
static void kothBroadcastHillIndex(int hillIdx)
{
    void *connection = netGetDmeServerConnection();
    if (!connection || hillIdx < 0 || hillIdx >= hillCount)
        return;

    kothHillSync_t msg;
    msg.HillIdx = (char)hillIdx;
	msg.HillSizeIdx = hillSizeIdx;
	msg.Reserved = 0;
	memcpy(msg.TeamScores, kothTeamScores, sizeof(msg.TeamScores));
    // Send elapsed time on current hill so clients can reconstruct cycle start on their own clock.
    msg.ElapsedMs = gameGetTime() - hillCycleStartTime;
    netBroadcastCustomAppMessage(connection, CUSTOM_MSG_ID_KOTH_HILL_SYNC, sizeof(msg), &msg);
}
#endif
