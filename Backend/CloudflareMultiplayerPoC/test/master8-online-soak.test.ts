import test from "node:test";
import assert from "node:assert/strict";
import { Miniflare, createFetchMock } from "miniflare";
import { build } from "esbuild";
import { fileURLToPath } from "node:url";
import { generateKeyPair, exportJWK, SignJWT } from "jose";
import { pilotBindings, users } from "./pilot-fixtures";
import { lifecycle } from "./lifecycle-trace";

// Bounded local real-runtime acceptance; complements, never impersonates, native E2E.
test("MASTER8 bounded gateway soak: two concurrent rooms, repeated joins/reconnects, malformed frames and lobby cleanup", async () => {
  const issuer="https://master8-soak.supabase.co", pair=await generateKeyPair("ES256");
  const jwk={...await exportJWK(pair.publicKey),kid:"local-soak",alg:"ES256"};
  const mock=createFetchMock();mock.disableNetConnect();
  mock.get(issuer).intercept({path:"/auth/v1/.well-known/jwks.json"}).reply(200,{keys:[jwk]},{headers:{"content-type":"application/json"}}).persist();
  const tokens=await Promise.all(users.map(sub=>new SignJWT({sub,role:"authenticated"}).setProtectedHeader({alg:"ES256",kid:jwk.kid}).setIssuer(issuer+"/auth/v1").setAudience("authenticated").setExpirationTime("10m").sign(pair.privateKey)));
  const script=(await build({entryPoints:[fileURLToPath(new URL("../src/worker.ts",import.meta.url))],bundle:true,format:"esm",platform:"browser",external:["cloudflare:workers"],write:false})).outputFiles[0].text;
  const mf=new Miniflare({modules:true,script,host:"127.0.0.1",compatibilityDate:"2026-07-30",fetchMock:mock,
    bindings:{...pilotBindings,PILOT_MAX_ACTIVE_MATCHES:"2",SUPABASE_URL:issuer,SUPABASE_PUBLISHABLE_KEY:"isolated-public-key"},
    durableObjects:{MATCHES:{className:"MatchDurableObject",useSQLite:true},PILOT_GUARD:{className:"PilotGuard",useSQLite:true}}});
  const sockets:{close(code?:number,reason?:string):void}[]=[];
  const request=async(path:string,who:number,body?:unknown,extra:Record<string,string>={})=>mf.dispatchFetch("https://local"+path,{
    method:body===undefined?"GET":"POST",headers:{Authorization:`Bearer ${tokens[who]}`,"CF-Connecting-IP":`127.0.0.${who+1}`,"content-type":"application/json",...extra},body:body===undefined?undefined:JSON.stringify(body)});
  const envelope=(version:number,action:unknown)=>({v:1,type:"action",expectedVersion:version,moveId:crypto.randomUUID(),action});
  const post=async(id:string,who:number,version:number,action:unknown,route="action")=>{
    const r=await request(`/matches/${id}/${route}`,who,envelope(version,action));
    const b=await r.json() as any;assert.equal(r.status,200,JSON.stringify(b));return b;
  };
  const snapshot=async(id:string,who:number)=>{const r=await request(`/matches/${id}/snapshot`,who);assert.equal(r.status,200);return await r.json() as any;};
  const wait=async(pred:()=>boolean)=>{const deadline=Date.now()+5000;while(!pred()){assert(Date.now()<deadline,"local socket deadline");await new Promise(r=>setTimeout(r,5));}};
  let reconnects=0;
  try{
    await mf.ready;
    for(let cycle=0;cycle<2;cycle++){
      const rooms=await Promise.all([0,1].map(async offset=>{
        const owner=cycle*2+offset,r=await request("/matches",owner,{});assert.equal(r.status,200);return {id:(await r.json() as any).matchId as string,owner};
      }));
      assert.notEqual(rooms[0].id,rooms[1].id);
      for(const {id,owner} of rooms){
        for(let who=0;who<4;who++)if(who!==owner)await post(id,who,0,{type:"join_match"},"join");
        for(let who=0;who<4;who++){
          const s=await snapshot(id,who);await post(id,who,s.stateVersion,{type:"select_seat",seat:who});
          const t=await snapshot(id,who);await post(id,who,t.stateVersion,{type:"set_ready",ready:true});
        }
        if(cycle===1){
          const s=await snapshot(id,owner);await post(id,owner,s.stateVersion,{type:"start_match",target:3});
          const before=await snapshot(id,owner),receipt=await post(id,owner,0,{type:"join_match"},"join"),after=await snapshot(id,owner);
          assert.equal(receipt.stateVersion,before.stateVersion);assert.equal(after.stateVersion,before.stateVersion);assert.deepEqual(after.payload,before.payload);
        }
        let previous:any;
        for(let attempt=0;attempt<4;attempt++){
          // Respect the unchanged eight-frames/second user budget across sessions.
          if(attempt)await new Promise(r=>setTimeout(r,1100));
          const t=await request(`/matches/${id}/ticket`,owner,{});assert.equal(t.status,200);const ticket=(await t.json() as any).ticket;
          const upgrade=await request(`/matches/${id}/ws`,owner,undefined,{Upgrade:"websocket","X-WebSocket-Ticket":ticket});assert.equal(upgrade.status,101);
          const ws=upgrade.webSocket!,frames:any[]=[];sockets.push(ws);let closed=false;
          ws.addEventListener("message",e=>{try{frames.push(JSON.parse(String(e.data)));}catch{}});ws.addEventListener("close",()=>closed=true);ws.accept();
          await wait(()=>frames.some(x=>x.type==="snapshot"));const first=frames.find(x=>x.type==="snapshot");
          assert.equal(first.payload.seat,owner);assert(!JSON.stringify(first).includes("userId"));
          if(previous)assert.deepEqual(first.payload,previous);
          previous=first.payload;
          ws.send("{");await wait(()=>frames.some(x=>x.type==="error"));
          const count=frames.length;ws.send(JSON.stringify({v:1,type:"get_snapshot"}));await wait(()=>frames.length>count);
          assert.deepEqual(frames.at(-1).payload,first.payload);
          if(attempt===3){ws.send("x".repeat(4097));await wait(()=>closed);}else{ws.close(1000,"local reconnect");await wait(()=>closed);reconnects++;}
        }
        if(cycle===0){
          for(const who of [0,1,2,3].filter(x=>x!==owner).concat(owner)){
            const s=await snapshot(id,who);await post(id,who,s.stateVersion,{type:"leave_match"});
          }
          const forbidden=await request(`/matches/${id}/snapshot`,owner);assert.equal(forbidden.status,403);
        }else{
          const rows=await Promise.all(users.map((_,who)=>snapshot(id,who)));
          const hands=rows.flatMap(x=>x.payload.hand);assert.equal(hands.length,28);assert.equal(new Set(hands).size,28);
          assert(rows.every(x=>x.payload.public.status==="playing"));
        }
      }
    }
    assert.equal(reconnects,12);
    lifecycle("master8_bounded_soak_complete",{rooms:4,concurrentRooms:2,upgrades:16,reconnects,malformedFrames:16,oversizedCloses:4,lobbyCleanup:2});
  }finally{
    for(const ws of sockets)try{ws.close();}catch{}
    lifecycle("master8_soak_dispose_begin");await mf.dispose();lifecycle("master8_soak_dispose_end");
  }
});
