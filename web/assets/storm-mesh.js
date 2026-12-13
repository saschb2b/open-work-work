// The storm scene uses the same camera as the island. Material numbers
// distinguish rock, turf, grass, timber, brass, cloth and the round shield.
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
    const height = 1.8 + random() * 1.4;
    const r = .3 + random() * .85;
    const ring = y => [[x-r,y,z], [x+r,y,z], [x+r,y,z+r], [x-r,y,z+r]];
    join(ring(0), ring(height), 0);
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
    const tip = [x + random()*.23, y + .14 + random()*.53, z];
    vertices.push(x-.026,y,z,2, x+.026,y,z,2, ...tip,2);
  }

  // Turned timber and metal bands around the upright and crosspiece.
  function pole(start, end, r, cross, material) {
    const ring = t => Array.from({length: 12}, (_, i) => {
      const a = i * turn / 12;
      return cross ? [-1.4 + t, 4.72 + r*cos(a) - .08*t, 2 + r*sin(a)]
        : [-.62 - .165*t + r*cos(a), t, 2 + r*sin(a)];
    });
    join(ring(start), ring(end), material);
  }
  pole(0, 5.12, .085, false, 3);
  pole(-1.48, 1.48, .07, true, 3);
  for (const y of [.72, 1.35, 4.51, 4.85, 5.02]) pole(y, y+.1, .104, false, 4);
  for (const x of [-1.48,-1.3,-1,-.62,-.13,.53,.9,1.21,1.39]) pole(x, x+.1, .09, true, 4);
  // A cloth grid in local coordinates. Its top edge stays on the crosspiece.
  for (let i = 0; i < 60; i++) {
    const u = i/30 - 1, v = u + 1/30;
    const rows = 32 + Math.floor(5*cos(8*u) + random()*5);
    for (let j = 0; j < rows; j++) {
      const a = j / 39, b = (j+1) / 39;
      quad([u,a,0], [v,a,0], [v,b,0], [u,b,0], 5);
    }
  }

  // A convex wooden shield half buried in the grass.
  const circle = r => Array.from({length: 64}, (_, i) => {
    const a = turn*i/64;
    return [1.32 + r*cos(a), 1.01 + r*sin(a)*.78, 3.1 - .45*r*sin(a) - .25*r*r];
  });
  for (let i = 0; i < 12; i++) join(circle(i/12), circle((i+1)/12), 6);
  return new Float32Array(vertices);
}
