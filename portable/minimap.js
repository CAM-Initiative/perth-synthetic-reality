// Drive-mode minimap, from the mapz drive game: the map image, turned so the car always points up.
// No WebGL here, so Node can test the maths (tests/js/minimap.test.mjs).
//
// view: { size: canvas pixels, metresPerPixel, rect: [x_left, z_top, x_right, z_bottom], res: metres per image pixel }
// Map image pixels run east (+x) and south (+z), the same way as scene x and z.

// Canvas transform [a, b, c, d, e, f] from map image pixels to minimap pixels.
export function minimapMatrix(car, view) {
  const k = view.res / view.metresPerPixel;     // minimap pixels per image pixel
  const angle = car.heading - Math.PI;          // turns the car's forward vector to screen-up
  const a = k * Math.cos(angle), b = k * Math.sin(angle), c = -b, d = a;
  const cu = (car.x - view.rect[0]) / view.res, cv = (car.z - view.rect[1]) / view.res;
  const half = view.size / 2;
  return [a, b, c, d, half - (a * cu + c * cv), half - (b * cu + d * cv)];
}

// Minimap pixel of a scene point.
export function toMinimap(x, z, car, view) {
  const [a, b, c, d, e, f] = minimapMatrix(car, view);
  const u = (x - view.rect[0]) / view.res, v = (z - view.rect[1]) / view.res;
  return [a * u + c * v + e, b * u + d * v + f];
}

// The scene point under a minimap pixel.
export function fromMinimap(px, py, car, view) {
  const [a, b, c, d, e, f] = minimapMatrix(car, view);
  const det = a * d - b * c, sx = px - e, sy = py - f;
  const u = (d * sx - c * sy) / det, v = (a * sy - b * sx) / det;
  return [view.rect[0] + u * view.res, view.rect[1] + v * view.res];
}

// The pose for a map with north at the top, centred on the car.
export const northUp = car => ({ x: car.x, z: car.z, heading: Math.PI });

// Draw one frame. ctx is the 2D context of a square canvas of view.size pixels (before DPR scale).
// With north = true the map keeps north at the top and the arrow turns with the car.
export function drawMinimap(ctx, img, car, view, marks = [], north = false, guidance = null) {
  const s = view.size, half = s / 2;
  const pose = north ? northUp(car) : car;
  ctx.save();
  ctx.clearRect(0, 0, s, s);
  ctx.fillStyle = '#f2efe9';
  ctx.fillRect(0, 0, s, s);
  ctx.save();
  ctx.transform(...minimapMatrix(pose, view));
  ctx.imageSmoothingQuality = 'high';
  ctx.drawImage(img, 0, 0);
  ctx.restore();

  if (guidance?.parcels?.length) {
    ctx.beginPath();
    for (const ring of guidance.parcels) {
      // Ignore rings entirely outside the current map to keep driving responsive.
      const points = ring.map(([x,z]) => toMinimap(x, z, pose, view));
      if (points.every(p => p[0] < 0) || points.every(p => p[0] > s) ||
          points.every(p => p[1] < 0) || points.every(p => p[1] > s)) continue;
      points.forEach(([px,py],i) => i ? ctx.lineTo(px,py) : ctx.moveTo(px,py));
    }
    ctx.lineWidth = 1.5; ctx.strokeStyle = '#a64c16'; ctx.stroke();
  }
  if (guidance?.points?.length > 1) {
    ctx.beginPath();
    guidance.points.forEach(([x, z], i) => {
      const [px, py] = toMinimap(x, z, pose, view);
      if (i === 0) ctx.moveTo(px, py); else ctx.lineTo(px, py);
    });
    ctx.lineJoin = 'round';
    ctx.lineCap = 'round';
    ctx.lineWidth = 8;
    ctx.strokeStyle = '#ffffff';
    ctx.stroke();
    ctx.lineWidth = 5;
    ctx.strokeStyle = '#167cc0';
    ctx.stroke();
  }
  if (guidance?.destination) {
    const [x,z] = toMinimap(guidance.destination.x, guidance.destination.z, pose, view);
    if (x >= 0 && x <= s && z >= 0 && z <= s) {
      ctx.beginPath(); ctx.arc(x, z, 7, 0, Math.PI * 2);
      ctx.fillStyle = '#15634d'; ctx.fill(); ctx.strokeStyle = '#fff'; ctx.lineWidth = 2; ctx.stroke();
    }
  }
  for (const m of marks) {                     // places of interest, e.g. the changeset
    const [mx, my] = toMinimap(m.x, m.z, pose, view);
    ctx.beginPath();
    ctx.arc(Math.min(s - 6, Math.max(6, mx)), Math.min(s - 6, Math.max(6, my)), 5, 0, 2 * Math.PI);
    ctx.fillStyle = m.colour;
    ctx.fill();
    ctx.lineWidth = 1.5;
    ctx.strokeStyle = '#fff';
    ctx.stroke();
  }

  // The car: an arrow at the centre, pointing up (or along the car on a north-up map).
  ctx.translate(half, half);
  ctx.save();
  if (north) ctx.rotate(Math.PI - car.heading);
  ctx.beginPath();
  ctx.moveTo(0, -9); ctx.lineTo(6.5, 7); ctx.lineTo(0, 3.5); ctx.lineTo(-6.5, 7); ctx.closePath();
  ctx.fillStyle = '#b3262b';
  ctx.fill();
  ctx.lineWidth = 2;
  ctx.strokeStyle = '#fff';
  ctx.stroke();
  ctx.restore();

  // North marker on the rim.
  const [nx, ny] = toMinimap(car.x, car.z - 1e6, pose, view);
  const len = Math.hypot(nx - half, ny - half) || 1;
  const r = half - 12;
  ctx.font = 'bold 12px system-ui, sans-serif';
  ctx.textAlign = 'center';
  ctx.textBaseline = 'middle';
  ctx.fillStyle = '#223';
  ctx.fillText('N', (nx - half) / len * r, (ny - half) / len * r);
  ctx.restore();
}
