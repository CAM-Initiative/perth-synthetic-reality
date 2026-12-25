import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { gunzipSync } from "node:zlib";
import { buildNetwork } from "../../portable/traffic.js";
import { buildStreetSigns } from "../../portable/street-signs.js";
import { parseDrive, heightAt } from "../../portable/world.js";
import { gridBlocked } from "../../portable/drive.js";
import { sceneCoordinates } from "../../portable/navigation.js";
import { selectStreetPhotos, lookupStreetPhotos } from "../../portable/street-photos.js";

const road = (a,b,p,w=8) => ({a,b,p,w,oneway:false,speed:10});
const junction = buildNetwork([
  road(0,1,[[0,0,0],[0,30,0]]), road(0,2,[[0,0,0],[30,0,0]]),
  road(0,3,[[0,0,0],[0,-30,0]]), road(0,4,[[0,0,0],[-30,0,0]]),
]);
const name = ([x,z]) => Math.abs(x) > Math.abs(z) ? "Example St" : "Example Rd";

test("street signs use fixed verge positions at named intersections", () => {
  const signs = buildStreetSigns(junction,()=>false,()=>0,name);
  assert.ok(signs.length > 0 && signs.length <= 2);
  for (const s of signs) {
    assert.ok(Math.abs(s.x) >= 5.2 && Math.abs(s.z) >= 5.2);
    assert.equal(s.y,0);
    assert.equal(new Set(s.blades.map(b=>b.name)).size,2);
    assert.ok(s.blades.every(b=>b.length <= 1.9));
  }
  assert.deepEqual(signs,buildStreetSigns(junction,()=>false,()=>0,name));
  assert.equal(buildStreetSigns(junction,()=>true,()=>0,name).length,0);
  assert.equal(buildStreetSigns(junction,()=>false,()=>0,()=>"Same St").length,0);
});
test("real scene generates road-side posts without geometry in blocked cells", () => {
  const raw = gunzipSync(fs.readFileSync(new URL("../../portable/drive.gz",import.meta.url)));
  const world = parseDrive(new Uint8Array(raw));
  const signs = buildStreetSigns(buildNetwork(world.roads),(x,z)=>gridBlocked(world.grid,x,z),(x,z)=>heightAt(world.height,x,z));
  assert.ok(signs.length > 100);
  assert.ok(signs.every(s=>!gridBlocked(world.grid,s.x,s.z) && Number.isFinite(s.y)));
  assert.ok(signs.some(s=>Math.hypot(s.x-world.start[0],s.z-world.start[1]) < 45));
});

const car = {x:0,z:0,heading:Math.PI/2};
function photo(id=1, x=15,z=0, overrides={}) {
  const {lat,lon}=sceneCoordinates(x,z);
  return {id:String(id),lat:String(lat),lng:String(lon),visibility:"public",status:"active",
    autoImgProcessingStatus:"FINISHED",autoImgProcessingResult:"BLURRED",
    imageProcUrl:"https://cdn.kartaview.org/pr:sharp/example",shotDate:"2019-08-20 01:41:14.000",heading:"90",...overrides};
}
test("street photo selection uses proximity, privacy processing and trusted image source", () => {
  const payload = {result:{data:[photo(1,120),photo(2,15),photo(3,10,0,{autoImgProcessingResult:"ORIGINAL"}),photo(4,10,0,{imageProcUrl:"https://evil.example/raw.jpg"}),photo(5,300),photo(6,5,0,{visibility:"private"}),photo(2,15),photo(7,10,0,{lat:null})]}};
  const result = selectStreetPhotos(payload,car);
  assert.deepEqual(result.map(r=>r.id),["2","1"]);
  assert.equal(result[0].date,"2019-08-20");
  assert.ok(Math.abs(result[0].distance-15)<.001);
  assert.throws(()=>selectStreetPhotos({},car),/unexpected/);
});
test("photo lookup sends simulated coordinates only and handles rate-limits", async () => {
  const found = await lookupStreetPhotos(car, async (url,options) => {
    assert.equal(url.origin,"https://api.kartaview.org");
    assert.equal(url.searchParams.get("lat"),"-31.96000");
    assert.equal(url.searchParams.get("lng"),"115.85500");
    assert.equal(url.searchParams.get("zoomLevel"),"18");
    assert.equal(url.searchParams.get("radius"),"250");
    assert.equal(options.credentials,"omit");
    assert.equal(options.referrerPolicy,"no-referrer");
    return {ok:true,json:async()=>({result:{data:[photo()]}})};
  });
  assert.equal(found.length,1);
  await assert.rejects(lookupStreetPhotos(car,async()=>({ok:false,status:429})),/request limit/);
});
