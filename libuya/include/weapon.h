/***************************************************
 * FILENAME :		weapon.h
 * DESCRIPTION :
 * 		Contains weapon specific offsets and structures for UYA.
 * NOTES :
 * 		Each offset is determined per app id.
 * 		This is to ensure compatibility between versions of Deadlocked/Gladiator.
 * AUTHOR :			Daniel "Dnawrkshp" Gerendasy
 */

#ifndef _LIBUYA_WEAPON_H_
#define _LIBUYA_WEAPON_H_

#include <tamtypes.h>
#include "common.h"
#include "math3d.h"

typedef enum GADGET_IDs {
    GADGET_ID_NONE = 0,
    GADGET_ID_N60 = 1,
    GADGET_ID_BLITZ = 2,
    GADGET_ID_FLUX = 3,
    GADGET_ID_ROCKET = 4,
    GADGET_ID_GBOMB = 5,
    GADGET_ID_MINE = 6,
    GADGET_ID_LAVA = 7,
    GADGET_ID_MORPH = 9,
    GADGET_ID_WRENCH = 10,
    GADGET_ID_SWINGSHOT = 11,
    GADGET_ID_HOLO = 12,
    GADGET_ID_GRAVITYBOOTS = 14,
    GADGET_ID_CHARGEBOOTS = 15,
    GADGET_ID_N60_V2 = 16,
    GADGET_ID_BLITZ_V2 = 17,
    GADGET_ID_FLUX_V2 = 18,
    GADGET_ID_ROCKET_V2 = 19,
    GADGET_ID_GBOMB_V2 = 20,
    GADGET_ID_MINE_V2 = 21,
    GADGET_ID_LAVA_V2 = 22,
    GADGET_ID_MORPH_V2 = 23,
    GADGET_ID_WRENCH_V2 = 24,
} eGADGET_IDs;

typedef enum GADGET_BITMASK {
    GADGET_BIT_N60          = (1 << GADGET_ID_N60),
    GADGET_BIT_BLITZ        = (1 << GADGET_ID_BLITZ),
    GADGET_BIT_FLUX         = (1 << GADGET_ID_FLUX),
    GADGET_BIT_ROCKET       = (1 << GADGET_ID_ROCKET),
    GADGET_BIT_GBOMB        = (1 << GADGET_ID_GBOMB),
    GADGET_BIT_MINE         = (1 << GADGET_ID_MINE),
    GADGET_BIT_LAVA         = (1 << GADGET_ID_LAVA),
    GADGET_BIT_MORPH        = (1 << GADGET_ID_MORPH),
    GADGET_BUT_WRENCH       = (1 << GADGET_ID_WRENCH),
    GADGET_BIT_SWINGSHOT    = (1 << GADGET_ID_SWINGSHOT),
    GADGET_BIT_HOLO         = (1 << GADGET_ID_HOLO),
    GADGET_BIT_GRAVITYBOOTS = (1 << GADGET_ID_GRAVITYBOOTS),
    GADGET_BIT_CHARGEBOOTS  = (1 << GADGET_ID_CHARGEBOOTS),
    GADGET_BIT_N60_V2       = (1 << GADGET_ID_N60_V2),
    GADGET_BIT_BLITZ_V2     = (1 << GADGET_ID_BLITZ_V2),
    GADGET_BIT_FLUX_V2      = (1 << GADGET_ID_FLUX_V2),
    GADGET_BIT_ROCKET_V2    = (1 << GADGET_ID_ROCKET_V2),
    GADGET_BIT_GBOMB_V2     = (1 << GADGET_ID_GBOMB_V2),
    GADGET_BIT_MINE_V2      = (1 << GADGET_ID_MINE_V2),
    GADGET_BIT_LAVA_V2      = (1 << GADGET_ID_LAVA_V2),
    GADGET_BIT_MORPH_V2     = (1 << GADGET_ID_MORPH_V2),
    GADGET_BIT_WRENCH_V2    = (1 << GADGET_ID_WRENCH_V2),
} eGADGET_BITMASK;

typedef struct TweakersGravityBomb {
/* 0x00 */ float maxThrowDist;
/* 0x04 */ float minThrowDist;
/* 0x08 */ float gravity;
/* 0x0c */ float maxThrowSpeed;
/* 0x10 */ float mp_maxThrowSpeed;
} TweakersGravityBomb_t;

// Recent-weapon quick-select list in Hero, not the two-page radial menu.
// The HUD draws its first three entries; the equip routine maintains eight.
// Bakisi hud_QuickSelect_setIcons (0x00545d30) rebuilds a separate eight-entry
// radial table at 0x003c3c90 + canvas * 0xe0 (entry size 0x1c) on page changes.
// Radial slot:    0          1           2             3     4             5         6            7
// Weapon page:   N60        GBomb       Rocket        Lava  Blitz         Mine      Flux         Morph
// Utility page:  Swingshot  Holoshield  First person  empty Third person  follower  Lock strafe  empty
// Gadget entries require ownership; the follower command is conditional.
// These are 16 menu positions across two pages, not 16 adjacent Hero tokens.
// Slot[0] is the most recently selected weapon; equipping reorders the list.
// Decode entries with playerGetGadgetId(player, slot). Decoded base IDs:
// 0 = empty, 1 = N60, 2 = Blitz, 3 = Flux, 4 = Rocket, 5 = GBomb,
// 6 = Mine, 7 = Lava, 9 = Morph. The equip path also accepts 12 = Holo.
// Decode quick-select IDs as u8; the decoded upper byte is not part of the ID.
// Entries are address-bound obfuscation tokens; copying raw bytes between
// slots does not correctly reorder weapons.
typedef struct weaponQuickSelect {
	/* 0x00 */ u8 Slot[8];
} weaponQuickSelect_t;

typedef weaponQuickSelect_t WeaponQuickSelect;

// Gadget-ID-indexed obfuscation tokens, shared by ammo and upgrade progress.
// Named members alias Slot[GADGET_ID_*]; IDs 8 and 13 remain unidentified.
// Decode with the owning field's bank: ammo and upgradeKills use different banks.
// Non-weapon gadget IDs still occupy slots; this does not imply they earn XP.
typedef struct weapons { // 0x10
	union {
		/* 0x00 */ u8 Slot[16];
		struct {
			/* 0x00 */ u8 None;
			/* 0x01 */ u8 N60;
			/* 0x02 */ u8 Blitz;
			/* 0x03 */ u8 Flux;
			/* 0x04 */ u8 Rocket;
			/* 0x05 */ u8 GBomb;
			/* 0x06 */ u8 Mine;
			/* 0x07 */ u8 Lava;
			/* 0x08 */ u8 unk_08;
			/* 0x09 */ u8 Morph;
			/* 0x0a */ u8 Wrench;
			/* 0x0b */ u8 Swingshot;
			/* 0x0c */ u8 Holo;
			/* 0x0d */ u8 unk_0d;
			/* 0x0e */ u8 Gravityboots;
			/* 0x0f */ u8 Chargeboots;
		};
	};
} weapons_t;

typedef weapons_t Weapons;

// layout checked against the game (bakisi: flux_sendshot 0x00408b80 builds it, 0x00548894 reads ActiveTime at +4).
// this used to have a char ExtraData at +4, which pushed every field after it 4 bytes too far:
// "ActiveTime" was really TargetUID.
struct tNW_GadgetEventMessage { // 0x24
	/*   0 */ short int GadgetId;
	/*   2 */ char PlayerIndex; // low 4 bits = player index, 0x40 / 0x80 = flags
	/*   3 */ char GadgetEventType;
	/*   4 */ int ActiveTime;
	/*   8 */ unsigned int TargetUID; // guber UID of what was hit, 0xFFFFFFFF if none
	/*   c */ float FiringLoc[3];
	/*  18 */ float TargetDir[3]; // flux: hit point relative to the hit moby (absolute if TargetUID is none)
};

typedef struct gadgetEvent { // 0x50, PS2 ABI
	/* 0x00 */ s16 gadgetID;
	/* 0x02 */ s8 cGadgetType;
	/* 0x03 */ u8 gadgetEventType;
	/* 0x04 */ int iActiveTime;
	/* 0x08 */ u32 targetUID;
	/* 0x10 */ VECTOR targetOffsetQuat;
	/* 0x20 */ struct gadgetEvent *pNextGadgetEvent;
	/* 0x24 */ struct tNW_GadgetEventMessage gadgetEventMsg;
} gadgetEvent_t;

typedef gadgetEvent_t GadgetEvent;

struct Hero;

// UYA inventory: parallel token arrays, not Deadlocked's GadgetEntry array.
// Token decoding depends on both the field's address and its obfuscation bank.
typedef struct gadgetBox { // 0x370, PS2 ABI
	/* 0x000 */ u8 ownedGadgets; // Obfuscated 16-bit gadget-ID mask.
	/* 0x001 */ u8 upgradedGadgets; // Obfuscated 16-bit gadget-ID mask.
	/* 0x002 */ u8 actionFrame[16]; // Obfuscated 32-bit last-action time; separate bank.
	/* 0x012 */ weapons_t ammo; // Obfuscated 16-bit ammo, indexed by gadget ID.
	/* 0x022 */ weapons_t upgradeKills; // Separate bank; three qualifying kills upgrade a weapon.
	/* 0x032 */ u8 unk_032[8];
	/* 0x03a */ u8 eventSlotsAlignmentPadding[6]; // Inferred: aligns the VECTOR-bearing event pool to 0x10.
	/* 0x040 */ gadgetEvent_t gadgetEventSlots[10];
	/* 0x360 */ u8 cNumGadgetEvents;
	/* 0x361 */ u8 eventListAlignmentPadding[3]; // Inferred: aligns the following PS2 pointer to 4 bytes.
	/* 0x364 */ gadgetEvent_t *pNextGadgetEvent;
	/* 0x368 */ struct Hero *pHero;
	/* 0x36c */ s16 bButtonDown;
	/* 0x36e */ s16 sButtonUpFrames;
} gadgetBox_t;

typedef struct GadgetDef { // 0x80
    /* 0x00 */ short int pickupTag;
    /* 0x02 */ short int quickSelectTag;
    /* 0x04 */ short int mobyClass;
	/* 0x06 */ short int mobyClass2;
    /* 0x08 */ char isWeapon;
	/* 0x09 */ char type; // Unsure
	/* 0x0a */ char joint; // Unsure
	/* 0x0b */ char handGadgetType;
    /* 0x0c */ short int fullFireAnim;
	/* 0x0e */ short int armFireAnimDefault;
	/* 0x10 */ short int armFireAnimCrouch;
	/* 0x12 */ short int sprite;
	/* 0x14 */ short int ammotag;
	/* 0x16 */ short int upgAmmotag;
    /* 0x18 */ short int unk_18; 
    /* 0x1a */ short int unk_1a;
    /* 0x1c */ short int padButton;
	/* 0x1e */ short int ammoAmount;
    /* 0x20 */ short int unk_20; 
    /* 0x22 */ short int unk_22;
    /* 0x24 */ float metersPerSec;
	/* 0x28 */ float shotsPerSec;
    /* 0x2c */ short int unk_2c; 
    /* 0x2e */ short int unk_2e;
    /* 0x30 */ float damage;
	/* 0x34 */ float damage2;
    /* 0x38 */ char unk_38[0x38];
    /* 0x70 */ int gadgetTargetFunc;
    /* 0x74 */ char unk_74[0xc];
} GadgetDef;

/*
 * Returns pointer to the start of the weapon list.
 */
__LIBUYA_GETTER__ GadgetDef * weaponGadgetList(void);

// Returns true if given Weapon ID is available in game.
int weaponIsEnabled(int weaponId);

TweakersGravityBomb_t * weaponGravityBombTweakers(void);

#endif // _LIBUYA_WEAPON_H_
