// Host boundaries for the EE replay. No live client, server or USB device.
#define FIO_O_WRONLY 2
#define FIO_O_CREAT 0x200
#define FIO_O_TRUNC 0x400
#define GAME_MAP_ID 44
#define NET_LOBBY_CLIENT_INDEX 0xffff
#define CUSTOM_MSG_ID_SKIN_REQUEST 38
#define CUSTOM_MSG_ID_SKIN_BLOCK 39
#define CUSTOM_MSG_ID_SKIN_ROSTER 40
typedef struct { short oClass; u8 mClass; struct MobyClass *pClass; } Moby;
typedef struct { Moby *pMoby; int mpIndex; } Player;
typedef struct { int GameLoadStartTime, PlayerClients[8], PlayerAccountIds[8]; } GameSettings;
static Player *players[8];
static GameSettings settings;
static int dlIsActive, menu=1, network=1, cursor, simulateLoss, partialWrite;
static u32 clockMs=100;
static FILE *stream;
static int (*handlers[41])(void *, void *);
static void *netGetLobbyServerConnection(void) { return network ? &settings : NULL; }
static int isInMenus(void) { return menu; }
static int isInGame(void) { return !menu; }
static u32 gameGetTime(void) { return clockMs; }
static Player **playerGetAll(void) { return players; }
static GameSettings *gameGetSettings(void) { return &settings; }
static void netInstallCustomMsgHandler(int id,int (*fn)(void *,void *)) {handlers[id]=fn;}
static void netSendCustomAppMessage(void *c,int dest,int id,int size,void *payload) {
  u32 request[5],packet[340],count,n;
  assert(c==&settings && dest==0xffff && id==38 && size==16);
  if (simulateLoss) return;
  assert(fread(request,20,1,stream)==1);
  assert(request[0]==38 && !memcmp(payload,request+1,16));
  assert(fread(&count,4,1,stream)==1 && count && count<=5);
  while(count--) {
    assert(fread(&n,4,1,stream)==1 && n<=sizeof(packet));
    assert(fread(packet,n,1,stream)==1 && (packet[0]==39 || packet[0]==40));
    assert(handlers[packet[0]](c, packet+1)==(int)n-4);
  }
}
static int rpcUSBmkdir(char *dir) {
  assert(!strcmp(dir+5,"uya") || !strcmp(dir+5,"uya/skins"));
  result=0;
  return 0;
}
static int rpcUSBwrite(int fd,void *src,int len) {
  assert(opened && fd==7 && ((uintptr_t)src%64)==0 && cursor==DEVICE_SIZE);
  assert(cursor+len<=(int)(second ? sizeof(secondFile) : sizeof(file)));
  if (partialWrite) --len;
  memcpy(DEVICE_DATA+cursor,src,len); cursor+=len; DEVICE_SIZE=cursor; result=len;
  return 0;
}
static void mock_0x4607f8(void *,void *,void *,int);
static void mock_0x474c50(int,int);
