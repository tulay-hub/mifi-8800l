'use strict';
const el=id=>document.getElementById(id);
const errors={auth:'管理密钥错误',busy:'设备正忙，请稍后重试',library:'固件接口不可用',invalid_or_stale:'频段选择无效或配置已变更，请重新读取',stale:'状态已变化，请重新查询',restored:'写入未通过回读，已恢复原值',restore_failed:'恢复失败，请立即重新核查配置',unsupported:'该组合包含基带未报告的频段',band_read:'频段回读失败，未能确认当前配置',ca_read:'基带未返回有效的开关状态',combo:'组合格式不合法'};
let caps=0,active=0,initial=null,busy=false;
function note(msg,bad=false){el('notice').textContent=msg;el('notice').className=bad?'bad':''}
async function request(op,ids=[0,0,0],old=0,value=0){
 const key=el('key').value;
 if(!/^[0-9a-f]{32}$/.test(key))throw Error('请填写本次构建的 32 位密钥');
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
function list(m){return Array.from({length:43},(_,i)=>i+1).filter(n=>Math.floor(m/2**(n-1))%2)}
const names=m=>list(m).map(n=>'B'+n).join('、')||'无';
function render(d){
 caps=parseInt(d.caps,16);active=parseInt(d.active,16);if(initial===null)initial=active;
 el('summary').textContent='当前允许 '+names(active)+(d.extra==='0'?'':'。B43 以上不修改，额外掩码 0x'+d.extra);
 const root=el('bands');root.replaceChildren();
 for(const [label,filter] of [['FDD / 补充下行',n=>n<33],['TDD',n=>n>=33]]){
  const group=list(caps).filter(filter);if(!group.length)continue;
  const title=document.createElement('strong');title.textContent=label;root.append(title,document.createElement('br'));
  for(const n of group){const l=document.createElement('label'),i=document.createElement('input');i.type='checkbox';i.value=n;i.checked=list(active).includes(n);l.append(i,' B'+n);root.append(l)}
  root.append(document.createElement('br'));
 }
 el('preset').length=1;
 candidates.filter(g=>g.every(n=>list(caps).includes(n))).forEach(g=>el('preset').add(new Option('B'+g.join(' + B'),g.join('+'))));
}
function choose(mask){for(const i of document.querySelectorAll('#bands input'))i.checked=list(mask).includes(+i.value)}
async function apply(){
 const next=Array.from(document.querySelectorAll('#bands input:checked')).reduce((m,i)=>m+2**(+i.value-1),0);
 if(!next)throw Error('请先读取配置并选择至少一个频段');
 if(next===active)return '频段没有变化';
 if(!confirm('允许频段将从 '+names(active)+' 改为 '+names(next)+'。可能断网，继续吗？'))return '已取消';
 render(await request('bands',undefined,active,next));return '已写入并核对频段';
}
async function ca(global,value){
 const raw=el('combo').value;
 if(!global&&!/^([1-9]\d?\+){1,2}[1-9]\d?$/.test(raw))throw Error('请输入 1+3 或 1+3+5 这样的组合');
 const ids=global?[0,0,0]:raw.split('+').map(Number);if(ids.length===2)ids.push(0);
 const label=global?'全局 CA':'B'+raw.split('+').join(' + B'),state=el(global?'global':'state');
 state.textContent=label+' · 未确认';
 const old=(await request('readca',ids)).enabled;
 const show=v=>state.textContent=label+(v?' · 已启用':' · 已禁用');
 show(old);if(value===undefined||value===old)return state.textContent;
 if(!confirm('确认'+(value?'开启 ':'禁用 ')+label+'？可能短时断网。'))return '已取消';
 state.textContent=label+' · 等待回读';
 show((await request('ca',ids,old,value)).enabled);return '回读结果为 '+state.textContent;
}
async function live(){
 el('rows').replaceChildren();el('time').textContent='等待基带回复';
 const d=await request('live');
 el('time').textContent=new Date().toLocaleTimeString()+(d.cells.length?' · 基带返回的载波':' · 未上报载波，建议下载时重试');
 for(const c of d.cells){
  const row=el('rows').insertRow();
  for(const text of [c.index<0?'主载波':'副载波 '+c.index,c.band?'B'+c.band:'未知',c.mhz?c.mhz+' MHz':'未知',c.pci,c.earfcn,['未配置','未激活','已激活'][c.state]||'未知'])row.insertCell().textContent=text;
 }
 return el('time').textContent;
}
const actions={read:async()=>{render(await request('info'));return '已读取频段和基带能力'},apply,live,getGlobal:()=>ca(true),on:()=>ca(true,1),off:()=>ca(true,0),check:()=>ca(false),allow:()=>ca(false,1),block:()=>ca(false,0)};
for(const [id,fn] of Object.entries(actions))el(id).onclick=()=>task(fn);
el('all').onclick=()=>choose(caps);el('clear').onclick=()=>choose(0);el('restore').onclick=()=>choose(initial||0);
el('preset').onchange=()=>{el('combo').value=el('preset').value;el('state').textContent='待查询'};
el('combo').oninput=()=>{el('preset').value='';el('state').textContent='待查询'};
setInterval(()=>{if(el('poll').checked&&!document.hidden)task(live,true)},5000);
