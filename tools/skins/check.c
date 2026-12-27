// Native replay of the real C install path with file, DMA and GS boundaries stubbed.
// Inputs are the existing unpacked level44 folder and one locally packed skin.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef uint32_t u32;
typedef uint8_t u8;
static u8 ram[0x2000000] __attribute__((aligned(64)));
static u8 gsram[0x400000];
static int useHost, ready, opened, result, transfers, waited, calls;
static int fileSize, readSize, failOpen, fileOpens;
static u8 file[187968], secondFile[164800];
static int secondSize, second;
#define DEVICE_SIZE (*(second ? &secondSize : &fileSize))
#define DEVICE_DATA (second ? secondFile : file)
#define SKIN_HOST_TEST
#define UYA_NTSC
#define EE_BYTES(addr) (ram+(addr))
#define EE_WORD(addr) (*(u32 *)EE_BYTES(addr))
#define EE_CALL(addr, type) ((type)mock_##addr)
#define FIO_O_RDONLY 0
#include "stubs.h"
#define FlushCache(mode) ((void)0)
#define InvalidDCache(a,b) assert(((uintptr_t)(a)%64)==0 && ((b)-(a))%64==0)
static int rpcUSBIdle(void) { return ready && !opened; }
static int rpcUSBopen(char *path,int flags) {
  ++fileOpens; cursor=0;
  second = !strcmp(path+5,"uya/skins/roboskidd.skin");
  assert(!opened && !strncmp(path,useHost?"host:":"mass:",5));
  assert(second || !strcmp(path+5,"uya/skins/gears.skin"));
  if(flags&FIO_O_TRUNC) DEVICE_SIZE=0;
  if(!secondSize && second && !flags) {result=-1;return 1;}
  opened = !failOpen;
  result = opened ? 7 : -1;
  return 1;
}
static int rpcUSBSync(int mode,int *cmd,int *out) {
  assert(!mode && !cmd);
  *out = result;
  return 1;
}
static int rpcUSBclose(int fd) { assert(opened && fd==7); opened = result = 0; return 1; }
static int rpcUSBseek(int fd,int offset,int whence) {
  assert(opened && fd==7 && offset>=0);
  result = whence == SEEK_END ? DEVICE_SIZE : offset; cursor=result;
  return 1;
}
static int rpcUSBread(int fd,void *out,int size) {
  assert(opened && fd==7 && cursor+size<=DEVICE_SIZE);
  result=size<readSize ? size : readSize;
  memcpy(out,DEVICE_DATA+cursor,result); cursor+=result;
  return 0;
}
static int expectedPage = 0x730;
static void mock_0x139ea0(void *d,int address,int stride,int format,int a,int b,int w,int h) {
  int dim = transfers%2 ? 32 : 16;
  assert(stride==1 && !a && !b && format==(transfers%2 ? 19 : 0) && w==dim && h==dim);
  assert(address == (int)(EE_WORD(0x1fc5f0)/256) + expectedPage + 4*transfers);
  memcpy(d,&address,4);
}
static void mock_0x1264e0(int a) { assert(!a); }
static void mock_0x13a1c8(void *d,void *src) {
  int address;
  memcpy(&address,d,4);
  assert(transfers==waited && transfers<8);
  memcpy(gsram+address*256,src,1024);
  ++transfers;
}
static void mock_0x1331a0(int a,int b) { assert(!a && !b); ++waited; }
static int mock_0x469d60(void *,void *);
#include "../../patch/skins.c"

static char *folder;
static int decodeSize;
static void load(const char *name,void *dest,size_t n) {
  FILE *f=fopen(name,"rb");
  if (!f) {perror(name); exit(2);}
  assert(fread(dest,1,n,f)==n && fgetc(f)==EOF);
  fclose(f);
}
static void level(const char *name,void *dest,size_t n) {
  char path[1024];
  snprintf(path,sizeof(path),"%s/%s",folder,name);
  load(path,dest,n);
}
static int mock_0x469d60(void *input,void *out) {
  assert(input==EE_BYTES(SKIN_LEVEL_BASE+layout->compressed) && out==EE_BYTES(((u32)layout->headerPage<<12)+0x340000));
  assert(EE_WORD(SKIN_CALL)==SKIN_ORIGINAL);
  ++calls;
  if (layout == skinMapFor(44)) level("48.wad",out,RAW_BYTES);
  return decodeSize;
}
static void reset(void) {
  assert(!opened);
  level("level44.0.wad",EE_BYTES(SKIN_LEVEL_BASE),0xe44000);
  memset(gsram,0xcc,sizeof(gsram));
  EE_WORD(0x25b94c)=0x550000;
  EE_WORD(0x24145c)=44;
  EE_WORD(0x240414)=SKIN_WORLD_BASE;
  EE_WORD(0x1fc5f0)=0x300000;
  EE_WORD(0x240470)=EE_WORD(0x240474)=0x372f00;
  ready=1;
  failOpen=waited=transfers=calls=0;
  fileSize=readSize=sizeof(file);
  decodeSize=RAW_BYTES;
}
static void stage(void) {
  skinStage(EE_BYTES(SKIN_LEVEL_BASE),EE_BYTES(SKIN_WORLD_BASE),1);
  assert(!opened);
}
static void install(int expected) {
  u8 *raw=EE_BYTES(0x890000);
  u8 *head=EE_BYTES(0x550000);
  int ok=expected==SKIN_INSTALLED;
  assert(skinLoad.state==SKIN_ARMED);
  memcpy(EE_BYTES(0x3bc400),EE_BYTES(SKIN_LEVEL_BASE+0x17a7c8),0x183670);
  assert(EE_WORD(SKIN_CALL)==(0x0c000000u | ((u32)(uintptr_t)skinDecompress>>2)));
  // Project host function pointer onto a representative EE JAL for unhook validation.
  EE_WORD(SKIN_CALL)=0x0c03715a;
  memcpy(head,EE_BYTES(SKIN_LEVEL_BASE+0x2fde40),HEADER_BYTES);
  assert(skinDecompress(EE_BYTES(SKIN_LEVEL_BASE+layout->compressed),raw)==
         (int)(decodeSize+(ok?FILE_BYTES:0)));
  assert(!opened && calls==1 && skinLoad.state==(u32)expected);
  assert(transfers==(ok?4:0) && waited==transfers);
  assert(EE_WORD(0x550000+0xa80)==0xf27880);
  if(ok) {
    assert(!memcmp(raw+RAW_BYTES,file,MODEL_BYTES));
    assert(!memcmp(raw+RAW_BYTES+MODEL_BYTES,file+MODEL_BYTES,MIP_BYTES));
    assert(!memcmp(gsram+0x373000,file+MODEL_BYTES+MIP_BYTES,4096));
    assert(skinLoad.end==0x1b77f40 && skinLoad.model==0x1b4a100);
  }
  u8 *baseline=malloc(RAW_BYTES);
  assert(baseline);
  level("48.wad",baseline,RAW_BYTES);
  assert(gsram[0x329000]==0xcc);
  assert(!memcmp(raw,baseline,RAW_BYTES));
  free(baseline);
}
#include "flow.h"
#include "maps.h"
int main(int argc,char **argv) {
  assert(argc==5 || argc==6);
  folder=argv[1]; load(argv[2],file,sizeof(file));
  assert(skinChoice==0 && !haveSettings);
  reset(); stage(); assert(skinLoad.state==SKIN_IDLE && !fileOpens);
  haveSettings=1;
  reset(); ready=0; stage(); assert(skinLoad.state==SKIN_NO_RPC);
  ready=1; failOpen=1; stage(); assert(skinLoad.state==SKIN_NO_FILE);
  failOpen=0; fileSize--; stage(); assert(skinLoad.state==SKIN_NO_FILE);
  fileSize+=2; stage(); assert(skinLoad.state==SKIN_NO_FILE);
  assert(EE_WORD(SKIN_STAGED_CALL)==SKIN_ORIGINAL);
  reset(); EE_WORD(SKIN_STAGED_CALL)^=1; stage(); assert(skinLoad.state==SKIN_LAYOUT);
  reset(); EE_WORD(SKIN_LEVEL_BASE+0x2fde40)^=1; stage(); assert(skinLoad.state==SKIN_LAYOUT);
  reset(); stage(); readSize--; install(SKIN_IO_ERROR);
  reset(); stage(); failOpen=1; install(SKIN_IO_ERROR);
  reset(); stage(); file[123]^=1; install(SKIN_BAD_FILE); file[123]^=1;
  reset(); stage(); decodeSize-=64; install(SKIN_BAD_LAYOUT);
  reset(); stage(); EE_WORD(HEADER_PTR)=0x55c000; install(SKIN_BAD_LAYOUT);
  reset(); stage(); EE_WORD(0x240414)=0; install(SKIN_BAD_LAYOUT);
  reset(); stage(); EE_WORD(0x1fc5f0)=0x3fffff; install(SKIN_BAD_LAYOUT);
  reset(); stage(); install(SKIN_INSTALLED);
  reset(); useHost=1; stage(); install(SKIN_INSTALLED);
  checkFlow(argv[3],argv[4]);
  if (argc==6) { load(argv[2],file,sizeof(file)); checkMaps(argv[5]); }
  puts("PASS: staged overlay, fallback cases, repeated USB and host installs, model, mips and GS pages");
}
