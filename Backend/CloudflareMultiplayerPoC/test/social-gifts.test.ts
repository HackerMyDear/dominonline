import test from "node:test";
import assert from "node:assert/strict";
import { Miniflare, createFetchMock } from "miniflare";
import { build } from "esbuild";
import { fileURLToPath } from "node:url";
import { createRequire } from "node:module";
import { createMatch } from "../src/match/MatchEngine";
import { place, tile } from "../src/match/DominoRules";
import { users, pilotBindings } from "./pilot-fixtures";

const id = "a".repeat(32);
async function waitFor(predicate: () => boolean) {
  const until = Date.now()+5000;
  while (!predicate()) {
    if (Date.now()>until) throw Error("social WebSocket condition timed out");
    await new Promise(resolve => setTimeout(resolve,5));
  }
}
test("paid gift presentation persists across actual TCP reconnect and stays outside legacy/gameplay frames", async () => {
  const compiled = await build({ entryPoints:[fileURLToPath(new URL("./verification-worker.ts",import.meta.url))],
    bundle:true,format:"esm",platform:"browser",external:["cloudflare:workers"],write:false });
  const mock = createFetchMock();
  const synced:Promise<any>[]=[];
  let bridgeFailed=false;
  mock.disableNetConnect();
  mock.get("https://social-fixture.supabase.co").intercept({path:"/rest/v1/rpc/verify_table_gift",method:"POST"})
    .reply(200,"true").persist();
  mock.get("https://social-fixture.supabase.co").intercept({path:"/rest/v1/rpc/sync_social_match_roster",method:"POST"})
    .reply(options=>{
      synced.push(new Response(options.body as any).text().then(text=>JSON.parse(text)));
      return {statusCode:bridgeFailed?503:200,data:bridgeFailed?{error:"fixture_unavailable"}:
        {match_id:"aaaaaaaa-aaaa-aaaa-aaaa-aaaaaaaaaaaa",active:true,expires_at:new Date(Date.now()+120000).toISOString()},
        responseOptions:{headers:{"content-type":"application/json"}}};
    }).persist();
  const mf = new Miniflare({ modules:true,script:compiled.outputFiles[0].text,compatibilityDate:"2026-07-30",fetchMock:mock,
    bindings:{...pilotBindings,SUPABASE_URL:"https://social-fixture.supabase.co",SUPABASE_SERVICE_ROLE_KEY:"fixture-only-secret"},
    durableObjects:{MATCHES:{className:"VerificationMatch",useSQLite:true},PILOT_GUARD:{className:"VerificationGuard",useSQLite:true}} });
  const call = (path:string,user=users[0],body?:unknown) => mf.dispatchFetch("https://internal"+path,{
    method:body===undefined?"GET":"POST",headers:{"x-test-id":id,"x-match":id,"x-user":user,"x-exp":String(Date.now()+3600000)},
    body:body===undefined?undefined:JSON.stringify(body) });
  const RealWebSocket = createRequire(import.meta.url)("ws");
  const sockets:any[]=[];
  const connect = async(user:string,social=true,dropFirstOwnGift=false) => {
    const ticket = await (await call("/ticket",user,{})).json() as any;
    const messages:any[]=[];
    const ws = new RealWebSocket((await mf.ready).origin.replace(/^http/,"ws")+"/ws",{
      headers:{"x-test-id":id,"x-user":user,"x-exp":String(Date.now()+3600000),"X-WebSocket-Ticket":ticket.ticket} });
    sockets.push(ws);
    let droppedOwnGift=false;
    ws.on("message",(raw:Buffer)=>{
      const message=JSON.parse(String(raw));
      if(dropFirstOwnGift&&!droppedOwnGift&&message.type==="social"&&message.seat===0&&message.social.type==="table_gift") {
        droppedOwnGift=true;return;
      }
      messages.push(message);
    });
    ws.on("error",()=>{});
    await waitFor(()=>messages.some(x=>x.type==="snapshot"));
    if(social) {
      ws.send(JSON.stringify({v:1,type:"social_hello"}));
      await waitFor(()=>messages.some(x=>x.type==="social_state"));
    }
    return {ws,messages,get droppedOwnGift(){return droppedOwnGift;}};
  };
  try {
    const m=createMatch(id,users[0],Date.now());
    m.players=users.map((userId,seat)=>({userId,seat,ready:true}));
    m.status="playing";m.turn=0;m.deadline=Date.now()+120000;m.version=7;
    m.hands=[[tile(1,2)],[tile(3,4)],[tile(4,5)],[tile(5,6)]];
    m.board=place([],tile(1,1),"left",0);m.sequence=1;m.opening=false;m.firstOfSet=false;
    m.initial13={...m.initial13!,active:false,committed:true};m.target=3;m.setScores=[100,0];m.matchWins=[2,0];
    const seeded=await call("/__test/seed",users[0],m);
    assert.equal(seeded.status,200,await seeded.text());
    const first=await connect(users[0],true,true),second=await connect(users[1]),legacy=await connect(users[2],false);
    const initial=first.messages.find(x=>x.type==="social_state");
    assert.deepEqual(initial,{v:1,type:"social_state",matchId:id,giftsEnabled:true,
      seats:users.map((userId,seat)=>({seat,userId,giftedDrinkKey:""}))});
    const before=await (await call("/__test/inspect")).json() as any;
    const gift={v:1,type:"social",social:{type:"table_gift",eventId:"11111111-1111-4111-8111-111111111111",toSeat:1,itemKey:"drink_lemon_tea"}};
    first.ws.send(JSON.stringify(gift));
    await waitFor(()=>second.messages.some(x=>x.type==="social"&&x.social.type==="table_gift"));
    await waitFor(()=>second.messages.some(x=>x.type==="social_state"&&x.seats[1].giftedDrinkKey==="drink_lemon_tea"));
    assert.deepEqual(second.messages.find(x=>x.type==="social"),{...gift,matchId:id,seat:0});
    await waitFor(()=>first.droppedOwnGift);
    first.ws.send(JSON.stringify(gift));
    await waitFor(()=>first.messages.some(x=>x.type==="social"&&x.social.eventId===gift.social.eventId));
    first.ws.send(JSON.stringify({v:1,type:"get_snapshot"}));
    await waitFor(()=>first.messages.filter(x=>x.type==="snapshot").length===2);
    assert.equal(second.messages.filter(x=>x.type==="social").length,1,"receipt replay must not repeat the bubble");
    first.ws.send(JSON.stringify({...gift,social:{...gift.social,itemKey:"drink_turkish_coffee"}}));
    await waitFor(()=>first.messages.some(x=>x.type==="error"&&x.error==="malformed_message"));
    assert.equal(second.messages.filter(x=>x.type==="social").length,1,"different payload cannot reuse the same receipt");
    second.ws.close();
    const resumed=await connect(users[1]);
    assert.equal(resumed.messages.find(x=>x.type==="social_state").seats[1].giftedDrinkKey,"drink_lemon_tea");
    legacy.ws.send(JSON.stringify({v:1,type:"get_snapshot"}));
    await waitFor(()=>legacy.messages.filter(x=>x.type==="snapshot").length===2);
    assert.ok(legacy.messages.every(x=>x.type==="snapshot"),"legacy receives no unknown social frames or identity roster");
    const after=await (await call("/__test/inspect")).json() as any;
    assert.deepEqual(after.state,before.state);
    for(const key of ["requests","quota","events"]) assert.equal(after[key],before[key]);
    // A local-only fixture expires the refresh cache, then exercises the real
    // alarm path without waiting a minute or changing any gameplay deadline.
    await new Promise(resolve=>setTimeout(resolve,1100));
    bridgeFailed=true;
    const failedRefresh=await call("/__test/social-refresh");await failedRefresh.json();
    await waitFor(()=>resumed.messages.some(x=>x.type==="social_state"&&x.giftsEnabled===false));
    const unapplied={...gift,social:{...gift.social,eventId:"22222222-2222-4222-8222-222222222222",itemKey:"drink_turkish_coffee"}};
    first.ws.send(JSON.stringify(unapplied));
    first.ws.send(JSON.stringify(gift));
    first.ws.send(JSON.stringify({v:1,type:"get_snapshot"}));
    await waitFor(()=>first.messages.filter(x=>x.type==="snapshot").length===3);
    assert.equal(first.messages.filter(x=>x.type==="social"&&x.social.eventId===gift.social.eventId).length,2,"applied receipt retry echoes to its owner during bridge outage");
    assert.ok(!first.messages.some(x=>x.type==="social"&&x.social.eventId===unapplied.social.eventId),"unapplied event is never acknowledged while bridge is unavailable");
    assert.equal(resumed.messages.filter(x=>x.type==="social").length,0,"duplicate owner acknowledgment never rebroadcasts to observers");
    assert.deepEqual((await (await call("/__test/inspect")).json() as any).state,before.state);
    bridgeFailed=false;
    const refreshCount=synced.length;
    const restoredRefresh=await call("/__test/social-refresh");await restoredRefresh.json();
    await waitFor(()=>synced.length>refreshCount&&resumed.messages.at(-1)?.giftsEnabled===true);
    first.ws.send(JSON.stringify({v:1,type:"action",moveId:"gift-final-move",expectedVersion:7,
      action:{type:"play_tile",tileId:tile(1,2),side:"right"}}));
    await waitFor(()=>resumed.messages.some(x=>x.type==="social_state"&&!x.giftsEnabled&&x.seats[1].giftedDrinkKey===""));
    const finalSync=await synced.at(-1)!;
    assert.equal(finalSync.active,false,"completed match deactivates the trusted backend roster");
    assert.deepEqual(finalSync.roster,[]);
  } finally {
    for(const ws of sockets) ws.terminate();
    await mf.dispose();
  }
});
