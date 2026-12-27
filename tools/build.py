"""Build offline. Never access a programmer or modify fuses."""
import binascii
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import zlib

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / 'JoyMegaAvr3 - source'
W = ROOT / 'work'
OUT = W / 'release'
SIZE = 0x2400

def check(ok, why):
    if not ok:
        raise ValueError(why)

def ccitt(data):
    return data + struct.pack('<H', binascii.crc_hqx(data, 0xffff))

def hexfile(data):
    lines = []
    for i in range(0, len(data), 16):
        buf = data[i:i+16]
        row = struct.pack('>BHB', len(buf), i, 0) + buf
        lines.append(':' + (row + bytes([-sum(row) & 255])).hex().upper())
    return '\n'.join(lines) + '\n:00000001FF\n'

def package():
    app = (W / 'app.bin').read_bytes()
    boot = (W / 'boot.bin').read_bytes()
    check(2 <= len(app) <= SIZE and len(boot) <= 4092, 'Flash size limit')
    defs = dict(re.findall(r'#define JM_(\w+)\s+(\w+)', (APP/'src/version.h').read_text()))
    protocol, board, major, minor = (int(defs[k]) for k in ('PROTOCOL','BOARD','MAJOR','MINOR'))
    check((protocol,board)==(1,3), 'Update host protocol first')
    check(b'JMV3'+bytes([board,major,minor]) in app, 'version mismatch')
    body = app.ljust(SIZE, b'\xff')
    header = ccitt(struct.pack('<4s4BHI', b'JM3!', protocol, board, major, minor,
                               len(app), zlib.crc32(body)))
    meta = ccitt(header + struct.pack('<IB', 1, 0))
    image = (body*2 + b'\xff'*SIZE + meta).ljust(0x7000,b'\xff') + boot
    image = image.ljust(0x7ffc,b'\xff') + struct.pack('<I',int(defs['BOOT_MAGIC'].rstrip('UL'),0))
    msx, isp = OUT/'MSX', OUT/'ISP'
    msx.mkdir(parents=True, exist_ok=True)
    isp.mkdir(parents=True, exist_ok=True)
    (msx/'JOYMEGA.JM3').write_bytes(header + body)
    shutil.copyfile(W/'JMFLASH.COM', msx/'JMFLASH.COM')
    batch = (ROOT/'Nextor/UPDATE.BAT').read_text(encoding='ascii').splitlines()
    (msx/'UPDATE.BAT').write_bytes(('\r\n'.join(batch)+'\r\n').encode('ascii'))
    (isp/'FACTORY.HEX').write_text(hexfile(image), encoding='ascii', newline='\n')
    print(f'v{major}.{minor}, app {len(app)}/{SIZE}, boot {len(boot)}/4092, CRC32 {zlib.crc32(body):08X}')

def main():
    os.chdir(ROOT)
    W.mkdir(exist_ok=True)
    pio = Path(os.environ.get('PLATFORMIO_CORE_DIR', Path.home()/'.platformio'))
    os.environ['PATH'] = os.pathsep.join(map(str, [pio/'penv/Scripts',pio/'penv/bin',
        pio/'packages/toolchain-atmelavr/bin',os.environ['PATH']]))
    def run(*cmd):
        subprocess.run([shutil.which(cmd[0]) or cmd[0],*cmd[1:]],check=True)
    run('pio','run','-d',APP)
    run('avr-gcc','-mmcu=atmega328pb','-DF_CPU=8000000UL','-Os','-Wall','-Wextra','-flto',
        '-ffunction-sections','-fdata-sections','-Wl,--section-start=.text=0x7000,--gc-sections,--relax',
        'Boot/boot.c','-o','work/boot.elf')
    for elf, name in [(APP/'.pio/build/atmega328pb_bare/firmware.elf','app'),(W/'boot.elf','boot')]:
        run('avr-objcopy','-O','binary','-R','.eeprom',elf,W/(name+'.bin'))
    run('z88dk-z80asm','-b','-m','-owork/JMFLASH.COM','Nextor/jmflash.asm')
    package()

if __name__ == '__main__':
    main()
