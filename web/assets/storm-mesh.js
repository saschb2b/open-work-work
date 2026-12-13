// The storm scene uses the same camera as the island. Material numbers
// distinguish rock, turf, grass, timber, brass, cloth, boards, ruins and iron.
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
    const h = random() * 3.8 + .5;
    const lean = random() * 1.8;
    const angles = Array.from({length: 7}, (_, j) => (j + .5 * random()) * turn / 7);
    const ring = (y, r) => angles.map(a =>
      [x + r * cos(a) - lean*y, y * h + random() * .32, z + r * sin(a)]);
    const top = ring(1, .32);
    join(ring(-.35, 1.1), top, 0);
    join(top, top.map(() => [x - lean - .2, h + .42, z]), 0);
  }

  function hill(x, z) {
    return .5 - .13*z + .16*sin(x * 1.2 + z) + .17*cos(x*.6) + .07*x;
  }
  const ground = (x, z) => [x, hill(x, z), z];
  for (let x = -9; x < 9; x += .5) {
    for (let z = -7; z < 7; z += .5) {
      quad(ground(x,z), ground(x+.5,z), ground(x+.5,z+.5), ground(x,z+.5), 1);
    }
  }
  for (let i = 0; i < 4600; i++) {
    const x = random()*14 - 7, z = random()*9 - 4.5;
    const y = hill(x, z) - .04;
    // Turn the blades across the slope so a flash picks out individual clumps.
    const lean = random();
    const angle = 2.4 * (lean - .5) + .42 * sin(4*x + z);
    const dx = .028 * cos(angle), dz = .028 * sin(angle);
    const tip = [x + lean*.23, y + .14 + random()*.53, z + .14*sin(angle)];
    vertices.push(x-dx,y,z-dz,2, x+dx,y,z+dz,2, ...tip,2);
  }

  // Turned timber and metal bands around the upright and crosspiece.
  const poleDepth = 2, bandRadius = .104;
  function pole(start, end, r, cross, material) {
    const ring = t => Array.from({length: 12}, (_, i) => {
      const a = i * turn / 12;
      const z = poleDepth + r*sin(a);
      return cross ? [-1.4 + t, 4.72 + r*cos(a) - .08*t, z]
        : [-.62 - .165*t + r*cos(a), t, z];
    });
    join(ring(start), ring(end), material);
  }
  pole(0, 5.12, .085, false, 3);
  pole(-1.48, 1.48, .07, true, 3);
  for (const y of [.72, 1.35, 4.51, 4.85, 5.02]) pole(y, y+.1, bandRadius, false, 4);
  for (const x of [-1.48,-1.3,-1,-.62,-.13,.53,.9,1.21,1.39]) pole(x, x+.1, .09, true, 4);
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
      return [1.32 + u, 1.01 + .78*v, 3.1 - .45*v - .25*(u*u + v*v) + lift];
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
  return new Float32Array(vertices);
}
