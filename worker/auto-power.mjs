import {DurableObject} from 'cloudflare:workers';
import {AutoPowerCore} from './auto-power-core.mjs';
import {setupHtml,setupJs} from './auto-power-ui.mjs';

export class AutoPowerCoordinator extends DurableObject {
  constructor(ctx,env){
    super(ctx,env);
    ctx.storage.sql.exec('CREATE TABLE IF NOT EXISTS state (key TEXT PRIMARY KEY, value TEXT NOT NULL)');
    const sql=ctx.storage.sql;
    const storage={
      get:async key=>{const rows=sql.exec('SELECT value FROM state WHERE key=?',key).toArray();return rows.length?JSON.parse(rows[0].value):undefined;},
      put:async(key,value)=>{sql.exec('INSERT OR REPLACE INTO state(key,value) VALUES (?,?)',key,JSON.stringify(value));},
      delete:async key=>{sql.exec('DELETE FROM state WHERE key=?',key);}
    };
    this.core=new AutoPowerCore(storage,env.AUTO_POWER_ENCRYPTION_KEY);
  }
  enroll(key){return this.core.enroll(key);}
  revoke(key){return this.core.revoke(key);}
  device(token,wake){return this.core.device(token,wake);}
}
const headers={'Cache-Control':'no-store','X-Content-Type-Options':'nosniff','Referrer-Policy':'no-referrer',
  'Content-Security-Policy':"default-src 'none'; script-src 'self'; style-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'"};
const json=(body,status=200)=>Response.json(body,{status,headers});
export default {
  async fetch(request,env){
    const url=new URL(request.url);
    if(url.search)return json({code:'query_not_allowed'},400);
    if(request.method==='GET'&&(url.pathname==='/'||url.pathname==='/app.js'))return new Response(url.pathname==='/'?setupHtml:setupJs,{headers:{...headers,'Content-Type':url.pathname==='/'?'text/html; charset=utf-8':'text/javascript; charset=utf-8'}});
    if(url.pathname==='/healthz'&&request.method==='GET')return json({service:'BX-MINE Auto Power',server_id:3602631,owner_activation_required:true,idle_managed_by:'Falix',automatic_stop_commands:false,plugin_hardware_validated:false});
    const routes={'/api/owner/enroll':'enroll','/api/owner/revoke':'revoke','/api/wake':'wake','/api/device/status':'status'};
    if(!Object.hasOwn(routes,url.pathname))return json({code:'not_found'},404);
    if(request.method!=='POST')return json({code:'method_not_allowed'},405);
    const origin=request.headers.get('Origin');
    if((origin&&origin!==url.origin)||request.headers.get('Sec-Fetch-Site')==='cross-site')return json({code:'origin_denied'},403);
    // Requests carry only a bearer capability; no server ID, arbitrary URL or signal.
    let body='';const reader=request.body?.getReader();
    if(reader){let size=0;const chunks=[];for(;;){const {done,value}=await reader.read();if(done)break;size+=value.byteLength;if(size>8){await reader.cancel();return json({code:'invalid_body'},400);}chunks.push(value);}body=new TextDecoder().decode(Uint8Array.from(chunks.flatMap(x=>Array.from(x))));}
    if(!['','{}'].includes(body))return json({code:'invalid_body'},400);
    const auth=request.headers.get('Authorization')||'';
    const owner=url.pathname.startsWith('/api/owner/');
    const match=auth.match(owner?/^Bearer (flx_live_[A-Za-z0-9_-]{16,240})$/:/^Bearer ([a-f0-9]{64})$/);
    if(!match)return json({code:owner?'owner_key_required':'device_unauthorized'},401);
    if(!env?.AUTO_POWER||!env?.AUTO_POWER_ENCRYPTION_KEY)return json({code:'service_not_configured'},503);
    try{
      const controller=env.AUTO_POWER.getByName('server-3602631');
      const action=routes[url.pathname];
      const r=owner?await controller[action](match[1]):await controller.device(match[1],action==='wake');
      return json(r.body,r.status);
    }catch{return json({code:'service_unavailable',message:'Nao foi possivel confirmar a solicitacao.'},503);}
  }
};
