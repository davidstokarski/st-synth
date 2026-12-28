// The light behind the Home view, drawn on a canvas: every source hangs a veil from its display to the filters it goes to.
// A veil is drawn the way the family draws a spectrum: a fine outline on top, a body that fades to nothing under it, contours inside,
// and colours that melt where two of them lie over each other.
// On Blend a veil runs out of the map through the card of each source, stronger the more of it is in the blend; Chord has its rings instead.
// silk (canvas, scale, view) returns draw (seconds, strength, movement); it repeats every 16 seconds.
function silk(canvas, scale, view) {
  const across = view === 'blend', chord = view === 'chord';
  const X = 6, Y = 48, W = 1268, H = 612, CELL = 2, LOOP = 16, TAU = Math.PI * 2;
  const top = across ? 50 : 214, bottom = across ? 656 : 470;         // the rows the veils reach
  const OR = [240, 154, 61], PU = [166, 111, 242], BL = [90, 156, 240], GR = [76, 208, 125], IV = [238, 230, 214], YE = [216, 208, 79], CY = [79, 214, 224];
  // right and left end of the display it hangs from, where it starts, the filter button it runs to, phase, body, waves along its way
  const veils = chord ? [] : across ? [[OR, .34], [PU, .31], [BL, .21], [GR, .14]].map(([c, share], i) => ({ c, y: 50 + 151.5 * i + 78, ph: .13 + .27 * i, a: .5 + 1.5 * share, k: .9 + .13 * i })) : [
    { c: OR, r: 486, l: 150, y: 219, tx: 38, ty: 458, ph: 0.00, a: 1.00, k: 1.1 },
    { c: PU, r: 872, l: 540, y: 219, tx: 76, ty: 458, ph: 0.31, a: 0.62, k: 1.6 },
    { c: PU, r: 872, l: 540, y: 219, tx: 329, ty: 458, ph: 0.47, a: 0.62, k: 1.3 },
    { c: BL, r: 1250, l: 918, y: 219, tx: 367, ty: 458, ph: 0.68, a: 1.00, k: 1.7 },
    { c: GR, r: 22, l: 124, y: 262, tx: 406, ty: 458, ph: 0.83, a: 0.80, k: 1.0 }];
  const glows = chord ? [[90, 330, OR, 190, 330, .035], [1190, 330, PU, 190, 330, .035]] : across ? [[1110, 128, OR, 230, 90, .05], [1110, 279, PU, 230, 90, .05], [1110, 431, BL, 230, 90, .05], [1110, 582, GR, 230, 90, .05], [480, 610, IV, 480, 80, .02]] : [[325, 190, OR, 300, 250, .06], [703, 190, PU, 300, 250, .06], [1081, 190, BL, 300, 250, .06], [72, 250, GR, 170, 170, .05], [681, 450, YE, 260, 120, .022], [1060, 450, CY, 320, 130, .022]];
  const contours = [[.02, .8], [.1, .56], [.2, .46], [.32, .38], [.46, .3], [.62, .22], [.8, .14]];
  const smooth = (a, b, x) => { x = Math.min(1, Math.max(0, (x - a) / (b - a))); return x * x * (3 - 2 * x); };
  const mix = (a, b, t) => a + (b - a) * t;

  const w = Math.ceil(W / CELL), h = Math.ceil(H / CELL), r0 = Math.floor((top - Y) / CELL), r1 = Math.ceil((bottom - Y) / CELL);
  const small = document.createElement('canvas'); small.width = w; small.height = h;
  const sg = small.getContext('2d'), picture = sg.createImageData(w, h), px = picture.data, ground = new Float32Array(w * h * 3), noise = new Float32Array(w * h);
  let seed = 7;
  for (let i = 0; i < noise.length; i++) { seed = (seed * 16807) % 2147483647; noise[i] = seed / 2147483647; }        // breaks up the steps of 8 bits
  for (let y = 0, i = 0; y < h; y++) for (let x = 0; x < w; x++, i += 3) {
    const v = y / (h - 1), cx = X + (x + .5) * CELL, cy = Y + (y + .5) * CELL;
    let r = mix(38, 25, v), g = mix(36, 24, v), b = mix(43, 29, v);
    for (const [gx, gy, c, rx, ry, a] of glows) {
      const d = Math.hypot((cx - gx) / rx, (cy - gy) / ry); if (d >= 1) continue;
      const o = a * Math.pow(1 - d * d, 2); r = mix(r, c[0], o); g = mix(g, c[1], o); b = mix(b, c[2], o);
    }
    ground[i] = r; ground[i + 1] = g; ground[i + 2] = b;
  }
  canvas.width = W * scale; canvas.height = H * scale;
  const cg = canvas.getContext('2d'), S = 14, P = 72, rows = r1 - r0, edge = new Float32Array((S + 1) * Math.max(rows, w)), acc = new Float32Array(w * rows * 4);

  // a point of a veil: s from its outline (0) to where it has faded away (1), p along its way
  const at = (v, s, p, t, move) => {
    if (across) {
      const turn = TAU * t / LOOP, free = Math.sin(Math.PI * (.12 + .88 * p));
      return [mix(884, 1268, p), v.y + (s - .42) * mix(132, 22, p * p * (3 - 2 * p)) + free * move * (6 * Math.sin(TAU * (v.k * p + .34 * s + v.ph) - turn) + 2.8 * Math.sin(TAU * (v.k * 1.9 * p - .55 * s + 2 * v.ph) - 2 * turn))];
    }
    const m = v.ty - v.y, q = 1 - p, e = v.tx + (v.r > v.l ? .5 - s : s - .5) * 18, g = p * p * (3 - 2 * p);
    const free = Math.sin(Math.PI * Math.min(1, p * 1.06)), turn = TAU * t / LOOP;
    const lift = free * free * move * (7 * Math.sin(TAU * (v.k * g + .34 * s + v.ph) - turn) + 3.2 * Math.sin(TAU * (v.k * 1.9 * g - .55 * s + v.ph * 2) - 2 * turn));
    return [mix(mix(v.r, v.l, s), e, g), v.y + m * (3 * q * q * p * .62 + 3 * q * p * p * .45 + p * p * p) + lift];
  };
  const along = across ? x => smooth(890, 950, x) * (1 - smooth(1090, 1262, x)) : y => smooth(258, 334, y) * (1 - .86 * smooth(346, 392, y));                                            // rises under the knobs, goes out in the filters

  return function draw(t, strength, movement) {
    acc.fill(0);
    for (const v of veils) {
      const breath = 1 + .16 * Math.sin(TAU * (t / LOOP + v.ph)) * Math.min(1, movement), N = across ? w : rows, from = across ? X : Y + r0 * CELL;
      for (let i = 0; i <= S; i++) {                                                                                    // where each of its lines crosses each row (or column)
        const place = k => { const q = at(v, i / S, k / P, t, movement); return across ? [q[1], q[0]] : q; };
        let [x0, y0] = place(0);
        for (let j = 0; j < N; j++) edge[i * N + j] = NaN;
        for (let k = 1; k <= P; k++) {
          const [x1, y1] = place(k);
          for (let row = Math.max(0, Math.ceil((y0 - from) / CELL - .5)); row < N; row++) { const yy = from + (row + .5) * CELL; if (yy > y1) break; if (y1 > y0) edge[i * N + row] = mix(x0, x1, (yy - y0) / (y1 - y0)); }
          x0 = x1; y0 = y1;
        }
      }
      const M = across ? rows : w, side = across ? Y + r0 * CELL : X;
      for (let j = 0; j < N; j++) {
        const y = from + (j + .5) * CELL, env = along(y) * v.a * breath * strength * .195; if (env < .0005) continue;
        for (let i = 0; i < S; i++) {
          const a = edge[i * N + j], b = edge[(i + 1) * N + j]; if (!(a === a && b === b)) continue;
          const fold = s => smooth(0, .13, s + .03) * 1.12 * Math.pow(1 - s, 1.6) * (1 + .3 * Math.sin(TAU * (1.4 * s + .9 * (y - from) / 256 + v.ph) - TAU * t / LOOP));
          const fa = fold(i / S), fb = fold((i + 1) / S), lo = (Math.min(a, b) - side) / CELL, hi = (Math.max(a, b) - side) / CELL;
          for (let x = Math.max(0, Math.floor(lo)); x < Math.min(M, hi); x++) {
            const cover = Math.min(hi, x + 1) - Math.max(lo, x); if (cover <= 0) continue;
            const u = Math.min(1, Math.max(0, (x + .5 - lo) / Math.max(.001, hi - lo))), o = env * cover * (a > b ? mix(fb, fa, u) : mix(fa, fb, u)), n = (across ? x * w + j : j * w + x) * 4;
            acc[n] += v.c[0] * o; acc[n + 1] += v.c[1] * o; acc[n + 2] += v.c[2] * o; acc[n + 3] += o;
          }
        }
      }
    }
    for (let i = 0, n = 0, g = 0; i < w * h; i++, n += 4, g += 3) {
      const j = i - r0 * w, inside = j >= 0 && j < rows * w, o = inside ? acc[j * 4 + 3] : 0, keep = 1 / (1 + o), d = noise[i];     // many veils over each other never get loud
      px[n] = ground[g] * (1 - o * keep) + (o ? acc[j * 4] * keep : 0) + d;
      px[n + 1] = ground[g + 1] * (1 - o * keep) + (o ? acc[j * 4 + 1] * keep : 0) + d;
      px[n + 2] = ground[g + 2] * (1 - o * keep) + (o ? acc[j * 4 + 2] * keep : 0) + d; px[n + 3] = 255;
    }
    sg.putImageData(picture, 0, 0);
    cg.setTransform(scale, 0, 0, scale, 0, 0); cg.imageSmoothingEnabled = true; cg.imageSmoothingQuality = 'high'; cg.drawImage(small, 0, 0, w * CELL, h * CELL);
    cg.translate(-X, -Y); cg.lineJoin = 'round';
    for (const v of veils) for (const [s, a] of contours) {
      const o = a * v.a * strength * .21, ink = across ? cg.createLinearGradient(884, 0, 1268, 0) : cg.createLinearGradient(0, v.y, 0, v.ty), rgb = v.c.join(',');
      const stops = across ? [[0, 0], [.12, .6], [.2, 1], [.55, .8], [.8, .3], [1, 0]] : [[250, 0], [292, .16], [328, .9], [342, 1], [366, .6], [392, .12], [458, .1]].map(([y, k]) => [Math.max(0, (y - v.y) / (v.ty - v.y)), k]);
      stops.forEach(([p, k]) => ink.addColorStop(p, `rgba(${rgb},${Math.min(1, o * k).toFixed(4)})`));
      cg.strokeStyle = ink; cg.lineWidth = s ? .7 : .95; cg.beginPath();
      for (let k = 0; k <= P * 2; k++) { const [x, y] = at(v, s, k / (P * 2), t, movement); k ? cg.lineTo(x, y) : cg.moveTo(x, y); }
      cg.stroke();
    }
  };
}
