import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import worker from '../.release/worker.mjs';
const fetch = (path,init) => worker.fetch(new Request('https://bx-mine.example'+path,init));
const homepage=await fetch('/');
assert.equal(homepage.status,200);
assert.match(homepage.headers.get('content-type'),/^text\/html/);
assert.equal(await homepage.text(),await fs.readFile('dist/index.html','utf8'));
for (const [route,file] of [['/app.js','app.js'],['/styles.css','styles.css'],['/compatibility.json','compatibility.json']]) {
  const response=await fetch(route);
  assert.equal(response.status,200);
  assert.equal(await response.text(),await fs.readFile('dist/'+file,'utf8'));
}
const head=await fetch('/app.js',{method:'HEAD'});
assert.equal(await head.text(),'');
assert.equal((await fetch('/app.js',{headers:{'If-None-Match':head.headers.get('etag')}})).status,304);
assert.equal((await fetch('/api/control',{method:'POST'})).status,405);
assert.equal((await fetch('/api/status')).status,404);
assert.equal((await fetch('/api/falix/status')).status,401);
assert.equal((await fetch('/api/falix/power',{method:'POST'})).status,401);
assert.equal((await fetch('/api/falix/servers/77')).status,404);
assert.equal((await (await fetch('/server-profile.json')).json()).server_id,3602631);
assert.equal((await fetch('/not-a-file')).status,404);
assert.equal((await fetch('/__proto__')).status,404);
const download=await fetch('/downloads/BX-MINE-v0.1-projeto.zip');
assert.deepEqual(Buffer.from(await download.arrayBuffer()),await fs.readFile('dist/downloads/BX-MINE-v0.1-projeto.zip'));
assert.equal((await (await fetch('/healthz')).json()).minecraft_server_hosted,false);
console.log('Worker checks passed: assets, ZIP, HEAD, ETag, method restrictions and truthful health.');
