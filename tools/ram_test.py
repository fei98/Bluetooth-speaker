import hashlib
from pathlib import Path
from types import SimpleNamespace
import time
import esptool
from esptool.bin_image import LoadFirmwareImage
from esptool.cmds import load_ram
from serial.tools.list_ports import comports

def check(ok, reason):
    if not ok:
        raise RuntimeError(reason)

def local_ms():
    return (time.time_ns() // 1000000 + 28800000) % 86400000

port = 'COM3'
path = 'local/clock.bin'
img = LoadFirmwareImage('esp32', path)
check(len(img.segments)==2 and 0x40084000<=img.entrypoint<0x40084000+len(img.segments[1].data),'Entry')
for seg,lo,hi in zip(img.segments,[0x3ffcc000,0x40084000],[0x3ffd3000,0x40094000]):
    check(seg.addr==lo and 0<len(seg.data)<=hi-lo,'Non-RAM or oversized segment')
data=Path(path).read_bytes()
check(hashlib.sha256(data[:-32]).digest()==data[-32:],'Invalid image hash')
check(any(x.device==port and (x.vid,x.pid,x.serial_number)==(0x1a86,0x55d3,Path('local/usb-serial.txt').read_text().strip()) for x in comports()),'Expected USB port missing')
with esptool.ESP32ROM(port,115200) as chip:
    chip.connect(attempts=3)
    check(not chip.secure_download_mode and not chip.IS_STUB,'Expected standard ESP32 ROM loader')
    check(chip.read_reg(chip.CHIP_DETECT_MAGIC_REG_ADDR)==chip.MAGIC_VALUE,'Not an ESP32')
    desc=chip.get_chip_description()
    print('\nDevice:',desc)
    check('D0WD' in desc and 'v3.1' in desc,'Unexpected module revision')
    check(not chip.get_secure_boot_enabled(),'Secure boot is enabled')
    load_ram(chip,SimpleNamespace(filename=path))
    ser=chip._port
    ser.timeout=0.4
    deadline=time.monotonic()+20
    ticks=[]
    while time.monotonic()<deadline and len(ticks)<11:
        line=ser.readline()
        if not line:
            continue
        print(time.strftime('%H:%M:%S'),line[:90])
        if b'READY RAM' in line:
            ser.write(f'T{local_ms():08d}\n'.encode())
        if line.startswith(b'TICK '):
            sec=int(line[5:],16)
            check(not ticks or sec==(ticks[-1]+1)%86400,'Skipped second')
            check(abs((sec*1000-local_ms()+43200000)%86400000-43200000)<1100,'Clock skew')
            ticks.append(sec)
        check(b'rst:' not in line,'Unexpected reset')
    check(len(ticks)==11,'Missing ticks')
    print('PASS: 11 consecutive UTC+8 timestamps')
