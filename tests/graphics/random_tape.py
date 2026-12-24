#!/usr/bin/env python3
"""Makes a tape of random graphics commands. The same seed always gives the same tape.

usage: random_tape.py [--races] [--words] SEED TAPE [FIELDS]

Without --races it goes through every format, blend, test, wrap mode, primitive and transfer. With it,
each step draws much into one place and at once uses that place in another way: as a texture, for an
upload, for a copy, or as a picture with another width. A renderer that works on several things at a
time and forgets to wait gets those wrong. With --words, half of the uploads come word by word through register
HWREG: complete, broken off, with other registers in between, or longer than they should be. Compare `bcsx2 play --sums TAPE` with `--simple`.
"""
import random,struct,sys
races='--races' in sys.argv
words='--words' in sys.argv
args=[a for a in sys.argv[1:] if not a.startswith('--')]
if len(args)<2: sys.exit(__doc__)
seed=int(args[0]); out=args[1]; fields=int(args[2]) if len(args)>2 else 3 if races else 6
R=random.Random(seed); d=bytearray(b'GSTAPE1\n')
q=lambda *v:b''.join(struct.pack('<Q',x&(2**64-1)) for x in v); w=lambda *v:b''.join(struct.pack('<I',x&0xffffffff) for x in v)
d+=q(*[0]*16)+q(*[0]*128)+q(0x551b4000,0xff00,0,0)+b'\0'*1024+w(0xffffffff,0xffffffff)
for _ in range(3): d+=w(0,1,0,0,1,0)+q(0)
d+=w(0x3f800000,0)
for _ in range(4): d+=w(0,0,0,0,0,0,0,0,0,0x3f800000)
d+=w(3,0,0,0,0,0,0,0,0,0,0)+q(0)
mem=bytearray(R.randbytes(4194304)); 
# parts with even areas, so that tests pass and fail both
for i in range(0,4194304,8192):
    k=R.randrange(4)
    if k==0: mem[i:i+8192]=bytes(8192)
    if k==1: mem[i:i+8192]=R.randbytes(4)*2048
d+=mem
cur=[]; OF=[(0,0),(0,0)]
def flush():
    global cur
    while cur:
        c=cur[:1000]; cur=cur[1000:]
        body=q(len(c)|1<<15|1<<60,14)+b''.join(q(v,r) for r,v in c)
        d.extend(b'\1\3'+w(len(body)//16)+body)
def S(r,v): cur.append((r,v&(2**64-1)))
C=R.choice
FR=[0,0,0,1,2,2,10,0x30,0x31,0x32,0x3a]; ZP=[0,0,1,2,10]; TP=[0,0,1,2,10,0x13,0x13,0x14,0x14,0x1b,0x24,0x2c,0x30,0x31,0x32,0x3a]
bpp={0:32,1:24,2:16,10:16,0x13:8,0x14:4,0x1b:8,0x24:4,0x2c:4,0x30:32,0x31:24,0x32:16,0x3a:16}
f32=lambda x:struct.unpack('<I',struct.pack('<f',x))[0]
def state(c):
    bw=C([1,2,4,8,10]); S(0x4c+c,R.randrange(300)|bw<<16|C(FR)<<24|C([0,0,0,0xff000000,0xffffff,R.getrandbits(32)])<<32)
    S(0x4e+c,R.randrange(512)|C(ZP)<<24|C([0,0,0,1])<<32); OF[c]=(C([0,0x6000,0x7008]),C([0,0x6000,0x7008])); S(0x18+c,OF[c][0]|OF[c][1]<<32)
    a,b=sorted(R.randrange(64*bw) for _ in 'ab'); e,f=sorted(R.randrange(512) for _ in 'ab'); a//=2; e//=2
    S(0x40+c,(C([0,a])|C([64*bw-1,b])<<16|C([0,e])<<32|C([511,f])<<48))
    S(0x47+c,C([0,1|R.randrange(8)<<1|C([0,1,127,128,255,R.getrandbits(8)])<<4|R.randrange(4)<<12])|C([0,0,0,1|R.randrange(2)<<1])<<14|C([1,1,1,0])<<16|C([1,2,2,3,0,1])<<17)
    S(0x42+c,C([0x44,0x44,0x48,0x68,R.getrandbits(8)])|C([0,128,R.getrandbits(8)])<<32)
    S(0x4a+c,C([0,0,1])); t=C(TP); tw,th=R.randrange(3,10),R.randrange(3,10); cp=C([0,2,10])
    csm=C([0,0,0,1]); cp=2 if csm else cp
    S(0x06+c,R.randrange(16384)|C([1,2,4,8,16])<<14|t<<20|tw<<26|th<<30|R.randrange(2)<<34|R.randrange(4)<<35|R.randrange(16384)<<37|cp<<51|csm<<55|(0 if csm else R.randrange(32 if cp else 16) if bpp[t]==4 else 0)<<56|C([1,1,1,2,3,4,5,0])<<61)
    S(0x08+c,R.randrange(4)|R.randrange(4)<<2|R.randrange(1024)<<4|R.randrange(1024)<<14|R.randrange(1024)<<24|R.randrange(1024)<<34)
    S(0x14+c,R.randrange(2)|R.randrange(7)<<2|R.randrange(2)<<5|R.randrange(6)<<6|C([0,0,1])<<9|R.randrange(4)<<19|C([0,0,R.getrandbits(12)])<<32)
    S(0x34+c,R.getrandbits(60)); S(0x36+c,R.getrandbits(60))
def common():
    S(0x1c,R.getrandbits(22)); S(0x3b,R.getrandbits(8)|R.randrange(2)<<15|R.getrandbits(8)<<32); S(0x3d,R.getrandbits(24))
    S(0x44,R.getrandbits(64)); S(0x45,R.randrange(2)); S(0x46,C([1,1,0])); S(0x49,C([0,0,1])); S(0x1a,C([1,1,1,0])); S(0x1b,R.getrandbits(11)&~7); S(0x22,C([0]*8+[2,3]))
def vert(fst,x,y,big=0):
    S(1,R.getrandbits(32)|f32(C([1.0,1.0,0.5,2.0,R.uniform(.1,4)]))<<32)
    if fst: S(3,R.randrange(8192)|R.randrange(8192)<<16)
    else: S(2,f32(R.uniform(-2,3))|f32(R.uniform(-2,3))<<32)
    z=C([0,5,0xffff,0x8000,0xffffff,0xffffffff,R.getrandbits(32),R.getrandbits(24),R.getrandbits(16)])
    S(*C([(5,x|y<<16|z<<32),(4,x|y<<16|(z&0xffffff)<<32|R.getrandbits(8)<<56),(5,x|y<<16|z<<32)]+([(0xd,x|y<<16|z<<32)] if big else [])))
def draw():
    p=R.randrange(7); fst=R.randrange(2); ctx=R.randrange(2); S(0,p|C([0,1])<<3|C([0,1,1])<<4|C([0,0,1])<<5|C([0,1])<<6|C([0]*5+[1])<<7|fst<<8|ctx<<9)
    ox,oy=OF[ctx]; size=C([40,300,300,1000,3000]); cx,cy=R.randrange(5000)-200,R.randrange(4000)-200
    for _ in range(C([3,6,6,12])):
        vert(fst,(ox+cx+R.randrange(size))&0xffff,(oy+cy+R.randrange(size))&0xffff,1)
def by_word(bits):
    n=(bits+63)//64; kind=R.randrange(5)
    if kind==0: n=R.randrange(n+1)
    if kind==1: n+=R.randrange(1,40)
    for i in range(min(n,3000)):
        S(0x54,R.getrandbits(64))
        if kind==2 and R.randrange(20)==0: S(*C([(0x3f,0),(0x3d,R.getrandbits(24)),(0x46,1)]))
    if kind==3: draw()
def move():
    s=C(TP); same=[k for k in bpp if bpp[k]==bpp[s]]; t=C(same); W=C([8,16,32,33,64,128,R.randrange(1,200)]); H=R.randrange(1,40); way=C([0,0,0,2])
    if way==0: s=t
    S(0x50,R.randrange(16384)|C([1,2,8,16])<<16|s<<24|R.randrange(16384)<<32|C([1,2,8,16])<<48|t<<56)
    S(0x51,C([0,8,R.randrange(2048)])|C([0,R.randrange(2048)])<<16|C([0,8,16,R.randrange(2048)])<<32|C([0,4,R.randrange(2048)])<<48|R.randrange(4)<<59); S(0x52,W|H<<32); S(0x53,way)
    if way==0:
        if words and R.randrange(2): by_word(W*H*bpp[t]); return
        flush(); n=(W*H*bpp[t]+127)//128; data=R.randbytes(n*16)
        while n:
            k=min(n,C([n,n,1,3,17])); d.extend(b'\1\3'+w(k+1)+q(k|1<<15|2<<58,0)+data[:k*16]); data=data[k*16:]; n-=k
def everything():
    for f in range(fields):
        for _ in range(12):
            common(); state(0); state(1)
            for _ in range(R.randrange(1,8)):
                if R.randrange(4)==0: move()
                draw()
                if R.randrange(3)==0: state(R.randrange(2))
        flush(); d.extend(b'\3'+w(f))

def many_uses():
    # Five areas of 64 pages. Each step draws much into one, and the next step uses that at once in another way.
    def target(c,area,psm,bw,z,h):
        S(0x4c+c,area*64|bw<<16|psm<<24); S(0x4e+c,(z*64)|0<<24|(0 if z!=area else 1)<<32); S(0x18+c,0)
        S(0x40+c,(bw*64-1)<<16|(h-1)<<48); S(0x47+c,(1<<16|C([1,2])<<17) if z!=area else 0); S(0x42+c,C([0x44,0x48,0x68])|R.randrange(255)<<32); S(0x4a+c,0)
    def tex(c,area,psm,bw,tw,th,cl=0):
        S(0x06+c,area*64*32|bw<<14|psm<<20|tw<<26|th<<30|1<<34|R.randrange(4)<<35|cl*64*32<<37|0<<51|1<<61); S(0x08+c,R.randrange(2)|R.randrange(2)<<2); S(0x14+c,C([0,0x60]))
    def big(n,textured,W,H,same=0):
        for _ in range(n):
            S(0,6|(0x110 if textured else 0)|(0 if same else C([0,0x40]))); x,y=R.randrange(W//2),R.randrange(H//2)
            S(1,R.getrandbits(32)|0x3f800000<<32); S(3,0); S(5,x*16|y*16<<16|R.getrandbits(30)<<32); S(1,R.getrandbits(32)|0x3f800000<<32); S(3,R.randrange(256)*16|R.randrange(256)*16<<16); S(5,(x+W//2)*16|(y+H//2)*16<<16|R.getrandbits(30)<<32)
    def up(area,psm,bw,W,H,same=0):
        S(0x50,(area*64*32)<<32|bw<<48|psm<<56); S(0x51,0 if same else C([0,16])<<32|C([0,8])<<48); S(0x52,W|H<<32); S(0x53,0)
        if words and R.randrange(2): by_word(W*H*bpp[psm]); return
        flush()
        n=(W*H*bpp[psm]+127)//128; d.extend(b'\1\3'+w(n+1)+q(n|1<<15|2<<58,0)+R.randbytes(n*16))
    for f in range(fields):
        S(0x1a,1); S(0x46,1); S(0x45,0); S(0x49,0); S(0x22,0); S(0x3b,0x80|0x40<<32); last=0
        for _ in range(14):
            a=C([x for x in range(5) if x!=last]); z=C([x for x in range(8) if x not in(a,last)]); psm=C([0,1,2,10]); bw=C([4,8]); h=256
            target(0,a,psm,bw,z,h); big(30,0,bw*64,h)
            k=R.randrange(6)
            if k==0: b=C([x for x in range(8) if x not in(a,z)]); target(0,b,C([0,2]),4,C([x for x in range(8) if x not in(a,b)]),256); tex(0,a,psm,bw,8,8); big(3,1,256,256)  # what was just drawn, as a texture
            if k==1: b=C([x for x in range(8) if x not in(a,z)]); tex(0,b,0x13,4,8,8,C([x for x in range(8) if x not in(a,b,z)])); big(20,1,bw*64,h); [(up(b,0x13,4,128,64,1), big(20,1,bw*64,h,1)) for _ in range(4)]  # new texels while the old are in use, over and over
            if k==2: target(0,a,psm,12-bw,z,h); big(3,0,(12-bw)*64,h)  # the same memory with another width
            if k==3: up(a,psm,bw,64,64); big(2,0,bw*64,h)  # an upload over the picture
            if k==4: S(0x50,a*64*32|bw<<16|psm<<24|(z*64*32)<<32|bw<<48|psm<<56); S(0x51,0); S(0x52,128|64<<32); S(0x53,2)  # a copy of it
            if k==5:  # small textures of 8 and 4 bits whose buffer is narrower than a page, again and again while they are in use
                b,c=R.sample([x for x in range(8) if x not in(a,z)],2); p,W,H,B=C([(0x13,64,64,1),(0x13,128,64,1),(0x13,32,32,1),(0x14,64,64,1),(0x14,128,128,1),(0x14,128,64,3),(0x13,256,64,1),(0x13,64,128,1),(0,64,32,1),(2,128,64,1)])
                n=lambda v:v.bit_length()-1; tex(0,b,p,B,n(W),n(H),c); big(12,1,bw*64,h); [(up(b,p,B,W,H,1), big(12,1,bw*64,h,1)) for _ in range(5)]
            last=a
        flush(); d.extend(b'\3'+w(f))

(many_uses if races else everything)()
open(out,'wb').write(d)
