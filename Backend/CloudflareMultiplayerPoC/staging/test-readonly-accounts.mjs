import assert from 'node:assert/strict';
import {createRequire} from 'node:module';
import {readFileSync} from 'node:fs';
import {dirname,resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
const here=dirname(fileURLToPath(import.meta.url));
if(!process.argv[2])throw Error('Pass an installed PGlite package root');
const req=createRequire(resolve(process.argv[2],'package.json'));
const {PGlite}=req('@electric-sql/pglite');
const target=JSON.parse(readFileSync(resolve(here,'targets.json'),'utf8'));
const migration=readFileSync(resolve(here,'supabase/migrations/20261019074000_master92_readonly_accounts.sql'),'utf8');
const db=new PGlite();let checks=0;
try{
 await db.exec(`create role anon; create role authenticated; create role service_role bypassrls;
 create schema auth; grant usage on schema auth, public to anon, authenticated, service_role;
 create table auth.users(id uuid primary key,role text,aud text,is_anonymous boolean);
 create function auth.uid() returns uuid language sql stable as $$select nullif(current_setting('request.jwt.claim.sub',true),'')::uuid$$;
 alter default privileges in schema public grant all on tables to anon,authenticated,service_role;
 alter default privileges grant execute on functions to anon,authenticated,service_role;`);
 for(const id of target.intendedUsers)await db.query('insert into auth.users values($1,\'authenticated\',\'authenticated\',false)',[id]);
 await db.exec(migration);checks++;
 async function asUser(role,id,sql,args=[]){
  await db.exec(`begin; set local role ${role};`);
  try{await db.query("select set_config('request.jwt.claim.sub',$1,true)",[id]);return await db.query(sql,args);}
  finally{await db.exec('rollback');}
 }
 for(const id of target.intendedUsers){
  const own=await asUser('authenticated',id,'select id,xp,coins from public.profiles');
  assert.equal(own.rows.length,1);assert.equal(own.rows[0].id,id);assert.equal(Number(own.rows[0].xp),0);checks++;
  const role=await asUser('authenticated',id,'select public.get_my_role() as role');
  assert.equal(role.rows[0].role,'player');checks++;
  const progression=await asUser('authenticated',id,'select * from public.get_my_progression()');
  assert.equal(progression.rows.length,1);assert.equal(Number(progression.rows[0].total_xp),0);assert.equal(progression.rows[0].next_level,2);checks++;
 }
 const owner=target.intendedUsers[0];
 for(const sql of ["update public.profiles set xp=99 where id=auth.uid()","update public.profiles set display_name='forged' where id=auth.uid()",
   'delete from public.profiles where id=auth.uid()',"insert into public.profiles(id,username,display_name) values(auth.uid(),'forged','forged')"]){
  await assert.rejects(asUser('authenticated',owner,sql),e=>e.code==='42501');checks++;
 }
 for(const sql of ['select * from public.profiles','select public.get_my_role()','select * from public.get_my_progression()']){
  await assert.rejects(asUser('anon','',sql),e=>e.code==='42501');checks++;
 }
 const foreign='00000000-0000-4000-8000-000000000099';
 assert.equal((await asUser('authenticated',foreign,'select * from public.profiles')).rows.length,0);checks++;
 await assert.rejects(asUser('authenticated',foreign,'select public.get_my_role()'),e=>e.code==='42501');checks++;
 assert.equal((await asUser('authenticated',foreign,'select * from public.get_my_progression()')).rows.length,0);checks++;
 await assert.rejects(asUser('authenticated','','select public.get_my_role()'),e=>e.code==='42501');checks++;
 await assert.rejects(db.exec(migration),/Existing account contracts require review/);await db.exec('rollback');checks++;
 const rows=await db.query('select count(*)::int as n,sum(xp)::int as xp,sum(coins)::int as coins from public.profiles');
 assert.deepEqual(rows.rows[0],{n:4,xp:0,coins:0});checks++;
 console.log(JSON.stringify({status:'PASS',scope:'Local PGlite/PostgreSQL staging migration and RLS checks; not live login',checks},null,2));
}finally{await db.close();}
