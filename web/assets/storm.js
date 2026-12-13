import { stormMesh } from './storm-mesh.js';

const sky = `
in vec2 uv;
out vec4 color;

vec3 meteor(vec2 p, float phase, float scale) {
  // A falling core, turbulent tail and a narrow horizontal lens flare.
  vec2 q = (p - vec2(.58, .66) + vec2(.66, .76)*phase) / scale;
  vec2 trail = vec2(dot(q, vec2(.66,.76)), dot(q, vec2(-.76,.66)));
  float fire = noiseAt(trail * 80. - vec2(time*8.,0.));
  float tail = smoothstep(-.01,.01,trail.x) * exp(-12.*abs(trail.x));
  float streak = tail * exp(-abs(trail.y)*110.) * (1. + 4.*fire);
  float flare = exp(-abs(q.y)*490. - abs(q.x)*24.);
  float r = length(q);
  return vec3(.55,1.,.12) * (streak + 1.4*exp(-r*36.)) +
         vec3(1.,.94,.56) * (2.5*exp(-r*100.) + .9*flare);
}

void main() {
  vec2 p = (uv - vec2(.5, horizon)) * vec2(aspect, 1.);
  float t = time * .24;
  float billows = clouds(p*vec2(5.,11.) - vec2(t,.1*t));
  float cloud = clouds(p*vec2(10.,19.) + billows - vec2(1.7*t,0.));
  float gap = smoothstep(.33,.75, cloud * .6 + billows * .4);
  vec3 c = mix(vec3(.015,.035,.05), vec3(.31,.53,.39), gap);
  c *= .56 + .5 * billows;
  c += vec3(.11,.56,.27) * exp(-4.3*abs(p.y-.05));
  c += vec3(.48,.39,.095) * exp(-6.*length(p-vec2(.13,.15)));
  c += meteor(p, mod(.42 + time*.29, 1.4), 1.35);
  c += meteor(p-vec2(.16,.18), mod(.38 + time*.41, 1.25), .7);
  c += meteor(p+vec2(.66,.04), mod(time*.36, 1.1), .64);
  color = vec4(c,1.);
}`;

const wind = `
layout(location=0) in vec4 vertex;
out vec3 world;
out vec2 local;
flat out float material;
void main() {
  world = vertex.xyz;
  material = vertex.w;
  local = vertex.xy;
  if (material == 5.) {
    float u = local.x, v = local.y;
    float wave = 6.*u + 8.*v - time*3.1;
    float gust = sin(4.*v - time*1.6);
    world = vec3(-1.4 + u*1.15 + v*(.78 + .19*gust),
                 4.72 - .092*u - 3.17*v + .1*v*sin(wave),
                 2.12 + v*(.31 + .21*sin(wave) + .17*gust) + .05*sin(17.*u));
  }
  if (material == 2. && gl_VertexID % 3 == 2) {
    world.x += .13 * sin(world.x * 2. + world.z - time*2.7);
  }
  gl_Position = project(world);
}`;

const surface = `
in vec3 world;
in vec2 local;
flat in float material;
out vec4 color;
const vec3 brass = vec3(.94,.59,.19);

vec3 banner(vec2 p, float light) {
  float wear = clouds(p * vec2(45., 23.));
  vec2 q = vec2(p.x, (p.y-.39)*2.65);
  float r = length(q);
  float angle = atan(q.y,q.x);
  float rays = .53 + .16 * pow(abs(cos(6.*angle)), 12.);
  float gold = step(.41,r)*step(r,rays) + step(abs(r-.34),.023);
  gold += step(abs(q.x)*1.9 + abs(q.y)*.87, .23);
  gold += step(abs(abs(q.x)-.88),.016) + step(abs(abs(q.x)-.94),.01);
  vec3 cloth = mix(vec3(.73,.028,.045), vec3(1.,.72,.24), clamp(gold,0.,1.));
  return cloth * (.59 + .76*wear) * (.44 + .76*light);
}

vec3 shield(vec2 p) {
  vec2 q = (p - vec2(1.32,1.01)) / vec2(1.,.78);
  float r = length(q);
  float plank = fract((q.x - .38*q.y) * 3.);
  vec3 c = vec3(.59,.245,.052) * (.54 + clouds(vec2(45.*plank,3.*q.y)));
  c *= smoothstep(.0,.055,plank);
  if (r > .8 || r < .34) {
    float stud = length(vec2(r-.89, .25*(fract(atan(q.y,q.x)*3.81972)-.5)));
    c = vec3(.13,.17,.17);
    if (r < .29 || stud < .042 || abs(r-.81) < .024 || r > .965)
      c = brass * (.65 + q.y*.4);
    if (r < .235) c = vec3(.36,.43,.42) * (.79 + q.y*2. + exp(-14.*length(q-vec2(-.07,.1))));
  }
  return c * (.82 + .39*q.y - .24*q.x);
}

void main() {
  vec3 n = normalize(cross(dFdx(world), dFdy(world)));
  vec3 sun = normalize(vec3(1., 1., .42));
  float light = abs(dot(n,sun));
  float detail = clouds((world.xy + world.z*.45)*8.);
  float haze = smoothstep(0.,11.,-world.z);
  vec3 c = vec3(.045,.065,.067) + vec3(.12,.19,.14)*light*detail;
  if (material == 1.) c = vec3(.14,.155,.05)*detail;
  if (material == 2.) c = mix(vec3(.09,.13,.03), vec3(.56,.52,.16), detail*world.y*.68);
  if (material == 3.) c = vec3(.34,.18,.08) * (light+.3)*detail;
  if (material == 4.) c = brass * (.27+.8*light*light);
  if (material == 5.) c = banner(local, light);
  if (material == 6.) c = shield(local);
  c = mix(c,vec3(.11,.29,.21),.88*haze);
  c += vec3(.22,.39,.16) * exp(-.28*dot(world-vec3(1.,1.,-2.), world-vec3(1.,1.,-2.)));
  color = vec4(c,1.);
}`;

const rain = `
layout(location=0) in vec4 seed;
out float opacity;
void main() {
  float t = time*(8. + seed.w*4.);
  vec3 p = seed.xyz;
  p.y = mod(p.y-t, 10.) + float(gl_VertexID%2)*.49;
  p.x = mod(p.x,14.) - 7. + p.y*.24;
  opacity = .36 * seed.w * float(gl_VertexID%2);
  gl_Position = project(p);
}`;

const drop = `
in float opacity;
out vec4 color;
void main() {
  color = vec4(.73,.87,.82,opacity);
}`;

export function createStorm({ gl, program, geometry, random, screen }) {
  const clouds = program(screen, sky);
  const scene = program(wind, surface);
  const weather = program(rain, drop);
  const hillside = geometry(stormMesh(random), gl.TRIANGLES);
  const drops = [];
  for (let i = 0; i < 950; i++) {
    const seed = [14*random(), 10*random(), 12*random() - 5, random()];
    drops.push(...seed, ...seed);
  }
  const shower = geometry(new Float32Array(drops), gl.LINES);
  return time => {
    gl.viewport(0, 0, gl.drawingBufferWidth, gl.drawingBufferHeight);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    gl.disable(gl.DEPTH_TEST);
    clouds(time);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.enable(gl.DEPTH_TEST);
    scene(time);
    hillside();
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE);
    weather(time);
    shower();
    gl.disable(gl.BLEND);
  };
}
