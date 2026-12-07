const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const elements = new Map(), writes=[], requests=[];
function element(id) {
  if (!elements.has(id)) elements.set(id, {id, value:'', checked:false, disabled:false, hidden:false,handlers:{},
    classList:{contains:name=>name==='view'&&['overview','connection','plugin','compatibility','guide','downloads'].includes(id)},
    setAttribute(){},removeAttribute(){},addEventListener(name,fn){this.handlers[name]=fn;},append(){},click(){}});
  return elements.get(id);
}
const actions=['start','stop','restart'].map(action=>Object.assign(element(action),{dataset:{action}}));
const storage=()=>({getItem:()=>null,setItem(k,v){writes.push([k,v]);},removeItem(){}});
const token='flx_live_'+'fixture'.repeat(6);
const context=vm.createContext({document:{getElementById:element,querySelectorAll:selector=>selector==='[data-action]'?actions:[],createElement:()=>element(Symbol())},
 location:{hash:'',protocol:'https:'},localStorage:storage(),sessionStorage:storage(),addEventListener(){},clearTimeout(){},setTimeout:()=>0,
 URL,Blob,AbortSignal,crypto:require('node:crypto').webcrypto,navigator:{userAgent:'Test'},console,
 fetch:async(url,init)=>{requests.push({url,init});return Response.json({data:{server_id:3602631,status:'sleeping',node_ready:true,resources:{memory:167772160},checked_at:'2026-12-07T11:30:00Z'}});}});
vm.runInContext(fs.readFileSync('dist/app.js','utf8'),context);
const run=source=>vm.runInContext(source,context);
(async()=>{
 assert.equal(requests.length,0);assert.ok(actions.every(b=>b.disabled));
 assert.equal(run("ipv4('256.1.2.3')"),false);
 assert.equal(run("ipv4('192.168.001.1')"),false);
 assert.throws(()=>run("validateConfig({remote_ip:'192.0.2.10',console_ip:'192.168.1.100',remote_port:19132,listen_port:19132,enabled:false})"));
 run("renderConfig({remote_ip:FALIX.ip,console_ip:'192.168.1.100',remote_port:FALIX.port,listen_port:19132,enabled:false})");
 assert.match(element('iniPreview').textContent,/remote_ip=167.235.93.185/);
 assert.match(element('iniPreview').textContent,/remote_port=24919/);
 assert.match(element('iniPreview').textContent,/enabled=false/);
 assert.doesNotMatch(element('iniPreview').textContent,/Bearer|flx_live_/);
 assert.equal(element('downloadIni').disabled,false);
 element('falixKey').value=token;
 await element('falixForm').handlers.submit({preventDefault(){}});
 assert.equal(requests.length,1);assert.equal(requests[0].url,'/api/falix/status');
 assert.equal(requests[0].init.headers.Authorization,'Bearer '+token);
 assert.equal(element('falixKey').value,'');assert.ok(actions.every(b=>!b.disabled));
 assert.equal(element('serverState').textContent,'Hibernando');
 assert.equal(element('hostResources').textContent,'160 MB');
 assert.ok(writes.every(x=>!JSON.stringify(x).includes(token)));
 element('disconnect').onclick();assert.ok(actions.every(b=>b.disabled));
 await assert.rejects(()=>run("falixApi('status')"));
 const profile=JSON.parse(fs.readFileSync('dist/server-profile.json','utf8'));
 assert.equal(run('FALIX.ip'),profile.remote_ip);assert.equal(run('FALIX.port'),profile.remote_port);
 console.log('Web checks passed: fixed destination, no automatic API calls, credential lifetime, owner gating and truthful host status.');
})().catch(e=>{console.error(e);process.exitCode=1;});
