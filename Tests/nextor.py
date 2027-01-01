"""Run JMFLASH.COM using SkoolKit 10.2 Z80 with mock BDOS and PSG."""
import binascii
import json
from pathlib import Path
import skoolkit.simulator
import struct
import zlib

# Enable RAM in page zero (the stock Spectrum model protects its ROM).
env = {}
exec(Path(skoolkit.simulator.__file__).read_text(encoding="utf-8").replace("> 0x3FFF", ">= 0"),env)
com = Path('work/JMFLASH.COM').read_bytes()
image = Path('work/release/MSX/JOYMEGA.JM3').read_bytes()
previous = Path('dist/1.4/MSX/JOYMEGA.JM3').read_bytes()
version = f'{image[6]}.{image[7]}'
assert version=='1.5' and previous[6:8]==bytes([1,4])

def frame(b):
    return b+struct.pack('<H',binascii.crc_hqx(b,65535))

class PSG:
    def __init__(self, mask, installed, fault):
        self.mask, self.img, self.fault = mask, installed, fault
        self.reg = 0
        self.value = 0x8f
        self.answers = []
        self.bits = ''
        self.trace = []
        self.commands = []
        self.backup = fault=='backup'
        self.previous = 0
        self.sample = 15
        self.packet = bytearray()
        self.ready_at = 0
        self.probes = []
        self.lost = 0

    def write_port(self,r,port,val,*args):
        if port%256==0xa0:
            self.reg = val
            return
        assert port%256==0xa1 and self.reg==15
        assert not ((self.value ^ val) & ~(self.mask | 64))
        change = (self.value ^ val) & self.mask
        self.value = val
        if not change:
            return
        assert bool(val&64)==(self.mask==32)
        if val&self.mask:
            self.rise=r[25]
            if self.answers:
                self.sample=self.answers.pop(0)
            return
        width=round((r[25]-self.rise)/3.579545,1)
        gap=round((self.rise-self.previous)/3.579545,1)
        self.previous=r[25]
        if self.sample!=15 or self.responding:
            self.responding=bool(self.answers)
            self.sample=15
            return
        if width>400:
            self.trace.append([])
            self.packet.clear()
            self.bits=''
        self.trace[-1].append([gap,width])
        if len(self.trace[-1])<=3:
            return
        self.bits+='1' if width>80 else '0'
        if len(self.bits)!=8:
            return
        self.packet.append(int(self.bits,2))
        self.bits=''
        cmd=self.packet[0]
        if len(self.packet)!=5+{2:16,3:128}.get(cmd,0):
            return
        assert frame(self.packet[:-2])==self.packet
        self.commands.append(cmd)
        status=0
        if self.fault=='silent':
            return
        if self.fault=='mixed' and len(self.commands)==4:
            return
        if cmd==2:
            self.backup=False
            self.dest=self.packet[3:-2]
        if cmd==3:
            i=self.packet[1]
            offset=(i&127)*128+16
            assert image[offset:offset+128]==self.packet[3:-2]
            if i>=128:
                self.probes.append(i)
                assert not hasattr(self,'dest')
                status=3
            elif offset==len(self.dest):
                self.dest+=self.packet[3:-2]
            else:
                assert offset+128==len(self.dest) and self.dest[offset:]==self.packet[3:-2]
            if (i&127)==7 and (self.fault=='silent7' or (self.fault=='lost7' and not self.lost)):
                self.lost+=1
                return
        if cmd==4:
            assert self.dest==image
            self.commit_sid=self.packet[2]
            if self.fault=='nocommit':
                return
            self.img=self.dest
            self.backup=True
            if self.fault=='wrongcrc':
                self.img[10]^=1
                return
            if self.fault=='lostcommit':
                return
            if self.fault=='late':
                self.ready_at=r[25]+3*3579545
        if cmd==1 and hasattr(self,'commit_sid'):
            assert self.packet[2]!=self.commit_sid
        if cmd==5:
            assert self.backup
            self.img=previous
            self.backup=False
        if self.fault=='mixed' and len(self.commands)==30:
            status=1
        if self.fault=='mixed' and len(self.commands)==40:
            self.packet[2]^=1
        reply=frame(b'JM\x01\x03'+self.packet[:3]+bytes([status])+self.img[6:8]+self.img[10:14]+bytes([1,self.backup]))
        if self.fault=='mixed' and len(self.commands)==12:
            reply=reply[:-1]+bytes([reply[-1]^1])
        if (self.fault=='retry' and len(self.commands)==1) or (self.fault=='commitcrc' and cmd==4):
            reply=reply[:-1]+bytes([reply[-1]^1])
        self.answers=[int(x,16) for x in reply.hex()]
        self.responding=True

    responding=False
    def read_port(self,r,port):
        assert port%256==0xa2
        if self.reg==15:
            return self.value
        assert self.reg==14
        if self.value&self.mask:
            return self.sample
        return 10 if self.answers and r[25]>=self.ready_at else 15

def test(args,rc,msg,data=image,installed=image,answer='N',fault=None,trace=False):
    m=bytearray(65536)
    m[256:256+len(com)]=com
    m[128]=len(args)
    m[129:129+len(args)]=args.encode()
    m[5]=201
    s=env['Simulator'](m,config={'fast_djnz':True,'fast_ldir':True})
    p=PSG(32 if '/P2' in args.upper() else 16,installed,fault)
    s.set_tracer(p)
    r=s.registers
    r[24]=256
    output=''
    while r[25]<250000000:
        if r[24]==5:
            assert p.value==0x8f
            de=r[4]*256+r[5]
            c=r[3]
            if c==9:
                output+=m[de:m.index(36,de)].decode()
            elif c==2:
                output+=chr(r[5])
            elif c==1:
                r[0]=ord(answer)
            elif c==0x43:
                assert m[de:m.index(0,de)]==b'JOYMEGA.JM3' and r[0]==1
                r[0],r[2]=0,5
            elif c==0x48:
                assert r[2]==5
                d=data[:r[6]*256+r[7]]
                m[de:de+len(d)]=d
                r[6],r[7]=divmod(len(d),256)
                r[0]=0
            elif c==0x45:
                assert r[2]==5
                r[0]=0
            elif c==0x62:
                break
            else:
                raise ValueError(c)
        s.opcodes[m[r[24]]]()
    else:
        raise TimeoutError((r[24],output))
    assert r[2]==rc and msg in output and p.value==0x8f,(args,output,r[2],p.value)
    if fault in ('commitcrc','lostcommit'):
        assert p.commands==[1,2]+[3]*72+[4,1,6] and 'Backup available' in output
        assert 'Verified  '+version in output and 'COMMIT unconfirmed' not in output
        assert ('ERR 2 D 10' if fault=='commitcrc' else 'ERR 1 D 15') in output
    elif fault in ('nocommit','wrongcrc'):
        assert p.commands==[1,2]+[3]*72+[4,1] and 'COMMIT unconfirmed' in output
        assert 'Verified' not in output
    elif '/test' in args.lower():
        if fault=='mixed':
            assert p.commands==[1]*77 and ' 1 1 1 1' in output,output
        else:
            assert p.commands==[1]*73
    elif '/probe' in args.lower():
        assert p.commands==[1]+[3]*len(p.probes)
        assert p.probes==[128+i for i in range(72)]
        Path('work/probe-trace.json').write_text(json.dumps(p.trace))
    elif fault=='lost7':
        assert p.commands==[1,2]+[3]*73+[4,6] and p.lost==1
    elif fault=='silent7':
        assert p.commands==[1,2]+[3]*10 and p.lost==3
    elif trace:
        assert p.commands==[1,2]+[3]*72+[4,6]
        assert 'Installed 1.4' in output and 'File is NEWER.' in output
        Path('work/trace.json').write_text(json.dumps(p.trace))
        print('Pulses (us)',p.trace[0][:5])
    elif answer!='Y':
        assert all(x==1 for x in p.commands)
    print(args,msg,rc)

test(' /P1 /info',0,'Installed '+version,fault='retry')
test(' /P2 /info',1,'No valid reply. CMD 1 IDX 0 ERR 1 D 15',fault='silent')
test(' /P2 /test',0,'INFO OK. Retries 0')
test(' /P1 /test',0,'INFO OK. Retries 4',fault='mixed')
test(' /P1 /PROBE JOYMEGA.JM3',0,'PROBE OK. Retries 0')
test(' /P1 JOYMEGA.JM3',0,'Verified  '+version,answer='Y',fault='lost7')
test(' /P2 JOYMEGA.JM3',1,'CMD 3 IDX 7 ERR 1 D 15',answer='Y',fault='silent7')
test(' /P3 /info',1,'JMFLASH /P1')
test(' /P1 /rollback',1,'No backup')
test(' /P2 /rollback',0,'Verified  1.4',answer='Y',fault='backup')
test(' /P1 /run',0,'Starting adapter',answer='Y')
test(' /P1 /CHECK JOYMEGA.JM3',0,'Same version and CRC32')
test(' /P1 /CHECK JOYMEGA.JM3',2,'OLDER',installed=image[:6]+b'\x02'+image[7:])
test(' /P2 /CHECK JOYMEGA.JM3',2,'NEWER',installed=previous)
test(' /P1 /CHECK JOYMEGA.JM3',2,'OLDER',data=previous)
test(' /P2 /CHECK JOYMEGA.JM3',2,'different CRC32',installed=image[:10]+bytes(4))
test(' /P1 JOYMEGA.JM3',1,'Cancelled')
for bad in (image[:-1],image+b'x',image[:-1]+b'x',image[:5]+b'\x04'+image[6:]):
    test(' /P1 JOYMEGA.JM3',1,'Bad length',data=bad)
test(' /P1 JOYMEGA.JM3',0,'COMMIT verified via INFO.',answer='Y',fault='commitcrc')
test(' /P1 JOYMEGA.JM3',0,'COMMIT verified via INFO.',answer='Y',fault='lostcommit')
test(' /P1 JOYMEGA.JM3',3,'Same version and CRC32.',answer='Y',fault='nocommit')
test(' /P1 JOYMEGA.JM3',2,'different CRC32',answer='Y',fault='wrongcrc')
test(' /p2 JOYMEGA.JM3',0,'Verified  '+version,installed=previous,answer='Y',trace=True,fault='late')
