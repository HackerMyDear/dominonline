// Dedicated staging workflow. Never runs link, db push, or a production target.
import assert from 'node:assert/strict';
import {spawnSync} from 'node:child_process';
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {dirname,resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
const here=dirname(fileURLToPath(import.meta.url));
const target=JSON.parse(readFileSync(resolve(here,'targets.json'),'utf8'));
assert.equal(target.projectRef,'hlqwjmijgnodkrzsabpm');
assert.equal(target.projectName,'dominonline-staging');
assert.equal(new Set(target.intendedUsers).size,4);
const args=process.argv.slice(2);
if(args.length!==1||!['--inspect','--apply','--verify'].includes(args[0]))throw Error('Use --inspect, --apply, or --verify');
const cli=process.env.DOMINONLINE_SUPABASE_CLI;
if(!cli)throw Error('Set DOMINONLINE_SUPABASE_CLI to the installed Supabase CLI binary');
function run(args){
 const r=spawnSync(cli,args,{encoding:'utf8',windowsHide:true,timeout:45000});
 if(r.status!==0)throw Error('Pinned staging CLI operation failed; raw output withheld');
 try{return JSON.parse(r.stdout);}catch{throw Error('Staging CLI response not JSON');}
}
const projects=run(['projects','list','--workdir',here,'--output','json']);
const project=projects.find(x=>x.id===target.projectRef);
assert.equal(project?.name,target.projectName);assert.equal(project?.status,'ACTIVE_HEALTHY');
function query(file){return run(['db','query','--linked','--project-ref',target.projectRef,'--workdir',here,'--file',resolve(here,'supabase',file),'--output','json']);}
const before=query('preflight.sql').rows?.[0]?.staging_preflight;
assert(before&&before.users?.length===4);
assert.deepEqual(before.users.map(x=>x.id).sort(),[...target.intendedUsers].sort());
assert(before.users.every(x=>x.role==='authenticated'&&x.aud==='authenticated'&&!x.is_anonymous));
const evidence={timestamp:new Date().toISOString(),projectRef:target.projectRef,projectName:project.name,
 mode:args[0],productionProjectLinked:false,authenticatedUsersConfirmed:true,realSignIn:'NOT TESTED',migrationApplied:false};
if(args[0]==='--apply'){
 assert.equal(before.public_tables.length,0,'Refuse migration over existing public tables');
 assert.equal(before.contracts.length,0,'Refuse replacement of existing account contracts');
 const migration='migrations/20261019074000_master92_readonly_accounts.sql';
 evidence.migrationSha256=createHash('sha256').update(readFileSync(resolve(here,'supabase',migration))).digest('hex');
 query(migration);evidence.migrationApplied=true;
}
if(args[0]!=='--inspect'){
 evidence.verification=query('verify.sql').rows?.find(x=>x.staging_contracts)?.staging_contracts;
 assert.equal(evidence.verification?.status,'PASS','Database policy assertions must return explicit PASS');
 assert.equal(evidence.verification?.profile_count,4);
 evidence.after=query('preflight.sql').rows?.[0]?.staging_preflight;
 assert(evidence.after.public_tables.some(x=>x.tablename==='profiles'&&x.rowsecurity));
 assert.equal(evidence.after.contracts.length,2);
 evidence.status='PASS';
}else{evidence.before=before;evidence.status='PASS';}
const output=resolve(here,'../../../Saved/Master9_2');
mkdirSync(output,{recursive:true});
writeFileSync(resolve(output,`staging-accounts-${args[0].slice(2)}.json`),JSON.stringify(evidence,null,2)+'\n');
console.log(JSON.stringify(evidence,null,2));
