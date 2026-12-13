const { test } = require('node:test');
const assert = require('node:assert/strict');

function positions(build, id) {
  let seed = 49;
  const mesh = build(() => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed / 4294967296;
  });
  const points = [];
  for (let i = 0; i < mesh.length; i += 4) {
    if (mesh[i + 3] === id) points.push(mesh.subarray(i, i + 3));
  }
  return points;
}

test('the frozen island has three left anchors and two right anchors at different depths', async () => {
  const { iceMesh } = await import('../web/assets/ice-mesh.js');
  const links = positions(iceMesh, 3);
  const outer = links.filter(([x]) => Math.abs(x) > 1.4);
  for (const [side, depth] of [[-1,-1.6], [-1,.6], [-1,3.4], [1,-1.8], [1,1.]]) {
    assert.ok(outer.some(([x,,z]) => x*side > 0 && Math.abs(z-depth) < .1),
      'missing outer chain at depth ' + depth);
  }
});

test('storm shield leans back at the waterline and leaves the sky clear', async () => {
  const { stormMesh } = await import('../web/assets/storm-mesh.js');
  const planks = positions(stormMesh, 6);
  const span = axis => Math.max(...planks.map(p => p[axis])) - Math.min(...planks.map(p => p[axis]));
  assert.ok(span(2) > span(1), 'the shield should recede more than it rises');
  const water = positions(stormMesh, 9);
  assert.ok(water.length >= 6);
  assert.ok(water.every(([,y]) => y === water[0][1]));
  assert.ok(planks.some(([,y]) => y < water[0][1] + .15));
});
