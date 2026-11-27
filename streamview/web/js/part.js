// Total Effect Bundle: one StreamView part as its own OBS browser source.
//
//   /part.html?pid=<layout id>&type=<part type>
//
// The OBS dock drags this URL into the OBS preview. On first load the page
// creates a layout that holds just this one part (canvas = the part's size,
// design / fonts copied from the active layout), then shows it through the
// normal overlay page. Later loads find the layout and go straight there, so
// edits made in the editor ("パーツ: …" layouts) show up live as usual.
import { TYPES } from './components.js';
import { makeLayer } from './stage.js';

const FULL = new Set(['background', 'frame', 'weather']);
const q = new URLSearchParams(location.search);
const pid = q.get('pid') || '';
const type = q.get('type') || '';
const msg = document.getElementById('msg');

function fail(text) {
  msg.textContent = text;
  msg.style.display = 'block';
}

function goOverlay() {
  location.replace(`/overlay?layout=${encodeURIComponent(pid)}`);
}

async function getJson(url) {
  const r = await fetch(url);
  return r.ok ? r.json() : null;
}

(async () => {
  if (!/^[A-Za-z0-9_-]{1,64}$/.test(pid)) return fail('パーツIDが正しくありません。');
  if (await getJson(`/api/layouts/${encodeURIComponent(pid)}`)) return goOverlay();
  if (!TYPES[type]) return fail(`不明なパーツ "${type}" です。`);

  // Copy the design of the layout the user is working on.
  let base = null;
  const st = await getJson('/api/status');
  const active = st && st.settings && st.settings.activeLayout;
  if (active) base = await getJson(`/api/layouts/${encodeURIComponent(active)}`);

  const L = makeLayer(type);
  let w = L.w;
  let h = L.h;
  if (FULL.has(type)) {
    const c = (base && base.canvas) || { w: 1920, h: 1080 };
    w = c.w;
    h = c.h;
  }
  Object.assign(L, { x: 0, y: 0, w, h });

  const layout = {
    version: 1,
    name: `パーツ: ${TYPES[type].name}`,
    themeId: (base && base.themeId) || 'bk-warehouse',
    canvas: { w, h },
    layers: [L],
    role: 'part',
  };
  if (base && base.fontHead) layout.fontHead = base.fontHead;
  if (base && base.fontBody) layout.fontBody = base.fontBody;

  const r = await fetch(`/api/layouts/${encodeURIComponent(pid)}`, {
    method: 'PUT',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(layout),
  });
  if (!r.ok) return fail('パーツを作成できませんでした。');
  goOverlay();
})().catch((e) => fail(`エラー: ${e && e.message ? e.message : e}`));
