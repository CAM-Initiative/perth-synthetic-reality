import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import {gunzipSync} from "node:zlib";
import {facadeHomography, facadeVertices, esplanadeFacades, esplanadeStart} from "../../portable/esplanade-pilot.js";
import {parseDrive,freeSpot} from "../../portable/world.js";
import {nearestRoad} from "../../portable/roads.js";
import {gridBlocked} from "../../portable/drive.js";
import {createStreetIndex} from "../../portable/navigation.js";
import {roadNames} from "../../portable/road-names.js";

test("photo control points resolve projectively on the facade, not affine screen overlays",()=>{
  for(const face of esplanadeFacades){
    const h=facadeHomography(face.imageQuad,face.sourceSize);
    const corners=[[0,0],[1,0],[1,1],[0,1]];
    for(let i=0;i<4;i++){
      const [u,v]=corners[i], q=h[2]*u+h[5]*v+h[8];
      assert.ok(q>0);
      const x=(h[0]*u+h[3]*v+h[6])/q*face.sourceSize[0];
      const y=(h[1]*u+h[4]*v+h[7])/q*face.sourceSize[1];
      assert.ok(Math.abs(x-face.imageQuad[i][0])<1e-6);
      assert.ok(Math.abs(y-face.imageQuad[i][1])<1e-6);
    }
    const vs=facadeVertices(face);
    assert.equal(vs.length,30);
    assert.ok(vs.every(Number.isFinite));
    assert.ok(Math.hypot(face.a[0]-face.b[0],face.a[1]-face.b[1])>20);
  }
});
test("both photo materials are fixed to the actual baked building frontage triangles",()=>{
  const data=new Int16Array(new Uint8Array(gunzipSync(fs.readFileSync(new URL("../../portable/city.gz",import.meta.url)))).buffer);
  const ids=[[394991,394992],[394731,394732]];
  esplanadeFacades.forEach((f,i)=>{
    const positions=ids[i].flatMap(t=>[0,1,2].map(j=> {
      const k=(t*3+j)*8;
      return [data[k]/8,data[k+1]/64,data[k+2]/8];
    }));
    for(const xy of [f.a,f.b]) assert.ok(positions.some(p=>p[0]===xy[0] && p[2]===xy[1]));
    assert.ok(f.bottom>Math.min(...positions.map(p=>p[1])));
    assert.ok(f.top<Math.max(...positions.map(p=>p[1])));
  });
});
test("pilot starts in an eastbound playable lane on The Esplanade",()=>{
  const w=parseDrive(new Uint8Array(gunzipSync(fs.readFileSync(new URL("../../portable/drive.gz",import.meta.url)))));
  const [x,z,h]=esplanadeStart;
  const r=nearestRoad(w.roads,x,z,Math.sin(h),Math.cos(h));
  const pos=freeSpot((x,z)=>gridBlocked(w.grid,x,z),r.x,r.z);
  assert.ok(pos && r.d<5 && Math.abs(r.heading-h)<.3);
  assert.equal(createStreetIndex(roadNames.lines).near(pos,r.heading),"The Esplanade");
  assert.ok(pos[0]<esplanadeFacades[0].a[0] && pos[0]>165);
});
