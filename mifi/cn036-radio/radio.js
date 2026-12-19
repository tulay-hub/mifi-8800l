'use strict';
const el=id=>document.getElementById(id);
const errors={auth:'管理密钥错误',busy:'设备正忙，请稍后重试',library:'固件接口不可用',invalid_or_stale:'频段选择无效或配置已变更，请重新读取',stale:'状态已变化，请重新查询',restored:'写入未通过回读，已恢复原值',restore_failed:'恢复失败，请立即重新核查配置',unsupported:'该组合包含基带未报告的频段',nas_read:'频段偏好读取失败，请重新读取',ca_unavailable:'无法确认聚合开关，未写入',snapshot:'初始频段保存失败',qmi_init:'基带暂未返回数据，请稍后重试',empty:'请至少选择一个频段',combo:'组合格式不合法'};
let caps='',active='',initial='',busy=false;
function note(msg,bad=false){el('notice').textContent=msg;el('notice').className=bad?'bad':''}
async function request(op,ids=[0,0,0],old=0,value=0){
 const key=el('key').value;
 if(!/^(?:[0-9]{8}|[0-9a-f]{32})$/.test(key))throw Error('请输入 8 位数字口令或 32 位密钥');
 const r=await fetch('/cgi/radio.cgi',{method:'POST',cache:'no-store',headers:{'Content-Type':'text/plain','X-Radio':'1'},body:[key,op,...ids,old.toString(16),value.toString(16)].join(' ')});
 if(!r.ok)throw Error('后台 HTTP '+r.status);
 const d=await r.json();if(d.error)throw Error(errors[d.error]||'设备查询失败 · '+d.error);
 return d;
}
async function task(fn,poll=false){
 if(busy)return;busy=el('panel').disabled=true;
 if(!poll)note('正在读取或核验设置…');
 try{const msg=await fn();if(!poll)note(msg||'已读取')}
 catch(e){note(e.message,true);el('poll').checked=false}
 finally{busy=el('panel').disabled=false}
}
// Raw little-endian NAS bytes, preserving B66 and higher without JS number truncation.
function list(m){
 const result=[];
 for(let i=0;i<m.length;i+=2){
  const v=parseInt(m.slice(i,i+2),16);
  for(let j=0;j<8;j++)if(v&(1<<j))result.push(i*4+j+1);
 }
 return result;
}
function mask(ids){
 const bytes=new Uint8Array(caps.length/2);
 for(const n of ids)bytes[(n-1)>>3]|=1<<((n-1)%8);
 return Array.from(bytes,b=>b.toString(16).padStart(2,'0')).join('');
}
const names=m=>list(m).map(n=>'B'+n).join('、')||'无';
const selected=()=>Array.from(document.querySelectorAll('#bands input:checked'),i=>+i.value);
function summary(){
 const ids=selected();
 el('selection').textContent='待应用 · '+names(mask(ids));
 el('apply').disabled=!ids.length||mask(ids)===active;
}
function choose(m){
 const ids=list(m);
 for(const i of document.querySelectorAll('#bands input'))i.checked=ids.includes(+i.value);
 if(ids.length>1){el('multi').checked=true;el('single').checked=false}
 summary();
}
function render(d){
 if(!/^(?:[a-f0-9]{16}|[a-f0-9]{64})$/.test(d.caps)||d.active.length!==d.caps.length||d.initial.length!==d.caps.length)throw Error('设备与页面版本不匹配，请强制刷新');
 caps=d.caps;active=d.active;initial=d.initial;
 el('controls').disabled=false;
 el('summary').textContent='当前允许 · '+names(active);
 const root=el('bands');root.replaceChildren();
 for(const [label,filter] of [['FDD / 补充下行',n=>n<33||n>=65],['TDD',n=>n>=33&&n<65]]){
  const group=list(caps).filter(filter);if(!group.length)continue;
  const title=document.createElement('strong');title.textContent=label;root.append(title,document.createElement('br'));
  for(const n of group){
   const l=document.createElement('label'),i=document.createElement('input');i.type='checkbox';i.value=n;
   i.onchange=()=>{if(el('single').checked&&i.checked)choose(mask([n]));else summary()};
   l.append(i,' B'+n);root.append(l);
  }
  root.append(document.createElement('br'));
 }
 choose(active);
 el('shortcuts').replaceChildren();
 const allowed=Array.from(list(caps));
 for(const ids of [[1],[3],[5],[8],[1,3],[3,5],[1,3,5]]){
  if(!ids.every(n=>allowed.includes(n)))continue;
  const b=document.createElement('button');b.textContent='B'+ids.join(' + B');
  b.onclick=()=>{el('single').checked=ids.length===1;el('multi').checked=ids.length!==1;choose(mask(ids))};
  el('shortcuts').append(b);
 }
 el('preset').length=1;
 candidates.filter(g=>g.every(n=>allowed.includes(n))).forEach(g=>el('preset').add(new Option('B'+g.join(' + B'),g.join('+'))));
}
async function apply(){
 const next=mask(selected());
 if(!selected().length)throw Error('请先读取配置并选择至少一个频段');
 if(next===active)return '频段没有变化';
 if(!confirm('允许频段将从 '+names(active)+' 改为 '+names(next)+'。本次开机有效，可能断网，继续吗？'))return '已取消';
 render(await request('bands',undefined,active,next));return '已回读确认 · '+names(active)+'。请稍后刷新载波查看实际驻留。';
}
function combo(){
 const raw=el('combo').value;
 if(!/^([1-9]\d?\+){1,2}[1-9]\d?$/.test(raw))throw Error('请输入 1+3 或 1+3+5 这样的组合');
 return raw.split('+').map(Number);
}
function observed(cells){
 const current=cells.filter(c=>c.state===2);
 if(!current.some(c=>c.index<0))return '未上报主载波';
 return (current.length>1?'聚合已激活':'未观察到激活的副载波')+' · '+current.map(c=>c.band?'B'+c.band:'未知').join(' + ');
}
async function ca(global,value){
 const ids=global?[0,0,0]:combo();if(ids.length===2)ids.push(0);
 const label=global?'全局 CA':'B'+el('combo').value.split('+').join(' + B'),state=el(global?'global':'state');
 const buttons=global?['on','off']:['allow','block'];
 for(const id of buttons)el(id).disabled=true;
 state.textContent=label+' · 正在查询';
 const res=await request('readca',ids);
 if(res.enabled!==0&&res.enabled!==1){
  state.textContent=label+' 开关不可读，已禁用写入。当前网络 · '+observed(res.cells||[]);
  draw(res.cells||[]);return state.textContent;
 }
 const old=res.enabled;
 for(const id of buttons)el(id).disabled=false;
 const show=v=>state.textContent=label+(v?' · 已启用':' · 已禁用');
 show(old);if(value===undefined||value===old)return state.textContent;
 if(!confirm('确认'+(value?'开启 ':'禁用 ')+label+'？可能短时断网。'))return '已取消';
 state.textContent=label+' · 等待回读';
 show((await request('ca',ids,old,value)).enabled);return state.textContent;
}
function draw(cells){
 el('rows').replaceChildren();el('time').textContent=new Date().toLocaleTimeString()+' · '+observed(cells);
 for(const c of cells){
  const row=el('rows').insertRow();
  for(const text of [c.index<0?'主载波':'副载波 '+c.index,c.band?'B'+c.band:'未知',c.mhz?c.mhz+' MHz':'未知',c.pci,c.earfcn,['未配置','未激活','已激活'][c.state]||'未知'])row.insertCell().textContent=text;
 }
}
async function live(){draw((await request('live')).cells);return el('time').textContent}
const actions={read:async()=>{render(await request('info'));return '已读取频段和基带能力'},apply,live,getGlobal:()=>ca(true),on:()=>ca(true,1),off:()=>ca(true,0),check:()=>ca(false),allow:()=>ca(false,1),block:()=>ca(false,0)};
for(const [id,fn] of Object.entries(actions))el(id).onclick=()=>task(fn);
el('all').onclick=()=>choose(caps);el('clear').onclick=()=>choose('');el('restore').onclick=()=>choose(initial);
el('preset').onchange=()=>{el('combo').value=el('preset').value;el('state').textContent='待查询'};
el('combo').oninput=()=>{el('preset').value='';el('state').textContent='待查询'};
setInterval(()=>{if(el('poll').checked&&!document.hidden)task(live,true)},5000);

el('single').onchange=()=>choose(selected().length===1?mask(selected()):'');
el('fill').onclick=()=>task(()=>{
 const ids=combo();
 if(!caps)throw Error('请先读取当前配置');
 if(!ids.every(n=>list(caps).includes(n)))throw Error('所选频段不在允许列表内');
 choose(mask(ids));return '已填入上方选择区，请确认后点应用频段';
});
