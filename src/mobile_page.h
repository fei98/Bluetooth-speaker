#pragma once
static const char mobilePage[]=R"HTML(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>小店时钟 · 离线配网</title>
<style>
*{box-sizing:border-box}
body{margin:0;background:linear-gradient(#071426,#0b223c);color:#fff3d1;font:14px/1.55 sans-serif}
.page{max-width:480px;margin:auto;padding:16px 14px 24px}
.hero{display:flex;align-items:center;gap:10px}
.shop{width:80px;height:60px;flex:none}
.k,.nm,.f label{font:700 11px ui-monospace,monospace}
.k{color:#43ddd0}
h1{margin:2px 0;color:#ffd166;font-size:24px;text-shadow:2px 2px 0 #04101f}
.sub,.h{color:#9bb8c9;font-size:12px}
.nt,.card,.msg{padding:11px;margin-bottom:12px;background:#0d243d;border:2px solid #22506d;box-shadow:4px 4px 0 #04101f}
.nt{border-color:#1b9ba3}
.nt p{margin:0}
.row{display:flex;align-items:center;justify-content:space-between;gap:8px}
h2{margin:2px 0 8px;font-size:16px}.row h2{margin:0}
.h{margin:8px 0 0}
.list{display:grid;gap:6px;margin-top:9px;max-height:216px;overflow:auto}
.net{display:flex;align-items:center;justify-content:space-between;gap:8px;width:100%;padding:8px;color:#fff3d1;text-align:left;background:#081b30;border:2px solid #1a415c;font:inherit}
.net.on{border-color:#ffd166;background:#12324b}
:disabled{opacity:.45}
.nn{overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-weight:700}
.nm{flex:none;color:#9bb8c9}
.btn,.f input{padding:8px 10px;color:#fff3d1;background:#081b30;border:2px solid #22506d;font:inherit}
.btn{color:#43ddd0;font-size:12px;font-weight:700}
.gh{background:none;border-color:#1b9ba3;font-size:11px;padding:7px 8px}
.pw .btn{flex:none}
.f{margin-top:9px}.f label{display:block;margin-bottom:4px;color:#43ddd0}
.f input{width:100%;height:42px;font-size:16px}
.pw{display:flex;gap:6px}.pw input{flex:1;min-width:0}
.msg{margin-bottom:10px}.msg:empty{display:none}
.msg.e{color:#ff9a9a}.msg.o{color:#8bf0c5}.msg.w{color:#ffd166}
.pri{display:block;width:100%;padding:13px;border-color:#ffd166;background:#ffd166;color:#04101f;font-size:16px;box-shadow:4px 4px 0 #04101f}
</style>
</head>
<body>
<main class="page">
<header class="hero">
<svg class="shop" viewBox="0 0 64 48" aria-hidden="true" shape-rendering="crispEdges">
<path fill="#04101f" d="M4 43h56v4H4z"/>
<path fill="#123b58" d="M10 20h44v23H10z"/>
<path fill="#0b2038" d="M20 2h24v10H20z"/>
<path fill="#ffd166" d="M20 2h24v2H20zM20 10h24v2H20zM20 4h2v6h-2zM42 4h2v6h-2zM8 12h6v8H8zM20 12h6v8h-6zM32 12h6v8h-6zM44 12h6v8h-6zM9 20h4v2H9zM21 20h4v2h-4zM33 20h4v2h-4zM45 20h4v2h-4zM13 24h17v13H13zM12 37h19v2H12zM35 22h15v21H35zM48 35h7v2h-7zM49 37h5v6h-5zM17 27h2v2h-2zM22 27h2v2h-2zM16 29h9v4h-9zM18 33h5v1h-5zM46 32h2v2h-2z"/>
<path fill="#43ddd0" d="M29 5h6v4h-6zM14 12h6v8h-6zM26 12h6v8h-6zM38 12h6v8h-6zM50 12h6v8h-6zM15 20h4v2h-4zM27 20h4v2h-4zM39 20h4v2h-4zM51 20h4v2h-4zM15 26h13v9H15zM49 31h2v4h-2zM52 32h2v3h-2zM51 29h2v2h-2z"/>
<path fill="#9ffbf4" d="M15 26h13v2H15zM39 25h7v2h-7z"/>
<path fill="#123a58" d="M37 24h11v19H37z"/>
<path fill="#43ddd0" d="M39 25h7v6h-7z"/>
<path fill="#0b2038" d="M18 30h1v1h-1zM22 30h1v1h-1z"/>
</svg>
<div><p class="k">PIXEL SHOP</p><h1>小店时钟配网</h1><p class="sub">离线配网 · 仅支持 2.4GHz Wi-Fi</p></div>
</header>
<section class="nt"><p><strong>仅支持 2.4GHz Wi-Fi。</strong>请保留无互联网连接，手机提示“无互联网连接”属正常现象。</p></section>
<form id="form" autocomplete="off">
<section class="card"><div class="row"><h2>选择附近网络</h2><button type="button" id="refresh" class="btn gh">刷新列表</button></div><p id="scan" class="h">读取中…</p><div id="list" class="list"></div></section>
<section class="card"><h2>填写连接信息</h2>
<div class="f"><label for="ssid">SSID</label><input id="ssid" autocapitalize="off" spellcheck="false" type="text" placeholder="选择或手动填写"></div>
<div class="f"><label for="pass">密码</label><div class="pw"><input id="pass" autocomplete="off" type="password" placeholder="密码（可留空）"><button type="button" id="eye" class="btn gh">显示</button></div></div>
<p class="h">SSID 1–32 字节，密码 8–63 字节。手动添加开放网络可留空。</p></section>
<p id="msg" class="msg" role="status"></p>
<button type="submit" id="go" class="btn pri">发送到时钟</button>
</form>
</main>
<script>
const $=i=>document.getElementById(i),E=new TextEncoder(),D=new TextDecoder;
const F=$("form"),S=$("ssid"),P=$("pass"),Y=$("eye"),R=$("refresh"),G=$("go"),L=$("list"),C=$("scan"),M=$("msg");
let sel,busy,done,loading;
const say=(t,c)=>{M.textContent=t;M.className="msg "+(c||"")};
const hide=()=>{P.type="password";Y.textContent="显示"};
const clearErr=()=>{if(M.className=="msg e")say("")};
const sync=()=>{
S.disabled=G.disabled=busy||done;
P.disabled=Y.disabled=busy||done||(sel&&!sel.e);
R.disabled=busy||done||loading;
[...L.children].forEach(b=>b.disabled=busy||done||loading);
};
const hex=a=>[...a].map(b=>b.toString(16).padStart(2,"0")).join("");
const name=h=>D.decode(Uint8Array.from(h.match(/../g),x=>parseInt(x,16)));
const mark=h=>[...L.children].forEach(b=>b.classList.toggle("on",b.dataset.h===h));
const choose=n=>{if(busy||done||loading)return;sel=n;S.value=name(n.h);P.value="";hide();mark(n.h);sync();say("")};
const mk=(t,c,x)=>{let e=document.createElement(t);if(c)e.className=c;if(x!=null)e.textContent=x;return e};
const empty=t=>{L.textContent="";L.appendChild(mk("div","h",t))};
const render=a=>{
L.textContent="";
if(!a.length)return empty("未发现网络，可手动填写 SSID");
for(const n of a){
let b=mk("button","net"+(sel&&sel.h==n.h?" on":""));
b.type="button";b.dataset.h=n.h;b.disabled=busy||done||loading;b.onclick=()=>choose(n);
b.append(mk("span","nn",name(n.h)||"(隐藏网络)"),mk("span","nm",Math.round(n.r)+" dBm "+(n.e?"加密":"开放")));
L.appendChild(b);
}
};
const load=()=>{
if(loading||busy||done)return;
loading=true;R.textContent="读取中…";C.textContent="读取缓存…";sync();
fetch("/networks",{cache:"no-store"}).then(r=>r.json()).then(d=>{
let best={};
for(const it of d){
if(!Array.isArray(it)||typeof it[0]!="string")continue;
let h=it[0].toLowerCase(),r=it[1],e=it[2];
if(!h||h.length%2||!/^[0-9a-f]+$/.test(h)||typeof r!="number"||(e!==0&&e!==1))continue;
if(!best[h]||r>best[h].r)best[h]={h,r,e};
}
let a=Object.values(best).sort((x,y)=>y.r-x.r);render(a);
C.textContent=a.length?"已缓存 "+a.length+" 个网络":"未发现网络。";
}).catch(()=>{
empty("读取失败，请刷新或手填 SSID。");C.textContent="读取失败。";
}).then(()=>{loading=false;R.textContent="刷新列表";sync()});
};
const submit=ev=>{
ev.preventDefault();
if(busy||done)return;
let h,b,n;
if(sel)h=sel.h;
else{if(!S.value)return say("请填写 SSID。","e");h=hex(E.encode(S.value))}
n=h.length/2;
if(n<1||n>32)return say("SSID 需 1–32 字节。","e");
let o=sel&&!sel.e;
b=o?"":hex(E.encode(P.value));n=b.length/2;
if(!o&&(n?n<8||n>63:sel))return say("密码需 8–63 字节。","e");
busy=true;sync();say("正在发送…");
fetch("/join",{method:"POST",headers:{"Content-Type":"text/plain"},body:"W"+h+","+b,cache:"no-store"}).then(r=>{
if(r.status===202){P.value="";hide();done=true;busy=false;say("已收到！请回时钟看最终结果；断网也请看屏幕。","o")}
else{busy=false;say("发送失败，请重试。","e")}
sync();
}).catch(()=>{P.value="";hide();done=true;busy=false;say("网络已断开，请看时钟屏幕，勿重复提交。","w");sync()});
};
Y.onclick=()=>{let v=P.type=="password";P.type=v?"text":"password";Y.textContent=v?"隐藏":"显示"};
S.oninput=()=>{if(sel){sel=null;P.value="";hide();mark(null)}clearErr();sync()};
P.oninput=clearErr;R.onclick=load;F.onsubmit=submit;load();
</script>
</body>
</html>)HTML";
