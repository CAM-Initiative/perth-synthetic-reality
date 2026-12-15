// Run with: node --test 'tests/js/*.test.mjs'
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { newCar, stepCar, speedOf, gridBlocked, worldBlocked, streetViewURL } from '../../portable/drive.js';

const open = () => false;
const run = (car, input, seconds, blocked = open) => {
  for (let i = 0; i < seconds * 60; i++) stepCar(car, input, 1 / 60, blocked);
  return car;
};

test('Street View uses the same Perth grid and panorama framing as the native drive', () => {
  assert.equal(streetViewURL(newCar(945, -1108.9, -Math.PI / 2)),
    'https://www.google.com/maps/@?api=1&map_action=pano&viewpoint=-31.9500000%2C115.8650000&heading=270.00&pitch=0&fov=87');
  const url = new URL(streetViewURL(newCar(-945, 1108.9, 0)));
  assert.equal(url.searchParams.get('viewpoint'), '-31.9700000,115.8450000');
});

test('Street View reverses the browser yaw and wraps multiple revolutions', () => {
  for (const [turns, bearing] of [[0, 180], [0.25, 90], [0.5, 0], [-0.25, 270], [3.125, 135], [-2.375, 315]]) {
    const url = new URL(streetViewURL(newCar(0, 0, turns * 2 * Math.PI)));
    assert.equal(Number(url.searchParams.get('heading')), bearing);
  }
});

test('full throttle from rest builds speed and moves the car forward', () => {
  const car = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 3);
  assert.ok(speedOf(car) > 12 && speedOf(car) < 35, `speed ${speedOf(car)}`);
  assert.ok(car.z > 15, `z ${car.z}`);          // heading 0 faces +z
  assert.ok(Math.abs(car.x) < 1e-6);
});

test('the car coasts on its momentum when the throttle is released', () => {
  const car = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 3);
  const before = speedOf(car), z = car.z;
  run(car, { throttle: 0, steer: 0 }, 1);
  assert.ok(speedOf(car) < before && speedOf(car) > before * 0.5, `${before} -> ${speedOf(car)}`);
  assert.ok(car.z > z + before * 0.5);
});

test('top speed is limited', () => {
  const car = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 30);
  assert.ok(speedOf(car) <= 45.01 && speedOf(car) > 40, `top ${speedOf(car)}`);
});

test('0 to 100 km/h takes under 5 s, and the engine pulls less at high speed', () => {
  const car = newCar(0, 0, 0);
  let t = 0;
  while (speedOf(car) < 27.8 && t < 10) { stepCar(car, { throttle: 1, steer: 0 }, 1 / 60, open); t += 1 / 60; }
  assert.ok(t < 5, `0-100 in ${t.toFixed(2)} s`);
  const slow = speedOf(run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 0.5)) / 0.5;
  const fast = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 8);
  const v0 = speedOf(fast);
  run(fast, { throttle: 1, steer: 0 }, 0.5);
  assert.ok((speedOf(fast) - v0) / 0.5 < slow / 2, `accel ${slow} at rest, ${(speedOf(fast) - v0) / 0.5} at ${v0}`);
});

test('the handbrake slows the car and lets the rear slide in a turn', () => {
  const grip = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 3);
  const slide = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 3);
  run(grip, { throttle: 0, steer: 1 }, 0.6);
  run(slide, { throttle: 0, steer: 1, handbrake: true }, 0.6);
  assert.ok(speedOf(slide) < speedOf(grip) - 2, `${speedOf(slide)} vs ${speedOf(grip)}`);
  assert.ok(Math.abs(slide.lateral) > Math.abs(grip.lateral) * 2, `${slide.lateral} vs ${grip.lateral}`);
  assert.ok(slide.heading > grip.heading, 'the car turns tighter');
});

test('brake then reverse', () => {
  const car = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 2);
  run(car, { throttle: -1, steer: 0 }, 4);
  assert.ok(car.forward < 0, `forward speed ${car.forward}`);
});

test('steering turns a moving car but not a parked one', () => {
  const parked = run(newCar(0, 0, 0), { throttle: 0, steer: 1 }, 2);
  assert.equal(parked.heading, 0);
  const moving = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 2);
  run(moving, { throttle: 0.5, steer: 1 }, 1);
  assert.ok(moving.heading > 0.3, `heading ${moving.heading}`); // left steer turns towards +x
});

test('a sharp turn at speed slides before the tyres grip', () => {
  const car = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 4);
  stepCar(car, { throttle: 0, steer: 1 }, 1 / 60, open);
  run(car, { throttle: 0, steer: 1 }, 0.3);
  assert.ok(Math.abs(car.lateral) > 0.1, `lateral ${car.lateral}`);
  run(car, { throttle: 0, steer: 0 }, 2);
  assert.ok(Math.abs(car.lateral) < 0.05);
});

test('a building stops the car and it bounces back', () => {
  const wall = (x, z) => z > 20;
  const car = run(newCar(0, 0, 0), { throttle: 1, steer: 0 }, 5, wall);
  assert.ok(car.z <= 20 - 1, `z ${car.z}`);
  run(car, { throttle: 0, steer: 0 }, 0.2, wall);
  assert.ok(car.z <= 20 - 1);
});

test('the car slides along a wall it grazes at a shallow angle', () => {
  const wall = (x, z) => x > 3;
  const car = run(newCar(0, 0, 0.25), { throttle: 1, steer: 0 }, 4, wall);
  assert.ok(car.x <= 3 - 1, `x ${car.x}`);
  assert.ok(car.z > 25, `z ${car.z}`);
});

test('a car pressed into a wall at 45 degrees does not pass through it', () => {
  const wall = (x, z) => x > 10;
  const car = run(newCar(0, 0, Math.PI / 4), { throttle: 1, steer: 0 }, 6, wall);
  assert.ok(car.x <= 10 - 1, `x ${car.x}`);
});

test('gridBlocked reads packed cells and treats the outside as blocked', () => {
  // 16 x 2 grid at 1 m from (0, 0). Cell (row 1, col 3) is a building.
  const bits = new Uint8Array(4);
  const i = 1 * 16 + 3;
  bits[i >> 3] |= 1 << (7 - (i & 7));
  const grid = { bits, x_left: 0, z_top: 0, cols: 16, rows: 2, res: 1 };
  assert.equal(gridBlocked(grid, 3.5, 1.5), true);
  assert.equal(gridBlocked(grid, 4.5, 1.5), false);
  assert.equal(gridBlocked(grid, -1, 1), true);
  assert.equal(gridBlocked(grid, 5, 9), true);
});

test('the first grid that holds a point decides; outside every grid is blocked', () => {
  const empty = (x_left, cols) => ({ bits: new Uint8Array(cols), x_left, z_top: 0, cols, rows: 8, res: 1 });
  const detail = empty(0, 8);                      // x 0..8, all free
  detail.bits.fill(0xff, 0, 1);                    // row 0 is all building
  const wide = empty(-16, 32);                     // x -16..16, all free
  wide.bits.fill(0xff);                            // ...except it is all building
  const grids = [detail, wide];
  assert.equal(worldBlocked(grids, 4.5, 3.5), false); // detail says free; wide is not asked
  assert.equal(worldBlocked(grids, 4.5, 0.5), true);  // detail says building
  assert.equal(worldBlocked(grids, 12, 3.5), true);   // only wide holds it
  assert.equal(worldBlocked([detail, empty(-16, 32)], 12, 3.5), false);
  assert.equal(worldBlocked(grids, 40, 3.5), true);   // outside both
});
