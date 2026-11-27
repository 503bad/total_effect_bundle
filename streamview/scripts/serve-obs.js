'use strict';

// Total Effect Bundle: runs the StreamView Editor core (HTTP + SSE server for
// the editor and the OBS browser-source overlays) as a sidecar of OBS.
//
// Started by the plugin with the bundled node.exe:
//   node.exe serve-obs.js
// Environment:
//   SVE_DATA  data folder (layouts, settings, models)  default %APPDATA%\StreamViewEditor
//   PORT      preferred port (the core tries the next 9 if busy)
// Prints "TEB_READY <port>" once listening; exits when stdin closes (= OBS went away).
const path = require('path');
const { createCore } = require('../src/main/core');

const ROOT = path.join(__dirname, '..');
const appData = process.env.APPDATA || path.join(require('os').homedir(), 'AppData', 'Roaming');
const core = createCore({
  dataDir: process.env.SVE_DATA || path.join(appData, 'StreamViewEditor'),
  webRoot: path.join(ROOT, 'web'),
  assetsRoot: path.join(ROOT, 'assets'),
  port: Number(process.env.PORT) || undefined,
  asrFallbackDirs: [path.join(appData, 'BroadTrans', 'asr-models')],
});

let closing = false;
function shutdown() {
  if (closing) return;
  closing = true;
  try {
    core.close();
  } catch {}
  process.exit(0);
}

core
  .listen()
  .then((port) => {
    process.stdout.write(`TEB_READY ${port}\n`);
  })
  .catch((e) => {
    process.stderr.write(`TEB_ERROR ${e && e.message ? e.message : e}\n`);
    process.exit(1);
  });

// The plugin keeps our stdin open; when OBS exits (or crashes) the pipe closes.
process.stdin.on('end', shutdown);
process.stdin.on('close', shutdown);
process.stdin.resume();
process.on('SIGINT', shutdown);
process.on('SIGTERM', shutdown);
