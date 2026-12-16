import { test } from 'node:test';
import assert from 'node:assert/strict';
import { carMesh, placeCar, visibleCars, CAR_INSTANCE, CAR_UNIT, PAINTS } from '../../portable/car.js';

// The viewer's vertex: int16 x, y, z, material, u, v and four colour bytes (16 bytes).
const mesh = carMesh();
const vertices = [];
for (let i = 0; i < mesh.length; i += 8) {
  vertices.push({ x: mesh[i] / CAR_UNIT, y: mesh[i + 1] / CAR_UNIT, z: mesh[i + 2] / CAR_UNIT, kind: mesh[i + 3] });
}
const colours = new Uint8Array(mesh.buffer);
const rgb = i => [...colours.subarray(i * 16 + 12, i * 16 + 15)];
const range = axis => [Math.min(...vertices.map(v => v[axis])), Math.max(...vertices.map(v => v[axis]))];

test('the mesh is a list of whole triangles, one material for each triangle', () => {
  assert.ok(vertices.length > 0 && vertices.length % 3 === 0);
  for (let i = 0; i < vertices.length; i += 3) {
    assert.ok(vertices[i].kind === vertices[i + 1].kind && vertices[i].kind === vertices[i + 2].kind);
    assert.ok(vertices[i].kind >= 0 && vertices[i].kind <= 14);
  }
});

test('the car is the size of a hatchback, centred on its origin, with its wheels on the ground', () => {
  const [x0, x1] = range('x'), [y0, y1] = range('y'), [z0, z1] = range('z');
  assert.ok(x1 - x0 > 1.6 && x1 - x0 < 2.1 && Math.abs(x0 + x1) < 0.01, `width ${x0}..${x1}`);
  assert.ok(z1 - z0 > 4 && z1 - z0 < 4.6 && Math.abs(z0 + z1) < 0.1, `length ${z0}..${z1}`);
  assert.ok(y0 === 0 && y1 > 1.3 && y1 < 1.6, `height ${y0}..${y1}`);
});

test('the front is +z: white lamps at the front and red lamps at the rear', () => {
  const coloured = vertices.map((v, i) => ({ ...v, rgb: rgb(i) }));
  const headlamps = coloured.filter(v => v.kind === 7);       // material 7 lights up at night
  assert.ok(headlamps.length > 0 && headlamps.every(v => v.z > 2 && v.rgb[2] > 200), 'white at the front');
  const red = coloured.filter(v => v.rgb[0] > 150 && v.rgb[1] < 40 && v.rgb[2] < 40);
  assert.ok(red.length > 0 && red.every(v => v.z < -2), 'red at the rear');
});

test('the body is vehicle paint, so the viewer can give each car its own colour', () => {
  const paint = vertices.filter(v => v.kind === 13);
  assert.ok(paint.length >= 30, `${paint.length} paint vertices`);
  assert.ok(paint.every(v => v.y >= 0.25), 'no paint on the road');
});

test('the car has dark bumpers at the front and at the rear, and a hub on each wheel', () => {
  const coloured = vertices.map((v, i) => ({ ...v, rgb: rgb(i) }));
  const dark = coloured.filter(v => v.kind === 0 && Math.max(...v.rgb) < 50 && v.y > 0.2 && v.y < 0.65);
  assert.ok(dark.some(v => v.z > 2.1) && dark.some(v => v.z < -2.1), 'bumpers past the body');
  const hubs = coloured.filter(v => v.kind === 9);          // material 9 is bright metal
  const corners = new Set(hubs.map(v => `${Math.sign(v.x)},${Math.sign(v.z)}`));
  assert.equal(corners.size, 4);
  assert.ok(hubs.every(v => Math.abs(v.x) > 0.9 && v.y > 0.1 && v.y < 0.6));
});

test('placeCar writes the place, the slope and the paint of a car', () => {
  const out = new Float32Array(2 * CAR_INSTANCE);
  const ground = (x, z) => 5 + 0.1 * z;                      // the land climbs to the south
  placeCar(out, 1, { x: 10, z: 20, heading: 0 }, ground, [0.5, 0.25, 1]);
  assert.ok(out.subarray(0, CAR_INSTANCE).every(v => v === 0));
  const want = [10, 7, 20, 0, 0.1, 0, 0.5, 0.25, 1, 0];      // heading 0 faces +z: up the slope
  out.subarray(CAR_INSTANCE).forEach((v, i) => assert.ok(Math.abs(v - want[i]) < 1e-5, `${i}: ${v}`));
  placeCar(out, 0, { x: 10, z: 20, heading: Math.PI / 2 }, ground, PAINTS[0]);
  assert.ok(Math.abs(out[4]) < 1e-5 && Math.abs(out[5] + 0.1) < 1e-5, `slope ${out[4]}, ${out[5]}`);
});

test('there are some paint colours for the traffic, each a red, green and blue from 0 to 1', () => {
  assert.ok(PAINTS.length >= 6);
  assert.ok(PAINTS.every(p => p.length === 3 && p.every(c => c >= 0 && c <= 1)));
});

test('the shared car mesh has doors, mirrored glass and intact triangles after packing', () => {
  assert.ok(vertices.length / 3 < 800, 'keep the single instanced mesh light');
  for (const s of [-1, 1]) {
    const glass = vertices.filter(v => v.kind === 3 && s * v.x > .8);
    assert.ok(glass.some(v => s * v.x > 1), 'wing mirror');
    assert.ok(glass.some(v => v.z < -.5 && v.y > .96), 'rear door glass');
    assert.ok(glass.some(v => v.z > .65 && v.y > .96), 'front door glass');
  }
  for (let i = 0; i < vertices.length; i += 3) {
    const [p, q, r] = vertices.slice(i, i + 3);
    const [x, y, z] = ['x', 'y', 'z'].map(k => q[k] - p[k]);
    const [a, b, c] = ['x', 'y', 'z'].map(k => r[k] - p[k]);
    assert.ok(Math.hypot(y*c-z*b, z*a-x*c, x*b-y*a) > 0, 'nonzero area');
  }
});

test('visible cars preserve paint and roof flags across culling and a camera reversal', () => {
  const cars = [[0, -9], [0, -5], [3, -5], [0, 7], [40, -9], [11, -9]];
  const fleet = new Float32Array(CAR_INSTANCE * cars.length);
  const packed = new Float32Array(fleet.length);
  cars.forEach(([x,z], i) => placeCar(fleet, i, { x, z, heading: 0 }, () => 0, PAINTS[i], i === 2));
  // Player, queued car, passing crossover, behind camera, outside view, just inside margin.
  const n = visibleCars(fleet, packed, [0, 3, 0], 0, 1, 0, 1, 1);
  assert.equal(n, 3);
  for (const [i, source] of [0, 2, 5].entries()) {
    assert.deepEqual(packed.slice(i * CAR_INSTANCE, (i + 1) * CAR_INSTANCE),
                     fleet.slice(source * CAR_INSTANCE, (source + 1) * CAR_INSTANCE));
  }
  assert.equal(packed[2 * CAR_INSTANCE - 1], 1);
  assert.equal(visibleCars(fleet, packed, [0, 3, 0], 0, -1, 0, 1, 1), 1);
  assert.equal(packed[2], 7);
});
