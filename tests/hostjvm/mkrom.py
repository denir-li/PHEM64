# Builds a tiny, wholly original 512K ROM image (no Palm code) which exercises
# the CPU core and the HostControl calls HostFS.prc relies on.
# 產生一個完全自製的 512K 小型 ROM 映像檔（不含任何 Palm 程式碼），用來測試 CPU 核心與 HostFS.prc
# 所依賴的 HostControl 呼叫。
import struct,sys
D=sys.argv[1]; B=0x10C00000
code=bytearray(); labels={}; fix=[]; strs={}; sfix=[]
def w(*v):
    for x in v: code.extend(struct.pack('>H',x&0xffff))
def l(x): code.extend(struct.pack('>I',x&0xffffffff))
def lab(n): labels[n]=len(code)
def br(op,n): w(op); fix.append((len(code),n)); w(0)
def S(s): w(0x4879); sfix.append((len(code),s)); l(0)      # pea string
def imm(x): w(0x2F3C); l(x)
def host(sel,argb): w(0x3F3C,sel,0x4E4F,0xA344); w(0x4FEF,argb+2)
def fopen(name,mode): S(mode); S(name); host(0x0308,8)
w(0x33FC,0x8600,0xFFFF,0xF100); w(0x33FC,0x1885,0xFFFF,0xF116); w(0x33FC,0x0005,0xFFFF,0xF110)
w(0x4FF9); l(0x8000); w(0x7E00)
# Minimal trap dispatcher: every OS call returns 0 (errNone); SysKernelInfo says we're the UI task.
def setl(v,a): w(0x23FC); (l(v) if not isinstance(v,str) else (cfix.append((len(code),v)),l(0))); l(a)
cfix=[]
T=0xA000; w(0x41F9); l(T); w(0x303C,1599); lab('fill'); w(0x20FC); cfix.append((len(code),'stub')); l(0); w(0x51C8); fix.append((len(code),'fill')); w(0)
setl('unimp',T+0x8A*4); setl('trap15',0xBC); w(0x33FC,1600,0,0x13E); setl(T,0x122)
setl(0xD000,0x140); w(0x33FC,4,0,0x144); setl(0xD100,0xD000+16); setl(0xD100,0xD000+8); w(0x33FC,0x70,0,0xD100)
setl('kinfo',T+0xBD*4); setl('libfind',T+0xBA*4)
w(0x41F9); l(0xD102); w(0x303C,39); lab('lf'); w(0x30FC,0x80,0x51C8); fix.append((len(code),'lf')); w(0); setl(0x70004E75,0xD180); w(0x4279); l(0xD170)
br(0x6000,'wait')
lab('unimp'); w(0x4E71); lab('stub'); w(0x7000,0x4E75)
lab('kinfo'); w(0x206F,4,0x217C); l(0x70737973); w(14,0x7000,0x4E75)
lab('libfind'); w(0x206F,8,0x30BC,1,0x7000,0x4E75)
lab('trap15'); w(0x206F,2,0x3218,0x2F48,2,0x0C41,0xA0BD,0x660A+2); w(0x206F,6,0x217C); l(0x70737973); w(14); w(0x7000,0x4E73)
struct.pack_into('>H',code,labels['trap15']+14,0x6610); 
w(0x0C41,0xA0BA,0x6608); w(0x206F,10,0x30BC,1); w(0x7000,0x4E73)     # SysLibFind -> refNum 1
lab('wait'); w(0x5287); fopen(D+'/trigger','r'); w(0xB0FC,0); br(0x6700,'wait')
w(0x2F08); host(0x0301,4)                                   # fclose(trigger)
fopen(D+'/out.txt','w'); w(0x2648)                          # a3=out
imm(1); host(0x0A01,4); w(0x2848)                           # a4=HostSlotRoot(1)
w(0x2F0B,0x2F0C); host(0x030D if 0 else FPUTS if 0 else 0x030B if 0 else int(sys.argv[2],16),8)
def putc(c): w(0x2F0B); imm(c); host(int(sys.argv[3],16),8)
def puts_a0(): w(0x2F0B,0x2F08); host(int(sys.argv[2],16),8)
putc(10)
w(0x2F0C); host(0x0380,4); w(0x2A48)                        # a5=HostOpenDir(root)
lab('rd'); w(0x2F0D); host(0x0381,4); w(0xB0FC,0); br(0x6700,'rdx'); puts_a0(); putc(10); br(0x6000,'rd')
lab('rdx'); w(0x2F0D); host(int(sys.argv[4],16),4)
w(0x2F0C); host(0x0B03,4); w(0x23C0); l(0x9000)
w(0x2F0C); host(0x0B04,4); w(0x23C0); l(0x9004)
w(0x2F0B); imm(2); imm(4); w(0x4879); l(0x9000); host(int(sys.argv[5],16),16)
w(0x2F0B); host(0x0301,4)
lab('loop'); w(0x5287); w(0x23C7); l(0x9100); w(0x2007,0x0280); l(0x3FFF); br(0x6600,'loop')
fopen(D+'/tick','w'); w(0x2648,0x2F0B); imm(1); imm(4); w(0x4879); l(0x9100); host(int(sys.argv[5],16),16); w(0x2F0B); host(0x0301,4)
br(0x6000,'loop')
CO=0x4000
for p,n in fix: struct.pack_into('>h',code,p,labels[n]-p)
st=bytearray()
for p,s in sfix:
    if s not in strs: strs[s]=len(st); st+=s.encode()+b'\0'
    struct.pack_into('>I',code,p,B+0x6000+strs[s])
for p_,n in cfix: struct.pack_into('>I',code,p_,B+CO+labels[n])
rom=bytearray(b'\xff'*0x80000)
h=struct.pack('>IIIHH',0x8000,B+CO,0xFEEDBEEF,3,0x20)+b'TESTROM'.ljust(32,b'\0')+b'Palm Computing'.ljust(32,b'\0')+struct.pack('>HIHIIIII',1,0,0,0,0,0,0,0x10C08000&0xffffffff)
h=h.ljust(0x100,b'\0')
def crc(b,c=0):
    for x in b:
        c^=x<<8
        for _ in range(8): c=((c<<1)^0x1021)&0xffff if c&0x8000 else (c<<1)&0xffff
    return c
CV=12+4+64+2+4+2+4+4*4+4; h=bytearray(h.ljust(0x200,b'\xff')); struct.pack_into('>I',h,CV-4,0x200); struct.pack_into('>H',h,CV,crc(h[CV+2:],crc(h[:CV])))
for o in (0,0x8000): rom[o:o+len(h)]=h
rom[CO:CO+len(code)]=code; rom[0x6000:0x6000+len(st)]=st
open(D+'/test.rom','wb').write(rom); print('code',len(code))
