import { test } from 'node:test';
import assert from 'node:assert/strict';
import { carMesh, CAR_UNIT } from '../../portable/car.js';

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
