'use strict';

const canvas = document.querySelector('#ball');
const ctx = canvas.getContext('2d');
const effect = document.querySelector('#effect');
const color = document.querySelector('#color');
const intensity = document.querySelector('#intensity');
const charging = document.querySelector('#charging');
const labels = document.querySelector('#labels');
const status = document.querySelector('#status');
const rebuild = document.querySelector('#rebuild');
const batteryPercent = document.querySelector('#battery-percent');
const startupButton = document.querySelector('#startup-battery');
let positions = [];
let pixels = [];
let brightness = 0;
let startupFrame = false;
let rotation = [1, 0, 0, 0];
let pointer = null;
let spin = { x: 0, y: 0 };
let rollAnimation = null;
let lastAnimationTime = null;
let available = false;
let lastError = '';
let batteryDuration = 0;
let batteryPreview = null;
const started = performance.now();
const unlitColor = [57, 65, 74];
const unlitOutline = [105, 115, 125];
const litOutline = [240, 243, 246];

function message(text, isError = false) {
  status.textContent = text;
  status.classList.toggle('error', isError);
}
class PreviewConnectionError extends Error {}

async function request(url, body) {
  let response;
  try {
    response = await fetch(url, body === undefined ? {} : {
      method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body)
    });
  } catch (error) {
    throw new PreviewConnectionError(
      `Cannot reach the preview server at ${location.origin}. Start the Visioball: LED preview task and open the URL printed in its terminal. (${error.message})`
    );
  }
  const data = await response.json();
  if (!response.ok || data.error) throw new Error(data.error || `HTTP ${response.status}`);
  return data;
}
function setInfo(info) {
  if (!info || !Array.isArray(info.positions) || info.positions.length !== 72 ||
      !Array.isArray(info.effects) || !info.effects.length) throw new Error('Invalid firmware preview geometry or effect list.');
  if (!Number.isInteger(info.startupBatteryDurationMs) || info.startupBatteryDurationMs <= 0) {
    throw new Error('Preview server is out of date. Restart the Visioball: LED preview task.');
  }
  batteryDuration = info.startupBatteryDurationMs;
  positions = info.positions;
  effect.replaceChildren(...info.effects.map((name, index) => {
    const option = document.createElement('option');
    option.value = String(index);
    option.textContent = name.replace(/([a-z])([A-Z])/g, '$1 $2');
    option.dataset.name = name;
    return option;
  }));
  available = true;
  startupButton.disabled = false;
  lastError = '';
  message('Ready · 72 Fusion LED positions');
}
function multiply(a, b) {
  return [
    a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],
    a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],
    a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],
    a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]
  ];
}
function axisAngle(axis, angle) {
  const s = Math.sin(angle / 2);
  return [Math.cos(angle / 2), axis[0]*s, axis[1]*s, axis[2]*s];
}
function rotate(v, q) {
  const [w, x, y, z] = q;
  const tx = 2 * (y*v[2] - z*v[1]);
  const ty = 2 * (z*v[0] - x*v[2]);
  const tz = 2 * (x*v[1] - y*v[0]);
  return [v[0] + w*tx + y*tz - z*ty,
    v[1] + w*ty + z*tx - x*tz,
    v[2] + w*tz + x*ty - y*tx];
}
function turn(horizontal, vertical) {
  rotation = multiply(axisAngle([0, 0, 1], horizontal),
    multiply(axisAngle([1, 0, 0], vertical), rotation));
  const length = Math.hypot(...rotation);
  rotation = rotation.map(value => value / length);
}
function roll(angle) {
  rotation = multiply(axisAngle([0, -1, 0], angle), rotation);
  const length = Math.hypot(...rotation);
  rotation = rotation.map(value => value / length);
}
function advanceRoll(now) {
  if (!rollAnimation) return;
  const progress = Math.max(0, Math.min(1, (now - rollAnimation.startedAt) / 300));
  const eased = progress * progress * (3 - 2 * progress);
  roll(rollAnimation.angle * (eased - rollAnimation.eased));
  rollAnimation.eased = eased;
  if (progress === 1) rollAnimation = null;
}
function queueRoll(angle) {
  if (pointer) return;
  const now = performance.now();
  advanceRoll(now);
  const remaining = rollAnimation ? rollAnimation.angle * (1 - rollAnimation.eased) : 0;
  const total = remaining + angle;
  rollAnimation = Math.abs(total) < 1e-10 ? null : { angle: total, startedAt: now, eased: 0 };
  spin = { x: 0, y: 0 };
}
function draw(now) {
  if (!pointer) advanceRoll(now);
  if (lastAnimationTime !== null && !pointer && (spin.x || spin.y)) {
    const dt = Math.min((now - lastAnimationTime) / 1000, 0.05);
    turn(spin.x * dt, spin.y * dt);
    const friction = Math.exp(-1.3 * dt);
    spin.x *= friction;
    spin.y *= friction;
    if (Math.hypot(spin.x, spin.y) < 0.04) spin = { x: 0, y: 0 };
  }
  lastAnimationTime = now;
  const width = canvas.clientWidth, height = canvas.clientHeight;
  const dpr = window.devicePixelRatio || 1;
  if (canvas.width !== Math.round(width*dpr) || canvas.height !== Math.round(height*dpr)) {
    canvas.width = Math.round(width*dpr);
    canvas.height = Math.round(height*dpr);
  }
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, width, height);
  const cx = width/2, cy = height/2, radius = Math.min(width, height)*0.39;
  const sphere = ctx.createRadialGradient(cx-radius*.3, cy-radius*.4, radius*.1, cx, cy, radius);
  sphere.addColorStop(0, '#30343b');
  sphere.addColorStop(1, '#14171c');
  ctx.beginPath(); ctx.arc(cx, cy, radius, 0, Math.PI*2); ctx.fillStyle = sphere; ctx.fill();
  ctx.strokeStyle = '#536274'; ctx.lineWidth = 1; ctx.stroke();
  const projected = positions.map((position, index) => {
    const p = rotate(position, rotation);
    return { x: cx + p[0]*radius, y: cy - p[2]*radius, depth: -p[1], index };
  }).sort((a, b) => a.depth - b.depth);
  for (const point of projected) {
    const pixel = pixels[point.index] || [0, 0, 0, 0];
    const channels = pixel.slice(0, 3).map(channel => Math.min(255, channel + pixel[3]));
    const peak = Math.max(...channels);
    const lit = peak > 0 && brightness > 0;
    const signal = Math.pow(peak / 255, 1 / 2.2);
    const level = !lit ? 0 : startupFrame
      ? 0.48 + 0.52 * Math.pow(brightness / 255, 1 / 2.2)
      : 0.48 + 0.52 * Math.pow(peak / 255 * brightness / 255, 1 / 2.2);
    const rgb = channels.map((channel, index) => {
      const value = (0.2 + 0.8 * channel / (peak || 1)) * level * 255;
      return Math.round(startupFrame ? unlitColor[index] + (value - unlitColor[index]) * signal : value);
    });
    const fill = lit ? `rgb(${rgb.join(',')})` : '#39414a';
    const size = point.depth < 0 ? 4.5 : 6.5;
    ctx.globalAlpha = point.depth < 0 ? .65 : 1;
    if (lit) { ctx.shadowBlur = startupFrame ? 16 * signal : 16; ctx.shadowColor = fill; }
    ctx.fillStyle = fill;
    ctx.beginPath(); ctx.arc(point.x, point.y, size, 0, Math.PI*2); ctx.fill();
    ctx.shadowBlur = 0;
    ctx.strokeStyle = startupFrame && lit
      ? `rgb(${unlitOutline.map((off, i) => Math.round(off + (litOutline[i] - off) * signal)).join(',')})`
      : lit ? '#f0f3f6' : '#69737d';
    ctx.lineWidth = lit ? (startupFrame ? 0.8 + 0.6 * signal : 1.4) : 0.8;
    ctx.stroke();
    if (labels.checked) {
      ctx.font = '10px system-ui'; ctx.fillStyle = '#eef4ff';
      ctx.fillText((point.index < 36 ? 'B' : 'T') + String(point.index % 36 + 1).padStart(2, '0'), point.x + 7, point.y - 5);
    }
  }
  ctx.globalAlpha = 1;
  requestAnimationFrame(draw);
}

canvas.addEventListener('pointerdown', event => {
  if (pointer) return;
  spin = { x: 0, y: 0 };
  rollAnimation = null;
  pointer = { id: event.pointerId, samples: [{ x: event.clientX, y: event.clientY, time: performance.now() }] };
  canvas.setPointerCapture(event.pointerId);
});
canvas.addEventListener('pointermove', event => {
  if (!pointer || event.pointerId !== pointer.id) return;
  const samples = pointer.samples;
  const previous = samples[samples.length - 1];
  if (event.clientX === previous.x && event.clientY === previous.y) return;
  const now = performance.now();
  turn((event.clientX - previous.x) * .01, (event.clientY - previous.y) * .01);
  samples.push({ x: event.clientX, y: event.clientY, time: now });
  while (samples.length > 2 && samples[1].time < now - 120) samples.shift();
});
canvas.addEventListener('pointerup', event => {
  if (!pointer || event.pointerId !== pointer.id) return;
  const samples = pointer.samples;
  const first = samples[0], last = samples[samples.length - 1];
  const elapsed = (last.time - first.time) / 1000;
  if (elapsed > 0 && performance.now() - last.time < 100) {
    const x = (last.x - first.x) * .01 / elapsed;
    const y = (last.y - first.y) * .01 / elapsed;
    const speed = Math.hypot(x, y);
    if (speed >= 0.65) {
      const scale = Math.min(1, 5 / speed);
      spin = { x: x * scale, y: y * scale };
    }
  }
  pointer = null;
});
canvas.addEventListener('pointercancel', event => {
  if (pointer && event.pointerId === pointer.id) pointer = null;
});
document.querySelector('#roll-left').addEventListener('click', () => queueRoll(Math.PI / 4));
document.querySelector('#roll-right').addEventListener('click', () => queueRoll(-Math.PI / 4));
document.querySelector('#reset').addEventListener('click', () => {
  rotation = [1, 0, 0, 0];
  spin = { x: 0, y: 0 };
  rollAnimation = null;
});
intensity.addEventListener('input', () => { document.querySelector('#intensity-value').value = intensity.value; });
batteryPercent.addEventListener('input', () => {
  document.querySelector('#battery-value').value = `${batteryPercent.value}%`;
});
startupButton.addEventListener('click', () => {
  if (!available) {
    message('The firmware preview is not ready.', true);
    return;
  }
  batteryPreview = { percent: Number(batteryPercent.value), startedAt: performance.now() };
});
rebuild.addEventListener('click', async () => {
  const selectedName = effect.selectedOptions[0]?.dataset.name;
  available = false;
  startupButton.disabled = true;
  batteryPreview = null;
  rebuild.disabled = true;
  message('Rebuilding firmware preview…');
  try {
    const result = await request('/api/rebuild', {});
    setInfo(result.info);
    const option = [...effect.options].find(item => item.dataset.name === selectedName);
    if (option) effect.value = option.value;
  } catch (error) {
    message(error.message, true);
  } finally {
    rebuild.disabled = false;
  }
});

async function frameLoop() {
  let delay = 50;
  if (available) {
    try {
      const hex = color.value;
      let startup = null;
      if (batteryPreview) {
        const elapsed = Math.floor(performance.now() - batteryPreview.startedAt);
        if (elapsed < batteryDuration) {
          startup = { percent: batteryPreview.percent, elapsed };
          delay = 20;
        } else {
          batteryPreview = null;
        }
      }
      const frame = await request('/api/frame', {
        effect: Number(effect.value),
        color: [1, 3, 5].map(i => parseInt(hex.slice(i, i + 2), 16)),
        intensity: Number(intensity.value),
        charging: charging.checked ? 1 : 0,
        time: Math.floor(performance.now() - started) >>> 0,
        rotation,
        startup
      });
      pixels = frame.pixels;
      brightness = frame.brightness;
      startupFrame = startup !== null;
      if (lastError) { lastError = ''; message('Ready · 72 Fusion LED positions'); }
    } catch (error) {
      if (lastError !== error.message) { lastError = error.message; message(error.message, true); }
      if (error instanceof PreviewConnectionError) delay = 1000;
    }
  }
  setTimeout(frameLoop, delay);
}

request('/api/info').then(result => {
  if (result.info) setInfo(result.info);
  if (result.error) message(result.error, true);
  if (!result.info && !result.error) message('Building preview. Click Rebuild when it finishes.');
}).catch(error => message(error.message, true));
requestAnimationFrame(draw);
frameLoop();
