// Exercise the actual embedded script with synthetic credentials and a cookie jar.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const path=require('node:path');
const source=fs.readFileSync(path.join(__dirname,'../src/web.cpp'),'utf8');
const script=source.match(/<script>([\s\S]*?)<\/script>/)[1];
const secret='maple-river-lantern-coffee42';
const basic='Basic '+Buffer.from('owner:'+secret).toString('base64');
const qr=scope=>'#u=owner&p='+secret+'&s='+scope;
async function page({hostname='gc-s3.local',hash='',savedCookie=false,rejectPassword=false,cookieBlocked=false,rememberFailure=false,clockPending=false}={}) {
 const nodes=new Map(),calls=[],timers=[];let cleared=false,cookie=savedCookie,clock=1800000000000;
 const node=selector=>{if(!nodes.has(selector))nodes.set(selector,{hidden:selector==='#protected',textContent:'',value:''});return nodes.get(selector)};
 const flush=async()=>{for(let i=0;i<4;i++)await new Promise(resolve=>setImmediate(resolve))};
 const context={Date:{now:()=>clock},URLSearchParams,location:{hostname,pathname:'/',hash},history:{replaceState(_s,_t,url){assert.equal(url,'/');cleared=true}},document:{querySelector:node,activeElement:{id:''}},btoa:text=>Buffer.from(text,'latin1').toString('base64'),setInterval:callback=>timers.push(callback),confirm:()=>false,
 fetch:async(url,options)=>{
  assert(cleared,'Clear QR credentials before all requests');assert.equal(options.credentials,'same-origin');
  if(options.headers.Authorization)assert.equal(options.headers.Authorization,basic);
  calls.push({url,headers:options.headers});
  const allowed=(!rejectPassword&&options.headers.Authorization===basic)||(cookie&&hostname!=='192.168.4.1');
  if(url==='/api/status'&&cookie&&clockPending)return{ok:false,status:503};
  if(url==='/api/status')return{ok:!!allowed,json:async()=>({ssid:'Test',ip:'192.168.0.148',version:'test',peer:{},setup:'Ready',ota:'Idle',allow:true})};
  assert(allowed);assert.equal(options.headers['X-Grind-Request'],'1');
  if(url==='/api/session'){assert.notEqual(hostname,'192.168.4.1');if(!rememberFailure&&!cookieBlocked)cookie=true;return{ok:!rememberFailure,text:async()=>rememberFailure?'Clock not ready':'Remembered'}}
  if(url==='/api/logout'){cookie=false;return{ok:true,text:async()=>'Signed out'}}
  throw Error('Unexpected request '+url);
 }};
 vm.runInNewContext(script,context);await flush();
 return{nodes,node,calls,timers,flush,clockReady(){clockPending=false},advanceDay(){clock+=86400001},get cookie(){return cookie}};
}
(async()=>{
 for(const hostname of ['gc-s3.local','192.168.0.148']) {
  const p=await page({hostname,hash:qr('owner')});
  assert.deepEqual(p.calls.map(c=>c.url),['/api/status','/api/session','/api/status']);
  assert(p.cookie);assert.equal(p.node('#protected').hidden,false);
  await p.timers[0]();assert.equal(p.calls.at(-1).headers.Authorization,undefined,'Password discarded after cookie verification');
 }
 const returning=await page({savedCookie:true});
 assert.equal(returning.node('#protected').hidden,false);assert.equal(returning.calls[0].headers.Authorization,undefined);
 assert.deepEqual(returning.calls.map(c=>c.url),['/api/status','/api/session','/api/status'],'Returning renews the 30 days');
 await returning.timers[0]();assert.equal(returning.calls.filter(c=>c.url==='/api/session').length,1,'No flash writes on every poll');
 returning.advanceDay();await returning.timers[0]();assert.equal(returning.calls.filter(c=>c.url==='/api/session').length,2,'Active browsers renew at most daily');
 await returning.node('#logout').onclick();assert.equal(returning.cookie,false);assert.equal(returning.node('#protected').hidden,true);
 const reconnecting=await page({savedCookie:true,clockPending:true});assert.equal(reconnecting.cookie,true);reconnecting.clockReady();await reconnecting.timers[0]();assert.equal(reconnecting.node('#protected').hidden,false,'Resume remembered login after restart/clock sync without a password');
 const fresh=await page();assert.equal(fresh.node('#protected').hidden,true);assert.equal(fresh.node('#login-notice').textContent,'');
 await fresh.timers[0]();assert.equal(fresh.calls.length,1,'No repeated anonymous probes');
 for(const hash of [qr('setup'),'#u=owner&p='+secret]) {
  const p=await page({hostname:'192.168.4.1',hash});assert.equal(p.calls.length,1);assert.equal(p.cookie,false);assert.equal(p.node('#browser-session').hidden,true);
 }
 for(const hash of [qr('setup'),'#u=owner&p='+secret]) {
  const p=await page({hash});assert.equal(p.calls.length,1);assert.equal(p.calls[0].headers.Authorization,undefined,'Do not send setup password on LAN');
  const form={username:{value:'owner'},password:{value:secret}};p.node('#login').onsubmit({preventDefault(){},target:form});await p.flush();assert(p.cookie);assert.equal(form.password.value,'');
 }
 const rejected=await page({hash:qr('owner'),rejectPassword:true});assert.equal(rejected.calls.length,1);await rejected.timers[0]();assert.equal(rejected.calls.length,1);
 for(const options of [{cookieBlocked:true},{rememberFailure:true}]) {
  const p=await page({hash:qr('owner'),...options});assert.equal(p.node('#protected').hidden,false);assert(p.node('#remembered').textContent.includes('not remembered'));await p.timers[0]();assert.equal(p.calls.at(-1).headers.Authorization,basic,'Keep current login if remembering fails');
 }
 console.log('Owner page passed: scoped QR/manual login, cookie return/reload, logout, rejection, cookie failure, address clearing and setup separation');
})().catch(error=>{console.error(error);process.exitCode=1});
