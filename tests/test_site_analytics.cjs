// Run the actual event handlers with a recording tracker. No network or browser dependency.
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const path = require('node:path');

function site(hostname = 'saschb2b.github.io') {
  const events = [];
  const handlers = {};
  const window = { umami: { track: (name, data) => events.push([name, { ...data }]) } };
  const document = { addEventListener(name, fn) { handlers[name] = fn; } };
  const script = fs.readFileSync(path.join(__dirname, '../web/assets/analytics.js'), 'utf8');
  vm.runInNewContext(script, { document, window, location: { hostname }, console });
  return { events, window, click: target => handlers.click?.({ target }),
    toggle: target => handlers.toggle?.({ target }) };
}

function download(slot) {
  const link = {
    dataset: { downloadTrigger: '' },
    pathname: '/saschb2b/open-work-work/releases/download/v1.2.3/engine.AppImage',
    closest(selector) {
      if (selector === '.os-row') return { dataset: { os: 'deck' } };
      if (selector === '#best') return slot === 'best' ? {} : null;
      return selector === 'a[href]' ? link : null;
    },
  };
  return link;
}

test('count each download click once with the live release, platform and placement', () => {
  const { click, events } = site();
  for (const slot of ['best', 'list']) {
    click(download(slot));
    assert.deepEqual(events.shift(), ['download', {
      platform: 'deck', file: 'engine.AppImage', version: 'v1.2.3', slot,
    }]);
  }
  assert.equal(events.length, 0);
});

test('local previews and blocked trackers leave links alone', () => {
  const local = site('localhost');
  local.click(download('list'));
  assert.equal(local.events.length, 0);
  const production = site();
  delete production.window.umami;
  production.click(download('best'));
  assert.equal(production.events.length, 0);
});

test('separate a hero visit, a wiki link and a coffee click from the dialog', () => {
  const { click, events } = site();
  for (const [url, container] of [
    ['https://saschb2b.github.io/open-work-work/download/#linux', '.hero'],
    ['https://saschb2b.github.io/open-work-work/play/', '.hero'],
    ['https://saschb2b.github.io/open-work-work/play/', '.site-header'],
    ['https://recomplauncher.com', '.hero'],
    ['https://saschb2b.github.io/open-work-work/docs/editor/', 'footer'],
    ['https://buymeacoffee.com/saschb2b', '#thanks'],
  ]) {
    const link = new URL(url);
    link.dataset = {};
    link.getAttribute = () => url;
    link.closest = selector => selector === container || selector === 'a[href]' ? link : null;
    click(link);
  }
  assert.deepEqual(events, [
    ['go-download', { from: 'hero', platform: 'linux' }],
    ['go-play', { from: 'hero' }],
    ['go-play', { from: 'nav' }],
    ['outbound', { from: 'hero', to: 'recomplauncher' }],
    ['go-wiki', { from: 'footer', page: 'editor/' }],
    ['outbound', { from: 'thanks', to: 'coffee' }],
  ]);
});

test('opening Explore does not count as reading system requirements', () => {
  const { toggle, events } = site();
  const details = { open: true, tagName: 'DETAILS' };
  toggle({ ...details, closest: selector => selector === '.site-nav' });
  assert.deepEqual(events, []);
  toggle({ ...details, closest: () => null });
  assert.deepEqual(events, [['requirements', {}]]);
});
