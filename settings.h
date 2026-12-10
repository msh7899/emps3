#pragma once
static const char SETTINGS_PAGE[] PROGMEM = R"====(
<!DOCTYPE html><html lang="fa" dir="rtl"><head>
<meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<meta name="theme-color" content="#0d1524"><title>تنظیمات · eleXify Music Player</title>
<link rel="stylesheet" href="/style.css?v=2.0.0">
</head><body>
<div class="wrap">
<div class="top">
  <div class="brand">🎵 eleXify<small dir="ltr">Music Player</small></div>
  <nav class="tabs"><a href="/">🎧 پخش</a><a class="on" href="/settings">⚙️ تنظیمات</a></nav>
</div>
<section class="card">
  <h3>🎚 تنظیمات صدا</h3>
  <div class="row"><label for="vol">ولوم خروجی</label><span class="val" id="volVal">55 / 100</span></div>
  <input id="vol" type="range" min="0" max="100" value="55">
  <div class="row"><label for="bass">بیس (Low)</label><span class="val" id="bassVal">+2 dB</span></div>
  <input id="bass" type="range" min="-12" max="12" step="0.5" value="2">
  <div class="row"><label for="mid">میدرنج (Mid)</label><span class="val" id="midVal">0 dB</span></div>
  <input id="mid" type="range" min="-12" max="12" step="0.5" value="0">
  <div class="row"><label for="treble">تریبل (High)</label><span class="val" id="trebleVal">0 dB</span></div>
  <input id="treble" type="range" min="-12" max="12" step="0.5" value="0">
  <div class="row"><label for="balance">تراز چپ و راست (Balance)</label><span class="val" id="balanceVal">0</span></div>
  <input id="balance" type="range" min="-16" max="16" step="0.5" value="0">
  <div class="hint">Balance منفی = تقویت نسبی کانال چپ؛ مثبت = تقویت نسبی کانال راست.</div>
  <div class="btns">
    <button id="muteBtn" class="sec" type="button">🔇 بی‌صدا</button>
    <button class="sec" type="button" data-p="flat">حالت تخت</button>
    <button class="sec" type="button" data-p="bass">بیس بیشتر</button>
    <button class="sec" type="button" data-p="vocal">صدای شفاف</button>
  </div>
</section>
<section class="card">
  <h3>📶 هات‌اسپات دستگاه</h3>
  <label class="fld" for="ssid">نام شبکه (SSID)</label>
  <input class="inp" id="ssid" type="text" maxlength="32" autocomplete="off" autocapitalize="off" spellcheck="false">
  <label class="fld" for="pass">رمز جدید</label>
  <div class="pwrow">
    <input class="inp" id="pass" type="password" maxlength="63" autocomplete="new-password" placeholder="برای تغییر رمز وارد کنید" spellcheck="false">
    <button class="sec" type="button" id="eye">👁</button>
  </div>
  <div class="hint">رمز باید ۸ تا ۶۳ کاراکتر انگلیسی باشد؛ اگر خالی بماند رمز فعلی تغییری نمی‌کند.</div>
</section>
<div class="savebar">
  <div id="dirty" class="dirty" hidden>● تغییرات ذخیره‌نشده</div>
  <div class="btns"><button id="saveBtn" type="button">💾 ذخیره</button><button id="cancelBtn" class="sec" type="button">انصراف</button></div>
  <p id="msg" class="msg"></p>
</div>
</div>
<div id="ov" class="ov" hidden><div id="ovText"></div></div>
<footer class="foot">
  <div>Powered by <b>eleXify</b></div>
  <a href="https://instagram.com/elexify.co" target="_blank" rel="noopener">📷 Instagram: @elexify.co</a>
  <div class="ver">Firmware v2.0.0</div>
</footer>
<script>
const $=id=>document.getElementById(id);
const IDS=['vol','bass','mid','treble','balance'];
const H={'Content-Type':'application/x-www-form-urlencoded'};
let mute=false,dirty=false,tmr=null;
function fmt(v){v=Number(v);return(v>0?'+':'')+v}
function show(){$('volVal').textContent=$('vol').value+' / 100';['bass','mid','treble'].forEach(k=>$(k+'Val').textContent=fmt($(k).value)+' dB');$('balanceVal').textContent=fmt($('balance').value)}
function setDirty(v){dirty=v;$('dirty').hidden=!v}
function setMsg(t,c){$('msg').textContent=t||'';$('msg').className='msg '+(c||'')}
function muteBtn(){$('muteBtn').textContent=mute?'🔊 فعال‌کردن صدا':'🔇 بی‌صدا'}
function readAudio(){return{volume:$('vol').value,bass:$('bass').value,mid:$('mid').value,treble:$('treble').value,balance:$('balance').value,mute:mute?1:0}}
function post(url,obj){return fetch(url,{method:'POST',headers:H,body:new URLSearchParams(obj||{})})}
async function sendPreview(){try{await post('/api/preview',readAudio())}catch(e){}}
function changed(){show();setDirty(true);setMsg('');clearTimeout(tmr);tmr=setTimeout(sendPreview,150)}
IDS.forEach(id=>$(id).addEventListener('input',changed));
$('muteBtn').onclick=()=>{mute=!mute;muteBtn();changed()};
document.querySelectorAll('[data-p]').forEach(b=>b.onclick=()=>{
  const p=b.dataset.p,v={flat:[0,0,0],bass:[4,0,1],vocal:[-1,2,2]}[p];
  $('bass').value=v[0];$('mid').value=v[1];$('treble').value=v[2];changed();
});
$('eye').onclick=()=>{const i=$('pass');i.type=i.type==='password'?'text':'password'};
async function load(){
  try{
    const r=await fetch('/api/settings',{cache:'no-store'});const s=await r.json();
    $('vol').value=s.volume;$('bass').value=s.bass;$('mid').value=s.mid;$('treble').value=s.treble;$('balance').value=s.balance;
    mute=!!s.mute;$('ssid').value=s.ssid;$('ssid').dataset.cur=s.ssid;$('pass').value='';
    muteBtn();show();setDirty(false);
  }catch(e){setMsg('دریافت تنظیمات ناموفق بود','bad')}
}
$('cancelBtn').onclick=async()=>{try{await post('/api/revert')}catch(e){}await load();setMsg('تغییرات لغو شد','mut')};
$('ssid').addEventListener('input',()=>setDirty(true));
$('pass').addEventListener('input',()=>setDirty(true));
$('saveBtn').onclick=async()=>{
  const ssid=$('ssid').value.trim(),pass=$('pass').value;
  const sb=new TextEncoder().encode(ssid).length;
  if(sb<1||sb>32){setMsg('نام هات‌اسپات باید ۱ تا ۳۲ بایت باشد','bad');return}
  if(pass&&!/^[\x20-\x7E]{8,63}$/.test(pass)){setMsg('رمز باید ۸ تا ۶۳ کاراکتر انگلیسی باشد','bad');return}
  const netChange=ssid!==($('ssid').dataset.cur||'')||pass.length>0;
  if(netChange&&!confirm('با ذخیره، دستگاه راه‌اندازی مجدد می‌شود و ارتباط قطع خواهد شد. ادامه؟'))return;
  $('saveBtn').disabled=true;setMsg('در حال ذخیره...','mut');
  try{
    const r=await post('/api/save',Object.assign(readAudio(),{ssid:ssid,pass:pass}));
    const d=await r.json();
    if(!r.ok||!d.ok){
      setMsg(d.err==='ssid'?'نام نامعتبر':d.err==='pass'?'رمز نامعتبر':'ذخیره ناموفق','bad');
    }else{
      setDirty(false);$('pass').value='';$('ssid').dataset.cur=ssid;
      if(d.restart){
        $('ovText').innerHTML='✅ تنظیمات ذخیره شد.<br>دستگاه در حال راه‌اندازی مجدد است.<br>چند ثانیه دیگر به وای‌فای «<b></b>» وصل شوید.';
        $('ovText').querySelector('b').textContent=ssid;$('ov').hidden=false;
      }else setMsg('✓ تنظیمات ذخیره شد','ok');
    }
  }catch(e){setMsg('خطا در ارتباط با دستگاه','bad')}
  $('saveBtn').disabled=false;
};
load();
</script></body></html>
)====";