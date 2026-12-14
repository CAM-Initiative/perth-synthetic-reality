// The player's car as triangles in the viewer's 16-byte vertex format. No WebGL here, so
// Node can test it (tests/js/car.test.mjs).
//
// Car frame: front +z, up +y, wheels on y = 0, the footprint centred on the origin.
// Positions use 1/256 m. The vertex shader turns and moves them with the `car` uniform.

export const CAR_UNIT = 256;

const PAINT = [237, 173, 31], GLASS = [26, 34, 44], TYRE = [14, 14, 16];
const VEHICLE = 13, REFLECTIVE = 3, MATTE = 0, NIGHT_LIGHT = 7; // materials from FORMAT.md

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
      });
    }
    const s = Math.sign(x);
    quad(NIGHT_LIGHT, [244, 246, 255], [s * 0.42, 0.52, 2.11], [s * 0.82, 0.52, 2.11], [s * 0.82, 0.66, 2.11], [s * 0.42, 0.66, 2.11]);
    quad(MATTE, [204, 13, 13], [s * 0.46, 0.72, -2.11], [s * 0.84, 0.72, -2.11], [s * 0.84, 0.88, -2.11], [s * 0.46, 0.88, -2.11]);
  }
  // A dark patch on the road. The city's shadow maps are static, so the car casts no shadow.
  quad(MATTE, [8, 8, 9], [-1, 0.03, -2.25], [1, 0.03, -2.25], [1, 0.03, 2.25], [-1, 0.03, 2.25]);

  const mesh = new Int16Array(out.length * 8), bytes = new Uint8Array(mesh.buffer);
  out.forEach(([x, y, z, kind, r, g, b], i) => {
    mesh.set([Math.round(x * CAR_UNIT), Math.round(y * CAR_UNIT), Math.round(z * CAR_UNIT), kind], i * 8);
    bytes.set([r, g, b, 0], i * 16 + 12);
  });
  return mesh;
}
