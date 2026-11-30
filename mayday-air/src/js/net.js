// Online co-op: up to 4 crew over the arcade's realtime server (rt.js).
//
// Same protocol as Throttle Ridge / original Mayday Air: Supabase Realtime
// presence for the lobby, broadcast for in-flight state.
//
// Host migration: when the host leaves mid-flight, the second-oldest member
// takes over using the last received snapshot.
const RT_LIB = 'https://noah-and-lars.github.io/projects/rt.js?v=2';
const MAX = 4;
const ALPH = 'ABCDEFGHJKMNPQRSTUVWXYZ23456789';
const TEST = (new URLSearchParams(location.search).get('room') || '').replace(/[^a-z0-9]/gi, '').slice(0, 12).toLowerCase();
const BASE = TEST ? 'mda2-test-' + TEST : 'mda2';

export const cleanName = (n) => String(n || '').replace(/[^A-Za-z0-9_ .'-]/g, '').trim().slice(0, 16);

export function myName() {
  try {
    const a = JSON.parse(localStorage.getItem('arcade-acct') || 'null');
    if (a?.name) return cleanName(a.name);
    const l = JSON.parse(localStorage.getItem('arcade-local') || 'null');
    if (l?.name) return cleanName(l.name);
    const m = localStorage.getItem('mayday-name');
    if (m) return cleanName(m);
  } catch (_) {}
  return '';
}

export function createNet(h) {
  const myId = (Math.random().toString(36) + '00000000').slice(2, 10);
  let client = null, libLoad = null, ch = null, me = null, members = [], cdT = 0, cdLeft = 0;
  const api = { id: myId, on: false, room: null, isPublic: false, members: () => members };

  function getClient() {
    if (client) return Promise.resolve(client);
    try {
      const A = window.parent !== window && window.parent.ArcadeOnline;
      const c = A && A.client && A.client();
      if (c) return Promise.resolve(client = c);
    } catch (_) {}
    if (!libLoad) libLoad = new Promise((res, rej) => {
      if (window.supabase?.createClient) return res();
      const s = document.createElement('script'); s.src = RT_LIB; s.async = true;
      s.onload = res; s.onerror = () => { libLoad = null; rej(new Error('offline')); };
      document.head.appendChild(s);
    });
    return libLoad.then(() => client || (client = window.supabase.createClient()));
  }

  const listMembers = () => {
    const st = ch ? ch.presenceState() : {}, out = [];
    for (const k in st) { const m = st[k]?.[0]; if (m && typeof m.id === 'string') out.push(m); }
    return out.sort((a, b) => (a.t - b.t) || (a.id < b.id ? -1 : 1));
  };

  api.host = () => members[0] || null;
  api.isHost = () => !!members[0] && members[0].id === myId;

  function send(event, payload) {
    if (!ch || ch.state !== 'joined') return;
    try {
      const p = ch.send({ type: 'broadcast', event, payload: Object.assign({ f: myId }, payload) });
      if (p?.catch) p.catch(() => {});
    } catch (_) {}
  }
  api.send = send;

  function track() {
    if (!ch || ch.state !== 'joined') return;
    try { const p = ch.track(me); if (p?.catch) p.catch(() => {}); } catch (_) {}
  }
  api.set = (patch) => { Object.assign(me, patch); track(); };

  function drop() {
    clearInterval(cdT); cdT = 0; cdLeft = 0;
    if (ch) {
      const c = ch; ch = null;
      try { c.untrack?.(); } catch (_) {}
      try { const p = client.removeChannel(c); if (p?.catch) p.catch(() => {}); } catch (_) {}
    }
    members = [];
  }

  function enter(name, opts) {
    return new Promise((res, rej) => {
      drop();
      me = { id: myId, n: cleanName(opts.name) || 'Crew', c: 0, t: Date.now(), s: 'lobby' };
      ch = client.channel(BASE + '-' + name, { config: { broadcast: { self: false, ack: false }, presence: { key: myId } } });
      const c = ch;
      let done = false;
      const to = setTimeout(() => { if (!done) { done = true; rej(new Error('offline')); } }, 10000);

      ch.on('presence', { event: 'sync' }, () => {
        if (c !== ch) return;
        const prevHost = members[0]?.id;
        members = listMembers();
        const i = members.findIndex(m => m.id === myId);
        if (i < 0) return;
        if (!done) {
          done = true; clearTimeout(to);
          if (i >= MAX) { drop(); res('full'); return; }
          res('ok');
        }
        members = members.slice(0, MAX);
        // Assign the first free colour.
        const used = new Set(members.filter(m => m.id !== myId).map(m => m.c));
        if (members.filter(m => m.id !== myId && m.t < me.t).some(m => m.c === me.c)) {
          let k = 0; while (used.has(k)) k++;
          api.set({ c: k });
        }
        h.members?.(members, prevHost);
        hostTick();
      });

      ch.on('broadcast', { event: 'go' }, (m) => { if (c === ch) onGo(m.payload || {}); });
      // World snapshots: host -> guests.
      ch.on('broadcast', { event: 'w' }, (m) => {
        const p = m.payload || {};
        if (c === ch && api.host() && p.f === api.host().id) h.world?.(p);
      });
      // Player position: anyone -> host (and others for smooth puppets).
      ch.on('broadcast', { event: 'p' }, (m) => {
        const p = m.payload || {};
        if (c === ch && typeof p.f === 'string') h.player?.(p);
      });
      // Player actions: guests -> host.
      ch.on('broadcast', { event: 'a' }, (m) => {
        const p = m.payload || {};
        if (c === ch && api.isHost()) h.action?.(p.f, p);
      });
      // Flight over: host -> guests.
      ch.on('broadcast', { event: 'end' }, (m) => {
        const p = m.payload || {};
        if (c === ch && api.host() && p.f === api.host().id) h.end?.(p);
      });
      // Countdown tick: host -> guests.
      ch.on('broadcast', { event: 'cd' }, (m) => {
        const p = m.payload || {};
        if (c === ch && api.host() && p.f === api.host().id) { cdLeft = +p.s || 0; h.members?.(members); }
      });

      ch.subscribe((st) => {
        if (st === 'SUBSCRIBED') track();
        else if ((st === 'CHANNEL_ERROR' || st === 'TIMED_OUT') && !done) {
          done = true; clearTimeout(to); rej(new Error('offline'));
        }
      });
    });
  }

  api.quick = async (opts) => {
    await getClient();
    for (let n = 1; n <= 20; n++) {
      if (await enter('pub' + n, opts) === 'ok') { api.on = true; api.room = 'pub' + n; api.isPublic = true; return 'ok'; }
    }
    return 'full';
  };
  api.create = async (opts) => {
    await getClient();
    let code = '';
    for (let i = 0; i < 4; i++) code += ALPH[Math.floor(Math.random() * ALPH.length)];
    await enter('r-' + code, opts);
    api.on = true; api.room = code; api.isPublic = false;
    return code;
  };
  api.join = async (code, opts) => {
    code = String(code || '').toUpperCase().replace(/[^A-Z0-9]/g, '').slice(0, 6);
    if (!code) return 'bad';
    await getClient();
    const r = await enter('r-' + code, opts);
    if (r === 'ok') { api.on = true; api.room = code; api.isPublic = false; }
    return r;
  };
  api.leave = () => { drop(); api.on = false; api.room = null; };
  api.countdown = () => cdLeft;

  const lobbyMembers = () => members.filter(m => m.s === 'lobby');
  api.canStart = () => api.isHost() && lobbyMembers().length >= 1 && members.every(m => m.s === 'lobby');
  api.start = () => {
    if (!api.canStart()) return false;
    const crew = lobbyMembers();
    const p = {
      seed: (Math.random() * 1e9) | 0,
      ids: crew.map(m => m.id),
      p: crew.map(m => ({ id: m.id, n: cleanName(m.n) || 'Crew', c: m.c | 0 })),
    };
    send('go', p);
    onGo(Object.assign({ f: myId }, p));
    return true;
  };

  function hostTick() {
    const want = api.isPublic && api.isHost() && lobbyMembers().length >= 2 && members.every(m => m.s === 'lobby');
    if (want && !cdT) {
      cdLeft = 20;
      cdT = setInterval(() => {
        if (!(api.isPublic && api.isHost() && lobbyMembers().length >= 2 && members.every(m => m.s === 'lobby'))) {
          clearInterval(cdT); cdT = 0; cdLeft = 0; send('cd', { s: 0 }); h.members?.(members); return;
        }
        cdLeft--; send('cd', { s: cdLeft }); h.members?.(members);
        if (cdLeft <= 0) { clearInterval(cdT); cdT = 0; api.start(); }
      }, 1000);
    } else if (!want && cdT) { clearInterval(cdT); cdT = 0; cdLeft = 0; send('cd', { s: 0 }); }
  }

  function onGo(p) {
    if (!api.host() || p.f !== api.host().id) return;
    if (!Array.isArray(p.ids) || !p.ids.includes(myId) || me.s !== 'lobby') return;
    cdLeft = 0;
    const crew = (p.p || [])
      .filter(o => o && p.ids.includes(o.id))
      .slice(0, MAX)
      .map(o => ({ id: String(o.id), name: cleanName(o.n) || 'Crew', c: (o.c | 0) % 4 }));
    api.set({ s: 'flight' });
    h.start?.({ seed: p.seed | 0, crew, hostId: p.f });
  }

  api.backToLobby = () => { if (me) api.set({ s: 'lobby' }); };
  api.canStart = () => api.isHost() && lobbyMembers().length >= 1 && members.every(m => m.s === 'lobby');
  return api;
}
