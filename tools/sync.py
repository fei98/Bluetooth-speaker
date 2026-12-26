"""Set the clock to UTC+8 and optionally monitor counters without storing audio."""
import argparse
import time
from datetime import datetime
import serial
from serial.tools.list_ports import comports

def run():
    parser=argparse.ArgumentParser()
    parser.add_argument('--port',default='COM3')
    parser.add_argument('--seconds',type=int,default=6)
    parser.add_argument('--observe',action='store_true',help='Read serial status without sending the time')
    args=parser.parse_args()
    if not any(p.device==args.port and (p.vid,p.pid)==(0x1a86,0x55d3) for p in comports()):
        raise SystemExit("Expected USB serial bridge missing")
    dev=serial.Serial(baudrate=115200,timeout=0.25)
    dev.dtr=dev.rts=False
    dev.port=args.port
    dev.open()
    with dev:
        deadline=time.monotonic()+args.seconds
        synced=False
        retry=0
        ready=False
        legacy=False
        while time.monotonic()<deadline:
            line=dev.readline().decode('ascii','replace').strip()
            if line.startswith('PBAP '):
                continue
            if line:
                print(datetime.now().isoformat(timespec='milliseconds'),line,flush=True)
                if line.startswith('SYNC UTC+08'):
                    synced=True
                if line.startswith(('BOOT','rst:')):
                    synced=False
                    ready=False
                if line.startswith(('CLOCK READY','TICK ')):
                    ready=True
            if not args.observe and ready and not synced and time.monotonic()>retry:
                utc=time.time_ns()//1000000
                text=f'T{(utc+28800000)%86400000:08d}' if legacy else f'U{utc:013d}'
                dev.write((text+'\n').encode('ascii'))
                legacy=not legacy
                retry=time.monotonic()+1
        if not args.observe and not synced:
            raise SystemExit("No time acknowledgment")

if __name__=='__main__':
    run()
