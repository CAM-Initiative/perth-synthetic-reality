// Drive-mode data and camera maths. No WebGL here, so Node can test it (tests/js/world.test.mjs).

// The bytes of one vertex of the road layer (road_mesh.py): x, y and z as float32 in
// metres, then the colour as 4 bytes.
export const ROAD_VERTEX = 16;

// drive.gz after decompression, as collision.py writes it: a uint32 header length, a JSON
// header, the blocked cells packed 8 to a byte, the road heights as little-endian uint16,
// the vertices of the road layer and one bit for each triangle of city.gz that the drive
// mode hides. The header holds the roads and the parked cars.
export function parseDrive(bytes) {
  const length = new DataView(bytes.buffer, bytes.byteOffset).getUint32(0, true);
  const head = JSON.parse(new TextDecoder().decode(bytes.subarray(4, 4 + length)));
  const cells = Math.ceil(head.grid.cols * head.grid.rows / 8);
  const levels = head.height.cols * head.height.rows;
  const at = 4 + length, end = at + cells + levels * 2;
  const mesh = (head.mesh ?? 0) * ROAD_VERTEX, hidden = Math.ceil((head.hidden ?? 0) / 8);
  if (bytes.length < end + mesh + hidden) throw new Error('Incomplete drive data.');
  // slice() copies, so the uint16 view starts on an even byte.
  const data = new Uint16Array(bytes.slice(at + cells, end).buffer);
  return {
    grid: { ...head.grid, bits: bytes.subarray(at, at + cells) },
    height: { ...head.height, data },
    start: head.start,
    roads: head.roads ?? [],
    roadMesh: bytes.slice(end, end + mesh).buffer,
    parked: head.parked ?? [],
    hidden: bytes.subarray(end + mesh, end + mesh + hidden),
    hiddenCount: head.hidden ?? 0,
  };
}

// The bit in the material field of a vertex that the drive mode hides (shaders.js).
export const HIDDEN = 32;

// Set the HIDDEN bit for each vertex of the triangles that `bits` marks (one bit for a
// triangle of city.gz, most significant bit first). vertices: 8 int16 for a vertex, the
// material is the fourth.
export function hiddenTriangles(vertices, bits, count) {
  for (let t = 0; t < count; t++) {
    if (!((bits[t >> 3] >> (7 - (t & 7))) & 1)) continue;
    for (let v = 0; v < 3; v++) vertices[(t * 3 + v) * 8 + 3] |= HIDDEN;
  }
}

// Road height in metres at a scene point: a blend of the four nearest height cells.
export function heightAt(h, x, z) {
  const u = Math.min(h.cols - 1, Math.max(0, (x - h.x_left) / h.res - 0.5));
  const v = Math.min(h.rows - 1, Math.max(0, (z - h.z_top) / h.res - 0.5));
  const c = Math.min(h.cols - 2, Math.floor(u)), r = Math.min(h.rows - 2, Math.floor(v));
  const fu = u - c, fv = v - r, i = r * h.cols + c;
  const top = h.data[i] * (1 - fu) + h.data[i + 1] * fu;
  const bottom = h.data[i + h.cols] * (1 - fu) + h.data[i + h.cols + 1] * fu;
  return (top * (1 - fv) + bottom * fv) / h.scale;
}

// The nearest point to (x, z) with room for the car, or null. blocked(x, z) -> true for a wall.
export function freeSpot(blocked, x, z, reach = 40, step = 2, room = 2.5) {
  const clear = (px, pz) => !blocked(px, pz)
    && [0, 1, 2, 3, 4, 5, 6, 7].every(i => !blocked(px + room * Math.cos(i * Math.PI / 4), pz + room * Math.sin(i * Math.PI / 4)));
  if (clear(x, z)) return [x, z];
  for (let r = step; r <= reach; r += step) {
    const n = Math.ceil(2 * Math.PI * r / step);
    for (let i = 0; i < n; i++) {
      const px = x + r * Math.cos(i * 2 * Math.PI / n), pz = z + r * Math.sin(i * 2 * Math.PI / n);
      if (clear(px, pz)) return [px, pz];
    }
  }
  return null;
}

// The heading with the longest open run from (x, z): along the street. When two runs are
// equal, the one nearest to the heading `prefer` wins.
export function openHeading(blocked, x, z, prefer = 0, reach = 120) {
  let best = prefer, score = -1;
  for (let i = 0; i < 16; i++) {
    const h = i * Math.PI / 8, fx = Math.sin(h), fz = Math.cos(h);
    let run = 0;
    while (run < reach && !blocked(x + fx * (run + 2), z + fz * (run + 2))) run += 2;
    if (run + Math.cos(h - prefer) > score) { score = run + Math.cos(h - prefer); best = h; }
  }
  return best;
}

// Chase camera: behind and above the car, with the look point ahead of it. ground is the
// road height under the car. Heading 0 faces +z; the forward vector is (sin h, cos h).
// The camera moves in when a wall is behind the car, so it does not go into a building.
export function chaseTarget(car, ground, blocked = () => false) {
  const fx = Math.sin(car.heading), fz = Math.cos(car.heading);
  let back = 2.5;
  while (back < 9 && !blocked(car.x - fx * (back + 1), car.z - fz * (back + 1))) back += 0.5;
  return {
    eye: [car.x - fx * back, ground + 3.6, car.z - fz * back],
    look: [car.x + fx * 6, ground + 1.4, car.z + fz * 6],
  };
}

// Move a point the fraction k of the way to its target.
export const ease = (from, to, k) => from.map((v, i) => v + (to[i] - v) * k);

// Sine and cosine of the yaw (s, c) and of the elevation (a, b) that viewer.js draws with:
// its forward vector is (-s * b, -a, -c * b).
export function viewAngles(eye, look) {
  const dx = look[0] - eye[0], dy = look[1] - eye[1], dz = look[2] - eye[2];
  const flat = Math.hypot(dx, dz) || 1e-9, len = Math.hypot(flat, dy);
  return { s: -dx / flat, c: -dz / flat, a: -dy / len, b: flat / len };
}
