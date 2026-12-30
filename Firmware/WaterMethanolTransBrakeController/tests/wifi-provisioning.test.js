const fs = require('node:fs');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const source = fs.readFileSync('Prefs.ino', 'utf8');
const start = source.indexOf('  if(!prefs.getBool("wifi413", false))');
const end = source.indexOf('  }  // End the one-time owner-requested Wi-Fi update.', start);
assert(start >= 0 && end > start);
const block = source.slice(start, end + 3)
  .replace(/const bool /g, 'const ')
  .replace(/1U/g, '1')
  .replace(/\.length\(\)/g, '.length')
  .replace(/sizeof\(wifi_mode\)/g, '1');
function run(saved, failKey) {
  const writes = [];
  const write = (key, value, length) => {
    writes.push(key);
    if (key === failKey) return 0;
    saved[key] = value;
    return length;
  };
  const context = {
    FW_STA_SSID: 'test-network', FW_STA_PASS: 'test-password',
    sta_ssid: saved.sta_ssid, sta_pass: saved.sta_pass, wifi_mode: saved.wifi_mode,
    prefs: {
      getBool: (key, fallback) => saved[key] ?? fallback,
      putString: (key, value) => write(key, value, value.length),
      putUChar: (key, value) => write(key, value, 1),
      putBool: (key, value) => write(key, value, 1),
    },
  };
  vm.runInNewContext(block, context);
  return { context, writes };
}
const saved = {sta_ssid: 'old-network', sta_pass: 'old-password', wifi_mode: 0, calibration: 123, t_tbarm: 0};
const first = run(saved);
assert.equal(saved.sta_ssid, 'test-network');
assert.equal(saved.sta_pass, 'test-password');
assert.equal(saved.wifi_mode, 1);
assert.equal(saved.wifi413, true);
assert.equal(saved.calibration, 123);
assert.equal(saved.t_tbarm, 0);
assert.deepEqual(first.writes, ['sta_ssid', 'sta_pass', 'wifi_mode', 'wifi413']);
saved.sta_ssid = 'later-user-network';
saved.sta_pass = 'later-user-password';
assert.deepEqual(run(saved).writes, []);
assert.equal(saved.sta_ssid, 'later-user-network');
for (const failed of ['sta_ssid', 'sta_pass', 'wifi_mode']) {
  const data = {sta_ssid: 'old', sta_pass: 'old', wifi_mode: 0};
  run(data, failed);
  assert.equal(data.wifi413, undefined);
  run(data);
  assert.equal(data.wifi413, true);
}
console.log('PASS source-derived Wi-Fi provisioning: one-time update, unrelated settings retained, later edits retained, failed saves retried. Not hardware proof.');
