import {env,exports} from 'cloudflare:workers';
import {runInDurableObject} from 'cloudflare:test';
import {describe,it,expect} from 'vitest';
describe('Auto Power runtime',()=>{
 it('enrolls and starts with the native Workers fetch transport',async()=>{
  const stub=env.AUTO_POWER.getByName('runtime-native-fetch');
  const me=await runInDurableObject(stub,instance=>instance.core.api('/me','flx_live_'+'fixture'.repeat(6)));
  expect(me.ok).toBe(true);
  const created=await stub.enroll('flx_live_'+'fixture'.repeat(6));
  expect(created.status).toBe(201);
  const token=created.body.config.split('token=')[1].trim();
  expect((await stub.device(token,false)).body.code).toBe('device_ready');
  expect((await stub.device(token,true)).body.code).toBe('start_accepted');
 });
 it('rejects public power commands and cross-origin enrollment',async()=>{
  expect((await exports.default.fetch('https://bx.test/api/wake',{method:'POST'})).status).toBe(401);
  expect((await exports.default.fetch('https://bx.test/api/wake',{method:'POST',body:'{"action":"stop"}'})).status).toBe(400);
  expect((await exports.default.fetch('https://bx.test/api/owner/enroll',{method:'POST',headers:{Origin:'https://evil.test'}})).status).toBe(403);
 });
 it('stores encrypted credentials in SQLite and serializes a concurrent wake',async()=>{
  const stub=env.AUTO_POWER.getByName('runtime-one');
  await runInDurableObject(stub,instance=>{
   instance.core.upstream=async(url,init)=>{
    if(url.endsWith('/me'))return Response.json({data:{key:{scopes:['servers:read','servers:power']}}});
    if(url.endsWith('/console/status'))return Response.json({data:{object:'console_status',server_id:3602631,status:'stopped',node_ready:true}});
    expect(JSON.parse(init.body)).toEqual({signal:'start'});
    instance.powerCalls=(instance.powerCalls||0)+1;
    return Response.json({data:{object:'power_state',signal:'start',state:'queued'}},{status:202});
   };
  });
  const owner='flx_live_'+'fixture'.repeat(6);
  const created=await stub.enroll(owner);expect(created.status).toBe(201);
  const token=created.body.config.split('token=')[1].trim();
  const responses=await Promise.all([stub.device(token,true),stub.device(token,true)]);
  expect(responses.every(x=>x.status===202)).toBe(true);
  await runInDurableObject(stub,(instance,state)=>{
   expect(instance.powerCalls).toBe(1);
   const rows=state.storage.sql.exec('SELECT value FROM state').toArray();
   expect(JSON.stringify(rows)).not.toContain(owner);expect(JSON.stringify(rows)).not.toContain(token);
   expect(rows.length).toBe(2);
  });
  const separate=env.AUTO_POWER.getByName('runtime-two');
  expect((await separate.device(token,false)).status).toBe(401);
  expect((await stub.device(token,false)).body.code).toBe('device_ready');
 });
});
