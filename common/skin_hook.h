#ifndef UYA_SKIN_HOOK_H
#define UYA_SKIN_HOOK_H

// Generated from the ten stock NTSC overlays by tools/skins/maps.py.
typedef struct {
  unsigned int level, world, call, stagedCall, decompress, registerClass, share;
  unsigned int header, crc, compressed, raw, gs;
  unsigned short headerSize, models, textures, robo;
  short tableWords, counts, headerDelta;
  unsigned short headerPage;
} SkinMap;
static const SkinMap skinMaps[] = {
#include "skin_maps.inc"
};

static const SkinMap *skinMapFor(unsigned int id)
{
  return id >= 40 && id <= 49 ? &skinMaps[id-40] : 0;
}
#define SKIN_JAL(m) (0x0c000000u | ((m)->decompress >> 2))

// Unpatch can run in the interval between staging and overlay entry.
// Only restore a call into the resident patch with the retail neighbours.
static int skinRestoreCall(volatile unsigned int *site, const SkinMap *m)
{
  if (site[-1] != 0x0260282d || site[1] != 0x00902021 ||
      site[0] < 0x0c034000 || site[0] >= 0x0c03c000)
    return 0;
  site[0] = SKIN_JAL(m);
  return 1;
}
#endif
