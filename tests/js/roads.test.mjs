// Run with: node --test tests/js/*.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { nearestRoad } from '../../portable/roads.js';

// A plus-shaped junction at (0, 0). The east arm is one-way out of the junction.
// The points hold a height too, as in drive.gz.
const ROADS = [
  { a: 0, b: 1, p: [[0, 0, 2], [100, 0, 2]], oneway: true, w: 7 },
  { a: 2, b: 0, p: [[-100, 0, 2], [0, 0, 2]], oneway: false, w: 7 },
  { a: 0, b: 3, p: [[0, 0, 2], [0, 100, 2]], oneway: false, w: 7 },
  { a: 4, b: 0, p: [[0, -100, 2], [0, 0, 2]], oneway: false, w: 7 },
];

test('the car goes to the nearest road, in the left lane, and faces the way that it looked', () => {
  const east = nearestRoad(ROADS, -50, 6, 1, 0.2);               // near the west arm, looking east
  assert.ok(Math.abs(east.x + 50) < 0.5, `x ${east.x}`);
  assert.ok(Math.abs(east.z + 1.75) < 0.01, `z ${east.z}`);      // east-bound: left is -z
  assert.ok(Math.abs(east.heading - Math.PI / 2) < 1e-6);
  assert.ok(Math.abs(east.d - 6) < 1e-6, `d ${east.d}`);         // 6 m from the centre line
  const west = nearestRoad(ROADS, -50, 6, -1, 0);                // same place, looking west
  assert.ok(Math.abs(west.z - 1.75) < 0.01, `z ${west.z}`);
  assert.ok(Math.abs(Math.sin(west.heading) + 1) < 1e-6);
});

test('a one-way road is driven forwards only', () => {
  const oneway = nearestRoad(ROADS, 50, 3, -1, 0);               // one-way east arm, looking west
  assert.ok(Math.abs(oneway.heading - Math.PI / 2) < 1e-6);
  assert.ok(Math.abs(oneway.z + 1.75) < 0.01, `z ${oneway.z}`);  // the left lane of 2
});

test('William Street kerbs include edge space outside the two travel lanes', () => {
  const street = { ...ROADS[1], w: 12.6, lanes: 2, travel: 7 };
  for (const dir of [-1, 1]) {
    const spawn = nearestRoad([street], -50, 6, dir, 0);
    assert.equal(spawn.z, -dir * 1.75);
  }
});

// road_mesh.py paints a line between lanes of about 3.5 m, so the car goes between the lines.
test('on a road with more than two lanes the car goes to the middle of a lane', () => {
  const wide = w => [{ p: [[0, 0, 2], [100, 0, 2]], oneway: false, w }];
  assert.ok(Math.abs(nearestRoad(wide(14), 50, 0, 1, 0).z + 5.25) < 0.01);   // the kerb lane of 4
  assert.ok(Math.abs(nearestRoad(wide(14), 50, 0, -1, 0).z - 5.25) < 0.01);
  assert.ok(Math.abs(nearestRoad(wide(10.5), 50, 0, 1, 0).z + 3.5) < 0.01);  // the kerb lane of 3
  const oneway = w => [{ p: [[0, 0, 2], [100, 0, 2]], oneway: true, w }];
  assert.ok(Math.abs(nearestRoad(oneway(14), 50, 0, 1, 0).z + 1.75) < 0.01); // 4 lanes: left of the middle line
  assert.ok(Math.abs(nearestRoad(oneway(10.5), 50, 0, 1, 0).z) < 0.01);      // 3 lanes: the middle lane
});

test('a point past the end of a road goes to the end of the road', () => {
  const end = nearestRoad([ROADS[0]], 130, 40, 1, 0);
  assert.ok(Math.abs(end.x - 100) < 1e-6 && Math.abs(end.d - 50) < 1e-6, `x ${end.x} d ${end.d}`);
});

test('with no roads there is no place for the car', () => {
  assert.equal(nearestRoad([], 0, 0, 1, 0), null);
});
