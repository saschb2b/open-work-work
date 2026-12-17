'use strict';
const {test} = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

test('the engine loads world state without knowing Warcraft archive entries', () => {
  const world = fs.readFileSync(path.resolve(__dirname, '../../../common/world.c'), 'utf8');
  assert.ok(world.includes('CM_LoadMapFormat('));
  assert.equal(world.match(/"war3(?:map|campaign)[^"]*"/i)?.[0], undefined);
});

test('statically linked browser modules namespace shared FDF and world functions', () => {
  const read = file => fs.readFileSync(path.resolve(__dirname, '../../..', file), 'utf8');
  const header = read('port/web/src/web_fdf_namespace.h');
  const definition = /^(?!static\b)[A-Za-z_][\w *]*?\b((?:UI_|FDF_|CM_)\w+)\([^;{}]*?\)\s*\{/gm;
  const missing = [];
  for (const file of [
    'games/warcraft-3/common/stb_fdf.h',
    'common/world.c',
    'games/warcraft-3/common/world_w3.c',
    'games/warcraft-3/common/world_info.inc',
    'games/warcraft-3/common/world_placements.inc',
    'games/warcraft-3/common/world_strings.inc',
    'games/warcraft-3/common/world_objects.inc',
  ]) {
    const functions = Array.from(read(file).matchAll(definition), match => match[1]);
    assert.ok(functions.length, 'expected exported functions in ' + file);
    for (const name of functions) {
      if (name === 'CM_SetupTestWorldBounds') continue; // Only compiled in the native test harness.
      if (!header.includes('#define ' + name + ' BZ_WEB_FDF_NAME(' + name + ')')) missing.push(name);
    }
  }
  assert.deepEqual(missing, []);
});
