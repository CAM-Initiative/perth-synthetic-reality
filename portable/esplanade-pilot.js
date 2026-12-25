// One intentionally bounded experiment: photo-derived materials on two
// corresponding existing 3D facade planes. No photograph is a HUD, skybox,
// billboarding streetscape or substitute for the road/collision mesh.
export const esplanadeStart = [175, -420, 1.20];
export const esplanadeFacades = [
  {
    address: "28 The Esplanade", photoId: "476556425", captured: "2019-08-06",
    // Exact frontage endpoints in the checked-in city mesh (triangles 394991–2).
    // Reconciled against the public address geocode; texture control points
    // are hand-calibrated, not a survey or photogrammetric reconstruction.
    a: [190.25, -422.5], b: [224.625, -409.375],
    bottom: 7.1, top: 22.6,
    sourceSize: [1920,1080],
    imageQuad: [[12,10],[705,354],[705,486],[12,371]],
  },
  {
    address: "18 The Esplanade (Quay Perth)", photoId: "476556461", captured: "2019-08-06",
    // Road-facing plane of triangles 394731–2.
    a: [230.25, -409.125], b: [254.125, -400.0],
    bottom: 5.8, top: 17.7,
    sourceSize: [1920,1080],
    imageQuad: [[10,12],[502,180],[502,439],[10,400]],
  },
];

// Map a front-facing, planar facade rectangle (0..1, top-left origin) to
// four pixel control points in its oblique source photograph. Column-major
// GLSL matrix. Using a projective homography avoids an affine diagonal seam.
export function facadeHomography(quad, size) {
  const [[x0,y0],[x1,y1],[x2,y2],[x3,y3]] = quad.map(([x,y])=>[x/size[0],y/size[1]]);
  const dx1=x1-x2, dx2=x3-x2, dx3=x0-x1+x2-x3;
  const dy1=y1-y2, dy2=y3-y2, dy3=y0-y1+y2-y3;
  const det=dx1*dy2-dx2*dy1;
  if (Math.abs(det)<1e-9) throw new Error("Degenerate photo control points.");
  const g=(dx3*dy2-dx2*dy3)/det, h=(dx1*dy3-dx3*dy1)/det;
  return [
    x1-x0+g*x1, y1-y0+g*y1, g,
    x3-x0+h*x3, y3-y0+h*y3, h,
    x0, y0, 1,
  ];
}

export function facadeVertices(face) {
  // A few centimetres toward the road prevents coplanar z-fighting. The
  // front remains the existing mapped facade, not independent scenery.
  const dx=face.b[0]-face.a[0], dz=face.b[1]-face.a[1], len=Math.hypot(dx,dz);
  if (!len || face.top <= face.bottom) throw new Error("Invalid facade geometry.");
  const ox=-dz/len*.045, oz=dx/len*.045;
  const [ax,az]=face.a, [bx,bz]=face.b;
  const corners=[
    [ax+ox,face.top,az+oz,0,0],
    [bx+ox,face.top,bz+oz,1,0],
    [bx+ox,face.bottom,bz+oz,1,1],
    [ax+ox,face.bottom,az+oz,0,1],
  ];
  return new Float32Array([0,1,2,0,2,3].flatMap(i=>corners[i]));
}
const facadeVS = `#version 300 es
precision highp float;
layout(location=0) in vec3 position;
layout(location=1) in vec2 surfaceUV;
uniform vec3 eye, right, up, forward;
out vec2 st;
void main() {
  vec3 v=position-eye;
  float depth=dot(v,forward);
  gl_Position=vec4(dot(v,right),dot(v,up),depth-2.,depth);
  st=surfaceUV;
}`;
const facadeFS = `#version 300 es
precision highp float;
in vec2 st;
uniform mat3 sourceProjection;
uniform sampler2D facadePhoto;
uniform float night;
out vec4 frag;
void main() {
  vec3 q=sourceProjection*vec3(st,1.);
  if(q.z<=0.) discard;
  vec2 uv=q.xy/q.z;
  if(any(lessThan(uv,vec2(0.)))||any(greaterThan(uv,vec2(1.)))) discard;
  // A narrow feathered transition into the procedural upper stories.
  vec2 edge=min(st,vec2(1.)-st);
  float alpha=smoothstep(0.,.035,edge.x)*smoothstep(0.,.055,edge.y);
  vec3 rgb=texture(facadePhoto,uv).rgb;
  // Lift deep baked camera shadows slightly; preserve photographic detail.
  rgb=pow(rgb,vec3(.86))*mix(vec3(1.),vec3(.27,.30,.40),night);
  frag=vec4(rgb,alpha*.98);
}`;

export async function makeEsplanadePilot(gl, compile, assets) {
  if (assets.length!==esplanadeFacades.length) throw new Error("Missing pilot photo.");
  // The two licensed source JPEGs are local bundle assets, not runtime API
  // queries. Nothing about the driver's movement is sent to KartaView.
  const photos=await Promise.all(assets.map(async src=>{
    const image=new Image(); image.src=src; await image.decode(); return image;
  }));
  const shader=compile(facadeVS,facadeFS), uniforms={};
  for(const n of ["eye","right","up","forward","night","sourceProjection","facadePhoto"])
    uniforms[n]=gl.getUniformLocation(shader,n);
  gl.useProgram(shader); gl.uniform1i(uniforms.facadePhoto,6);
  const panels=esplanadeFacades.map((face,i)=>{
    const mesh=gl.createVertexArray(), buffer=gl.createBuffer(), tex=gl.createTexture();
    gl.bindVertexArray(mesh); gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
    gl.bufferData(gl.ARRAY_BUFFER,facadeVertices(face),gl.STATIC_DRAW);
    gl.vertexAttribPointer(0,3,gl.FLOAT,false,20,0);gl.enableVertexAttribArray(0);
    gl.vertexAttribPointer(1,2,gl.FLOAT,false,20,12);gl.enableVertexAttribArray(1);
    gl.activeTexture(gl.TEXTURE6);gl.bindTexture(gl.TEXTURE_2D,tex);
    gl.texImage2D(gl.TEXTURE_2D,0,gl.RGB,gl.RGB,gl.UNSIGNED_BYTE,photos[i]);
    gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
    gl.generateMipmap(gl.TEXTURE_2D);
    return {mesh,tex,projection:facadeHomography(face.imageQuad,face.sourceSize)};
  });
  return {
    count:panels.length,
    draw(eye,right,up,forward,night){
      gl.useProgram(shader);
      for(const [name,value] of Object.entries({eye,right,up,forward})) gl.uniform3fv(uniforms[name],value);
      gl.uniform1f(uniforms.night,night);
      gl.enable(gl.BLEND);gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);
      gl.depthMask(false);
      gl.activeTexture(gl.TEXTURE6);
      for(const panel of panels){
        gl.bindVertexArray(panel.mesh);gl.bindTexture(gl.TEXTURE_2D,panel.tex);
        gl.uniformMatrix3fv(uniforms.sourceProjection,false,panel.projection);
        gl.drawArrays(gl.TRIANGLES,0,6);
      }
      gl.depthMask(true);gl.disable(gl.BLEND);
    },
  };
}
