import test from "node:test";
import assert from "node:assert/strict";
import {createServer} from "node:http";
import {once} from "node:events";
import {Agent,fetch} from "undici";
import {lifecycle} from "./lifecycle-trace";

test("MASTER8 delayed body, caller cancellation and partial-response peer reset remain distinct and recover on a healthy connection",async()=>{
  const server=createServer((req,res)=>{
    req.socket.on("error",()=>{});
    if(req.url==="/healthy"){res.end("healthy");return;}
    res.writeHead(200,{"content-type":"text/plain","content-length":"12"});res.write("first-");
    if(req.url==="/partial")setTimeout(()=>{lifecycle("master8_partial_peer_reset");req.socket.resetAndDestroy();},25);
    else if(req.url==="/slow")setTimeout(()=>res.end("second"),40);
    // /cancel deliberately withholds the remaining bytes until the caller aborts.
  });
  server.listen(0,"127.0.0.1");await once(server,"listening");
  const address=server.address();assert(address&&typeof address!=="string");
  const base=`http://127.0.0.1:${address.port}`,dispatcher=new Agent({connections:1});
  try{
    const slow=await fetch(base+"/slow",{dispatcher});assert.equal(await slow.text(),"first-second");
    lifecycle("master8_delayed_body_complete",{peer:base});
    const controller=new AbortController();
    const cancel=await fetch(base+"/cancel",{dispatcher,signal:controller.signal});
    const body=cancel.text();lifecycle("master8_caller_abort",{peer:base});controller.abort();
    await assert.rejects(body,(e:any)=>e.name==="AbortError");
    const partial=await fetch(base+"/partial",{dispatcher});assert.equal(partial.status,200);
    await assert.rejects(partial.text(),(e:any)=>{
      lifecycle("master8_partial_body_error",{peer:base,code:e.cause?.code});
      return ["ECONNRESET","UND_ERR_SOCKET"].includes(e.cause?.code);
    });
    const healthy=await fetch(base+"/healthy",{dispatcher});assert.equal(await healthy.text(),"healthy");
    lifecycle("master8_http_recovery_complete",{peer:base});
  }finally{
    await dispatcher.close();server.closeAllConnections();await new Promise<void>(r=>server.close(()=>r()));
    lifecycle("master8_http_dispose_complete",{peer:base});
  }
});
