// Run the real page in a disposable headless browser against a local synthetic server.
const fs=require('node:fs'),http=require('node:http'),path=require('node:path');
const {spawn}=require('node:child_process');
const assert=require('node:assert/strict');
const key='0123456789abcdef'.repeat(2);
const root='local/album-check';
fs.mkdirSync(root,{recursive:true});
const chrome=process.env.ALBUM_BROWSER||'C:/Program Files/Google/Chrome/Application/chrome.exe';
const page=fs.readFileSync('album.html','utf8');
const exercise=async()=>{
 const check=(v,msg)=>{if(!v)throw Error(msg)};
 try{
  while(busy)await new Promise(r=>setTimeout(r,20));
  const files=[];
  for(const [w,h] of [[4032,3024],[1200,2400],[480,320]]){
   const c=document.createElement('canvas');c.width=w;c.height=h;
   const ctx=c.getContext('2d');
   const grad=ctx.createLinearGradient(0,0,w,h);grad.addColorStop(0,'#d64b57');grad.addColorStop(1,'#016e96');
   ctx.fillStyle=grad;ctx.fillRect(0,0,w,h);
   ctx.fillStyle='#ffd256';ctx.beginPath();ctx.arc(w*.72,h*.3,Math.min(w,h)*.16,0,Math.PI*2);ctx.fill();
   ctx.fillStyle='#143751';ctx.beginPath();ctx.moveTo(0,h*.65);ctx.lineTo(w*.4,h*.4);
   ctx.lineTo(w*.65,h*.7);ctx.lineTo(w,h*.52);ctx.lineTo(w,h);ctx.lineTo(0,h);ctx.fill();
   if(w===480){
    const noise=ctx.createImageData(w,h);
    for(let i=0;i<noise.data.length;i++)noise.data[i]=i%4===3?255:Math.random()*256;
    ctx.putImageData(noise,0,0);
   }else{
    ctx.fillStyle='#fff';ctx.fillRect(0,0,w,h*.04);ctx.fillRect(0,h*.96,w,h*.04);
    ctx.fillRect(0,0,w*.04,h);ctx.fillRect(w*.96,0,w*.04,h);
   }
   files.push(new File([await new Promise(r=>c.toBlob(r,'image/png'))],'sample.png',{type:'image/png'}));
   c.width=c.height=1;
  }
  Object.defineProperty(el('files'),'files',{value:files,configurable:true});
  await el('files').onchange();
  check(state.count===3,el('notice').textContent);
  const sizes=[];
  for(let i=0;i<3;i++){
   const img=new Image();img.src=urls[i];await img.decode();
   check(img.width===480&&img.height===320,'Bad size');
   const blob=await (await fetch(urls[i])).blob();sizes.push(blob.size);
   if(i===0){
    const c=document.createElement('canvas');c.width=480;c.height=320;
    const g=c.getContext('2d');g.drawImage(img,0,0);
    await fetch('/pixels',{method:'POST',body:g.getImageData(0,0,480,320).data});
   }
   check(blob.size<=65536,'Too large');
   if(i<2){
    const ctx=document.createElement('canvas');ctx.width=480;ctx.height=320;
    const g=ctx.getContext('2d');g.drawImage(img,0,0);
    for(const [x,y] of [[240,4],[240,316],[i?164:30,160],[i?316:450,160]])
     check(g.getImageData(x,y,1,1).data[1]>200,'Missing edge');
   }
  }
  check(document.documentElement.scrollWidth<=innerWidth,'Horizontal overflow');
  await fetch('/report',{method:'POST',body:JSON.stringify({sizes,original:files.map(f=>f.size)})});
 }catch(e){await fetch('/report',{method:'POST',body:JSON.stringify({error:e.message})})}
};
let browser,photos=[];
const server=http.createServer(async(req,res)=>{
 const url=new URL(req.url,'http://localhost');
 let parts=[];for await(const b of req)parts.push(b);
 const body=Buffer.concat(parts);
 if(url.pathname==='/'){
  res.setHeader('Content-Type','text/html;charset=UTF-8');
  return res.end(page.replace('</html>','<script>('+exercise.toString()+')()</script></html>'));
 }
 if(url.pathname==='/report'){
  const result=JSON.parse(body);res.end('ok');
  console.log(result);process.exitCode=result.error?1:0;
  return stop();
 }
 if(url.pathname==='/pixels'){
  assert.equal(body.length,480*320*4);
  fs.writeFileSync(path.join(root,'sample.rgba'),body);return res.end('ok');
 }
 if(req.headers['x-album']!==key){res.writeHead(403);return res.end()}
 if(url.pathname==='/state')return res.end(JSON.stringify({count:photos.length,selected:0,enabled:true,interval:0}));
 if(url.pathname==='/photo'){
  const i=Number(url.searchParams.get('n'));
  if(req.method==='GET'){res.setHeader('Content-Type','image/jpeg');return res.end(photos[i])}
  assert.equal(i,photos.length);assert.equal(req.headers['content-type'],'image/jpeg');
  assert(body.length<=65536&&body[0]===255&&body[1]===216);
  photos.push(body);fs.writeFileSync(path.join(root,'sample'+i+'.jpg'),body);
 }
 res.end('ok');
});
const timer=setTimeout(()=>{console.error('Browser timeout');process.exitCode=1;stop()},45000);
function stop(){clearTimeout(timer);server.close();server.closeAllConnections();if(browser)browser.kill()}
server.listen(0,'127.0.0.1',()=>{
 const dir=path.resolve(root,'browser-profile');
 const url='http://127.0.0.1:'+server.address().port+'/#'+key;
 browser=spawn(chrome,['--headless','--disable-gpu','--no-first-run','--disable-background-networking','--window-size=390,844','--user-data-dir='+dir,url],{windowsHide:true,stdio:'ignore'});
 browser.on('error',e=>{console.error(e.message);process.exitCode=1;stop()});
});
