// Optional account-scoped cosmetics. Retail skin IDs stay on the wire.
#ifdef UYA_NTSC
#include "skin_hook.h"
#include "include/skins.h"
#ifndef SKIN_HOST_TEST
#include "rpc.h"
#include <libuya/string.h>
#include <libuya/stdio.h>
#include <libuya/stdlib.h>
#include <libuya/game.h>
#include <libuya/net.h>
#include <libuya/player.h>
#include <libuya/gamesettings.h>
#include "config.h"
#include "messageid.h"
extern int useHost, dlIsActive;
#define EE_WORD(addr) (*(volatile u32 *)(addr))
#define EE_BYTES(addr) ((u8 *)(addr))
#define EE_CALL(addr, type) ((type)(addr))
#endif

static int haveSettings;
static const SkinMap *layout = &skinMaps[4];
#define SKIN_LEVEL_BASE (layout->level)
#define SKIN_WORLD_BASE (layout->world)
#define SKIN_CALL (layout->call)
#define SKIN_STAGED_CALL (layout->stagedCall)
#define SKIN_ORIGINAL SKIN_JAL(layout)
#define RAW_BYTES (layout->raw)
#define MAP_TABLE(addr) ((addr) + 4 * layout->tableWords)
#define HEADER_PTR (0x25b94c + layout->headerDelta)
#ifdef SKIN_HOST_TEST
#define MAP_CALL(field, reference, type) EE_CALL(reference, type)
#else
#define MAP_CALL(field, reference, type) EE_CALL(layout->field, type)
#endif
#define MODEL_BYTES  0x22e40u  // 142880 + 32 bytes DMA alignment
#define MIP_BYTES    0xa000u
#define FILE_BYTES   (MODEL_BYTES + MIP_BYTES + 0x1000)
#define SKIN_VERSION 0xb64cda66u
#define GS_START ((layout->gs + 1023u) & ~1023u)
#define GS_END (GS_START + 4096)
#define SKIDD_VERSION 0x3913b365u
#define SKIDD_BYTES 164800u
typedef struct {
  const char *name, *path;
  u32 size, version;
} SkinAsset;
static const SkinAsset assets[2] = {
  {"Gears", "mass:uya/skins/gears.skin", FILE_BYTES, SKIN_VERSION},
  {"RoboSkidd", "mass:uya/skins/roboskidd.skin", SKIDD_BYTES, SKIDD_VERSION}
};
// Only the two data records are relocated. Aliases reuse them for vanilla IDs.
static u32 models[2], available, firstAlias[2], registeredCount;
static void skinPath(char *path, int slot)
{
  memset(path, 0, 256);
  snprintf(path, 256, "%s", assets[slot].path);
  if (useHost) memcpy(path, "host", 4);
}
#define HEADER_BYTES (layout->headerSize)

// Small symbol for inspecting a load without requiring a debug patch build.
enum SkinState {
  SKIN_IDLE, SKIN_LAYOUT, SKIN_NO_RPC, SKIN_NO_FILE, SKIN_ARMED,
  SKIN_DECOMPRESSED, SKIN_BAD_LAYOUT, SKIN_IO_ERROR, SKIN_BAD_FILE, SKIN_INSTALLED
};
volatile struct {
  unsigned int state, rawBytes, model, end;
} skinLoad;

static u32 updateCRC(u32 crc, const u8 *data, int len)
{
  while (len--) {
    int i;
    crc ^= *data++;
    for (i = 0; i < 8; ++i)
      crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1)));
  }
  return crc;
}

static u32 checksum(const u8 *data, int len)
{
  return ~updateCRC(~0u, data, len);
}

// NULL probes the path in the lobby. Reopen and recheck before reading.
// rpcUSBopen copies all 256 bytes, including the unused part of the name.
static int skinFile(int slot, u8 *dest)
{
  char path[256];
  int bytes = assets[slot].size;
  int fd, size, n, ok = 0;
  skinPath(path, slot);
  if (!rpcUSBIdle() || rpcUSBopen(path, FIO_O_RDONLY) != 1 ||
      rpcUSBSync(0, NULL, &fd) != 1 || fd < 0) return 0;
  if (rpcUSBseek(fd, 0, SEEK_END) == 1 &&
      rpcUSBSync(0, NULL, &size) == 1 && size == bytes) {
    if (!dest) ok = 1;
    else if (rpcUSBseek(fd, 0, SEEK_SET) == 1 &&
             rpcUSBSync(0, NULL, &n) == 1 && n == 0 &&
             rpcUSBread(fd, dest, bytes) == 0 &&
             rpcUSBSync(0, NULL, &n) == 1) {
      InvalidDCache(dest, dest + bytes);
      ok = n == bytes;
    }
  }
  if (rpcUSBclose(fd) != 1 || rpcUSBSync(0, NULL, &n) != 1) return 0;
  return ok;
}

typedef int (*Decompress)(void *, void *);
typedef void (*BuildPage)(void *, int, int, int, int, int, int, int);
typedef void (*Yield)(int);
typedef void (*Upload)(void *, void *);
typedef void (*Wait)(int, int);

// Append four resident pages using the ABI of 0x460148. Leave Robo intact.
static void uploadSkinPages(u8 *src, u32 base, u32 start)
{
  u8 descriptor[96] __attribute__((aligned(16)));
  int i;
  for (i = 0; i < 4; ++i) {
    int mip = i & 1;
    int dim = mip ? 32 : 16;
    EE_CALL(0x139ea0, BuildPage)(descriptor, (base >> 8) + (start >> 8) + i * 4,
                                1, mip ? 0x13 : 0, 0, 0, dim, dim);
    EE_CALL(0x1264e0, Yield)(0);
    EE_CALL(0x13a1c8, Upload)(descriptor, src + 1024*i);
    EE_CALL(0x1331a0, Wait)(0, 0);
  }
}

static int skinDecompress(void *input, void *output)
{
  int bytes;
  u32 gs;
  int slot;
  u32 start = GS_START, tex = layout->textures;
  u32 headerBase = (u32)layout->headerPage << 12;
  u32 rawBase = headerBase + 0x340000u;
  u8 *header = EE_BYTES(headerBase);
  skinRestoreCall((volatile u32 *)EE_BYTES(SKIN_CALL), layout);
  FlushCache(0);
  FlushCache(2);
  bytes = MAP_CALL(decompress, 0x469d60, Decompress)(input, output);
  skinLoad.rawBytes = bytes;
  skinLoad.state = SKIN_DECOMPRESSED;

  // Every address below is specific to the stock NTSC package. Only borrow
  // the consumed end of the compressed input after the native decoder returns.
  gs = EE_WORD(0x1fc5f0);
  if ((u32)bytes != RAW_BYTES || output != EE_BYTES(rawBase) ||
      EE_WORD(HEADER_PTR) != headerBase || skinMapFor(EE_WORD(0x24145c)) != layout ||
      EE_WORD(0x240414) != SKIN_WORLD_BASE ||
      rawBase + RAW_BYTES + FILE_BYTES > SKIN_WORLD_BASE ||
      (gs & 255) || gs > 0x400000 - GS_END ||
      EE_WORD(0x240474) != gs + layout->gs || EE_WORD(0x240470) != gs + layout->gs ||
      checksum(header, HEADER_BYTES) != layout->crc) {
    skinLoad.state = SKIN_BAD_LAYOUT;
    return bytes;
  }
  // Pack valid files contiguously. A missing or rejected first file never
  // consumes an index, a GS page, or EE memory belonging to the second.
  for (slot=0; slot<2; ++slot) {
    u32 size = assets[slot].size, model = size - 4096 - MIP_BYTES;
    u8 *extra = (u8 *)output + bytes;
    u8 *table = extra + size - 4096;
    int i;
    if (!(available & (1u<<slot))) continue;
    if (rawBase + bytes + size > SKIN_WORLD_BASE || gs + start + 4096 > 0x400000 ||
        tex + 2 > 255) {
      skinLoad.state = SKIN_BAD_LAYOUT;
      continue;
    }
    if (!skinFile(slot, extra)) {
      skinLoad.state = SKIN_IO_ERROR;
      continue;
    }
    if (checksum(extra, size) != assets[slot].version) {
      skinLoad.state = SKIN_BAD_FILE;
      continue;
    }
    uploadSkinPages(table, gs, start);
    // Reuse the uploaded pages for this model's private descriptor table.
    memcpy(table, header + EE_WORD(headerBase+0x3c), layout->textures * 16);
    for (i = 0; i < 2; ++i) {
      u8 *entry = table + (tex+i)*16;
      memcpy(entry, table + (layout->robo+i)*16, 16);
      *(u32 *)entry = bytes + model + i*0x5000 - EE_WORD(headerBase+0x60);
      *(unsigned short *)(entry+10) = (start >> 8) + 8*i;
      *(unsigned short *)(entry+12) = (start >> 8) + 8*i + 4;
    }
    models[slot] = rawBase + bytes;
    start += 4096;
    tex += 2;
    bytes += size;
  }
  if (models[0] || models[1]) {
    EE_WORD(0x240470) = EE_WORD(0x240474) = gs + start;
    skinLoad.model = rawBase + RAW_BYTES;
    skinLoad.end = rawBase + bytes;
    skinLoad.state = SKIN_INSTALLED;
  }
  return bytes;
}

// Invalidate pointers even when the next load bypasses skinStage (custom maps).
void skinBeginLevel(void)
{
  firstAlias[0] = firstAlias[1] = registeredCount = available = 0;
  models[0] = models[1] = 0;
  skinLoad.rawBytes = skinLoad.model = skinLoad.end = 0;
  skinLoad.state = SKIN_IDLE;
}

// Called on the second read, when the first CD transfer has completed and
// the level's code is still in the staging buffer. No file means no hook.
void skinStage(void *level, void *world, int modules)
{
  volatile u32 *site;
  skinBeginLevel();
  // No file probes or overlay changes until the saved preference is known.
  if (!haveSettings || skinChoice == SKIN_DISABLED) return;
  skinLoad.state = SKIN_LAYOUT;
  layout = skinMapFor(EE_WORD(0x24145c));
  if (!layout) return;
  if (level != EE_BYTES(SKIN_LEVEL_BASE) || world != EE_BYTES(SKIN_WORLD_BASE))
    return;
  if (!modules || !rpcUSBIdle()) {
    skinLoad.state = SKIN_NO_RPC;
    return;
  }
  site = (volatile u32 *)EE_BYTES(SKIN_STAGED_CALL);
  if (site[-1] != 0x0260282d || site[0] != SKIN_ORIGINAL ||
      site[1] != 0x00902021 || EE_WORD(SKIN_LEVEL_BASE+8) != layout->header ||
      EE_WORD(SKIN_LEVEL_BASE+12) != HEADER_BYTES ||
      EE_WORD(SKIN_LEVEL_BASE+0x48) != layout->compressed ||
      checksum((u8 *)level+layout->header, HEADER_BYTES) != layout->crc) return;
  available = skinFile(0, NULL) | (skinFile(1, NULL) << 1);
  if (!available) {
    skinLoad.state = SKIN_NO_FILE;
    return;
  }
  site[0] = 0x0c000000u | ((u32)(unsigned long)&skinDecompress >> 2);
  FlushCache(0);
  skinLoad.state = SKIN_ARMED;
}

// Register once after the game has initialized the stock hero animations.
// Duplicate the selected class temporarily so the native binding and animation
// helpers see a normal player. Restore its public lookup before returning.
typedef void (*RegisterClass)(void *, void *, void *, int);
typedef void (*ShareAnimation)(int, int);
#define CLASS_COUNT EE_WORD(0x2485c0 + layout->counts)
#define TEX_COUNT EE_WORD(0x2485cc + layout->counts)
#define CLASS_ID(i) (*(unsigned short *)EE_BYTES(MAP_TABLE(0x26e670) + (i)*2))
#define CLASS_PTR(i) EE_WORD(MAP_TABLE(0x26de00) + (i)*4)
#define CLASS_INDEX(id) (*EE_BYTES(MAP_TABLE(0x26e850) + (id)))
#define MEMBER_ROW(i) EE_BYTES(MAP_TABLE(0x271a70) + (i)*16)

static int registerSkin(int slot, int id)
{
  u8 map[16] __attribute__((aligned(16)));
  u32 n = CLASS_COUNT;
  u32 tex = layout->textures + 2*registeredCount;
  u32 table = models[slot] + assets[slot].size - 4096;
  int orig = CLASS_INDEX(id);
  int i;
  if (n != layout->models + registeredCount || TEX_COUNT != tex || orig >= (int)n || CLASS_ID(orig) != id ||
      CLASS_INDEX(0x171c) >= n || CLASS_ID(CLASS_INDEX(0x171c)) != 0x171c ||
      EE_WORD(0x240474) < EE_WORD(0x1fc5f0) + GS_END + registeredCount*4096) return 0;

  memset(map, 255, sizeof(map));
  for (i = 0; i < 2; ++i) {
    map[i] = tex + i;
    EE_WORD(MAP_TABLE(0x270af0) + 4*(tex+i)) = 0x70000000u |
        (table - MIP_BYTES + 0x5000*i);
    EE_WORD(MAP_TABLE(0x270ef0) + 4*(tex+i)) = 0;
  }
  TEX_COUNT = tex + 2;
  MAP_CALL(registerClass, 0x4607f8, RegisterClass)(EE_BYTES(models[slot]),
      EE_BYTES(table), map, id);
  if (CLASS_INDEX(id) != n || CLASS_COUNT != n+1 || CLASS_PTR(n) != models[slot]) {
    CLASS_INDEX(id) = orig;
    skinLoad.state = SKIN_BAD_LAYOUT;
    return 0;
  }
  // Ratchet itself cannot be both source and destination in 0x474c50.
  // Register with Robo first, then give each other original ID an alias.
  MAP_CALL(share, 0x474c50, ShareAnimation)(id, 0x171c);
  CLASS_INDEX(id) = orig;
  firstAlias[slot] = n;
  ++registeredCount;
  return n;
}

static int visualClass(int slot, int id, int orig)
{
  int n, i;
  int first;
  if (!registeredCount) {
    for (i=0; i<2; ++i)
      if (models[i] && !registerSkin(i, 0x18cb)) return 0;
  }
  first = firstAlias[slot];
  if (!first) return 0;
  n = CLASS_COUNT;
  if (n <= first || n > 239 || TEX_COUNT != layout->textures+2*registeredCount ||
      CLASS_PTR(first) != models[slot]) return 0;
  for (i = first; i < n; ++i)
    if (CLASS_ID(i) == id && CLASS_PTR(i) == models[slot]) return i;
  // Keep original oClass checks and function lookups valid even if two users
  // choose Gears over different vanilla skins. Never relocate the record twice.
  if (n >= 239) return 0;
  CLASS_ID(n) = id;
  CLASS_PTR(n) = models[slot];
  EE_WORD(MAP_TABLE(0x26e1c0) + n*4) = EE_WORD(MAP_TABLE(0x26e1c0) + orig*4);
  *EE_BYTES(MAP_TABLE(0x26e580)+n) = *EE_BYTES(MAP_TABLE(0x26e580)+orig);
  EE_WORD(MAP_TABLE(0x2712f0) + n*4) = EE_WORD(MAP_TABLE(0x2712f0) + first*4);
  memcpy(MEMBER_ROW(n), MEMBER_ROW(first), 16);
  CLASS_COUNT = n+1;
  return n;
}

static int isHero(int id)
{
  static const unsigned short ids[] = {
    0x171c,0x18cb,0x18cc,0x18cf,0x18cd,0x1adc,0x16db,0x1cfc,0x1e68,0x1e07,0x1cfb,
    0x1e77,0x1e78,0x1cfd,0x1cfe,0x1e4c,0x1e65,0x1e4d,0x1e69,0x1e59,0x1e7a,0x1e83
  };
  int i;
  for (i=0; i<(int)(sizeof(ids)/sizeof(ids[0])); ++i) if (id == ids[i]) return 1;
  return 0;
}

static void applySkin(Moby *m, int selected)
{
  int id, orig, idx;
  if (!m || skinLoad.state != SKIN_INSTALLED || !isHero(m->oClass)) return;
  id = m->oClass;
  orig = CLASS_INDEX(id);
  if (orig >= layout->models || CLASS_ID(orig) != id || !CLASS_PTR(orig)) return;
  // Restore before switching between two overrides on the same player.
  for (idx=0; idx<2; ++idx) {
    if (models[idx] && m->pClass == (struct MobyClass *)EE_BYTES(models[idx])) {
      if (selected == idx+1) return;
      m->mClass = orig;
      m->pClass = (struct MobyClass *)EE_BYTES(CLASS_PTR(orig));
      break;
    }
  }
  if (selected < 1 || selected > 2 || !models[selected-1] ||
      (u8)m->mClass != orig || m->pClass != (struct MobyClass *)EE_BYTES(CLASS_PTR(orig))) return;
  idx = visualClass(selected-1, id, orig);
  if (idx) {
    m->mClass = idx;
    m->pClass = (struct MobyClass *)EE_BYTES(models[selected-1]);
  }
}

#include "skin_transfer.inc"
#endif
