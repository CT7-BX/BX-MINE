import assert from 'node:assert/strict';
import {AutoPowerCore} from '../worker/auto-power-core.mjs';
const owner='flx_live_'+'fixture'.repeat(6);
const fixture=({state='stopped',powerError=null,scopes=['servers:read','servers:power']}={})=>{
 const values=new Map(),calls=[];let time=1_000_000;
 const storage={get:async k=>structuredClone(values.get(k)),put:async(k,v)=>{values.set(k,structuredClone(v));},delete:async k=>values.delete(k)};
 const upstream=async(url,init)=>{
  calls.push({url,init});assert.equal(init.headers.Authorization,'Bearer '+owner);assert.equal(init.redirect,'manual');
  if(url.endsWith('/me'))return Response.json({data:{key:{scopes}}});
  if(url.endsWith('/console/status'))return Response.json({data:{object:'console_status',server_id:3602631,status:state,node_ready:true}});
  assert.equal(url,'https://client.falixnodes.net/api/v2/servers/3602631/power');
  assert.deepEqual(JSON.parse(init.body),{signal:'start'});
  assert.match(init.headers['Idempotency-Key'],/^bx-auto-/);
  if(powerError)return Response.json({error:powerError},{status:403});
  return Response.json({data:{object:'power_state',signal:'start',state:'queued'}},{status:202});
 };
 return {core:new AutoPowerCore(storage,'1'.repeat(64),upstream,()=>time),values,calls,advance:n=>time+=n};
};
const enroll=async f=>{const r=await f.core.enroll(owner);assert.equal(r.status,201);assert.match(r.body.config,/^enabled=true\ntoken=[a-f0-9]{64}\n$/);return r.body.config.split('token=')[1].trim();};
{
 const f=fixture();const token=await enroll(f);
 assert.doesNotMatch(JSON.stringify([...f.values.values()]),new RegExp(owner));
 assert.doesNotMatch(JSON.stringify([...f.values.values()]),new RegExp(token));
 const results=await Promise.all(Array.from({length:12},()=>f.core.device(token,true)));
 assert.ok(results.every(r=>r.status===202));assert.equal(f.calls.filter(c=>c.url.endsWith('/power')).length,1);
 // Reconstructing the core from persistent state preserves the cooldown and credentials.
 const again=new AutoPowerCore(f.core.storage,'1'.repeat(64),f.core.upstream,f.core.now);
 assert.equal((await again.device(token,true)).status,202);
 assert.equal(f.calls.filter(c=>c.url.endsWith('/power')).length,1);
 assert.equal((await f.core.device(token,false)).body.code,'device_ready');
 assert.equal((await f.core.device('a'.repeat(64),true)).status,401);
 assert.equal((await f.core.revoke(owner)).status,200);
 assert.equal((await f.core.device(token,true)).status,401);
}
{
 const f=fixture({state:'running'}),token=await enroll(f);
 assert.equal((await f.core.device(token,true)).body.code,'already_running');
 assert.equal(f.calls.filter(c=>c.url.endsWith('/power')).length,0);
}
for(const state of ['starting','stopping','queued','transferring','installing','suspended','unknown']){
 const f=fixture({state}),token=await enroll(f);await f.core.device(token,true);
 assert.equal(f.calls.filter(c=>c.url.endsWith('/power')).length,0,state);
}
{
 const f=fixture({powerError:{code:'verification_required',action_url:'https://client.falixnodes.net/verify'}}),token=await enroll(f);
 const r=await f.core.device(token,true);assert.equal(r.status,403);assert.equal(r.body.code,'verification_required');
 await f.core.device(token,true);assert.equal(f.calls.filter(c=>c.url.endsWith('/power')).length,1);
}
{
 const f=fixture({powerError:{code:'verification_required',action_url:'https://attacker.invalid/'}}),token=await enroll(f);
 assert.equal((await f.core.device(token,true)).body.action_url,null);
}
{
 const f=fixture({scopes:['servers:read']});assert.equal((await f.core.enroll(owner)).status,403);assert.equal(f.values.size,0);
}
{
 const f=fixture();f.core.upstream=async()=>{throw Error(owner);};const r=await f.core.enroll(owner);
 assert.equal(r.status,502);assert.doesNotMatch(JSON.stringify(r),/flx_live_/);
}
{
 const f=fixture();let calls=0;
 f.core.upstream=async(url,init)=>{calls++;assert.equal(init.redirect,'manual');return new Response(null,{status:302,headers:{Location:'https://attacker.invalid/'}});};
 assert.equal((await f.core.enroll(owner)).status,502);
 assert.equal(calls,1);assert.equal(f.values.size,0);
}
{
 // Workers' native fetch checks its receiver. Exercise the default transport,
 // rather than replacing core.upstream as the protocol fixtures above do.
 const f=fixture(),originalFetch=globalThis.fetch;
 try{
  globalThis.fetch=function(url,init){
   assert.equal(this,globalThis,'The native transport must retain its global receiver');
   return f.core.upstream(url,init);
  };
  const core=new AutoPowerCore(f.core.storage,'1'.repeat(64));
  const created=await core.enroll(owner);assert.equal(created.status,201);
  const token=created.body.config.split('token=')[1].trim();
  assert.equal((await core.device(token,true)).body.code,'start_accepted');
  assert.equal(f.calls.filter(c=>c.url.endsWith('/power')).length,1);
 }finally{globalThis.fetch=originalFetch;}
}
console.log('Auto Power checks passed: encrypted credential storage, hashed capabilities, serialized start, persistent cooldown, running/busy states, native idle policy, revocation and verification handoff.');
