// One coordinator per fixed server. Device capabilities can request START only.
const API='https://client.falixnodes.net/api/v2';
const SERVER=3602631;
const hex=b=>Array.from(b,x=>x.toString(16).padStart(2,'0')).join('');
const unhex=s=>Uint8Array.from(s.match(/../g),x=>parseInt(x,16));
const utf8=new TextEncoder();
const answer=(status,body)=>({status,body});
const fail=(status,code,message,extra={})=>answer(status,{code,message,...extra});
const validLink=value=>{try{const u=new URL(value);return u.origin==='https://client.falixnodes.net'&&!u.username&&!u.password?u.href:null;}catch{return null;}};
export class AutoPowerCore {
  constructor(storage,encryptionKey,upstream=globalThis.fetch.bind(globalThis),now=Date.now){
    this.storage=storage;this.encryptionKey=encryptionKey;this.upstream=upstream;this.now=now;this.queue=Promise.resolve();
  }
  serial(fn){const p=this.queue.then(fn);this.queue=p.catch(()=>{});return p;}
  async hash(value){return hex(new Uint8Array(await crypto.subtle.digest('SHA-256',utf8.encode(value))));}
  async aes(){if(!/^[a-f0-9]{64}$/.test(this.encryptionKey||''))throw Error('Missing encryption key');return crypto.subtle.importKey('raw',unhex(this.encryptionKey),'AES-GCM',false,['encrypt','decrypt']);}
  async seal(value){const iv=crypto.getRandomValues(new Uint8Array(12));return {iv:hex(iv),data:hex(new Uint8Array(await crypto.subtle.encrypt({name:'AES-GCM',iv,additionalData:utf8.encode(String(SERVER))},await this.aes(),utf8.encode(value))))};}
  async open(value){return new TextDecoder().decode(await crypto.subtle.decrypt({name:'AES-GCM',iv:unhex(value.iv),additionalData:utf8.encode(String(SERVER))},await this.aes(),unhex(value.data)));}
  async api(path,key,action){
    const init={method:action?'POST':'GET',headers:{Authorization:'Bearer '+key,Accept:'application/json'},redirect:'manual',signal:AbortSignal.timeout(10000)};
    if(action){init.headers['Content-Type']='application/json';init.headers['Idempotency-Key']=action.id;init.body=JSON.stringify({signal:'start'});}
    const r=await this.upstream(API+path,init);
    if(r.status>=300&&r.status<400)throw Error('Upstream redirect blocked');
    const text=await r.text();if(text.length>65536)throw Error('Response too large');
    const data=JSON.parse(text);return {ok:r.ok,status:r.status,data:data.data,error:data.error};
  }
  async owner(key){
    if(!/^flx_live_[A-Za-z0-9_-]{16,240}$/.test(key||''))return fail(401,'owner_key_required','Conecte uma chave Falix do proprietario.');
    const me=await this.api('/me',key);
    if(!me.ok)return fail(401,'owner_key_invalid','A Falix nao aceitou a chave.');
    const scopes=me.data?.key?.scopes;
    if(!Array.isArray(scopes)||!['servers:read','servers:power'].every(s=>scopes.includes(s)||scopes.includes('*')))return fail(403,'scopes_missing','A chave precisa de servers:read e servers:power.');
    const status=await this.api('/servers/'+SERVER+'/console/status',key);
    if(!status.ok||status.data?.server_id!==SERVER||status.data?.object!=='console_status')return fail(403,'server_access_denied','A chave nao confirmou acesso ao BX-MINE.');
    return null;
  }
  enroll(key){return this.serial(async()=>{
    try{
      const denied=await this.owner(key);if(denied)return denied;
      const state=await this.storage.get('settings')||{devices:[]};
      if(state.devices.length>=16)return fail(409,'device_limit','Limite de 16 acessos; revogue os anteriores para gerar novos.');
      const token=hex(crypto.getRandomValues(new Uint8Array(32)));
      state.devices.push(await this.hash(token));state.secret=await this.seal(key);
      await this.storage.put('settings',state);
      return answer(201,{code:'device_created',config:'enabled=true\ntoken='+token+'\n',filename:'bx-mine-power.ini',idle_managed_by:'Falix'});
    }catch{return fail(502,'setup_failed','A configuracao nao foi confirmada. Nenhuma acao de energia foi enviada.');}
  });}
  revoke(key){return this.serial(async()=>{
    try{const denied=await this.owner(key);if(denied)return denied;await this.storage.delete('settings');await this.storage.delete('last');return answer(200,{code:'revoked',message:'Acessos automaticos revogados. A Falix continua administrando o desligamento por inatividade.'});}
    catch{return fail(502,'revoke_failed','Nao foi possivel confirmar a revogacao.');}
  });}
  device(token,wake){return this.serial(async()=>{
    try{
      if(!/^[a-f0-9]{64}$/.test(token||''))return fail(401,'device_unauthorized','Acesso do console ausente ou invalido.');
      const state=await this.storage.get('settings');
      if(!state?.secret||!state.devices?.includes(await this.hash(token)))return fail(401,'device_unauthorized','Ative o console pelo site BX-MINE.');
      if(!wake)return answer(200,{code:'device_ready',idle_managed_by:'Falix',server_id:SERVER});
      const previous=await this.storage.get('last');const now=this.now();
      if(previous&&now-previous.at<30000)return answer(previous.status,previous.body);
      const key=await this.open(state.secret);
      const status=await this.api('/servers/'+SERVER+'/console/status',key);
      if(!status.ok)return fail(status.status===401||status.status===403?503:502,'host_unavailable','Nao foi possivel consultar a Falix.');
      const d=status.data;
      if(d?.server_id!==SERVER||d.object!=='console_status'||typeof d.status!=='string'||typeof d.node_ready!=='boolean')return fail(502,'invalid_host_status','A host nao confirmou o estado do BX-MINE.');
      if(d.status==='running')return answer(200,{code:'already_running',message:'Servidor ligado.',idle_managed_by:'Falix'});
      if(['starting','queued','transferring','stopping'].includes(d.status))return answer(202,{code:'host_busy',message:'Aguardando a operacao atual da host.',state:d.status});
      if(!['stopped','offline','sleeping','hibernating','storage'].includes(d.status))return fail(409,'host_state_blocked','A host precisa de atencao no painel.');
      if(previous&&now-previous.at<180000)return answer(previous.status,previous.body);
      // Persist intent before external I/O: an eviction/timeout cannot trigger a duplicate immediately.
      const pending={at:now,status:202,body:{code:'start_pending',message:'Inicio solicitado; aguarde a host.'}};
      await this.storage.put('last',pending);
      const r=await this.api('/servers/'+SERVER+'/power',key,{id:'bx-auto-'+crypto.randomUUID()});
      let result;
      if(!r.ok){
        const verification=['verification_required','approval_required','approval_pending'].includes(r.error?.code);
        result=verification?fail(403,'verification_required','A Falix exige verificacao no navegador.',{action_url:validLink(r.error?.action_url)}):fail(r.status===429?429:502,'start_not_confirmed','A Falix nao confirmou o inicio. Consulte o painel.');
      }else if(r.data?.object!=='power_state'||r.data?.signal!=='start'||!['applied','queued','transferring'].includes(r.data?.state))result=fail(502,'invalid_power_response','O inicio nao foi confirmado. Consulte o painel.');
      else result=answer(202,{code:'start_accepted',message:'Inicio aceito; aguarde o servidor ficar disponivel.',state:r.data.state});
      await this.storage.put('last',{at:now,...result});return result;
    }catch{return fail(502,'wake_unconfirmed','Inicio nao confirmado. Consulte o painel antes de repetir.');}
  });}
}
