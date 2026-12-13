import { meshVS, meshFS, planeVS, planeFS } from "./shaders.js";

const canvas = document.querySelector("canvas");
const message = document.querySelector("output");
const play = document.querySelector("#play");
const lighting = document.querySelector("#night");
const view = document.querySelector("#view");
const gl = canvas.getContext("webgl2", { alpha: false, antialias: true });
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

function program(vs, fs) {
  const p = gl.createProgram();
  for (const [stage, source] of [
    [gl.VERTEX_SHADER, vs],
    [gl.FRAGMENT_SHADER, fs],
  ]) {
    const s = gl.createShader(stage);
    gl.shaderSource(s, source);
    gl.compileShader(s);
    if (!gl.getShaderParameter(s, gl.COMPILE_STATUS))
      throw new Error(gl.getShaderInfoLog(s));
    gl.attachShader(p, s);
  }
  gl.linkProgram(p);
  if (!gl.getProgramParameter(p, gl.LINK_STATUS))
    throw new Error(gl.getProgramInfoLog(p));
  gl.useProgram(p);
  for (const [i, name] of [
    "sky",
    "ground",
    "shadow",
    "mirror",
    "localShadow",
  ].entries())
    gl.uniform1i(gl.getUniformLocation(p, name), i);
  return p;
}
function texture(unit, wrap = gl.CLAMP_TO_EDGE) {
  const tex = gl.createTexture();
  gl.activeTexture(gl.TEXTURE0 + unit);
  gl.bindTexture(gl.TEXTURE_2D, tex);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wrap);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
  return tex;
}
async function image(src, unit) {
  const img = new Image();
  img.src = src;
  await img.decode();
  texture(unit, unit === 0 ? gl.REPEAT : gl.CLAMP_TO_EDGE);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGB, gl.RGB, gl.UNSIGNED_BYTE, img);
  gl.generateMipmap(gl.TEXTURE_2D);
  gl.texParameteri(
    gl.TEXTURE_2D,
    gl.TEXTURE_MIN_FILTER,
    gl.LINEAR_MIPMAP_LINEAR,
  );
}
async function scene() {
  const response = await fetch("city.gz");
  if (!response.ok)
    throw new Error("Missing city.gz. Restore the exported city file.");
  // Static hosts can serve .gz raw or with Content-Encoding: gzip.
  let data = new Uint8Array(await response.arrayBuffer());
  if (data[0] === 31 && data[1] === 139) {
    const stream = new Blob([data])
      .stream()
      .pipeThrough(new DecompressionStream("gzip"));
    data = new Uint8Array(await new Response(stream).arrayBuffer());
  }
  if (!data.length || data.length % 48) throw new Error("Incomplete geometry.");
  gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
  gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW);
  gl.vertexAttribPointer(0, 4, gl.SHORT, false, 16, 0);
  gl.vertexAttribPointer(1, 2, gl.SHORT, false, 16, 8);
  gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 16, 12);
  for (let i = 0; i < 3; i++) gl.enableVertexAttribArray(i);
  return data.length / 16;
}

// Static geometry casts two shadow maps at different scales. The colour
// target captures the city mirrored across the Swan whenever the view changes.
function target(unit, width, height) {
  const fbo = gl.createFramebuffer();
  gl.bindFramebuffer(gl.FRAMEBUFFER, fbo);
  const tex = texture(unit);
  let depth;
  if (unit !== 3) {
    gl.texStorage2D(gl.TEXTURE_2D, 1, gl.DEPTH_COMPONENT24, width, height);
    gl.texParameteri(
      gl.TEXTURE_2D,
      gl.TEXTURE_COMPARE_MODE,
      gl.COMPARE_REF_TO_TEXTURE,
    );
    gl.framebufferTexture2D(
      gl.FRAMEBUFFER,
      gl.DEPTH_ATTACHMENT,
      gl.TEXTURE_2D,
      tex,
      0,
    );
    gl.drawBuffers([gl.NONE]);
    gl.readBuffer(gl.NONE);
  } else {
    gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, width, height);
    gl.framebufferTexture2D(
      gl.FRAMEBUFFER,
      gl.COLOR_ATTACHMENT0,
      gl.TEXTURE_2D,
      tex,
      0,
    );
    depth = gl.createRenderbuffer();
    gl.bindRenderbuffer(gl.RENDERBUFFER, depth);
    gl.renderbufferStorage(
      gl.RENDERBUFFER,
      gl.DEPTH_COMPONENT24,
      width,
      height,
    );
    gl.framebufferRenderbuffer(
      gl.FRAMEBUFFER,
      gl.DEPTH_ATTACHMENT,
      gl.RENDERBUFFER,
      depth,
    );
  }
  if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE)
    throw new Error("This GPU could not allocate a render target.");
  return { fbo, width, height };
}

async function start() {
  if (!gl)
    throw new Error(
      "Please enable WebGL 2 and hardware acceleration in this browser.",
    );
  const city = program(meshVS, meshFS);
  const background = program(planeVS, planeFS);
  const caster = program(
    meshVS,
    "#version 300 es\nprecision highp float; void main(){}",
  );
  const [count] = await Promise.all([
    scene(),
    image("sky.jpg", 0),
    image("ground.jpg", 1),
  ]);
  gl.enable(gl.DEPTH_TEST);
  gl.depthFunc(gl.LEQUAL);
  // A tighter second shadow map resolves the individual Civic Heart balconies.
  const shadows = [[target(2, 2048, 2048), 0], [target(4, 2048, 2048), 3]];
  let shadowElevation;
  const reflection = target(3, 1024, 768);

  // East, elevation, south, orbit radius, yaw and elevation angle.
  const presets = [
    [98, 64, -310, 905, 0.04, 0.087],
    [10, 52, -280, 1650, -0.15, 0.1],
    [-250, 75, -80, 1360, 1.9, 0.18],
    [30, 110, -455, 1130, -0.8, 0.41],
    // From the west-southwest the rounded end and Mends tower both read clearly.
    [-355, 78, 1456, 202, -1.38, 0.145],
  ];
  const civic = () => view.selectedIndex === 4;
  let [x, y, z, r, yaw, pitch] = presets[0];
  let paused = matchMedia("(prefers-reduced-motion: reduce)").matches;
  let elapsed = 0,
    previous = 0,
    dirty = true,
    pointer = null;
  function pause(value) {
    paused = value;
    play.textContent = paused ? "Play" : "Pause";
    dirty = true;
  }
  pause(paused);
  play.onclick = () => pause(!paused);
  view.onchange = () => {
    [x, y, z, r, yaw, pitch] = presets[view.selectedIndex];
    dirty = true;
  };
  lighting.oninput = () => {
    dirty = true;
  };
  window.addEventListener("resize", () => {
    dirty = true;
  });
  window.addEventListener("keydown", (event) => {
    if (
      event.code === "Space" &&
      !event.target.matches("input,button,select")
    ) {
      event.preventDefault();
      pause(!paused);
    }
  });
  canvas.onpointerdown = (e) => {
    canvas.setPointerCapture(e.pointerId);
    pointer = e;
    document.activeElement.blur();
    pause(true);
  };
  canvas.onpointermove = (e) => {
    if (pointer?.pointerId !== e.pointerId) return;
    yaw -= (e.clientX - pointer.clientX) * 0.004;
    pitch = clamp(pitch + (e.clientY - pointer.clientY) * 0.003, 0.03, 1.18);
    pointer = e;
    dirty = true;
  };
  canvas.onlostpointercapture = () => {
    pointer = null;
  };
  canvas.onwheel = (e) => {
    e.preventDefault();
    r = clamp(r * Math.exp(e.deltaY * 0.001), civic() ? 94 : 550, 2100);
    dirty = true;
  };
  function frame(now) {
    const dt = Math.min(0.075, (now - previous) * 0.001);
    previous = now;
    if (!paused) {
      elapsed += dt;
      yaw += 0.037 * dt;
      dirty = true;
    }
    if (dirty) draw();
    dirty = false;
    requestAnimationFrame(frame);
  }
  function draw() {
    const scale = Math.min(
      devicePixelRatio,
      1920 / innerWidth,
      1440 / innerHeight,
    );
    const width = Math.round(innerWidth * scale),
      height = Math.round(innerHeight * scale);
    if (canvas.width !== width || canvas.height !== height) {
      canvas.width = width;
      canvas.height = height;
    }
    const s = Math.sin(yaw),
      c = Math.cos(yaw);
    // Lift the arc when looking through the northern cluster of towers.
    const minimum = civic()
      ? 0.03
      : ((315 - y) / r) * clamp((0.6 - c) * 1.8, 0, 1);
    const elevation = Math.max(pitch, minimum);
    const a = Math.sin(elevation);
    const b = Math.cos(elevation);
    const eye = [x + s * b * r, y + a * r, z + c * b * r];
    const fx = Math.min(2.1, (1.82 * height) / width),
      fy = (fx * width) / height;
    // Keep the panorama fixed while the sun descends from 8.8° to civil dusk.
    const night = Number(lighting.value);
    const altitude = ((8.8 - 14.8 * night) * Math.PI) / 180;
    const horizontal = Math.cos(altitude) / Math.hypot(.893, .425);
    const sun = [-.893 * horizontal, Math.sin(altitude), .425 * horizontal];
    // The scene is static. Only a change in daylight needs fresh shadow maps.
    if (altitude > 0 && shadowElevation !== altitude) {
      gl.useProgram(caster);
      gl.uniform3fv(gl.getUniformLocation(caster, "sun"), sun);
      for (const [shadow, pass] of shadows) {
        gl.bindFramebuffer(gl.FRAMEBUFFER, shadow.fbo);
        gl.uniform1i(gl.getUniformLocation(caster, "pass"), pass);
        gl.viewport(0, 0, shadow.width, shadow.height);
        gl.clear(gl.DEPTH_BUFFER_BIT);
        gl.drawArrays(gl.TRIANGLES, 0, count);
      }
      shadowElevation = altitude;
    }
    for (const program of [city, background]) {
      gl.useProgram(program);
      const loc = (name) => gl.getUniformLocation(program, name);
      gl.uniform3fv(loc("eye"), eye);
      gl.uniform3f(loc("forward"), -s * b, -a, -c * b);
      gl.uniform3f(loc("right"), c * fx, 0, -s * fx);
      gl.uniform3f(loc("up"), -s * a * fy, b * fy, -c * a * fy);
      gl.uniform3fv(loc("sun"), sun);
      gl.uniform1f(loc("night"), night);
      gl.uniform1f(loc("time"), elapsed);
    }
    gl.useProgram(city);
    gl.bindFramebuffer(gl.FRAMEBUFFER, reflection.fbo);
    gl.viewport(0, 0, reflection.width, reflection.height);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    gl.uniform1i(gl.getUniformLocation(city, "pass"), 1);
    gl.drawArrays(gl.TRIANGLES, 0, count);

    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, width, height);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    gl.useProgram(background);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.useProgram(city);
    gl.uniform1i(gl.getUniformLocation(city, "pass"), 2);
    gl.drawArrays(gl.TRIANGLES, 0, count);
  }
  frame(performance.now());
  if (gl.getError() !== gl.NO_ERROR)
    throw new Error("The WebGL scene failed to render.");
  message.hidden = true;
}
start().catch((error) => {
  console.error(error);
  message.textContent = error.message;
});
