// Car physics for the drive mode, from the mapz drive game. No WebGL here, so Node can test
// it (tests/js/drive.test.mjs).
//
// Heading 0 faces +z. The forward vector is (sin h, cos h) and the side vector is (cos h, -sin h).
// The car keeps its velocity in its own frame: `forward` and `lateral` in m/s. When the car turns,
// the old velocity is carried into the new frame, so a fast turn makes the car slide sideways
// until the tyres grip again.

export const CAR = {
  accel: 10,         // m/s² at full throttle, at low speed (traction limit)
  power: 300,        // W/kg: at speed the engine gives power / speed (0-100 km/h in about 3 s)
  aero: 0.0033,      // air drag in m/s² per (m/s)²; balances the power at about 160 km/h
  brake: 14,         // m/s² when braking against the motion
  reverse: 4,        // m/s² in reverse
  maxSpeed: 45,      // m/s (about 160 km/h)
  maxReverse: 7,
  rolling: 1.2,      // m/s² lost when coasting (tyres)
  grip: 12,          // how fast sideways sliding dies away, per second
  handbrake: 7,      // m/s² of braking with the handbrake on
  handbrakeGrip: 1.5, // grip with the rear wheels locked
  wheelbase: 2.7,    // m
  maxSteer: 0.55,    // rad of wheel angle at walking pace; less at speed
  steerFade: 10,     // m/s; the wheel angle halves at this speed (25 with the handbrake on)
  steerRate: 5,      // how fast the wheel follows the key, per second
  radius: 1.2,       // m; collision circle around the car centre
  bounce: 0.3,       // fraction of the speed kept, reversed, after a hit
};
const SUBSTEP = 1 / 120;
const PROBES = Array.from({ length: 8 }, (_, i) => [Math.cos(i * Math.PI / 4), Math.sin(i * Math.PI / 4)]);

export function newCar(x, z, heading) {
  return { x, z, heading, forward: 0, lateral: 0, steer: 0 };
}

export const speedOf = car => Math.hypot(car.forward, car.lateral);

// Invert the local grid (FORMAT.md). The browser car turns left from south,
// whereas a Street View compass turns clockwise from north.
export function streetViewURL({ x, z, heading }) {
  const lat = -31.96 - z / 110890;
  const lon = 115.855 + x / 94500;
  const degrees = 180 - heading * 180 / Math.PI;
  const compass = ((degrees % 360) + 360) % 360;
  const params = new URLSearchParams({
    api: "1", map_action: "pano",
    viewpoint: `${lat.toFixed(7)},${lon.toFixed(7)}`,
    heading: compass.toFixed(2), pitch: "0", fov: "87",
  });
  return `https://www.google.com/maps/@?${params}`;
}

// input: { throttle: -1..1 (up is +1), steer: -1..1 (left is +1) }. blocked(x, z) -> true for a building or water.
export function stepCar(car, input, dt, blocked) {
  const n = Math.max(1, Math.ceil(dt / SUBSTEP));
  for (let i = 0; i < n; i++) substep(car, input, dt / n, blocked);
  return car;
}

function substep(car, { throttle, steer, handbrake = false }, dt, blocked) {
  // The wheel follows the key smoothly.
  const ds = steer - car.steer, maxDs = CAR.steerRate * dt;
  car.steer += Math.abs(ds) <= maxDs ? ds : Math.sign(ds) * maxDs;

  // Turn (bicycle model), then carry the velocity into the new frame. With the rear wheels
  // locked the car rotates more for the same wheel angle.
  const fade = handbrake ? 25 : CAR.steerFade;
  const wheel = car.steer * CAR.maxSteer / (1 + Math.abs(car.forward) / fade);
  const turn = car.forward * Math.tan(wheel) / CAR.wheelbase * dt;
  if (turn !== 0) {
    const c = Math.cos(turn), s = Math.sin(turn);
    const f = car.forward * c + car.lateral * s;
    car.lateral = -car.forward * s + car.lateral * c;
    car.forward = f;
    car.heading += turn;
  }

  // Engine (traction-limited, then power-limited), brakes, air drag and rolling resistance.
  let f = car.forward;
  const engine = Math.min(CAR.accel, CAR.power / Math.max(Math.abs(f), 1));
  if (throttle > 0) f += (f < 0 ? CAR.brake : engine) * throttle * dt;
  else if (throttle < 0) f -= (f > 0.5 ? CAR.brake : CAR.reverse) * -throttle * dt;
  f -= Math.sign(f) * CAR.aero * f * f * dt;
  const slow = (!throttle ? CAR.rolling : 0) + (handbrake ? CAR.handbrake : 0);
  if (slow) {
    const r = slow * dt;
    f = Math.abs(f) <= r ? 0 : f - Math.sign(f) * r;
  }
  car.forward = Math.min(CAR.maxSpeed, Math.max(-CAR.maxReverse, f));
  car.lateral *= Math.exp(-(handbrake ? CAR.handbrakeGrip : CAR.grip) * dt);

  // Move, with collisions against the building grid.
  const sh = Math.sin(car.heading), ch = Math.cos(car.heading);
  let vx = car.forward * sh + car.lateral * ch;
  let vz = car.forward * ch - car.lateral * sh;
  const nx = car.x + vx * dt, nz = car.z + vz * dt;
  const hit = (x, z) => blocked(x, z) || PROBES.some(([px, pz]) => blocked(x + px * CAR.radius, z + pz * CAR.radius));
  if (!hit(nx, nz)) { car.x = nx; car.z = nz; }
  else if (!hit(nx, car.z)) { car.x = nx; vz *= -CAR.bounce; }   // slide along an east-west wall
  else if (!hit(car.x, nz)) { car.z = nz; vx *= -CAR.bounce; }   // slide along a north-south wall
  else { vx *= -CAR.bounce; vz *= -CAR.bounce; }
  car.forward = vx * sh + vz * ch;
  car.lateral = vx * ch - vz * sh;
}

// The blocked-cell grid from collision.py: one bit per cell, row by row, most significant bit first.
// Everything outside the grid counts as blocked, so the car stays in the mapped area.
export function gridBlocked(grid, x, z) {
  const col = Math.floor((x - grid.x_left) / grid.res);
  const row = Math.floor((z - grid.z_top) / grid.res);
  if (col < 0 || row < 0 || col >= grid.cols || row >= grid.rows) return true;
  const i = row * grid.cols + col;
  return ((grid.bits[i >> 3] >> (7 - (i & 7))) & 1) === 1;
}

// Several grids, most detailed first: the first one that holds the point decides.
export function worldBlocked(grids, x, z) {
  for (const g of grids) {
    if (x >= g.x_left && z >= g.z_top && x < g.x_left + g.cols * g.res && z < g.z_top + g.rows * g.res) {
      return gridBlocked(g, x, z);
    }
  }
  return true;
}
