// One car as triangles in the viewer's 16-byte vertex format: the player's car, the
// traffic and the parked cars. No WebGL here, so Node can test it (tests/js/car.test.mjs).
//
// Car frame: front +z, up +y, wheels on y = 0, the footprint centred on the origin.
// Positions use 1/256 m. The viewer draws one instance for each car. The vertex shader
// turns and moves the vertices with the values that placeCar() writes, and gives the
// vehicle paint the colour of the instance.

export const CAR_UNIT = 256;

// The floats of one instance: x, y, z, heading, the slope of the road along the car and
// across it, then the paint colour (red, green, blue) and a crossover roof flag.
export const CAR_INSTANCE = 10;

export const PLAYER_PAINT = [0.95, 0.53, 0.08];
// Paint colours for the traffic and the parked cars. White and grey are the most frequent.
export const PAINTS = [
  [0.86, 0.87, 0.88], [0.62, 0.64, 0.66], [0.33, 0.35, 0.37], [0.07, 0.07, 0.08],
  [0.92, 0.89, 0.82], [0.06, 0.17, 0.37], [0.41, 0.49, 0.55], [0.61, 0.04, 0.065],
  [0.22, 0.24, 0.28], [0.035, 0.21, 0.15], [0.7, 0.64, 0.52],
];

// Write the instance of one car into `out` at index i. car: { x, z, heading }. Heading 0
// faces +z. ground(x, z) is the road height. The car takes its height at its centre and
// its slope from the wheel positions.
export function placeCar(out, i, car, ground, paint, crossover = false) {
  const fx = Math.sin(car.heading), fz = Math.cos(car.heading);
  const rise = (ux, uz, d) => (ground(car.x + ux * d, car.z + uz * d) - ground(car.x - ux * d, car.z - uz * d)) / (2 * d);
  out.set([car.x, ground(car.x, car.z), car.z, car.heading, rise(fx, fz, 1.35), rise(fz, -fx, 0.8), ...paint, Number(crossover)], i * CAR_INSTANCE);
}

// Cull using the chase camera's left/right planes. Keep a bounding sphere
// around cars that straddle a plane. Pack only visible instances for WebGL.
export function visibleCars(fleet, packed, eye, s, c, a, b, fx, driverView = false) {
  const margin = 3.2 * Math.hypot(1, fx);
  // The first car is the player. Ignore a queued car directly between
  // the chase camera and the player while keeping overtaking cars in view.
  const dx = fleet[0] - eye[0], dz = fleet[2] - eye[2];
  const back = Math.hypot(dx, dz);
  let write = 0;
  for (let i = driverView ? CAR_INSTANCE : 0; i < fleet.length; i += CAR_INSTANCE) {
    const x = fleet[i] - eye[0], y = fleet[i + 1] - eye[1], z = fleet[i + 2] - eye[2];
    const depth = -b * (s * x + c * z) - a * y;
    if (depth < -3.2 || Math.abs(x * c - z * s) * fx > depth + margin) continue;
    const along = x * dx + z * dz;
    if (!driverView && i > 0 && along > 0 && along < back * back &&
        Math.abs(x * dz - z * dx) < 1.15 * back && Math.abs(y) < 6) continue;
    for (let j = 0; j < CAR_INSTANCE; j++) packed[write++] = fleet[i + j];
  }
  return write / CAR_INSTANCE;
}

const PAINT = [237, 173, 31], GLASS = [26, 34, 44], TYRE = [14, 14, 16], TRIM = [22, 23, 26];
const VEHICLE = 13, REFLECTIVE = 3, MATTE = 0, NIGHT_LIGHT = 7, METAL = 9, TAIL_LIGHT = 14; // materials from FORMAT.md

export function carMesh() {
  const out = [];
  const tri = (kind, rgb, ...points) => { for (const p of points) out.push([...p, kind, ...rgb]); };
  const quad = (kind, rgb, a, b, c, d) => tri(kind, rgb, a, b, c, a, c, d);

  // Shoulder, swage and sill run the length of both sides. The lower edge
  // follows the arches, leaving room between each tyre and its painted lip.
  const sections = [[-2.19, .75, .31], [-2.04, .87, .29]];
  for (const axle of [-1.35, 1.35]) {
    for (let i = 0; i <= 8; i++) {
      const a = i * Math.PI / 8;
      sections.push([axle - .394 * Math.cos(a), .92, .315 + .424 * Math.sin(a)]);
    }
  }
  sections.push([2.04, .87, .29], [2.19, .75, .31]);
  const profile = ([z, w, low], s) => {
    const belt = .95 - Math.max(0, z - .85) * .115 - Math.max(0, -z - 1.85) * .12;
    return [[s * (w - .043), low, z], [s * w, belt - .08, z], [s * (w - .074), belt, z]];
  };
  for (let i = 1; i < sections.length; i++) {
    const start = sections[i - 1], end = sections[i];
    for (const side of [-1, 1]) {
      const a = profile(start, side), b = profile(end, side);
      for (let k = 0; k < 2; k++) quad(VEHICLE, PAINT, a[k], b[k], b[k + 1], a[k + 1]);
    }
    quad(VEHICLE, PAINT, profile(start, -1)[2], profile(start, 1)[2], profile(end, 1)[2], profile(end, -1)[2]);
  }

  // A continuous cabin with a crowned roof, pillars, and separate side glass.
  // The shader lifts and extends the roof for crossover instances only.
  const roof = [[-1.93, .925, .812], [-1.145, 1.398, .659], [-.77, 1.46, .634],
                [-.215, 1.456, .63], [.052, 1.399, .65], [.91, .929, .808]];
  const edge = (i, s) => [s * roof[i][2], roof[i][1], roof[i][0]];
  for (let i = 1; i < roof.length; i++) {
    const glass = i === 1 || i === roof.length - 1;
    quad(glass ? REFLECTIVE : VEHICLE, glass ? GLASS : PAINT,
         edge(i - 1, -1), edge(i - 1, 1), edge(i, 1), edge(i, -1));
  }
  for (const s of [-1, 1]) {
    const panel = (kind, rgb, a, b, c, d) => {
      const point = ([z, y]) => [s * (.817 - .313 * (y - .94)), y, z];
      quad(kind, rgb, ...[a, b, c, d].map(point));
    };
    const corner = [s * .813, .93, -.5];
    for (let i = 1; i < roof.length; i++) tri(VEHICLE, PAINT, corner, edge(i - 1, s), edge(i, s));
    panel(REFLECTIVE, GLASS, [-1.675, .991], [-1.098, 1.35], [-.57, 1.37], [-.595, .973]);
    panel(MATTE, TRIM, [-.595, .973], [-.57, 1.37], [-.475, 1.37], [-.488, .973]);
    panel(REFLECTIVE, GLASS, [-.488, .973], [-.475, 1.37], [.02, 1.355], [.747, .973]);
    const door = (z, y, extra = 0) => [s * (.922 + .075 * (y - .87) + extra), y, z];
    quad(MATTE, TRIM, door(-.602, .87), door(-.592, .87), door(-.609, .336), door(-.62, .336));
    quad(MATTE, TRIM, door(-.96, .36), door(.96, .36), door(.96, .27), door(-.96, .27));
    for (const z of [-1.186, -.35]) {
      quad(MATTE, [180, 179, 170], door(z, .81, .009), door(z + .173, .81, .009),
           door(z + .173, .78, .009), door(z, .78, .009));
    }
    // Mirror housing and silvered face pointing back to the driver.
    const mirror = (x, y, z) => [s * x, y, z];
    quad(MATTE, TRIM, mirror(.778, .966, .54), mirror(.79, 1.034, .56),
         mirror(.973, 1.066, .54), mirror(.987, .99, .532));
    quad(VEHICLE, PAINT, mirror(.85, 1.007, .495), mirror(1.027, 1.017, .506),
         mirror(1.02, 1.105, .51), mirror(.858, 1.105, .498));
    quad(REFLECTIVE, GLASS, mirror(.87, 1.019, .488), mirror(1.012, 1.028, .499),
         mirror(1.005, 1.093, .504), mirror(.87, 1.093, .493));
    for (const axle of [-1.35, 1.35]) {
      const wheel = (i, r, x) => [s * x, .34 + r * Math.sin(i * Math.PI / 8), axle + r * Math.cos(i * Math.PI / 8)];
      for (let i = 0; i < 16; i++) {
        quad(MATTE, TYRE, wheel(i, .34, .69), wheel(i, .34, .911),
             wheel(i + 1, .34, .911), wheel(i + 1, .34, .69));
        tri(MATTE, TYRE, wheel(i, 0, .911), wheel(i, .34, .911), wheel(i + 1, .34, .911));
        tri(METAL, i % 2 ? [80, 85, 92] : [191, 194, 199],
            wheel(i, 0, .917), wheel(i, .224, .917), wheel(i + 1, .224, .917));
      }
    }
  }

  // Tapered bumper corners, inset grille, separate light clusters and number plates.
  for (const end of [-1, 1]) {
    const face = (kind, rgb, x0, x1, y0, y1, depth) => {
      quad(kind, rgb, [x0, y0, end * depth], [x1, y0, end * depth],
           [x1, y1, end * depth], [x0, y1, end * depth]);
    };
    const section = end > 0 ? sections[sections.length - 1] : sections[0];
    const l = profile(section, -1), r = profile(section, 1);
    quad(VEHICLE, PAINT, l[0], r[0], r[1], l[1]);
    quad(VEHICLE, PAINT, l[1], r[1], r[2], l[2]);
    face(MATTE, TRIM, -.7, .7, .255, .385, 2.196);
    if (end > 0) face(MATTE, TRIM, -.395, .395, .38, .684, 2.198);
    const h = end > 0 ? .408 : .514;
    face(MATTE, TRIM, -.274, .274, h - .018, h + .143, 2.20);
    face(MATTE, [231, 232, 225], -.25, .25, h, h + .124, 2.207);
    // Seven-segment strokes keep the plate legible at chase-camera distance.
    const glyphs = ["bc", "abefg", "adef", "abcefg", "adefg", "abc", "abcdfg"];
    const strokes = { a: [0, 6, 4, 7], b: [3, 3, 4, 7], c: [3, 0, 4, 4],
      d: [0, 0, 4, 1], e: [0, 0, 1, 4], f: [0, 3, 1, 7], g: [0, 3, 4, 4] };
    glyphs.forEach((glyph, i) => {
      for (const ch of glyph) {
        const [x0, y0, x1, y1] = strokes[ch], x = (i - 3) * .059 - .024;
        face(MATTE, TRIM, end * (x + x0 * .012), end * (x + x1 * .012),
             h + .02 + y0 * .012, h + .02 + y1 * .012, 2.214);
      }
    });
    if (end < 0) {
      face(MATTE, TRIM, -.66, .66, .82, .844, 2.196);
      face(MATTE, [210, 212, 217], -.057, .057, .703, .758, 2.199);
      face(MATTE, TRIM, -.043, .043, .716, .744, 2.206);
    }
    for (const s of [-1, 1]) {
      if (end > 0) {
        face(MATTE, TRIM, .39 * s, .71 * s, .564, .694, 2.196);
        face(NIGHT_LIGHT, [225, 236, 255], .42 * s, .69 * s, .615, .677, 2.202);
      } else {
        face(MATTE, [65, 17, 23], .295 * s, .705 * s, .661, .811, 2.196);
        face(TAIL_LIGHT, [223, 18, 22], .33 * s, .694 * s, .749, .786, 2.206);
        face(TAIL_LIGHT, [192, 12, 18], .548 * s, .694 * s, .702, .751, 2.206);
        face(TAIL_LIGHT, [187, 22, 18], .503 * s, .655 * s, .336, .361, 2.206);
      }
    }
  }
  // Taper the contact patch beneath each bumper, clear of the tyres.
  quad(MATTE, [11, 12, 15], [-.865, .03, -1.61], [.865, .03, -1.61],
       [.865, .03, 1.61], [-.865, .03, 1.61]);
  for (const end of [-1, 1]) {
    quad(MATTE, [16, 17, 20], [-.865, .03, end * 1.61], [.865, .03, end * 1.61],
         [.67, .03, end * 2.014], [-.67, .03, end * 2.014]);
  }

  const mesh = new Int16Array(out.length * 8), bytes = new Uint8Array(mesh.buffer);
  out.forEach(([x, y, z, kind, r, g, b], i) => {
    mesh.set([Math.round(x * CAR_UNIT), Math.round(y * CAR_UNIT), Math.round(z * CAR_UNIT), kind], i * 8);
    bytes.set([r, g, b, 0], i * 16 + 12);
  });
  return mesh;
}
