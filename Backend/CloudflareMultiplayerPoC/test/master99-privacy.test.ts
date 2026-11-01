import test from "node:test";
import assert from "node:assert/strict";
import { EventEmitter } from "node:events";
import { ACCEPTANCE_TARGET as T } from "../scripts/master92-staging-remote-acceptance";
import { assertFrameEnvelope, assertPublicProjection, PRIVACY_CHECKS, privacyEvidence, runRoundPrivacy } from "../scripts/master99-live-round-privacy";
import { runVerification } from "../scripts/master99-live-verification";
import { apply, createMatch, privateState, publicState, type Match } from "../src/match/MatchEngine";

// Deliberately non-secret fixtures. All transports are injected; no sockets or HTTP requests leave this process.
const marker = "NON_SECRET_MASTER99_FIXTURE";
const id = "a".repeat(32);
const bytes = (change?: (v: any) => void) => {
  const v: any = { ...T, credentials: T.users.map(expectedUserId => ({ expectedUserId, email: "fixture@example.invalid", password: marker })) };
  change?.(v); return Buffer.from(JSON.stringify(v));
};
const response = (v: any, status = 200) => new Response(JSON.stringify(v), { status });
type Options = { httpLeak?: boolean; wsLeak?: boolean; wrongSeat?: boolean; loginFail?: boolean;
  networkFail?: boolean; lostCreate?: boolean; logoutFail?: boolean; actionReject?: boolean; envelopeLeak?: boolean; seed?: number; priorRoomExists?: boolean };
function fixture(o: Options = {}) {
  let m: Match, seed = o.seed ?? 123456789, login = 0, logout = 0, calls = 0, closeCount = 0, httpRoundCount = 0;
  const sockets: Socket[] = [];
  const now = 1700000000000;
  const rng = (n: number) => { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; return seed % n; };
  function frame(i: number) {
    const f = { v: 1, type: "snapshot", matchId: id, stateVersion: m.version, payload: privateState(m, T.users[i]) };
    if(o.wrongSeat) f.payload.seat = (i + 1) % 4;
    return f;
  }
  function mutate(i: number, e: any) {
    assert.equal(e.v, 1); assert.match(e.moveId, /^[0-9a-f]{32}$/);
    if (e.expectedVersion !== m.version) return { v: 1, type: "error", error: "stale_version" };
    if(o.actionReject && e.action.type === "play_tile") return {v:1,type:"error",error:"invalid_phase"};
    const before = publicState(m) as any;
    try { m = apply(m, T.users[i], e.action, now, rng); }
    catch(e) { return { v: 1, type: "error", error: (e as any).code }; }
    const after = publicState(m) as any, patch: any = {};
    for(const k of Object.keys(after)) if(JSON.stringify(before[k]) !== JSON.stringify(after[k])) patch[k] = after[k];
    for(const s of sockets) {
      const ownPatch = structuredClone(patch);
      if(o.wsLeak && s.index === 3 && ownPatch.lastRound) ownPatch.lastRound.players[0].hand = [0];
      s.deliver({v:1,type:"event",matchId:id,stateVersion:m.version,moveId:e.moveId,patch:ownPatch,
        ...(o.envelopeLeak && s.index===3 ? {hand:[0]} : {})});
      if(m.status === "playing" && !m.board.length && before.status !== "playing") s.deliver({...frame(s.index),type:"private_snapshot"});
    }
    // MatchDurableObject.mutate returns this public replay flag on real WSS ACKs.
    return {v:1,type:"ack",matchId:id,stateVersion:m.version,moveId:e.moveId,duplicate:false};
  }
  class Socket extends EventEmitter {
    readyState = 0;
    constructor(readonly index: number) { super(); sockets.push(this); queueMicrotask(()=>{this.readyState=1;this.emit("open");this.deliver(frame(index));}); }
    deliver(value: any) { this.emit("message", Buffer.from(JSON.stringify(value))); }
    send(text: string) { const e=JSON.parse(text); if(e.type === "get_snapshot") this.deliver(frame(this.index)); else this.deliver(mutate(this.index,e)); }
    close() { if(this.readyState===3)return;this.readyState=3;closeCount++;this.emit("close"); }
    terminate() {this.close();}
  }
  const deps = {
    now:()=>now, delay:async()=>{}, paceMs:0, timeoutMs:1000,
    fetch: (async(url: any, init: any) => {
      calls++;
      assert.equal(init.redirect,"error"); assert.ok(init.signal);
      const path=new URL(String(url)).pathname;
      if(path === "/auth/v1/token") {
        if(o.networkFail) throw Object.assign(new Error(marker),{cause:{code:"CERT_HAS_EXPIRED"}});
        if(o.loginFail && login===1) return response({message:marker},400);
        const i=login++;return response({user:{id:T.users[i]},access_token:`${marker}_${i}`,refresh_token:`${marker}_refresh_${i}`});
      }
      if(path === "/auth/v1/logout") {logout++;assert.equal(new URL(String(url)).search,"?scope=local");return new Response(null,{status:o.logoutFail?500:204});}
      const i=Number(String(init.headers.authorization).split("_").at(-1));assert.ok(i>=0&&i<4);
      if(path === "/matches/3b0d32dfca90416dba616d5ede5cbefd/snapshot") return o.priorRoomExists ? response({status:"playing"}) : response({error:"not_found"},404);
      if(path === "/matches") {m=createMatch(id,T.users[0],now);if(o.lostCreate)throw new Error(marker);return response({type:"created",matchId:id});}
      if(path.endsWith("/snapshot")) {
        const f=frame(i);if(m.lastRound){httpRoundCount++;if(o.httpLeak)(f.payload.public.lastRound as any).players[0].hand=[0];}
        return response(f);
      }
      if(path.endsWith("/join") || path.endsWith("/action")) {
        const e=JSON.parse(init.body);if(path.endsWith("/join"))e.expectedVersion=m.version;
        return response(mutate(i,e));
      }
      if(path.endsWith("/ticket"))return response({type:"ticket",ticket:String(i+1).repeat(64),expiresAt:now+30000});
      throw Error("unexpected_fixture_route");
    }) as typeof fetch,
    createWebSocket: (url: string, options: any)=> {
      assert.ok(url.startsWith(T.workerUrl.replace("https:","wss:")));assert.ok(!url.includes("?"));
      assert.equal(options.followRedirects,false);assert.equal(options.maxPayload,65536);
      const i=Number(String(options.headers.Authorization).split("_").at(-1));return new Socket(i);
    }
  };
  return {deps,stats:()=>({login,logout,calls,closeCount,httpRoundCount,status:m?.status})};
}

test("MASTER99 offline real-engine four-account match completes; checks every round on HTTP and all four WSS projections", async()=>{
  const f=fixture(), input=bytes(), r=await runRoundPrivacy(input,f.deps);
  assert.equal(r.status,"PASS",JSON.stringify(r));assert.ok(PRIVACY_CHECKS.every(k=>r.checks[k]==="PASS"));
  assert.ok(r.roundsVerified>=1);assert.equal(r.httpSnapshotsVerified,4*r.roundsVerified);assert.equal(r.websocketBroadcastsVerified,4*r.roundsVerified);
  assert.equal(f.stats().status,"completed");assert.equal(f.stats().closeCount,4);assert.equal(f.stats().logout,4);
  assert.equal(r.cleanupState,"PASS");assert.ok(input.every((n: number)=>n===0));assert.ok(!JSON.stringify(r).includes(marker));
});
for(const [name, options, code, phase] of [
  ["HTTP round-end leak",{httpLeak:true},"public_projection_leak","round_http_privacy"],
  ["fourth socket round-end leak",{wsLeak:true},"public_projection_leak",null],
  ["private data outside public patch",{envelopeLeak:true},"public_projection_leak",null],
  ["incorrect private seat",{wrongSeat:true},"private_snapshot_invalid","websocket_connect"],
  ["partial authentication",{loginFail:true},"signin_rejected","staging_login"],
  ["TLS validation",{networkFail:true},"network_tls_validation_failed","staging_login"],
  ["lost room creation response",{lostCreate:true},"network_request_failed","room_create"],
  ["authoritative action rejection",{actionReject:true},"action_rejected","round_play"],
  ["logout failure",{logoutFail:true},"cleanup_logout_failed","cleanup"],
] as const) test(`MASTER99 ${name} fails closed with sanitized evidence`,async()=>{
  const f=fixture(options), input=bytes(),r=await runRoundPrivacy(input,f.deps);
  assert.equal(r.status,"FAIL");assert.equal(r.failure.code,code);if(phase)assert.equal(r.failure.phase,phase);
  assert.ok(!JSON.stringify(r).includes(marker));assert.ok(input.every((n: number)=>n===0));assert.equal(f.stats().logout,f.stats().login);
  if(options.httpLeak || options.wsLeak || options.lostCreate || options.actionReject || options.logoutFail)assert.equal(r.cleanupState,"UNRESOLVED");
});
test("MASTER99 public projection enforces normal/blocked summaries and numeric initial13 hand counter",()=>{
  const summary:any={kind:"normal",round:1,players:Array.from({length:4},(_,seat)=>({seat,points:0,pips:0})),initial13:{hands:1}};
  for(const kind of ["normal","locked","tie"])assert.doesNotThrow(()=>assertPublicProjection({lastRound:{...summary,kind}}));
  for(const mutate of [
    (v:any)=>v.lastRound.players[2].hand=[0], (v:any)=>v.lastRound.players[2].userId=T.users[2],
    (v:any)=>v.lastRound.players[0].points="0",(v:any)=>v.lastRound.initial13.hands=[0],
    (v:any)=>v.lastRound.cards=[0],(v:any)=>v.lastRound.initial13.extra=[0],
    (v:any)=>v.lastRound.actor=T.users[1],(v:any)=>v.lastRound.players[0].token=marker,
    (v:any)=>v.lastRound.actor={cards:[0]},(v:any)=>v.handCounts=[[0],0,0,0],
    (v:any)=>v.board=[{id:0,left:0,right:0,sequence:0,side:"left",privateTiles:[0]}],
  ]){const v={lastRound:structuredClone(summary)};mutate(v);assert.throws(()=>assertPublicProjection(v));}
});
test("MASTER101 real ACK duplicate flag is public Boolean metadata, never an arbitrary payload",()=>{
  const ack={v:1,type:"ack",matchId:id,stateVersion:1,moveId:id,serverTime:1700000000000};
  for(const duplicate of [false,true]) assert.doesNotThrow(()=>assertFrameEnvelope({...ack,duplicate}));
  for(const duplicate of [null,"false",0,{hand:[0]}]) assert.throws(()=>assertFrameEnvelope({...ack,duplicate}));
  for(const field of ["hand","hands","token","userId","privateMetadata"]) assert.throws(()=>assertFrameEnvelope({...ack,[field]:marker}));
});
test("MASTER101 verifies historical room absence and completes fresh match with clean cleanup",async()=>{
  const f=fixture(), r=await runRoundPrivacy(bytes(),{...f.deps,priorMatchId:"3b0d32dfca90416dba616d5ede5cbefd"});
  assert.equal(r.status,"PASS");assert.equal(r.priorRoomCleanup,"PASS");assert.equal(r.cleanupState,"PASS");
});
test("MASTER101 unresolved historical room stops before creating another room and logs out",async()=>{
  const f=fixture({priorRoomExists:true}),r=await runRoundPrivacy(bytes(),{...f.deps,priorMatchId:"3b0d32dfca90416dba616d5ede5cbefd"});
  assert.equal(r.status,"FAIL");assert.equal(r.failure.code,"prior_room_cleanup_unresolved");
  assert.equal(r.matchId,"");assert.equal(f.stats().logout,4);assert.equal(f.stats().status,undefined);
});
test("MASTER99 staging pins reject before any I/O; input bytes wiped",async()=>{
  const f=fixture(),input=bytes(v=>v.workerUrl="https://production.invalid"),r=await runRoundPrivacy(input,f.deps);
  assert.equal(r.failure.code,"input_pins_mismatch");assert.equal(f.stats().calls,0);assert.ok(input.every((n: number)=>n===0));
});
test("MASTER99 combined coordinator shares one private input with two sequential in-memory suites",async()=>{
  const input=bytes(),order:string[]=[],copies:Uint8Array[]=[];
  const r=await runVerification(input,false,{
    acceptance:async b=>{copies.push(b);assert.equal(JSON.parse(Buffer.from(b).toString()).credentials.length,4);order.push("acceptance");return {status:"PASS"} as any;},
    privacy:async b=>{copies.push(b);assert.equal(JSON.parse(Buffer.from(b).toString()).credentials[0].password,marker);order.push("privacy");return {...privacyEvidence(),status:"PASS"};}
  });
  assert.equal(r.status,"PASS");assert.deepEqual(order,["acceptance","privacy"]);assert.ok(input.every((n: number)=>n===0));assert.ok(copies.every(b=>b.every((n: number)=>n===0)));
});
test("MASTER99 combined coordinator skips privacy on acceptance failure and still wipes input",async()=>{
  const input=bytes();let called=false;
  const r=await runVerification(input,false,{acceptance:async()=>({status:"FAIL"} as any),privacy:async()=>{called=true;return privacyEvidence();}});
  assert.equal(r.failureCode,"acceptance_failed_privacy_skipped");assert.equal(r.privacy.status,"NOT TESTED");assert.equal(called,false);assert.ok(input.every((n: number)=>n===0));
});
test("MASTER99 standalone privacy mode does not rerun the original 13 checks",async()=>{
  const input=bytes();let called=false;
  const r=await runVerification(input,true,{acceptance:async()=>{called=true;throw Error("unexpected");},privacy:async()=>({...privacyEvidence(),status:"PASS"})});
  assert.equal(r.mode,"privacy-only");assert.equal(r.status,"PASS");assert.equal(called,false);assert.equal(r.acceptance,null);
});

