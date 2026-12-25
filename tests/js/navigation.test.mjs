import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { gunzipSync } from "node:zlib";
import { buildNetwork } from "../../portable/traffic.js";
import { parseDrive } from "../../portable/world.js";
import { roadNames } from "../../portable/road-names.js";
import { scenePoint, sceneCoordinates, snapToNetwork, routeBetween, routePosition, createStreetIndex, lookupPerthAddress, parseParcelOverlay } from "../../portable/navigation.js";

const edge = (a,b,p,oneway=false) => ({a,b,p,oneway,w:7,speed:12});
test("partial edges, one-way restrictions and disconnected roads", () => {
  const net = buildNetwork([
    edge(0,1,[[0,0],[100,0]],true), edge(1,2,[[100,0],[100,-100]]),
    edge(3,4,[[500,0],[600,0]]),
  ]);
  const snap = (x,z) => snapToNetwork(net,[x,z],15);
  const route = routeBetween(net,snap(25,0),snap(100,-50));
  assert.equal(route.total,125);
  assert.equal(route.turns[0].direction,"Turn left");
  assert.equal(routeBetween(net,snap(75,0),snap(25,0)),null);
  assert.equal(routeBetween(net,snap(25,0),snap(550,0)),null);
  assert.ok(Math.abs(routePosition(route,{x:80,z:3,heading:Math.PI/2}).at-55)<1e-8);
  assert.equal(routeBetween(net,snap(25,0),snap(75,0)).total,50);
  assert.equal(snap(1000,1000),null);
});
test("cut tunnel mouth nodes are NOT joined", () => {
  const n=buildNetwork([edge(0,-1,[[0,0],[100,0]]),edge(-1,1,[[120,0],[200,0]])]);
  assert.equal(routeBetween(n,snapToNetwork(n,[40,0]),snapToNetwork(n,[180,0])),null);
});
test("visible road names are spatially grounded", () => {
  const index=createStreetIndex([["A Street",[[0,0],[100,0]]],["B Street",[[50,-50],[50,50]]]]);
  assert.equal(index.near([50,0],Math.PI/2),"A Street");
  assert.equal(index.near([50,0],0),"B Street");
  assert.equal(index.near([200,200]),"");
  const p=scenePoint(-31.95,115.86);
  assert.ok(Math.abs(sceneCoordinates(p.x,p.z).lat+31.95)<1e-9);
});
test("address search filters other states and out-of-scene results, coordinates work offline", async () => {
  const response={results:[{state:"WA",lat:-31.95813698,lon:115.86681137,address:"200 ADELAIDE TERRACE PERTH WA 6000"},{state:"WA",lat:-32,lon:115.8,address:"Outside"},{state:"NSW",lat:-31.95,lon:115.86,address:"Wrong state"}]};
  const result=await lookupPerthAddress("200 Adelaide Terrace Perth WA",async url=>{
    assert.equal(url.hostname,"openlandfabric.org");
    assert.equal(url.searchParams.get("q"),"200 Adelaide Terrace Perth WA");
    return {ok:true,json:async()=>response};
  });
  assert.equal(result.length,1);
  assert.match(result[0].label,/ADELAIDE/);
  assert.equal((await lookupPerthAddress("-31.95813698,115.86681137",()=>{throw Error("must not call network")})).length,1);
});
test("real scene has reachable Adelaide Terrace from the default spawn and named roads", () => {
  const data=parseDrive(gunzipSync(readFileSync(new URL("../../portable/drive.gz",import.meta.url))));
  const net=buildNetwork(data.roads), index=createStreetIndex(roadNames.lines);
  const dest=scenePoint(-31.95813698,115.86681137);
  const start=snapToNetwork(net,data.start.slice(0,2)),goal=snapToNetwork(net,[dest.x,dest.z]);
  assert.ok(start && goal);
  const route=routeBetween(net,start,goal,index.near);
  assert.ok(route && route.total>100 && route.total<5000);
  assert.ok(route.segments.some(s=>/Adelaide/i.test(s.name)));
  for (const leg of route.legs) assert.ok(!net.edges[leg.edge].oneway || leg.to>=leg.from);
});

test("parcel import is local, rejects projected CRS and retains only geometry", () => {
  const feature={type:"Feature",properties:{owner:"not retained"},geometry:{type:"Polygon",coordinates:[[[115.86,-31.95],[115.861,-31.95],[115.861,-31.951],[115.86,-31.95]]]}};
  const input={type:"FeatureCollection",features:[feature]};
  const lines=parseParcelOverlay(input);
  assert.equal(lines.length,1);
  assert.equal(lines[0].length,4);
  assert.ok(Array.isArray(lines[0][0]) && !JSON.stringify(lines).includes("owner"));
  assert.throws(()=>parseParcelOverlay({...input,crs:{type:"name"}}),/WGS84/);
});
