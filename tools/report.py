"""Summarize a sync.py log. Audio counters cannot confirm acoustic output."""
import re
import sys
from pathlib import Path

def read_log(path):
    raw=Path(path).read_bytes()
    text=raw.decode("utf-16" if raw.startswith(b"\xff\xfe") else "utf-8",errors="replace")
    ticks=[]
    for line in text.splitlines():
        if " TICK " in line:
            event={k:int(v) for k,v in re.findall(r"(\w+)=(-?\d+)",line)}
            if not {'up','sec','bt','frames','nz','drop','gap'}<=event.keys():
                continue
            event['ts']=line.split()[0]
            if event['sec']>=0:
                ticks.append(event)
    return ticks,len(re.findall(r"BOOT reason=|rst:|Brownout|Guru Meditation",text))

def report(ticks,markers):
    if not ticks:
        raise SystemExit("No synchronized ticks")
    gaps=restarts=0
    runs=[]
    start=None
    for i,t in enumerate(ticks):
        prev=ticks[i-1]
        skip=i and t['sec']!=(prev['sec']+1)%86400
        reset=i and t['up']<prev['up']
        gaps+=int(skip)
        restarts+=int(reset)
        if start is not None and (skip or reset or t['bt']!=4 or t['frames']<=prev['frames']):
            runs.append((start,i-1))
            start=None
        if start is None and t['bt']==4:
            start=i
    if start is not None:
        runs.append((start,len(ticks)-1))
    print(f"Ticks={len(ticks)} discontinuities={gaps} uptime_rollbacks={restarts} boot_or_fault_markers={markers}")
    for a,b in runs:
        x,y=ticks[a],ticks[b]
        delta={k:y[k]-x[k] for k in ('frames','nz','drop','gap')}
        print(f"{x['ts']} to {y['ts']}: {b-a} s {delta}")
    print("Final counters:",ticks[-1])

if __name__=='__main__':
    report(*read_log(sys.argv[1]))
