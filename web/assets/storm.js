import { stormMesh } from './storm-mesh.js';
import { lightning } from './hero-weather.mjs';

const sky = `
in vec2 uv;
out vec4 color;

vec3 meteor(vec2 p, float phase, float scale) {
  // A falling core, turbulent tail and a narrow horizontal lens flare.
  vec2 q = (p - vec2(.58, .66) + vec2(.66, .76)*phase) / scale;
  vec2 trail = vec2(dot(q, vec2(.66,.76)), dot(q, vec2(-.76,.66)));
  float fire = noiseAt(trail * 80. - vec2(time*8.,0.));
  float tail = smoothstep(-.01,.01,trail.x) * exp(-13.*abs(trail.x));
  float streak = tail * exp(-abs(trail.y)*225.) * (1. + 4.*fire);
  float flare = exp(-abs(q.y)*490. - abs(q.x)*24.);
  float r = length(q);
  float smoke = smoothstep(.06,.2,trail.x) * exp(-abs(trail.y)*49. - abs(trail.x)*3.1);
  return -vec3(.11,.18,.13)*smoke*(.46 + fire) +
         vec3(.55,1.,.12) * (streak + .87*exp(-r*54.)) +
         vec3(1.,.94,.56) * (2.5*exp(-r*155.) + .55*flare);
}

// Sample a fixed fracture along its height. Branches share the trunk at
// their roots, so the bolt stays connected throughout a strike.
float channel(float y, float seed) {
  float bend = clouds(vec2(seed, y*23.)) - .5;
  return .11*y + .16*bend + .024*(noiseAt(vec2(seed, y*164.)) - .5);
}

vec3 lightning(vec2 p, float billows) {
  if (thunder.z < .006) return vec3(0.);
  float side = sign(thunder.w);
  float seed = 43. + side * 17.;
  p.x = p.x * side - (side > 0. ? .129 : .306);
  float trunk = p.x - channel(p.y, seed);
  float d = abs(trunk);
  for (int i = 0; i < 3; i++) {
    float root = .445 - .095 * float(i);
    float t = root - p.y;
    float fork = noiseAt(vec2(seed + root, t * 80.)) - .5;
    float split = (i == 1 ? -.78 : .53) * t + (.016 * fork + .013 * sin(t*67.)) * smoothstep(0.,.04,t);
    float branch = abs(trunk - split) * 1.9;
    d = min(d, branch + max(0., max(-t, t - .13)));
  }
  float core = 1. - smoothstep(.0007, .0032, d);
  float arc = core + .56 * exp(-d * 106.) + .3 * exp(-d * 28.);
  float glow = exp(-4.6 * length(p - vec2(.06,.41))) * (.25 + billows);
  return vec3(.64,.83,1.) * (.68 * thunder.z * glow +
    abs(thunder.w) * arc * smoothstep(.05,.18,p.y));
}

void main() {
  vec2 p = (uv - vec2(.5, horizon)) * vec2(aspect, 1.) - thunder.xy;
  float t = time * .24;
  float billows = clouds(p*vec2(5.,11.) - vec2(t,.1*t));
  float cloud = clouds(p*vec2(10.,19.) + billows - vec2(1.7*t,0.));
  float gap = smoothstep(.33,.75, cloud * .6 + billows * .4);
  vec3 c = mix(vec3(.012,.036,.034), vec3(.19,.36,.29), gap);
  c *= .43 + .7 * billows;
  // A break in the cloud deck backlights the ruined ridge.
  float haze = exp(-4.8*abs(p.y-.09));
  float shafts = noiseAt(vec2(31.*(p.x - .52*p.y) + t, .2*t));
  c += vec3(.12,.54,.39) * haze * (.4 + .55 * gap + .24 * shafts);
  c += vec3(.61,.5,.12) * exp(-8.*length(p-vec2(.1,.088)));
  c += lightning(p, billows);
  c += meteor(p, mod(.42 + time*.29, 1.4), 1.35);
  c += meteor(p-vec2(.16,.18), mod(.38 + time*.41, 1.25), .7);
  c += meteor(p+vec2(.66,.04), mod(time*.36, 1.1), .64);
  color = vec4(c,1.);
}`;

const wind = `
layout(location=0) in vec4 vertex;
out vec3 world;
out vec2 local;
out vec3 fold;
flat out float material;
vec3 clothPoint(float u, float v) {
  float wave = 6.*u + 8.*v - time*3.1;
  float gust = sin(4.*v - time*1.6);
  // Keep the hem pinned. A smooth positive part of the free displacement
  // lets folds settle against the pole without snapping or crossing it.
  float drift = v*(.31 + .21*sin(wave) + .17*gust) + .05*sin(17.*u)*smoothstep(0.,.16,v);
  float lift = .5 * (drift + length(vec2(drift,.035*v)));
  return vec3(-2.11 + u*.84 + v*(.49 + .19*gust),
              3.99 - .042*u - 2.46*v + .1*v*sin(wave),
              vertex.z + lift);
}
void main() {
  world = vertex.xyz;
  material = vertex.w;
  local = vertex.xy;
  fold = vec3(0.);
  if (material == 5.) {
    float u = local.x, v = local.y;
    world = clothPoint(u,v);
    fold = normalize(cross(clothPoint(u,v+.03) - clothPoint(u,max(0.,v-.03)),
                           clothPoint(u+.05,v) - clothPoint(u-.05,v)));
  }
  if (material == 2.) {
    int corner = gl_VertexID % 3;
    local = corner == 2 ? vec2(0.,1.) : vec2(corner == 0 ? -1. : 1.,0.);
    world.x += local.y * .13 * sin(world.x * 2. + world.z - time*2.7);
  }
  gl_Position = project(world);
}`;

const surface = `
in vec3 world;
in vec2 local;
in vec3 fold;
flat in float material;
out vec4 color;
const vec3 brass = vec3(.94,.59,.19);
const vec3 skyLight = vec3(.67,.84,1.);

vec3 banner(vec2 p, vec3 flashDir) {
  float wear = clouds(p * vec2(45., 23.));
  vec2 q = vec2(p.x, (p.y-.39)*2.65);
  float r = length(q);
  float angle = atan(q.y,q.x);
  float rays = .51 + .19 * pow(abs(cos(6.*angle)), 6.);
  float gold = step(.43,r)*step(r,rays) + step(abs(r-.72),.025);
  // Broken peaks interrupt the lower half of the embroidered sun.
  float peak = min(abs(q.x+.34)*1.67-.08,abs(q.x-.08)*2.12-.32);
  peak = min(peak,abs(q.x-.43)*2.43-.02);
  float crest = min(q.y - peak, .69 - q.y - .15*abs(q.x));
  float mountain = smoothstep(.0,.026,crest);
  gold = mix(gold,1.,step(-.034,crest));
  gold += step(abs(abs(q.x)-.91),.012);
  gold = clamp(gold,0.,1.);
  vec3 cloth = mix(vec3(.63,.023,.04), vec3(1.,.72,.24), gold);
  cloth = mix(cloth,vec3(.095,.023,.012),mountain);
  float seam = smoothstep(.86, .94, abs(p.x));
  float threads = .96 + .04 * sin(p.x*270.) * sin(p.y*390.);
  vec3 n = normalize(fold);
  float light = abs(dot(n,normalize(vec3(1.,1.,.42))));
  vec3 front = cloth * (.55 + .76*wear) * (.39 + .7*light + .13*thunder.z);
  // Thin-sheet scattering approximation. Red travels farther through the
  // weave than blue. Oblique folds, stitching and embroidery absorb more.
  float thickness = 1.22 - .65*wear + .85*seam + 1.6*gold + .6*(1.-smoothstep(0.,.09,p.y));
  float back = max(0.,dot(-n,flashDir));
  float sun = max(0.,dot(-n,normalize(vec3(1.7,-1.,-3.))));
  vec3 absorption = vec3(.98,2.85,4.7) * thickness;
  vec3 scatter = .56 * sun * exp(-absorption / (.38+.62*sun));
  scatter += .82 * thunder.z * back * exp(-absorption / (.38+.62*back));
  return (front + scatter) * threads + vec3(.13,.04,.01)*seam;
}

vec3 boards(float light) {
  vec3 p = world - vec3(1.32,.43,3.82);
  vec2 q = vec2(dot(p,vec3(.96,.28,0.)),dot(p,vec3(-.12,.41,-.9)));
  float r = length(q);
  float plank = fract((q.x - .52*q.y) * 3.);
  vec3 c = vec3(.59,.245,.052) * (.54 + clouds(vec2(45.*plank,3.*q.y)));
  c *= smoothstep(.0,.055,plank);
  float occlusion = .55 + .45*smoothstep(.0,.078,min(r-.34,.80-r));
  return c * occlusion * (.48 + .45*light + .28*q.y - .23*q.x + .14*thunder.z*skyLight);
}

vec3 metal(vec3 n, vec3 view, vec3 flashDir, float detail) {
  vec3 reflected = reflect(-view,n);
  vec3 tint = material == 4. ? brass : vec3(.51,.61,.66);
  float polish = material == 4. ? 46. : 82.;
  float sky = smoothstep(-.06,.36,reflected.y);
  float edge = pow(1.-clamp(dot(n,view),0.,1.),4.);
  float glint = pow(max(0.,dot(reflected,flashDir)),polish);
  float sun = pow(max(0.,dot(reflected,normalize(vec3(-.6,.8,.42)))),24.);
  vec3 env = mix(vec3(.16,.12,.08), vec3(.55,.65,.56),sky);
  env += .38 * exp(-abs(reflected.y-.24)*14.) + .42*edge;
  env += skyLight * thunder.z * (.08 + .32*sky);
  return tint * env * (.64 + .64*detail) + sun*vec3(1.,.85,.56) + 2.2*skyLight*glint*thunder.z;
}

// Thin leaves transmit the backlight. Shade along each blade, keeping the
// roots in shadow even on the crest, and pick out the wet edge facing the bolt.
vec3 grass(vec3 n, float detail, vec3 flashDir) {
  float height = local.y;
  float edge = smoothstep(.44, .98, local.x * sign(thunder.w) + height);
  float through = abs(dot(n, flashDir));
  float exposed = smoothstep(.02,.85,height) * (.36 + .81*detail);
  vec3 leaf = mix(vec3(.045,.065,.022), vec3(.52,.51,.15), exposed);
  leaf *= .64 + .55 * abs(dot(n,normalize(vec3(.4,.6,-1.))));
  float flash = thunder.z * exposed * (.64 + .36 * smoothstep(-4.,2.,-world.z));
  leaf += flash * (vec3(.31,.53,.34) * (.31 + through) + vec3(.47,.68,.86) * edge * through);
  return leaf;
}

void main() {
  vec3 n = normalize(cross(dFdx(world), dFdy(world)));
  vec3 view = normalize(camera(1.) - world);
  if (dot(n,view) < 0.) n = -n;
  vec3 sun = normalize(vec3(1., 1., .42));
  float light = abs(dot(n,sun));
  float detail = clouds((world.xy + world.z*.45)*8.);
  float haze = smoothstep(0.,11.,-world.z);
  vec3 c = vec3(.045,.065,.067) + vec3(.12,.19,.14)*light*detail;
  vec3 flashDir = normalize(vec3(thunder.w > 0. ? 2. : -4., 7., -9.) - world);
  if (material == 1.) {
    float track = abs(world.z + world.x*.62 - .16) + .36*detail;
    float soil = 1. - smoothstep(1.05,1.99,track);
    c = mix(vec3(.095,.12,.048),vec3(.34,.258,.17),soil) * detail * (1. + .34*thunder.z);
  }
  if (material == 2.) c = grass(n, detail, flashDir);
  if (material == 3.) c = vec3(.34,.18,.08) * (light+.3+.23*thunder.z)*detail;
  if (material == 4. || material == 8.) c = metal(n, view, flashDir, detail);
  if (material == 5.) c = banner(local, flashDir);
  if (material == 6.) c = boards(light);
  float drift = clouds(world.xz*.58 + vec2(time*.23,0.));
  float mist = smoothstep(.3,.82,drift) * exp(-1.65*abs(world.y - 1.1));
  c = mix(c, vec3(.12,.27,.25), .71*haze);
  c += vec3(.35,.52,.18) * mist * (1. - smoothstep(-4.,3.,world.z));
  if (material == 0.) {
    vec3 back = normalize(vec3(1.7,3.,-3.) - world);
    float rim = pow(1. - abs(n.z), 3.);
    float wet = pow(max(0., reflect(-back,n).z), 9.);
    c += vec3(.64,.73,.28) * (.36*rim + .54*wet) * detail;
    float glint = pow(max(0., reflect(-flashDir,n).z), 9.);
    c += vec3(.46,.69,1.) * thunder.z * (.04 + .14*abs(dot(n,flashDir)) + .38*glint);
  }
  if (material == 7.) {
    float fog = .23 + .38*haze + .23*mist + .07*thunder.z;
    c = mix(vec3(.014,.028,.052), vec3(.19,.36,.25), fog);
  }
  if (material == 9.) {
    vec2 p = world.xz * vec2(1.6,4.5);
    float wave = clouds(p + vec2(time*.31,time*.53));
    float foam = clouds(p*2.7 - vec2(time*.61,time*.42));
    float spec = smoothstep(.47,.88,wave*.63 + foam*.37);
    float reflection = exp(-1.6*abs(world.x-.4+wave-.5));
    c = vec3(.018,.063,.105) + vec3(.12,.27,.39)*wave + skyLight*spec*(.33 + thunder.z);
    c += vec3(.16,.29,.2) * reflection * wave;
  }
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
  opacity = (.33 + .42*thunder.z) * seed.w * float(gl_VertexID%2);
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
    const strike = lightning(time);
    gl.viewport(0, 0, gl.drawingBufferWidth, gl.drawingBufferHeight);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    gl.disable(gl.DEPTH_TEST);
    clouds(time, strike);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.enable(gl.DEPTH_TEST);
    scene(time, strike);
    hillside();
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.SRC_ALPHA, gl.ONE);
    weather(time, strike);
    shower();
    gl.disable(gl.BLEND);
  };
}
