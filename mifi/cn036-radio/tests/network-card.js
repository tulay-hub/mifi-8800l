const assert=require("node:assert/strict"),fs=require('node:fs'),vm=require('node:vm');
let s=fs.readFileSync('screen/NetworkCard.qml','utf8');
const ctx={logged:true};vm.createContext(ctx);
vm.runInContext(s.slice(s.indexOf('function operatorName'),s.indexOf('function refresh')),ctx);
const now=Math.floor(Date.now()/1000);
ctx.render(now+' 460 11 3 -68 110');
assert.deepEqual([ctx.carrier,ctx.band,ctx.power,ctx.snr],['中国电信','B3','-68','11']);
ctx.render(now+' 460 1 41 -102 -20');
assert.deepEqual([ctx.carrier,ctx.band,ctx.power,ctx.snr],['中国联通','B41','-102','-2']);
for(const x of ['', 'broken', (now-22)+' 460 11 3 -68 110']){
 ctx.render(x);assert.deepEqual([ctx.band,ctx.power,ctx.snr],['--','--','--']);
}
console.log('network card data tests OK');
