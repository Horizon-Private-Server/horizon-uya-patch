// Included in skins.c to share the package validator and keep all skin state
// private to one translation unit. The network callback never touches USB.
#define CHUNK_BYTES 1280u
#define WINDOW_BYTES (5*CHUNK_BYTES)
#define PROBE 0xffffffffu
// Distinguish clients that understand Disabled from dual-skin V4.
#define ROSTER_VERSION 0x534b0005u
#define CHOICE_TAG 0x534b0100u
#define REQUEST_MS 3000u

typedef struct { u32 version, token, offset, cached; } SkinRequest;
typedef struct { u32 version, token, offset, size; u8 data[CHUNK_BYTES]; } SkinBlock;
typedef struct { u32 version, token, saved; int accounts[8]; } SkinRoster;

char skinChoice;
char skinButton[2][48] = {"Download Courtney Gears", "Download RoboSkidd"};
static int downloadSlot;
#define DOWNLOAD (assets[downloadSlot])
static int accounts[8];
static void *session;
static u32 serial, queryToken, lastQuery, lastRoster;
static int cached, backend, checked;
static struct {
  u8 *allocation, *window;
  u32 offset, received, requested, token;
  int retries, failed;
} transfer;

static void label(const char *s)
{
  snprintf(skinButton[downloadSlot], 48, "%s %s", DOWNLOAD.name, s);
}

static void finishTransfer(const char *message)
{
  if (transfer.allocation) free(transfer.allocation);
  memset(&transfer, 0, sizeof(transfer));
  label(message);
}

static int onSkinBlock(void *connection, void *data)
{
  SkinBlock *b = data;
  u32 left, n, length = 16 + (b->size <= CHUNK_BYTES ? b->size : 0);
  if (connection != netGetLobbyServerConnection() || connection != session ||
      !transfer.window || !transfer.token || b->version != DOWNLOAD.version ||
      b->token != transfer.token) return length;
  left = DOWNLOAD.size - transfer.offset - transfer.received;
  n = left < CHUNK_BYTES ? left : CHUNK_BYTES;
  if (!b->size) transfer.failed = 1;
  if (!n || b->size != n || b->offset != transfer.offset + transfer.received ||
      transfer.received + n > WINDOW_BYTES) return length;
  memcpy(transfer.window + transfer.received, b->data, n);
  transfer.received += n;
  return length;
}

static int onSkinRoster(void *connection, void *data)
{
  SkinRoster *r = data;
  if (connection && connection == session && connection == netGetLobbyServerConnection() &&
      queryToken && queryToken == r->token && r->version == ROSTER_VERSION && r->saved <= SKIN_DISABLED) {
    if (!haveSettings) skinChoice = r->saved;
    haveSettings = 1;
    queryToken = 0;
    lastRoster = gameGetTime();
    if (skinChoice != SKIN_DISABLED)
      memcpy(accounts, r->accounts, sizeof(accounts));
  }
  return sizeof(*r);
}

static u32 nextToken(void)
{
  if (!++serial) ++serial;
  return serial;
}

unsigned int skinSaveTag(void)
{
  // Do not overwrite a saved preference before the first plugin reply.
  lastQuery = gameGetTime() - 1000u;
  return haveSettings ? CHOICE_TAG | (u32)skinChoice : 0;
}

static void ask(u32 offset, u32 token)
{
  SkinRequest q;
  q.version = offset == PROBE ? ROSTER_VERSION : DOWNLOAD.version;
  q.token = token;
  q.offset = offset;
  q.cached = offset == PROBE ? cached : 0;
  netSendCustomAppMessage(session, NET_LOBBY_CLIENT_INDEX, CUSTOM_MSG_ID_SKIN_REQUEST,
                          sizeof(q), &q);
}

static void createSkinDir(void)
{
  char dir[256] = "mass:uya/skins";
  int n;
  if (useHost) memcpy(dir, "host", 4);
  dir[8] = 0;
  if (rpcUSBmkdir(dir) == 0) rpcUSBSync(0, NULL, &n);
  dir[8] = '/';
  if (rpcUSBmkdir(dir) == 0) rpcUSBSync(0, NULL, &n);
}

// Close before yielding to map loading or another RPC user. Reopen for each
// bounded batch. A partial file fails both the size and CRC gates at install.
static int writeWindow(void)
{
  char path[256];
  int n, fd, ok = 0;
  int flags = FIO_O_WRONLY;
  skinPath(path, downloadSlot);
  if (transfer.offset == 0) {
    createSkinDir();
    flags |= FIO_O_CREAT | FIO_O_TRUNC;
  }
  if (rpcUSBopen(path, flags) != 1 || rpcUSBSync(0, NULL, &fd) != 1 || fd < 0)
    return 0;
  if ((!transfer.offset || (rpcUSBseek(fd, transfer.offset, SEEK_SET) == 1 &&
      rpcUSBSync(0, NULL, &n) == 1 && n == (int)transfer.offset)) &&
      rpcUSBwrite(fd, transfer.window, transfer.received) == 0 &&
      rpcUSBSync(0, NULL, &n) == 1 && n == (int)transfer.received) ok = 1;
  if (rpcUSBclose(fd) != 1 || rpcUSBSync(0, NULL, &n) != 1) return 0;
  return ok;
}

// Check the file on disk. The level loader also checks its own fresh copy.
static int verifyCache(void)
{
  char path[256];
  int fd, n;
  u32 pos = 0, crc = ~0u;
  if (!skinFile(downloadSlot, NULL)) return 0;
  skinPath(path, downloadSlot);
  if (rpcUSBopen(path, FIO_O_RDONLY) != 1 ||
      rpcUSBSync(0, NULL, &fd) != 1 || fd < 0) return 0;
  while (pos < DOWNLOAD.size) {
    u32 size = DOWNLOAD.size-pos;
    if (size > WINDOW_BYTES) size = WINDOW_BYTES;
    if (rpcUSBread(fd, transfer.window, size) != 0 ||
        rpcUSBSync(0, NULL, &n) != 1 || n != (int)size) break;
    InvalidDCache(transfer.window, transfer.window + size);
    crc = updateCRC(crc, transfer.window, size);
    pos += size;
  }
  if (rpcUSBclose(fd) != 1 || rpcUSBSync(0, NULL, &n) != 1) return 0;
  return pos == DOWNLOAD.size && ~crc == DOWNLOAD.version;
}

static int newWindow(void)
{
  transfer.allocation = malloc(WINDOW_BYTES + 63);
  if (!transfer.allocation) return 0;
  transfer.window = transfer.allocation + ((0u - (u32)(__SIZE_TYPE__)transfer.allocation) & 63);
  return 1;
}

static void refreshButtons(void)
{
  int i;
  for (i=0; i<2; ++i) {
    if (cached & (1<<i))
      snprintf(skinButton[i], 48, "%s installed", assets[i].name);
    else
      snprintf(skinButton[i], 48, "Download %s", i ? "RoboSkidd" : "Courtney Gears");
  }
}

void skinDownload(int slot)
{
  if (!haveSettings || skinChoice == SKIN_DISABLED || transfer.window || (cached & (1<<slot))) return;
  downloadSlot = slot;
  if (!session || !isInMenus() || dlIsActive || !rpcUSBIdle() || !checked) {
    label("waiting for USB / lobby");
    return;
  }
  if (!newWindow()) {
    label("no memory - retry");
    return;
  }
  label("downloading...");
}

static void transferTick(u32 now)
{
  if (transfer.failed) {
    finishTransfer("unavailable - retry");
    return;
  }
  if (transfer.received == WINDOW_BYTES || transfer.offset+transfer.received == DOWNLOAD.size) {
    if (!writeWindow()) {
      finishTransfer("write failed - retry");
      return;
    }
    transfer.offset += transfer.received;
    transfer.received = transfer.token = transfer.retries = 0;
    if (transfer.offset == DOWNLOAD.size) {
      if (verifyCache()) cached |= 1<<downloadSlot;
      finishTransfer((cached & (1<<downloadSlot)) ? "installed" : "verify failed - retry");
      lastQuery = now - 2000u;
      return;
    }
    snprintf(skinButton[downloadSlot], 48, "Downloading %s %d%%", DOWNLOAD.name,
             (int)(100*transfer.offset/DOWNLOAD.size));
  }
  if (transfer.token && now-transfer.requested < REQUEST_MS) return;
  if (transfer.retries++ >= 3) {
    finishTransfer("timeout - retry");
    return;
  }
  transfer.received = 0;
  transfer.requested = now;
  transfer.token = nextToken();
  ask(transfer.offset, transfer.token);
}

static int skinForAccount(int account)
{
  int i;
  if (account <= 0) return 0;
  // Medius account IDs are positive. Sign selects the model without
  // expanding the eight-entry wire roster.
  for (i=0; i<8; ++i) {
    if (accounts[i] == account) return cached & 1;
    if (accounts[i] == -account) return cached & 2;
  }
  return 0;
}

static void skinUpdate(void)
{
  u32 now = gameGetTime();
  void *connection = netGetLobbyServerConnection();
  int menu = isInMenus();
  int playing = isInGame() && layout && skinMapFor(GAME_MAP_ID) == layout;
  GameSettings *settings = gameGetSettings();
  int i;
  netInstallCustomMsgHandler(CUSTOM_MSG_ID_SKIN_BLOCK, onSkinBlock);
  netInstallCustomMsgHandler(CUSTOM_MSG_ID_SKIN_ROSTER, onSkinRoster);
  if (connection != session || backend != useHost) {
    if (backend != useHost || menu) checked = cached = 0;
    finishTransfer("");
    refreshButtons();
    session = connection;
    backend = useHost;
    haveSettings = queryToken = 0;
    // Preserve an explicit opt-out across a connection or storage change.
    if (skinChoice != SKIN_DISABLED) skinChoice = 0;
    lastQuery = now-2000u;
    memset(accounts, 0, sizeof(accounts));
  }
  // Disabled clients only need the initial saved setting, fetched in menus.
  // Clear outstanding tokens so late responses cannot restart skin activity.
  if (skinChoice == SKIN_DISABLED && (haveSettings || !menu)) {
    if (transfer.window) finishTransfer("interrupted - retry");
    if (cached || checked || queryToken) {
      cached = checked = queryToken = 0;
      memset(accounts, 0, sizeof(accounts));
      refreshButtons();
    }
    return;
  }
  if (transfer.window && (!menu || (settings && settings->GameLoadStartTime > 0)))
    finishTransfer("interrupted - retry");
  if (haveSettings && menu && session && !dlIsActive && rpcUSBIdle() &&
      (!settings || settings->GameLoadStartTime <= 0)) {
    if (!checked && newWindow()) {
      cached = 0;
      for (downloadSlot=0; downloadSlot<2; ++downloadSlot)
        if (verifyCache()) cached |= 1<<downloadSlot;
      downloadSlot = 0;
      checked = 1;
      finishTransfer("");
      refreshButtons();
    }
    if (transfer.window) transferTick(now);
  }

  if (session && (menu || playing) && now-lastQuery >= 2000u) {
    lastQuery = now;
    queryToken = nextToken();
    ask(PROBE, queryToken);
  }
  if (now-lastRoster > 10000u) memset(accounts, 0, sizeof(accounts));
  if (!playing || !settings || skinLoad.state != SKIN_INSTALLED) return;
  for (i=0; i<8; ++i) {
    Player *p = playerGetAll()[i];
    if (p && p->mpIndex == i)
      applySkin(p->pMoby, settings->PlayerClients[i] >= 0 ?
                skinForAccount(settings->PlayerAccountIds[i]) : 0);
  }
}

void skinTick(void)
{
  // No per-player work or network handlers during an opted-out match.
  if (skinChoice == SKIN_DISABLED && isInGame() && !transfer.window) return;
  skinUpdate();
}
