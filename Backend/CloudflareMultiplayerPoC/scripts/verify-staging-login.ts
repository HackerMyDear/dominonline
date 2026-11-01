// Private operator stdin only. Never included in Worker or client bundles.
import {readFileSync} from 'node:fs';
import {resolve,dirname} from 'node:path';
import {fileURLToPath} from 'node:url';
import {decodeJwt,decodeProtectedHeader} from 'jose';
import {verifyToken} from '../src/auth/SupabaseTokenVerifier';

const root=resolve(dirname(fileURLToPath(import.meta.url)),'..');
const origin='https://hlqwjmijgnodkrzsabpm.supabase.co';
const users=[
 'be3052e4-d8a6-4eaa-a7b0-af1db5a5e6c3','2308e948-989f-4ff3-b23e-ddec67334fdb',
 '1c640cfc-da3e-40dc-825b-196dddb51056','338026bb-c9a2-499b-bc06-31bf3a6adf5d',
];
type Json=Record<string,any>;
async function body(r:Response):Promise<any>{
 const reader=r.body?.getReader();if(!reader)throw Error('invalid_response');
 const chunks:Uint8Array[]=[];let length=0;
 try{
  while(true){const next=await reader.read();if(next.done)break;length+=next.value.length;
   if(length>65536)throw Error('response_limit');chunks.push(next.value);}
  const bytes=Buffer.concat(chunks);try{return JSON.parse(bytes.toString('utf8'));}finally{bytes.fill(0);}
 }finally{for(const part of chunks)part.fill(0);await reader.cancel();}
}
async function main(){
 const report:Json={check:'master92_real_staging_signin',utc:new Date().toISOString(),status:'BLOCKED',
  projectRef:'hlqwjmijgnodkrzsabpm',credentialsPersisted:false,tokensPersisted:false,checks:{}};
 let input:Json={},session:Json={},access='',refresh='',loggedOut=false;
 let cleanupSession:(()=>Promise<boolean>)|undefined;const chunks:Buffer[]=[];
 try{
  if(process.argv.length!==2||process.stdin.isTTY)throw Error('private_stdin_required');
  let size=0;for await(const value of process.stdin){const chunk=Buffer.from(value);size+=chunk.length;
   if(size>16384)throw Error('input_limit');chunks.push(chunk);}
  const bytes=Buffer.concat(chunks);try{input=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes));}finally{bytes.fill(0);}
  if(!users.includes(input.expectedUserId)||typeof input.email!=='string'||typeof input.password!=='string'
   ||!/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(input.email)||input.email.length>320||!input.password||input.password.length>1024)throw Error('private_input_invalid');
  report.userId=input.expectedUserId;
  const cfg=JSON.parse(readFileSync(resolve(root,'wrangler.staging.jsonc'),'utf8'));
  if(cfg.name!=='dominonline-multiplayer-staging'||cfg.vars.SUPABASE_URL!==origin
   ||!cfg.vars.SUPABASE_PUBLISHABLE_KEY?.startsWith('sb_publishable_'))throw Error('staging_configuration_invalid');
  const auth={SUPABASE_URL:origin,SUPABASE_PUBLISHABLE_KEY:cfg.vars.SUPABASE_PUBLISHABLE_KEY};
  async function request(path:string,method='GET',payload?:unknown,token=access){
   return fetch(origin+path,{method,redirect:'error',signal:AbortSignal.timeout(15000),
    headers:{apikey:auth.SUPABASE_PUBLISHABLE_KEY,'content-type':'application/json',...(token?{Authorization:`Bearer ${token}`}:{})},
    ...(payload===undefined?{}:{body:JSON.stringify(payload)})});
  }
  cleanupSession=async()=>{
   const response=await request('/auth/v1/logout?scope=local','POST',{});
   await response.body?.cancel();return response.ok;
  };
  const login=await request('/auth/v1/token?grant_type=password','POST',{email:input.email,password:input.password},'');
  input.email='';input.password='';
  report.loginHttpStatus=login.status;
  if(!login.ok){await login.body?.cancel();throw Error('signin_rejected_or_additional_auth_required');}
  session=await body(login);access=session.access_token;refresh=session.refresh_token;
  delete session.access_token;delete session.refresh_token;
  if(typeof access!=='string'||typeof refresh!=='string'||session.user?.id!==input.expectedUserId||session.user?.is_anonymous===true)throw Error('session_identity_mismatch');
  const identity=await verifyToken(access,auth);if(identity.userId!==input.expectedUserId)throw Error('verified_identity_mismatch');
  const header=decodeProtectedHeader(access);report.signingAlgorithm=header.alg;report.publicKid=header.kid;
  const claims=decodeJwt(access);
  report.issuer=claims.iss;report.audience=claims.aud;report.role=claims.role;
  report.sessionIdPresent=typeof claims.session_id==='string'&&claims.session_id.length>0;
  report.accessTokenLifetimeSeconds=typeof claims.iat==='number'&&typeof claims.exp==='number'?claims.exp-claims.iat:null;
  report.checks.jwtSignatureIssuerAudienceRoleExpiry='PASS';
  const userResponse=await request('/auth/v1/user');
  if(!userResponse.ok||(await body(userResponse)).id!==identity.userId)throw Error('provider_user_mismatch');
  report.checks.providerUser='PASS';
  const own=await request(`/rest/v1/profiles?select=id,username,display_name,level,xp,coins&id=eq.${identity.userId}`);
  const profile=await body(own) as any;
  if(!own.ok||!Array.isArray(profile)||profile.length!==1||profile[0].id!==identity.userId||profile[0].xp!==0||profile[0].coins!==0)throw Error('own_profile_contract_failed');
  report.checks.ownProfile='PASS';
  const role=await request('/rest/v1/rpc/get_my_role','POST',{});
  if(!role.ok||await body(role)!=='player')throw Error('role_contract_failed');
  report.checks.role='PASS';
  const progression=await request('/rest/v1/rpc/get_my_progression','POST',{}),progress=await body(progression) as any;
  if(!progression.ok||!Array.isArray(progress)||progress.length!==1||progress[0].level!==1||progress[0].total_xp!==0)throw Error('progression_contract_failed');
  report.checks.progression='PASS';
  const other=users.find(x=>x!==identity.userId)!;
  const foreign=await request(`/rest/v1/profiles?select=id&id=eq.${other}`),foreignRows=await body(foreign) as any;
  if(!foreign.ok||!Array.isArray(foreignRows)||foreignRows.length!==0)throw Error('cross_account_rls_failed');
  report.checks.crossAccountRls='PASS';
  const refreshed=await request('/auth/v1/token?grant_type=refresh_token','POST',{refresh_token:refresh},'');
  if(!refreshed.ok)throw Error('refresh_failed');
  session=await body(refreshed);access=session.access_token;refresh=session.refresh_token;
  delete session.access_token;delete session.refresh_token;
  if((await verifyToken(access,auth)).userId!==identity.userId)throw Error('refresh_owner_mismatch');
  report.checks.refresh='PASS';
  const logout=await request('/auth/v1/logout?scope=local','POST',{});
  if(!logout.ok)throw Error('local_logout_failed');await logout.body?.cancel();
  loggedOut=true;
  const revoked=await request('/auth/v1/token?grant_type=refresh_token','POST',{refresh_token:refresh},'');
  report.revokedRefreshHttpStatus=revoked.status;await revoked.body?.cancel();
  if(![400,401,403].includes(revoked.status))throw Error('revoked_refresh_accepted');
  report.checks.logoutRefreshRevocation='PASS';
  report.jwtValidAfterLogout=(await verifyToken(access,auth)).userId===identity.userId;
  report.sessionPolicy='JWT remains usable until expiry after provider logout; immediate Worker session revocation is not implemented';
  report.immediateWorkerRevocation='UNRESOLVED';
  report.status='PASS';report.reason='real_staging_signin_and_readonly_contracts_verified';
 }catch(e){report.status=report.loginHttpStatus===200?'FAIL':'BLOCKED';
  const reason=e instanceof Error?e.message:'';
  report.reason=/^[a-z_]+$/.test(reason)?reason:'verification_failed';
 }finally{
  if(typeof access==='string'&&access&&!loggedOut&&cleanupSession){
   try{report.failureSessionCleanup=await cleanupSession()?'PASS':'UNRESOLVED';}
   catch{report.failureSessionCleanup='UNRESOLVED';}
  }
  input.email='';input.password='';access='';refresh='';session={};for(const c of chunks)c.fill(0);
 }
 return report;
}
main().then(r=>{process.stdout.write(JSON.stringify(r)+'\n');process.exitCode=r.status==='PASS'?0:2;})
 .catch(()=>{process.stdout.write(JSON.stringify({status:'BLOCKED',reason:'verification_unavailable'})+'\n');process.exitCode=2;});
