// Exercise the embedded HTML with synthetic SSIDs, without network access.
const {JSDOM}=require('jsdom');
const assert=require('node:assert/strict');
const src=require('node:fs').readFileSync('src/mobile_page.h','utf8');
const html=src.split('R"HTML(')[1].split(')HTML"')[0];
const enc=s=>Buffer.from(s).toString('hex');
const idle=()=>new Promise(r=>setTimeout(r,15));
const ssid='小店<img>';
async function run(open){
    const seen=[];
    const dom=new JSDOM(html,{url:'http://192.168.4.1/',runScripts:'dangerously',beforeParse(w){
        w.TextEncoder=TextEncoder;w.TextDecoder=TextDecoder;
        w.fetch=async (url,init)=>{
            if(url==='/networks')return {ok:true,json:async()=>[
                [enc('Guest'),-55,0],[enc(ssid),-90,1],[enc(ssid),-25,1]
            ]};
            assert.equal(url,'/join');assert.equal(init.method,'POST');
            seen.push(init.body);return {status:202};
        };
    }});
    await idle();
    const doc=dom.window.document,get=id=>doc.getElementById(id);
    const rows=doc.querySelectorAll('#list button');
    assert.equal(rows.length,2);
    assert.ok(rows[0].textContent.includes(ssid));
    assert.equal(doc.querySelector('#list img'),null);
    rows[+open].click();
    assert.equal(get('ssid').value,open?'Guest':ssid);
    if(!open){
        get('pass').value='1234567';get('go').click();
        assert.equal(seen.length,0);
        get('pass').value='12345678';
    }
    get('go').click();get('go').click();await idle();
    assert.deepEqual(seen,['W'+enc(open?'Guest':ssid)+','+(open?'':enc('12345678'))]);
    assert.equal(get('go').disabled,true);
    assert.equal(dom.window.localStorage.length,0);
    dom.window.close();
}
run(false).then(()=>run(true)).then(()=>console.log('PASS: mobile setup, UTF-8, ordering, deduplication, open networks, validation, single submission'));
