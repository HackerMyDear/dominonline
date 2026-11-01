import test from "node:test";
import assert from "node:assert/strict";
import {spawnSync} from "node:child_process";
import {resolve} from "node:path";
import {fileURLToPath} from "node:url";
import {newInitial13,initial13Award} from "../src/match/Initial13";
import {createMatch,apply} from "../src/match/MatchEngine";
import {users} from "./pilot-fixtures";

test("MASTER8 GAME-003 matches the unchanged native Unreal rule across 300 match-lifetime sequences",()=>{
  const sequences:[number,number][][]=[[[0,12],[0,10],[0,13]],[[0,12],[0,10],[0,9]],[[0,12],[0,10],[1,8],[1,13]],[[0,8],[0,7],[0,6]],[[0,13]],[[0,12],[-1,0],[0,13]]];
  let seed=7919;
  for(let n=sequences.length;n<300;n++){
    const sequence:[number,number][]=[];
    for(let i=0;i<20;i++){seed=(Math.imul(seed,1664525)+1013904223)>>>0;const team=seed%3-1;seed=(Math.imul(seed,1664525)+1013904223)>>>0;sequence.push([team,team<0?0:1+seed%27]);}
    sequences.push(sequence);
  }
  const exe=resolve(process.env.DOMINONLINE_NATIVE_TEST_OUTPUT??fileURLToPath(new URL("../.verification/native",import.meta.url)),"rules-runner.exe");
  const r=spawnSync(exe,[],{input:sequences.map(s=>`INITIAL13 ${s.length} ${s.flat().join(" ")}`).join("\n")+"\n",encoding:"utf8",maxBuffer:8*1024*1024});
  assert.equal(r.status,0,r.stderr||r.error?.message);const native=r.stdout.trim().split("\n").map(l=>JSON.parse(l));assert.equal(native.length,sequences.length);
  sequences.forEach((sequence,index)=>{
    let state=newInitial13();const scores=[0,0];
    sequence.forEach(([winner,award],step)=>{
      if(scores.some(s=>s>=101)){scores[0]=0;scores[1]=0;}
      state=initial13Award(state,winner<0?null:winner,award,scores);if(winner>=0)scores[winner]+=state.officialAward;
      const expected={accepted:true,active:state.active,points:state.points,hands:state.hands,phantomTeam:state.phantomTeam??-1,officialAward:state.officialAward,scores:[...scores]};
      assert.deepEqual(native[index][step],expected,`sequence ${index}, hand ${step}`);
    });
  });
});

test("MASTER8 existing unanimous extension preserves intermediate targets 4 and 7; a no vote retains the current target",()=>{
  for(const target of [3,6])for(const vote of [true,false]){
    const now=Date.now(),m=createMatch(crypto.randomUUID().replaceAll("-",""),users[0],now);
    m.players=users.map((userId,seat)=>({userId,seat,ready:true}));
    m.status="extension_vote";m.target=target;m.matchWins=[target-1,target-1];m.vote=[true,true,true,null];m.voteDeadline=now+15000;
    const result=apply(m,users[3],{type:"vote_extension",vote},now);
    assert.equal(result.target,target+(vote?1:0));assert.equal(result.status,"playing");
    assert.deepEqual(result.hands.map(h=>h.length),[7,7,7,7]);assert.equal(result.board.length,0);
  }
});
