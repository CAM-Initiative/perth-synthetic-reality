// Inferred street furniture, not a survey of real sign positions. The poles
// are anchored to drivable junctions, outside the road envelopes, and are
// rendered in world space with the scene's normal depth buffer.
import { createStreetIndex } from "./navigation.js";
import { roadNames } from "./road-names.js";

export function buildStreetSigns(net, blocked, ground, label = createStreetIndex(roadNames.lines).near) {
  const bins = new Map(), nodes = new Map(), size = 64;
  const key = (x, z) => Math.floor(x / size) + "," + Math.floor(z / size);
  const put = (map, k, value) => { if (!map.has(k)) map.set(k, []); map.get(k).push(value); };
  // Index the full mapped paved width, not only the traffic lanes.
  for (const e of net.edges) {
    const half = Math.max(2, (e.w || 7) / 2);
    for (let i = 1; i < e.p.length; i++) {
      const a = e.p[i - 1], b = e.p[i], margin = half + 3;
      const s = { a, b, half };
      for (let x = Math.floor((Math.min(a[0], b[0]) - margin) / size); x <= Math.floor((Math.max(a[0], b[0]) + margin) / size); x++)
        for (let z = Math.floor((Math.min(a[1], b[1]) - margin) / size); z <= Math.floor((Math.max(a[1], b[1]) + margin) / size); z++)
          put(bins, x + "," + z, s);
    }
    if (e.length < 6) continue;
    for (const [node, path] of [[e.a, e.p], [e.b, [...e.p].reverse()]]) {
      const origin = path[0];
      let remain = Math.min(12, e.length * .7), sample = origin;
      for (let i = 1; i < path.length; i++) {
        const a = path[i - 1], b = path[i], d = Math.hypot(b[0] - a[0], b[1] - a[1]);
        if (d < .001) continue;
        if (remain <= d) { sample = [a[0] + (b[0] - a[0]) * remain / d, a[1] + (b[1] - a[1]) * remain / d]; break; }
        remain -= d;
      }
      const dx = sample[0] - origin[0], dz = sample[1] - origin[1], d = Math.hypot(dx, dz);
      if (d < 3) continue;
      const heading = Math.atan2(dx, dz), name = label(sample, heading);
      if (name) put(nodes, node, { origin, dx: dx / d, dz: dz / d, name, half });
    }
  }
  function clearance(x, z) {
    let best = Infinity;
    for (const { a, b, half } of bins.get(key(x, z)) ?? []) {
      const dx = b[0] - a[0], dz = b[1] - a[1], len = dx * dx + dz * dz;
      const t = len ? Math.max(0, Math.min(1, ((x - a[0]) * dx + (z - a[1]) * dz) / len)) : 0;
      best = Math.min(best, Math.hypot(x - a[0] - t * dx, z - a[1] - t * dz) - half);
    }
    return best;
  }
  const signs = [];
  for (const arms of nodes.values()) {
    if (new Set(arms.map(a => a.name)).size < 2) continue;
    const corners = [];
    for (let i = 0; i < arms.length; i++) for (let j = i + 1; j < arms.length; j++) {
      const a = arms[i], b = arms[j];
      if (a.name === b.name || Math.abs(a.dx * b.dx + a.dz * b.dz) > .78) continue;
      if (Math.hypot(a.origin[0] - b.origin[0], a.origin[1] - b.origin[1]) > 4) continue;
      // Avoid forks and stacked roads. Use the space between two named arms.
      if (Math.abs((a.origin[2] ?? 0) - (b.origin[2] ?? 0)) > 2) continue;
      const dx = a.dx + b.dx, dz = a.dz + b.dz, d = Math.hypot(dx, dz);
      if (d < .1) continue;
      const [ox, oz] = a.origin;
      // Pick the first clear verge, with room for both sign blades.
      for (let r = Math.max(5, Math.max(a.half, b.half) + 2); r <= 22; r += 1) {
        const x = ox + dx / d * r, z = oz + dz / d * r;
        if (clearance(x, z) < 1.2 || blocked(x, z)
            || blocked(x + .45, z) || blocked(x - .45, z)
            || blocked(x, z + .45) || blocked(x, z - .45)) continue;
        const y = ground(x, z);
        if (!Number.isFinite(y) || (Number.isFinite(a.origin[2]) && Math.abs(y - a.origin[2]) > 2.5)) continue;
        if (corners.some(p => Math.hypot(x - p.x, z - p.z) < 7)) break;
        const blades = [a, b].map(({ name, dx, dz }) => ({ name, dx, dz, length: Math.max(.95, Math.min(1.9, .071 * name.length + .42)) }));
        corners.push({ x, y, z, blades });
        break;
      }
    }
    // Maximum two signs at a junction: avoid clutter or accidental duplicates
    // in the case of a complex, divided-road intersection.
    for (const sign of corners.slice(0, 2)) {
      if (!signs.some(other => Math.hypot(sign.x - other.x, sign.z - other.z) < 5)) signs.push(sign);
    }
  }
  return signs;
}

// A single GPU batch: world-space sign plates and grey metal poles. The
// lettering is drawn once into an atlas, not projected over the player's car.
const streetSignVS = `#version 300 es
precision highp float;
layout(location=0) in vec3 position;
layout(location=1) in vec2 tex;
layout(location=2) in vec4 tile;
layout(location=3) in float brightness;
uniform vec3 eye, right, up, forward;
out vec2 st;
flat out vec4 rect;
out float shade;
void main() {
  vec3 v = position - eye;
  float depth = dot(v, forward);
  gl_Position = vec4(dot(v, right), dot(v, up), depth - 2., depth);
  st = tex; rect = tile; shade = brightness;
}`;
const streetSignFS = `#version 300 es
precision highp float;
in vec2 st;
flat in vec4 rect;
in float shade;
uniform sampler2D signAtlas;
uniform float night;
out vec4 frag;
void main() {
  vec2 uv = vec2(gl_FrontFacing ? st.x : 1. - st.x, st.y);
  vec3 base = rect.w > 0. ? texture(signAtlas, rect.xy + uv * rect.zw).rgb : vec3(.57,.61,.62);
  // Legible reflective-style signage without artificial screen-space glow.
  frag = vec4(base * shade * mix(1., .48, night), 1.);
}`;

export function makeStreetSignRenderer(gl, compile, signs) {
  if (!signs.length) return { count: 0, draw() {} };
  const names = [...new Set(signs.flatMap(s => s.blades.map(b => b.name)))];
  const canvas = document.createElement("canvas");
  const tileWidth = 256, tileHeight = 48, maxSize = gl.getParameter(gl.MAX_TEXTURE_SIZE);
  const cols = Math.min(16, Math.floor(maxSize / tileWidth), names.length);
  canvas.width = tileWidth * cols;
  canvas.height = tileHeight * Math.ceil(names.length / cols);
  if (canvas.height > maxSize) throw new Error("Street sign atlas exceeds GPU limit.");
  const ctx = canvas.getContext("2d");
  const tiles = new Map();
  names.forEach((name, i) => {
    const x = (i % cols) * tileWidth, y = Math.floor(i / cols) * tileHeight;
    // Generic WA-style rectangular blade; municipal colours/layouts vary.
    ctx.fillStyle = "#144b80"; ctx.fillRect(x, y, tileWidth, tileHeight);
    ctx.strokeStyle = "#eef4f8"; ctx.lineWidth = 2;
    ctx.strokeRect(x + 3, y + 3, tileWidth - 6, tileHeight - 6);
    ctx.fillStyle = "#fff"; ctx.font = "bold 32px Arial, sans-serif";
    ctx.textAlign = "center"; ctx.textBaseline = "middle";
    ctx.fillText(name.toUpperCase(), x + tileWidth / 2, y + tileHeight / 2 + 1, tileWidth - 18);
    tiles.set(name, [(x + .5) / canvas.width, (y + .5) / canvas.height, (tileWidth - 1) / canvas.width, (tileHeight - 1) / canvas.height]);
  });
  const vertices = [];
  const blank = [0, 0, 0, 0];
  function quad(a, b, c, d, tile, shade) {
    const ps = [a, b, c, d], uvs = [[0,1],[1,1],[1,0],[0,0]];
    for (const i of [0,1,2,0,2,3]) vertices.push(...ps[i], ...uvs[i], ...tile, shade);
  }
  for (const {x, y, z, blades} of signs) {
    const r = .043, h = 2.73;
    const sides = [[-r,-r],[r,-r],[r,r],[-r,r]];
    for (let i = 0; i < 4; i++) {
      const [ax,az] = sides[i], [bx,bz] = sides[(i + 1) % 4];
      quad([x+ax,y-.04,z+az],[x+bx,y-.04,z+bz],[x+bx,y+h,z+bz],[x+ax,y+h,z+az],blank,.72+i*.07);
    }
    blades.forEach((b, i) => {
      const half = b.length / 2, dx = b.dx * half, dz = b.dz * half, bottom = y + 2.04 + .33 * i;
      quad([x-dx,bottom,z-dz],[x+dx,bottom,z+dz],[x+dx,bottom+.27,z+dz],[x-dx,bottom+.27,z-dz],tiles.get(b.name),1);
    });
  }
  const shader = compile(streetSignVS, streetSignFS);
  const mesh = gl.createVertexArray(), buffer = gl.createBuffer(), atlas = gl.createTexture();
  gl.bindVertexArray(mesh); gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
  gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(vertices), gl.STATIC_DRAW);
  const stride = 40;
  for (const [index, width, offset] of [[0,3,0],[1,2,12],[2,4,20],[3,1,36]]) {
    gl.vertexAttribPointer(index, width, gl.FLOAT, false, stride, offset);
    gl.enableVertexAttribArray(index);
  }
  gl.activeTexture(gl.TEXTURE5); gl.bindTexture(gl.TEXTURE_2D, atlas);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, canvas);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
  gl.useProgram(shader);
  const uniforms = Object.fromEntries(["eye","right","up","forward","night","signAtlas"].map(k => [k,gl.getUniformLocation(shader,k)]));
  gl.uniform1i(uniforms.signAtlas,5);
  return {
    count: signs.length,
    draw(eye, right, up, forward, night) {
      gl.useProgram(shader); gl.bindVertexArray(mesh);
      gl.activeTexture(gl.TEXTURE5); gl.bindTexture(gl.TEXTURE_2D, atlas);
      for (const [k,value] of Object.entries({eye,right,up,forward})) gl.uniform3fv(uniforms[k],value);
      gl.uniform1f(uniforms.night,night);
      gl.drawArrays(gl.TRIANGLES,0,vertices.length/10);
    },
  };
}
