s=open('tama-home.html',encoding='utf8').read()
def cut(s,a,b,new):
    i=s.index(a);j=s.index(b,i);return s[:i]+new+s[j:]
def rep(s,a,b,n=1):
    assert s.count(a)==n,(s.count(a),a[:80]);return s.replace(a,b)
s=cut(s,'  /*AIT*/','/*/AIT*/',open('ait_site.js',encoding='utf8').read().rstrip().removesuffix('/*/AIT*/'))
s=cut(s,"  /* ===== เพื่อน: แต่ละคน","  function wearNow(){",open('cloud.js',encoding='utf8').read())
s=rep(s,"  var KEY='pocket-tuna-v2', MAXH=48, mem=null;","""  var SB_URL='https://ltqbquaazmspeludhabx.supabase.co',SB_KEY='sb_publishable_plLi9gVBXrKLe-8TUZY-gw_8Dt-Nh-B';
  var AKEY='pocket-tuna-acct',ACC=null;
  try{ACC=JSON.parse(localStorage.getItem(AKEY)||'null')}catch(e){}
  if(!ACC||typeof ACC.user!=='string'||typeof ACC.token!=='string')ACC=null;
  var KEY0='pocket-tuna-v2',KEY=ACC?KEY0+':'+ACC.user:KEY0, MAXH=48, mem=null;""")
s=rep(s,"  function save(){try{localStorage.setItem(KEY,JSON.stringify(S))}catch(e){}mem=S}","  function save(){try{localStorage.setItem(KEY,JSON.stringify(S))}catch(e){}mem=S;cloudSave()}")
s=rep(s,"    pushPet();\n","")
s=rep(s,"  buildOnb();buildBg();initEcon();initFr();if(!S.name)showOnb();","  buildOnb();buildBg();initEcon();if(!S.name)showOnb();")
s=rep(s,"  document.addEventListener('visibilitychange',function(){if(!document.hidden){decay();ui()}});","  document.addEventListener('visibilitychange',function(){if(!document.hidden){decay();ui()}});\n  boot();")
s=rep(s,"          <label>ชื่อสัตว์เลี้ยง</label>","""          <label>บัญชี</label>
          <div class="rw" style="align-items:center"><span id="ac-name" style="flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis"></span><button class="btn" id="ac-btn"></button></div>
          <small id="ac-sync"></small>
          <div id="cal-box"><label>ปฏิทิน → แจ้งเตือนที่บอร์ด</label>
          <div class="rw" style="align-items:center"><input id="cal-in" placeholder="วางลิงก์ .ics จาก Google / Apple" autocapitalize="off" spellcheck="false" style="flex:1;min-width:0"><button class="btn" id="cal-save">บันทึก</button></div>
          <small id="cal-st"></small></div>
          <label>ชื่อสัตว์เลี้ยง</label>""")
s=rep(s,"      if(document.activeElement!==$('nm-in'))$('nm-in').value=S.name||'';","      if(document.activeElement!==$('nm-in'))$('nm-in').value=S.name||'';\n      $('ac-name').textContent=ACC?ACC.display:'ยังไม่ได้ล็อกอิน';$('cal-box').hidden=!ACC;if(ACC&&!CAL.loaded)calLoad();$('ac-btn').textContent=ACC?'ออกจากระบบ':'ล็อกอิน';\n      $('ac-sync').textContent=!ACC?'ตอนนี้เซฟอยู่ในเครื่องนี้เท่านั้น':CL.err?CL.err:CL.ok?'เซฟบนคลาวด์ล่าสุด '+ago(CL.ok):'กำลังซิงก์กับคลาวด์…';")
s=rep(s,'      <div class="ovl full" id="onb" hidden>','''      <div class="ovl full" id="auth" hidden style="z-index:10;justify-content:center">
        <div class="onh">Pocket Tuna</div>
        <small style="text-align:center;color:#aeb7f5">ล็อกอินเพื่อเซฟสัตว์เลี้ยงไว้บนคลาวด์ เล่นต่อได้ทุกเครื่อง</small>
        <input id="au-user" maxlength="16" placeholder="ชื่อผู้ใช้ (3–16 ตัว)" autocomplete="username" autocapitalize="off" spellcheck="false" aria-label="ชื่อผู้ใช้" style="flex:none">
        <small id="au-chk" role="status" style="min-height:1.2em;margin-top:-4px;font-size:11px"></small>
        <input id="au-pin" maxlength="8" inputmode="numeric" pattern="[0-9]*" type="password" placeholder="รหัสตัวเลข 8 หลัก" autocomplete="current-password" aria-label="รหัสตัวเลข 8 หลัก" style="flex:none">
        <small id="au-msg" role="status" style="color:#ffb4a4;min-height:1.5em;text-align:center"></small>
        <button class="btn go" id="au-in">เข้าสู่ระบบ</button>
        <button class="btn" id="au-reg">สมัครบัญชีใหม่</button>
        <button class="btn" id="au-guest" style="background:none;color:#aeb7f5">เล่นโดยไม่ล็อกอิน</button>
        <small style="text-align:center;color:#8f98d6">ลืมรหัสแล้วกู้คืนเองไม่ได้ · อย่าใช้รหัสเดียวกับบัญชีสำคัญ</small>
      </div>
      <div class="ovl full" id="onb" hidden>''')
s=rep(s,"headers:{apikey:SB_KEY,Authorization:'Bearer '+SB_KEY,'Content-Type':'application/json'}","headers:{apikey:SB_KEY,'Content-Type':'application/json'}")
s=rep(s,'<meta name="claude:viewport-fit-sides" content="cover">','')
assert 'claude.use' not in s
doc='<!doctype html>\n<html lang="th">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">\n<meta name="theme-color" content="#0a0c22">\n<link rel="manifest" href="manifest.webmanifest">\n<link rel="apple-touch-icon" href="icon-180.png">\n<link rel="icon" href="icon-192.png">\n<meta name="apple-mobile-web-app-capable" content="yes">\n<meta name="mobile-web-app-capable" content="yes">\n<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">\n<meta name="apple-mobile-web-app-title" content="Pocket Tuna">\n<title>Pocket Tuna</title>\n<style>html{color-scheme:light}body{margin:0;font:14px system-ui,sans-serif}img{max-width:100%}</style>\n</head>\n<body>\n'+s+'\n</body>\n</html>\n'
open('site/index.html','w',encoding='utf8').write(doc);print('ok',len(doc))
