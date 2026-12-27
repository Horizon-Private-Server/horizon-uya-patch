// Use retail headers and instructions only. No non-Metropolis assets unpacked.
static void discRead(FILE *disc,long pos,void *dest,size_t bytes)
{
  assert(!fseek(disc,pos,SEEK_SET) && fread(dest,1,bytes,disc)==bytes);
}

static void checkMaps(const char *iso)
{
  FILE *disc=fopen(iso,"rb");
  int id,mask;
  assert(disc && !skinMapFor(39) && !skinMapFor(50) && !skinMapFor(54));
  partialWrite=failOpen=0;
  for(mask=1;mask<=4;mask++) for(id=40;id<=49;id++){
    int gears = mask==1 || mask==3;
    int skidd = mask>=2;
    int count = gears+skidd;
    u32 toc[12];
    const SkinMap *m=skinMapFor(id);
    long base;
    u8 *stageBuffer=EE_BYTES(m->level);
    // Independent expected pages from disassembly. Bakisi and Metropolis
    // were also checked against the live EE allocator on PCSX2.
    static const u32 page[10]={0x55c,0x55e,0x553,0x551,0x550,0x54e,0x54d,0x550,0x54f,0x54f};
    static const u32 classBase[10]={0x26df00,0x26e040,0x26df40,0x26ddc0,0x26de00,
                                    0x26ddc0,0x27e980,0x27eac0,0x27eb00,0x27ea80};
    u32 header=page[id-40]<<12, output=header+0x340000;
    u8 *head=EE_BYTES(header);
    assert(m->headerPage==page[id-40]);
    u8 *site=EE_BYTES(m->stagedCall);
    Moby hero={0x18cb,1,(struct MobyClass *)EE_BYTES(0x900000)};
    discRead(disc,0x2ab800+(id-40)*0x3000,toc,sizeof(toc));
    assert(toc[2]==(u32)id);
    base=(toc[1]+toc[4])*2048L;
    discRead(disc,base,stageBuffer,80);
    discRead(disc,base+m->header,stageBuffer+m->header,m->headerSize);
    discRead(disc,base+m->stagedCall-m->level-4,site-4,12);
    assert(EE_WORD(m->stagedCall)==SKIN_JAL(m));
    EE_WORD(0x24145c)=id;
    EE_WORD(0x240414)=m->world;
    EE_WORD(0x1fc5f0)=0x300000;
    EE_WORD(0x240470)=EE_WORD(0x240474)=0x300000+m->gs;
    EE_WORD(0x25b94c+m->headerDelta)=header;
    fileSize=readSize=sizeof(file);
    secondSize=skidd ? SKIDD_BYTES : 0;
    if (!gears && mask==2) fileSize=0;
    if (mask==4) file[0]^=1; // corrupt Gears, valid RoboSkidd
    ready=1; registered=calls=transfers=waited=0;
    stageBuffer[m->header]^=1;
    skinStage(stageBuffer,EE_BYTES(m->world),1);
    assert(skinLoad.state==SKIN_LAYOUT && EE_WORD(m->stagedCall)==SKIN_JAL(m));
    stageBuffer[m->header]^=1;
    skinStage(stageBuffer,EE_BYTES(m->world),1);
    assert(skinLoad.state==SKIN_ARMED && layout==m);
    assert(MAP_TABLE(0x26de00)==(int)classBase[id-40]);
    memcpy(EE_BYTES(m->call-4),site-4,12);
    EE_WORD(m->call)=0x0c03715a;
    memcpy(head,stageBuffer+m->header,m->headerSize);
    decodeSize=EE_WORD(header+0x7c);
    assert(m->raw==(u32)decodeSize && m->textures==EE_WORD(header+0x38));
    expectedPage=(m->gs+1023)/1024*4;
    assert(skinDecompress(stageBuffer+m->compressed,EE_BYTES(output))==(int)(m->raw+gears*FILE_BYTES+skidd*SKIDD_BYTES));
    assert(skinLoad.state==SKIN_INSTALLED && skinLoad.model==output+m->raw && skinLoad.end<=m->world && calls==1);
    assert(transfers==count*4 && waited==transfers && EE_WORD(m->call)==SKIN_JAL(m));
    if (gears) assert(!memcmp(gsram+0x300000+expectedPage*256,file+MODEL_BYTES+MIP_BYTES,4096));
    if (skidd) assert(!memcmp(gsram+0x300000+expectedPage*256+gears*4096,
                            secondFile+SKIDD_BYTES-4096,4096));
    if (mask==4) file[0]^=1;
    CLASS_COUNT=m->models; TEX_COUNT=m->textures;
    CLASS_INDEX(0x18cb)=1; CLASS_INDEX(0x171c)=2;
    CLASS_ID(1)=0x18cb; CLASS_ID(2)=0x171c;
    CLASS_PTR(1)=0x900000; CLASS_PTR(2)=0xa00000;
    CLASS_INDEX(0x18cc)=3; CLASS_ID(3)=0x18cc; CLASS_PTR(3)=0xb00000;
    Moby thug={0x18cc,3,(struct MobyClass *)EE_BYTES(0xb00000)}, stock=thug;
    applySkin(&hero,gears?1:2);
    assert(registered && (u8)hero.mClass==m->models && CLASS_INDEX(0x18cb)==1);
    assert(registered==count && TEX_COUNT==(u32)(m->textures+2*count));
    for(int selection=1;selection<=2;selection++) {
      applySkin(&thug,selection);
      assert(thug.oClass==0x18cc && CLASS_INDEX(0x18cc)==3 && CLASS_PTR(3)==0xb00000);
      assert(thug.pClass==(models[selection-1] ?
        (struct MobyClass *)EE_BYTES(models[selection-1]) : stock.pClass));
    }
    applySkin(&thug,0);
    assert(thug.mClass==3 && thug.pClass==stock.pClass);
    applySkin(&hero,0);
    assert(hero.mClass==1 && hero.pClass==(struct MobyClass *)EE_BYTES(0x900000));
    skinBeginLevel();
  }
  fclose(disc);
  puts("PASS: stock NTSC 40-49 both, either, corrupt Gears, vanilla Thug, GS pages and restore");
}
