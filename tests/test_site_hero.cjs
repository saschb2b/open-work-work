const { test } = require('node:test');
const assert = require('node:assert/strict');

async function hero(t, { reduced = false, supported = true, fail = false } = {}) {
  const { animateHero } = await import('../web/assets/hero-motion.mjs');
  const media = new EventTarget();
  media.matches = reduced;
  const page = new EventTarget();
  page.documentElement = { dataset: { edition: 'tft' }, style: { setProperty() {} } };
  const button = new EventTarget();
  const canvas = new EventTarget();
  canvas.parentElement = new EventTarget();
  canvas.hidden = button.hidden = true;
  const frames = new Map();
  const draws = [], editions = [];
  let observe, starts = 0, id = 0;
  const globals = {
    document: page,
    matchMedia: () => media,
    IntersectionObserver: class {
      constructor(callback) { observe = callback; }
      observe(target) { assert.equal(target, canvas.parentElement); }
    },
    requestAnimationFrame(fn) { frames.set(++id, fn); return id; },
    cancelAnimationFrame(key) { frames.delete(key); },
  };
  for (const [key, value] of Object.entries(globals)) {
    globalThis[key] = value;
    t.after(() => delete globalThis[key]);
  }
  animateHero(canvas, button, () => {
    starts++;
    return supported ? (time, edition) => {
      if (fail) throw new Error('Shader failed to link');
      draws.push(time);
      editions.push(edition);
    } : null;
  });
  return {
    canvas, button, media, page, draws, editions, frames, starts: () => starts,
    visible: isIntersecting => observe([{ isIntersecting }]),
    frame(now) {
      const callbacks = Array.from(frames.values());
      frames.clear();
      for (const fn of callbacks) fn(now);
    },
  };
}

test('only render a visible hero and resume without a time jump', async t => {
  const h = await hero(t);
  assert.equal(h.starts(), 0);
  h.visible(true);
  h.frame(100);
  h.frame(107);
  h.frame(140);
  assert.equal(h.draws.length, 2);
  assert.ok(h.draws[1] > h.draws[0]);
  assert.equal(h.canvas.hidden, false);
  h.visible(false);
  assert.equal(h.frames.size, 0);
  h.visible(true);
  h.frame(5000);
  assert.equal(h.draws[2], h.draws[1]);
  h.page.hidden = true;
  h.page.dispatchEvent(new Event('visibilitychange'));
  assert.equal(h.frames.size, 0);
  assert.equal(h.starts(), 1);
});

test('pause survives scrolling and the button announces the next action', async t => {
  const h = await hero(t);
  h.visible(true);
  h.frame(100);
  assert.equal(h.button.hidden, false);
  h.button.dispatchEvent(new Event('click'));
  assert.match(h.button.ariaLabel, /play/i);
  h.visible(false);
  h.visible(true);
  assert.equal(h.frames.size, 0);
  h.button.dispatchEvent(new Event('click'));
  assert.match(h.button.ariaLabel, /pause/i);
  assert.equal(h.frames.size, 1);
});

test('reduced motion skips initialization and responds to preference changes', async t => {
  const h = await hero(t, { reduced: true });
  h.visible(true);
  h.frame(100);
  assert.equal(h.starts(), 0);
  h.media.matches = false;
  h.media.dispatchEvent(new Event('change'));
  h.frame(200);
  assert.equal(h.canvas.hidden, false);
  h.media.matches = true;
  h.media.dispatchEvent(new Event('change'));
  assert.ok(h.canvas.hidden && h.button.hidden);
  assert.equal(h.frames.size, 0);
});

test('no WebGL leaves the still visible without retrying every frame', async t => {
  const h = await hero(t, { supported: false });
  h.visible(true);
  h.frame(100);
  assert.ok(h.canvas.hidden && h.button.hidden);
  assert.equal(h.frames.size, 0);
});

test('the two scenes blend in both directions and pause freezes a partial blend', async t => {
  const h = await hero(t);
  h.visible(true);
  for (let ms = 0; ms <= 11000; ms += 100) h.frame(ms);
  assert.equal(h.editions[0], 0);
  assert.ok(Math.abs(h.editions.at(-1) - .5) < .001);
  h.button.dispatchEvent(new Event('click'));
  const frozen = h.editions.at(-1);
  h.visible(false);
  h.visible(true);
  assert.equal(h.editions.at(-1), frozen);
  assert.equal(h.frames.size, 0);
  h.button.dispatchEvent(new Event('click'));
  for (let ms = 20000; ms <= 35000; ms += 100) h.frame(ms);
  assert.equal(h.editions.at(-1), 0);
  assert.ok(h.editions.includes(1));
  assert.ok(h.editions.some((value, i) => value > 0 && value < h.editions[i - 1]));
});

test('a failed shader leaves the poster in place and stops drawing', async t => {
  const warning = t.mock.method(console, 'warn', () => {});
  const h = await hero(t, { fail: true });
  h.visible(true);
  h.frame(100);
  assert.equal(warning.mock.callCount(), 1);
  assert.ok(h.canvas.hidden && h.button.hidden);
  assert.equal(h.frames.size, 0);
});

test('restore the scene after losing a graphics context', async t => {
  const h = await hero(t);
  h.visible(true);
  h.frame(100);
  h.canvas.dispatchEvent(new Event('webglcontextlost'));
  assert.ok(h.canvas.hidden && h.button.hidden);
  assert.equal(h.frames.size, 0);
  h.canvas.dispatchEvent(new Event('webglcontextrestored'));
  h.frame(200);
  assert.equal(h.starts(), 2);
  assert.equal(h.canvas.hidden, false);
});
