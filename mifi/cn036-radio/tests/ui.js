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
 calls.push(opts.body.slice(33));return {ok:true,json:async()=>replies.shift()};
}
const ctx=vm.createContext({document,Option:Node,fetch,setInterval:()=>{},confirm:()=>true});
vm.runInContext(['candidates.js','radio.js'].map(f=>fs.readFileSync(f,'utf8')).join('\n'),ctx);
(async()=>{
 nodes.key.value='a'.repeat(32);
 const data={caps:'10000000005',active:'5',extra:'0'};
 replies.push(data,{...data,active:data.caps},{enabled:0},{enabled:1},{enabled:1},{enabled:0},{cells:[{index:0,band:3,mhz:20,state:2}]});
 await nodes.read.onclick();assert.deepEqual(inputs().map(i=>i.value),[1,3,41]);
 nodes.all.onclick();await nodes.apply.onclick();
 await nodes.on.onclick();nodes.combo.value='1+3+41';await nodes.block.onclick();
 await nodes.live.onclick();assert.equal(nodes.rows.children[0].children[2].textContent,'20 MHz');
 assert.deepEqual(calls,['info 0 0 0 0 0','bands 0 0 0 5 10000000005','readca 0 0 0 0 0','ca 0 0 0 0 1','readca 1 3 41 0 0','ca 1 3 41 1 0','live 0 0 0 0 0']);
 nodes.clear.onclick();await nodes.apply.onclick();assert.equal(calls.length,7);
 console.log('UI mock OK');
})();
