// Simulation-only navigation on the existing cut, directed road graph.
// Road labels are spatially matched separately, never used as topology.
export const scenePoint = (lat, lon) => ({ x: (lon - 115.855) * 94500, z: (-31.96 - lat) * 110890 });
export const sceneCoordinates = (x, z) => ({ lat: -31.96 - z / 110890, lon: 115.855 + x / 94500 });
const distance = (p, q) => Math.hypot(p[0] - q[0], p[1] - q[1]);
const norm = (a) => Math.atan2(Math.sin(a), Math.cos(a));
const limit = (a, lo, hi) => Math.min(hi, Math.max(lo, a));

function project(p, a, b) {
  const dx = b[0] - a[0], dz = b[1] - a[1], len = Math.hypot(dx, dz);
  const t = len ? limit(((p[0] - a[0]) * dx + (p[1] - a[1]) * dz) / (len * len), 0, 1) : 0;
  const point = [a[0] + t * dx, a[1] + t * dz];
  return { point, t, len, d: distance(p, point), heading: Math.atan2(dx, dz) };
}

export function snapToNetwork(net, point, maxDistance = 120, heading = null) {
  let best = null, score = Infinity;
  net.edges.forEach((e, edge) => {
    if (e.length < 0.5) return;
    for (let i = 1; i < e.p.length; i++) {
      const p = project(point, e.p[i - 1], e.p[i]);
      if (p.d > maxDistance) continue;
      let penalty = 0;
      if (heading !== null) {
        const angle = Math.abs(norm(heading - p.heading));
        penalty = (e.oneway ? angle : Math.min(angle, Math.PI - angle)) * 4;
      }
      if (p.d + penalty < score) {
        score = p.d + penalty; best = { ...p, edge, along: e.cum[i - 1] + p.t * p.len };
      }
    }
  });
  return best;
}

function pointAt(e, along) {
  let i = 1;
  while (i < e.cum.length - 1 && e.cum[i] < along) i++;
  const span = e.cum[i] - e.cum[i - 1];
  const t = span ? limit((along - e.cum[i - 1]) / span, 0, 1) : 0;
  return [e.p[i - 1][0] + (e.p[i][0] - e.p[i - 1][0]) * t,
          e.p[i - 1][1] + (e.p[i][1] - e.p[i - 1][1]) * t];
}

function sliceEdge(e, start, end) {
  const lo = Math.min(start, end), hi = Math.max(start, end);
  const points = [pointAt(e, lo)];
  for (let i = 1; i < e.p.length - 1; i++) {
    if (e.cum[i] > lo && e.cum[i] < hi) points.push(e.p[i].slice(0, 2));
  }
  points.push(pointAt(e, hi));
  return end < start ? points.reverse() : points;
}

// Dijkstra, including partial edges at both endpoints. A cut end retains its own
// node from buildNetwork(), and one-way edges are only traversable forwards.
export function routeBetween(net, start, goal, label = () => "") {
  if (!start || !goal) return null;
  const a = net.edges[start.edge], b = net.edges[goal.edge];
  const costs = new Float64Array(net.out.length).fill(Infinity);
  const parent = Array(net.out.length).fill(null), done = new Uint8Array(net.out.length);
  let best = Infinity, last = null, direct = null;
  const choice = (edge, from, to) => ({ edge, from, to });
  const addStart = (node, cost, leg) => {
    if (cost < costs[node]) { costs[node] = cost; parent[node] = { prev: -1, leg }; }
  };
  addStart(a.b, a.length - start.along, choice(start.edge, start.along, a.length));
  if (!a.oneway) addStart(a.a, start.along, choice(start.edge, start.along, 0));
  if (start.edge === goal.edge && (!a.oneway || goal.along >= start.along)) {
    best = Math.abs(goal.along - start.along);
    direct = [choice(start.edge, start.along, goal.along)];
  }
  const ends = [{ node: b.a, cost: goal.along, leg: choice(goal.edge, 0, goal.along) }];
  if (!b.oneway) ends.push({ node: b.b, cost: b.length - goal.along, leg: choice(goal.edge, b.length, goal.along) });
  for (;;) {
    let node = -1, min = best;
    for (let i = 0; i < costs.length; i++) if (!done[i] && costs[i] < min) { node = i; min = costs[i]; }
    if (node < 0) break;
    done[node] = 1;
    for (const end of ends) {
      if (end.node === node && min + end.cost < best) {
        best = min + end.cost; last = end; direct = null;
      }
    }
    for (const next of net.out[node]) {
      const e = net.edges[next.edge], to = next.dir === 1 ? e.b : e.a;
      if (min + e.length >= costs[to]) continue;
      costs[to] = min + e.length;
      parent[to] = { prev: node, leg: choice(next.edge, next.dir === 1 ? 0 : e.length, next.dir === 1 ? e.length : 0) };
    }
  }
  if (!direct && !last) return null;
  const legs = direct ?? (() => {
    const reverse = [last.leg];
    for (let i = last.node; i !== -1; i = parent[i].prev) reverse.push(parent[i].leg);
    return reverse.reverse();
  })();
  const points = [], segments = [], turns = [];
  let total = 0, previous = null;
  for (const leg of legs) {
    if (Math.abs(leg.to - leg.from) < .01) continue;
    const e = net.edges[leg.edge], path = sliceEdge(e, leg.from, leg.to);
    const name = label(pointAt(e, (leg.from + leg.to) / 2), Math.atan2(path.at(-1)[0] - path[0][0], path.at(-1)[1] - path[0][1]));
    const sample = Math.min(10, Math.abs(leg.to - leg.from));
    const nearStart = pointAt(e, leg.from + Math.sign(leg.to - leg.from) * sample);
    const nearEnd = pointAt(e, leg.to - Math.sign(leg.to - leg.from) * sample);
    const enter = Math.atan2(nearStart[0] - path[0][0], nearStart[1] - path[0][1]);
    const exit = Math.atan2(path.at(-1)[0] - nearEnd[0], path.at(-1)[1] - nearEnd[1]);
    if (previous) {
      const angle = norm(enter - previous.exit);
      // Heading grows anticlockwise from south in this x-east / z-south grid.
      if (Math.abs(angle) > .70) turns.push({ at: total, point: path[0], direction: Math.abs(angle) > 2.7 ? "Turn around" : angle > 0 ? "Turn left" : "Turn right", name });
      else if (name && previous.name && name !== previous.name) turns.push({ at: total, point: path[0], direction: "Continue onto", name });
    }
    for (let i = 1; i < path.length; i++) {
      const length = distance(path[i - 1], path[i]);
      if (length > .001) segments.push({ a: path[i - 1], b: path[i], at: total, length, name });
      total += length;
    }
    points.push(...path);
    previous = { exit, name };
  }
  if (!points.length) points.push(start.point);
  turns.push({ at: total, point: goal.point, direction: "Arrive near destination", name: "" });
  return { points, segments, turns, total, legs, goal: goal.point };
}

export function routePosition(route, car, previous = 0) {
  let best = null, score = Infinity;
  for (const s of route.segments) {
    const p = project([car.x, car.z], s.a, s.b);
    const at = s.at + p.t * s.length;
    // Give nearby forward progress priority at intersections or overlapping ramps.
    const penalty = Math.min(14, Math.abs(at - previous) / 80);
    if (p.d + penalty < score) { score = p.d + penalty; best = { at, d: p.d, heading: p.heading }; }
  }
  return best ?? { at: 0, d: distance([car.x, car.z], route.goal), heading: car.heading };
}

// Separate spatial index of actual road names. Do not infer names for unmatched roads.
export function createStreetIndex(lines) {
  const cells = new Map(), size = 80;
  const key = (x, z) => `${x},${z}`;
  for (const [name, path] of lines) for (let i = 1; i < path.length; i++) {
    const a = path[i - 1], b = path[i];
    for (let x = Math.floor((Math.min(a[0], b[0]) - 20) / size); x <= Math.floor((Math.max(a[0], b[0]) + 20) / size); x++)
      for (let z = Math.floor((Math.min(a[1], b[1]) - 20) / size); z <= Math.floor((Math.max(a[1], b[1]) + 20) / size); z++) {
        const k = key(x, z);
        if (!cells.has(k)) cells.set(k, []);
        cells.get(k).push({ name, a, b });
      }
  }
  function near(point, heading = null) {
    const cell = cells.get(key(Math.floor(point[0] / size), Math.floor(point[1] / size))) ?? [];
    let best = null, score = 20;
    for (const s of cell) {
      const p = project(point, s.a, s.b);
      let penalty = 0;
      if (heading !== null) {
        const angle = Math.abs(norm(heading - p.heading));
        penalty = 16 * Math.min(angle, Math.PI - angle);
      }
      if (p.d + penalty < score) { score = p.d + penalty; best = s.name; }
    }
    return best ?? "";
  }
  return { near };
}

export const geocodeEndpoint = "https://openlandfabric.org/geocode";
export async function lookupPerthAddress(query, request = fetch) {
  const text = query.trim();
  if (text.length < 3 || text.length > 180) throw new Error("Enter an address or coordinates.");
  const coordinate = text.match(/^(-?\d+(?:\.\d+)?)\s*,\s*(-?\d+(?:\.\d+)?)$/);
  if (coordinate) {
    const lat = Number(coordinate[1]), lon = Number(coordinate[2]);
    const p = scenePoint(lat, lon);
    if (Math.hypot(p.x, p.z + 200) > 2600) return [];
    return [{ ...p, label: text, lat, lon }];
  }
  const url = new URL(geocodeEndpoint);
  url.searchParams.set("q", text);
  url.searchParams.set("state", "WA");
  const response = await request(url, { credentials: "omit", referrerPolicy: "no-referrer", signal: AbortSignal.timeout(12000) });
  if (!response.ok) throw new Error("Address lookup is unavailable. Try again later or enter latitude, longitude.");
  const payload = await response.json();
  if (!Array.isArray(payload.results)) throw new Error("Address lookup returned an unexpected response.");
  return payload.results.filter(r => r.state === "WA" && Number.isFinite(r.lat) && Number.isFinite(r.lon) && typeof r.address === "string")
    .map(r => ({ ...scenePoint(r.lat, r.lon), label: r.address, lat: r.lat, lon: r.lon, id: r.address_id }))
    .filter(r => Math.hypot(r.x, r.z + 200) <= 2600);
}

// Local, user-supplied WGS84 GeoJSON only. No upload, parcel ownership or address
// attributes are retained. Limit the overlay to usable scene-sized geometry.
export function parseParcelOverlay(data) {
  if (data?.type !== "FeatureCollection" || !Array.isArray(data.features) || data.crs)
    throw new Error("Choose a WGS84 GeoJSON FeatureCollection (longitude, latitude).");
  const lines = [];
  let vertices = 0;
  for (const feature of data.features) {
    const g = feature.geometry;
    if (!g || !["Polygon", "MultiPolygon"].includes(g.type)) continue;
    const polygons = g.type === "Polygon" ? [g.coordinates] : g.coordinates;
    for (const poly of polygons) for (const ring of poly) {
      if (!Array.isArray(ring) || ring.length < 4) continue;
      vertices += ring.length;
      if (vertices > 120000) throw new Error("Too many parcel vertices. Clip to the central Perth area first.");
      const path = ring.map(p => {
        if (!Array.isArray(p) || !Number.isFinite(p[0]) || !Number.isFinite(p[1]) ||
            Math.abs(p[0]) > 180 || Math.abs(p[1]) > 90) throw new Error("Invalid WGS84 coordinates.");
        const q = scenePoint(p[1], p[0]);
        return [q.x, q.z];
      });
      if (path.some(([x,z]) => Math.abs(x) <= 2600 && Math.abs(z + 200) <= 2600)) lines.push(path);
    }
  }
  if (!lines.length) throw new Error("No central Perth parcel boundaries found.");
  return lines;
}
