// Total Effect Bundle: injected into the StreamView editor only when it runs
// inside OBS (the dock / large window), as the browser's startup script.
//
// OBS's browser (CEF) refuses getUserMedia, cannot open new windows, and may
// refuse clipboard writes. The editor already supports a host bridge
// (window.sve, used by the desktop app), so this provides one that talks to
// the plugin, plus a microphone that is fed from an OBS audio source:
//
//   page -> plugin : document.title = "TEB:<command>" (one at a time)
//                      mics | mic:start:<id> | mic:stop | open:<url> | copy:<text>
//   plugin -> page : __tebSetMics([{id,label,default}]) and __tebPcm(<base64
//                    float32 16 kHz mono>) every 100 ms while capturing
//
// The editor's own MicCapture then runs unchanged on the returned stream
// (level meter, gain, upload to the recognizer).
(() => {
  if (window.__tebBridge) return;
  window.__tebBridge = true;

  // ---------------------------------------------------------------- page -> plugin
  const queue = [];
  let sending = false;
  let baseTitle = document.title;
  const post = (msg) => {
    queue.push(msg);
    if (!sending) pump();
  };
  function pump() {
    if (!queue.length) {
      sending = false;
      document.title = baseTitle;
      return;
    }
    sending = true;
    document.title = `TEB:${queue.shift()}`;
    setTimeout(pump, 60);
  }

  // ---------------------------------------------------------------- host bridge
  window.sve = {
    obs: true,
    openExternal: (url) => (post(`open:${encodeURIComponent(String(url))}`), Promise.resolve()),
    copy: (text) => (post(`copy:${encodeURIComponent(String(text))}`), Promise.resolve()),
    startFileDrag: () => {}, // the dock adds layouts to OBS itself ("OBSに追加")
  };

  // ---------------------------------------------------------------- OBS audio as microphones
  let mics = [];
  const micWaiters = [];
  const md = navigator.mediaDevices;

  function fillMicSelect() {
    const sel = document.querySelector('#asrMic');
    if (!sel) return;
    fetch('/api/asr')
      .then((r) => r.json())
      .then((info) => {
        const want = info && info.settings ? info.settings.deviceId : 'default';
        sel.innerHTML = '';
        for (const m of mics) {
          const o = document.createElement('option');
          o.value = m.id;
          o.textContent = m.default ? `既定のマイク（OBS: ${m.label || 'なし'}）` : `OBS: ${m.label}`;
          sel.append(o);
        }
        sel.value = [...sel.options].some((o) => o.value === want) ? want : 'default';
      })
      .catch(() => {});
  }

  window.__tebSetMics = (list) => {
    mics = Array.isArray(list) ? list : [];
    micWaiters.splice(0).forEach((f) => f());
    fillMicSelect();
  };
  const askMics = () =>
    new Promise((resolve) => {
      micWaiters.push(resolve);
      post('mics');
      setTimeout(resolve, 1500);
    });

  if (md) {
    md.enumerateDevices = async () => {
      await askMics();
      // "default" is added by the editor itself
      return mics
        .filter((m) => m.id !== 'default')
        .map((m) => ({ deviceId: m.id, groupId: 'obs', kind: 'audioinput', label: `OBS: ${m.label}`, toJSON() { return this; } }));
    };

    let feedCtx = null;
    let chunks = [];
    let queued = 0;
    window.__tebPcm = (b64) => {
      const bin = atob(b64);
      const u8 = new Uint8Array(bin.length - (bin.length % 4));
      for (let i = 0; i < u8.length; i++) u8[i] = bin.charCodeAt(i);
      const f = new Float32Array(u8.buffer);
      chunks.push(f);
      queued += f.length;
      while (queued > 16000 * 2 && chunks.length > 1) queued -= chunks.shift().length; // never lag > 2 s
    };

    md.getUserMedia = async (constraints) => {
      const a = (constraints && constraints.audio) || {};
      const dev = a.deviceId;
      const id = (dev && (dev.exact || dev.ideal || (typeof dev === 'string' ? dev : ''))) || 'default';
      if (!feedCtx) feedCtx = new AudioContext({ sampleRate: 16000 });
      await feedCtx.resume();
      chunks = [];
      queued = 0;
      const dst = feedCtx.createMediaStreamDestination();
      const sp = feedCtx.createScriptProcessor(1024, 1, 1);
      let cur = null;
      let off = 0;
      sp.onaudioprocess = (e) => {
        const out = e.outputBuffer.getChannelData(0);
        let i = 0;
        while (i < out.length) {
          if (!cur) {
            cur = chunks.shift() || null;
            off = 0;
            if (!cur) {
              out.fill(0, i);
              break;
            }
            queued -= cur.length;
          }
          const n = Math.min(out.length - i, cur.length - off);
          out.set(cur.subarray(off, off + n), i);
          i += n;
          off += n;
          if (off >= cur.length) cur = null;
        }
      };
      // a ScriptProcessor only runs while connected to the context's output
      const mute = feedCtx.createGain();
      mute.gain.value = 0;
      sp.connect(dst);
      sp.connect(mute);
      mute.connect(feedCtx.destination);
      post(`mic:start:${encodeURIComponent(id)}`);
      const stream = dst.stream;
      const track = stream.getAudioTracks()[0];
      const stopTrack = track.stop.bind(track);
      track.stop = () => {
        post('mic:stop');
        sp.onaudioprocess = null;
        sp.disconnect();
        mute.disconnect();
        stopTrack();
      };
      return stream;
    };
  }

  // the editor already listed the browser's (unusable) devices: show OBS's instead
  askMics();
})();
