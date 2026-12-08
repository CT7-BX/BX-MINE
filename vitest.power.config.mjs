import {cloudflareTest} from '@cloudflare/vitest-plugin';
import {defineConfig} from 'vitest/config';
import {Response as NetworkResponse} from 'miniflare';
export default defineConfig({
  plugins:[cloudflareTest({main:'./worker/auto-power.mjs',miniflare:{
    compatibilityDate:'2026-12-07',compatibilityFlags:['nodejs_compat'],
    bindings:{AUTO_POWER_ENCRYPTION_KEY:'1'.repeat(64)},
    durableObjects:{AUTO_POWER:{className:'AutoPowerCoordinator',useSQLite:true}},
    // Keep the runtime's native fetch: the fixture replaces the network only.
    // This catches receiver errors hidden by core.upstream test doubles.
    outboundService:async request=>{
      const url=new URL(request.url);
      if(url.origin!=='https://client.falixnodes.net')throw Error('Unexpected test egress');
      const json=(data,status=200)=>NetworkResponse.json({data},{status});
      if(request.headers.get('Authorization')!=='Bearer flx_live_'+'fixture'.repeat(6))return new NetworkResponse(null,{status:401});
      if(request.method==='GET'&&url.pathname==='/api/v2/me')return json({key:{scopes:['servers:read','servers:power']}});
      if(request.method==='GET'&&url.pathname==='/api/v2/servers/3602631/console/status')return json({object:'console_status',server_id:3602631,status:'stopped',node_ready:true});
      if(request.method==='POST'&&url.pathname==='/api/v2/servers/3602631/power'&&(await request.text())==='{"signal":"start"}'&&request.headers.has('Idempotency-Key'))return json({object:'power_state',signal:'start',state:'queued'},202);
      throw Error('Unexpected test request');
    }
  }})],test:{include:['tests/auto-power.runtime.test.mjs']}
});
