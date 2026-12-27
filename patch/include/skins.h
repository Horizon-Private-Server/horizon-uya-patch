#ifndef UYA_SKINS_H
#define UYA_SKINS_H
#ifdef UYA_NTSC
#define SKIN_DISABLED 3
extern char skinChoice;
extern char skinButton[2][48];
void skinBeginLevel(void);
void skinTick(void);
void skinDownload(int slot);
unsigned int skinSaveTag(void);
void skinStage(void *level, void *world, int modules);
#endif
#endif
