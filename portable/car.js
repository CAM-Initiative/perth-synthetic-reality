// One car as triangles in the viewer's 16-byte vertex format: the player's car, the
// traffic and the parked cars. No WebGL here, so Node can test it (tests/js/car.test.mjs).
//
// Car frame: front +z, up +y, wheels on y = 0, the footprint centred on the origin.
// Positions use 1/256 m. The viewer draws one instance for each car. The vertex shader
// turns and moves the vertices with the values that placeCar() writes, and gives the
// vehicle paint the colour of the instance.

export const CAR_UNIT = 256;

// The floats of one instance: x, y, z, heading, the slope of the road along the car and
// across it, then the paint colour (red, green, blue from 0 to 1).
export const CAR_INSTANCE = 9;

export const PLAYER_PAINT = [0.93, 0.68, 0.12];
// Paint colours for the traffic and the parked cars. White and grey are the most frequent.
export const PAINTS = [
  [0.86, 0.87, 0.88], [0.62, 0.64, 0.66], [0.33, 0.35, 0.37], [0.07, 0.07, 0.08],
  [0.86, 0.87, 0.88], [0.12, 0.22, 0.45], [0.62, 0.64, 0.66], [0.55, 0.08, 0.08],
  [0.33, 0.35, 0.37], [0.1, 0.26, 0.18], [0.7, 0.64, 0.52],
];

// Write the instance of one car into `out` at index i. car: { x, z, heading }. Heading 0
// faces +z. ground(x, z) is the road height. The car takes its height at its centre and
// its slope from the wheel positions.
export function placeCar(out, i, car, ground, paint) {
  const fx = Math.sin(car.heading), fz = Math.cos(car.heading);
  const rise = (ux, uz, d) => (ground(car.x + ux * d, car.z + uz * d) - ground(car.x - ux * d, car.z - uz * d)) / (2 * d);
  out.set([car.x, ground(car.x, car.z), car.z, car.heading, rise(fx, fz, 1.35), rise(fz, -fx, 0.8), ...paint], i * CAR_INSTANCE);
}

const PAINT = [237, 173, 31], GLASS = [26, 34, 44], TYRE = [14, 14, 16], TRIM = [22, 23, 26];
const VEHICLE = 13, REFLECTIVE = 3, MATTE = 0, NIGHT_LIGHT = 7, METAL = 9; // materials from FORMAT.md

export function carMesh() {
  const out = [];
  const tri = (kind, rgb, ...points) => { for (const p of points) out.push([...p, kind, ...rgb]); };
  const quad = (kind, rgb, a, b, c, d) => tri(kind, rgb, a, b, c, a, c, d);

  // Extrude a convex side profile [[z, y], ...] across the car's width.
  const extrude = (kind, rgb, half, profile) => {
    profile.forEach(([z, y], i) => {
      const [nz, ny] = profile[(i + 1) % profile.length];
      quad(kind, rgb, [-half, y, z], [half, y, z], [half, ny, nz], [-half, ny, nz]);
      if (i > 0 && i < profile.length - 1) {
        for (const x of [-half, half]) tri(kind, rgb, [x, profile[0][1], profile[0][0]], [x, y, z], [x, ny, nz]);
      }
    });
  };

  extrude(VEHICLE, PAINT, 0.9, [[-2.1, 0.3], [2.1, 0.3], [2.1, 0.72], [0.9, 0.9], [-2.1, 0.95]]);  // body
  extrude(REFLECTIVE, GLASS, 0.78, [[0.85, 0.9], [0.1, 1.42], [-1.3, 1.42], [-1.95, 0.95]]);        // cabin
  quad(VEHICLE, PAINT, [-0.78, 1.43, 0.1], [0.78, 1.43, 0.1], [0.78, 1.43, -1.3], [-0.78, 1.43, -1.3]); // roof

  for (const x of [-0.79, 0.79]) {
    for (const z of [-1.35, 1.35]) {                    // wheels: eight-sided, 0.34 m radius
      const rim = Array.from({ length: 8 }, (_, i) => [z + 0.34 * Math.cos(i * Math.PI / 4), 0.34 + 0.34 * Math.sin(i * Math.PI / 4)]);
      rim.forEach(([rz, ry], i) => {
        const [nz, ny] = rim[(i + 1) % 8];
        quad(MATTE, TYRE, [x - 0.13, ry, rz], [x + 0.13, ry, rz], [x + 0.13, ny, nz], [x - 0.13, ny, nz]);
        for (const side of [x - 0.13, x + 0.13]) tri(MATTE, TYRE, [side, 0.34, z], [side, ry, rz], [side, ny, nz]);
        // The hub: a metal disc on the outer face of the tyre.
        const out = x + Math.sign(x) * 0.135, hub = (c, centre) => centre + (c - centre) * 0.56;
        tri(METAL, [176, 180, 186], [out, 0.34, z], [out, hub(ry, 0.34), hub(rz, z)], [out, hub(ny, 0.34), hub(nz, z)]);
      });
    }
    const s = Math.sign(x);
    quad(NIGHT_LIGHT, [244, 246, 255], [s * 0.42, 0.52, 2.11], [s * 0.82, 0.52, 2.11], [s * 0.82, 0.66, 2.11], [s * 0.42, 0.66, 2.11]);
    quad(MATTE, [204, 13, 13], [s * 0.46, 0.72, -2.11], [s * 0.84, 0.72, -2.11], [s * 0.84, 0.88, -2.11], [s * 0.46, 0.88, -2.11]);
  }
  // Dark trim: a bumper at each end and a sill below each door.
  const box = (x0, x1, y0, y1, z0, z1) => {
    quad(MATTE, TRIM, [x0, y0, z0], [x1, y0, z0], [x1, y1, z0], [x0, y1, z0]);
    quad(MATTE, TRIM, [x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1]);
    quad(MATTE, TRIM, [x0, y0, z0], [x0, y0, z1], [x0, y1, z1], [x0, y1, z0]);
    quad(MATTE, TRIM, [x1, y0, z0], [x1, y0, z1], [x1, y1, z1], [x1, y1, z0]);
    quad(MATTE, TRIM, [x0, y1, z0], [x1, y1, z0], [x1, y1, z1], [x0, y1, z1]);
  };
  box(-0.92, 0.92, 0.26, 0.48, 2.02, 2.2);
  box(-0.92, 0.92, 0.28, 0.52, -2.2, -2.02);
  box(-0.93, -0.88, 0.26, 0.38, -0.95, 0.95);
  box(0.88, 0.93, 0.26, 0.38, -0.95, 0.95);
  quad(MATTE, [236, 236, 230], [-0.26, 0.3, 2.21], [0.26, 0.3, 2.21], [0.26, 0.42, 2.21], [-0.26, 0.42, 2.21]);     // plates
  quad(MATTE, [236, 236, 230], [-0.26, 0.34, -2.21], [0.26, 0.34, -2.21], [0.26, 0.46, -2.21], [-0.26, 0.46, -2.21]);
  // A dark patch on the road. The city's shadow maps are static, so the car casts no shadow.
  quad(MATTE, [8, 8, 9], [-1, 0.03, -2.25], [1, 0.03, -2.25], [1, 0.03, 2.25], [-1, 0.03, 2.25]);

  const mesh = new Int16Array(out.length * 8), bytes = new Uint8Array(mesh.buffer);
  out.forEach(([x, y, z, kind, r, g, b], i) => {
    mesh.set([Math.round(x * CAR_UNIT), Math.round(y * CAR_UNIT), Math.round(z * CAR_UNIT), kind], i * 8);
    bytes.set([r, g, b, 0], i * 16 + 12);
  });
  return mesh;
}
