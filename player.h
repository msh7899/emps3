#pragma once
static const char PLAYER_PAGE[] PROGMEM = R"====(
<!DOCTYPE html><html lang="fa" dir="rtl"><head>
<meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<meta name="theme-color" content="#0d1524"><title>eleXify Music Player</title>
<link rel="stylesheet" href="/style.css?v=2.0.0">
</head><body>
<div class="wrap">
<div class="top">
  <div class="brand">🎵 eleXify<small dir="ltr">Music Player</small></div>
  <nav class="tabs"><a class="on" href="/">🎧 پخش</a><a href="/settings">⚙️ تنظیمات</a></nav>
</div>
<div id="offline" class="alert" hidden>ارتباط با دستگاه برقرار نیست. اتصال وای‌فای را بررسی کنید.</div>
<div id="sdWarn" class="alert" hidden>کارت حافظه شناسایی نشد. کارت SD را بررسی کنید؛ دستگاه خودکار دوباره تلاش می‌کند.</div>
<section class="card">
  <div class="npTop"><span class="eq"><i></i><i></i><i></i><i></i><i></i></span><span id="stBadge" class="badge">متوقف</span></div>
  <div id="npTitle" class="npTitle">آهنگی در حال پخش نیست</div>
  <div id="holdMsg" class="alert info" hidden>پخش برای انتقال فایل موقتاً متوقف شده و بعد از پایان آپلود خودکار ادامه پیدا می‌کند.</div>
  <div class="prog"><div id="progBar"></div></div>
  <div class="times"><span id="tCur">0:00</span><span id="tDur">--:--</span></div>
  <div class="ctrl">
    <button class="ic" onclick="cmd('prev')" aria-label="قبلی">⏮</button>
    <button class="ic big" id="btnToggle" onclick="cmd('toggle')" aria-label="پخش / مکث">▶</button>
    <button class="ic" onclick="cmd('stop')" aria-label="توقف">⏹</button>
    <button class="ic" onclick="cmd('next')" aria-label="بعدی">⏭</button>
  </div>
</section>
<section class="card">
  <h3>💾 وضعیت حافظه (کارت SD)</h3>
  <div class="bar"><div id="memBar"></div></div>
  <div class="memRow"><span>کل: <b id="mTotal">—</b></span><span>استفاده‌شده: <b id="mUsed">—</b> <span id="mPct"></span></span><span>آزاد: <b id="mFree">—</b></span></div>
  <div class="hint" id="mFiles"></div>
</section>
<section class="card">
  <h3>📤 آپلود فایل صوتی</h3>
  <form id="upForm">
    <input type="file" id="fileInput" accept=".mp3,.wav,.flac,.aac,.m4a,.ogg,.opus" multiple required>
    <div class="btns"><button type="submit" id="upBtn">شروع آپلود</button></div>
  </form>
  <div id="progWrap" class="bar" style="margin-top:12px" hidden><div id="prog"></div></div>
  <p id="upMsg" class="msg"></p>
  <div class="hint">هنگام آپلود، پخش موسیقی موقتاً متوقف می‌شود و بعد از پایان به‌صورت خودکار ادامه پیدا می‌کند.</div>
</section>
<section class="card">
  <h3>📁 فایل‌های موجود</h3>
  <div id="list">در حال بارگذاری...</div>
</section>
</div>
<footer class="foot">
  <div>Powered by <b>eleXify</b></div>
  <a href="https://instagram.com/elexify.co" target="_blank" rel="noopener">📷 Instagram: @elexify.co</a>
  <div class="ver">Firmware v2.0.0</div>
</footer>
<script>
const $=id=>document.getElementById(id);
let S={st:'stopped',cur:'',pos:0,dur:0,hold:false,sd:true},ver=-1,files=[],total=0,used=0,up=false;
const EXT=['mp3','wav','flac','aac','m4a','ogg','opus'];
const ERR={space:'فضای کارت کافی نیست',type:'فرمت فایل مجاز نیست',sd:'کارت حافظه در دسترس نیست',write:'خطا در نوشتن روی کارت',empty:'فایل خالی است',net:'قطع ارتباط با دستگاه'};
function fmtT(s){s=Math.max(0,s|0);return Math.floor(s/60)+':'+String(s%60).padStart(2,'0')}
function fmtB(b){if(b>=1073741824)return(b/1073741824).toFixed(2)+' GB';if(b>=1048576)return(b/1048576).toFixed(1)+' MB';return(b/1024).toFixed(0)+' KB'}
async function api(url,opt){const c=new AbortController();const t=setTimeout(()=>c.abort(),7000);try{return await fetch(url,Object.assign({signal:c.signal,cache:'no-store'},opt||{}))}finally{clearTimeout(t)}}
function drawProg(){const p=S.dur>0?Math.min(100,S.pos/S.dur*100):0;$('progBar').style.width=p+'%';$('tCur').textContent=fmtT(S.pos);$('tDur').textContent=S.dur>0?fmtT(S.dur):'--:--'}
function markCur(){document.querySelectorAll('.file').forEach(r=>r.classList.toggle('cur',!!S.cur&&r.dataset.name===S.cur))}
function render(){
  const playing=S.st==='playing';
  document.body.classList.toggle('playing',playing);
  $('stBadge').textContent={playing:'در حال پخش',paused:'مکث',stopped:'متوقف'}[S.st]||'';
  $('stBadge').className='badge '+S.st;
  $('npTitle').textContent=S.cur?S.cur.replace(/\.[^.]+$/,''):'آهنگی در حال پخش نیست';
  $('btnToggle').textContent=playing?'⏸':'▶';
  $('holdMsg').hidden=!S.hold;
  $('sdWarn').hidden=S.sd!==false;
  drawProg();markCur();
}
function drawMem(){
  const free=Math.max(0,total-used),pct=total>0?Math.min(100,used/total*100):0;
  $('memBar').style.width=pct.toFixed(1)+'%';
  $('mTotal').textContent=total?fmtB(total):'—';
  $('mUsed').textContent=total?fmtB(used):'—';
  $('mPct').textContent=total?'('+pct.toFixed(1)+'%)':'';
  $('mFree').textContent=total?fmtB(free):'—';
  $('mFiles').textContent='تعداد فایل‌های صوتی: '+files.length;
}
function drawList(){
  const el=$('list');el.replaceChildren();
  if(!files.length){el.textContent='هیچ فایلی وجود ندارد';return}
  files.forEach(f=>{
    const row=document.createElement('div');row.className='file';row.dataset.name=f.name;
    const nm=document.createElement('div');nm.className='fname';
    const t=document.createElement('b');t.textContent='🎵 '+f.name;
    const sm=document.createElement('small');sm.textContent=fmtB(f.size);
    nm.append(t,sm);
    const act=document.createElement('div');act.className='fileActions';
    const pl=document.createElement('button');pl.className='pl';pl.textContent='▶ پخش';
    pl.onclick=()=>cmd('play?file='+encodeURIComponent(f.name));
    const dl=document.createElement('button');dl.className='dl';dl.textContent='دانلود';
    dl.onclick=()=>{location.href='/download?file='+encodeURIComponent(f.name)};
    const de=document.createElement('button');de.className='del';de.textContent='حذف';
    de.onclick=()=>delFile(f.name);
    act.append(pl,dl,de);row.append(nm,act);el.append(row);
  });
  markCur();
}
async function loadList(){
  const r=await api('/list');if(!r.ok)throw 0;const d=await r.json();
  ver=d.ver;files=d.files||[];total=d.total||0;used=d.used||0;drawList();drawMem();
}
async function poll(){
  if(document.hidden||up)return;
  try{
    const r=await api('/status');if(!r.ok)throw 0;
    S=await r.json();$('offline').hidden=true;render();
    if(S.ver!==ver)await loadList();
  }catch(e){$('offline').hidden=false}
}
async function cmd(path){try{await api('/'+path,{method:'POST'})}catch(e){}setTimeout(poll,250)}
async function delFile(n){
  if(!confirm('فایل «'+n+'» حذف شود؟'))return;
  try{await api('/delete?file='+encodeURIComponent(n),{method:'POST'})}catch(e){}
  ver=-1;poll();
}
function uploadOne(f){return new Promise(res=>{
  const fd=new FormData();fd.append('file',f,f.name);
  const x=new XMLHttpRequest();x.open('POST','/upload?size='+f.size);
  x.upload.onprogress=ev=>{if(ev.lengthComputable)$('prog').style.width=(ev.loaded/ev.total*100)+'%'};
  x.onload=()=>res(x.status===200?'':((x.responseText||'write').trim()));
  x.onerror=()=>res('net');x.onabort=()=>res('net');
  x.send(fd);
})}
$('upForm').onsubmit=async e=>{
  e.preventDefault();
  const list=Array.from($('fileInput').files);if(!list.length)return;
  up=true;$('upBtn').disabled=true;$('progWrap').hidden=false;
  let ok=0;const fail=[];
  for(let i=0;i<list.length;i++){
    const f=list[i],ext=f.name.split('.').pop().toLowerCase();
    if(!EXT.includes(ext)){fail.push(f.name+': '+ERR.type);continue}
    const old=files.find(x=>x.name===f.name);
    if(total&&f.size+65536>Math.max(0,total-used)+(old?old.size:0)){fail.push(f.name+': '+ERR.space);continue}
    $('upMsg').className='msg mut';
    $('upMsg').textContent='در حال آپلود ('+(i+1)+' از '+list.length+'): '+f.name;
    $('prog').style.width='0%';
    const err=await uploadOne(f);
    if(err){fail.push(f.name+': '+(ERR[err]||ERR.write));if(err==='net')break}
    else{ok++;try{await loadList()}catch(x){}}
  }
  $('progWrap').hidden=true;$('fileInput').value='';$('upBtn').disabled=false;up=false;
  $('upMsg').className='msg '+(fail.length?'bad':'ok');
  $('upMsg').textContent=(ok?'✅ '+ok+' فایل آپلود شد':'')+(ok&&fail.length?'\n':'')+(fail.length?'❌ '+fail.join('\n❌ '):'');
  ver=-1;poll();
};
window.addEventListener('beforeunload',e=>{if(up){e.preventDefault();e.returnValue=''}});
setInterval(()=>{if(S.st==='playing'&&!document.hidden&&!up){S.pos++;if(S.dur&&S.pos>S.dur)S.pos=S.dur;drawProg()}},1000);
setInterval(poll,3000);
document.addEventListener('visibilitychange',()=>{if(!document.hidden)poll()});
poll();
</script></body></html>
)====";