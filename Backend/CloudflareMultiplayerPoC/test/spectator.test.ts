import test from "node:test";
import assert from "node:assert/strict";
import { Miniflare, createFetchMock } from "miniflare";
import { build } from "esbuild";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
import { createMatch } from "../src/match/MatchEngine";
import { users, pilotBindings } from "./pilot-fixtures";
const watchers = Array.from({length:8},(_,i)=>`00000000-0000-4000-8000-${String(i+10).padStart(12,"0")}`);
const id = "b".repeat(32);
async function waitFor(p:()=>boolean) {
  const until=Date.now()+5000;
  while(!p()) { if(Date.now()>until) throw Error("spectator timeout"); await new Promise(r=>setTimeout(r,5)); }
}
async function fixture(extraBindings: Record<string,string> = {}) {
  const compiled=await build({entryPoints:[fileURLToPath(new URL("./spectator-worker.ts",import.meta.url))],bundle:true,format:"esm",platform:"browser",external:["cloudflare:workers"],write:false});
  const mock=createFetchMock();mock.disableNetConnect();
  mock.get("https://spectator-fixture.supabase.co").intercept({path:"/rest/v1/rpc/verify_table_gift",method:"POST"}).reply(200,"true").persist();
  mock.get("https://spectator-fixture.supabase.co").intercept({path:"/rest/v1/rpc/sync_social_match_roster",method:"POST"})
    .reply(200,{match_id:"bbbbbbbb-bbbb-bbbb-bbbb-bbbbbbbbbbbb",active:true,expires_at:new Date(Date.now()+3600000).toISOString()}).persist();
  const mf=new Miniflare({fetchMock:mock,modules:true,script:compiled.outputFiles[0].text,compatibilityDate:"2026-07-30",
    bindings:{...pilotBindings,PILOT_OPEN_ACCESS:"true",FRIENDS_VS_BOTS:"on",...extraBindings},
    durableObjects:{MATCHES:{className:"SpectatorMatch",useSQLite:true},PILOT_GUARD:{className:"SpectatorGuard",useSQLite:true}}});
  const sockets:any[]=[];
  const call=(path:string,user=users[0],body?:unknown,headers:Record<string,string>={})=>mf.dispatchFetch("https://internal"+path,{
    method:body===undefined?"GET":"POST",headers:{"x-test-id":id,"x-match":id,"x-user":user,"x-exp":String(Date.now()+3600000),...headers},body:body===undefined?undefined:JSON.stringify(body)});
  const ticket=(user=watchers[0],headers:Record<string,string>={})=>call("/ticket",user,{}, {"X-Domino-Spectate":"1",...headers});
  const connect=async(user=watchers[0],credential?:any)=>{
    const t=credential??await (await ticket(user)).json() as any;
    assert.ok(t.ticket,JSON.stringify(t));
    const WS=createRequire(import.meta.url)("ws"),messages:any[]=[];
    const ws=new WS((await mf.ready).origin.replace(/^http/,"ws")+"/ws",{headers:{"x-test-id":id,"x-user":user,"x-exp":String(Date.now()+3600000),"X-WebSocket-Ticket":t.ticket}});
    sockets.push(ws);ws.on("error",()=>{});ws.on("message",(raw:Buffer)=>{messages.push(String(raw)==="pong"?"pong":JSON.parse(String(raw)));});
    await waitFor(()=>messages.some(x=>x.type==="snapshot"));
    return {ws,messages,send:(data:any)=>ws.send(typeof data==="string"?data:JSON.stringify(data))};
  };
  const m=createMatch(id,users[0],Date.now());
  m.players=users.map((userId,seat)=>({userId,seat,ready:true}));m.status="lobby_ready";
  const seeded=await call("/__test/seed",users[0],m); assert.equal(seeded.status,200,await seeded.text());
  return {mf,call,ticket,connect,m,dispose:async()=>{sockets.forEach(ws=>ws.terminate());await mf.dispose();}};
}
test("spectator tickets, capacity, guest restrictions and member header",async()=>{
  const f=await fixture();try {
    const member=await (await f.ticket(users[0])).json() as any;assert.ok(member.ticket);assert.equal(member.spectator,undefined);
    const guest=await f.ticket(watchers[0],{"x-player-anonymous":"1"});assert.equal(guest.status,403);assert.equal((await guest.json() as any).error,"guest_friend_room_only");
    await f.call("/__spectator/state",users[0],{...f.m,mode:"friends_vs_bots"});
    assert.equal((await f.ticket(watchers[0],{"x-player-anonymous":"1"})).status,403,"guest cannot spectate even a guest-enabled room");
    for(const status of ["waiting","lobby_ready","playing","round_completed","extension_vote","completed"] as const) {
      await f.call("/__spectator/state",users[0],{...f.m,status,version:f.m.version+1});
      const t=await (await f.ticket()).json() as any;assert.equal(t.spectator,true,status);
    }
    await f.call("/__spectator/state",users[0],{...f.m,status:"abandoned"});
    assert.equal((await f.ticket()).status,404);
    await f.call("/__spectator/state",users[0],f.m);
    const spare=await (await f.ticket(watchers[6])).json() as any;
    for(const user of watchers.slice(0,6)) await f.connect(user);
    const seventh=await f.ticket(watchers[7]);assert.equal((await seventh.json() as any).error,"spectators_full");
    const upgrade=await f.call("/ws",watchers[6],undefined,{Upgrade:"websocket","X-WebSocket-Ticket":spare.ticket});
    assert.equal(upgrade.status,429);
  }finally{await f.dispose();}
});
test("spectator is read only, receives only rematch social, and becomes a normal member after join",async()=>{
  const f=await fixture();try {
    const before=await (await f.call("/__test/inspect")).json() as any;
    const w=await f.connect(),member=await f.connect(users[0]);
    w.send({v:1,type:"social_hello"});w.send({v:1,type:"get_snapshot"});w.send("ping");
    await waitFor(()=>w.messages.includes("pong"));
    assert.deepEqual(w.messages.find(x=>x.type==="snapshot").payload.hand,[]);
    assert.equal(w.messages.find(x=>x.type==="snapshot").payload.seat,null);
    for(const data of [{v:1,type:"action",moveId:"spectator-join",expectedVersion:f.m.version,action:{type:"join_match"}},
      {v:1,type:"social",social:{type:"reaction",reactionId:1}}]) w.send(data);
    await waitFor(()=>w.messages.filter(x=>x.error==="not_member").length===2);
    assert.equal(w.ws.readyState,1);
    const after=await (await f.call("/__test/inspect")).json() as any;
    assert.deepEqual(after.state,before.state);for(const key of ["requests","quota","events"]) assert.equal(after[key],before[key]);
    // Member connection can touch inactivity; spectator messages after it cannot.
    const active=await (await f.call("/__spectator/inactive")).json();
    w.send("ping");await waitFor(()=>w.messages.filter(x=>x==="pong").length===2);
    assert.deepEqual(await (await f.call("/__spectator/inactive")).json(),active);
    member.send({v:1,type:"social_hello"});member.send({v:1,type:"social",social:{type:"reaction",reactionId:1}});
    await waitFor(()=>member.messages.some(x=>x.type==="social"));
    const done={...f.m,status:"completed",version:f.m.version+1};await f.call("/__spectator/state",users[0],done);
    member.send({v:1,type:"social",social:{type:"rematch_offer",roomId:"c".repeat(32)}});
    await waitFor(()=>w.messages.some(x=>x.type==="social"));
    assert.ok(w.messages.filter(x=>x.type==="social").every(x=>x.social.type==="rematch_offer"));
    assert.ok(!w.messages.some(x=>x.type==="social_state"));
    const open={...f.m,players:f.m.players.slice(0,3),status:"waiting",version:done.version+1};
    await f.call("/__spectator/state",users[0],open);
    const joined=await f.call("/join",watchers[0],{v:1,type:"action",moveId:"normal-join",expectedVersion:open.version,action:{type:"join_match"}});
    assert.equal(joined.status,200,await joined.text());
    w.send({v:1,type:"social_hello"});await waitFor(()=>w.messages.some(x=>x.type==="social_state"));
  }finally{await f.dispose();}
});
test("spectator never receives tiles in a hand across deal, every play, round end and next deal",async()=>{
  const f=await fixture();try {
    const w=await f.connect();
    const started=await f.call("/action",users[0],{v:1,type:"action",moveId:"start-spectated",expectedVersion:f.m.version,action:{type:"start_match",target:6}});
    assert.equal(started.status,200,await started.text());
    let m=(await (await f.call("/__test/inspect")).json() as any).state;
    const round=m.round;let ended=false,steps=0;
    while(steps++<250) {
      m=await (await f.call("/__spectator/step")).json() as any;
      if(m.status==="round_completed") ended=true;
      if(ended&&m.status==="playing"&&m.round>round) break;
    }
    assert.ok(ended);assert.ok(steps<250,"next deal reached");
    w.send({v:1,type:"get_snapshot"});await waitFor(()=>w.messages.filter(x=>x.type==="snapshot").length===2);
    assert.ok(w.messages.filter(x=>x.type==="event").length>10);
    assert.ok(w.messages.filter(x=>x.type==="private_snapshot").length>=2);
    function check(value:any):void {
      if(!value||typeof value!=="object") return;
      for(const [key,child] of Object.entries(value)) {
        if(key==="hand") assert.deepEqual(child,[]);
        if(key==="hands") assert.equal(typeof child,"number","public initial13 hand count only");
        assert.ok(!["reward","rewards","rewardPersistence","finalizationId"].includes(key),key);
        check(child);
      }
    }
    w.messages.forEach(check);assert.equal(w.ws.readyState,1);
  }finally{await f.dispose();}
});



test("completed-table spectator keeps its guarded lease for rematch; watching does not alter registry membership or inactivity",async()=>{
  const f=await fixture();try {
    assert.equal((await f.call("/__spectator/guard",users[0],{op:"reserve",user:users[0],matchId:id})).status,200);
    const before=await (await f.call("/__spectator/guard")).json();
    const w=await f.connect();w.send({v:1,type:"social_hello"});w.send("ping");
    await waitFor(()=>w.messages.includes("pong"));
    assert.deepEqual(await (await f.call("/__spectator/guard")).json(),before);
    await f.call("/__spectator/guard",users[0],{op:"finish",matchId:id,completed:true});
    await f.call("/__spectator/state",users[0],{...f.m,status:"completed",version:1});
    w.send({v:1,type:"get_snapshot"});
    await waitFor(()=>w.messages.filter(x=>x.type==="snapshot").length===2||w.ws.readyState!==1);
    assert.equal(w.ws.readyState,1,JSON.stringify(w.messages));
    const late=await f.connect(watchers[1]);late.send("ping");
    await waitFor(()=>late.messages.includes("pong")||late.ws.readyState!==1);
    assert.equal(late.ws.readyState,1,JSON.stringify(late.messages));
    const nextId="d".repeat(32);
    await f.call("/__spectator/guard",users[0],{op:"reserve",user:users[0],matchId:nextId});
    const next=await f.call("/__spectator/guard",watchers[0],{op:"connect",user:watchers[0],matchId:nextId,expiresAt:Date.now()+3600000});
    assert.equal(next.status,200,"a completed-table spectator can connect to the offered next table");
    const third=await f.call("/__spectator/guard",watchers[0],{op:"connect",user:watchers[0],matchId:"e".repeat(32),expiresAt:Date.now()+3600000});
    assert.equal(third.status,429,"the replacement lease is fenced to its new active table");

  }finally{await f.dispose();}
});
test("tournament objects refuse spectator requests",async()=>{
  const f=await fixture({TOURNAMENT_HOSTING:"on",SUPABASE_SERVICE_ROLE_KEY:"fixture-only",SUPABASE_URL:"https://spectator-fixture.supabase.co",TOURNAMENT_WORKER_HOST:"fixture.example"});try {
    await f.call("/__spectator/tournament",users[0],{});
    const refused=await f.ticket(watchers[0],{"x-tournament-session":"fixture"});assert.equal(refused.status,403);
    assert.equal((await refused.json() as any).error,"not_member");
  }finally{await f.dispose();}
});


test("spectator column upgrades old tickets safely and idempotently",async()=>{
  const f=await fixture();try {
    const t=await (await f.ticket(users[0])).json() as any;
    const migrated=await f.call("/__spectator/legacy-tickets",users[0],{});
    assert.deepEqual(await migrated.json(),[{spectator:0}]);
    const member=await f.connect(users[0],t);assert.equal(member.ws.readyState,1);
    assert.equal((await (await f.ticket()).json() as any).spectator,true);
  }finally{await f.dispose();}
});

test("late spectators receive the existing rematch offer after social hello",async()=>{
  const f=await fixture();try {
    await f.call("/__spectator/state",users[0],{...f.m,status:"completed",version:1});
    const member=await f.connect(users[0]);member.send({v:1,type:"social_hello"});
    member.send({v:1,type:"social",social:{type:"rematch_offer",roomId:"c".repeat(32)}});
    await waitFor(()=>member.messages.some(x=>x.type==="social"));
    const late=await f.connect();late.send({v:1,type:"social_hello"});late.send({v:1,type:"get_snapshot"});
    await waitFor(()=>late.messages.filter(x=>x.type==="snapshot").length===2);
    assert.ok(late.messages.some(x=>x.type==="social"&&x.social.type==="rematch_offer"));
    assert.ok(!late.messages.some(x=>x.type==="social_state"));
  }finally{await f.dispose();}
});
test("a bot seat can never provide private hand access to a spectator",async()=>{
  const f=await fixture();try {
    const m={...f.m,botSeats:[3],hands:[[1],[2],[3],[4]]};
    await f.call("/__spectator/state",users[0],m);
    const watcher=await f.connect(users[3]);
    assert.deepEqual(watcher.messages.find(x=>x.type==="snapshot").payload.hand,[]);
    assert.equal(watcher.messages.find(x=>x.type==="snapshot").payload.seat,null);
    watcher.send({v:1,type:"get_snapshot"});await waitFor(()=>watcher.messages.filter(x=>x.type==="snapshot").length===2);
    assert.deepEqual(watcher.messages.at(-1).payload.hand,[]);
  }finally{await f.dispose();}
});

test("spectators receive neither paid gift events nor gift social state",async()=>{
  const f=await fixture({SUPABASE_SERVICE_ROLE_KEY:"fixture-only",SUPABASE_URL:"https://spectator-fixture.supabase.co"});try {
    await f.call("/__spectator/state",users[0],{...f.m,status:"playing",turn:0,deadline:Date.now()+120000});
    const w=await f.connect(),member=await f.connect(users[0]);
    w.send({v:1,type:"social_hello"});w.send("ping");await waitFor(()=>w.messages.includes("pong"));
    member.send({v:1,type:"social_hello"});await waitFor(()=>member.messages.some(x=>x.type==="social_state"&&x.giftsEnabled));
    member.send({v:1,type:"social",social:{type:"table_gift",eventId:"11111111-1111-4111-8111-111111111111",toSeat:1,itemKey:"drink_lemon_tea"}});
    await waitFor(()=>member.messages.some(x=>x.type==="social"&&x.social.type==="table_gift"));
    w.send({v:1,type:"get_snapshot"});await waitFor(()=>w.messages.filter(x=>x.type==="snapshot").length===2);
    assert.ok(!w.messages.some(x=>x.type==="social"||x.type==="social_state"));
  }finally{await f.dispose();}
});

test("spectator snapshots and ping charge the same Guard rate budgets as members",async()=>{
  const f=await fixture();try {
    const w=await f.connect();w.send("ping");w.send({v:1,type:"get_snapshot"});
    await waitFor(()=>w.messages.filter(x=>x.type==="snapshot").length===2);
    const budgets=await (await f.call("/__spectator/budgets")).json() as any[];
    assert.equal(budgets.find(x=>x.key===`game:${watchers[0]}`)?.count,2);
    assert.equal(budgets.find(x=>x.key===`game1:${watchers[0]}`)?.count,2);
  }finally{await f.dispose();}
});

test("spectators can watch completed registry rows retained from before the migration",async()=>{
  const f=await fixture();try {
    await f.call("/__spectator/guard",users[0],{op:"reserve",user:users[0],matchId:id});
    await f.call("/__spectator/guard",users[0],{op:"finish",matchId:id,completed:true});
    await f.call("/__spectator/legacy-completed");
    const before=await (await f.call("/__spectator/guard")).json() as any;
    await f.call("/__spectator/state",users[0],{...f.m,status:"completed",version:1});
    const w=await f.connect();w.send("ping");
    await waitFor(()=>w.messages.includes("pong")||w.ws.readyState!==1);
    assert.equal(w.ws.readyState,1,JSON.stringify(w.messages));
    assert.ok(w.messages.includes("pong"));
    const after=await (await f.call("/__spectator/guard")).json() as any;
    assert.deepEqual(after.matches,before.matches.map((m:any)=>({...m,completed:1})));
    assert.deepEqual(after.members,before.members);
  }finally{await f.dispose();}
});
