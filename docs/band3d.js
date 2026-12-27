// Interactive 3D model of the bands. Shapes and positions come from cad/web.py (straight from the CAD and placement files).
import * as THREE from 'three';

const load = {};
export function getModel(name, progress) {
  return load[name] ||= (async () => {
    const head = await (await fetch(`models/${name}.json`)).json();
    const res = await fetch(`models/${name}.bin`), total = head.parts.reduce((s, p) => Math.max(s, p.i + p.n * (p.wide ? 4 : 2)), 0);
    if (!res.ok) throw new Error('model ' + res.status);
    const buf = new Uint8Array(total + 8); let at = 0; const r = res.body.getReader();
    for (;;) { const { done, value } = await r.read(); if (done) break; buf.set(value, at); at += value.length; progress?.(at / total); }
    return { name, head, buf: buf.buffer };
  })();
}

const COLORS = {
  air: { shell: '#33363b', shell2: '#26282c' },
  standard: { shell: '#33363b', shell2: '#26282c' }
};
function studio(renderer) {                         // soft room, big light above, tall strip on the left, narrow light behind
  const s = new THREE.Scene(), add = (w, h, p, v) => { const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshBasicMaterial({ color: new THREE.Color(v, v, v), side: 2 })); m.position.set(...p); m.lookAt(0, 0, 0); s.add(m); };
  s.background = new THREE.Color(.42, .42, .43); add(9, 9, [0, 0, 7], 5.5); add(3, 7, [-8, -4, 2], 7); add(1.6, 7, [7, 6, 3], 9); add(14, 14, [0, 0, -8], .55);
  const g = new THREE.PMREMGenerator(renderer), t = g.fromScene(s, .03).texture; g.dispose(); return t;
}

// how far each layer travels, in mm, when the band is fully taken apart
export const APART = {
  air: { 'plates-top': 37, 'shell-top': 27, battery: 16.5, motor: 11.5, 'parts-battery': 6, board: 0, 'parts-skin': -6, 'shell-bottom': -17, slug: -22, 'plates-skin': -26 },
  standard: { 'plates-top': 58, 'shell-top': 44, battery: 27, motor: 17, 'parts-battery': 8, board: 0, 'parts-skin': -8, ring: -16, 'shell-bottom': -22, window: -29, 'plates-skin': -36, screws: -44 }
};

export class Stage {
  constructor(canvas, { labels, onpick } = {}) {
    this.c = canvas; this.labels = labels; this.onpick = onpick;
    this.r = new THREE.WebGLRenderer({ canvas, antialias: true, alpha: true, powerPreference: 'high-performance' });
    this.r.toneMapping = THREE.NeutralToneMapping; this.r.toneMappingExposure = 1; this.r.shadowMap.enabled = true; this.r.shadowMap.type = THREE.PCFSoftShadowMap; this.r.localClippingEnabled = true;
    this.s = new THREE.Scene(); this.s.environment = studio(this.r); this.s.environmentIntensity = .62;
    this.cam = new THREE.PerspectiveCamera(24, 1, 5, 900); this.cam.up.set(0, 0, 1);
    const l = this.sun = new THREE.DirectionalLight('#fff6e8', 1.7); l.castShadow = true; l.shadow.mapSize.set(2048, 2048); Object.assign(l.shadow.camera, { left: -48, right: 48, top: 70, bottom: -70, near: 10, far: 330 }); l.shadow.bias = -.0006; l.shadow.normalBias = .06; l.shadow.radius = 5;
    l.position.set(-50, -60, 130); this.s.add(l, l.target);
    this.clip = new THREE.Plane(new THREE.Vector3(0, 1, 0), 100);
    // state: where things are now, and where they should go
    this.now = { yaw: -.9, pitch: .5, dist: 190, x: 0, y: 0, z: 0, sx: 0, sy: 0, cut: 100 }; this.to = { ...this.now }; this.off = {}; this.offTo = {}; this.dyaw = 0; this.dpitch = 0; this.tags = []; this.dirty = true;
    this.size = new ResizeObserver(() => this.resize()); this.size.observe(canvas); this.drag(); this.on = false;
    new IntersectionObserver(e => { this.on = e[0].isIntersecting; if (this.on) this.run(); }).observe(canvas);
  }
  resize() { const w = this.c.clientWidth, h = this.c.clientHeight; if (!w || !h) return; this.r.setPixelRatio(Math.min(devicePixelRatio, 2)); this.r.setSize(w, h, false); this.w = w; this.h = h; this.cam.aspect = w / h; this.dirty = true; }
  async use(name, progress) {
    const m = await getModel(name, progress), S = m.head.scale; if (this.g) this.s.remove(this.g);
    const tl = new THREE.TextureLoader(), art = f => { const t = tl.load(`models/${name}-${f}.jpg`, () => this.dirty = true); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 8; return t; };
    const C = COLORS[name], M = (color, roughness, metalness = 0, o = {}) => new THREE.MeshPhysicalMaterial({ color, roughness, metalness, clippingPlanes: [this.clip], ...o });
    const mats = {
      shell: M(C.shell, .42, 0, { clearcoat: .15, clearcoatRoughness: .5 }), shell2: M(C.shell2 || C.shell, .5),
      steel: M('#d5d8db', .24, 1), metal: M('#dadcdd', .3, 1), copper: M('#dda06a', .25, 1), motor: M('#c3c6ca', .32, 1), cell: M('#b9c0c8', .38, .55), chip: M('#1d1f23', .42), shield: name === 'air' ? M('#24262b', .4) : M('#c9ccd0', .3, 1), black: M('#17181a', .5), ceramic: M('#b99a74', .55), coil: M('#4b4e55', .5),
      sensor: M('#2b1c2c', .08, 0, { clearcoat: 1 }), led: M('#7dffa0', .3, 0, { emissive: '#12d850', emissiveIntensity: 0 }), status: M('#f2efe4', .35), clear: M('#cfe6f2', .06, 0, { transparent: true, opacity: .38, depthWrite: false }), rubber: M('#c2410c', .7), edge: M('#0c4a30', .6),
      'art-battery': M('#ffffff', .4, .1, { map: art('battery') }), 'art-skin': M('#ffffff', .4, .1, { map: art('skin') })
    };
    this.mats = mats; this.name = name; this.parts = []; this.g = new THREE.Group(); this.by = {};
    for (const p of m.head.parts) {
      const g = new THREE.BufferGeometry(); const I = p.wide ? Uint32Array : Uint16Array;
      const pos = new Float32Array(p.v * 3), src = new Int16Array(m.buf, p.p, p.v * 4); for (let k = 0; k < p.v; k++) for (let a = 0; a < 3; a++) pos[k * 3 + a] = src[k * 4 + a] / S;
      g.setAttribute('position', new THREE.BufferAttribute(pos, 3)); g.setAttribute('normal', new THREE.BufferAttribute(new Int8Array(m.buf, p.nr, p.v * 4), 4, true)); g.setIndex(new THREE.BufferAttribute(new I(m.buf, p.i, p.n), 1));
      if (p.uv !== undefined) { const u = new Float32Array(p.v * 2), q = new Int16Array(m.buf, p.uv, p.v * 2); for (let k = 0; k < p.v * 2; k++) u[k] = q[k] / 200; g.setAttribute('uv', new THREE.BufferAttribute(u, 2)); }
      p.groups.forEach((q, i) => g.addGroup(q[0], q[1], i)); g.computeBoundingSphere();
      const own = p.groups.map(q => mats[q[2]]), o = new THREE.Mesh(g, own); o.castShadow = !own.includes(mats.clear); o.receiveShadow = true; o.userData = p; p.mid = p.lo.map((v, i) => (v + p.hi[i]) / 2); this.g.add(o); this.parts.push(o);
      // seen only when sliced: the inside of each body in one flat colour, so the cut face looks solid
      const f = own[0]; o.cap = new THREE.Mesh(g, new THREE.MeshBasicMaterial({ color: p.id === 'board' ? '#1c7a50' : f === mats.shell || f === mats.shell2 ? '#6a6e76' : f === mats.chip || f === mats.shield || f === mats.sensor ? '#555b66' : f.color, side: THREE.BackSide, clippingPlanes: [this.clip], toneMapped: false })); o.cap.visible = false; o.add(o.cap); this.by[p.id] = o;
    }
    // thin lines from every lifted component down to its own place on the board
    this.small = this.parts.filter(o => o.userData.side); const lg = new THREE.BufferGeometry(); lg.setAttribute('position', new THREE.BufferAttribute(new Float32Array(this.small.length * 6), 3)); this.lines = new THREE.LineSegments(lg, new THREE.LineBasicMaterial({ color: '#14213d', transparent: true, opacity: 0 })); this.lines.frustumCulled = false; this.g.add(this.lines);
    const b = this.by.board.userData; this.top = b.hi[2]; this.bot = b.lo[2]; this.s.add(this.g); this.size && this.resize(); for (const k in APART[name]) { this.off[k] ??= 0; this.offTo[k] ??= 0; } this.dirty = true; return m.head.parts;
  }
  apart(t, only) {                                   // t: 0 together .. 1 fully apart, or a table of layer -> 0..1
    for (const k in APART[this.name]) this.offTo[k] = APART[this.name][k] * (typeof t === 'number' ? t : t[k] ?? t.rest ?? 0); this.dirty = true;
  }
  look(o) { Object.assign(this.to, o); this.dirty = true; }
  snap() { Object.assign(this.now, this.to); Object.assign(this.off, this.offTo); this.dirty = true; }
  select(id) {
    this.sel = id; const hot = this.by[id]; if (this.selBox) { this.g.remove(this.selBox); this.selBox = null; }
    for (const o of this.parts) o.material = o.userData.groups.map(q => this.mats[q[2]]);
    if (hot) { const h = new THREE.MeshPhysicalMaterial({ color: '#ff3d00', roughness: .4, emissive: '#ff3d00', emissiveIntensity: .35 }); hot.material = hot.userData.groups.map(() => h); }
    this.dirty = true;
  }
  drag() {
    let p = null, moved = 0; const c = this.c; c.style.touchAction = 'pan-y'; const ray = new THREE.Raycaster();
    const hit = e => { if (!this.g) return null; const b = c.getBoundingClientRect(); ray.setFromCamera(new THREE.Vector2((e.clientX - b.left) / b.width * 2 - 1, 1 - (e.clientY - b.top) / b.height * 2), this.cam); return ray.intersectObjects(this.parts.filter(o => o.visible), false).find(h => h.point.y >= -this.clip.constant)?.object.userData; };
    c.addEventListener('pointerdown', e => { p = [e.clientX, e.clientY]; moved = 0; try { c.setPointerCapture(e.pointerId); } catch {} });
    c.addEventListener('pointermove', e => { if (!p) return; const dx = e.clientX - p[0], dy = e.clientY - p[1]; moved += Math.abs(dx) + Math.abs(dy); p = [e.clientX, e.clientY]; this.dyaw -= dx * .008; this.dpitch = Math.max(-2.6, Math.min(2.6, this.dpitch + dy * .006)); this.dirty = true; });
    c.addEventListener('pointerup', e => { if (p && moved < 6 && this.onpick) this.onpick(hit(e)); p = null; }); c.addEventListener('pointercancel', () => p = null);
  }
  run() { if (this.going) return; this.going = true; let last = performance.now(); const f = t => { if (!this.on) { this.going = false; return; } requestAnimationFrame(f); const dt = Math.min(.05, (t - last) / 1000); last = t; this.frame(dt); }; requestAnimationFrame(f); }
  frame(dt) {
    if (!this.g || !this.w) return; const k = this.still ? 1 : 1 - Math.exp(-dt * 6); let mv = 0; const go = (a, b) => { for (const q in b) { const d = b[q] - (a[q] ?? b[q]); a[q] = (a[q] ?? b[q]) + d * k; mv = Math.max(mv, Math.abs(d)); } };
    go(this.now, this.to); go(this.off, this.offTo); if (this.spin && !this.still) { this.dyaw += dt * this.spin; mv = 1; } if (this.pulse) mv = 1; if (mv < 1e-3 && !this.dirty) return; this.dirty = false;
    const n = this.now, tm = performance.now() / 1000; this.clip.constant = n.cut; const cut = n.cut < 50;
    for (const o of this.parts) { const p = o.userData; let z = this.off[p.layer] ?? 0; if (p.side) z *= 1 + .55 * (p.hi[2] - p.lo[2] - .5); o.position.z = z; o.cap.visible = cut; o.visible = !this.hide?.has(p.layer); }
    this.mats.led.emissiveIntensity = this.pulse && !this.still ? 1.2 + 1.2 * Math.max(0, Math.sin(tm * 5)) : this.pulse ? 1.8 : .5;
    const a = this.lines.geometry.attributes.position, up = Math.abs(this.off['parts-battery'] ?? 0); this.small.forEach((o, i) => { const p = o.userData, b = p.side === 'battery', e = (b ? p.lo[2] : p.hi[2]) + o.position.z, w = (b ? this.top : this.bot) + (this.off.board ?? 0); a.setXYZ(i * 2, p.mid[0], p.mid[1], e); a.setXYZ(i * 2 + 1, p.mid[0], p.mid[1], w); }); a.needsUpdate = true; this.lines.material.opacity = Math.min(.5, up / 8); this.lines.visible = up > .15;
    const yaw = n.yaw + this.dyaw, pit = n.pitch + this.dpitch, cp = Math.cos(pit); this.cam.position.set(n.x + n.dist * cp * Math.cos(yaw), n.y + n.dist * cp * Math.sin(yaw), n.z + n.dist * Math.sin(pit)); this.cam.up.set(0, 0, cp < 0 ? -1 : 1); if (Math.abs(cp) < .03) this.cam.up.set(-Math.cos(yaw), -Math.sin(yaw), 0); this.cam.lookAt(n.x, n.y, n.z);
    this.cam.setViewOffset(this.w, this.h, -n.sx * this.w, -n.sy * this.h, this.w, this.h); const flip = pit < -.15; this.sun.position.set(-50, -60, flip ? -110 : 130);
    this.r.render(this.s, this.cam); this.place();
  }
  setTags(list) {                                    // [[id, text], ...]; the tags sit beside the part, joined by a line
    if (!this.labels) return; this.labels.textContent = ''; const NS = 'http://www.w3.org/2000/svg', svg = document.createElementNS(NS, 'svg'); this.labels.append(svg);
    this.tags = list.filter(t => this.by?.[t[0]]).map(([id, text, side]) => { const e = document.createElement('span'); e.textContent = text; const l = document.createElementNS(NS, 'path'), d = document.createElementNS(NS, 'circle'); d.setAttribute('r', 3); svg.append(l, d); this.labels.append(e); return { o: this.by[id], e, l, d, side }; }); this.dirty = true;
  }
  place() {
    if (!this.tags.length) return; const v = new THREE.Vector3(), cx = this.w * (.5 + this.now.sx), narrow = this.w < 760, L = [], R = [];
    for (const t of this.tags) { const p = t.o.userData; v.set(p.mid[0], p.mid[1], (this.now.pitch + this.dpitch < 0 ? p.lo[2] : p.hi[2]) + t.o.position.z).project(this.cam); t.x = (v.x + 1) / 2 * this.w; t.y = (1 - v.y) / 2 * this.h; (t.x < cx ? L : R).push(t); }
    const max = Math.ceil(this.tags.length / 2); for (const [a, b] of [[L, R], [R, L]]) while (a.length > max) { a.sort((p, q) => Math.abs(p.x - cx) - Math.abs(q.x - cx)); b.push(a.shift()); }
    const half = Math.min(this.w * (narrow ? .47 : .215), narrow ? 999 : 360);
    for (const [a, sg] of [[L, -1], [R, 1]]) { a.sort((p, q) => p.y - q.y); const gap = narrow ? 30 : 38, lo = 70, hi = this.h * (narrow ? .56 : .94); let y = lo; for (const t of a) { t.ty = y = Math.max(t.y, y); y += gap; } let end = hi; for (const t of a.slice().reverse()) { t.ty = Math.min(t.ty, end); end = t.ty - gap; }
      for (const t of a) { const x = cx + sg * half, w = t.e.offsetWidth, ex = sg < 0 ? Math.max(8, x - w) : Math.min(this.w - w - 8, x); t.e.style.transform = `translate(${ex}px,${t.ty - 14}px)`; const ax = sg < 0 ? ex + w : ex; t.l.setAttribute('d', `M${ax} ${t.ty}L${ax - sg * 14} ${t.ty}L${t.x} ${t.y}`); t.d.setAttribute('cx', t.x); t.d.setAttribute('cy', t.y); } }
  }
}
