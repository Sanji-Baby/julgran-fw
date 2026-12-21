// gran.js: the tree on the web page. Same LED positions as include/pixel_map.h and the same
// effects as src/effects.cpp, drawn on a canvas. The button follows src/button.cpp + config.h.
// A new effect in the firmware: add it to EFFECTS below, and it gets a button on the page.
// The board outline is drawn by hand around the LEDs; it is not taken from the Gerbers.

// 0.1 mm from the lower left corner of the board, y upwards
const X = [361,492,575,681,741,806,808,965,1011,854,804,851,1007,938,890,865,801,737,835,697,770,835,901,861,811,750,687,632,650,563,488,426,363,286,257,194,221,251,348,481,320,355,412,469,522,577,700,569,521,473,411,423,479,542,600,665,712,788,836,756,794,598,501,556,554,595,626,651,633,634,916,892,928,977,965,780,767,718,697,734,391,428,411,365,349,542,585,618,594,544,706,750,790,773,719,553,536,488,474,515,533];
const Y = [409,470,538,501,440,459,397,342,545,562,595,625,781,735,787,749,772,817,840,863,930,986,1046,1072,1036,999,979,939,702,697,621,584,557,553,479,452,575,622,674,811,842,890,915,954,1007,1012,1045,1063,1109,1049,1005,1126,1137,1159,1193,1229,1254,1224,1255,1289,1321,1272,1349,1370,1434,1402,1440,1482,1516,1693,567,519,483,506,557,622,671,675,630,594,719,749,794,791,747,847,828,865,909,897,1089,1059,1091,1139,1139,1214,1263,1261,1214,1185,169];
const Y8 = [58,66,76,70,62,65,56,48,77,79,84,88,110,103,111,105,109,115,118,121,131,139,147,151,146,141,138,132,99,98,87,82,78,78,67,64,81,87,95,114,118,125,129,134,142,142,147,149,156,148,141,158,160,163,168,173,176,172,176,181,186,179,190,193,202,197,203,208,213,238,80,73,68,71,78,87,94,95,89,84,101,105,112,111,105,119,116,122,128,126,153,149,153,160,160,171,178,177,171,167,24]; // PIXEL_Y, 0..255
const KIND = "21200200200120200010222000002100001202212000022021200000012001001000243333333333333333333333333333335"; // 0 garland, 1 big ball, 2 solo ball, 3 star, 4 top star, 5 status
const GARLANDS = [[62,63,65,66,67], [51,52,53,54,55,56,59,60], [23,24,25,26,27], [41,42,43,44,47], [13,15,16,17,19], [30,31,32,33,36], [9,10], [3,4,6,7]];
const STARS = [[74,73,72,71,70], [76,75,79,78,77], [82,81,80,84,83], [88,87,86,85,89], [93,92,91,90,94], [96,95,99,98,97]];
const TOP = 69, STATUS = 100, N = 100;

// ---- colour helpers (FastLED look-alikes) ----
const WARM = [255, 147, 41], GOLD = [255, 170, 0], COOL = [170, 200, 255], WHITE = [255, 255, 255];
const RED = [255, 0, 0], GREEN = [0, 255, 0], BLUE = [0, 0, 255], BLACK = [0, 0, 0], PALE = [255, 230, 150];
const BALLS = [RED, GOLD, [0, 128, 0], BLUE, [200, 0, 160]];
const rnd = (n) => Math.floor(Math.random() * n);
const dim = (c, v) => c.map((a) => (a * v) / 255);
const mix = (a, b, v) => a.map((p, i) => p + ((b[i] - p) * v) / 255);
const sin8 = (v) => 127.5 + 127.5 * Math.sin((v / 128) * Math.PI);
const HUES = [[255, 0, 0], [171, 85, 0], [171, 170, 0], [0, 255, 0], [0, 171, 85], [0, 0, 255], [85, 0, 171], [171, 0, 85]];
function hsv(h, s) { // hsv2rgb_rainbow at full value
  h = ((h % 256) + 256) % 256 / 32;
  const i = Math.floor(h), c = mix(HUES[i], HUES[(i + 1) % 8], (h - i) * 255), d = (255 - s) ** 2 / 255;
  return c.map((a) => (a * (255 - d)) / 255 + d);
}

// ---- effects: render(t, dt) fills led[], t = effect clock in ms ----
const led = Array.from({ length: 101 }, () => BLACK);
const phase = Array.from({ length: N }, () => rnd(256));
const spark = new Float32Array(N);
const glowAt = new Array(N).fill(-1);
const each = (fn) => { for (let i = 0; i < N; i++) led[i] = fn(i, KIND[i]); };

function twinkle(i, dt) { // quick flash on a star, about one every ten seconds per lamp
  if (!spark[i] && Math.random() < dt / 10500) spark[i] = 255;
  const v = spark[i];
  spark[i] = Math.max(0, v - dt);
  return v;
}

export const EFFECTS = [
  { name: "Klassisk", text: "Varma slingor, röda och gyllene kulor.", render(t, dt) {
    each((i, k) => k == 0 ? dim(WARM, 140 + (sin8(t / 12 + phase[i]) * 115) / 255)
      : k == 1 ? RED : k == 2 ? (phase[i] & 1 ? GOLD : RED)
      : k == 3 ? mix(dim(GOLD, 170), PALE, twinkle(i, dt)) : dim(WARM, 190 + sin8(t / 29) / 4));
  } },
  { name: "Färgglad", text: "Alla färger på en gång, och ljus som springer längs slingorna.", render(t) {
    each((i, k) => k == 1 || k == 2 ? BALLS[(phase[i] + Math.floor(t / 4000)) % 5] : BLACK);
    GARLANDS.forEach((g, n) => {
      const head = (Math.floor(t / 140) + n * 3) % (g.length + 3);
      g.forEach((p, k) => { const d = head - k; led[p] = d == 0 ? WHITE : d == 1 ? WARM : dim(WARM, 50); });
    });
    STARS.forEach((s, n) => {
      const pos = (Math.floor(t / 110) + n) % 5, c = hsv(n * 42 + t / 60, 220);
      s.forEach((p, k) => { led[p] = k == pos ? c : dim(c, 40); });
    });
    led[TOP] = hsv(t / 30, 160);
  } },
  { name: "Regnbåge", text: "En regnbåge som stiger genom granen.", render(t) { each((i) => hsv(Y8[i] - t / 16, 240)); } },
  { name: "Glitter", text: "Svagt varmt ljus med vita gnistor.", render(t, dt) {
    each((i) => {
      if (!spark[i] && Math.random() < dt / 1020) spark[i] = 255;
      const c = mix(dim(WARM, 45), WHITE, spark[i]);
      spark[i] = Math.max(0, spark[i] - dt * 0.62);
      return c;
    });
    led[TOP] = WHITE;
  } },
  { name: "Snöfall", text: "Kallvita stråk som faller genom grenarna.", render(t, dt) {
    each((i, k) => k == 3 ? mix(dim(COOL, 120), WHITE, twinkle(i, dt))
      : k == 4 ? WHITE : dim(COOL, Math.min(255, sin8(Y8[i] * 3 + t / 6) ** 2 / 255 + 12)));
  } },
  { name: "Stilla", text: "Några få lampor glöder upp och slocknar, en efter en.", render(t, dt) {
    let active = 0;
    each((i, k) => {
      if (k == 3) return mix(dim(GOLD, 60), PALE, twinkle(i, dt));
      if (k == 4) return dim(WARM, 200);
      const p = (t - glowAt[i]) / 4500;
      if (glowAt[i] < 0 || p >= 1 || p < 0) { glowAt[i] = -1; return BLACK; }
      active++;
      return dim(WARM, 255 * Math.min(1, Math.sin(p * Math.PI) * 1.25));
    });
    if (active < 13 && Math.random() < (dt * 13) / 4500) {
      const i = rnd(N);
      if (KIND[i] < 3 && glowAt[i] < 0) glowAt[i] = t;
    }
  } },
];

// ---- state, as in the firmware's settings ----
const LEVELS = [8, 16, 32, 64], GAIN = [0.5, 0.68, 0.85, 1];
const SHORT = 1000, GAP = 300, SETUP = 3000, RESET = 10000;
const s = { effect: 0, level: 1, showLevel: 0, setup: 0, reset: 0, downAt: 0, clickAt: 0, second: false };
let onChange = () => {};
let clock = 0, last = 0;

export const pick = (i) => { s.effect = i; s.setup = 0; onChange("effect", state()); poke(); };
const state = () => ({ effect: EFFECTS[s.effect], index: s.effect, level: s.level + 1, levels: LEVELS.length });

export function press() {
  if (s.reset) return;
  s.downAt = performance.now();
  s.second = s.clickAt > 0 && s.downAt - s.clickAt <= GAP;
  s.stage = 0;
  poke();
}
export function release(cancelled) {
  if (!s.downAt) return;
  const now = performance.now(), held = now - s.downAt;
  s.downAt = 0;
  if (cancelled) { s.clickAt = 0; onChange("effect", state()); }
  else if (held >= SETUP) { s.setup = now; s.clickAt = 0; onChange("setup", state()); }
  else if (held >= SHORT) { s.clickAt = 0; onChange("early", state()); }
  else if (s.second) {
    s.clickAt = 0;
    s.level = (s.level + 1) % LEVELS.length;
    s.showLevel = now;
    onChange("level", state());
  } else s.clickAt = now; // single or double? decided in tick() after GAP
  poke();
}
function tick(now) {
  if (s.clickAt && !s.downAt && now - s.clickAt > GAP) { s.clickAt = 0; pick((s.effect + 1) % EFFECTS.length); }
  if (s.downAt) {
    const held = now - s.downAt, stage = held < SHORT ? 0 : held < SETUP ? 1 : held < RESET ? 2 : 3;
    if (stage != s.stage) { s.stage = stage; if (stage) onChange("hold" + stage, state()); }
    if (stage == 3) { s.downAt = 0; s.reset = now; }
  }
  if (s.reset && now - s.reset > 2000) {
    Object.assign(s, { reset: 0, effect: 0, level: 1, setup: 0 });
    onChange("restarted", state());
  }
  if (s.setup && now - s.setup > 20000) s.setup = 0;
}

function frame(now, dt) {
  clock += dt;
  if (s.reset) led.fill(Math.floor((now - s.reset) / 250) % 2 ? BLACK : RED, 0, N);
  else if (now - s.showLevel < 800 && s.showLevel) led.fill(WARM, 0, N);
  else EFFECTS[s.effect].render(clock, dt);
  const held = s.downAt ? now - s.downAt : 0;
  if (held >= SHORT) { // the fill that shows how long the button has been held
    const red = held >= SETUP, p = red ? (held - SETUP) / (RESET - SETUP) : (held - SHORT) / (SETUP - SHORT);
    each((i) => Y8[i] <= 40 + 200 * p ? (red ? RED : BLUE) : red ? BLUE : BLACK);
  }
  led[STATUS] = s.reset ? led[0] : s.setup ? dim(BLUE, 40 + sin8(now / 8) * 0.84) : BLACK;
}

// ---- drawing ----
let cv, cx, board, topStar, S = 1, ox = 0, oy = 0, visible = true, raf = 0;
const calm = matchMedia("(prefers-reduced-motion: reduce)");
const px = (mm) => ox + mm * S, py = (mm) => oy - mm * S;
const SIZE = [6.5, 10, 8, 5, 17, 6]; // glow radius in mm by kind
const sprites = new Map();
// How a lamp looks to the eye: dim light seems brighter than its value, but keeps its hue.
const seen = (c) => { const m = Math.max(...c, 1); return c.map((v) => (v / m) * 255 * (m / 255) ** 0.55 * GAIN[s.level]); };

function sprite(c) { // one soft light, cached by colour
  const q = seen(c).map((v) => Math.round((v / 255) * 24)), key = q.join();
  if (!sprites.has(key)) {
    if (sprites.size > 900) sprites.clear();
    const m = document.createElement("canvas"), g = m.getContext("2d"), [r, gr, b] = q.map((v) => Math.round((v / 24) * 255));
    m.width = m.height = 64;
    const top = Math.max(r, gr, b), hot = [r, gr, b].map((v) => Math.round(v + (top - v) * 0.55));
    const a = g.createRadialGradient(32, 32, 0, 32, 32, 32);
    a.addColorStop(0, `rgb(${hot})`);
    a.addColorStop(0.13, `rgb(${hot})`);
    a.addColorStop(0.2, `rgba(${r},${gr},${b},.75)`);
    a.addColorStop(0.45, `rgba(${r},${gr},${b},.22)`);
    a.addColorStop(1, `rgba(${r},${gr},${b},0)`);
    g.fillStyle = a;
    g.fillRect(0, 0, 64, 64);
    sprites.set(key, m);
  }
  return sprites.get(key);
}

function starPath(p, x, y, R, r, turn = 0) {
  for (let i = 0; i < 10; i++) {
    const a = turn + (i * Math.PI) / 5, q = i % 2 ? r : R;
    p[i ? "lineTo" : "moveTo"](px(x + q * Math.sin(a)), py(y + q * Math.cos(a)));
  }
  p.closePath();
}

function drawBoard() {
  board = document.createElement("canvas");
  board.width = cv.width; board.height = cv.height;
  const g = board.getContext("2d"), M = 63.7;
  // right half from the top down as [control x, control y, x, y], mirrored for the left
  const half = [[11, 142, 31, 114], [30, 111.5, 25, 113], [30, 92, 47, 68], [45, 65.5, 38, 68], [44, 50, 62, 31], [60, 27.5, 52, 27.5], [28, 24, 9, 26]];
  const tree = new Path2D(), pot = new Path2D(), Q = (a, b, c, d) => tree.quadraticCurveTo(px(a), py(b), px(c), py(d));
  tree.moveTo(px(M), py(170));
  half.forEach(([a, b, c, d]) => Q(M + a, b, M + c, d));
  tree.lineTo(px(M - 9), py(26));
  const pts = [[0, 170], ...half.map((h) => [h[2], h[3]])];
  for (let i = half.length - 1; i >= 0; i--) Q(M - half[i][0], half[i][1], M - pts[i][0], pts[i][1]);
  tree.closePath();
  [[-20, 24], [20, 24], [20, 18.5], [17, 18.5], [14, 0], [-14, 0], [-17, 18.5], [-20, 18.5]].forEach(([a, b], i) => pot[i ? "lineTo" : "moveTo"](px(M + a), py(b)));
  pot.closePath();
  const top = topStar = new Path2D(); starPath(top, 63.4, 169.3, 12.5, 6);

  // shadow on the snow
  g.fillStyle = "rgba(92,24,44,.22)";
  g.beginPath(); g.ellipse(px(M + 18), py(0.5), 46 * S, 4.6 * S, 0, 0, 7); g.fill();
  // body, shadow plane on the right, light edge on the left
  for (const [p, c, d] of [[pot, "#174a3a", "#0d3327"], [tree, "#12402f", "#0b2d22"], [top, "#1b5643", "#12402f"]]) {
    g.fillStyle = c; g.fill(p);
    g.save(); g.clip(p);
    g.fillStyle = d;
    g.beginPath(); g.moveTo(px(M + 5), 0);
    g.bezierCurveTo(px(M - 6), py(130), px(M + 16), py(70), px(M + 2), py(-5));
    g.lineTo(px(200), py(-5)); g.lineTo(px(200), 0); g.fill();
    g.restore();
    g.strokeStyle = "rgba(255,255,255,.85)"; g.lineWidth = 0.75 * S; g.lineJoin = "round"; g.stroke(p);
  }
  // silkscreen: branch shadows, strings, balls, stars
  g.lineCap = "round";
  g.strokeStyle = "rgba(255,255,255,.2)"; g.lineWidth = 0.5 * S;
  for (const [y, w] of [[117, 24], [71, 38]]) {
    g.beginPath(); g.moveTo(px(M - w), py(y - 4)); g.quadraticCurveTo(px(M), py(y - 15), px(M + w), py(y - 4)); g.stroke();
  }
  g.strokeStyle = "rgba(255,255,255,.6)"; g.lineWidth = 0.45 * S;
  for (const line of GARLANDS) {
    const p = line.map((i) => [px(X[i] / 10), py(Y[i] / 10)]);
    g.beginPath(); g.moveTo(...p[0]);
    for (let i = 1; i < p.length; i++) g.quadraticCurveTo((p[i - 1][0] + p[i][0]) / 2, (p[i - 1][1] + p[i][1]) / 2 + 1.4 * S, ...p[i]);
    g.stroke();
  }
  for (let i = 0; i < 69; i++) {
    const r = [0, 4.1, 2.7][KIND[i]];
    if (!r) continue;
    const x = px(X[i] / 10), y = py(Y[i] / 10);
    g.beginPath(); g.arc(x, y, r * S, 0, 7); g.fillStyle = "rgba(255,255,255,.08)"; g.fill(); g.stroke();
    g.beginPath(); g.moveTo(x, y - r * S); g.lineTo(x, y - (r + 1.5) * S); g.stroke();
  }
  for (const st of STARS) {
    const mx = st.reduce((a, i) => a + X[i], 0) / 50, my = st.reduce((a, i) => a + Y[i], 0) / 50;
    const p = new Path2D(); starPath(p, mx, my, 8.2, 3.9, Math.atan2(X[st[0]] / 10 - mx, Y[st[0]] / 10 - my));
    g.fillStyle = "rgba(255,255,255,.07)"; g.fill(p); g.stroke(p);
  }
}

function draw() {
  cx.clearRect(0, 0, cv.width, cv.height);
  const sum = [0, 0, 0];
  for (let i = 0; i < N; i++) led[i].forEach((v, c) => { sum[c] += v / N; });
  const avg = sum.map((v) => Math.round(255 * (v / 255) ** 0.5)), H = Math.min(100 * S, cv.width / 2);
  const halo = cx.createRadialGradient(px(63.7), py(85), 0, px(63.7), py(85), H);
  halo.addColorStop(0, `rgba(${avg},${0.55 * GAIN[s.level]})`);
  halo.addColorStop(1, `rgba(${avg},0)`);
  cx.fillStyle = halo;
  cx.fillRect(0, 0, cv.width, py(6));
  cx.drawImage(board, 0, 0);
  for (let i = 0; i < 70; i++) { // the balls and the top star light up as a whole
    const r = [0, 4.1, 2.7, 0, 12.5][KIND[i]], c = led[i];
    if (!r || c[0] + c[1] + c[2] < 6) continue;
    cx.fillStyle = `rgba(${seen(c).map(Math.round)},.72)`;
    if (i == TOP) cx.fill(topStar);
    else { cx.beginPath(); cx.arc(px(X[i] / 10), py(Y[i] / 10), r * S, 0, 7); cx.fill(); }
  }
  cx.globalCompositeOperation = "lighter";
  for (let i = 0; i <= STATUS; i++) {
    const c = led[i];
    if (c[0] + c[1] + c[2] < 6) continue;
    const r = SIZE[KIND[i]] * S;
    cx.drawImage(sprite(c), px(X[i] / 10) - r, py(Y[i] / 10) - r, 2 * r, 2 * r);
  }
  cx.globalCompositeOperation = "source-over";
}

function loop(now) {
  raf = 0;
  tick(now);
  const dt = Math.min(100, now - last);
  const busy = s.downAt || s.clickAt || s.reset || s.setup || now - s.showLevel < 900;
  if (dt >= 30 || !last) { // ~30 frames a second is plenty on a screen
    last = now;
    frame(now, calm.matches && !busy ? 0 : dt);
    if (visible) draw();
  }
  if (busy || (visible && !calm.matches)) raf = requestAnimationFrame(loop);
}
function poke() {
  if (calm.matches) for (let i = 0; i < 120; i++) frame(performance.now(), 40); // a settled still picture
  last = 0;
  if (!raf) raf = requestAnimationFrame(loop);
}

function resize() {
  const d = Math.min(2, devicePixelRatio || 1), w = cv.clientWidth, h = cv.clientHeight;
  if (!w || !h) return;
  cv.width = w * d; cv.height = h * d;
  S = Math.min(cv.height / 194, cv.width / 134);
  ox = cv.width / 2 - 63.7 * S; oy = cv.height - 6 * S;
  drawBoard();
  poke();
}

export function start(canvas, listener) {
  cv = canvas; cx = cv.getContext("2d"); onChange = listener;
  new ResizeObserver(resize).observe(cv);
  new IntersectionObserver(([e]) => { visible = e.isIntersecting; if (visible) poke(); }).observe(cv);
  calm.addEventListener("change", poke);
  onChange("start", state());
}
