'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');

const base = process.env.LED_PREVIEW_URL || 'http://127.0.0.1:4173';
async function get(path) {
  const response = await fetch(base + path);
  assert.equal(response.status, 200);
  return response.json();
}
async function post(path, body) {
  const response = await fetch(base + path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json', Origin: base },
    body: JSON.stringify(body)
  });
  const result = await response.json();
  assert.equal(response.status, 200, result.error);
  return result;
}

test('real Fusion geometry and firmware effects respond to orientation and rebuild', async () => {
  const { info } = await get('/api/info');
  assert.equal(info.positions.length, 72);
  assert.equal(info.startupBatteryDurationMs, 5000);
  assert.ok(Math.abs(info.positions[0][0] - -0.30906744) < 0.000001);
  assert.ok(Math.abs(info.positions[71][2] - 0.92466902) < 0.000001);
  const split = info.effects.indexOf('HorizontalSplit');
  const solid = info.effects.indexOf('Solid');
  assert.notEqual(split, -1);
  assert.notEqual(solid, -1);
  const input = {
    effect: split, color: [200, 100, 50], intensity: 255, charging: 0,
    time: 0, rotation: [1, 0, 0, 0]
  };
  const upright = await post('/api/frame', input);
  assert.equal(upright.brightness, 100);
  assert.equal(upright.pixels.length, 72);
  assert.deepEqual(upright.pixels[0], [0, 0, 0, 0]);
  assert.deepEqual(upright.pixels[63], [200, 100, 50, 0]);
  const inverted = await post('/api/frame', { ...input, rotation: [0, 1, 0, 0] });
  assert.deepEqual(inverted.pixels[0], [200, 100, 50, 0]);
  assert.deepEqual(inverted.pixels[63], [0, 0, 0, 0]);
  const half = Math.SQRT1_2;
  const sideways = await post('/api/frame', { ...input, rotation: [half, 0, half, 0] });
  assert.deepEqual(sideways.pixels[0], [200, 100, 50, 0]);
  assert.deepEqual(sideways.pixels[3], [0, 0, 0, 0]);
  const uniform = await post('/api/frame', { ...input, effect: solid, intensity: 0 });
  assert.equal(uniform.brightness, 0);
  assert.ok(uniform.pixels.every(pixel => pixel.join(',') === '200,100,50,0'));
  const charging = await post('/api/frame', { ...input, effect: solid, charging: 1 });
  assert.notDeepEqual(charging.pixels, uniform.pixels);
  const startup = { ...input, effect: solid, charging: 1, intensity: 40 };
  const firstBatteryFrame = await post('/api/frame', { ...startup, startup: { percent: 0, elapsed: 0 } });
  assert.ok(firstBatteryFrame.pixels.every(pixel => pixel.join(',') === '255,0,0,0'));
  const emptyBattery = await post('/api/frame', { ...startup, startup: { percent: 0, elapsed: 500 } });
  assert.equal(emptyBattery.brightness, 100);
  assert.deepEqual(emptyBattery.pixels[0], [255, 0, 0, 0]);
  assert.deepEqual(emptyBattery.pixels[71], [255, 0, 0, 0]);
  const criticalOff = await post('/api/frame', { ...startup, startup: { percent: 10, elapsed: 250 } });
  assert.ok(criticalOff.pixels.every(pixel => pixel.every(channel => channel === 0)));
  const normalMid = await post('/api/frame', { ...startup, startup: { percent: 50, elapsed: 250 } });
  assert.ok(normalMid.pixels.every(pixel => pixel.join(',') === '128,128,0,0'));
  const normalOn = await post('/api/frame', { ...startup, startup: { percent: 50, elapsed: 500 } });
  assert.ok(normalOn.pixels.every(pixel => pixel.join(',') === '255,255,0,0'));
  const normalOff = await post('/api/frame', { ...startup, startup: { percent: 50, elapsed: 1000 } });
  assert.ok(normalOff.pixels.every(pixel => pixel.every(channel => channel === 0)));
  const fullBattery = await post('/api/frame', { ...startup, startup: { percent: 100, elapsed: 500 } });
  assert.deepEqual(fullBattery.pixels[0], [0, 255, 0, 0]);
  const batteryEnd = await post('/api/frame', { ...startup, startup: { percent: 50, elapsed: 5000 } });
  assert.ok(batteryEnd.pixels.every(pixel => pixel.every(channel => channel === 0)));
  const resumed = await post('/api/frame', { ...startup, charging: 0 });
  assert.deepEqual(resumed.pixels[0], [200, 100, 50, 0]);
  const rebuilt = await post('/api/rebuild', {});
  assert.deepEqual(rebuilt.info.positions, info.positions);
  const after = await post('/api/frame', input);
  assert.deepEqual(after, upright);
});

test('rejects invalid orientation and cross-origin control', async () => {
  const body = {
    effect: 0, color: [0, 255, 0], intensity: 40, charging: 0,
    time: 0, rotation: [0, 0, 0, 0]
  };
  const invalid = await fetch(base + '/api/frame', {
    method: 'POST', headers: { 'Content-Type': 'application/json', Origin: base },
    body: JSON.stringify(body)
  });
  assert.equal(invalid.status, 500);
  assert.match((await invalid.json()).error, /Invalid frame/);
  const invalidBattery = await fetch(base + '/api/frame', {
    method: 'POST', headers: { 'Content-Type': 'application/json', Origin: base },
    body: JSON.stringify({ ...body, rotation: [1, 0, 0, 0], startup: { percent: 101, elapsed: 0 } })
  });
  assert.equal(invalidBattery.status, 500);
  const foreign = await fetch(base + '/api/rebuild', {
    method: 'POST', headers: { 'Content-Type': 'application/json', Origin: 'http://example.invalid' },
    body: '{}'
  });
  assert.equal(foreign.status, 403);
});
