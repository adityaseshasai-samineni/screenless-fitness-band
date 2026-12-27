const $ = s => document.querySelector(s), REPO = 'https://github.com/adityaseshasai-samineni/screenless-fitness-band/', FILE = REPO + 'blob/main/';
const calm = matchMedia('(prefers-reduced-motion: reduce)').matches, narrow = () => innerWidth <= 860;

// drawings and links
const SHEETS = [['air-exploded', 'Air: every layer'], ['air-charging', 'Air: charging'], ['air-case-sizes', 'Air: sizes and metal plates'], ['air-board-battery-side', 'Air: parts on the battery side'], ['air-board-skin-side', 'Air: parts on the skin side'], ['standard-exploded', 'Standard: every layer'], ['standard-charging', 'Standard: charging'], ['standard-case-sizes', 'Standard: sizes'], ['standard-metal-parts', 'Standard: metal parts'], ['standard-board-battery-side', 'Standard: parts on the battery side'], ['standard-board-skin-side', 'Standard: parts on the skin side']];
const mk = (t, a = {}, ...k) => { const e = document.createElement(t); Object.assign(e, a); e.append(...k); return e; };
$('#sheets').append(...SHEETS.map(([f, t]) => mk('a', { href: `${FILE}cad/${f}.png` }, mk('img', { src: `img/${f}.webp`, alt: '', loading: 'lazy' }), t)));
$('#links').append(...[['make_it_real.md', 'Every component', 'The full shopping and making list'], ['ASSEMBLY.md', 'Putting it together', 'Step by step, for a first-timer'], ['standard/quote', 'Board factory files', 'Gerbers, parts and positions, ready to quote'], ['case/print', 'Cases to print', 'STL and STEP files for both bands'], ['cad', '3D assemblies and drawings', 'STEP files, metal parts, PDFs'], ['firmware', 'Firmware', 'Source code. It has never run on a real chip']].map(([f, t, d]) => mk('li', {}, mk('a', { href: (f.endsWith('.md') ? FILE : REPO + 'tree/main/') + f }, mk('b', { textContent: t }), d))));

// schematics: one sheet at a time; click or the button zooms, dragging moves it
{
  const LEAF = [['1-overview', 'Overview', '', 'The six other sheets, and the supply voltages they share.'], ['2-power', 'Power', '-power', 'Charging contacts, battery, and the nPM1300 chip that charges it and makes the supply voltages.'],
    ['3-mcu', 'Processor', '-mcu', { air: 'The nRF54L15 processor and Bluetooth module, with its programming pads.', standard: 'The nRF52840 processor and Bluetooth module, with its programming pads.' }],
    ['4-optical', 'Light and ECG', '-optical', 'The ADPD4101 sensor chip, two LED packages, four light sensors and the three ECG contacts.'], ['5-sensors', 'Motion, temperature', '-sensors', 'The BMI270 motion sensor and the TMP117 temperature sensor.'],
    ['6-memory', 'Memory', '-memory', { air: 'The W25Q64JW, 8 MB, for recordings.', standard: 'The W25Q128JW, 16 MB, for recordings.' }], ['7-ui', 'Light and motor', '-ui', { air: 'The status light, the vibration motor and its switch.', standard: 'The status light, the vibration motor and the dock reset.' }]];
  let who = 'air', leaf = 1; const paper = $('#paper'), img = $('#wire'), big = (on, x = .5, y = .5) => { paper.classList.toggle('big', on); $('#w-zoom').setAttribute('aria-pressed', on); $('#w-zoom').textContent = on ? 'Zoom out' : 'Zoom in'; paper.scrollTo(x * img.offsetWidth - paper.clientWidth / 2, y * img.offsetHeight - paper.clientHeight / 2); };
  const show = () => { const [f, name, tail, say] = LEAF[leaf], d = `${FILE}${who}/`, title = who === 'air' ? 'Air' : 'Standard'; img.src = `img/schematic-${who}-${f}.webp`; img.alt = `${title} schematic: ${name}`;
    for (const k of ['air', 'standard']) $('#w-' + k).setAttribute('aria-pressed', k === who); [...$('#leaf').children].forEach((b, i) => b.setAttribute('aria-pressed', i === leaf));
    $('#wnote').replaceChildren(mk('p', { textContent: say[who] || say }), mk('a', { href: `${d}images/schematic/${who === 'air' ? 'air' : 'band'}${tail}.svg` }, 'This sheet, full size'), mk('a', { href: d + 'schematic.pdf' }, 'All seven sheets, PDF'), mk('a', { href: REPO + 'tree/main/' + who }, 'KiCad files')); };
  $('#leaf').append(...LEAF.map(([, n], i) => mk('button', { textContent: n, onclick: () => { leaf = i; big(false); show(); } })));
  for (const k of ['air', 'standard']) $('#w-' + k).onclick = () => { who = k; show(); };
  $('#w-zoom').onclick = () => big(!paper.classList.contains('big')); let grab = null;
  paper.onpointerdown = e => { grab = { x: e.clientX, y: e.clientY, l: paper.scrollLeft, t: paper.scrollTop, moved: false }; };
  paper.onpointermove = e => { if (!grab || e.pointerType !== 'mouse' || !e.buttons) return; const x = e.clientX - grab.x, y = e.clientY - grab.y; if (Math.hypot(x, y) > 4) grab.moved = true; paper.scrollLeft = grab.l - x; paper.scrollTop = grab.t - y; };
  img.ondragstart = () => false; img.onclick = e => { if (grab?.moved) return; const b = img.getBoundingClientRect(); big(!paper.classList.contains('big'), (e.clientX - b.x) / b.width, (e.clientY - b.y) / b.height); }; show();
}

const say = p => { $('#wait').textContent = p < 1 ? `Loading the 3D model, ${Math.round(p * 100)}%` : ''; };
const quit = e => { console.error(e); $('#wait').textContent = 'The 3D model could not load here. The drawings below show the same thing.';
  $('#explore .tools')?.remove(); $('#explore .lab')?.replaceWith(mk('p', { textContent: 'The model needs 3D graphics, which this browser does not offer. This drawing names every layer.' }), mk('a', { href: `${FILE}cad/air-exploded.png` }, mk('img', { className: 'wide', src: 'img/air-exploded.webp', alt: 'The Air taken apart, with every layer named' }))); };

(async () => {
  const { Stage, APART } = await import('./band3d.js?v=428dd2ea');
  // ---- the story: one scene per section; scrolling moves between them
  const D = Math.PI / 180, A = (x, all = {}) => ({ ...all, ...x });
  const SCENES = [
    { apart: 0, yaw: -50, pitch: 28, dist: 118, z: 4, tags: [] },
    { apart: 0, yaw: -55, pitch: 34, dist: 108, z: 4, tags: [['plate E2', 'Finger contact'], ['plate RST', 'Reset'], ['plate VBUS', 'Charge +'], ['plate GND', 'Charge −']] },
    { apart: { 'plates-top': 1, 'shell-top': 1, battery: .8, motor: .85 }, yaw: -62, pitch: 22, dist: 172, z: 20, tags: [['shell_top', 'Top shell'], ['battery', 'Battery space'], ['motor', 'Vibration motor'], ['board', 'Circuit board']] },
    { apart: { 'plates-top': 2.6, 'shell-top': 2.6, battery: 3.4, motor: 4.4, 'parts-battery': 1.15 }, yaw: -72, pitch: 47, dist: 118, z: 5, tags: [['U3', 'Light and ECG chip'], ['U2', 'Charger and power'], ['U7', 'Memory'], ['LED1', 'Status light'], ['U4', 'LED power'], ['Q1', 'Motor switch']] },
    { apart: { 'plates-top': 6, 'shell-top': 6, battery: 10, motor: 14, 'parts-skin': 1.15, 'shell-bottom': 9, slug: 9, 'plates-skin': 9 }, yaw: -72, pitch: -57, dist: 118, z: -2, pulse: 1, tags: [['U1', 'Processor and Bluetooth'], ['D1', 'Green, red, infrared LEDs'], ['PD1', 'Light sensor'], ['PD4', 'Light sensor'], ['U5', 'Temperature'], ['U6', 'Motion']] },
    { apart: 1, yaw: -58, pitch: 17, dist: 226, z: 11.5, tags: [['plate E2', 'Finger contact'], ['plate GND', 'Charging plates'], ['shell_top', 'Top shell'], ['battery', 'Battery space'], ['motor', 'Motor'], ['U7', '38 parts, battery side'], ['board', 'Board'], ['U1', '45 parts, skin side'], ['shell_bottom', 'Bottom shell'], ['temp rod', 'Temperature rod'], ['plate E1', 'Skin contact'], ['plate E3', 'Skin contact']] },
    { apart: 0, yaw: -40, pitch: 26, dist: 118, z: 4, tags: [] }];
  const s1 = new Stage($('#c1'), { labels: $('#t1') }); s1.still = calm; const T = $('#story'), secs = [...T.querySelectorAll(':scope>section')]; let at = -1;
  await s1.use('air', say); say(1);
  const mix = (a, b, t) => a + (b - a) * t, ap = (s, k) => typeof s.apart === 'number' ? s.apart : s.apart[k] ?? 0;
  const scroll = () => {
    const mid = innerHeight / 2; let f = 0; secs.forEach((e, i) => { const b = e.getBoundingClientRect(), c = b.top + (narrow() ? b.height * .75 : b.height / 2), n = secs[i + 1]?.getBoundingClientRect(); if (c <= mid || i === 0) { const d = n ? n.top + (narrow() ? n.height * .75 : n.height / 2) : c + 1; f = i + Math.min(1, Math.max(0, (mid - c) / (d - c))); } }); f = Math.min(f, SCENES.length - 1);
    const i = Math.min(Math.floor(f), SCENES.length - 2), u = f - i, t = Math.min(1, Math.max(0, (u - .18) / .64)), e = t * t * (3 - 2 * t), a = SCENES[i], b = SCENES[i + 1], w = innerWidth, h = innerHeight;
    const fit = narrow() ? Math.max(1, 1.12 * h / w * .62) : Math.max(1, 1.45 / (w / h)), sx = narrow() ? 0 : .19, sy = narrow() ? -.17 : 0;
    s1.look({ yaw: mix(a.yaw, b.yaw, e) * D, pitch: mix(a.pitch, b.pitch, e) * D, dist: mix(a.dist, b.dist, e) * fit, z: mix(a.z, b.z, e), sx, sy });
    s1.apart(Object.fromEntries(Object.keys(APART.air).map(k => [k, mix(ap(a, k), ap(b, k), e)]))); s1.dirty = true;
    const n = Math.round(f); if (n !== at) { at = n; s1.setTags(narrow() ? SCENES[n].tags.slice(0, 6) : SCENES[n].tags); s1.pulse = SCENES[n].pulse; }
    $('#t1').style.opacity = Math.abs(f - n) < .22 ? 1 : 0;
  };
  $('#t1').style.transition = 'opacity .25s'; addEventListener('scroll', scroll, { passive: true }); addEventListener('resize', () => { at = -1; scroll(); }); scroll(); s1.snap(); $('.stage').classList.add('ready'); window.s1 = s1;

  // ---- the part finder
  let s2, list = [], cur = null, zoom = 1, view = 'angle'; const VIEWS = { angle: [-62, 24], top: [-90, 89.9], skin: [-90, -89.9], side: [-90, 0], end: [0, 0] };
  const aim = () => { const t = $('#apart').value / 100, big = s2.name === 'air' ? 1 : 1.35, o = cur && s2.by[cur], w = s2.w / s2.h, V = VIEWS[view], flat = Math.abs(V[1]) > 80; const tall = (flat ? 34 : 30 + 66 * t * (s2.name === 'air' ? 1 : 1.25)); let dist = Math.max(tall, 44 / w) * 2.35 * big;
    if (o && o.userData.side) dist = Math.min(dist, 92); s2.look({ yaw: V[0] * D, pitch: V[1] * D, dist: dist / zoom, x: o?.userData.side ? o.userData.mid[0] : 0, y: o?.userData.side ? o.userData.mid[1] : 0, z: o ? o.userData.mid[2] + (s2.offTo[o.userData.layer] ?? 0) : 4 + t * 5, sx: 0, sy: -.03 }); };
  const go = v => { view = v; s2.dyaw = s2.dpitch = 0; document.querySelectorAll('[data-v]').forEach(b => b.setAttribute('aria-pressed', b.dataset.v === v)); aim(); };
  const card = p => { const c = $('#card'); c.textContent = ''; if (!p) { c.append(mk('b', { textContent: 'Pick a part' }), mk('span', { textContent: 'Tap one in the model or the list. The lines lead from each part to its place on the board.' })); return; }
    c.append(mk('b', { textContent: p.side ? `${p.id}: ${p.name}` : p.name }), mk('span', { textContent: p.spec })); if (p.side) { const [x, y] = p.at, s = v => (v < 0 ? '−' : '') + Math.abs(v).toFixed(2); c.append(mk('span', { textContent: `On the ${p.side} side, ${p.pkg.replace('_', ' ')} package` }), mk('span', { textContent: `${s(x)} mm along the band and ${s(y)} mm across, from the middle` })); } };
  const pick = (p, scrollTo) => { cur = p?.id ?? null; s2.hide = p?.side ? new Set(p.side === 'skin' ? ['shell-bottom', 'slug', 'plates-skin', 'ring', 'window', 'screws'] : ['shell-top', 'plates-top', 'battery', 'motor']) : null; s2.select(cur); card(p); let hit; document.querySelectorAll('#parts button').forEach(b => { const on = b.dataset.id === cur; b.setAttribute('aria-current', on); if (on) hit = b; }); if (hit && scrollTo) $('#parts').scrollTop = hit.offsetTop - $('#parts').offsetTop - 80;
    if (p?.side && +$('#apart').value < 25) { $('#apart').value = 62; s2.apart(.62); } if (p?.side && (view === 'angle' || view === 'top' || view === 'skin')) go(view === 'angle' ? 'angle' : p.side === 'skin' ? 'skin' : 'top'); if (p?.side === 'skin' && view === 'angle') { s2.dpitch = -.95; } aim(); };
  const fill = () => { const q = $('#find').value.trim().toLowerCase(), f = list.filter(p => !q || `${p.id} ${p.name} ${p.spec} ${p.side || ''}`.toLowerCase().includes(q)); $('#parts').replaceChildren(...f.map(p => { const b = mk('button', { onclick: () => pick(p) }, mk('i', { textContent: p.side ? p.id : 'Case' }), mk('span', { textContent: p.name + (/^(Capacitor|Resistor|Coil)$/.test(p.name) ? ', ' + p.spec : '') })); b.dataset.id = p.id; b.setAttribute('aria-current', p.id === cur); return mk('li', {}, b); })); if (!f.length) $('#parts').append(mk('li', { textContent: 'No part matches. Try “sensor” or “C12”.' })); };
  const band = async n => { cur = null; if (s2) s2.hide = null; for (const k of ['air', 'standard']) $('#b-' + k).setAttribute('aria-pressed', k === n); const all = await s2.use(n); s2.off = {}; list = all.slice().sort((a, b) => !!b.side - !!a.side || (/^(C|R)\d/.test(a.id) - /^(C|R)\d/.test(b.id))); fill(); card(); s2.apart($('#apart').value / 100); go('angle'); };
  const start = async () => { s2 = new Stage($('#c2'), { onpick: p => pick(p, true) }); s2.still = calm; window.s2 = s2; s2.resize(); await band('air'); s2.snap();
    $('#b-air').onclick = () => band('air'); $('#b-standard').onclick = () => band('standard'); $('#apart').oninput = e => { s2.apart(e.target.value / 100); aim(); }; $('#cut').oninput = e => { const h = s2.name === 'air' ? 9 : 14, v = +e.target.value; s2.now.cut = s2.to.cut = v ? h - v / 100 * 2 * h : 100; s2.dirty = true; }; $('#find').oninput = fill;
    document.querySelectorAll('[data-v]').forEach(b => b.onclick = () => go(b.dataset.v)); document.querySelectorAll('[data-z]').forEach(b => b.onclick = () => { zoom = Math.min(4, Math.max(.5, zoom * (b.dataset.z > 0 ? 1.3 : 1 / 1.3))); aim(); }); };
  new IntersectionObserver((e, o) => { if (e[0].isIntersecting) { o.disconnect(); start().catch(quit); } }, { rootMargin: '600px' }).observe($('#c2'));
})().catch(quit);
