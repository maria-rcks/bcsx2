#!/usr/bin/env python3
"""Pictures that are used again: copied, mirrored, stretched, as a palette, by a single channel, blurred.

usage: reuse_tape.py TAPE                 makes the tape, from shapes that are made up here
       reuse_tape.py --check 1=A.png 2=B.png 3=C.png

Each panel shows a scene that was drawn into another buffer first and then used as a texture. Next to it is
the same scene drawn at once. --check compares both in the pictures of `bcsx2 play --card --scale N --png`
(field 2), by the scale of each. Some have to be the same at every scale. The others can't be, but a
higher scale has to bring them closer, and no texel from outside the scene may show, which is magenta.
"""
import struct,sys,zlib
W,H=128,96
# name, whether both have to be the same, whether anything from outside would be plain to see
CASES=[('copy by a rectangle',1,1),('copy by two triangles',1,1),('mirror',0,1),('half size, then stretched',0,0),('126 pixels for 128 texels',0,1),
       ('palette from a picture',1,0),('single channel',1,0),('on a slanted wall',0,0),('blur by one pixel',1,0),('copy inside graphics memory',1,1)]
def place(n): return n%5*W,8+n//5*(H+8)

def check(args):
    def load(path):
        b=open(path,'rb').read(); i=8; data=b''
        while i<len(b):
            n,kind=struct.unpack('>I4s',b[i:i+8])
            if kind==b'IHDR': w,h=struct.unpack('>II',b[i+8:i+16])
            if kind==b'IDAT': data+=b[i+8:i+8+n]
            i+=n+12
        raw=zlib.decompress(data); return w,h,[raw[y*(w*4+1)+1:(y+1)*(w*4+1)] for y in range(h)]
    bad=0; before={}
    for scale,path in sorted((int(a.split('=')[0]),a.split('=')[1]) for a in args):
        w,h,rows=load(path)
        if (w,h)!=(640*scale,448*scale): sys.exit(f'{path} is {w}x{h}')
        def panel(n):
            x,y=place(n); x*=scale; y*=scale
            return [[rows[y+j][(x+i)*4:(x+i)*4+3] for i in range(W*scale)] for j in range(H*scale)]
        for k,(name,same,border) in enumerate(CASES):
            a,b=panel(k*2),panel(k*2+1)
            if name.startswith('blur'):  # the scene, half of it moved one of the console's pixels to the right
                c=b; b=[[bytes((((c[j][i-scale][m]-c[j][i][m])*64>>7)+c[j][i][m]) for m in range(3)) if i>=scale else c[j][i] for i in range(W*scale)] for j in range(H*scale)]
            off=sum(abs(p[m]-q[m]) for r,s in zip(a,b) for p,q in zip(r,s) if p!=q for m in range(3))/(W*H*scale*scale*3)
            out=sum(p[0]>200 and p[1]<60 and p[2]>200 for r in a for p in r) if border else 0
            wrong=out>0 or (same and off>0) or (not same and scale>1 and off>=before[k])
            before.setdefault(k,off); bad+=wrong
            print(f"{'WRONG' if wrong else 'ok   '} {scale}x {name}: {off:.3f} away{f', {out} pixels from outside' if out else ''}")
    sys.exit(bad>0)
if len(sys.argv)<2: sys.exit(__doc__)
if sys.argv[1]=='--check': check(sys.argv[2:])

d=bytearray(b'GSTAPE1\n')
q=lambda *v:b''.join(struct.pack('<Q',x&(2**64-1)) for x in v); w=lambda *v:b''.join(struct.pack('<I',x&0xffffffff) for x in v)
d+=q(*[0]*16)+q(*[0]*128)+q(0x551b4000,0xff00,0,0)+b'\0'*1024+w(0xffffffff,0xffffffff)
for _ in range(3): d+=w(0,1,0,0,1,0)+q(0)
d+=w(0x3f800000,0)
for _ in range(4): d+=w(0,0,0,0,0,0,0,0,0,0x3f800000)
d+=w(3,0,0,0,0,0,0,0,0,0,0)+q(0)+bytes(4194304)
cur=[]
def flush():
    global cur
    while cur:
        c=cur[:1000]; cur=cur[1000:]; body=q(len(c)|1<<15|1<<60,14)+b''.join(q(v,r) for r,v in c)
        d.extend(b'\1\3'+w(len(body)//16)+body)
def S(r,v): cur.append((r,v&(2**64-1)))
def display(a,v): d.extend(b'\2'+struct.pack('<IQ',a,v))
def target(page,wide,right,bottom,left=0,top=0):
    S(0x4c,page|wide<<16); S(0x4e,300|1<<32); S(0x40,left|right<<16|top<<32|bottom<<48); S(0x18,0x400|0x400<<32); S(0x47,1<<16|1<<17)
def at(x,y): S(5,round(x*16)+0x400|round(y*16)+0x400<<16)
def color(r,g,b,a=128): S(1,r|g<<8|b<<16|a<<24|0x3f800000<<32)
def rect(x,y,x1,y1,c): S(0,6); color(*c); at(x,y); at(x1,y1)
SHAPES=[((0,0),(128,0),(0,96),(30,60,90)),((128,0),(128,96),(0,96),(70,40,60)),((6,90),(40,8),(52,88),(220,180,40)),((60,20),(118,30),(70,41),(40,200,120)),
        ((58,84),(124,50),(126,56),(240,240,230)),((14,14),(122,80),(123,83),(20,20,30)),((84,8),(92,7),(70,90),(200,70,40)),((96,60),(120,88),(90,86),(60,120,220))]
def scene(X,Y,f=lambda x,y:(x,y),gray=False):
    S(0,3|8)
    for a,b,c,col in SHAPES:
        for k,p in enumerate((a,b,c)):
            r,g,u=[min(255,v+k*12) for v in col]; color(*((r,r,r) if gray else (r,g,u)),r); x,y=f(*p); at(X+x,Y+y)
def texture(page,wide,psm,tw,th,cl=0,smooth=False,mode=1):
    S(0x3f,0); S(6,page*32|wide<<14|psm<<20|tw<<26|th<<30|1<<34|mode<<35|cl*32<<37|1<<61); S(8,5); S(0x14,0x60 if smooth else 0)
def upload(page,wide,psm,W,H,data):
    S(0x50,page*32<<32|wide<<48|psm<<56); S(0x51,0); S(0x52,W|H<<32); S(0x53,0); flush(); n=len(data)//16; d.extend(b'\1\3'+w(n+1)+q(n|1<<15|2<<58,0)+data)
def corner(u,v,x,y): S(3,round(u*16)|round(v*16)<<16); at(x,y)
def quad(X,Y,W,H,u,v,uw,vh,blend=0):
    S(0,4|16|256|blend); color(128,128,128)
    for i,j in ((0,0),(1,0),(0,1),(1,1)): corner(u+i*uw,v+j*vh,X+i*W,Y+j*H)
def sprite(X,Y,W,H,u,v,uw,vh,blend=0): S(0,6|16|256|blend); color(128,128,128); corner(u,v,X,Y); corner(u+uw,v+vh,X+W,Y+H)
SCREEN,A,HALF,B,PAL,INDEX,GRAY=0,160,180,190,200,210,220
swapped=lambda i:(i&0xe7)|(i&8)<<1|(i&16)>>1
ramp=[0]*256
for i in range(256): ramp[swapped(i)]=i*0x10101|0x80000000
colors=[(k*16,255-k*13,(k*37)%256) for k in range(16)]
def panel(n):
    x,y=place(n); target(SCREEN,10,x+W-1,y+H-1,x,y); return x,y
for field in range(2):
    display(0x0000,1|0x20|0x40|0xff<<8); display(0x0020,0); display(0x0070,SCREEN//32|10<<9); display(0x0080,0x27c|50<<12|3<<23|2559<<32|447<<44)
    S(0x1a,1); S(0x46,1); S(0x45,0); S(0x49,0); S(0x22,0); S(0x3b,0x80|0x80<<32); S(0x4a,0); S(0x42,0x44)
    target(SCREEN,10,639,447); rect(0,0,640,448,(0,0,0))
    # The scene in the middle of a larger buffer, with magenta around it.
    target(A,4,255,127); rect(0,0,256,128,(255,0,255)); target(A,4,143,111,16,16); scene(16,16)
    x,y=panel(0); texture(A,4,0,8,7); sprite(x,y,W,H,16.5,16.5,W,H); x,y=panel(1); scene(x,y)
    x,y=panel(2); texture(A,4,0,8,7); quad(x,y,W,H,16.5,16.5,W,H); x,y=panel(3); scene(x,y)
    x,y=panel(4); texture(A,4,0,8,7); sprite(x,y,W,H,143.5,16.5,-W,H); x,y=panel(5); scene(x,y,lambda a,b:(127-a,b))
    target(HALF,2,63,47); texture(A,4,0,8,7,smooth=True); sprite(0,0,64,48,17,17,128,96)
    x,y=panel(6); texture(HALF,2,0,6,6,smooth=True); sprite(x,y,W,H,0.5,0.5,64,48); x,y=panel(7); scene(x,y)
    x,y=panel(8); texture(A,4,0,8,7); quad(x,y,126,H,16.5,16.5,128,H); x,y=panel(9); scene(x,y,lambda a,b:(a*126/128,b)); rect(x+126,y,x+128,y+H,(0,0,0))
    # A palette of 16 colors in patches of 4 by 4, drawn and uploaded.
    target(PAL,1,15,15)
    for k,c in enumerate(colors): rect(k%4*4,k//4*4,k%4*4+4,k//4*4+4,c)
    if field==0:
        upload(PAL+1,1,0,16,16,b''.join(struct.pack('<I',colors[p//16//4*4+p%16//4][0]|colors[p//16//4*4+p%16//4][1]<<8|colors[p//16//4*4+p%16//4][2]<<16|128<<24) for p in range(256)))
        upload(INDEX,2,0x13,128,64,bytes((i*2+j*3)&255 for j in range(64) for i in range(128))); upload(GRAY,1,0,16,16,b''.join(struct.pack('<I',v) for v in ramp))
    for n,p in ((10,PAL),(11,PAL+1)): x,y=panel(n); texture(INDEX,2,0x13,7,6,p); sprite(x,y,W,H,0.25,0.25,W/2,H/2)
    # The alpha of the scene, which is its red, through a palette of grays.
    x,y=panel(12); texture(A,4,0x1b,8,7,GRAY); sprite(x,y,W,H,16.5,16.5,W,H); x,y=panel(13); scene(x,y,gray=True)
    wall=lambda a,b:(18+a*.8-b*.15,4+a*.18+b*.7); x,y=panel(14); texture(A,4,0,8,7); S(0,4|16|256); color(128,128,128)
    for i,j in ((0,0),(W,0),(0,H),(W,H)): corner(16.5+i,16.5+j,x+wall(i,j)[0],y+wall(i,j)[1])
    x,y=panel(15); scene(x,y,wall)
    x,y=panel(16); texture(A,4,0,8,7); sprite(x,y,W,H,16.5,16.5,W,H); S(0x42,0x64|64<<32); sprite(x+1,y,W-1,H,16.5,16.5,W-1,H,64); S(0x42,0x44)
    x,y=panel(17); scene(x,y)
    S(0x50,A*32|4<<16|(B*32)<<32|2<<48); S(0x51,16|16<<16); S(0x52,W|H<<32); S(0x53,2)
    x,y=panel(18); texture(B,2,0,7,7); sprite(x,y,W,H,0.5,0.5,W,H); x,y=panel(19); scene(x,y); flush(); d.extend(b'\3'+w(field))
open(sys.argv[1],'wb').write(d)
