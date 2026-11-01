// MASTER8 four-native-client authenticated online acceptance. Local loopback only;
// Node orchestrates infrastructure and verifies evidence without gameplay actions.
import { Miniflare, createFetchMock } from "miniflare";
import { build } from "esbuild";
import { spawn, spawnSync } from "node:child_process";
import { mkdirSync, existsSync, readFileSync, writeFileSync,appendFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { resolve, join } from "node:path";
import assert from "node:assert/strict";
import { pilotBindings, users } from "../test/pilot-fixtures";
import { generateKeyPair, exportJWK, SignJWT } from "jose";
import {jwtVerify} from "jose";
import {createServer} from "node:http";
import {LocalRewardLedger} from "./local-reward-ledger";
import {attestAuthorityFinalization,awardFor} from "../src/results/TrustedResult";

if (process.argv.slice(2).some(x=>!["--rendered","--pie"].includes(x)))
  throw Error("This local fixture accepts no arguments");
const project = resolve(fileURLToPath(new URL("../../..", import.meta.url)));
const active = spawnSync(
  "powershell.exe",
  [
    "-NoProfile",
    "-Command",
    "(@(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue)).Count",
  ],
  { encoding: "utf8", windowsHide: true },
);
assert.equal(active.status, 0, "Cannot inspect local Unreal process count");
assert.equal(
  Number(active.stdout.trim()),
  0,
  "Run this contract separately from Unreal multi-process QA; a fifth instance exceeded this host's commit budget.",
);
const output = join(
  project,
  "Saved",
  "Master8",
  "Worker-" + crypto.randomUUID(),
);
mkdirSync(output, { recursive: true });
const script = (
  await build({
    entryPoints: [fileURLToPath(new URL("../test/local-https-worker.ts", import.meta.url))],
    bundle: true,
    format: "esm",
    platform: "browser",
    external: ["cloudflare:workers"],
    write: false,
  })
).outputFiles[0].text;
const mock = createFetchMock();
mock.disableNetConnect();
const authUrl = "https://master8-isolated.supabase.co";
const pair = await generateKeyPair("ES256");
const jwk = {
  ...(await exportJWK(pair.publicKey)),
  alg: "ES256",
  kid: "master8-local-only",
};
mock
  .get(authUrl)
  .intercept({ path: "/auth/v1/.well-known/jwks.json" })
  .reply(
    200,
    { keys: [jwk] },
    { headers: { "content-type": "application/json" } },
  )
  .persist();
const tokens = await Promise.all(
  users.map((user) =>
    new SignJWT({ sub: user, role: "authenticated",user_metadata:{display_name:`Oyunçu ${users.indexOf(user)+1}`} })
      .setProtectedHeader({ alg: "ES256", kid: jwk.kid })
      .setIssuer(authUrl + "/auth/v1")
      .setAudience("authenticated")
      .setExpirationTime(Math.floor(Date.now() / 1000) + 1800)
      .sign(pair.privateKey),
  ),
);
let mf: Miniflare | undefined = new Miniflare({
  host: "127.0.0.1",
  port: 18786,
  modules: true,
  script,
  compatibilityDate: "2026-07-30",
  bindings: {
    ...pilotBindings,
    SUPABASE_URL: authUrl,
    SUPABASE_PUBLISHABLE_KEY: "fixture-only-public-key",
  },
  fetchMock: mock,
  durableObjects: {
    MATCHES: { className: "MatchDurableObject", useSQLite: true },
    PILOT_GUARD: { className: "PilotGuard", useSQLite: true },
  },
});
await mf.ready;
const pieMode=process.argv.includes("--pie");
const rendered=process.argv.includes("--rendered")||pieMode;
const rewardKey=crypto.getRandomValues(new Uint8Array(32));
const ledger=new LocalRewardLedger(join(output,"local-receipts.sqlite"),rewardKey);
const profileServer=createServer(async(req,res)=>{
  res.setHeader("content-type","application/json");res.setHeader("cache-control","no-store");
  try{
    if(req.method!=="GET"||!/^\/account\/(profile|role|progression)$/.test(req.url??"")){res.writeHead(404);res.end('{}');return;}
    const credential=(req.headers.authorization??"").match(/^Bearer (.+)$/)?.[1];if(!credential)throw Error("unauthenticated");
    const verified=await jwtVerify(credential,pair.publicKey,{issuer:authUrl+"/auth/v1",audience:"authenticated",algorithms:["ES256"]});
    const user=verified.payload.sub;if(!user||!users.includes(user)||verified.payload.role!=="authenticated")throw Error("not_member");
    const profile=ledger.ownLocalProfile({user,expires:verified.payload.exp!*1000});
    const seat=users.indexOf(user);
    const value=req.url!.endsWith("/role")?"player":req.url!.endsWith("/progression")?
      [{level:1,total_xp:Number(profile.xp),level_start_xp:0,next_level:2,next_level_xp:100}]:
      [{id:user,username:`QA${seat}`,display_name:`Oyunçu ${seat+1}`,level:1,xp:Number(profile.xp),coins:Number(profile.coins)}];
    res.end(JSON.stringify(value));
  }catch{res.writeHead(401);res.end(JSON.stringify({error:"unauthenticated"}));}
});
await new Promise<void>((resolve,reject)=>{profileServer.once("error",reject);profileServer.listen(18787,"127.0.0.1",resolve);});
writeFileSync(
  join(output, "lifecycle.jsonl"),
  JSON.stringify({
    utc: new Date().toISOString(),
    event: "worker_ready",
    peer: "http://127.0.0.1:18786",
  }) + "\n",
);

const children: ReturnType<typeof spawn>[]=[];
const trace=(event:string,detail:Record<string,unknown>={})=>appendFileSync(join(output,"lifecycle.jsonl"),JSON.stringify({utc:new Date().toISOString(),pid:process.pid,event,...detail})+"\n");
const exited=new Map<number,number|null>();
const delay=(ms:number)=>new Promise(r=>setTimeout(r,ms));
const deadline=Date.now()+900000;
function json(path:string){return JSON.parse(readFileSync(path,"utf8").replace(/^\uFEFF/,""));}
function records(path:string){const content=readFileSync(path,"utf8").replace(/^\uFEFF/,"");const starts=[...content.matchAll(/^\{/gm)].map(m=>m.index!);return starts.map((start,i)=>JSON.parse(content.slice(start,starts[i+1]??content.length).trim()));}
async function waitFor(predicate:()=>boolean){
  while(!predicate()){
    for(const [seat,code] of exited)throw Error(`Native client ${seat} exited early (${code})`);
    for(let seat=0;seat<4;seat++){const p=join(output,`client${seat}-summary.json`);if(existsSync(p)&&json(p).status!=="PASS")throw Error(`Native client ${seat} failure: ${JSON.stringify(json(p))}`);}
    if(Date.now()>deadline)throw Error("Four-native-client deadline exceeded");
    await delay(200);
  }
}
try{
  for(let seat=0;seat<4;seat++){
    const render=rendered&&seat===0;
    const editor=`C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor${render?"":"-Cmd"}.exe`;
    const pie=pieMode&&seat===0;
    const args=[join(project,"Dominonline.uproject"),...(pie?[]:["-game"]),...(render?["-d3d11","-windowed","-ResX=1280","-ResY=800","-WinX=80","-WinY=60"]:["-NullRHI"]),
      "-unattended","-nosound","-nop4","-nosplash","-NoAutoSave","-culture=az","-DominoMaster8Worker",
      `-DominoMaster8Root=${output}`,...(pie?["-DominoMaster8PIE","-ExecCmds=Automation RunTests ^Dominonline.Master8.Online.PIE$","-TestExit=Automation Test Queue Empty",`-ReportExportPath=${join(output,"PIE-Automation")}`]:[`-ExecCmds=t.MaxFPS 30,Domino.TestCloudOnline ${seat}`]),`-abslog=${join(output,`client${seat}.log`)}`];
    const child=spawn(editor,args,{cwd:project,windowsHide:!render,stdio:"ignore",env:{...process.env,DOMINONLINE_MASTER8_TOKEN:tokens[seat]}});
    children.push(child);trace("native_spawn",{seat,nativePid:child.pid});child.once("exit",code=>{trace("native_exit",{seat,nativePid:child.pid,code});exited.set(seat,code);});
    // Warm one client's heavy cafe/character assets before launching the next
    // to bound peak asset-compilation memory on this 16 GB host.
    await waitFor(()=>existsSync(join(output,`client${seat}-latest.json`)));
  }
  writeFileSync(join(output,"processes.json"),JSON.stringify(children.map((c,seat)=>({seat,pid:c.pid,rendered:rendered&&seat===0})),null,2));
  await waitFor(()=>[0,1,2,3].every(s=>existsSync(join(output,`client${s}-result.json`))));
  const results=[0,1,2,3].map(s=>json(join(output,`client${s}-result.json`)));
  assert.equal(results[2].reconnects,7,"All seven native online reconnect stages must complete");
  assert.equal(new Set(results.map(r=>r.matchId)).size,1);assert.equal(new Set(results.map(r=>r.revision)).size,1);assert.equal(new Set(results.map(r=>r.winner)).size,1);
  const match=results[0].matchId;
  // Read-only inspection of the actual authority outbox. No Node gameplay requests.
  const rr=await fetch(`http://127.0.0.1:18786/matches/${match}/result`,{headers:{Authorization:`Bearer ${tokens[0]}`,"CF-Connecting-IP":"127.0.0.1"}});
  assert.equal(rr.status,200);const authoritative=await rr.json() as any;writeFileSync(join(output,"authority-result.json"),JSON.stringify(authoritative,null,2));
  const states=[0,1,2,3].map(s=>records(join(output,`client${s}-states.jsonl`)));
  for(let cycle=1;cycle<=7;cycle++){
    const drop=json(join(output,`client2-drop${cycle}.json`));assert.equal(drop.inputBlocked,true);
    assert(states[2].some(s=>s.revision>=drop.revision&&s.seat===2&&s.matchId===match&&s.transportState===7&&s.canSubmit),`Recovered authoritative seat after cycle ${cycle}`);
  }
  const acceptedGameplay=[0,1,2,3].map(s=>{
    const acks=new Set(records(join(output,`client${s}-acks.jsonl`)).map(x=>x.moveId));
    return records(join(output,`client${s}-submissions.jsonl`)).filter(x=>acks.has(x.moveId)).length;
  });
  assert(acceptedGameplay.every(n=>n>0),"Every native process must submit accepted gameplay actions");
  const common=[...new Set(states[0].map(x=>x.revision))].filter(v=>states.every(ss=>ss.some(x=>x.revision===v)));
  let conserved=0;
  for(const revision of common){
    const rows=states.map(ss=>ss.find(x=>x.revision===revision)!);
    assert(rows.every(x=>x.presentationAgrees&&x.udpIdle));
    assert.equal(new Set(rows.map(x=>JSON.stringify(x.board))).size,1);assert.equal(new Set(rows.map(x=>JSON.stringify(x.scores))).size,1);
    if(rows[0].round<1)continue;
    const ids=[...rows[0].board.map((x:any)=>x.id),...rows.flatMap(x=>x.ownHand)];
    assert.equal(ids.length,28,`tile count revision ${revision}`);assert.equal(new Set(ids).size,28,`unique tiles revision ${revision}`);conserved++;
  }
  assert(conserved>20,"Insufficient shared authority observations");
  // Privileged local namespace access reads the real atomic DO outbox directly.
  // No result supplied by an Unreal client is accepted by this publisher.
  const ns=await mf.getDurableObjectNamespace("MATCHES");
  const outboxResponse=await ns.get(ns.idFromName(match)).fetch("https://internal/result",{headers:{"x-user":users[0],"x-match":match,"x-exp":String(Date.now()+60000)}});
  assert.equal(outboxResponse.status,200);const outbox=await outboxResponse.json() as any;
  assert.deepEqual(outbox.payload,authoritative.payload);
  const attestation=await attestAuthorityFinalization(outbox.payload,rewardKey);
  await assert.rejects(ledger.record(attestation,true),/persistence_interruption/);assert.equal(ledger.count,0);
  const retries=await Promise.all(Array.from({length:8},()=>ledger.record(attestation)));assert.equal(retries.filter(Boolean).length,1);assert.equal(ledger.count,4);
  const forged=structuredClone(attestation);forged.payload.finalSetScores[0]++;await assert.rejects(ledger.record(forged),/forged_result/);
  const receiptSummary=users.map(user=>({user,award:awardFor(outbox.payload,user),receipt:ledger.ownReceipt(match,{user,expires:Date.now()+60000}),profile:ledger.ownLocalProfile({user,expires:Date.now()+60000})}));
  writeFileSync(join(output,"local-trusted-reward-proof.json"),JSON.stringify({scope:"isolated local profile; production provider integration BLOCKED",transactionalRetries:8,awards:receiptSummary},null,2));
  writeFileSync(join(output,"reward-ready"),"");
  await waitFor(()=>[0,1,2,3].every(s=>existsSync(join(output,`client${s}-reward.json`))));
  writeFileSync(join(output,"return-menu"),"");
  await waitFor(()=>[0,1,2,3].every(s=>existsSync(join(output,`client${s}-summary.json`))));
  if(pieMode){await waitFor(()=>existsSync(join(output,"PIE-Automation","index.json")));const report=json(join(output,"PIE-Automation","index.json"));assert.equal(report.failed,0);assert.equal(report.succeeded,1);}
  const summary={status:"PASS",transport:"Cloudflare WebSocket",nativeClients:4,pids:children.map(c=>c.pid),nodeGameplayActions:0,renderedClients:rendered?1:0,
    matchId:match,rounds:results[0].rounds,winner:results[0].winner,revision:results[0].revision,reconnects:results[2].reconnects,
    commonRevisions:common.length,conservedFourReplicaStates:conserved,acceptedGameplay,cleanMenus:4,pie:pieMode,production:"NO-GO",output};
  writeFileSync(join(output,"summary.json"),JSON.stringify(summary,null,2));console.log(JSON.stringify(summary,null,2));
}catch(error){
  writeFileSync(join(output,"summary.json"),JSON.stringify({status:"FAIL",error:String(error),output},null,2));console.error(`MASTER8 fixture FAIL: ${error}; evidence: ${output}`);process.exitCode=1;
}finally{
  trace("native_stop_begin");
  for(const child of children)if(child.exitCode===null)child.kill();
  await Promise.all(children.map(c=>c.exitCode!==null||c.signalCode!==null?Promise.resolve():new Promise<void>(r=>c.once("exit",()=>r()))));
  trace("worker_dispose_begin");await mf?.dispose();mf=undefined;trace("worker_dispose_end");
  await new Promise<void>(r=>profileServer.close(()=>r()));ledger.close();
}
