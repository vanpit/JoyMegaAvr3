"""SymbOS MSX 4.0 — test procedury myszy na kodzie z oficjalnego ZIP.
Python 3.13, skoolkit==10.2. Uruchom bez -O, aby działały asercje.
Brak dostępu do portów urządzeń i sieci. Testowany jest podprogram Z80,
bez pełnego startu systemu, zamiast fizycznego PSG używamy modelu.
"""
import sys, struct, hashlib, io, zipfile
from pathlib import Path
from skoolkit.simulator import Simulator

def unpack(data):
    # Strumień o przeplatanych kodach długości, zgodny z loaderem obu wariantów MSX.
    it = iter(data)
    mask = 0
    byte = 0
    def bit():
        nonlocal mask, byte
        if not mask:
            byte, mask = next(it), 128
        x = int(bool(byte & mask))
        mask >>= 1
        return x
    def gamma(n=1, first=None):
        more = bit() if first is None else first
        while not more:
            n = 2*n + bit()
            more = bit()
        return n
    out = bytearray()
    distance, literal = 1, True
    while True:
        if literal:
            for _ in range(gamma()):
                out.append(next(it))
            new = bit()
        else:
            new = True
        if new:
            high = (gamma(-2)+1) & 255
            if high == 0:
                assert next(it,None) is None
                return out
            low = next(it)
            distance = (256-high)*128 - (low >> 1)
            length = gamma(1,low & 1)+1
        else:
            length = gamma()
        for _ in range(length):
            out.append(out[-distance])
        literal = not bit()
        assert len(out) <= 65536

def system(path, g9k=False):
    with zipfile.ZipFile(path) as outer:
        inner = outer.read('SymbOS-MSX40-Update.zip')
    with zipfile.ZipFile(io.BytesIO(inner)) as z:
        data = z.read('SYMG9K.BIN' if g9k else 'SYMBOS.BIN')
        loader = z.read('SYMG9K.COM' if g9k else 'SYM.COM')
    digest = hashlib.sha256(data).hexdigest()
    assert digest == ('84cf2230e036f05a670d79f18ce6afd7aefd5d6309d8a6d99580ba951c768d4e' if g9k
                      else 'aa718ad01f37f01f2db0c6f687b6c9ec53ee1545ba1f458a95ebda6092b0ce0b')
    blocks = []
    for n in struct.unpack('<4H',loader[-8:]):
        blocks.append(unpack(data[:n]))
        data=data[n:]
    assert not data
    m = bytearray(65536)
    split = 0x7c4e if g9k else 0x7d3d
    m[0x200:0x4000] = blocks[3][:0x3e00]
    m[0x4000:0x4000+len(blocks[1])] = blocks[1]
    m[0x8000:0x8000+len(blocks[3])-split] = blocks[3][split:]
    return m

class Mouse:
    def __init__(self, base, port=0x10):
        self.m = bytearray(base)
        self.cpu = Simulator(self.m)
        self.cpu.set_tracer(self)
        self.m[0x7107] = port
        self.psg = 0
        self.call(0x709b)  # dobór portu
    def write_port(self,r,port,val,*args):
        if port & 255 == 0xa0:
            self.reg = val
        elif port & 255 == 0xa1:
            assert self.reg == 15
            self.psg = val
            if r[24]==0x7184:
                self.strobes.append(r[25])
        else:
            raise ValueError(hex(port))
    def read_port(self,r,port):
        assert port & 255 == 0xa2
        if self.reg == 15:
            return self.psg
        assert self.reg == 14
        if r[24] == 0x70c1:
            return self.buttons | 15
        assert r[24] == 0x7195
        self.samples.append(r[25])
        return self.buttons | next(self.nibbles)
    def call(self, entry, x=0, y=0, b3=0x10, z=0, buttons=48, repeat=1):
        self.buttons = buttons
        self.nibbles = iter([n for v in [x,y,b3,z] for n in [(v>>4)&15,v&15]]*repeat)
        self.samples,self.strobes=[],[]
        r=self.cpu.registers
        r[12],r[24],r[25]=0xf000,entry,0
        self.m[0xf000:0xf002]=b'\0\0'
        for _ in range(50000):
            if r[24]==0:
                return self.m[0x7107],self.m[0x7108],len(self.samples)
            self.cpu.opcodes[self.m[r[24]]]()
        raise RuntimeError(hex(r[24]))

def check(path):
    import json
    import subprocess
    data = json.loads(subprocess.check_output(['node','Tests/mouse.cjs']))
    assert len(data) == 12
    for g9k in (False, True):
        base = system(path, g9k)
        pos = 0xa1b9 if g9k else 0xa62f
        for port in (16, 96):
            # Verify the original failure condition before replaying the fix.
            dev = Mouse(base, port)
            for i in range(16):
                assert dev.call(0x7075,-1,-1) == (port if i<15 else 0, i+1, 8)
            for label,seq in data.items():
                dev = Mouse(base, port)
                assert len(seq) == 256
                for i,(x,y,ex,z) in enumerate(seq):
                    p,c,n = dev.call(0x7075,x,y,ex,z)
                    assert p == port and n == 8 and ex == 16 and c <= 12, (label,i,p,c,n,ex)
            for extra in (0,1):
                dev = Mouse(base, port)
                for addr in [pos,pos+2]:
                    dev.m[addr:addr+2] = (100).to_bytes(2,'little')
                seq = json.loads(Path(f'work/diagonal-{extra}.json').read_text())
                assert len(seq) == 14
                for i,vals in enumerate(seq):
                    p,c,n = dev.call(0x7075,*vals)
                    expected = i+1 if i<12 else 0 if i==12 or extra else 1
                    assert (p,c,n) == (port,expected,8), (i,p,c,n)
                    coords = [int.from_bytes(dev.m[a:a+2],'little') for a in [pos,pos+2]]
                    assert coords == [100+min(i+1,12) if i<13 else 113+extra]*2, coords
            print('G9K',g9k,'port',port,'3072 frames and both diagonal carry cases OK')

if __name__ == '__main__':
    if not __debug__:
        raise SystemExit('Run without -O')
    check(sys.argv[1])
