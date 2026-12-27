"""Generate the stock NTSC profiles from the supplied disc. Write no game data."""
import sys,struct as s,zlib
from pathlib import Path

def u(data,i):
    return s.unpack_from('<I',data,i)[0]

def profile(read,level):
    toc=s.unpack('<12I',read(0x2ab800+(level-40)*0x3000,48))
    assert toc[0]==96 and toc[2]==level
    start=(toc[1]+toc[4])*2048
    world=0x1e94000-((toc[9]+1)//2)*4096
    stage=world-((toc[5]+1)//2)*4096
    wad=s.unpack('<20I',read(start,80))
    h=read(start+wad[2],wad[3])
    a=s.unpack_from('<48I',h)
    p=128
    for i in range(7):
        base,n,_,_=s.unpack('<4I',read(start+p,16))
        p+=16
        if i!=6:p+=n
    assert p+n<=wad[2]
    code=read(start+p,n)
    # Locate the stock decompression call and validate its context, the
    # registration routine and the Robo-to-Ratchet animation sharing call.
    call,=[i for i in range(4,n-8,4) if u(code,i-4)==0x0260282d and
           u(code,i+4)==0x00902021 and u(code,i)>>26==3]
    def jal(offset):
        v=u(code,offset)
        assert v>>26==3
        result=(v&0x3ffffff)*4
        assert base<=result<base+n
        return result
    share_sig=s.pack('<II',0x240418cb,0xffbf0000)
    assert code.count(share_sig)==1
    share=jal(code.index(share_sig)+8)
    assert u(code,code.index(share_sig)+12)==0x2405171c
    # In each retail build the three class install sites target this function.
    reg=call-0x4030
    assert u(code,reg)==0x27bdfff0 and u(code,reg+32)==0x0200202d
    assert code.count(s.pack('<I',0xc000000+(base+reg)//4))==3
    def delta(addr,ref):
        v=u(code,call+addr-0x464828)
        assert v>>16==ref>>16
        return v-ref
    tables=delta(0x460888,0x2484de00)
    counts=delta(0x460854,0x8c6385c0)
    header=delta(0x46476c,0x2451b940)
    assert u(code,call-0xcc)==0x3c020026 and u(code,call-0x94)==0x8e100410
    assert counts==delta(0x46498c,0xaf85048c)
    assert header==delta(0x464998,0x8c47b96c)
    for addr,ref in [(0x460878,0x24a5e670),(0x4607a4,0x24841a70),
                     (0x46089c,0x244212f0),(0x46499c,0x24660af0)]:
        assert tables==delta(addr,ref)
    assert u(code,share-base+20)==0x2484e850+tables
    assert u(code,share-base+24)==0x24a5de00+tables
    # The last four overlays also move the tables by a full 64 KiB.
    # Validate every paired LUI before encoding the signed word displacement.
    bank=delta(0x460874,0x3c040027)
    for addr,ref in [(0x460798,0x3c030027),(0x46079c,0x3c040027),
                     (0x460858,0x3c020027),(0x460864,0x3c050027),
                     (0x460894,0x3c020027),(0x464994,0x3c030027)]:
        assert delta(addr,ref)==bank
    assert u(code,share-base+12)==0x3c040027+bank
    assert u(code,share-base+16)==0x3c050027+bank
    tables += bank*65536
    assert tables%4==0 and -32768<=tables//4<32768
    rows=[s.unpack_from('<II8x16s',h,a[7]+32*j) for j in range(a[6])]
    models=sum(bool(r) for r,k,m in rows)
    robo,=[m[:2] for r,k,m in rows if k==0x18cb and r]
    assert robo[1]==robo[0]+1 and robo[1]<a[14]
    for t in robo:assert s.unpack_from('<3H',h,a[15]+16*t+4)==(128,128,3)
    gs=0
    for j in range(a[0]):
        fmt,x,y,addr=s.unpack_from('<IHHI',h,a[1]+16*j)
        assert addr==gs
        gs+={0:1024,2:512,19:max(x*y,256)}[fmt]
    assert a[15]+16*a[14]<=len(h) and a[24]<a[31]
    assert models+44<=239 and a[14]+4<=255
    # The level installer forms the header address with lui + signed addiu,
    # then masks down to 4 KiB. The two frame buffers and work area follow.
    init,=[i for i in range(4,n-28,4) if u(code,i)==0x3c02ffff and
           u(code,i-4)>>16==0x3c04 and u(code,i+12)==0x3442f000 and
           u(code,i+16)>>16==0x2484 and u(code,i+24)==0x00822024]
    page=((u(code,init-4)&65535)*65536+s.unpack_from('<h',code,init+16)[0])>>12
    output=(page<<12)+2*0x120000+0x100000
    assert base+n<=page<<12 and stage>output and a[31]%64==0
    assert output+a[31]+187968+164800<=world
    return [stage,world,base+call,stage+p+call,jal(call),base+reg,share,
            wad[2],zlib.crc32(h),wad[18],a[31],gs,wad[3],models,a[14],
            robo[0],tables//4,counts,header,page]

def generate(iso):
    with open(iso,'rb') as f:
        def read(offset,size):
            f.seek(offset)
            return f.read(size)
        return ''.join('  { '+', '.join(hex(v) for v in profile(read,i))+' }, /* '+str(i)+' */\n' for i in range(40,50))

if __name__=='__main__':
    Path(sys.argv[2]).write_text(generate(sys.argv[1]))
