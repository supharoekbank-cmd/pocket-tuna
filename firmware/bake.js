const {chromium}=require('playwright');const fs=require('fs');
(async()=>{const b=await chromium.launch();const p=await b.newPage({viewport:{width:420,height:600},deviceScaleFactor:1.5});
p.on('pageerror',e=>console.log('ERR',e.message));
await p.goto('file:///home/claude/pocket-tuna/index.html');await p.waitForTimeout(1500);
await p.evaluate(()=>[...document.querySelectorAll('button')].find(b=>b.textContent.includes('เล่นโดยไม่ล็อกอิน')).click());await p.waitForTimeout(600);
await p.evaluate(()=>document.querySelector('.og[data-s=otter]').click());
await p.evaluate(()=>[...document.querySelectorAll('button')].find(b=>b.textContent.includes('ฟักไข่เลย')).click());await p.waitForTimeout(1200);
await p.evaluate(()=>{const s=document.getElementById('screen');s.style.width='240px';s.style.height='284px';s.style.setProperty('--k','1');
  const st=document.createElement('style');st.id='bk';document.head.appendChild(st);});
const today=new Date(Date.now()+7*3600e3).toISOString().slice(0,10);
const sample={v:1,ts:Date.now()+9e9,todo:[{id:'a',t:'ซื้อนมพรุ่งนี้',tm:'17:00',due:today,done:false,ts:1},{id:'b',t:'ส่งการบ้าน',due:'',done:false,ts:2},{id:'c',t:'รดน้ำต้นไม้',done:true,doneAt:1,ts:3}],
  ev:[{id:'e1',t:'ไปหาหมอฟัน',d:today,tm:'15:30'},{id:'e2',t:'ประชุมผู้ปกครอง',d:today,tm:'18:00'}],
  water:{cup:250,goal:2000,log:{[today]:750}},alarms:[{id:'x',tm:'06:30',l:'ตื่นไปโรงเรียน',on:true,days:[1,2,3,4,5]},{id:'y',tm:'08:00',l:'',on:false,days:[0,6]}]};
const empty={v:1,ts:Date.now()+9e9+1,todo:[],ev:[],water:{cup:250,goal:2000,log:{}},alarms:[]};
await p.evaluate(()=>document.getElementById('bk').textContent='#screen{--k:1!important;border:0!important;border-radius:0!important;width:240px!important;height:284px!important;aspect-ratio:auto!important;max-width:none!important}');
const css=async c=>{await p.evaluate(c=>document.getElementById('bk').textContent='#screen{--k:1!important;border:0!important;border-radius:0!important;width:240px!important;height:284px!important;aspect-ratio:auto!important;max-width:none!important}'+c,c);await p.waitForTimeout(150)};
const open=async i=>{await p.evaluate(()=>{const h=document.getElementById('ap-home');if(!document.getElementById('app').hidden)h.click()});await p.waitForTimeout(300);
  if(i>=0){await p.evaluate(i=>document.querySelectorAll('#hm-grid .happ')[i].click(),i);await p.waitForTimeout(600)}};
const NOTITLE=['todo','sched','alarm','timer_sw','timer_cd'];
const shot=async(n,id)=>{if(NOTITLE.includes(n))await p.evaluate(()=>document.getElementById('ap-t').style.visibility='hidden');const r=await p.evaluate(()=>{const b=document.getElementById('screen').getBoundingClientRect();return [b.x,b.y]});await p.screenshot({path:'bk_'+n+'.png',clip:{x:r[0],y:r[1],width:240,height:284}});await p.evaluate(()=>document.getElementById('ap-t').style.visibility='')};
const rects=async sels=>p.evaluate(sels=>{const o={};const base=document.getElementById('screen').getBoundingClientRect();for(const s of sels){o[s]=[...document.querySelectorAll(s)].filter(e=>e.offsetParent).map(e=>{const r=e.getBoundingClientRect();return [+(r.x-base.x).toFixed(1),+(r.y-base.y).toFixed(1),+r.width.toFixed(1),+r.height.toFixed(1)]})}return o},sels);
const G={};
// --- shells (data empty except where layout needs it)
await p.evaluate(u=>window.__appsAdopt(u),sample);
await open(-1);G.home=await rects(['#hm-time','#hm-date','#hm-sub','.happ i','.happ span']);
const XI={menu:'<rect x="4" y="4" width="6.5" height="6.5" rx="1.8"/><rect x="13.5" y="4" width="6.5" height="6.5" rx="1.8"/><rect x="4" y="13.5" width="6.5" height="6.5" rx="1.8"/><rect x="13.5" y="13.5" width="6.5" height="6.5" rx="1.8"/>',
 game:'<rect x="2.5" y="7" width="19" height="11" rx="5.5"/><path d="M7.5 10.5v4M5.5 12.5h4"/><circle cx="15.5" cy="11.5" r=".6"/><circle cx="17.8" cy="13.8" r=".6"/>',
 friends:'<circle cx="9" cy="8.5" r="3.2"/><path d="M3.5 19.5a5.5 5.5 0 0 1 11 0M15.5 5.6a3 3 0 0 1 0 5.8M17 14.2a5 5 0 0 1 3.5 5.3"/>',
 gear:'<circle cx="12" cy="12" r="3"/><path d="M12 3v3M12 18v3M3 12h3M18 12h3M5.6 5.6l2.1 2.1M16.3 16.3l2.1 2.1M5.6 18.4l2.1-2.1M16.3 7.7l2.1-2.1"/>'};
const tile=(ic,lab,c)=>{const b=document.createElement('button');b.className='happ';b.style.setProperty('--c',c);b.innerHTML='<i><svg viewBox="0 0 24 24">'+ic+'</svg></i><span>'+lab+'</span>';return b};
// page 1: clock + 3 big buttons
await p.evaluate(XI=>{const g=document.getElementById('hm-grid');const t=[...g.querySelectorAll('.happ')];t.forEach((e,i)=>{if(i!==0&&i!==2)e.style.display='none'});
 t[2].querySelector('span').textContent='งาน·นัด';
 const b=document.createElement('button');b.className='happ';b.id='hm-menu';b.style.setProperty('--c','#cfd6ff');b.innerHTML='<i><svg viewBox="0 0 24 24">'+XI.menu+'</svg></i><span>เมนู</span>';g.appendChild(b)},XI);
await css('.hm-grid{grid-template-columns:repeat(3,1fr)!important;gap:0 6px!important;margin-top:34px!important}.happ{gap:6px!important;font-size:15px!important;font-weight:700}.happ i{width:64px!important;height:64px!important;border-radius:20px!important}.happ svg{width:34px!important;height:34px!important}');
G.home1=await rects(['#hm-time','#hm-date','#hm-sub','.happ i','.happ span']);
await css('.hm-grid{grid-template-columns:repeat(3,1fr)!important;gap:0 6px!important;margin-top:34px!important}.happ{gap:6px!important;font-size:15px!important;font-weight:700}.happ i{width:64px!important;height:64px!important;border-radius:20px!important}.happ svg{width:34px!important;height:34px!important}#hm-time,#hm-date,#hm-sub{visibility:hidden}');await shot('home','home');
await p.screenshot({path:'home1_full.png',clip:await p.evaluate(()=>{const b=document.getElementById('screen').getBoundingClientRect();return {x:b.x,y:b.y,width:240,height:284}})});
await p.evaluate(()=>{const t=[...document.querySelectorAll('#hm-grid .happ')];t.forEach(e=>e.style.display='');t[2].querySelector('span').textContent='งาน';document.getElementById('hm-menu').remove()});
await css('');
const AP={chat:1,todo:2,sched:3,water:4,alarm:5,timer:6,walkie:7};
await css('#ap-clk{visibility:hidden}');
await open(AP.todo);G.todo=await rects(['.arow2','.ack','.atx','.atag','.achip','.amic','.ab ar .ib','.abar .ib','#ap-clk','#ap-t']);
await css('#ap-clk{visibility:hidden}.alist{visibility:hidden}');await shot('todo','app');
await open(AP.sched);G.sched=await rects(['.anav .nv','.anl','.anl small','.arow2','.atm','.atx','.arow2 .ib']);
await css('#ap-clk{visibility:hidden}.alist{visibility:hidden}.anl{color:transparent}.anl small{display:none}');await shot('sched','app');
await open(AP.water);G.water=await rects(['.acup','.acup i','.abig','.awin small','.arow3 .abtn','.arow3 .ib','.acol','.acol i','.acol span','.astep span','.astep .ib']);
await css('#ap-clk{visibility:hidden}.acup i,.acol i{visibility:hidden}.abig,.awin small,.acol span,.astep span,.arow3 .abtn{color:transparent!important}');await shot('water','app');
await open(AP.alarm);G.alarm=await rects(['.aalarm','.aat b','.aat small','.asw']);
await css('#ap-clk{visibility:hidden}.alist{visibility:hidden}');await shot('alarm','app');
await css('');await open(AP.alarm);await p.evaluate(()=>document.querySelector('.aat').click());await p.waitForTimeout(400);
G.alarmed2=await rects(['.atc .ib','.atc b','.atcol','.adays button','.arow3 .ib','.arow3 .abtn']);
await css('#ap-clk{visibility:hidden}.atc b{color:transparent}.adays button{color:transparent!important;background:rgba(255,255,255,.1)!important}');await shot('alarmed2','app');
await css('');await p.evaluate(()=>[...document.querySelectorAll('.abtn')].find(b=>b.textContent=='ยกเลิก').click());await p.waitForTimeout(300);
await p.evaluate(()=>document.querySelector('.abar .ib').click());await p.waitForTimeout(400);
G.alarmed=await rects(['.atc .ib','.atc b','.atcol','.adays button','.arow3 .ib','.arow3 .abtn']);
await css('#ap-clk{visibility:hidden}.atc b{color:transparent}.adays button{color:transparent!important;background:rgba(255,255,255,.1)!important}');await shot('alarmed','app');
await css('');await p.evaluate(()=>[...document.querySelectorAll('.abtn')].find(b=>b.textContent=='ยกเลิก').click());await p.waitForTimeout(300);
await open(AP.timer);G.timer=await rects(['.aseg button','.aclock','.alaps','.arow3 .abtn']);
await css('#ap-clk{visibility:hidden}.aclock,.arow3 .abtn,.alaps{color:transparent!important}.aseg button{color:transparent!important;background:none!important}');await shot('timer_sw','app');
await css('');await p.evaluate(()=>document.querySelectorAll('.aseg button')[1].click());await p.waitForTimeout(300);G.timer_cd=await rects(['.aseg button','.aclock','.apre button','.astep .ib','.arow3 .abtn']);
await css('#ap-clk{visibility:hidden}.aclock,.arow3 .abtn,.apre button{color:transparent!important}.apre button{background:rgba(255,255,255,.1)!important}.aseg button{color:transparent!important;background:none!important}');await shot('timer_cd','app');
await css('');await p.evaluate(()=>document.querySelectorAll('.aseg button')[0].click());
await open(AP.walkie);await css('#ap-clk{visibility:hidden}#ap-b{visibility:hidden}');await shot('walkie','app');
await open(AP.chat);await css('#ap-clk{visibility:hidden}#ap-b{visibility:hidden}');await shot('chat','app');
await p.evaluate(XI=>{document.getElementById('ap-t').textContent='เมนู';const A=document.getElementById('app');A.style.setProperty('--c','#cfd6ff');const B=document.getElementById('ap-b');B.style.visibility='visible';B.innerHTML='';
 const g=document.createElement('div');g.className='hm-grid';g.id='mn-grid';
 const L=[["<path d=\"M3 12c3-5 9-6 14-3l4-3v12l-4-3c-5 3-11 2-14-3z\"/><circle cx=\"8\" cy=\"11\" r=\"1\"/>",'ทูน่า','#ff9fbd'],["<path d=\"M4 6h16v10H10l-4 4v-4H4z\"/><path d=\"M8 11h.5M12 11h.5M16 11h.5\"/>",'คุยกัน','#c39bff'],["<rect x=\"5\" y=\"4\" width=\"14\" height=\"17\" rx=\"2\"/><path d=\"m8 10 2 2 4-4M8 16h8\"/>",'งาน·นัด','#8fe0a8'],["<path d=\"M12 3c3 4.5 6 7.5 6 11a6 6 0 0 1-12 0c0-3.5 3-6.5 6-11z\"/><path d=\"M9 15a3 3 0 0 0 3 3\"/>",'ดื่มน้ำ','#5fd3ff'],["<circle cx=\"12\" cy=\"13\" r=\"7\"/><path d=\"M12 9v4l3 2M4 5l3-2M20 5l-3-2\"/>",'ปลุก·เวลา','#ffd166'],["<rect x=\"7\" y=\"7\" width=\"10\" height=\"15\" rx=\"2\"/><path d=\"M10 7V2M10 11h4M10 14h4M10 17h4\"/>",'วอ','#7ce0c3'],[XI.game,'มินิเกม','#ff9f8a'],[XI.friends,'เพื่อน','#f3a6ff'],[XI.gear,'ตั้งค่า','#aeb7f5']];
 L.forEach(a=>{const b=document.createElement('button');b.className='happ';b.style.setProperty('--c',a[2]);b.innerHTML='<i><svg viewBox="0 0 24 24">'+a[0]+'</svg></i><span>'+a[1]+'</span>';g.appendChild(b)});B.appendChild(g)},XI);
await css('#ap-clk{visibility:hidden}#mn-grid{grid-template-columns:repeat(3,1fr)!important;gap:6px 6px!important;margin:8px 10px 0!important}#mn-grid .happ{gap:3px!important;font-size:12.5px!important}#mn-grid .happ i{width:54px!important;height:54px!important;border-radius:17px!important}#mn-grid .happ svg{width:29px!important;height:29px!important}');
G.menu=await rects(['#mn-grid .happ i','#mn-grid .happ span']);await shot('menu','app');
await p.evaluate(()=>{document.getElementById('ap-b').innerHTML=''});await css('#ap-clk{visibility:hidden}#ap-b{visibility:hidden}');
await p.evaluate(()=>{document.getElementById('ap-t').textContent='ตั้งค่า';document.getElementById('app').style.setProperty('--c','#aeb7f5')});await shot('settings','app');
await open(AP.todo);await p.evaluate(u=>window.__appsAdopt(u),empty);await css('');await shot('todo_empty_ref','app');
fs.writeFileSync('geom.json',JSON.stringify(G,null,0));
await b.close();})();
