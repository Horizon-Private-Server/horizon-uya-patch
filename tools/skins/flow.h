static int registered;
static void mock_0x4607f8(void *record,void *table,void *map,int id) {
  int i=CLASS_COUNT;
  int slot = (models[0] && record==EE_BYTES(models[0])) ? 0 : 1;
  int tex = layout->textures + 2*registered;
  int page = expectedPage + 16*registered;
  assert(i==layout->models+registered && id==0x18cb && registered<2);
  assert(models[slot] && record==EE_BYTES(models[slot]) && (int)TEX_COUNT==tex+2);
  assert(((u8*)map)[0]==tex && ((u8*)map)[1]==tex+1 && ((u8*)map)[2]==255);
  assert(((uint16_t*)table)[tex*8+5]==page && ((uint16_t*)table)[(tex+1)*8+6]==page+12);
  assert(((u32*)table)[tex*4]+EE_WORD(EE_WORD(HEADER_PTR)+0x60)==models[slot]-EE_WORD(HEADER_PTR)-0x340000+assets[slot].size-4096-MIP_BYTES);
  ++registered;
  CLASS_ID(i)=id; CLASS_INDEX(id)=i;
  CLASS_PTR(i)=models[slot];
  CLASS_COUNT=i+1;
  memcpy(MEMBER_ROW(i),map,16);
}
static void mock_0x474c50(int id,int hero) {
  assert(id==0x18cb && hero==0x171c && CLASS_INDEX(id)==layout->models+registered-1);
}

static void checkFlow(const char *fixture,const char *robot) {
  u8 original[sizeof(file)];
  Moby a={0x18cb,1,(struct MobyClass *)EE_BYTES(0x900000)}, b=a;
  Moby ratchet={0x171c,2,(struct MobyClass *)EE_BYTES(0xa00000)};
  Player p={&a,0}, q={&b,1};
  memcpy(original,file,sizeof(file));
  stream=fopen(fixture,"rb"); assert(stream);
  // Exercise the same requests as Replay.cs, with a blank device.
  memset(file,0,sizeof(file)); fileSize=0;
  useHost=backend=0; session=&settings; checked=1; lastQuery=clockMs;
  skinTick();
  skinDownload(0);
  for(int i=0;i<31;i++) {clockMs+=20; skinTick();}
  assert(cached && haveSettings && !skinChoice && !transfer.window);
  assert(fileSize==sizeof(file) && !memcmp(file,original,sizeof(file)));
  assert(skinSaveTag()==CHOICE_TAG);
  skinChoice=1;
  assert(skinSaveTag()==(CHOICE_TAG|1));
  assert(skinForAccount(101)==1 && !skinForAccount(202) && !skinForAccount(-1));
  skinChoice=2;
  assert(skinSaveTag()==(CHOICE_TAG|2));
  skinDownload(1);
  skinDownload(0);
  for(int i=0;i<27;i++) {clockMs+=20; skinTick();}
  assert(fgetc(stream)==EOF); fclose(stream);
  assert(cached==3 && !transfer.window && secondSize==SKIDD_BYTES);
  load(robot,original,SKIDD_BYTES);
  assert(!memcmp(secondFile,original,SKIDD_BYTES));
  assert(skinForAccount(606)==2 && skinForAccount(101)==1 && !skinForAccount(202));
  assert(!strcmp(skinButton[1],"RoboSkidd installed") && !strcmp(skinButton[0],"Gears installed"));
  reset(); stage();
  assert(skinLoad.state==SKIN_ARMED);
  EE_WORD(SKIN_CALL-4)=0x0260282d; EE_WORD(SKIN_CALL)=0x0c03715a; EE_WORD(SKIN_CALL+4)=0x00902021;
  memcpy(EE_BYTES(0x550000),EE_BYTES(SKIN_LEVEL_BASE+layout->header),HEADER_BYTES);
  assert(skinDecompress(EE_BYTES(SKIN_LEVEL_BASE+layout->compressed),EE_BYTES(0x890000))==
         (int)(RAW_BYTES+FILE_BYTES+SKIDD_BYTES));
  CLASS_COUNT=126; TEX_COUNT=173;
  CLASS_INDEX(0x18cb)=1; CLASS_INDEX(0x171c)=2;
  CLASS_ID(1)=0x18cb; CLASS_ID(2)=0x171c;
  CLASS_PTR(1)=0x900000; CLASS_PTR(2)=0xa00000;
  Moby third=a;
  Player r={&third,2};
  players[0]=&p; players[1]=&q; players[2]=&r;
  settings.PlayerAccountIds[0]=101; settings.PlayerAccountIds[1]=606; settings.PlayerAccountIds[2]=202;
  menu=0; simulateLoss=1; skinTick();
  assert(registered==2 && CLASS_COUNT==128 && TEX_COUNT==177);
  assert(a.mClass==126 && b.mClass==127 && third.mClass==1 && CLASS_INDEX(0x18cb)==1);
  assert(a.pClass!=b.pClass && b.pClass==(struct MobyClass *)EE_BYTES(models[1]));
  assert(!memcmp(gsram+0x374000,secondFile+SKIDD_BYTES-4096,4096));
  settings.PlayerAccountIds[0]=606; settings.PlayerAccountIds[1]=101;
  skinTick(); assert(a.mClass==127 && b.mClass==126);
  cached=1; skinTick(); assert(a.mClass==1 && b.mClass==126);
  cached=0; skinTick(); assert(b.mClass==1 && third.mClass==1);
  players[2]=NULL;
  // Load a saved opt-out before the first disk read. A later change to
  // None reuses both verified files and permits the next map hook.
  skinBeginLevel();
  menu=1; checked=haveSettings=0; skinChoice=0;
  int before=fileOpens;
  lastQuery=clockMs-2000;
  skinTick();
  assert(queryToken && !checked && fileOpens==before);
  SkinRoster off={ROSTER_VERSION,queryToken,SKIN_DISABLED,{101,-606}};
  onSkinRoster(session,&off);
  assert(haveSettings && skinChoice==SKIN_DISABLED && skinSaveTag()==(CHOICE_TAG|3u));
  u32 sent=serial;
  skinTick(); skinDownload(0); skinDownload(1);
  assert(!cached && !transfer.window && !checked);
  reset(); stage();
  assert(skinLoad.state==SKIN_IDLE && !models[0] && !models[1] && !available);
  assert(EE_WORD(SKIN_STAGED_CALL)==SKIN_ORIGINAL);
  menu=0;
  for (int i=0;i<10;++i) {clockMs+=3000;skinTick();}
  assert(sent==serial && before==fileOpens && !transfers && !calls);
  menu=1; skinChoice=0;
  skinTick(); assert(cached==3 && checked && !transfer.window);
  stage(); assert(skinLoad.state==SKIN_ARMED);
  skinBeginLevel();
  // Clear stale test data and start the single-file fixture.
  accounts[0]=101; accounts[1]=0; lastRoster=clockMs;
  registered=0; secondSize=0;
  puts("PASS: Disabled skips files, hook, uploads, downloads and polls. None reuses both files.");
  puts("PASS: two downloads, three identical vanilla choices, distinct models, direct swap and partial cache");
  reset(); stage(); install(SKIN_INSTALLED);
  CLASS_COUNT=126; TEX_COUNT=173;
  CLASS_INDEX(0x18cb)=1; CLASS_INDEX(0x171c)=2;
  CLASS_ID(1)=0x18cb; CLASS_ID(2)=0x171c;
  CLASS_PTR(1)=0x900000; CLASS_PTR(2)=0xa00000;
  players[0]=&p; players[1]=&q;
  settings.PlayerAccountIds[0]=101; settings.PlayerAccountIds[1]=202;
  menu=0; simulateLoss=1;
  cached=0; skinTick();
  assert(a.mClass==1 && b.mClass==1 && !registered);
  cached=1; skinTick();
  assert(registered==1 && CLASS_INDEX(0x18cb)==1 && CLASS_COUNT==127);
  assert(a.mClass==126 && a.pClass==(struct MobyClass *)EE_BYTES(skinLoad.model));
  assert(b.mClass==1 && b.pClass==(struct MobyClass *)EE_BYTES(0x900000));
  assert(EE_WORD(0x270af0+173*4)==(0x70000000u|(skinLoad.model+MODEL_BYTES)));
  assert(EE_WORD(0x240474)==0x374000);
  // Swap occupants, respawn with a new vanilla ID and expire the snapshot.
  settings.PlayerAccountIds[0]=202; settings.PlayerAccountIds[1]=101;
  skinTick(); assert(a.mClass==1 && b.mClass==126);
  q.pMoby=&ratchet; skinTick();
  assert(ratchet.oClass==0x171c && ratchet.mClass==127 && CLASS_ID(127)==0x171c);
  assert(registered==1 && CLASS_COUNT==128 && CLASS_INDEX(0x171c)==2);
  clockMs+=11000; skinTick(); assert(ratchet.mClass==2 && !skinForAccount(101));
  skinBeginLevel();
  assert(!firstAlias[0] && !firstAlias[1] && !skinLoad.model && skinLoad.state==SKIN_IDLE);
  players[0]=players[1]=NULL;
  menu=1; cached=0;
  // Lost replies, abort on loading, short writes, stale tokens and wrong sender.
  skinDownload(0);
  for (int i=0;i<4;i++) { clockMs+=3100; skinTick(); }
  assert(!transfer.window);
  skinDownload(0); skinTick();
  SkinBlock block={SKIN_VERSION,transfer.token,0,CHUNK_BYTES,{0}};
  onSkinBlock(NULL,&block); assert(!transfer.received);
  block.token++; onSkinBlock(session,&block); assert(!transfer.received);
  settings.GameLoadStartTime=1; skinTick(); assert(!transfer.window);
  settings.GameLoadStartTime=0; skinDownload(0); transfer.received=WINDOW_BYTES;
  memset(transfer.window,0,WINDOW_BYTES);
  partialWrite=1; skinTick(); assert(!transfer.window && !cached && !skinFile(0,NULL));
  puts("PASS: plugin packets to C cache, same-slot isolation, respawn, expiry, retry, abort and short write");
}
