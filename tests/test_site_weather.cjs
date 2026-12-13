const { test } = require('node:test');
const assert = require('node:assert/strict');

test('lightning stays in the storm and the distant rumble follows the light', async () => {
  const { lightning } = await import('../web/assets/hero-weather.mjs');
  for (const t of [0, 5, 11, 13, 17, 22, 24, 27]) {
    const { flash, x, y } = lightning(t);
    assert.equal(flash, 0);
    assert.equal(Math.hypot(x, y), 0);
  }
  for (const t of [14.2, 20.25]) {
    const peak = lightning(t + .06);
    assert.ok(peak.flash > .8);
    assert.equal(Math.hypot(peak.x, peak.y), 0);
    const rumble = lightning(t + .29);
    assert.ok(rumble.flash < peak.flash);
    assert.ok(Math.hypot(rumble.x, rumble.y) > 0);
    assert.deepEqual(lightning(t + .29), rumble);
  }
});

test('only a fully visible storm can shake, by less than two pixels at 680px', async () => {
  const { lightning } = await import('../web/assets/hero-weather.mjs');
  const { stormWeight } = await import('../web/assets/hero-motion.mjs');
  for (let frame = 0; frame < 52 * 30; frame++) {
    const time = frame / 30;
    const { flash, bolt, x, y } = lightning(time);
    if (flash || bolt || x || y) assert.equal(stormWeight(time), 1);
    assert.ok(flash >= 0 && flash <= 1);
    assert.ok(Math.hypot(x, y) * 680 < 2);
  }
});

function seededMesh(build) {
  let seed = 49;
  return build(() => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed / 4294967296;
  });
}

test('frozen ramp separates snow from its clear ice lip and icicles', async () => {
  const { iceMesh } = await import('../web/assets/ice-mesh.js');
  const mesh = seededMesh(iceMesh);
  const snow = new Set(), glaze = new Set();
  for (let i = 0; i < mesh.length; i += 4) {
    const material = mesh[i + 3];
    if (material !== 2 && material !== 4) continue;
    const key = mesh.subarray(i, i + 3).join();
    (material === 2 ? snow : glaze).add(key);
  }
  assert.ok([...glaze].some(key => snow.has(key)), 'clear ice meets the snow at the edge');
  assert.ok([...glaze].some(key => !snow.has(key)), 'clear ice hangs below the snow');
});

test('shield boards, trim and domed iron have distinct materials', async () => {
  const { stormMesh } = await import('../web/assets/storm-mesh.js');
  const mesh = seededMesh(stormMesh);
  const materials = new Set();
  let crown = 0;
  for (let i = 0; i < mesh.length; i += 12) {
    const material = mesh[i + 3];
    assert.equal(mesh[i + 7], material);
    assert.equal(mesh[i + 11], material);
    if (mesh[i + 2] < 2.4 || mesh[i] < .3 || mesh[i + 1] > 1.8) continue;
    materials.add(material);
    if (material === 8) crown = Math.max(crown, mesh[i + 2]);
  }
  for (const id of [4, 6, 8]) assert.ok(materials.has(id), 'missing shield material ' + id);
  assert.ok(crown > 3.2);
});

test('grass blades have different orientations to catch light from either side', async () => {
  const { stormMesh } = await import('../web/assets/storm-mesh.js');
  const mesh = seededMesh(stormMesh);
  let left = 0, right = 0;
  for (let i = 0; i < mesh.length; i += 12) {
    if (mesh[i + 3] !== 2) continue;
    const depth = mesh[i + 6] - mesh[i + 2];
    if (depth < 0) left++;
    if (depth > 0) right++;
    assert.ok(mesh[i + 9] > mesh[i + 1], 'third vertex must be the wind-blown tip');
  }
  assert.ok(left > 0 && right > 0);
});
