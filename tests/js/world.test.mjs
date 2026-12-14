// Run with: node --test tests/js/*.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { HIDDEN, ROAD_VERTEX, hiddenTriangles, parseDrive, heightAt, freeSpot, openHeading, chaseTarget, ease, viewAngles } from '../../portable/world.js';
import { gridBlocked } from '../../portable/drive.js';

// The layout that portable/collision.py writes: header length, JSON header, packed cells, heights.
function driveFile(head, bits, heights, mesh = new Uint8Array(0)) {
  const json = new TextEncoder().encode(JSON.stringify(head));
  const out = new Uint8Array(4 + json.length + bits.length + heights.length * 2 + mesh.length);
  out.set(mesh, out.length - mesh.length);
  const view = new DataView(out.buffer);
  view.setUint32(0, json.length, true);
  out.set(json, 4);
  out.set(bits, 4 + json.length);
  heights.forEach((h, i) => view.setUint16(4 + json.length + bits.length + i * 2, h, true));
  return out;
}

const head = {
  grid: { x_left: -8, z_top: 0, cols: 16, rows: 2, res: 1 },
  height: { x_left: -8, z_top: 0, cols: 4, rows: 1, res: 4, scale: 64 },
  start: [1, 2, 0.5],
};

test('parseDrive reads the header, the packed cells and the heights', () => {
  const bits = new Uint8Array(4);
  const i = 1 * 16 + 3;                       // row 1, column 3 is a building
  bits[i >> 3] |= 1 << (7 - (i & 7));
  for (const pad of ['', ' ']) {              // an odd header length must not break the uint16 view
    const world = parseDrive(driveFile({ ...head, pad }, bits, [64, 128, 640, 0]));
    assert.deepEqual(world.start, [1, 2, 0.5]);
    assert.equal(gridBlocked(world.grid, -4.5, 1.5), true);
    assert.equal(gridBlocked(world.grid, -3.5, 1.5), false);
    assert.deepEqual([...world.height.data], [64, 128, 640, 0]);
  }
});

test('parseDrive refuses a file that is too short for its grid', () => {
  assert.throws(() => parseDrive(driveFile(head, new Uint8Array(4), [64])), /Incomplete/);
});

test('parseDrive reads the roads and the vertices of the road layer', () => {
  const roads = [{ a: 0, b: -1, oneway: true, w: 7, p: [[0, 0, 2], [6, 0, 2.5]] }];
  const mesh = Uint8Array.from({ length: 2 * ROAD_VERTEX }, (_, i) => i);
  const heights = [64, 128, 640, 0];
  const world = parseDrive(driveFile({ ...head, roads, mesh: 2 }, new Uint8Array(4), heights, mesh));
  assert.deepEqual(world.roads, roads);
  assert.deepEqual([...new Uint8Array(world.roadMesh)], [...mesh]);
  assert.throws(() => parseDrive(driveFile({ ...head, mesh: 3 }, new Uint8Array(4), heights, mesh)), /Incomplete/);
});

test('parseDrive gives no roads for a file without them', () => {
  const world = parseDrive(driveFile(head, new Uint8Array(4), [64, 128, 640, 0]));
  assert.deepEqual(world.roads, []);
  assert.equal(world.roadMesh.byteLength, 0);
  assert.deepEqual([world.parked, world.hidden.length], [[], 0]);
});

test('parseDrive reads the parked cars and the bits of the hidden triangles', () => {
  const mesh = new Uint8Array(ROAD_VERTEX), bits = Uint8Array.from([0b10010000, 0b10000000]);
  const tail = Uint8Array.from([...mesh, ...bits]);
  const extra = { mesh: 1, hidden: 9, parked: [[3, 4, 0.5]] };
  const world = parseDrive(driveFile({ ...head, ...extra }, new Uint8Array(4), [64, 128, 640, 0], tail));
  assert.deepEqual(world.parked, [[3, 4, 0.5]]);
  assert.deepEqual([...world.hidden], [...bits]);
  assert.throws(() => parseDrive(driveFile({ ...head, ...extra }, new Uint8Array(4), [64, 128, 640, 0], mesh)), /Incomplete/);
});

test('hiddenTriangles sets a flag in the material of each vertex of a hidden triangle', () => {
  const vertices = new Int16Array(3 * 3 * 8).fill(7);       // three triangles, 8 int16 for a vertex
  vertices[3] = 16 | 13;                                    // triangle 0, vertex 0: Civic Heart paint
  hiddenTriangles(vertices, Uint8Array.from([0b10100000]), 3);
  assert.deepEqual([vertices[3], vertices[11], vertices[19]], [HIDDEN | 16 | 13, HIDDEN | 7, HIDDEN | 7]);
  assert.deepEqual([vertices[27], vertices[51]], [7, HIDDEN | 7]);
  assert.equal(vertices[2], 7);                             // the positions do not change
});

const height = { x_left: 0, z_top: 0, cols: 3, rows: 2, res: 4, scale: 64, data: Uint16Array.from([64, 128, 128, 64, 128, 640]) };

test('heightAt gives the cell height at a cell centre', () => {
  assert.equal(heightAt(height, 2, 2), 1);
  assert.equal(heightAt(height, 10, 6), 10);
});

test('heightAt blends between cell centres', () => {
  assert.equal(heightAt(height, 4, 2), 1.5);          // halfway from 1 m to 2 m
  assert.equal(heightAt(height, 10, 4), 6);           // halfway from 2 m to 10 m
});

test('heightAt holds the edge height outside the grid', () => {
  assert.equal(heightAt(height, -50, 2), 1);
  assert.equal(heightAt(height, 99, 99), 10);
});

test('freeSpot keeps a point with room for the car and moves a point in a building to the street', () => {
  const blocked = (x, z) => x > 10;                    // a wall along x = 10
  assert.deepEqual(freeSpot(blocked, 2, 5), [2, 5]);
  const [x, z] = freeSpot(blocked, 14, 5);
  assert.ok(x <= 10 - 2.5 && Math.hypot(x - 14, z - 5) < 10, `${x}, ${z}`);
  assert.equal(freeSpot(() => true, 0, 0), null);
});

test('the chase camera sits behind and above the car and looks ahead of it', () => {
  const { eye, look } = chaseTarget({ x: 100, z: 50, heading: Math.PI / 2 }, 7); // heading pi/2 faces +x
  assert.ok(Math.abs(eye[0] - 91) < 1e-9 && Math.abs(eye[2] - 50) < 1e-9, `${eye}`);
  assert.ok(eye[1] > 7 + 2 && look[1] > 7 && look[1] < eye[1]);
  assert.ok(look[0] > 100);
});

test('the chase camera moves in when a wall is behind the car', () => {
  const wall = (x, z) => z < -4;                       // the car faces +z, so the wall is 4 m behind it
  const { eye } = chaseTarget({ x: 0, z: 0, heading: 0 }, 0, wall);
  assert.ok(eye[2] > -4 && eye[2] <= -2.5, `${eye}`);
});

test('openHeading faces the car along the street, nearest to its old heading', () => {
  const street = (x, z) => Math.abs(x) > 5;            // a north-south street, 10 m wide
  const h = openHeading(street, 0, 0, 1.2);
  assert.ok(Math.abs(Math.sin(h)) < 1e-9 && Math.cos(h) > 0, `heading ${h}`);
  assert.ok(Math.cos(openHeading(street, 0, 0, 2.5)) < 0);
});

test('ease moves a point a fraction of the way to its target', () => {
  assert.deepEqual(ease([0, 10, 0], [10, 20, -10], 0.5), [5, 15, -5]);
  assert.deepEqual(ease([0, 10, 0], [10, 20, -10], 1), [10, 20, -10]);
});

test('viewAngles give the viewer a forward vector from the eye to the look point', () => {
  const eye = [3, 20, -4], look = [40, 2, 15];
  const { s, c, a, b } = viewAngles(eye, look);
  const d = look.map((v, i) => v - eye[i]);
  const len = Math.hypot(...d);
  const forward = [-s * b, -a, -c * b];                // the same expression as in viewer.js
  forward.forEach((f, i) => assert.ok(Math.abs(f - d[i] / len) < 1e-9, `${forward} vs ${d}`));
  assert.ok(Math.abs(s * s + c * c - 1) < 1e-9 && Math.abs(a * a + b * b - 1) < 1e-9);
});
