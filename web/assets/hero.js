import { animateHero } from './hero-motion.mjs';
import { iceMesh } from './ice-mesh.js';
import { createStorm } from './storm.js';

const common = `#version 300 es
precision highp float;
uniform float time;
uniform sampler2D grain;
uniform vec4 thunder;
const float aspect = 16. / 9.;
const float horizon = .396;
const float eye = 1.64;
const float lens = 1.365;
const vec3 summit = vec3(0., 5.42, 0.);

float orbit() {
  return .105 * sin(time * .21);
}

vec3 camera(float mirror) {
  float a = orbit();
  return vec3(13.*sin(a), eye*mirror, 13.*cos(a));
}

vec4 project(vec3 p) {
  float a = orbit();
  p.xz = mat2(cos(a), sin(a), -sin(a), cos(a)) * p.xz;
  float d = 13. - p.z;
  vec2 center = vec2(0., 2.*horizon-1.) + 2. * thunder.xy / vec2(aspect, 1.);
  return vec4(2. * lens * vec2(p.x / aspect, p.y - eye) + center * d,
              d - 2., d);
}

float noiseAt(vec2 p) {
  return texture(grain, p / 256.).r;
}

float clouds(vec2 p) {
  return .54 * noiseAt(p) + .27 * noiseAt(p * 2.13) +
         .13 * noiseAt(p * 4.27) + .06 * noiseAt(p * 8.53);
}
`;

const landscape = `
layout(location=0) in vec4 vertex;
uniform float mirror;
out vec3 world;
flat out float material;
void main() {
  world = vertex.xyz;
  material = vertex.w;
  gl_Position = project(world * vec3(1., mirror, 1.));
}`;

const facets = `
in vec3 world;
flat in float material;
uniform float mirror;
out vec4 color;

// The summit shines through the fractured core. A layer of clear ice
// along the path has a shorter optical path and a sharper reflection.
vec3 crystalIce(vec3 n, vec3 view, vec3 light, vec2 p, float strata) {
  float rim = pow(1. - clamp(dot(view,n),0.,1.), 3.);
  float cracks = abs(clouds(p * vec2(15., 4.) + strata * .65) - .48);
  float vein = 1. - smoothstep(.0,.044,cracks);
  float pulse = .5 + .5*cos(world.y*3. - time*1.35);
  float depth = material == 4. ? .25 : 1.41 - .78*strata - .35*vein;
  vec3 transmit = exp(-vec3(3.9,1.56,.84) * depth);
  float back = max(0.,dot(-n,light));
  float direct = max(0.,dot(n,light));
  vec3 c = vec3(.012,.036,.13) + transmit * (.36 + .58*back + .41*direct);
  c += vec3(.025,.35,.32) * back * (.45 + .55*pulse) * strata;
  c += vec3(.18,.84,1.) * (rim*.48 + vein*(.074+.23*pulse));
  vec3 reflected = reflect(-view,n);
  float sky = smoothstep(.04,.8,reflected.y);
  float glint = pow(max(0.,dot(reflected,light)),56.);
  c += vec3(.14,.46,.74) * (sky*(.16+.42*rim) + pow(direct,5.)*.49);
  return c + vec3(.65,.94,1.) * glint;
}

void main() {
  vec3 n = normalize(cross(dFdx(world), dFdy(world)));
  if (world.y < 0.) discard;
  vec3 view = normalize(camera(mirror) - world);
  if (dot(n,view) < 0.) n = -n;
  vec3 light = normalize(summit - world);
  float diffuse = max(dot(n, light), 0.);
  vec2 p = vec2(world.x + .55 * world.z, world.y - .23 * world.x);
  float strata = clouds(p * vec2(8., 21.));
  vec3 c;
  if (material == 3.) {
    vec3 reflected = reflect(-view,n);
    float glint = pow(max(0.,dot(reflected,light)),24.);
    c = vec3(.011,.022,.046) + vec3(.21,.41,.58) * pow(max(0.,reflected.y),4.);
    c += vec3(.66,.93,1.) * (glint + .18*pow(diffuse,4.));
  } else {
    float frost = smoothstep(.56, 1., n.y + strata * .56);
    vec3 snow = vec3(.53,.74,.96) * (.5 + .34*strata + .45*diffuse + .12*n.y);
    if (material == 2.) {
      c = snow;
    } else {
      vec3 rock = vec3(.047,.12,.24) * (.19 + 1.26*strata + .55*diffuse);
      c = material == 1. ? rock : crystalIce(n,view,light,p,strata);
      if (material != 4.) c = mix(c,snow,frost);
    }
  }
  float haze = smoothstep(0., 8., -world.z);
  float bank = clouds(vec2(world.x*.7 - time*.25, world.y*2.7 + world.z*.6));
  float mist = exp(-1.9 * abs(world.y - .48)) * smoothstep(.24,.79,bank);
  c = mix(c, vec3(.29,.38,.63) + vec3(.24,.26,.34)*bank, .85*haze);
  c = mix(c, vec3(.62,.71,.97), .14*smoothstep(.35,4.,world.y));
  c += vec3(.18,.46,.73) * mist * (1. - smoothstep(1.,4.,world.z));
  c += vec3(.24,.62,1.) * (.25 + .045*sin(time*1.8)) / (.07 + dot(world-summit, world-summit));
  color = vec4(c, 1.);
}`;

const screen = `
out vec2 uv;
void main() {
  uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
  gl_Position = vec4(uv * 2. - 1., 0., 1.);
}`;

const atmosphere = `
in vec2 uv;
uniform sampler2D reflection;
out vec4 color;
void main() {
  vec2 p = (uv - vec2(.5, horizon)) * vec2(aspect, 1.);
  vec2 q = p - vec2(0., (summit.y - eye) * lens / 13.);
  float t = time * .24;
  float r = length(q);
  float sky = clouds(p * vec2(6., 11.) + vec2(t, 0.));
  float veil = clouds(p * vec2(12., 3.) - vec2(.7*t, t));
  vec3 c = mix(vec3(.072,.086,.22), vec3(.32,.47,.77), sky * .94 + .24 - p.y);
  c += vec3(.21,.25,.4) * pow(veil, 2.);
  c += vec3(.48,.49,.69) * exp(-abs(p.y - .13) * 5.);
  c += vec3(.19,.16,.29) * exp(-3.3*r);
  // Wind folds the luminous curtains above the mountains.
  float x = p.x - p.y * .24 + .046 * sin(8.*p.x + t);
  float silk = noiseAt(vec2(78.*x + t, t*.6)) * noiseAt(vec2(9.*x, t));
  float fold = p.y - .33 - .065*sin(x*9.+t) - .026*sin(x*21.-t);
  float curtain = smoothstep(-.04,.02,fold) * exp(-5.*abs(fold));
  c += vec3(.045,.57,.53) * curtain * (.19 + 1.12*silk);
  c += vec3(.22,.09,.43) * silk * smoothstep(.24,.55,p.y);
  float a = atan(q.y, q.x);
  float ray = pow(abs(cos(3.*a + t)), 28.) + pow(abs(cos(4.*a - .6*t)), 52.);
  c += vec3(.19,.48,1.) * (.4 + .95 * ray) * exp(-r * 9.);
  c += vec3(.21,.56,.91) * exp(-abs(q.x)*124. - abs(q.y)*7.);
  c += vec3(.56,.82,1.) * (.9 + .1 * sin(5.*t)) * .009 / (.001 + r*r*5.);
  if (p.y < 0.) {
    vec2 sea = vec2(p.x, lens) * eye / -p.y;
    float wave = clouds(sea * vec2(.85, 3.4) + vec2(t, 2.*t));
    float foam = noiseAt(sea * vec2(3., 13.) - vec2(0., 3.*t));
    vec2 ripple = vec2(foam-.5, wave-.5) * vec2(.015, .105) * (-p.y * 3.);
    vec4 reflected = texture(reflection, uv + ripple);
    vec3 deep = mix(vec3(.015,.07,.15), vec3(.12,.42,.65), wave);
    float fresnel = .35 + .53*pow(1. + p.y/lens,5.);
    c = mix(deep, mix(c, reflected.rgb, reflected.a), fresnel);
    float gleam = exp(-abs(p.x + ripple.x) * 14.) * smoothstep(.42,.85,wave + .24*foam);
    c += vec3(.22,.69,.97) * gleam;
    c += vec3(.22,.65,.95) * smoothstep(.7,.95,wave*.65 + foam*.35);
    float fog = clouds(p*vec2(4.,44.) + vec2(t,.1*t));
    c += vec3(.32,.39,.55) * smoothstep(.38,.83,fog) * exp(-abs(p.y+.15)*14.);
  }
  color = vec4(c, 1.);
}`;

const flakes = `
layout(location=0) in vec4 seed;
uniform float height;
out float opacity;
void main() {
  float t = time * (.29 + .32 * seed.w);
  vec3 p = seed.xyz;
  p.y = mod(p.y - t, 8.);
  float gust = .7*sin(time*.89 + .4*p.z);
  p.x = mod(p.x + .78*t + gust + .32*sin(t + p.z), 14.) - 7.;
  gl_Position = project(p);
  gl_PointSize = max(1., (.014 + .062 * seed.w) * height / gl_Position.w);
  opacity = (.38 + .62 * seed.w) * smoothstep(0., .6, p.y);
}`;

const crystal = `
in float opacity;
out vec4 color;
void main() {
  float r = length(gl_PointCoord - .5);
  color = vec4(.74,.93,1., opacity * (1. - smoothstep(.09,.5,r)));
}`;

function createScene(canvas) {
  const gl = canvas.getContext('webgl2', { alpha: false, powerPreference: 'low-power' });
  if (!gl) return null;

  function program(vertex, fragment) {
    const result = gl.createProgram();
    for (const [type, source] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]]) {
      const shader = gl.createShader(type);
      gl.shaderSource(shader, common + source);
      gl.compileShader(shader);
      gl.attachShader(result, shader);
      gl.deleteShader(shader);
    }
    gl.linkProgram(result);
    if (!gl.getProgramParameter(result, gl.LINK_STATUS)) {
      throw new Error(gl.getAttachedShaders(result).map(s => gl.getShaderInfoLog(s)).join(' ') +
        gl.getProgramInfoLog(result));
    }
    const clock = gl.getUniformLocation(result, 'time');
    const thunder = gl.getUniformLocation(result, 'thunder');
    return (time, weather) => {
      gl.useProgram(result);
      gl.uniform1f(clock, time);
      if (weather) gl.uniform4f(thunder, weather.x, weather.y, weather.flash, weather.bolt);
      return result;
    };
  }

  function geometry(vertices, mode) {
    const array = gl.createVertexArray();
    gl.bindVertexArray(array);
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER, vertices, gl.STATIC_DRAW);
    gl.vertexAttribPointer(0, 4, gl.FLOAT, false, 0, 0);
    gl.enableVertexAttribArray(0);
    return () => {
      gl.bindVertexArray(array);
      gl.drawArrays(mode, 0, vertices.length / 4);
    };
  }

  let seed = 49;
  function random() {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed / 4294967296;
  }
  gl.bindTexture(gl.TEXTURE_2D, gl.createTexture());
  const noise = Uint8Array.from({ length: 256 * 256 }, () => random() * 256);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.R8, 256, 256, 0, gl.RED, gl.UNSIGNED_BYTE, noise);
  gl.generateMipmap(gl.TEXTURE_2D);

  const scenes = new Map();
  function scene(edition) {
    if (!scenes.has(edition)) {
      seed = 49;
      const build = edition === 'roc' ? createStorm : createIce;
      scenes.set(edition, build({ gl, program, geometry, random, screen }));
    }
    return scenes.get(edition);
  }

  let dissolve;
  return (time, weight) => {
    const h = canvas.parentElement.clientWidth <= 640 ? 450 : 720;
    if (canvas.height !== h) {
      canvas.width = h * 16 / 9;
      canvas.height = h;
    }
    if (weight === 0) return scene('tft')(time);
    scene('roc')(time);
    if (weight === 1) return;
    dissolve ??= createDissolve(gl, program);
    dissolve(time, weight, scene('tft'));
  };
}

// Keep the storm frame on the GPU while drawing the ice. A broad band of
// drifting mist reveals the sky before the foreground, without a hard wipe.
function createDissolve(gl, program) {
  const blend = program(screen, `
    in vec2 uv;
    uniform sampler2D storm;
    uniform float weight;
    out vec4 color;
    void main() {
      float mist = clouds(uv * vec2(5., 7.) + vec2(time * .32, -time * .17));
      float front = .5 + .32 * (.5 - uv.y) + .28 * (.5 - mist);
      float opacity = smoothstep(front - .28, front + .28, weight);
      color = vec4(texture(storm, uv).rgb, opacity);
    }`);
  gl.uniform1i(gl.getUniformLocation(blend(0), 'storm'), 2);
  const amount = gl.getUniformLocation(blend(0), 'weight');
  const texture = gl.createTexture();
  gl.activeTexture(gl.TEXTURE2);
  gl.bindTexture(gl.TEXTURE_2D, texture);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
  let width;
  return (time, weight, ice) => {
    gl.activeTexture(gl.TEXTURE2);
    const w = gl.drawingBufferWidth, h = gl.drawingBufferHeight;
    if (width !== w) {
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGB, w, h, 0, gl.RGB, gl.UNSIGNED_BYTE, null);
      width = w;
    }
    gl.copyTexSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 0, 0, w, h);
    ice(time);
    gl.disable(gl.DEPTH_TEST);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    blend(time);
    gl.uniform1f(amount, weight);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.disable(gl.BLEND);
  };
}

function createIce({ gl, program, geometry, random, screen }) {
  const terrain = program(landscape, facets);
  const sky = program(screen, atmosphere);
  const snow = program(flakes, crystal);
  const mirror = gl.getUniformLocation(terrain(0), 'mirror');
  gl.uniform1i(gl.getUniformLocation(sky(0), 'reflection'), 1);
  const height = gl.getUniformLocation(snow(0), 'height');
  const island = geometry(iceMesh(random), gl.TRIANGLES);
  const particles = [];
  for (let i = 0; i < 1300; i++) {
    particles.push(14 * random(), 8 * random(), 12 * random() - 4, random());
  }
  const snowfall = geometry(new Float32Array(particles), gl.POINTS);

  // The disturbed water only needs a small mirrored depth pass.
  const target = gl.createFramebuffer();
  gl.bindFramebuffer(gl.FRAMEBUFFER, target);
  gl.activeTexture(gl.TEXTURE1);
  const texture = gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D, texture);
  gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, 480, 270, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
  gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
  gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, texture, 0);
  const depth = gl.createRenderbuffer();
  gl.bindRenderbuffer(gl.RENDERBUFFER, depth);
  gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH_COMPONENT16, 480, 270);
  gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.RENDERBUFFER, depth);
  if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE) {
    throw new Error('Cannot render water reflections');
  }

  return time => {
    gl.bindFramebuffer(gl.FRAMEBUFFER, target);
    gl.viewport(0, 0, 480, 270);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    gl.enable(gl.DEPTH_TEST);
    terrain(time);
    gl.uniform1f(mirror, -1);
    island();

    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, gl.drawingBufferWidth, gl.drawingBufferHeight);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    gl.disable(gl.DEPTH_TEST);
    sky(time);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.enable(gl.DEPTH_TEST);
    terrain(time);
    gl.uniform1f(mirror, 1);
    island();
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE);
    snow(time);
    gl.uniform1f(height, gl.drawingBufferHeight);
    snowfall();
    gl.disable(gl.BLEND);
  };
}

animateHero(document.querySelector('.hero-backdrop canvas'),
  document.querySelector('.hero-motion'), createScene);
