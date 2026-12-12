'use strict';

const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');
const { spawn, spawnSync } = require('node:child_process');
const readline = require('node:readline');

const root = path.resolve(__dirname, '..', '..');
const cache = path.join(root, '.cache', 'led-preview');
const host = '127.0.0.1';
const port = Number(process.env.LED_PREVIEW_PORT || 4173);
let backend = null;
let buildError = 'Building the preview...';
let building = false;
let buildNumber = 0;

function compiler() {
  const cachedZig = path.join(cache, 'compiler', process.platform === 'win32' ? 'zig.exe' : 'zig');
  const candidates = process.env.CXX ? [process.env.CXX] : ['g++', 'clang++', 'zig', cachedZig];
  for (const command of candidates) {
    const zig = /^zig(\.exe)?$/i.test(path.basename(command));
    const result = spawnSync(command, [zig ? 'version' : '--version'], { encoding: 'utf8' });
    if (!result.error && result.status === 0) {
      return { command, prefix: zig ? ['c++'] : [] };
    }
  }
  throw new Error('No native C++ compiler found. Install g++, clang++, or Zig and restart, or set CXX to its executable.');
}

function effectSources(directory) {
  return fs.readdirSync(directory, { withFileTypes: true }).flatMap(entry => {
    const name = path.join(directory, entry.name);
    return entry.isDirectory() ? effectSources(name) : name.endsWith('.cpp') ? [name] : [];
  });
}

function effectEntries() {
  const file = fs.readFileSync(path.join(root, 'src', 'light', 'LightEffectType.h'), 'utf8')
    .replace(/\/\*[\s\S]*?\*\//g, '').replace(/\/\/.*$/gm, '');
  const body = file.match(/enum\s+class\s+LightEffectType\s*(?::\s*\w+\s*)?\{([^}]*)\}/);
  if (!body) throw new Error('Could not read the LightEffectType enum.');
  const names = body[1].split(',').map(part => part.trim()).filter(Boolean).map(part => {
    const match = part.match(/^([A-Za-z_]\w*)(?:\s*=\s*[\s\S]+)?$/);
    if (!match) throw new Error(`Unsupported LightEffectType entry: ${part}`);
    return match[1];
  });
  if (!names.length) throw new Error('LightEffectType has no effects.');
  return names.map(name => `{"${name}", LightEffectType::${name}},`).join('\n') + '\n';
}

class Backend {
  constructor(executable) {
    this.executable = executable;
    this.cleanOnExit = false;
    this.child = spawn(executable, [], { stdio: ['pipe', 'pipe', 'pipe'], windowsHide: true });
    this.pending = [];
    this.stderr = '';
    this.child.stderr.on('data', data => { this.stderr = (this.stderr + data).slice(-8000); });
    this.child.stdin.on('error', error => this.fail(error));
    this.ready = new Promise((resolve, reject) => {
      this.resolveReady = resolve;
      this.rejectReady = reject;
    });
    readline.createInterface({ input: this.child.stdout }).on('line', line => {
      try {
        const message = JSON.parse(line);
        if (this.resolveReady) {
          this.info = message;
          this.resolveReady(message);
          this.resolveReady = null;
          this.rejectReady = null;
        } else {
          const pending = this.pending.shift();
          if (pending) message.error ? pending.reject(new Error(message.error)) : pending.resolve(message);
        }
      } catch (error) {
        this.fail(new Error(`Invalid response from firmware preview: ${error.message}`));
        this.child.kill();
      }
    });
    this.child.on('error', error => this.fail(error));
    this.child.on('exit', (code, signal) => {
      this.fail(new Error(`Firmware preview stopped (${signal || code}). ${this.stderr}`));
      if (this.cleanOnExit) {
        for (const file of [this.executable, this.executable.replace(/\.exe$/i, '.pdb')]) {
          fs.unlink(file, error => {
            if (error && error.code !== 'ENOENT') console.error(`Could not remove ${file}: ${error.message}`);
          });
        }
      }
    });
  }
  fail(error) {
    if (this.rejectReady) this.rejectReady(error);
    this.resolveReady = null;
    this.rejectReady = null;
    for (const pending of this.pending.splice(0)) pending.reject(error);
    if (backend === this) buildError = error.message;
  }
  frame(values) {
    return new Promise((resolve, reject) => {
      this.pending.push({ resolve, reject });
      this.child.stdin.write(values.join(' ') + '\n', error => {
        if (error) this.fail(error);
      });
    });
  }
  stop() { this.cleanOnExit = true; this.child.kill(); }
}

async function build() {
  if (building) throw new Error('A build is already in progress.');
  building = true;
  let next;
  try {
    fs.mkdirSync(cache, { recursive: true });
    fs.writeFileSync(path.join(cache, 'preview_effects.inc'), effectEntries());
    const cxx = compiler();
    const executable = path.join(cache, `preview-${process.pid}-${++buildNumber}${process.platform === 'win32' ? '.exe' : ''}`);
    const sources = [
      path.join(__dirname, 'preview.cpp'),
      path.join(root, 'src', 'light', 'Light.cpp'),
      ...effectSources(path.join(root, 'src', 'light', 'effects')),
      path.join(root, 'src', 'motion', 'Orientation.cpp'),
      path.join(root, 'src', 'motion', 'spatial', 'Spatial.cpp')
    ];
    const args = [...cxx.prefix, '-std=c++17', '-O2', '-DVISIOBALL_BMI270',
      '-I' + path.join(root, 'src'), '-I' + cache, ...sources, '-o', executable];
    const result = spawnSync(cxx.command, args, { cwd: root, encoding: 'utf8', windowsHide: true });
    if (result.error || result.status !== 0) {
      throw new Error(`Build failed:\n${result.error ? result.error.message : (result.stderr || result.stdout)}`);
    }
    next = new Backend(executable);
    await next.ready;
    const previous = backend;
    backend = next;
    buildError = '';
    if (previous) previous.stop();
    console.log('Firmware preview built successfully.');
    return backend.info;
  } catch (error) {
    if (next) next.stop();
    buildError = error.message;
    console.error(buildError);
    throw error;
  } finally {
    building = false;
  }
}

function json(res, status, value) {
  res.writeHead(status, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store' });
  res.end(JSON.stringify(value));
}

function readBody(req) {
  return new Promise((resolve, reject) => {
    let data = '';
    req.on('data', chunk => {
      data += chunk;
      if (data.length > 4096) req.destroy();
    });
    req.on('end', () => {
      try { resolve(JSON.parse(data)); } catch { reject(new Error('Invalid JSON request.')); }
    });
    req.on('error', reject);
  });
}

function frameValues(body) {
  const ints = [body.effect, ...(body.color || []), body.intensity, body.charging, body.time];
  const startup = body.startup;
  if (!Array.isArray(body.color) || body.color.length !== 3 ||
      !ints.every(Number.isInteger) || body.effect < 0 || body.effect >= backend.info.effects.length ||
      body.color.some(value => value < 0 || value > 255) ||
      body.intensity < 0 || body.intensity > 255 || ![0, 1].includes(body.charging) ||
      body.time < 0 || body.time > 4294967295 ||
      !Array.isArray(body.rotation) || body.rotation.length !== 4 ||
      !body.rotation.every(Number.isFinite) || Math.hypot(...body.rotation) < 0.00001 ||
      Math.hypot(...body.rotation) > 2 ||
      (startup !== undefined && startup !== null &&
       (typeof startup !== 'object' || !Number.isInteger(startup.percent) ||
        startup.percent < 0 || startup.percent > 100 || !Number.isInteger(startup.elapsed) ||
        startup.elapsed < 0 || startup.elapsed > 4294967295))) throw new Error('Invalid frame parameters.');
  return [...ints, ...body.rotation, startup ? 1 : 0,
    startup ? startup.percent : 0, startup ? startup.elapsed : 0];
}

const files = {
  '/': ['index.html', 'text/html; charset=utf-8'],
  '/app.js': ['app.js', 'text/javascript; charset=utf-8'],
  '/style.css': ['style.css', 'text/css; charset=utf-8']
};
const server = http.createServer(async (req, res) => {
  try {
    const url = new URL(req.url, `http://${host}:${port}`);
    if (req.method === 'GET' && files[url.pathname]) {
      const [file, type] = files[url.pathname];
      res.writeHead(200, { 'Content-Type': type, 'Cache-Control': 'no-store' });
      fs.createReadStream(path.join(__dirname, file)).pipe(res);
    } else if (req.method === 'GET' && url.pathname === '/api/info') {
      json(res, 200, { info: backend && backend.info, error: buildError, building });
    } else if (req.method === 'POST' && ['/api/frame', '/api/rebuild'].includes(url.pathname)) {
      if (req.headers.origin !== `http://${host}:${port}` ||
          !String(req.headers['content-type']).startsWith('application/json')) {
        return json(res, 403, { error: 'Request must originate from the local preview.' });
      }
      const body = await readBody(req);
      if (url.pathname === '/api/rebuild') {
        json(res, 200, { info: await build() });
      } else {
        if (!backend) throw new Error(buildError || 'Preview is not ready.');
        json(res, 200, await backend.frame(frameValues(body)));
      }
    } else {
      json(res, 404, { error: 'Not found.' });
    }
  } catch (error) {
    if (!res.headersSent) json(res, 500, { error: error.message });
  }
});

server.listen(port, host, () => {
  console.log(`LED preview: http://${host}:${port}`);
  build().catch(() => {});
});
server.on('error', error => {
  console.error(`Cannot start LED preview: ${error.message}`);
  process.exitCode = 1;
});
process.on('SIGINT', () => { if (backend) backend.stop(); server.close(); });
