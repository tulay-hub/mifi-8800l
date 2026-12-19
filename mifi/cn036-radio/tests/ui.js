const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
class Node {
 constructor(){this.children=[];this.value=''}
 append(...items){this.children.push(...items)}
 replaceChildren(){this.children=[]}
 add(o){this.append(o)}
 insertRow(){let n=new Node();this.append(n);return n}
 insertCell(){return this.insertRow()}
}
const html=fs.readFileSync('radio.html','utf8');
const nodes=Object.fromEntries([...html.matchAll(/id="(.*?)"/g)].map(m=>[m[1],new Node()]));
const inputs=()=>nodes.bands.children.flatMap(l=>l.children).filter(i=>i.type==='checkbox');
const document={getElementById:id=>nodes[id],createElement:()=>new Node(),querySelectorAll:q=>inputs().filter(i=>!q.includes(':checked')||i.checked)};
let calls=[],replies=[];
async function fetch(url,opts){
 assert.equal(url,'/cgi/radio.cgi');assert.equal(opts.method,'POST');assert.equal(opts.headers['X-Radio'],'1');
 calls.push(opts.body.slice(opts.body.indexOf(' ')+1));return {ok:true,json:async()=>replies.shift()};
}
const ctx=vm.createContext({document,Option:Node,fetch,setInterval:()=>{},confirm:()=>true});
vm.runInContext(['candidates.js','radio.js'].map(f=>fs.readFileSync(f,'utf8')).join('\n'),ctx);
(async()=>{
 nodes.key.value='a'.repeat(32);
 const original='05'+'00'.repeat(7)+'02'+'00'.repeat(23),b3='04'+'00'.repeat(31);
 const data={caps:original,active:original,initial:original};
 const cells=[{index:-1,band:3,mhz:10,state:2},{index:1,band:3,mhz:20,state:2}];
 replies.push(data,{...data,active:b3},data,{enabled:null,cells},{cells});
 await nodes.read.onclick();assert.deepEqual(inputs().map(i=>i.value),[1,3,66]);
 nodes.single.checked=true;nodes.single.onchange();
 inputs()[1].checked=true;inputs()[1].onchange();await nodes.apply.onclick();
 assert.equal(calls[1],'bands 0 0 0 '+original+' '+b3);
 nodes.restore.onclick();await nodes.apply.onclick();assert.equal(calls[2],'bands 0 0 0 '+b3+' '+original);
 nodes.combo.value='1+3';await nodes.fill.onclick();assert.deepEqual(inputs().filter(i=>i.checked).map(i=>i.value),[1,3]);
 await nodes.getGlobal.onclick();assert(nodes.off.disabled);assert(nodes.global.textContent.includes('B3 + B3'));
 nodes.key.value='12345678';
 await nodes.live.onclick();assert.equal(nodes.rows.children[0].children[2].textContent,'10 MHz');
 nodes.clear.onclick();await nodes.apply.onclick();assert.equal(calls.length,5);
 console.log('UI mock OK');
})();
