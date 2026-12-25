// Public, user-initiated KartaView lookups: no device geolocation,
// no prefetching and no keys. Keep original media and credits separate
// from the synthetic scene and do not persist images or queries.
import { sceneCoordinates, scenePoint } from "./navigation.js";

export const streetPhotoEndpoint = "https://api.kartaview.org/2.0/photo/";
export const streetPhotoRadius = 250;
export function selectStreetPhotos(payload, car) {
  const data = payload?.result?.data;
  if (!Array.isArray(data)) throw new Error("KartaView returned an unexpected response.");
  const seen = new Set(), result = [];
  for (const row of data) {
    // Use only public, active, privacy-processed frames. Never load raw
    // images or an arbitrary third-party URL from a remote response.
    if (row?.visibility !== "public" || row.status !== "active"
        || row.autoImgProcessingStatus !== "FINISHED" || row.autoImgProcessingResult !== "BLURRED") continue;
    const id = String(row.id ?? "");
    if (!/^\d+$/.test(id) || seen.has(id)) continue;
    if (row.lat == null || row.lng == null || row.lat === "" || row.lng === "") continue;
    const lat = Number(row.lat), lon = Number(row.lng);
    if (!Number.isFinite(lat) || !Number.isFinite(lon)) continue;
    const point = scenePoint(lat, lon), distance = Math.hypot(point.x - car.x, point.z - car.z);
    if (distance > streetPhotoRadius) continue;
    let image;
    try { image = new URL(row.imageProcUrl); } catch { continue; }
    if (image.origin !== "https://cdn.kartaview.org" || !image.pathname.startsWith("/pr:sharp/")
        || image.username || image.password) continue;
    seen.add(id);
    const angle = row.heading != null && Number.isFinite(Number(row.heading)) ? Number(row.heading) : null;
    const compass = (180 - car.heading * 180 / Math.PI + 360) % 360;
    // Zero is also used for unavailable headings, so proximity dominates.
    const difference = angle > 0 && angle <= 360 ? Math.abs(((angle - compass + 540) % 360) - 180) : 90;
    const date = /^\d{4}-\d{2}-\d{2}/.test(row.shotDate ?? "") ? row.shotDate.slice(0,10) : "Date unavailable";
    const creator = typeof row.user?.username === "string" ? row.user.username.slice(0, 100) : "";
    result.push({ id, ...point, distance, date, creator, image: image.href,
      score: distance + difference * .35, projection: row.projection === "SPHERE" ? "360° source (flat display)" : "Street photograph" });
  }
  return result.sort((a,b) => a.score - b.score || String(b.date).localeCompare(a.date)).slice(0,10);
}

export async function lookupStreetPhotos(car, request = fetch) {
  const {lat, lon} = sceneCoordinates(car.x, car.z);
  const url = new URL(streetPhotoEndpoint);
  for (const [k,v] of Object.entries({lat:lat.toFixed(5),lng:lon.toFixed(5),zoomLevel:18,
    radius:streetPhotoRadius,join:"sequence",orderBy:"id",orderDirection:"desc"})) url.searchParams.set(k,v);
  const response = await request(url, {credentials:"omit",referrerPolicy:"no-referrer",signal:AbortSignal.timeout(12000)});
  if (!response.ok) throw new Error(response.status === 429 ? "KartaView's request limit has been reached. Try again later." : "KartaView is unavailable. You can continue driving.");
  return selectStreetPhotos(await response.json(), car);
}

export function setupStreetPhotos(api) {
  const el = id => document.getElementById(id);
  const button = el("nav-photo"), panel = el("photo-panel"), refresh = el("photo-refresh"), close = el("photo-close"),
    picture = el("photo-image"), status = el("photo-status"), description = el("photo-description"),
    credit = el("photo-credit"), previous = el("photo-prev"), next = el("photo-next"), source = el("photo-source");
  let photos = [], index = 0, generation = 0, pending = false, lastRequest = -Infinity;
  const requests = [];
  function clearPhoto() {
    picture.hidden = true; picture.removeAttribute("src"); credit.hidden = true;
    description.textContent = ""; previous.disabled = next.disabled = true;
  }
  function showPhoto() {
    clearPhoto();
    const photo = photos[index];
    if (!photo) return;
    description.textContent = `${photo.projection} · ${photo.date} · ${Math.round(photo.distance)} m from lookup point · ${index+1}/${photos.length}`;
    el("photo-contributor").textContent = photo.creator ? ` · ${photo.creator}` : "";
    source.href = photo.image;
    credit.hidden = false;
    status.textContent = "Loading street photograph…";
    picture.src = photo.image;
    picture.hidden = false;
    previous.disabled = index === 0; next.disabled = index === photos.length - 1;
  }
  picture.onload = () => { if (!picture.hidden) status.textContent = "Historical reference · not a live camera."; };
  picture.onerror = () => {
    picture.hidden = true;
    status.textContent = "This photograph could not be loaded. Try another image or refresh.";
  };
  async function load() {
    if (pending || !api.car()) return;
    // Prevent accidental rapid-fire lookups; 100/hour is the provider's
    // documented unauthenticated limit. This panel never queries by itself.
    if (performance.now() - lastRequest < 5000) { status.textContent = "Wait a few seconds before refreshing."; return; }
    lastRequest = performance.now();
    while (requests.length && lastRequest - requests[0] >= 3600000) requests.shift();
    if (requests.length >= 90) { status.textContent = "Street photo lookup limit reached for this session. Try again later."; return; }
    requests.push(lastRequest);
    const car = {...api.car()}, request = ++generation;
    pending = true; refresh.disabled = true; photos = []; index = 0; clearPhoto();
    status.textContent = "Finding nearby public photos…";
    api.clearKeys();
    try {
      const found = await lookupStreetPhotos(car);
      if (request !== generation) return;
      photos = found;
      if (photos.length) showPhoto();
      else status.textContent = "No privacy-processed photographed streets found within 250 m. Try another street.";
    } catch (e) {
      if (request === generation) status.textContent = e.message || "Street photo lookup failed.";
    } finally { if (request === generation) { pending = false; refresh.disabled = false; } }
  }
  function hide() {
    ++generation; pending = false; refresh.disabled = false; photos = []; clearPhoto();
    panel.hidden = true; button.setAttribute("aria-expanded","false");
  }
  button.onclick = () => {
    if (!panel.hidden) { hide(); return; }
    panel.hidden = false; button.setAttribute("aria-expanded","true"); status.textContent = "Load a historical photograph near the simulated car.";
    load(); button.blur();
  };
  close.onclick = () => { hide(); close.blur(); };
  refresh.onclick = () => { load(); refresh.blur(); };
  previous.onclick = () => { if (index > 0) { index--; showPhoto(); } previous.blur(); };
  next.onclick = () => { if (index < photos.length - 1) { index++; showPhoto(); } next.blur(); };
  panel.addEventListener("focusin",api.clearKeys);
  return { hide };
}
