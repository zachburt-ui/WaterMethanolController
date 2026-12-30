'use strict';
// Exercise the firmware relay decision with mocked GPIO; this is not a hardware test.
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const root = path.resolve(__dirname, '..');
const read = f => fs.readFileSync(path.join(root, f), 'utf8');
const source = read('PumpRelay.ino');
const main = read('WaterMethanolTransBrakeController.ino');
assert.match(main, /FIRMWARE_REVISION "v4\.1\.3"/);
assert.match(main, /PIN_PUMP_DRIVER\s*=\s*26/);
assert.match(main, /PIN_YELLOW_LED\s*=\s*17/);
assert.match(main, /pump_relay_active_high\s*=\s*true/);
assert.doesNotMatch(source, /esp_timer_|ledc|delayMicroseconds/);
for (const file of ['Api.ino', 'Prefs.ino', 'Helpers.ino', 'WebUI.ino']) {
  assert.doesNotMatch(read(file), /forcePumpDutyPct|pumpPwmHz|force_pump_duty_pct|pump_pwm_hz/, file);
}
const clean = source.replace(/\/\/[^\n]*/g, '');
const start = clean.indexOf('static void pumpRelayWrite(');
const open = clean.indexOf('{', start);
let level = 1, end = open + 1;
for (; level; end++) {
  if (clean[end] === '{') level++;
  if (clean[end] === '}') level--;
  assert(end < clean.length);
}
const body = clean.slice(open + 1, end - 1)
  .replace(/\bconst bool\b/g, 'const')
  .replace(/\(int32_t\)/g, '')
  .replace(/\b(\d+)\.0f\b/g, '$1')
  .replace(/\b(\d+)(?:U|UL)\b/g, '$1')
  .replace(/&g_pumpRelayMux/g, 'g_pumpRelayMux');
function rig() {
  const c = {
    isfinite: Number.isFinite, g_pumpRelayMux: {},
    pumpPwmBootPinFaultLatched: false, pumpPwmApplicationFaultLatched: false,
    g_pumpRelayLevelHigh: false, pumpPwmEdgeCount: 0,
    pumpPwmLastGpioApplyMask: 8, pumpPwmFailureCount: 0,
    pumpPwmAppliedDutyPct: 0, pumpPwmLastGpioRequestedHigh: false,
    pumpPwmLastRequestedDutyPct: 0, pumpPwmLastRequestedAuthorized: false,
    pumpPwmLastGpioReadbackLevel: 0, pumpPwmLastGpioPreloadResult: 0,
    pumpPwmLastGpioDirectionResult: 0, pumpPwmLastGpioFinalLevelResult: 0,
    pumpPwmLastGpioReadbackResult: 0,
    PUMP_PWM_FAILURE_GPIO_HIGH_APPLY: 6, PUMP_PWM_FAILURE_GPIO_LOW_APPLY: 4,
    PUMP_PWM_FAILURE_BOOT_GPIO: 1, PUMP_PWM_FAILURE_NONE: 0, ESP_OK: 0,
    PUMP_PWM_FAILURE_NONFINITE_COMMAND: 2,
    failHigh: false, failLow: false, calls: [],
    portENTER_CRITICAL() {}, portEXIT_CRITICAL() {}, millis() { return 123; },
    pumpRelaySetLevelLocked(on) {
      c.calls.push(on); c.g_pumpRelayLevelHigh = on;
      return !((c.failHigh && on) || (c.failLow && !on));
    }
  };
  vm.createContext(c);
  c.pumpRelayLatchFailureLocked = (reason, detail) => {
    Object.assign(c, {reason, detail});
    vm.runInContext('(function(){' + cppJs(cppBody('PumpRelay.ino', 'pumpRelayLatchFailureLocked')) + '})()', c);
  };
  c.write = (demand, authorized) => {
    Object.assign(c, {demandPct: demand, ignoredHz: 0, energizeAuthorized: authorized});
    vm.runInContext('{\n' + body + '\n}', c);
    return c.g_pumpRelayLevelHigh;
  };
  return c;
}
let cases = 0;
for (const demand of [-1, 0, 0.001, 20, 50, 100, NaN, Infinity]) {
  for (const authorized of [false, true]) {
    for (const fault of ['none', 'boot', 'application']) {
      const c = rig();
      c.pumpPwmBootPinFaultLatched = fault === 'boot';
      c.pumpPwmApplicationFaultLatched = fault === 'application';
      const expected = Number.isFinite(demand) && demand > 0 && authorized && fault === 'none';
      assert.equal(c.write(demand, authorized), expected);
      assert.equal(c.pumpPwmAppliedDutyPct, expected ? 100 : 0);
      assert.equal(c.pumpPwmScheduledHz, 0);
      assert.equal(c.pumpPwmAppliedOnUs, 0);
      assert.equal(c.pumpPwmAppliedOffUs, 0);
      cases++;
    }
  }
}
const c = rig();
assert.equal(c.write(50, true), true);
assert.equal(c.write(50, true), true);
assert.equal(c.pumpPwmEdgeCount, 1);
assert.equal(c.write(0, false), false);
assert.equal(c.pumpPwmEdgeCount, 2);
c.failHigh = true;
assert.equal(c.write(100, true), false);
assert.equal(c.pumpPwmApplicationFaultLatched, true);
assert.equal(c.pumpPwmWriteOk, false);
assert.equal(c.pumpPwmFailureReasonCode, 6);
assert.equal(c.pumpPwmFailureDetail, 8);
assert.equal(c.pumpPwmFailureCount, 1);
assert.equal(c.pumpPwmFailureRequestedDutyPct, 100);
c.failHigh = false;
assert.equal(c.write(100, true), false);
assert.equal(c.write(NaN, true), false);
assert.equal(c.pumpPwmFailureReasonCode, 6);
assert.equal(c.pumpPwmFailureCount, 1);
function cppBody(file, name) {
  const text = read(file).replace(/\/\/[^\n]*/g, '');
  const match = new RegExp('\\b' + name + '\\([^;]*?\\)\\s*\\{').exec(text);
  assert(match, name);
  const start = text.indexOf('{', match.index);
  let depth = 1, pos = start + 1;
  for (; depth; pos++) {
    if (text[pos] === '{') depth++;
    if (text[pos] === '}') depth--;
    assert(pos < text.length);
  }
  return text.slice(start + 1, pos - 1);
}
function cppJs(text) { return text
  .replace(/\bconst (?:bool|float)\b/g, 'const')
  .replace(/\b(\d+)\.0f\b/g, '$1')
  .replace(/&sprayCurveMux/g, 'sprayCurveMux')
  .replace(/\(int32_t\)/g, '')
  .replace(/\b(\d+)(?:U|UL)\b/g, '$1'); }
for (const earlyFault of [false, true]) {
  for (const bootSafe of [false, true]) {
    const boot = rig();
    Object.assign(boot, {
      pumpPwmBootPinFaultLatched: earlyFault,
      claimPumpDriverPinSafeLow() { return bootSafe; },
      pumpRelayWrite(demand, hz, permit) { boot.write(demand, permit); }
    });
    vm.runInContext('(function(){' + cppJs(cppBody('PumpRelay.ino', 'pumpRelayInit')) + '})()', boot);
    assert.equal(boot.g_pumpRelayLevelHigh, false);
    assert.equal(boot.pumpPwmApplicationFaultLatched, earlyFault || !bootSafe);
    assert.equal(boot.write(100, true), !earlyFault && bootSafe);
  }
}
const lowFailure = rig();
lowFailure.failLow = true;
assert.equal(lowFailure.write(0, false), false);
assert.equal(lowFailure.pumpPwmFailureReasonCode, 4);
assert.equal(lowFailure.pumpPwmWriteOk, false);
const automaticBody = cppJs(cppBody('ControlLoop.ino', 'automaticPumpRelayDemand'));
const fluidBody = cppJs(cppBody('OutputsAndIndicators.ino', 'applyFinalFluidOutputs'));
for (const requested of [false, true]) {
  for (const stopped of [false, true]) {
    const actual = vm.runInNewContext('(function(){' + automaticBody + '})()', {
      sprayRequested: requested, automaticSafetyStop: stopped
    });
    assert.equal(actual, requested && !stopped ? 100 : 0);
  }
}
for (const authorized of [false, true]) {
  for (const failed of [false, true]) {
    const f = rig();
    Object.assign(f, {cfg: {}, finalSolenoidOpen: false, finalPumpDuty: 100,
      pumpOutputAuthorized: authorized, PIN_SOLENOID_DRIVER: 16, failHigh: failed,
      gpioFast() {}, writePumpDutyAnalog(value) { f.dacDemand = value; },
      pumpRelayWrite(demand, hz, permit) { f.write(demand, permit); }
    });
    vm.runInContext('(function(){' + fluidBody + '})()', f);
    const expectedOn = authorized && !failed;
    assert.equal(f.pumpOn, expectedOn);
    assert.equal(f.cmdDuty, expectedOn ? 100 : 0);
    assert.equal(f.dacDemand, expectedOn ? 100 : 0);
  }
}
const fallbackBody = cppJs(cppBody('SprayControl.ino', 'degradedPumpDutyForMapKpa'));
for (const [kpa, expected] of [[119, 0], [120, 100], [150, 100], [185, 100]]) {
  assert.equal(vm.runInNewContext('(function(){' + fallbackBody + '})()', {
    kpa, curve_kpa: [120, 185], sprayCurveMux: {},
    portENTER_CRITICAL() {}, portEXIT_CRITICAL() {}
  }), expected);
}
assert.match(main, /#define PUMP_VARIABLE_CONTROL_ENABLED 0/);
const control = read('ControlLoop.ino');
assert.match(control, /#if PUMP_VARIABLE_CONTROL_ENABLED[\s\S]*finishPumpTrimPass[\s\S]*#endif/);
const activeControl = cppBody('ControlLoop.ino', 'controlTask');
assert.doesNotMatch(activeControl, /beginPumpTrimPass|finishPumpTrimPass|updateFlowAutoTuneScale|learnedPumpDuty|attackRate|feedbackPumpDutyPct\s*[+-]=/);
assert.doesNotMatch(read('Prefs.ino'), /(?:getBytes|putBytes|getBytesLength)\("pump_trims"/);
assert.doesNotMatch(cppBody('Prefs.ino', 'persistPumpTrimsIfDirty'), /put|begin\(|getBytes/);
assert.match(read('NozzlePressureMonitor.ino'), /if\(!PUMP_VARIABLE_CONTROL_ENABLED\)[\s\S]*?resetNozzleRestrictionCandidate\(\);[\s\S]*?return;/);
assert.match(read('Api.ino'), /resetPumpTrims[\s\S]*?server\.send\(409/);
for (const file of ['WebUI.ino', '../../UI Preview/ui_preview.html']) {
  const text = read(file);
  const scripts = [...text.matchAll(/<script[^>]*>([\s\S]*?)<\/script>/g)];
  assert(scripts.length > 0);
  scripts.forEach(s => new vm.Script(s[1], {filename: file}));
  assert.doesNotMatch(text, /forcePumpDutyPct|pumpPwmHz|pumpPwmActive/);
  assert(text.includes('Pump Relay'));
  assert(text.includes('const FLOW_TEST_DUTIES = [100];'));
  assert.match(text, /id="btnResetPumpTrims"\s+disabled/);
  assert.match(text, /id="btnNozzleRestrictionMonitorBypass"\s+disabled/);
  assert.doesNotMatch(text, /20-100% pump-duty ramp|fixed PWM|10% ladder|start learning again/);
  assert(text.includes('STA network from your local profile')); // Match the public preview and the embedded page.
}
assert(main.includes('#include "StationCredentials.h"')); // Require the local Wi-Fi profile.
assert.doesNotMatch(main, /FW_STA_(?:SSID|PASS)\s*=\s*"/); // Never ship station credentials in the sketch.
const profile = read('StationCredentials.h.example'); // Check only the public template.
assert(profile.includes('FW_STA_SSID = "YOUR_WIFI_SSID"')); // The template uses a placeholder name.
assert(profile.includes('FW_STA_PASS = "YOUR_WIFI_PASSWORD"')); // The template uses a placeholder password.
console.log(`PASS relay release: ${cases} command/authorization/fault cases, binary transitions, failure latch, version/pins, and UI scripts. No hardware proof.`);
