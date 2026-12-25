import { createStreetIndex, lookupPerthAddress, snapToNetwork, routeBetween, routePosition, parseParcelOverlay } from "./navigation.js";
import { roadNames } from "./road-names.js";

export function setupNavigation(net, api) {
  const el = (id) => document.getElementById(id);
  const panel = el("navigation"), street = el("nav-street"), turn = el("nav-turn"),
    status = el("nav-status"), form = el("nav-form"), query = el("nav-query"),
    mode = el("nav-mode"), results = el("nav-results"), submit = el("nav-submit"),
    sign = el("nav-sign"), clear = el("nav-clear"), reroute = el("nav-reroute");
  const streets = createStreetIndex(roadNames.lines);
  const cache = new Map();
  let destination = null, route = null, progress = 0, nextUpdate = 0,
    nextReroute = 0, parcels = [], north = true, signs = true, pick = false, current = "";
  const label = (p, heading) => streets.near(p, heading);

  function plan(car) {
    if (!destination || !car) return false;
    const start = snapToNetwork(net, [car.x, car.z], 65, car.heading);
    const goal = snapToNetwork(net, [destination.x, destination.z], 120);
    route = routeBetween(net, start, goal, label);
    progress = 0;
    if (!route) {
      turn.textContent = "No playable route found";
      status.textContent = "The address may be outside the connected road network. Choose a nearby street or map point.";
      return false;
    }
    turn.textContent = "Route ready";
    status.textContent = `${destination.label} · ${Math.round(route.total)} m to road near destination`;
    return true;
  }
  function selectDestination(point) {
    destination = point;
    clear.disabled = reroute.disabled = false;
    plan(api.car());
    el("nav-search-panel").open = false;
    nextUpdate = 0;
    api.repaint();
  }
  function choose(point, purpose) {
    results.replaceChildren();
    if (purpose === "start") {
      if (!api.move(point.x, point.z)) {
        status.textContent = "No drivable road near that start. Choose a different address.";
        return;
      }
      status.textContent = `Moved to road near ${point.label}`;
      if (destination) plan(api.car());
    } else selectDestination(point);
    query.blur();
  }

  form.addEventListener("submit", async (event) => {
    event.preventDefault();
    api.clearKeys();
    const q = query.value.trim(), purpose = mode.value;
    if (!q || submit.disabled) return;
    results.replaceChildren();
    submit.disabled = true;
    status.textContent = "Searching…";
    try {
      let found = cache.get(q.toLowerCase());
      if (!found) {
        found = await lookupPerthAddress(q);
        if (cache.size >= 30) cache.delete(cache.keys().next().value);
        cache.set(q.toLowerCase(), found);
      }
      if (!found.length) {
        status.textContent = "No matching address inside the scene. Include suburb and WA, or pick a point on the map.";
      } else {
        status.textContent = "Select the correct result. Addresses are snapped to the nearest playable street.";
        for (const item of found.slice(0, 8)) {
          const button = document.createElement("button");
          button.type = "button"; button.textContent = item.label;
          button.onclick = () => choose(item, purpose);
          results.appendChild(button);
        }
      }
    } catch (e) {
      status.textContent = e.message || "Address lookup failed.";
    } finally { submit.disabled = false; }
  });
  panel.addEventListener("focusin", api.clearKeys);
  clear.onclick = () => {
    destination = route = null; progress = 0; clear.disabled = reroute.disabled = true;
    turn.textContent = "Choose a destination"; status.textContent = "Route cleared.";
    api.repaint(); clear.blur();
  };
  reroute.onclick = () => { plan(api.car()); api.repaint(); reroute.blur(); };
  el("nav-north").onclick = (e) => {
    north = !north; e.currentTarget.setAttribute("aria-pressed", String(north)); api.repaint(); e.currentTarget.blur();
  };
  el("nav-signs").onclick = (e) => {
    signs = !signs; e.currentTarget.setAttribute("aria-pressed", String(signs)); sign.hidden = !signs; e.currentTarget.blur();
  };
  const parcelFile = el("nav-parcels"), parcelClear = el("nav-parcels-clear");
  parcelFile.onchange = async () => {
    const file = parcelFile.files?.[0];
    if (!file) return;
    try {
      if (file.size > 5 * 1024 * 1024) throw new Error("Clip the GeoJSON first (maximum 5 MB).");
      parcels = parseParcelOverlay(JSON.parse(await file.text()));
      parcelClear.disabled = false;
      status.textContent = `Loaded ${parcels.length} parcel boundary rings locally.`;
      api.repaint();
    } catch (e) { status.textContent = e.message; }
    parcelFile.value = "";
  };
  parcelClear.onclick = () => { parcels = []; parcelClear.disabled = true; api.repaint(); parcelClear.blur(); };
  el("nav-pick").onclick = () => { pick = true; api.openMap(); };
  function step(car, now) {
    if (!car || now < nextUpdate) return;
    nextUpdate = now + 350;
    current = label([car.x, car.z], car.heading);
    street.textContent = current || "Street name unavailable";
    if (!destination || !route) return;
    const position = routePosition(route, car, progress);
    if (position.d > 35 && now > nextReroute) {
      nextReroute = now + 3500; plan(car); return;
    }
    progress = position.at;
    const remaining = Math.max(0, route.total - progress);
    if (remaining < 22 && Math.hypot(car.x - route.goal[0], car.z - route.goal[1]) < 22) {
      turn.textContent = "Arrived near destination";
      status.textContent = destination.label + " · Street-side arrival";
      return;
    }
    const next = route.turns.find(t => t.at >= progress - 2) ?? route.turns.at(-1);
    const metres = Math.max(0, Math.round(next.at - progress));
    turn.textContent = (metres > 20 ? `In ${metres} m · ` : "") + next.direction + (next.name ? ` ${next.name}` : "");
    status.textContent = `${destination.label} · ${remaining >= 1000 ? (remaining / 1000).toFixed(1) + " km" : Math.round(remaining) + " m"} remaining`;
  }
  return {
    show(active) { panel.hidden = !active; sign.hidden = true; if (!active) pick = false; },
    step,
    north: () => north,
    guidance: () => ({ points: route?.points, destination, parcels }),
    picking: () => pick,
    cancelPick: () => { pick = false; },
    mapPick(x, z) {
      pick = false;
      selectDestination({ x, z, label: "Map destination" });
    },
    moved() { if (destination) plan(api.car()); },
    sign(car, projectToScreen) {
      if (!signs || !current || !car) { sign.hidden = true; return; }
      // Virtual guidance sign anchored ahead of the car (not surveyed sign furniture).
      const x = car.x + Math.sin(car.heading) * 45, z = car.z + Math.cos(car.heading) * 45;
      const p = projectToScreen(x, z);
      if (!p) { sign.hidden = true; return; }
      sign.style.left = p[0] + "px"; sign.style.top = p[1] + "px";
      sign.textContent = current; sign.hidden = false;
    },
    hideSign() { sign.hidden = true; },
  };
}
