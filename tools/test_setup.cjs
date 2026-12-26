// Run from the firmware directory with jsdom 26. Optional --device reads real scan packets.
const {JSDOM} = require('jsdom');
const fs=require('node:fs');
const {spawn}=require('node:child_process');
const assert=require('node:assert/strict');
const page=fs.readFileSync('WiFi.html','utf8');
const live=process.argv.includes('--device');
let bridge,controller,cmds=[],closed=false;
const fakePort={
    async open(){},async close(){},async setSignals(){},
    readable:new ReadableStream({start(c){controller=c},cancel(){closed=true}}),
    writable:new WritableStream({write(chunk){
        const text=new TextDecoder().decode(chunk).trim();
        if(live){
            assert.ok(['SCAN','SHOP?'].includes(text));
            bridge.stdin.write(chunk);
        }else cmds.push(text);
    }})
};
const dom=new JSDOM(page,{runScripts:'dangerously',url:'file:///WiFi.html',beforeParse(w){
    w.TextDecoder=TextDecoder;w.TextEncoder=TextEncoder;
    w.navigator.serial={async requestPort(options){
        assert.equal(options.filters[0].usbVendorId,0x1a86);
        assert.equal(options.filters[0].usbProductId,0x55d3);
        return fakePort;
    }};
}});
const doc=dom.window.document;
const get=id=>doc.getElementById(id);
const rows=()=>Array.from(doc.querySelectorAll('#list .ap'));
const delay=ms=>new Promise(res=>setTimeout(res,ms));
async function waitFor(fn,timeout=3000){
    const end=Date.now()+timeout;
    while(!fn()){
        if(Date.now()>end)throw Error('Setup protocol timed out');
        await delay(15);
    }
}
async function feed(s){
    const buf=Buffer.from(s);
    for(let i=0;i<buf.length;i+=7)controller.enqueue(buf.subarray(i,i+7));
    await delay(25);
}
async function check(){
    if(live){
        bridge=spawn('python',['-u','-c',String.raw`
from serial.tools.list_ports import comports
from pathlib import Path
from threading import Thread
import sys,serial
identity=Path('local/usb-serial.txt').read_text().strip()
ports=[p.device for p in comports() if p.serial_number==identity and (p.vid,p.pid)==(0x1a86,0x55d3)]
assert len(ports)==1
dev=serial.Serial(baudrate=115200,timeout=.2,write_timeout=2)
dev.dtr=dev.rts=False
dev.port=ports[0]
dev.open()
def forward():
    while dev.is_open and not done.is_set():
        msg=dev.readline()
        if msg:
            sys.stdout.buffer.write(msg)
from threading import Event
done=Event()
thread=Thread(target=forward,daemon=True)
thread.start()
for msg in sys.stdin.buffer:
    if msg.strip() in (b'SCAN',b'SHOP?'):dev.write(msg)
done.set()
thread.join(1)
dev.close()
`]);
        bridge.stdout.on('data',chunk=>{if(!closed)controller.enqueue(chunk)});
    }
    get('open').click();
    if(live){
        await waitFor(()=>!get('picker').hidden,11000);
        for(let n=1;n<=2;n++){
            await waitFor(()=>!get('reload').disabled,60000);
            assert.ok(rows().length>0,'Expected visible networks');
            const strengths=rows().map(r=>Number(/(-?\d+) dBm/.exec(r.querySelector('small').textContent)[1]));
            assert.ok(strengths.every((x,i)=>!i||x<=strengths[i-1]));
            const names=rows().map(r=>r.querySelector('.name').textContent);
            assert.equal(new Set(names).size,names.length);
            const row=rows().find(r=>!r.disabled);
            assert.ok(row);
            row.click();
            assert.ok(!get('details').hidden&&get('ssid').textContent===row.querySelector('.name').textContent);
            get('back').click();
            console.log('Hardware scan '+n+': '+names.length+' unique rows. Sorting and selection passed.');
            if(n===1)get('reload').click();
        }
    }else{
        await waitFor(()=>cmds.includes('SHOP?'));
        await feed('PBSETUP 1 configured=1\r\n');
        assert.equal(cmds.pop(),'SCAN');
        const id=Buffer.from('测试 Wi-Fi <b>12</b>').toString('hex');
        await feed('SCAN begin\nPBAP 616263 -65 0\nPBAP '+id+' -81 3\nPBAP '+id+' -42 3\nPBAP 41 -70 5\nSCAN done=4\n');
        assert.equal(rows().length,3);
        assert.equal(rows()[0].querySelector('.name').textContent,'测试 Wi-Fi <b>12</b>');
        assert.equal(rows()[0].querySelector('b'),null);
        assert.ok(rows()[2].disabled);
        rows()[1].click();
        assert.ok(get('passwordBox').hidden);
        get('back').click();rows()[0].click();
        assert.ok(!get('passwordBox').hidden);
        get('password').value='short';get('join').click();
        assert.ok(!get('notice').hidden);
        get('password').value='12345678';get('join').click();
        await waitFor(()=>cmds.includes('W'+id+',3132333435363738'));
        assert.equal(get('password').value,'');
        await feed('WIFI fail=join retry=30 heap=40000\n');
        assert.ok(!get('join').disabled);
        get('back').click();get('hiddenNet').click();
        get('name').value='Hidden';get('password').value='0123456789';get('join').click();
        await waitFor(()=>cmds.includes('W48696464656e,30313233343536373839'));
        await feed('WIFI saved\nWIFI connected heap=34111\nTIME source=NTP UTC+08 heap=61224\n');
        assert.ok(!get('result').hidden);
        get('again').click();
        await feed('SCAN begin\nSCAN done=1\n');
        assert.match(get('list').textContent,/不完整/);
        get('reload').click();
        await feed('SCAN fail=playing\n');
        assert.match(get('list').textContent,/暂停/);
        console.log('PASS: fragmented data, Chinese names, safe text, duplicate APs, open and protected networks, hidden network, failures and NTP');
    }
    get('disconnect').click();await delay(60);
    assert.ok(!get('intro').hidden && !get('open').disabled);
}
check().catch(e=>{console.error(e.message);process.exitCode=1}).finally(()=>{
    if(bridge)bridge.stdin.end();
    dom.window.close();
});
