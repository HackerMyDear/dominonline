// Real authenticated HTTPS contract check using the four existing test users.
// Account password is read from DOMINONLINE_FRIEND_ACCOUNT_PASSWORD and never
// written to evidence; room secrets and session tokens remain in memory.
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');

async function main() {
  const accountPassword = process.env.DOMINONLINE_FRIEND_ACCOUNT_PASSWORD;
  if (!accountPassword) throw new Error('Missing account password environment variable.');
  const settings = fs.readFileSync(path.join(process.cwd(), 'Config/DefaultAccount.ini'), 'utf8');
  const baseUrl = settings.match(/^SupabaseUrl\s*=\s*"?([^"\r\n]+)"?/m)?.[1];
  const apiKey = settings.match(/^PublishableKey\s*=\s*"?([^"\r\n]+)"?/m)?.[1];
  if (baseUrl !== 'https://cgrwidizrbruqaturueb.supabase.co' || !apiKey) throw new Error('Unexpected backend configuration.');
  const evidencePath = path.join(process.cwd(), 'Saved/FriendRoomsValidation/live-rest-result.json');
  fs.mkdirSync(path.dirname(evidencePath), { recursive: true });
  const evidence = { project_ref: 'cgrwidizrbruqaturueb', started_at: new Date().toISOString(), checks: [], cleanup_verified: false };
  const users = [];
  let roomId;
  let roomCode;
  const uniqueName = 'HTTPS room probe ' + crypto.randomBytes(4).toString('hex');
  const encryptionReference = crypto.randomBytes(16).toString('hex');
  const encryptionKey = crypto.randomBytes(32).toString('hex');
  const roomPassword = '1234';

  function pass(name) {
    evidence.checks.push({ check: name, passed: true });
    console.log('PASS: ' + name);
  }
  async function request(endpoint, token, body) {
    const response = await fetch(baseUrl + endpoint, {
      method: 'POST', headers: { apikey: apiKey, ...(token ? { Authorization: 'Bearer ' + token } : {}), 'Content-Type': 'application/json' },
      body: JSON.stringify(body), signal: AbortSignal.timeout(15000),
    });
    let json;
    try { json = await response.json(); } catch { throw new Error('Expected JSON HTTP response.'); }
    return { status: response.status, json };
  }
  async function rpc(index, name, body) {
    const { status, json } = await request('/rest/v1/rpc/' + name, users[index].access_token, body);
    if (status !== 200) throw new Error(name + ' returned HTTP ' + status);
    return json;
  }
  async function errorIs(index, name, body, expected) {
    const response = await rpc(index, name, body);
    assert.equal(response.error, expected);
    for (const secret of ['encryption_key', 'encryption_reference', 'host', 'password_hash']) assert.equal(response[secret], undefined);
  }

  try {
    for (let i = 1; i <= 4; i++) {
      const { status, json } = await request('/auth/v1/token?grant_type=password', null, {
        email: `dominonline.dost${i}@example.com`, password: accountPassword,
      });
      if (status !== 200 || !json.access_token || !json.user?.id) throw new Error('Test account ' + i + ' sign-in failed with HTTP ' + status);
      users.push(json);
    }
    pass('four existing test accounts sign in through hosted Auth');
    const anonymous = await request('/rest/v1/rpc/list_friend_rooms', null, { p_search: '' });
    assert.ok([401, 403].includes(anonymous.status));
    pass('anonymous room RPC execution is denied over HTTPS');

    const created = await rpc(0, 'create_friend_room', {
      p_name: uniqueName, p_password: roomPassword, p_host: '192.168.1.5', p_port: 7777,
      p_encryption_reference: encryptionReference, p_encryption_key: encryptionKey,
    });
    if (created.error) throw new Error('Create failed with ' + created.error);
    // Capture cleanup identity immediately after success before other checks.
    roomId = created.id;
    roomCode = created.code;
    assert.deepEqual(Object.keys(created).sort(), ['code', 'expires_at', 'id', 'name']);
    assert.match(roomCode, /^[ABCDEFGHJKLMNPQRSTUVWXYZ23456789]{6}$/);
    assert.equal((await rpc(1, 'list_friend_rooms', { p_search: roomCode })).rooms.length, 0);
    await errorIs(1, 'join_friend_room', { p_code: roomCode, p_password: roomPassword }, 'friend_room_unavailable');
    pass('secret-free creation stays hidden and unjoinable during startup');

    await errorIs(1, 'update_friend_room', { p_room_id: roomId, p_player_count: 1, p_status: 'open' }, 'friend_room_owner_required');
    await errorIs(1, 'close_friend_room', { p_room_id: roomId }, 'friend_room_owner_required');
    const heartbeat = await rpc(0, 'update_friend_room', { p_room_id: roomId, p_player_count: 1, p_status: 'open' });
    assert.equal(heartbeat.status, 'open');
    pass('guest lifecycle updates are denied and owner heartbeat publishes the room');

    const listing = await rpc(1, 'list_friend_rooms', { p_search: uniqueName.toLowerCase() });
    const summary = listing.rooms.find(room => room.id === roomId);
    assert.ok(summary);
    assert.equal(summary.player_count, 1);
    assert.ok(summary.host_display_name);
    assert.deepEqual(Object.keys(summary).sort(), ['code', 'expires_at', 'host_display_name', 'id', 'name', 'player_count', 'status']);
    assert.equal((await rpc(2, 'list_friend_rooms', { p_search: roomCode.toLowerCase() })).rooms.length, 1);
    pass('real PostgREST list/search shows the named room without endpoint or transport secrets');

    await errorIs(1, 'join_friend_room', { p_code: roomCode, p_password: 'wrong' }, 'friend_room_wrong_password');
    for (const guestIndex of [1, 2, 3]) {
      const joined = await rpc(guestIndex, 'join_friend_room', { p_code: roomCode.toLowerCase(), p_password: roomPassword });
      assert.equal(joined.id, roomId);
      assert.equal(joined.host, '192.168.1.5');
      assert.equal(joined.port, 7777);
      assert.equal(joined.encryption_reference, encryptionReference);
      assert.equal(joined.encryption_key, encryptionKey);
      assert.equal(joined.password_hash, undefined);
    }
    pass('wrong passwords expose no secrets and all three authenticated friends receive matching AES material after correct passwords');

    for (let i = 0; i < 5; i++) await errorIs(3, 'join_friend_room', { p_code: roomCode, p_password: 'wrong' }, 'friend_room_wrong_password');
    await errorIs(3, 'join_friend_room', { p_code: roomCode, p_password: roomPassword }, 'friend_room_rate_limited');
    pass('separate HTTPS wrong-password requests persist a per-account room throttle');

    await rpc(0, 'update_friend_room', { p_room_id: roomId, p_player_count: 4, p_status: 'open' });
    await errorIs(2, 'join_friend_room', { p_code: roomCode, p_password: roomPassword }, 'friend_room_full');
    await rpc(0, 'update_friend_room', { p_room_id: roomId, p_player_count: 4, p_status: 'playing' });
    await errorIs(2, 'join_friend_room', { p_code: roomCode, p_password: roomPassword }, 'friend_room_playing');
    pass('host updates block full and playing rooms over the real API');
    evidence.passed = true;
  } catch (error) {
    evidence.passed = false;
    // All assertions operate only on expected field values; keep error details
    // out of logs to avoid including a failed response's sensitive content.
    evidence.failure = error.code ? String(error.code) : 'contract_check_failed';
    throw new Error('Live friend-room contract failed; inspect safe evidence.');
  } finally {
    if (roomId && users[0]?.access_token) {
      try {
        const closed = await rpc(0, 'close_friend_room', { p_room_id: roomId });
        assert.equal(closed.closed, true);
        await errorIs(1, 'join_friend_room', { p_code: roomCode, p_password: roomPassword }, 'friend_room_unavailable');
        const remaining = await rpc(1, 'list_friend_rooms', { p_search: uniqueName });
        assert.equal(remaining.rooms.some(room => room.id === roomId), false);
        evidence.cleanup_verified = true;
        pass('finally cleanup closes the temporary room and removes listing and join access');
      } catch {
        evidence.cleanup_verified = false;
        evidence.passed = false;
        console.log('FAIL: transient room cleanup needs administrative verification');
      }
    }
    evidence.finished_at = new Date().toISOString();
    fs.writeFileSync(evidencePath, JSON.stringify(evidence, null, 2), 'utf8');
    for (const user of users) { user.access_token = ''; user.refresh_token = ''; }
  }
  if (!evidence.passed || !evidence.cleanup_verified) throw new Error('Live contract or cleanup incomplete.');
  console.log('PASS: hosted authenticated REST contract and transient-room cleanup');
}
main().catch(() => { console.error('Live friend-room check failed; evidence contains safe status only.'); process.exitCode = 1; });
