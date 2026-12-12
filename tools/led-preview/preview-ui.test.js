'use strict';

const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

function preview(fetchImpl = () => new Promise(() => {})) {
  let time = 0;
  let animation;
  const fills = [];
  const fillDetails = [];
  const context2d = {
    setTransform() {}, clearRect() {}, beginPath() {}, arc() {}, stroke() {},
    fillText() {}, createRadialGradient() { return { addColorStop() {} }; },
    fill() {
      fills.push(this.fillStyle);
      fillDetails.push({ style: this.fillStyle, alpha: this.globalAlpha });
    }
  };
  const elements = new Map();
  function element(selector) {
    if (!elements.has(selector)) {
      const handlers = {};
      elements.set(selector, {
        handlers, checked: false, value: '40', clientWidth: 400, clientHeight: 400,
        classList: { toggle() {} },
        getContext() { return context2d; },
        setPointerCapture() {},
        addEventListener(name, callback) { handlers[name] = callback; }
      });
    }
    return elements.get(selector);
  }
  const context = vm.createContext({
    document: { querySelector: element },
    window: { devicePixelRatio: 1 },
    performance: { now: () => time },
    fetch: fetchImpl,
    requestAnimationFrame: callback => { animation = callback; },
    setTimeout() {},
    location: { origin: 'http://127.0.0.1:4173' }
  });
  vm.runInContext(fs.readFileSync(path.join(__dirname, 'app.js'), 'utf8'), context);
  return {
    at(value) { time = value; },
    draw(value) { time = value; fills.length = 0; fillDetails.length = 0; animation(value); return [...fills]; },
    lastFill() { return fillDetails[fillDetails.length - 1]; },
    fire(selector, name, event = {}) { element(selector).handlers[name](event); },
    element,
    evaluate(code) { return vm.runInContext(code, context); }
  };
}

test('roll buttons animate around the viewing axis and support repeated clicks', () => {
  const ui = preview();
  ui.draw(0);
  ui.fire('#roll-right', 'click');
  assert.deepEqual(Array.from(ui.evaluate('rotation')), [1, 0, 0, 0]);
  ui.draw(75);
  const intermediate = Array.from(ui.evaluate('rotation'));
  assert.ok(Math.abs(intermediate[2]) > 0 && Math.abs(intermediate[2]) < Math.sin(Math.PI / 8));
  assert.equal(intermediate[1], 0);
  assert.equal(intermediate[3], 0);
  ui.draw(300);
  assert.ok(Math.abs(Math.abs(ui.evaluate('rotation[2]')) - Math.sin(Math.PI / 8)) < 1e-10);
  assert.ok(ui.evaluate('rotate([0, 0, 1], rotation)[0]') > 0, 'right roll moves the top toward the right');
  ui.fire('#roll-left', 'click');
  ui.draw(600);
  const restored = Array.from(ui.evaluate('rotation'));
  assert.ok(Math.abs(restored[0] - 1) < 1e-10);
  assert.ok(Math.abs(restored[2]) < 1e-10);
  ui.fire('#roll-left', 'click');
  ui.draw(900);
  assert.ok(ui.evaluate('rotate([0, 0, 1], rotation)[0]') < 0, 'left roll moves the top toward the left');
  ui.fire('#reset', 'click');
  ui.fire('#roll-right', 'click');
  ui.fire('#roll-right', 'click');
  ui.draw(1200);
  assert.ok(Math.abs(Math.abs(ui.evaluate('rotation[2]')) - Math.sin(Math.PI / 4)) < 1e-10);
  ui.fire('#roll-left', 'click');
  ui.draw(1275);
  ui.fire('#ball', 'pointerdown', { pointerId: 1, clientX: 0, clientY: 0 });
  const dragged = Array.from(ui.evaluate('rotation'));
  ui.draw(1700);
  assert.deepEqual(Array.from(ui.evaluate('rotation')), dragged);
  ui.fire('#ball', 'pointercancel', { pointerId: 1 });
  ui.fire('#roll-left', 'click');
  ui.draw(1800);
  ui.fire('#reset', 'click');
  ui.draw(2100);
  assert.deepEqual(Array.from(ui.evaluate('rotation')), [1, 0, 0, 0]);
});

test('changing roll direction mid-animation finishes smoothly at the combined angle', () => {
  const ui = preview();
  ui.draw(0);
  ui.fire('#roll-right', 'click');
  ui.draw(150);
  const midway = Array.from(ui.evaluate('rotation'));
  ui.fire('#roll-left', 'click');
  assert.deepEqual(Array.from(ui.evaluate('rotation')), midway);
  ui.draw(300);
  const returning = Array.from(ui.evaluate('rotation'));
  assert.ok(Math.abs(returning[2]) < Math.abs(midway[2]) && Math.abs(returning[2]) > 0);
  ui.draw(450);
  const restored = Array.from(ui.evaluate('rotation'));
  assert.ok(Math.abs(restored[0] - 1) < 1e-10 && Math.abs(restored[2]) < 1e-10);
});

test('startup battery can be replayed and returns to the selected effect', async () => {
  const requests = [];
  const ui = preview((url, options) => {
    if (url === '/api/info') return new Promise(() => {});
    requests.push(JSON.parse(options.body));
    return Promise.resolve({ ok: true, json: async () => ({ pixels: [], brightness: 40 }) });
  });
  ui.evaluate('batteryDuration = 5000; available = true');
  ui.element('#effect').value = '0';
  ui.element('#color').value = '#00ffc8';
  ui.element('#battery-percent').value = '75';
  ui.at(100);
  ui.fire('#startup-battery', 'click');
  ui.at(300);
  await ui.evaluate('frameLoop()');
  assert.deepEqual(requests.at(-1).startup, { percent: 75, elapsed: 200 });
  ui.element('#battery-percent').value = '20';
  ui.fire('#startup-battery', 'click');
  ui.at(550);
  await ui.evaluate('frameLoop()');
  assert.deepEqual(requests.at(-1).startup, { percent: 20, elapsed: 250 });
  ui.at(5300);
  await ui.evaluate('frameLoop()');
  assert.equal(requests.at(-1).startup, null);
});

test('a fast flick coasts and reset stops it', () => {
  const ui = preview();
  ui.draw(0);
  ui.fire('#ball', 'pointerdown', { pointerId: 1, clientX: 0, clientY: 0 });
  ui.at(80);
  ui.fire('#ball', 'pointermove', { pointerId: 1, clientX: 0, clientY: 100 });
  ui.fire('#ball', 'pointerup', { pointerId: 1 });
  const released = Array.from(ui.evaluate('rotation'));
  ui.draw(100);
  assert.notDeepEqual(Array.from(ui.evaluate('rotation')), released);
  for (let time = 116; time <= 5100; time += 16) ui.draw(time);
  const stopped = Array.from(ui.evaluate('rotation'));
  ui.draw(5120);
  assert.deepEqual(Array.from(ui.evaluate('rotation')), stopped);
  ui.fire('#ball', 'pointerdown', { pointerId: 1, clientX: 0, clientY: 0 });
  ui.at(5200);
  ui.fire('#ball', 'pointermove', { pointerId: 1, clientX: 0, clientY: 100 });
  ui.fire('#ball', 'pointerup', { pointerId: 1 });
  ui.fire('#reset', 'click');
  ui.draw(5220);
  assert.deepEqual(Array.from(ui.evaluate('rotation')), [1, 0, 0, 0]);
});

test('slow drags and a pause before release do not coast', () => {
  for (const pause of [false, true]) {
    const ui = preview();
    ui.draw(0);
    ui.fire('#ball', 'pointerdown', { pointerId: 1, clientX: 0, clientY: 0 });
    ui.at(pause ? 50 : 1000);
    ui.fire('#ball', 'pointermove', { pointerId: 1, clientX: 0, clientY: 30 });
    if (pause) ui.at(250);
    ui.fire('#ball', 'pointerup', { pointerId: 1 });
    const released = Array.from(ui.evaluate('rotation'));
    ui.draw(pause ? 270 : 1020);
    assert.deepEqual(Array.from(ui.evaluate('rotation')), released);
  }
});

test('lit blue LEDs stand out from unlit LEDs, while zero intensity stays off', () => {
  const ui = preview();
  ui.evaluate('positions = [[0, -1, 0], [0, -1, 0]]; pixels = [[0, 0, 255, 0], [0, 0, 0, 0]]; brightness = 16');
  const fills = ui.draw(0);
  const blue = fills.find(fill => typeof fill === 'string' && /^rgb\(\d+,\d+,\d+\)$/.test(fill));
  assert.ok(blue, 'lit blue LED should remain blue and visible');
  const [red, green, value] = blue.match(/\d+/g).map(Number);
  assert.ok(value >= 150 && value > red * 3 && value > green * 3);
  assert.ok(fills.includes('#39414a'), 'unlit LED should use a distinct color');
  ui.evaluate('brightness = 0');
  assert.equal(ui.draw(16).filter(fill => fill === '#39414a').length, 2);
});

test('startup battery rendering preserves brightness differences', () => {
  const ui = preview();
  ui.evaluate('positions = [[0, -1, 0]]; pixels = [[0, 5, 0, 0]]; brightness = 40; startupFrame = true');
  const dim = ui.draw(0).find(fill => typeof fill === 'string' && fill.startsWith('rgb('));
  ui.evaluate('pixels = [[0, 255, 0, 0]]');
  const bright = ui.draw(16).find(fill => typeof fill === 'string' && fill.startsWith('rgb('));
  const green = color => Number(color.match(/\d+/g)[1]);
  assert.ok(green(dim) < green(bright) / 2);
});

test('startup pulse blends continuously with unlit LEDs on both sides of the ball', () => {
  for (const [position, alpha] of [[-1, 1], [1, 0.65]]) {
    const ui = preview();
    ui.evaluate(`positions = [[0, ${position}, 0]]; brightness = 40; startupFrame = true`);
    const levels = [0, 1, 2, 5, 16, 64, 255, 64, 16, 5, 2, 1, 0];
    const rendered = levels.map((level, index) => {
      ui.evaluate(`pixels = [[0, ${level}, 0, 0]]`);
      ui.draw(index * 16);
      const { style, alpha: actualAlpha } = ui.lastFill();
      assert.equal(actualAlpha, alpha);
      return style === '#39414a' ? 65 : Number(style.match(/\d+/g)[1]);
    });
    assert.ok(rendered[1] >= rendered[0] && rendered[1] - rendered[0] <= 12);
    for (let i = 1; i <= 6; i++) assert.ok(rendered[i] >= rendered[i - 1]);
    for (let i = 7; i < rendered.length; i++) assert.ok(rendered[i] <= rendered[i - 1]);
    assert.equal(rendered[0], rendered[rendered.length - 1]);
  }
});
