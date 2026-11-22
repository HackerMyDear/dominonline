// Checks Web/admin/admin.js parseBanDays: a non-numeric ban length must be refused, never sent
// as NaN (JSON null), which admin_set_player_ban treats as a permanent ban.
// Usage: node supabase/tests/admin_ban_days.test.cjs
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const source = fs.readFileSync(path.join(__dirname, '..', '..', 'Web', 'admin', 'admin.js'), 'utf8');
const match = source.match(/function parseBanDays\(text\) \{[\s\S]*?\n  \}/);
assert.ok(match, 'parseBanDays not found in admin.js');
const parseBanDays = new Function(`${match[0]}; return parseBanDays;`)();

const cases = [
  ['', null], ['   ', null], [null, null],
  ['7', 7], [' 30 ', 30], ['1', 1], ['3650', 3650],
  ['abc', undefined], ['7.5', undefined], ['7 days', undefined], ['-3', undefined],
  ['0', undefined], ['3651', undefined], ['1e3', undefined], ['NaN', undefined], ['Infinity', undefined],
];
for (const [input, want] of cases) {
  assert.equal(parseBanDays(input), want, `parseBanDays(${JSON.stringify(input)})`);
}
// The call site must refuse undefined before calling the RPC.
assert.match(source, /if \(dayCount === undefined\)\s*\n\s*return say/, 'refusal before the RPC call');
assert.doesNotMatch(source, /parseInt\(days/, 'no parseInt on the raw prompt answer');
console.log(`admin ban days: ${cases.length + 2} checks passed`);
