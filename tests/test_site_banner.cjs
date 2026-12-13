const { test } = require('node:test');
const assert = require('node:assert/strict');

test('flag rests in front of the crosspiece, pole and their raised bands', async () => {
  const { stormMesh } = await import('../web/assets/storm-mesh.js');
  const mesh = stormMesh(() => .5);
  let front = -Infinity, cloth = Infinity, pins = 0;
  for (let i = 0; i < mesh.length; i += 4) {
    const [x, y, z, material] = mesh.subarray(i, i + 4);
    if (material === 3 || (material === 4 && x < .3)) front = Math.max(front, z);
    if (material !== 5) continue;
    cloth = Math.min(cloth, z);
    if (y === 0) pins++;
  }
  assert.ok(pins > 0);
  assert.ok(cloth > front && cloth < front + .01, 'cloth must just clear the hardware');
});
