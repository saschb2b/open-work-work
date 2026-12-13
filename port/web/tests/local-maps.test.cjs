'use strict';
const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

test('local melee maps go into Maps alongside the selected archives', async () => {
  const worker = vm.createContext({onmessage:null});
  vm.runInContext(fs.readFileSync(path.resolve(__dirname, '../site/install-worker.js'), 'utf8'), worker);
  const file = name => ({name, size:64, slice() {}});
  const base = file('War3.mpq');
  const {sources} = await worker.selectSources([base, file('(2)Island.w3x'), file('Forest.w3m')]);
  assert.deepEqual(Array.from(sources, f => f.name), ['War3.mpq', 'Maps/(2)Island.w3x', 'Maps/Forest.w3m']);
  for (const name of ['../map.w3x', 'Maps/file.w3m', 'x\\map.w3x', '(2)Bad.mpq']) {
    await assert.rejects(worker.selectSources([base, file(name)]), /safe filenames/);
  }
});
