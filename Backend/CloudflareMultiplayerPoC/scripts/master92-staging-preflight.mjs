// Read-only readiness gate. Never deploys, activates or provisions secrets.
import {readFileSync,readdirSync,existsSync,writeFileSync} from 'node:fs';
import {dirname,resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
import {createHash} from 'node:crypto';
import {checkConfig} from './pilot-build-check.mjs';
const backend=resolve(dirname(fileURLToPath(import.meta.url)),'..');
if(resolve(process.cwd())!==backend)throw Error('Run from the backend directory');
const projectRoot=resolve(backend,'../..'),evidenceRoot=resolve(projectRoot,'Saved/Master9_2');
function json(path){if(!existsSync(path))return null;return JSON.parse(readFileSync(path,'utf8').replace(/^\uFEFF/,''));}
const target=json(resolve(backend,'staging/targets.json'));
const config=json(resolve(backend,'wrangler.staging.jsonc'));
const metadata=json(resolve(evidenceRoot,'remote-preflight-final.json'));
const schema=json(resolve(evidenceRoot,'staging-accounts-verify.json'));
const billing=json(resolve(evidenceRoot,'billing-user-attestation.json'));
const cloudflare=json(resolve(evidenceRoot,'cloudflare-staging-readiness.json'));
const secret=json(resolve(evidenceRoot,'staging-secret-bundle-prepared.json'));
const checks=[];
function check(name,status,detail){checks.push({name,status,detail});}
const configValid=config?.name==='dominonline-multiplayer-staging'&&config.account_id==='2626ba6ac36db4e82f6338fb8b4b56d3'
 &&config.vars?.SUPABASE_URL==='https://hlqwjmijgnodkrzsabpm.supabase.co'&&config.vars?.SUPABASE_PUBLISHABLE_KEY?.startsWith('sb_publishable_')
 &&config.workers_dev===false&&config.preview_urls===false&&config.routes?.length===0;
check('isolated_disabled_staging_configuration',configValid?'PASS':'FAIL','Exact staging account/project; no public route or activation');
const bundle=await checkConfig('wrangler.staging.jsonc');
check('fixture_free_bundle',bundle.testImports===0?'PASS':'FAIL',`${bundle.bundleBytes} bytes; zero test imports`);
const inventoryAge=Date.now()-Date.parse(metadata?.timestamp);
check('recent_remote_inventory',Number.isFinite(inventoryAge)&&inventoryAge>=0&&inventoryAge<900000?'PASS':'BLOCKED','Authenticated Cloudflare inventory/JWKS/disabled-pilot evidence must be refreshed within 15 minutes');
check('authenticated_project_and_users',metadata?.suppliedProject?.authenticatedOwnership==='PASS'&&metadata?.suppliedProject?.usersExist==='PASS'?'PASS':'BLOCKED','Authenticated Supabase CLI and four real Auth records; not login evidence');
check('live_staging_schema_rls',schema?.status==='PASS'&&schema.verification?.status==='PASS'?'PASS':'BLOCKED','Pinned staging migration and database policy assertions');
const reports=readdirSync(evidenceRoot,{withFileTypes:true}).filter(x=>x.isDirectory()&&x.name.startsWith('LiveAuth-'))
 .map(x=>json(resolve(evidenceRoot,x.name,'result.json'))).filter(Boolean);
const verifiedUsers=new Set(reports.filter(x=>x.status==='PASS'&&x.check==='master92_real_staging_signin'
 &&x.projectRef===target.projectRef&&x.checks?.jwtSignatureIssuerAudienceRoleExpiry==='PASS'
 &&['providerUser','ownProfile','role','progression','crossAccountRls','refresh','logoutRefreshRevocation'].every(k=>x.checks[k]==='PASS')
 &&x.signingAlgorithm==='ES256'&&x.issuer===`${target.supabaseUrl}/auth/v1`&&x.audience==='authenticated'
 &&x.role==='authenticated'&&x.sessionIdPresent===true&&x.accessTokenLifetimeSeconds>0
 &&Date.now()-Date.parse(x.utc)>=0&&Date.now()-Date.parse(x.utc)<3600000).map(x=>x.userId));
check('four_real_signins',target.intendedUsers.every(x=>verifiedUsers.has(x))?'PASS':'BLOCKED',`${verifiedUsers.size}/4 private live sign-in reports; passwords/tokens must not enter chat`);
const sessionReports=reports.filter(x=>x.status==='PASS'&&target.intendedUsers.includes(x.userId)&&verifiedUsers.has(x.userId));
check('actual_jwt_and_session_behavior',sessionReports.length>=4&&sessionReports.every(x=>x.jwtValidAfterLogout===true&&x.checks.logoutRefreshRevocation==='PASS')?'PASS':'BLOCKED','Live tokens were ES256/one-hour; logout revoked refresh while an unexpired signed access JWT remained verifiable until expiry');
check('workers_plan',billing?.accountId===config.account_id&&billing.workersPlanStatus==='PASS'?'PASS':'BLOCKED','User-confirmed Free plan; no upgrade/payment method authorized');
check('sqlite_durable_objects_availability',cloudflare?.authenticatedAccount===true&&cloudflare?.sqliteEntitlement==='PASS'&&cloudflare?.sqliteNamespaceCreationPermission==='PASS'&&cloudflare?.namespaceCount===2?'PASS':'BLOCKED','Authenticated account, two existing SQLite classes and documented Workers Scripts Write permission for Worker creation/version deployment');
const usage=cloudflare?.userDashboardObservation?.durableObjects,limits=cloudflare?.publishedFreeLimits?.durableObjects;
const quotaReady=cloudflare?.quotaAccountInventory?.completeAccountNamespaceList===true&&cloudflare?.quotaHeadroomStatus==='PASS_WITH_OBSERVED_USAGE'
 &&usage?.requests===0&&usage?.durationGbSeconds===0&&usage?.sqlStorageBytes===0&&usage?.sqlRowsRead===0&&usage?.sqlRowsWritten===0
 &&limits?.requestsPerUtcDay===100000&&limits?.durationGbSecondsPerUtcDay===13000&&limits?.sqlRowsReadPerUtcDay===5000000
 &&limits?.sqlRowsWrittenPerUtcDay===100000&&limits?.sqlStorageBytesTotal===5*1024**3
 &&cloudflare.quotaAccountInventory.remainingClassesAfterStaging>=0;
check('durable_objects_quota_headroom',quotaReady?'PASS_WITH_OBSERVED_USAGE':'BLOCKED','User-reported dashboard counters compared with published Free daily allowances and complete class inventory; zero usage does not prove other quotas, instantaneous rate limits or reserved capacity');
const monitor=cloudflare?.usageAlertOwner;
const monitorReady=monitor?.status==='APPROVED'&&monitor.owner==='project operator (user)'&&monitor.warningThresholdPercent===70&&monitor.stopThresholdPercent===85
 &&monitor.notificationsAvailability==='NOT_VERIFIED'&&monitor.manualMonitoringFallback===true&&monitor.automaticAlertClaimed===false
 &&monitor.checks?.includes('daily')&&monitor.checks?.includes('before and after active multiplayer tests')
 &&monitor.stopResponse?.includes('disable new staging admissions')&&monitor.stopResponse?.includes('safely close active sessions')
 &&monitor.stopResponse?.includes('inspect usage before resuming');
check('usage_alert_owner',monitorReady?'PASS':'BLOCKED','User-approved owner, daily/before-after review, 70% warning, 85% stop, safe stop response and manual fallback recorded; Notifications availability is not claimed');
check('staging_secrets_prepared',secret?.status==='PASS'&&secret.allowlistUsers===4&&secret.preparedActivation==='false'?'PASS':'BLOCKED','Local DPAPI bindings only; no remote provisioning');
check('production_effectively_disabled',metadata?.pilot?.disabled===true?'PASS':'BLOCKED','Fresh pilot admission probe returned pilot_disabled; no pilot writes');
const baseline=json(resolve(evidenceRoot,'preservation-before.json'));
const protectedPaths=['wrangler.pilot.local.jsonc','project-ref','DefaultAccount.ini','DominoOnlineEndpoint.h'];
const protectedFiles=baseline.filter(x=>protectedPaths.some(p=>x.path.endsWith(p)));
check('production_and_client_pins_preserved',protectedFiles.length===4&&protectedFiles.every(x=>createHash('sha256').update(readFileSync(x.path)).digest('hex').toUpperCase()===x.sha256.toUpperCase())?'PASS':'FAIL','Pilot config, root project link, account default and empty endpoint pin unchanged');
const permissionReady=cloudflare?.authenticatedAccount===true&&cloudflare?.workerDeploymentPermission==='PASS'
 &&cloudflare?.sqliteNamespaceCreationPermission==='PASS'&&cloudflare?.oauthScopes?.some(x=>['workers_scripts:write','workers:write'].includes(x));
check('deployment_permissions',permissionReady?'PASS':'NOT TESTED',permissionReady?'Verified account OAuth Workers Scripts Write permission; Cloudflare documents it for Worker creation, version upload and deployment. No write test was attempted.':'Required Worker/DO deployment permission is not present in verified account scopes.');
const status=checks.some(x=>x.status==='FAIL')?'FAIL':checks.some(x=>['BLOCKED','NOT TESTED'].includes(x.status))?'BLOCKED':'PASS';
const result={utc:new Date().toISOString(),status,scope:'MASTER 9.2 staging readiness only; no deployment performed',checks};
writeFileSync(resolve(evidenceRoot,'security-preflight.json'),JSON.stringify(result,null,2)+'\n');
console.log(JSON.stringify(result,null,2));
process.exitCode=status==='PASS'?0:2;
