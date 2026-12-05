// Sandbox compatibility only: Node's Windows account lookup can be unavailable.
const os = require('node:os');
const original = os.userInfo;
os.userInfo = function(...args) {
  try { return original.apply(this, args); }
  catch (error) {
    if (error?.code !== 'ERR_SYSTEM_ERROR' || error?.info?.syscall !== 'uv_os_get_passwd') throw error;
    return { username: process.env.USERNAME || 'codex-test', homedir: process.env.USERPROFILE || os.tmpdir(), uid: -1, gid: -1, shell: null };
  }
};
