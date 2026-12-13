// Static triangle soup, four floats per vertex (world position and material).
// The water plane is y = 0. The camera looks towards -z from the near shore.
export function iceMesh(random) {
  const vertices = [];
  const ice = 0, rock = 1, snow = 2, iron = 3, glaze = 4;
  const { cos, sin, PI } = Math;
  const turn = 2 * PI;
  function quad(a, b, c, d, material) {
    for (const point of [a, b, d, d, b, c]) vertices.push(...point, material);
  }

  // Join irregular polygonal cross sections. Keep the same ridges along
  // each shard so long facets can catch the summit light.
  function spire(x, y, z, height, radius, bend, material, sides = 7) {
    const section = Array.from({ length: sides }, (_, i) => {
      const angle = turn * (i + random() * .45) / sides;
      const r = .7 + .55 * random();
      return [cos(angle) * r, sin(angle) * r, random()];
    });
    let last;
    for (const t of [0, .38, .78, 1]) {
      const ring = section.map(([dx, dz, offset]) => {
        const s = t === 0 || t === 1 ? t : t + (offset - .5) * .28;
        const r = radius * Math.pow(1 - s, .56);
        return [x + bend * s * s + dx * r, y + height * s, z + dz * r];
      });
      if (last) {
        for (let i = 0; i < sides; i++) {
          const j = (i + 1) % sides;
          quad(last[i], last[j], ring[j], ring[i], material);
        }
      }
      last = ring;
    }
  }

  // Far ridges, then two crescents of curved ice around the island.
  for (let i = 0; i < 80; i++) {
    spire(random() * 48 - 24, -2, -14 - random() * 12,
      3 + random() * 3.8, 1 + random() * 3, 3 * random() - 1, rock);
  }
  for (const side of [-1, 1]) {
    for (let i = 0; i < 12; i++) {
      const x = 2.4 + random() * 4;
      spire(side * x, -.5, -random() * 5, .8 + random() * x * .59, .25 + random() * .48,
        -side * x * .29, ice);
    }
    spire(side * 5.2, -.55, -.5, side < 0 ? 5 : 4.15, .95, -side * 2.95, ice);
    spire(side * 3.35, -.25, 1, 2.25, .38, -side * .62, rock);
  }
  for (let i = 0; i < 95; i++) {
    const angle = random() * turn;
    const r = 1 + random() * 2.3;
    spire(cos(angle) * r, -.42, sin(angle) * r * .65,
      (.6 + random()) * (3.9 - r) * .58, .25 + random() * .6,
      cos(angle) * .23, i % 4 ? rock : ice);
  }

  // The column tapers faster at its foot. The snow-covered ramp follows
  // the same radius all the way up to the crown.
  const radius = t => .245 + 1.67 * (1 - t) ** 1.5;
  const polar = (t, angle, r) => [cos(angle) * r, t * 5.2, sin(angle) * r];
  let prev;
  for (let row = 0; row <= 24; row++) {
    const ring = Array.from({ length: 28 }, (_, i) => {
      const t = (row + .6 * random()) / 25;
      return polar(t, i * turn / 28 + t * .6, radius(t) * (.91 + random() * .18));
    });
    if (prev) {
      for (let i = 0; i < ring.length; i++) {
        const j = (i + 1) % ring.length;
        quad(prev[i], prev[j], ring[j], ring[i], ice);
      }
    }
    prev = ring;
  }
  for (let i = 0; i <= 192; i++) {
    const t = .05 + i / 215;
    const angle = 6 - 4.15 * turn * t;
    const r = radius(t) * 1.22 + .105;
    const inner = polar(t + .012, angle, r * .55);
    const edge = polar(t, angle, r);
    const lip = polar(t - .012, angle, r);
    const base = polar(t - .045 - random() * .02, angle, r * .83);
    if (i) {
      quad(prev.inner, prev.edge, edge, inner, snow);
      quad(prev.edge, prev.lip, lip, edge, glaze);
      quad(prev.lip, prev.base, base, lip, rock);
    }
    if (random() < .46) {
      const size = random();
      spire(...lip, -.048 - .35 * size * size, .017 + .022 * size, 0, glaze);
    }
    prev = { inner, edge, lip, base };
  }
  for (let i = 0; i < 12; i++) {
    const angle = turn * i / 12;
    spire(.19 * cos(angle), 4.72, .19 * sin(angle), .42 + random() * .35,
      .085, .08 * cos(angle), i % 2 ? rock : ice);
  }

  // The near chain sweeps across the face of the tower. Finer chains
  // disappear behind the spiral and reach separate ice horns farther out.
  function chain(start, end, sag, gauge) {
    const [x0,y0,z0] = start, [x1,y1,z1] = end;
    const dx = x1-x0, dy = y1-y0, dz = z1-z0;
    spire(x1 + .24*Math.sign(x1), -.25, z1, y1+.39, .31, -.24*Math.sign(x1), ice);
    const count = Math.ceil(11*Math.hypot(dx,dy) / gauge);
    for (let i = 0; i <= count; i++) {
      const t = i / count;
      const x = x0 + dx*t;
      const z = z0 + dz*t + (z1 > 3 ? 2.2*t*(1-t) : 0);
      const y = y0 + dy*t - sag*t*(1-t);
      const slope = dy + sag*(2*t-1);
      const angle = Math.atan2(slope, dx);
      const width = (i % 2 ? .021 : .044)*gauge;
      const length = Math.hypot(dx,slope) * .68 / count + .016*gauge;
      for (let j = 0; j <= 10; j++) {
        const a = turn * j / 10;
        // A raised bevel catches the blue summit light along each link.
        const link = [0, .009, .018].map(inset => {
          const u = (length - inset*gauge) * cos(a), v = (width - inset*gauge) * sin(a);
          return [x + u * cos(angle) - v * sin(angle), y + u * sin(angle) + v * cos(angle),
            z + (inset === .009 ? .011 : 0)];
        });
        if (j) {
          quad(prev[0], prev[1], link[1], link[0], iron);
          quad(prev[1], prev[2], link[2], link[1], iron);
        }
        prev = link;
      }
    }
  }
  chain([-.29,4.52,0], [-3.61,1.56,-1.6], 3.3, .72);
  chain([-.38,3.54,.18], [-2.71,1.62,.6], 3.18, .8);
  chain([.04,3.98,.5], [-1.72,1.78,3.4], 4.65, 1.12);
  chain([.38,3.62,.16], [2.74,1.55,1], 2.55, .84);
  chain([.31,4.22,-.1], [2.18,1.62,-1.8], 3.55, .67);
  for (let i = 0; i < 16; i++) {
    const x = (random() < .5 ? -1 : 1) * (.8 + random()*3.2);
    spire(x, -.5, 3.3 + random()*2.2, .65 + .46*random(), .24 + .47*random(), .12, i%3 ? rock : ice);
  }
  return new Float32Array(vertices);
}
