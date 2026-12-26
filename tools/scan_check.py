"""Exercise the USB setup protocol without printing network names or sending credentials."""
from serial.tools.list_ports import comports
from pathlib import Path
import time
import serial
import re

def check(rounds=3):
    local=Path(__file__).resolve().parents[1]/'local'
    wanted=(local/'usb-serial.txt').read_text().strip()
    ports=[p.device for p in comports() if (p.vid,p.pid,p.serial_number)==(0x1a86,0x55d3,wanted)]
    if len(ports)!=1:raise RuntimeError('Expected USB bridge missing')
    dev=serial.Serial(baudrate=115200,timeout=.3,write_timeout=2)
    dev.dtr=dev.rts=False
    dev.port=ports[0]
    dev.open()
    with dev:
        def read():
            s=dev.readline().decode('ascii','replace').strip()
            if s.startswith(('RECONNECT ','LINK ','BOOT ','PHONE server','SCAN ','WIFI ','PBSETUP ','TIME source','AVRCP connected')):
                print(s,flush=True)
            if s.startswith(('Guru','abort(','ESP_ERROR_CHECK','Brownout','SCAN fail=')):
                raise RuntimeError('Device error')
            return s
        deadline=time.monotonic()+15
        last=0
        while time.monotonic()<deadline:
            line=read()
            if line.startswith('PBSETUP 1 '):break
            if line.startswith(('TICK ','CLOCK READY')) and time.monotonic()-last>1:
                dev.write(b'\nSHOP?\n')
                last=time.monotonic()
        else:raise RuntimeError('Missing handshake')
        for i in range(rounds):
            records=0
            distinct=set()
            started=time.monotonic()
            dev.write(b'SCAN\n')
            while time.monotonic()-started<62:
                s=read()
                if s.startswith('PBAP '):
                    m=re.fullmatch(r'PBAP ((?:[a-f0-9]{2}){1,32}) (-?\d+) (\d+)',s)
                    if not m or not -127<=int(m[2])<=0:raise RuntimeError('Invalid record')
                    distinct.add(m[1])
                    records+=1
                if s.startswith('SCAN done='):
                    if int(s.split('=')[1])!=records:raise RuntimeError('Missing records')
                    print(f"Scan {i+1}: {records} records, {len(distinct)} distinct, {time.monotonic()-started:.2f} seconds",flush=True)
                    break
            else:raise RuntimeError('Scan timeout')
            until=time.monotonic()+2
            while time.monotonic()<until:
                line=read()
                if line.startswith('TICK '):print(line,flush=True)

if __name__=='__main__':check()
