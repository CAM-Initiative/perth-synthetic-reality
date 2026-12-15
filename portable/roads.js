// The place of the car on a road. A port of startOnRoad() of the mapz drive game
// (web/traffic.js). No WebGL here, so Node can test it (tests/js/roads.test.mjs).

// The distance from the centre line to the lane of the car, to the left of travel.
// Match road_mesh.py. Extra asphalt between the travel lanes and the measured
// kerbs does not add lanes or change where a car spawns.
export function laneOffset(road) {
  const span = road.travel ?? road.w;
  const lanes = road.lanes ?? Math.max(1, Math.round(span / 3.5)), width = span / lanes;
  if (lanes < 2) return road.oneway ? 0 : span / 4;
  return road.oneway ? (lanes % 2 ? 0 : width / 2) : (span - width) / 2;
}

// roads: the roads of drive.gz, each { oneway, w, p: [[x, z, y], ...] }.
// Gives a lane of the road nearest (x, z), facing the way of travel closest to (fx, fz).
// A one-way road is faced forwards only. d is the distance to the road. With no roads
// the result is null.
export function nearestRoad(roads, x, z, fx, fz) {
  let best = null;
  for (const road of roads) {
    for (let i = 1; i < road.p.length; i++) {
      const [x0, z0] = road.p[i - 1], [x1, z1] = road.p[i];
      const seg = Math.hypot(x1 - x0, z1 - z0);
      if (seg <= 0) continue;
      const tx = (x1 - x0) / seg, tz = (z1 - z0) / seg;
      const t = Math.min(Math.max((x - x0) * tx + (z - z0) * tz, 0), seg);
      const px = x0 + tx * t, pz = z0 + tz * t, d = Math.hypot(px - x, pz - z);
      if (!best || d < best.d) best = { d, road, px, pz, tx, tz };
    }
  }
  if (!best) return null;
  const { road, px, pz, d } = best;
  const dir = road.oneway || best.tx * fx + best.tz * fz >= 0 ? 1 : -1;
  const tx = best.tx * dir, tz = best.tz * dir, lane = laneOffset(road);
  // Left of travel, seen from above with north up (x east, z south), is (tz, -tx).
  return { x: px + tz * lane, z: pz - tx * lane, heading: Math.atan2(tx, tz), d };
}
