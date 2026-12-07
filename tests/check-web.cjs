const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const elements = new Map();
function element(id) {
  if (!elements.has(id)) elements.set(id, {id, value:'', checked:false, disabled:false, hidden:false,
    classList:{contains: name=>name==='view'&&['overview','connection','plugin','compatibility','guide','downloads'].includes(id)},
    setAttribute(){},removeAttribute(){},addEventListener(){},append(){},click(){}});
  return elements.get(id);
}
const storage=()=>({getItem:()=>null,setItem(){},removeItem(){}});
const context=vm.createContext({document:{getElementById:element,querySelectorAll:()=>[],createElement:()=>element(Symbol())},
  location:{hash:''},localStorage:storage(),sessionStorage:storage(),addEventListener(){},clearTimeout(){},setTimeout:()=>0,
  URL,Blob,AbortSignal,navigator:{userAgent:'Test'},console});
vm.runInContext(fs.readFileSync('dist/app.js','utf8'),context);
const run=source=>vm.runInContext(source,context);
assert.equal(run("normalizeUrl('https://backend.example/')"),'https://backend.example');
for(const url of ['http://backend.example','https://user:password@backend.example/','https://backend.example/?token=secret','https://backend.example/path'])
  assert.throws(()=>run(`normalizeUrl(${JSON.stringify(url)})`));
assert.equal(run("ipv4('256.1.2.3')"),false);
assert.equal(run("ipv4('192.168.001.1')"),false);
assert.throws(()=>run("validateConfig({remote_ip:'1.2.3.4\\nenabled=true',console_ip:'192.168.1.100',remote_port:19132,listen_port:19132,enabled:true})"));
run("renderConfig({remote_ip:'192.0.2.10',console_ip:'192.168.1.100',remote_port:19132,listen_port:19132,enabled:false})");
assert.match(element('iniPreview').textContent,/enabled=false/);
assert.doesNotMatch(element('iniPreview').textContent,/Bearer|adminToken/);
assert.equal(element('downloadIni').disabled,false);
assert.equal(element('saveRemoteConfig').disabled,true);
console.log('Web: URL validation, INI generation, injection rejection and disconnected controls passed');
