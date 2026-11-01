// Runs the exact migration against isolated WASM PostgreSQL with real pgcrypto.
// Pass an existing @electric-sql/pglite installation; no hosted DB is touched.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { createRequire } = require('node:module');

async function main() {
  if (!process.argv[2]) throw new Error('Pass the PGlite dependency directory.');
  const dependencyDir = path.resolve(process.argv[2]);
  const dependencyRequire = createRequire(path.join(dependencyDir, 'package.json'));
  const { PGlite } = dependencyRequire('@electric-sql/pglite');
  const { pgcrypto } = dependencyRequire('@electric-sql/pglite/contrib/pgcrypto');
  const db = new PGlite({ extensions: { pgcrypto } });
  const host = '11111111-2222-4333-8444-555555555555';
  const friend = 'aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee';
  const other = '12345678-1234-4234-9234-123456789abc';
  const encryptionReference = 'a'.repeat(32);
  const encryptionKey = 'b'.repeat(64);
  let checks = 0;

  async function identity(uid, role = 'authenticated') {
    await db.exec('reset role');
    await db.query(`select set_config('request.jwt.claim.sub', $1, false)`, [uid || '']);
    await db.exec(`set role ${role}`);
  }
  async function privileged(sql, args = []) {
    await db.exec('reset role');
    return db.query(sql, args);
  }
  async function rpc(name, args = []) {
    const placeholders = args.map((_, i) => '$' + (i + 1)).join(',');
    return (await db.query(`select public.${name}(${placeholders}) as result`, args)).rows[0].result;
  }
  async function denied(sql, args = []) {
    await assert.rejects(db.query(sql, args), error => error.code === '42501');
  }
  function pass(name) { checks += 1; console.log('PASS: ' + name); }
  const createArgs = ['Dostlar masası', '1234', '192.168.1.5', 7777, encryptionReference, encryptionKey];

  try {
    await db.exec(`
      create role anon;
      create role authenticated;
      create role service_role bypassrls;
      create schema auth;
      create schema dominonline_private;
      create schema extensions;
      create extension pgcrypto with schema extensions;
      create table auth.users(id uuid primary key, email text);
      create table public.profiles(id uuid primary key references auth.users(id), username text, display_name text);
      create function auth.uid() returns uuid language sql stable set search_path = '' as $$
        select nullif(current_setting('request.jwt.claim.sub', true), '')::uuid;
      $$;
      grant usage on schema auth, public, dominonline_private, extensions to anon, authenticated, service_role;
      alter default privileges grant all on tables to anon, authenticated, service_role;
      alter default privileges grant execute on functions to anon, authenticated, service_role;
    `);
    for (const [id, username, displayName, email] of [
      [host, 'host_user', 'Sənanın masası', 'dominonline.dost1@example.com'],
      [friend, 'friend_user', 'Dost', 'dominonline.dost2@example.com'],
      [other, 'other_user', 'Dost 2', 'dominonline.dost3@example.com'],
    ]) {
      await db.query('insert into auth.users(id,email) values($1,$2)', [id, email]);
      await db.query('insert into public.profiles values($1,$2,$3)', [id, username, displayName]);
    }
    const migration = path.join(__dirname, '..', 'migrations', '20261013140000_player_hosted_friend_rooms.sql');
    await db.exec(fs.readFileSync(migration, 'utf8'));

    await identity(null, 'anon');
    for (const [name, args] of [
      ['create_friend_room', createArgs], ['list_friend_rooms', ['']],
      ['join_friend_room', ['ABC234', '1234']], ['update_friend_room', [host, 1, 'open']], ['close_friend_room', [host]],
    ]) {
      const placeholders = args.map((_, i) => '$' + (i + 1)).join(',');
      await denied(`select public.${name}(${placeholders})`, args);
    }
    for (const role of ['anon', 'authenticated', 'service_role']) {
      await identity(host, role);
      await denied('select * from dominonline_private.friend_rooms');
      await denied('select * from dominonline_private.friend_room_join_attempts');
    }
    pass('anonymous RPCs and direct secret-table access are denied, including service_role');

    await identity(null);
    assert.equal((await rpc('list_friend_rooms', [''])).error, 'friend_room_auth_required');
    await identity('ffffffff-ffff-4fff-8fff-ffffffffffff');
    assert.equal((await rpc('create_friend_room', createArgs)).error, 'friend_room_auth_required');
    pass('all operations require a current Auth user identity');

    await identity(host);
    for (const [index, value, expected] of [
      [0, ' ', 'name'], [0, 'a'.repeat(41), 'name'], [0, 'a\nb', 'name'],
      [1, '', 'password'], [1, '123', 'password'], [1, 'a'.repeat(33), 'password'],
      [1, '😀'.repeat(19), 'password'], [1, 'a\nbc', 'password'],
      [2, 'host..example', 'address'], [2, '-host.example', 'address'], [2, 'a'.repeat(64) + '.example', 'address'],
      [2, 'host?EncryptionToken=x', 'address'], [3, 80, 'address'], [3, null, 'address'],
      [4, 'A'.repeat(32), 'transport'], [5, 'b'.repeat(63), 'transport'],
    ]) {
      const args = [...createArgs]; args[index] = value;
      assert.equal((await rpc('create_friend_room', args)).error, 'friend_room_' + expected + '_invalid');
    }
    assert.equal((await rpc('list_friend_rooms', ['a'.repeat(65)])).error, 'friend_room_search_invalid');
    pass('names, UTF-8 bcrypt byte limit, endpoints, ports and transport material are validated');

    const created = await rpc('create_friend_room', createArgs);
    assert.deepEqual(Object.keys(created).sort(), ['code', 'expires_at', 'id', 'name']);
    assert.match(created.code, /^[ABCDEFGHJKLMNPQRSTUVWXYZ23456789]{6}$/);
    const stored = (await privileged(`select password_hash, status, octet_length(encryption_key) as key_bytes,
      extensions.crypt('1234',password_hash)=password_hash as password_matches
      from dominonline_private.friend_rooms where id=$1`, [created.id])).rows[0];
    assert.match(stored.password_hash, /^\$2[aby]\$10\$/);
    assert.equal(stored.password_matches, true);
    assert.equal(stored.key_bytes, 32);
    assert.equal(stored.status, 'starting');
    await identity(host);
    assert.equal((await rpc('create_friend_room', createArgs)).error, 'friend_room_already_hosting');
    pass('one room per host, unpredictable short codes, bcrypt hashes and secret-free create response');

    await identity(friend);
    assert.deepEqual((await rpc('list_friend_rooms', [''])).rooms, []);
    assert.equal((await rpc('join_friend_room', [created.code, '1234'])).error, 'friend_room_unavailable');
    assert.equal((await rpc('update_friend_room', [created.id, 4, 'playing'])).error, 'friend_room_owner_required');
    assert.equal((await rpc('close_friend_room', [created.id])).error, 'friend_room_owner_required');
    await identity(host);
    assert.equal((await rpc('update_friend_room', [created.id, 1, 'open'])).status, 'open');
    pass('rooms remain hidden during listen-server startup and only the owning host can publish or close');

    await identity(friend);
    const listed = (await rpc('list_friend_rooms', ['DOSTLAR'])).rooms;
    assert.equal(listed.length, 1);
    assert.equal(listed[0].host_display_name, 'Sənanın masası');
    assert.deepEqual(Object.keys(listed[0]).sort(), ['code', 'expires_at', 'host_display_name', 'id', 'name', 'player_count', 'status']);
    assert.equal((await rpc('list_friend_rooms', [created.code.toLowerCase()])).rooms.length, 1);
    assert.equal((await rpc('list_friend_rooms', ['%'])).rooms.length, 0);
    pass('search summaries expose only room labels and occupancy, with literal case-insensitive search');

    for (let i = 0; i < 5; i++) {
      assert.equal((await rpc('join_friend_room', [created.code, 'wrong'])).error, 'friend_room_wrong_password');
    }
    const throttled = await rpc('join_friend_room', [created.code, '1234']);
    assert.equal(throttled.error, 'friend_room_rate_limited');
    assert.ok(throttled.retry_after_seconds >= 1 && throttled.retry_after_seconds <= 60);
    const failures = (await privileged('select failures from dominonline_private.friend_room_join_attempts where room_id=$1 and user_id=$2', [created.id, friend])).rows[0].failures;
    assert.equal(failures, 5);
    await identity(other);
    assert.equal((await rpc('join_friend_room', [created.code, '1234'])).id, created.id);
    await privileged(`update dominonline_private.friend_room_join_attempts
      set window_started_at=clock_timestamp()-interval '61 seconds',blocked_until=clock_timestamp()-interval '1 second'
      where room_id=$1 and user_id=$2`, [created.id, friend]);
    await identity(friend);
    const joined = await rpc('join_friend_room', [' ' + created.code.toLowerCase() + ' ', '1234']);
    assert.equal(joined.id, created.id);
    assert.equal(joined.host, createArgs[2]);
    assert.equal(joined.port, 7777);
    assert.equal(joined.encryption_reference, encryptionReference);
    assert.equal(joined.encryption_key, encryptionKey);
    assert.equal(joined.password_hash, undefined);
    assert.equal((await privileged('select count(*)::int as n from dominonline_private.friend_room_join_attempts where room_id=$1 and user_id=$2', [created.id, friend])).rows[0].n, 0);
    pass('wrong attempts persist across requests, throttle per account, and expire before password-gated key release');

    await identity(host);
    assert.equal((await rpc('update_friend_room', [created.id, 5, 'open'])).error, 'friend_room_update_invalid');
    assert.equal((await rpc('update_friend_room', [created.id, 1, 'starting'])).error, 'friend_room_update_invalid');
    await rpc('update_friend_room', [created.id, 4, 'open']);
    await identity(friend);
    assert.equal((await rpc('join_friend_room', [created.code, '1234'])).error, 'friend_room_full');
    await identity(host);
    await rpc('update_friend_room', [created.id, 4, 'playing']);
    await identity(friend);
    assert.equal((await rpc('join_friend_room', [created.code, '1234'])).error, 'friend_room_playing');
    assert.equal((await rpc('list_friend_rooms', [''])).rooms[0].status, 'playing');
    pass('host occupancy and match state block key release for full or playing rooms');

    await privileged(`update dominonline_private.friend_rooms set expires_at=clock_timestamp()-interval '1 second' where id=$1`, [created.id]);
    await identity(friend);
    assert.equal((await rpc('join_friend_room', [created.code, '1234'])).error, 'friend_room_unavailable');
    await identity(host);
    assert.equal((await rpc('update_friend_room', [created.id, 1, 'open'])).error, 'friend_room_unavailable');
    assert.equal((await rpc('close_friend_room', [created.id])).closed, true);
    assert.equal((await privileged('select count(*)::int as n from dominonline_private.friend_rooms')).rows[0].n, 0);
    pass('an expired heartbeat cannot revive its room and removes the encryption material');

    await identity(host);
    const reopened = await rpc('create_friend_room', createArgs);
    await rpc('update_friend_room', [reopened.id, 1, 'open']);
    await privileged(`update dominonline_private.friend_rooms set created_at=clock_timestamp()-interval '7 hours 59 minutes 55 seconds' where id=$1`, [reopened.id]);
    await identity(host);
    const capped = await rpc('update_friend_room', [reopened.id, 1, 'open']);
    assert.ok(Date.parse(capped.expires_at) - Date.now() < 6000);
    const closed = await rpc('close_friend_room', [reopened.id]);
    assert.equal(closed.closed, true);
    assert.equal((await rpc('close_friend_room', [reopened.id])).closed, true);
    await identity(friend);
    assert.deepEqual((await rpc('list_friend_rooms', [''])).rooms, []);
    assert.equal((await rpc('join_friend_room', [reopened.code, '1234'])).error, 'friend_room_unavailable');
    pass('host closure is idempotent, deletes secrets, and heartbeat lifetime is capped at eight hours');

    await db.exec('reset role');
    const rollbackResults = await db.exec(fs.readFileSync(path.join(__dirname, 'friend_rooms.sql'), 'utf8'));
    assert.ok(rollbackResults.some(result => result.rows?.some(row => row.result?.startsWith('PASS: hosted friend-room'))));
    assert.equal((await db.query('select count(*)::int as n from dominonline_private.friend_rooms')).rows[0].n, 0);
    console.log('PASS: hosted rollback-only SQL check executes locally and leaves no room residue');

    console.log(`PASS: ${checks} friend-room contract groups; isolated PostgreSQL database closed without remote writes`);
  } finally {
    await db.close();
  }
}

main().catch(error => {
  console.error('Friend-room contract validation failed' + (error.code ? ' [SQLSTATE ' + error.code + ']' : '') + ': ' + error.message);
  process.exitCode = 1;
});
