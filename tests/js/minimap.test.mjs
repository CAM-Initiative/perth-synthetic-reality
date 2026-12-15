import { test } from 'node:test';
import assert from 'node:assert/strict';
import { fromMinimap, minimapMatrix, northUp, toMinimap } from '../../portable/minimap.js';

// A 200 px minimap at 2 m per pixel, over a 1 m map image whose top-left is scene (-500, -400).
const view = { size: 200, metresPerPixel: 2, rect: [-500, -400, 500, 400], res: 1 };
const near = (a, b) => Math.abs(a - b) < 1e-9;
const at = (car, x, z) => toMinimap(x, z, car, view);

for (const heading of [0, 1, Math.PI, -2.5]) {
  const car = { x: 30, z: -20, heading };
  const fwd = [Math.sin(heading), Math.cos(heading)];
  const left = [Math.cos(heading), -Math.sin(heading)]; // steering left turns towards this side

  test(`the car is at the centre (heading ${heading})`, () => {
    const [sx, sy] = at(car, car.x, car.z);
    assert.ok(near(sx, 100) && near(sy, 100));
  });

  test(`the road ahead is straight up, at the map scale (heading ${heading})`, () => {
    const [sx, sy] = at(car, car.x + fwd[0] * 100, car.z + fwd[1] * 100);
    assert.ok(near(sx, 100) && near(sy, 50), `${sx}, ${sy}`);
  });

  test(`the car's left side is to the left (heading ${heading})`, () => {
    const [sx, sy] = at(car, car.x + left[0] * 40, car.z + left[1] * 40);
    assert.ok(near(sx, 80) && near(sy, 100), `${sx}, ${sy}`);
  });
}

test('the canvas matrix maps image pixels to the same place as toMinimap', () => {
  const car = { x: 30, z: -20, heading: 0.7 };
  const [a, b, c, d, e, f] = minimapMatrix(car, view);
  const [x, z] = [75, 10];
  const u = (x - view.rect[0]) / view.res, v = (z - view.rect[1]) / view.res;
  const [sx, sy] = toMinimap(x, z, car, view);
  assert.ok(near(a * u + c * v + e, sx) && near(b * u + d * v + f, sy));
});

test('fromMinimap turns a minimap pixel back into the scene point under it', () => {
  const car = { x: 30, z: -20, heading: -1.1 };
  const [px, py] = toMinimap(75, 10, car, view);
  const [x, z] = fromMinimap(px, py, car, view);
  assert.ok(Math.abs(x - 75) < 1e-6 && Math.abs(z - 10) < 1e-6, `${x}, ${z}`);
});

test('a north-up map has east to the right and north at the top', () => {
  const pose = northUp({ x: 30, z: -20, heading: 2 });
  const [ex, ey] = toMinimap(130, -20, pose, view);   // 100 m east
  const [nx, ny] = toMinimap(30, -120, pose, view);   // 100 m north (-z)
  assert.ok(near(ex, 150) && near(ey, 100), `east ${ex}, ${ey}`);
  assert.ok(near(nx, 100) && near(ny, 50), `north ${nx}, ${ny}`);
});
