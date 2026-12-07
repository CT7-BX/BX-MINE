// Only this server and these operations are reachable. No credential is persisted.
const FALIX_BASE = 'https://client.falixnodes.net/api/v2/servers/3602631';
const PRIVATE_HEADERS = {'Content-Type':'application/json; charset=utf-8',
  'Cache-Control':'no-store', 'X-Content-Type-Options':'nosniff',
  'Referrer-Policy':'no-referrer', 'Vary':'Origin, Authorization'};
const jsonResponse = (body,status=200,extra={}) => new Response(JSON.stringify(body),{status,headers:{...PRIVATE_HEADERS,...extra}});
async function readLimited(stream,limit) {
  if(!stream)return '';
  const reader=stream.getReader(),chunks=[];let size=0;
  while(true){const {done,value}=await reader.read();if(done)break;size+=value.byteLength;if(size>limit){await reader.cancel();throw new RangeError('Body too large');}chunks.push(value);}
  const bytes=new Uint8Array(size);let offset=0;for(const chunk of chunks){bytes.set(chunk,offset);offset+=chunk.byteLength;}
  return new TextDecoder().decode(bytes);
}
function verificationLink(value) {
  try { const u=new URL(value); return u.origin==='https://client.falixnodes.net'&&!u.username&&!u.password?u.href:null; } catch { return null; }
}
export async function handleFalix(request, upstream=globalThis.fetch) {
  const url=new URL(request.url), path=url.pathname;
  const route={'/api/falix/status':{method:'GET',suffix:'/console/status'},
    '/api/falix/logs':{method:'GET',suffix:'/console/log?lines=40'},
    '/api/falix/power':{method:'POST',suffix:'/power'}}[path];
  if(!route)return jsonResponse({error:'Rota inexistente.'},404);
  if(request.method!==route.method)return jsonResponse({error:'Método não permitido.'},405,{Allow:route.method});
  if(url.search)return jsonResponse({error:'Parâmetros não permitidos.'},400);
  const origin=request.headers.get('Origin');
  if((origin&&origin!==url.origin)||request.headers.get('Sec-Fetch-Site')==='cross-site')return jsonResponse({error:'Origem não permitida.'},403);
  const match=(request.headers.get('Authorization')||'').match(/^Bearer (flx_live_[A-Za-z0-9_-]{16,240})$/);
  if(!match)return jsonResponse({error:'Conecte a chave de API Falix do proprietário.',code:'authentication_required'},401);
  const token=match[1];
  const redact=s=>String(s).replaceAll(token,'[oculto]').replace(/flx_live_[A-Za-z0-9_-]+/g,'[oculto]').slice(0,4000);
  const init={method:route.method,headers:{Accept:'application/json',Authorization:'Bearer '+token},
    redirect:'error',signal:AbortSignal.timeout(20000)};
  if(route.method==='POST') {
    if(!request.headers.get('Content-Type')?.toLowerCase().startsWith('application/json'))return jsonResponse({error:'Envie JSON.'},415);
    if(Number(request.headers.get('Content-Length')||0)>1024)return jsonResponse({error:'Solicitação muito grande.'},413);
    let text,body;
    try {text=await readLimited(request.body,1024);body=JSON.parse(text);}catch(e){return jsonResponse({error:e instanceof RangeError?'Solicitação muito grande.':'JSON inválido.'},e instanceof RangeError?413:400);}
    if(!body||Array.isArray(body)||Object.keys(body).length!==1||!['start','stop','restart'].includes(body.action))return jsonResponse({error:'Ação inválida.'},400);
    const idempotency=request.headers.get('Idempotency-Key');
    if(!idempotency||!/^bx-[A-Za-z0-9-]{16,80}$/.test(idempotency))return jsonResponse({error:'Identificador de ação inválido.'},400);
    init.headers['Content-Type']='application/json';init.headers['Idempotency-Key']=idempotency;
    init.body=JSON.stringify({signal:body.action});
  }
  try {
    const response=await upstream(FALIX_BASE+route.suffix,init);
    const raw=await readLimited(response.body,262144);
    let payload;try{payload=JSON.parse(raw);}catch{return jsonResponse({error:'A host retornou uma resposta inválida.'},502);}
    if(!response.ok) {
      const retry=response.headers.get('Retry-After');
      return jsonResponse({error:redact(payload.error?.message||'A Falix recusou a solicitação.'),
        code:redact(payload.error?.code||'host_error'),action_url:verificationLink(payload.error?.action_url)},
        response.status>=400&&response.status<600?response.status:502,
        retry&&/^\d{1,5}$/.test(retry)?{'Retry-After':retry}:{});
    }
    const d=payload.data;
    if(path.endsWith('/status')) {
      if(d?.object!=='console_status'||d.server_id!==3602631||typeof d.status!=='string'||typeof d.node_ready!=='boolean')return jsonResponse({error:'O estado recebido não corresponde ao BX-MINE.'},502);
      const r=d.resources;
      return jsonResponse({data:{server_id:3602631,status:d.status.slice(0,50),node_ready:d.node_ready,
        resources:r&&typeof r==='object'?{cpu:Number.isFinite(r.cpu)?r.cpu:null,memory:Number.isFinite(r.memory)?r.memory:null,uptime:Number.isFinite(r.uptime)?r.uptime:null}:null,
        checked_at:new Date().toISOString(),source:'Falix API; estado do processo, sem teste de entrada no jogo'}});
    }
    if(path.endsWith('/logs')) {
      if(d?.object!=='console_log'||!Array.isArray(d.lines)||d.lines.some(x=>typeof x!=='string'))return jsonResponse({error:'Formato de logs inválido.'},502);
      return jsonResponse({data:{lines:d.lines.slice(-40).map(redact),truncated:!!d.truncated}});
    }
    if(d?.object!=='power_state'||!['start','stop','restart'].includes(d.signal)||!['applied','queued','transferring'].includes(d.state))return jsonResponse({error:'A host não confirmou a ação. Consulte o painel antes de repetir.'},502);
    return jsonResponse({data:{signal:d.signal,state:d.state,queue_position:Number.isInteger(d.queue?.position)?d.queue.position:null}},202);
  } catch {return jsonResponse({error:'Sem resposta confirmada da Falix. Consulte o painel antes de repetir uma ação.',code:'host_unreachable'},502);}
}
