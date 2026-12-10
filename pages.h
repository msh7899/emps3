#pragma once
// ================= صفحه‌ها =================

static const char CSS_PAGE[] PROGMEM = R"====(
[hidden]{display:none!important}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
:root{--bg:#0d1524;--card:#172236;--line:#2a3b55;--tx:#eef3fb;--mut:#92a5bd;--ac:#4fd1e5;--ok:#74c995;--warn:#f2c96d;--bad:#e5707c}
html{background:var(--bg)}
body{margin:0;min-height:100vh;display:flex;flex-direction:column;font-family:Tahoma,"Segoe UI",Arial,sans-serif;color:var(--tx);background:linear-gradient(180deg,#111d33 0,#0d1524 340px)}
.wrap{width:100%;max-width:820px;margin:0 auto;padding:14px;flex:1}
.top{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:10px;margin-bottom:6px}
.brand{font-size:21px;font-weight:bold;color:var(--ac)}
.brand small{display:block;font-size:11px;color:var(--mut);font-weight:normal;margin-top:2px}
.tabs{display:flex;gap:6px;background:#121c2f;border:1px solid var(--line);border-radius:12px;padding:4px}
.tabs a{color:var(--mut);text-decoration:none;padding:8px 14px;border-radius:9px;font-size:13px}
.tabs a.on{background:var(--ac);color:#07131e;font-weight:bold}
.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:16px;margin:12px 0;box-shadow:0 6px 20px #0003}
h3{margin:0 0 12px;font-size:15px;color:#7fdcec}
button{font-family:inherit;background:var(--ac);color:#07131e;border:0;padding:10px 14px;border-radius:10px;cursor:pointer;font-weight:bold;font-size:13px}
button:active{transform:scale(.97)}
button:disabled{opacity:.5;cursor:default}
button.sec{background:#33465e;color:var(--tx)}
button.del{background:var(--bad);color:#fff}
button.dl{background:var(--ok);color:#071b12}
button.pl{background:var(--warn);color:#241900}
.hint{font-size:11.5px;color:var(--mut);line-height:1.9}
.alert{background:#3a2530;border:1px solid #6b3340;color:#ffb8c0;border-radius:12px;padding:10px 14px;margin:10px 0;font-size:13px}
.alert.info{background:#1d3347;border-color:#2f5878;color:#b9e3f5}
.msg{min-height:20px;font-size:12.5px;text-align:center;margin:8px 0 0;white-space:pre-line;line-height:1.9}
.msg.ok{color:var(--ok)}.msg.bad{color:var(--bad)}.msg.mut{color:var(--mut)}
.bar{height:10px;border-radius:6px;background:#2a3b55;overflow:hidden}
.bar>div{height:100%;width:0;background:linear-gradient(90deg,var(--ac),var(--ok));transition:width .3s}
.foot{text-align:center;padding:18px 12px 24px;color:var(--mut);font-size:12px;line-height:2.1;border-top:1px solid #1d2b42;margin-top:12px}
.foot a{color:var(--ac);text-decoration:none;direction:ltr;display:inline-block}
.foot b{color:var(--tx);letter-spacing:.3px}
.foot .ver{font-size:10.5px;opacity:.7;direction:ltr}
.npTop{display:flex;justify-content:space-between;align-items:center}
.badge{font-size:11.5px;padding:4px 11px;border-radius:20px;background:#33465e;color:var(--mut)}
.badge.playing{background:#1f4a3a;color:var(--ok)}.badge.paused{background:#4a3f1d;color:var(--warn)}
.eq{display:inline-flex;gap:3px;align-items:flex-end;height:22px;direction:ltr}
.eq i{width:4px;height:100%;background:var(--ac);border-radius:2px;transform-origin:bottom;transform:scaleY(.2);animation:eq 1s ease-in-out infinite;animation-play-state:paused}
.eq i:nth-child(2){animation-delay:.25s}.eq i:nth-child(3){animation-delay:.5s}.eq i:nth-child(4){animation-delay:.15s}.eq i:nth-child(5){animation-delay:.4s}
body.playing .eq i{animation-play-state:running}
@keyframes eq{0%,100%{transform:scaleY(.2)}50%{transform:scaleY(1)}}
@media (prefers-reduced-motion:reduce){.eq i{animation:none}}
.npTitle{font-size:19px;font-weight:bold;text-align:center;margin:16px 6px 12px;word-break:break-word;line-height:1.6}
.prog{direction:ltr;height:7px;border-radius:5px;background:#2a3b55;overflow:hidden}
.prog>div{height:100%;width:0;background:var(--ac);border-radius:5px;transition:width .9s linear}
.times{direction:ltr;display:flex;justify-content:space-between;font-size:11.5px;color:var(--mut);margin-top:6px}
.ctrl{direction:ltr;display:flex;gap:14px;justify-content:center;align-items:center;margin-top:14px;flex-wrap:wrap}
.ctrl button.ic{width:52px;height:52px;border-radius:50%;font-size:19px;padding:0;background:#2a3b55;color:var(--tx)}
.ctrl button.ic.big{width:68px;height:68px;font-size:26px;background:var(--ac);color:#07131e}
.memRow{display:flex;justify-content:space-between;flex-wrap:wrap;gap:6px;margin-top:10px;font-size:13px;color:#d7e2ef}
.memRow b{color:var(--ac)}
.file{display:flex;justify-content:space-between;align-items:center;gap:8px;flex-wrap:wrap;padding:10px 8px;border-bottom:1px solid #2c3d56}
.file:last-child{border-bottom:0}
.file.cur{background:#1e3350;border-radius:10px}
.fname{display:flex;flex-direction:column;gap:2px;min-width:0;flex:1 1 180px}
.fname b{font-size:13.5px;word-break:break-word}.fname small{color:var(--mut);font-size:11px}
.fileActions{display:flex;gap:6px;flex-wrap:wrap}
.fileActions button{padding:7px 10px;font-size:12px}
input[type=file]{max-width:100%;color:#dce7f5;font-family:inherit}
.row{display:flex;justify-content:space-between;align-items:center;gap:10px;margin:16px 0 6px}
.row label{font-size:13.5px}
.val{color:#62d8e8;font-weight:bold;min-width:55px;text-align:left;direction:ltr}
input[type=range]{width:100%;accent-color:var(--ac);cursor:pointer}
.btns{display:flex;gap:8px;justify-content:center;flex-wrap:wrap;margin-top:14px}
.fld{margin:12px 0 4px;font-size:13px;display:block}
.inp{width:100%;margin-top:6px;background:#0f192b;border:1px solid var(--line);color:var(--tx);border-radius:10px;padding:11px 12px;font-size:14px;font-family:inherit;direction:ltr;text-align:left}
.inp:focus{outline:2px solid var(--ac);outline-offset:0}
.pwrow{display:flex;gap:8px;align-items:center}.pwrow .inp{margin-top:6px;flex:1}.pwrow button{margin-top:6px}
.savebar{position:sticky;bottom:0;background:linear-gradient(0deg,#0d1524 70%,#0d152400);padding:14px 0 8px;margin-top:6px}
.savebar .btns{margin-top:0}
.savebar button{min-width:130px;padding:12px 18px;font-size:14px}
.dirty{color:var(--warn);font-size:12px;text-align:center;margin-bottom:8px}
.ov{position:fixed;inset:0;background:#000c;display:flex;align-items:center;justify-content:center;padding:22px;z-index:20}
.ov>div{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:22px;max-width:420px;text-align:center;line-height:2;font-size:14px}
)====";