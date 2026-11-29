  /* ===== บัญชี + คลาวด์ (Supabase RPC) ===== */
  window.__social=true;var VIS=null;
  var CL={busy:false,dirty:false,last:0,timer:null,ok:0,err:''};
  function rpc(fn,args,keep){return fetch(SB_URL+'/rest/v1/rpc/'+fn,{method:'POST',keepalive:!!keep,headers:{apikey:SB_KEY,Authorization:'Bearer '+SB_KEY,'Content-Type':'application/json'},body:JSON.stringify(args||{})}).then(function(r){if(!r.ok)throw new Error('http '+r.status);return r.json()})}
  function r10(v){return Math.round(cl(+v||0)/10)*10}
  function petSummary(){var w=wearNow();return{n:String(S.name).slice(0,10),sp:S.species,born:S.born,st:S.stage||0,h:w.h||'',s:w.s||'',a:w.a||'',mood:state(),bg:BGK,form:(S.stage||0)>=3?(S.form||''):'',dead:!!S.dead,died:S.dead?S.dead.ts:0,food:r10(S.food),fun:r10(S.fun),energy:r10(S.energy),clean:r10(S.clean)}}
  function cloudSave(now,keep){
    if(!ACC)return;CL.dirty=true;if(CL.busy)return;
    var wait=30000-(Date.now()-CL.last);
    if(!now&&wait>0){if(!CL.timer)CL.timer=setTimeout(function(){CL.timer=null;cloudSave(true)},wait);return}
    CL.busy=true;CL.dirty=false;CL.last=Date.now();
    rpc('tama_save',{p_user:ACC.user,p_token:ACC.token,p_save:S,p_summary:(S.name?petSummary():null)},keep).then(function(r){
      CL.busy=false;
      if(r&&r.ok){CL.ok=Date.now();CL.err=''}else if(r&&r.err==='auth'){logout(true);return}else CL.err='บันทึกขึ้นคลาวด์ไม่สำเร็จ';
      if(CL.dirty)cloudSave()},function(){CL.busy=false;CL.err='ออฟไลน์ จะลองบันทึกใหม่'});
  }
  /* ----- ซิงก์ข้อมูลแอป (todo ตาราง น้ำ ปลุก) ----- */
  window.__accUser=function(){return ACC?ACC.user:''};window.__accName=function(){return ACC?ACC.display:''};
  var APS={t:null,busy:false};
  function appsPush(){if(!ACC||!window.__appsData)return;var u=window.__appsData();if(!u)return;APS.busy=true;
    rpc('tama_apps_save',{p_user:ACC.user,p_token:ACC.token,p_apps:u}).then(function(){APS.busy=false},function(){APS.busy=false})}
  window.__appsSync=function(){if(!ACC)return;clearTimeout(APS.t);APS.t=setTimeout(appsPush,3000)};
  function appsPull(){if(!ACC)return;rpc('tama_apps_get',{p_user:ACC.user,p_token:ACC.token}).then(function(r){
    if(!r||!r.ok||!window.__appsData)return;var loc=window.__appsData(),ct=r.apps&&+r.apps.ts||0;
    if(ct>(loc?loc.ts:0))window.__appsAdopt(r.apps);else if(loc&&loc.ts>ct)appsPush()},function(){})}
  function fixPet(p){
    if(!p||typeof p!=='object'||p.v!==2)return null;
    if(!SP[p.species])p.species='cat';p.name=String(p.name||'').slice(0,10);
    ['food','fun','energy','clean'].forEach(function(k){p[k]=cl(+p[k]||0)});
    p.born=+p.born||Date.now();p.ts=+p.ts||Date.now();p.stage=Math.max(0,Math.min(4,p.stage|0));
    if(!p.cnt)p.cnt={feed:0,play:0,bath:0,med:0,poke:0,sick:0};if(!Array.isArray(p.hist))p.hist=[];
    if(!p.wear)p.wear=JSON.parse(JSON.stringify(WEAR_DEF));if(!p.lifespan)p.lifespan=32;
    return p;
  }
  function adopt(p){S=p;eggT=0;sigT=0;eat=0;playT=0;bathT=0;medT=0;danceT=0;save();$('onb').hidden=!!S.name;if(!S.name)showOnb();decay();ui()}
  function showAuth(m){$('auth').hidden=false;$('au-msg').textContent=m||''}
  function authErr(r){var e=r&&r.err;return e==='taken'?'ชื่อนี้มีคนใช้แล้ว ลองชื่ออื่น':e==='bad_user'?'ชื่อผู้ใช้ต้องยาว 3–16 ตัว ห้ามเว้นวรรคและสัญลักษณ์พิเศษ':e==='bad_pin'?'รหัสต้องเป็นตัวเลข 8 หลัก':e==='locked'?'ใส่รหัสผิดหลายครั้ง ลองใหม่ในอีก '+(r.wait||15)+' นาที':e==='wrong'?'ชื่อผู้ใช้หรือรหัสไม่ถูกต้อง'+(r.left!=null?' (เหลืออีก '+r.left+' ครั้ง)':''):e==='full'?'ระบบรับสมัครเต็มแล้ว':'เกิดข้อผิดพลาด ลองใหม่'}
  var auBusy=false;
  function doAuth(reg){
    if(auBusy)return;var u=$('au-user').value.trim(),p=$('au-pin').value.trim();
    if(u.length<3){showAuth('ชื่อผู้ใช้ต้องยาวอย่างน้อย 3 ตัว');return}
    if(!/^[0-9]{8}$/.test(p)){showAuth('รหัสต้องเป็นตัวเลข 8 หลัก');return}
    auBusy=true;showAuth('กำลังเชื่อมต่อ…');
    rpc(reg?'tama_register':'tama_login',{p_user:u,p_pin:p}).then(function(r){
      auBusy=false;if(!r||!r.ok){showAuth(authErr(r));return}
      var guest=S;ACC={user:r.user,token:r.token,display:u};try{localStorage.setItem(AKEY,JSON.stringify(ACC))}catch(e){}
      KEY=KEY0+':'+ACC.user;mem=null;
      var loc=fixPet(load()),cs=fixPet(r.save),nx;
      if(cs&&(!loc||cs.ts>=loc.ts))nx=cs;else if(loc)nx=loc;
      else if(reg&&guest&&guest.name&&!guest.dead)nx=guest;else nx=newPet('cat','');
      $('auth').hidden=true;$('au-pin').value='';adopt(nx);econ();daily();cloudSave(true);toast('สวัสดี '+u);setTimeout(inbox,1500);if(window.__appsReload)window.__appsReload();appsPull();
    },function(){auBusy=false;showAuth(location.protocol==='file:'?'เปิดจากไฟล์ในเครื่องล็อกอินไม่ได้ ให้เปิดผ่านลิงก์ supharoekbank-cmd.github.io/pocket-tuna':'เชื่อมต่อไม่ได้ ตรวจอินเทอร์เน็ตแล้วลองใหม่')});
  }
  function logout(expired){
    ACC=null;try{localStorage.removeItem(AKEY)}catch(e){}KEY=KEY0;mem=null;if(window.__appsReload)window.__appsReload();
    var p=fixPet(load())||newPet('cat','');if(!$('ovl').hidden)closeOv();adopt(p);showAuth(expired?'ต้องล็อกอินใหม่อีกครั้ง':'');
  }
  var PADOPT=0;function petPull(){if(!ACC||CL.busy)return;rpc('tama_load',{p_user:ACC.user,p_token:ACC.token}).then(function(r){var cs=r&&r.ok?fixPet(r.save):null;if(cs&&cs.ts>Math.max(CL.last||0,PADOPT)+2000){PADOPT=cs.ts;adopt(cs)}},function(){})}
  setInterval(function(){if(!document.hidden)petPull()},60000);
  /* ===== ปฏิทิน (อ่านอย่างเดียว) → บอร์ดแจ้งเตือน ===== */
  var CAL={loaded:false};
  function calFn(force){return fetch(SB_URL+'/functions/v1/cal-sync',{method:'POST',headers:{apikey:SB_KEY,'Content-Type':'application/json'},body:JSON.stringify({user:ACC.user,token:ACC.token,force:!!force})}).then(function(r){return r.json()})}
  function calMsg(t,c){var e=$('cal-st');if(e){e.textContent=t;e.style.color=c||''}}
  function calLoad(){if(!ACC||CAL.loaded)return;CAL.loaded=true;rpc('tama_cal_get',{p_user:ACC.user,p_token:ACC.token}).then(function(r){if(!r||!r.ok)return;
    if(document.activeElement!==$('cal-in'))$('cal-in').value=(r.urls||[])[0]||'';
    calMsg(!(r.urls||[]).length?'วางลิงก์ปฏิทิน แล้วนัดจะไปเตือนที่บอร์ด':r.err2?'อ่านปฏิทินไม่ได้: '+r.err2:'เชื่อมแล้ว · '+r.n+' นัดใน 15 วันข้างหน้า')},function(){})}
  function calSave(){if(!ACC)return;var v=$('cal-in').value.trim();calMsg('กำลังบันทึก…');
    rpc('tama_cal_set',{p_user:ACC.user,p_token:ACC.token,p_urls:v?[v]:[]}).then(function(r){
      if(!r||!r.ok){calMsg(r&&r.err==='bad_url'?'ลิงก์ต้องขึ้นต้นด้วย https:// หรือ webcal://':'บันทึกไม่สำเร็จ','#ffb4a4');return}
      if(!v){calMsg('ยกเลิกการเชื่อมปฏิทินแล้ว');return}
      calMsg('กำลังอ่านปฏิทิน…');calFn(true).then(function(c){
        if(c&&c.ok&&!c.err)calMsg('เชื่อมแล้ว · '+(c.ev||[]).length+' นัดใน 15 วันข้างหน้า','#8fe0a8');else calMsg('อ่านปฏิทินไม่ได้'+(c&&c.err?': '+c.err:'')+' · ตรวจลิงก์อีกครั้ง','#ffb4a4')},function(){calMsg('อ่านปฏิทินไม่ได้ ลองใหม่','#ffb4a4')})
    },function(){calMsg('ออฟไลน์ ลองใหม่','#ffb4a4')})}
  function boot(){
    $('cal-save').onclick=calSave;
    $('au-in').onclick=function(){doAuth(false)};
    var chkT;$('au-user').addEventListener('input',function(){clearTimeout(chkT);var u=$('au-user').value.trim(),el=$('au-chk');el.textContent='';if(u.length<3)return;
      chkT=setTimeout(function(){rpc('tama_check',{p_user:u}).then(function(r){if($('au-user').value.trim()!==u)return;
        if(!r||!r.valid){el.style.color='#ffb4a4';el.textContent='ใช้ได้ 3–16 ตัว ห้ามเว้นวรรคและสัญลักษณ์พิเศษ'}
        else if(r.free){el.style.color='#8fe0a8';el.textContent='✓ ชื่อนี้ว่าง สมัครได้'}
        else{el.style.color='#ffd166';el.textContent='ชื่อนี้มีคนใช้แล้ว · ถ้าเป็นของคุณให้กดเข้าสู่ระบบ'}},function(){})},400)});$('au-reg').onclick=function(){doAuth(true)};
    $('au-guest').onclick=function(){$('auth').hidden=true;try{localStorage.setItem(AKEY+'-guest','1')}catch(e){}};
    $('ac-btn').onclick=function(){if(ACC)logout(false);else{closeOv();showAuth('')}};
    document.addEventListener('visibilitychange',function(){if(document.hidden&&ACC&&CL.dirty&&!CL.busy)cloudSave(true,true);if(document.hidden&&APS.t){clearTimeout(APS.t);APS.t=null;appsPush()}else if(!document.hidden){appsPull();petPull()}});
    if(!ACC){var g=null;try{g=localStorage.getItem(AKEY+'-guest')}catch(e){}if(!g)showAuth('');return}
    setTimeout(calLoad,2000);
    CL.busy=true;var ts0=S.ts||0,had=!!S.name;
    rpc('tama_load',{p_user:ACC.user,p_token:ACC.token}).then(function(r){
      CL.busy=false;if(r&&r.err==='auth'){logout(true);return}
      var cs=r&&r.ok?fixPet(r.save):null;if(cs&&(!had||cs.ts>ts0))adopt(cs);
      cloudSave(true);setTimeout(inbox,1500);setTimeout(appsPull,300)},function(){CL.busy=false;CL.err='ออฟไลน์ ใช้ข้อมูลในเครื่อง'});
  }
  /* ===== เพื่อน ===== */
  var FR={rows:[],state:'load',t:0};
  var MOODN={happy:'อารมณ์ดี',hungry:'หิว',sleep:'หลับอยู่',sick:'ป่วย',sad:'เหงา',dirty:'ตัวเลอะ',tired:'ง่วง',angry:'โกรธ',sulk:'งอน',sorrow:'เสียใจ',cry:'ร้องไห้',coax:'อ้อน',dead:'จากไปแล้ว'};
  function loadFr(){
    if(Date.now()-FR.t<30000)return;FR.t=Date.now();
    rpc('tama_friends',{}).then(function(a){FR.state='ok';FR.rows=(Array.isArray(a)?a:[]).map(function(x){var s=x&&x.s&&typeof x.s==='object'?x.s:{};s._u=String((x&&x.u)||'').slice(0,16);s._k=String((x&&x.k)||'');s.likes=(x&&x.l)|0;s.ts=Date.parse(x&&x.t)||0;return s});renderFr()},
      function(){FR.state='off';renderFr()});
  }
  function inbox(){if(!ACC)return;rpc('tama_inbox',{p_user:ACC.user,p_token:ACC.token}).then(function(r){if(r&&r.ok&&r.coins>0)addCoins(r.coins,'ของขวัญจาก '+(r.from||[]).join(', '))},function(){})}
  function renderVisit(B){
    var r=VIS;if(!r||!SP[r.sp]){closeP();return}
    var c=document.createElement('canvas');c.width=240;c.height=284;c.className='vis';var o=ctx;ctx=c.getContext('2d');ctx.imageSmoothingEnabled=false;
    scene(mode(),BGS[r.bg]?r.bg:'garden');
    var sg=Math.max(0,Math.min(4,r.st|0)),K=STAGES[sg].K,sc=Math.max(1,Math.round(3*K*2)/2),N=Math.round(32*sc),bf=document.createElement('canvas');bf.width=bf.height=N;var g=bf.getContext('2d');
    g.drawImage(sprite(r.sp,sc),0,0);faceOn(g,0,0,r.sp,r.dead?'sleep':(MOODN[r.mood]?r.mood:'happy'),false,0,sc);
    if(!r.dead)g.drawImage(outfit(r.sp,'',{h:String(r.h||''),s:String(r.s||''),a:String(r.a||'')},sc),0,0);
    var tn=FTINT[r.form];if(tn&&!r.dead){g.globalCompositeOperation='source-atop';g.fillStyle=tn;g.fillRect(0,0,N,N);g.globalCompositeOperation='source-over'}
    var w=r.form==='chubby'?Math.round(N*1.15):N;elp(120,226,Math.round(w*.4),5,'rgba(0,0,0,.2)');ctx.globalAlpha=r.dead?.5:1;ctx.drawImage(bf,0,0,N,N,120-w/2,226-N,w,N);ctx.globalAlpha=1;
    ctx=o;B.appendChild(c);
    var mine=!!ACC&&r._k===ACC.user,info=el('div','card');info.appendChild(el('b',null,r.n.slice(0,10)));
    info.appendChild(el('div',null,SP[r.sp].n+' · '+STAGES[sg].n+(r.form&&FORMS[r.form]&&sg>=3?' · '+FORMS[r.form].n:'')+' · ของ '+r._u));
    var lk=el('div',null,'❤ '+(r.likes||0)+' คนมาลูบ');info.appendChild(lk);B.appendChild(info);
    if(mine){B.appendChild(el('small',null,'นี่คือบ้านของคุณเอง'));return}
    if(!ACC){B.appendChild(el('small',null,'ล็อกอินก่อนถึงจะลูบหรือให้ของขวัญได้'));return}
    var rw=el('div','rw'),b1=el('button','btn go','ลูบหัว ❤'),b2=el('button','btn','ให้ของขวัญ 20 🪙');rw.appendChild(b1);rw.appendChild(b2);B.appendChild(rw);
    b1.onclick=function(){b1.disabled=true;rpc('tama_like',{p_user:ACC.user,p_token:ACC.token,p_to:r._k}).then(function(x){
      if(x&&x.ok){r.likes=x.likes;lk.textContent='❤ '+x.likes+' คนมาลูบ';qAdd('like');addCoins(5,'ลูบสัตว์เพื่อน')}else toast(x&&x.err==='already'?'วันนี้ลูบตัวนี้ไปแล้ว พรุ่งนี้มาใหม่นะ':'ลูบไม่สำเร็จ')},function(){b1.disabled=false;toast('เชื่อมต่อไม่ได้')})};
    b2.onclick=function(){if(!spend(20))return;b2.disabled=true;rpc('tama_gift',{p_user:ACC.user,p_token:ACC.token,p_to:r._k,p_coins:20}).then(function(x){
      if(x&&x.ok){toast('ส่งของขวัญให้ '+r._u+' แล้ว');renderP()}else{S.coins+=20;save();b2.disabled=false;toast(x&&x.err==='limit'?'วันนี้ส่งของขวัญครบ 5 ครั้งแล้ว':'ส่งไม่สำเร็จ คืนเหรียญแล้ว');renderP()}},function(){S.coins+=20;save();b2.disabled=false;toast('เชื่อมต่อไม่ได้ คืนเหรียญแล้ว')})};
  }
  function ago(ts){var m=Math.max(0,(Date.now()-(+ts||0))/6e4);return m<2?'เมื่อสักครู่':m<60?Math.round(m)+' นาทีที่แล้ว':m<1440?Math.round(m/60)+' ชม.ที่แล้ว':Math.round(m/1440)+' วันที่แล้ว'}
  function renderFr(){
    var el=$('ov-fr');if(!el||$('ovl').hidden||ovPage!=='fr')return;loadFr();var top=el.scrollTop;el.innerHTML='';
    function note(t){var c=document.createElement('div');c.className='card';var s=document.createElement('small');s.textContent=t;c.appendChild(s);el.appendChild(c)}
    if(FR.state==='load'){note('กำลังโหลดรายชื่อเพื่อน…');return}
    if(FR.state==='off'){note('โหลดรายชื่อไม่ได้ ตรวจอินเทอร์เน็ตแล้วเปิดหน้านี้ใหม่');return}
    if(!ACC)note('ล็อกอินก่อน (ตั้งค่า → บัญชี) สัตว์ของคุณถึงจะขึ้นในรายชื่อนี้');
    var rows=FR.rows.filter(function(r){return r&&SP[r.sp]&&typeof r.n==='string'});
    rows.forEach(function(r){r._me=!!ACC&&r._u.toLowerCase()===ACC.user});
    rows.sort(function(a,b){return a._me?-1:b._me?1:b.ts-a.ts});
    if(!rows.length){note('ยังไม่มีใครโชว์สัตว์เลี้ยง ส่งลิงก์ให้เพื่อนมาเลี้ยงด้วยกัน');return}
    rows.forEach(function(r){
      var sg=STAGES[Math.max(0,Math.min(4,r.st|0))],mine=r._me,dead=!!r.dead;
      var row=document.createElement('div');row.className='fr'+(mine?' me':'');row.style.cursor='pointer';row.onclick=function(){VIS=r;openP('visit')};
      var c=document.createElement('canvas');c.width=c.height=64;var g=c.getContext('2d');
      g.drawImage(sprite(r.sp,2),0,0);faceOn(g,0,0,r.sp,dead?'sleep':(MOODN[r.mood]?r.mood:'happy'),false,0,2);
      if(!dead)g.drawImage(outfit(r.sp,'',{h:String(r.h||''),s:String(r.s||''),a:String(r.a||'')},2),0,0);
      if(dead)c.style.opacity=.45;
      var bx=document.createElement('div');bx.className='frb';
      var t1=document.createElement('b');t1.textContent=r.n.slice(0,10)+(mine?' (ของคุณ)':'');
      var t2=document.createElement('small'),end=dead?(+r.died||r.ts||Date.now()):Date.now();
      t2.textContent=SP[r.sp].n+' · '+sg.n+' · '+fmtAge(Math.max(0,end-(+r.born||end)))+(mine?'':' · ของ '+r._u);
      var t3=document.createElement('small');t3.textContent='❤ '+(r.likes||0)+' · '+(dead?'จากไปแล้ว':(MOODN[r.mood]||'อารมณ์ดี'))+' · '+ago(r.ts)+' · แตะเพื่อไปเยี่ยม';
      bx.appendChild(t1);bx.appendChild(t2);
      if(!dead){var bars=document.createElement('div');bars.className='frbar';[['food','#ff9f43'],['fun','#ff6b9a'],['energy','#ffd447'],['clean','#5fd3ff']].forEach(function(k){
        var o=document.createElement('i'),f=document.createElement('u');f.style.width=cl(+r[k[0]]||0)+'%';f.style.background=k[1];o.appendChild(f);bars.appendChild(o)});bx.appendChild(bars)}
      bx.appendChild(t3);row.appendChild(c);row.appendChild(bx);el.appendChild(row)});
    el.scrollTop=top;
  }

