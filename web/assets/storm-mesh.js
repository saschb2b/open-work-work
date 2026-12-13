// The storm scene uses the same camera as the island. Material numbers
// distinguish rock, turf, grass, timber, brass, cloth, boards, ruins, iron and water.
export function stormMesh(random) {
  const vertices = [];
  const { cos, sin, PI } = Math;
  const turn = 2 * PI;
  function quad(a, b, c, d, material) {
    for (const point of [a, b, d, d, b, c]) vertices.push(...point, material);
  }
  function join(a, b, material) {
    for (let i = 0; i < a.length; i++) {
      const j = (i + 1) % a.length;
      quad(a[i], a[j], b[j], b[i], material);
    }
  }

  // Leaning basalt formations against the sky, with a distant ruined wall.
  for (let i = 0; i < 48; i++) {
    const x = random() * 32 - 16;
    const z = -7 - random() * 6;
    const height = 1.5 + random() * 1.15;
    const r = .3 + random() * .85;
    const ring = y => [[x-r,y,z], [x+r,y,z], [x+r,y,z+r], [x-r,y,z+r]];
    join(ring(0), ring(height), 7);
    // Break the skyline with collapsed parapets and scattered watchtowers.
    for (let j = 0; j < 5; j++) {
      const u = x - r + j * r * .4;
      const y = height + .07 + .23 * Math.abs(sin(x * 7 + j*3.1 + z));
      quad([u,height,z+r], [u+r*.22,height,z+r], [u+r*.22,y,z+r], [u,y,z+r], 7);
    }
    if (i % 5 === 0) {
      const h = height + r + .6;
      const tower = (y, radius) => Array.from({length: 8}, (_, k) =>
        [x + radius*cos(k*turn/8), y, z + radius*sin(k*turn/8)]);
      join(tower(height, .37), tower(h,.37), 7);
      join(tower(h,.48), tower(h+1.12,0), 7);
      join(tower(h+1.1,.035), tower(h+1.44,.012), 7);
    }
  }
  for (let i = 0; i < 30; i++) {
    const x = (random() < .5 ? -1 : 1) * (3.4 + random() * 5);
    const z = -random() * 4;
    const h = random() * (x > 0 ? 5.75 : 1.65) + .5;
    const lean = random() * 1.8;
    const angles = Array.from({length: 7}, (_, j) => (j + .5 * random()) * turn / 7);
    const ring = (y, r) => angles.map(a =>
      [x + r * cos(a) - lean*y, y * h + random() * .32, z + r * sin(a)]);
    const top = ring(1, .32);
    join(ring(-.35, 1.1), top, 0);
    join(top, top.map(() => [x - lean - .2, h + .42, z]), 0);
  }

  function hill(x, z) {
    return .55 - .21*z + .13*sin(x*1.2 + z) + .08*cos(x*.6) + .09*x;
  }
  quad([-9,-.08,-1], [9,-.08,-1], [9,-.08,8], [-9,-.08,8], 9);
  const ground = (x, z) => [x, hill(x, z), z];
  for (let x = -9; x < 9; x += .5) {
    for (let z = -7; z < 7; z += .5) {
      quad(ground(x,z), ground(x+.5,z), ground(x+.5,z+.5), ground(x,z+.5), 1);
    }
  }
  for (let i = 0; i < 6200; i++) {
    const x = random()*14 - 7, z = random()*9 - 4.5;
    const y = hill(x, z) - .04;
    if (y < -.14 || Math.abs(z + x*.62 - .16) < 1.48 + .22*sin(x*3.)) continue;
    // Turn the blades across the slope so a flash picks out individual clumps.
    const lean = random();
    const angle = 2.4 * (lean - .5) + .42 * sin(4*x + z);
    const dx = .028 * cos(angle), dz = .028 * sin(angle);
    const tip = [x + lean*.19, y + .14 + random()*.63, z + .14*sin(angle)];
    vertices.push(x-dx,y,z-dz,2, x+dx,y,z+dz,2, ...tip,2);
  }

  // The arms slope down from the mast. Short straps hold the straight hem.
  const poleDepth = 2, bandRadius = .104;
  const barHeight = x => 4.38 - .29*Math.abs(x) + .04*x;
  function pole(start, end, r, cross, material) {
    const ring = t => Array.from({length: 12}, (_, i) => {
      const a = i * turn / 12;
      const z = poleDepth + r*sin(a);
      return cross ? [-2.18 + t, barHeight(t) + r*cos(a), z]
        : [-1.457 - .165*t + r*cos(a), t, z];
    });
    join(ring(start), ring(end), material);
  }
  pole(-.35, 4.69, .085, false, 3);
  pole(-1.27, 0, .07, true, 3);
  pole(0, 1.27, .07, true, 3);
  for (const y of [.48, 1.15, 4.22, 4.48, 4.59]) pole(y, y+.1, bandRadius, false, 4);
  for (const x of [-1.27,-1.08,-.83,-.4,.15,.56,.88,1.17]) pole(x, x+.1, .09, true, 4);
  for (const x of [-.78,-.35,.2,.73]) {
    const strap = (offset, y) => [x - 2.18 + offset, y, poleDepth + .103];
    const top = barHeight(x), hem = 3.96 - .05*x;
    quad(strap(0,top), strap(.085,top), strap(.12,hem), strap(.035,hem), 3);
  }
  // Cloth uses local u,v and the resting depth just in front of the bands.
  const rest = poleDepth + bandRadius + .006;
  for (let i = 0; i < 60; i++) {
    const u = i/30 - 1, v = u + 1/30;
    const rows = 32 + Math.floor(5*cos(8*u) + random()*5);
    for (let j = 0; j < rows; j++) {
      const a = j / 39, b = (j+1) / 39;
      quad([u,a,rest], [v,a,rest], [v,b,rest], [u,b,rest], 5);
    }
  }

  // Revolve the shield profile. Raised bands, rivets and the iron boss
  // have their own normals, so reflections move across them independently.
  const brass = 4, boards = 6, iron = 8;
  function circle(r, lift, x = 0, y = 0, sides = 72) {
    return Array.from({length: sides}, (_, i) => {
      const a = turn*i/sides;
      const u = x + r*cos(a), v = y + r*sin(a);
      // Lean the shield back into the bank, with its low edge in the reeds.
      const h = lift - .19*(u*u + v*v);
      return [1.32 + .96*u - .12*v - .252*h, .43 + .28*u + .41*v + .864*h,
        3.82 - .9*v + .43*h];
    });
  }
  let last = circle(0, .245);
  function band(radius, lift, material) {
    const next = circle(radius, lift);
    join(last, next, material);
    last = next;
  }
  for (let i = 1; i <= 12; i++) {
    const a = PI*i/24;
    band(.235*sin(a), .065 + .18*cos(a), iron);
  }
  band(.26,.09,brass);
  band(.30,.06,brass);
  band(.34,0,iron);
  for (let i = 1; i <= 6; i++) band(.34 + .076*i,0,boards);
  band(.82,.05,brass);
  band(.86,.06,iron);
  band(.94,.06,iron);
  band(.97,.045,iron);
  band(.99,.035,brass);
  band(1,-.04,iron);
  for (let i = 0; i < 24; i++) {
    const x = .9*cos(turn*i/24), y = .9*sin(turn*i/24);
    const stud = (r, lift) => circle(r,lift,x,y,8);
    join(stud(.043,.056), stud(.031,.088), brass);
    join(stud(.031,.088), stud(0,.1), brass);
  }

  // Low river stones and pockets of reeds break up the waterline.
  for (const [x,z,r] of [[-2.8,3.7,.58], [-2.26,3.86,.34], [-1.55,4.41,.2],
    [.33,4.7,.37], [.73,4.87,.21], [2.4,4.6,.56], [2.9,4.33,.4]]) {
    const ring = (h, scale) => Array.from({length: 9}, (_, i) => {
      const a = turn*i/9;
      const s = scale*r*(.84 + random()*.32);
      return [x + cos(a)*s, h*r - .08 + random()*.09, z + sin(a)*s*.83];
    });
    const middle = ring(.24,.87);
    join(ring(-.35,1.2), middle, 0);
    join(middle, middle.map(() => [x-.13*r,.61*r-.08,z]), 0);
    for (let j = 0; j < 20; j++) {
      const u = x + r*(random()-.5)*2, v = z - .24 + .18*random();
      vertices.push(u-.017,-.12,v,2, u+.017,-.12,v+.012,2,
        u + .27*(random()-.5), .18 + .49*random(), v,2);
    }
  }
  return new Float32Array(vertices);
}
