// The design pages' script on three small pages: choosing, searching and going back. No browser needed.
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const path = require('node:path');

const script = fs.readFileSync(path.join(__dirname, '../web/assets/design.js'), 'utf8');

/* A reader on the design pages. `did` records what the script scrolled to and what it gave the focus. */
function open(hash = '', state = null) {
  const did = [];
  const heard = {};
  const listener = name => ({ addEventListener(event, handler) { heard[name + event] = handler; } });
  const scrolls = id => ({ id, scrollIntoView: ({ behavior }) => did.push(`${behavior} scroll to ${id}`) });
  const pages = [['overview', 'Overview', 'start'], ['parts/pop-up', 'Pop-up', 'three names', 'dropdown select'],
    ['parts/checkbox', 'Checkbox', 'two states, more are a pop-up', 'toggle']].map(([id, title, text, tags]) => {
    const heading = { textContent: title, focus: () => did.push(`focus on ${title}`) };
    const page = { ...scrolls(id), textContent: `${title} ${text}`, dataset: { tags }, querySelector: () => heading };
    page.closest = () => page;
    return page;
  });
  const states = { ...scrolls('parts/checkbox/states'), closest: () => pages[2] };
  const links = pages.map((page, i) => ({ textContent: page.textContent.split(' ')[0], hash: '#' + page.id, hidden: false, marked: false,
    closest: () => i ? group : null, setAttribute() { this.marked = true; }, removeAttribute() { this.marked = false; }, click() { go(this.hash); } }));
  const group = { querySelector: what => what === 'h2' ? { textContent: 'Parts' } : links.find(link => link.closest() && !link.hidden) };
  const list = () => ({ children: [], append(child) { this.children.push(child); } });
  const search = { value: '', ...listener('search ') };
  const select = { ...list(), ...listener('select '), focus: () => did.push('focus on the select') };
  const none = { hidden: true };
  const picker = { hidden: true, querySelector: what => ({ input: search, select, p: none })[what] };
  const document = {
    title: 'Design system', activeElement: null, querySelector: () => picker, createElement: list,
    querySelectorAll: what => ({ '.topics a': links, '.topics div': [group], '.articles > article': pages })[what],
    getElementById: id => [...pages, states].find(element => element.id === id) || null,
  };
  const location = { at: hash, get hash() { return this.at; }, set hash(to) { this.at = to && '#' + to.replace('#', ''); } };
  const history = { state, replaceState(value) { this.state = value; } };
  const window = { addEventListener(event, handler) { heard[event] = handler; } };

  // The browser's part: a new address has no state yet, Back and Forward bring the old one. It takes the focus away.
  function go(to, before = null) {
    location.hash = to;
    history.state = before;
    heard.popstate();
    document.activeElement = null;
    heard.hashchange();
  }
  vm.runInNewContext(script, { document, window, location, history, Option: function (text, value) { Object.assign(this, { text, value }); } });
  return { did, document, links, go, none, picker, select,
    shown: () => pages.filter(page => !page.hidden).map(page => page.id).join(),
    marked: () => links.filter(link => link.marked).map(link => link.textContent).join(),
    type(words) { search.value = words; heard['search input'](); return links.filter(link => !link.hidden).map(link => link.textContent).join(); },
    enter: () => heard['search keydown']({ key: 'Enter' }),
    choose(value) { document.activeElement = select; select.value = value; heard['select change'](); go(location.hash); } };
}

test('the address opens its page, and none opens the overview without scrolling', () => {
  const start = open();
  assert.equal(start.shown(), 'overview');
  assert.deepEqual(start.did, []);
  assert.equal(start.picker.hidden, false);
  assert.equal(open('#gone').shown(), 'overview');
  const deep = open('#parts/checkbox/states');
  assert.equal(deep.shown(), 'parts/checkbox');
  assert.equal(deep.marked(), 'Checkbox');
  assert.equal(deep.document.title, 'Checkbox · Design system');
  assert.deepEqual(deep.did, ['instant scroll to parts/checkbox/states']);
});

test('a chosen page is read from its title, and a heading of the open page is scrolled to', () => {
  const { links, go, did, shown } = open();
  links[2].click();
  assert.equal(shown(), 'parts/checkbox');
  assert.deepEqual(did.splice(0), ['instant scroll to parts/checkbox', 'focus on Checkbox']);
  go('#parts/checkbox/states');
  assert.deepEqual(did.splice(0), ['auto scroll to parts/checkbox/states']);
});

test('Back and a reload leave the place to the browser', () => {
  const { links, go, did, shown } = open();
  links[1].click();
  did.length = 0;
  go('', 'seen');
  assert.equal(shown(), 'overview');
  assert.deepEqual(did, ['focus on Overview']);
  assert.deepEqual(open('#parts/checkbox', 'seen').did, []);
});

test('a phone gets the same pages in a select, which keeps the focus', () => {
  const { select, choose, did, shown } = open();
  assert.equal(select.children[0].value, 'overview');
  assert.equal(select.children[1].label, 'Parts');
  assert.deepEqual(select.children[1].children.map(option => option.text), ['Pop-up', 'Checkbox']);
  choose('parts/checkbox');
  assert.equal(shown(), 'parts/checkbox');
  assert.deepEqual(did, ['instant scroll to parts/checkbox', 'focus on the select']);
});

test('the search looks through the pages and their tags, and Enter opens the best one', () => {
  const page = open();
  assert.equal(page.type('dropdown'), 'Pop-up');
  assert.equal(page.type('popup'), 'Pop-up,Checkbox');
  assert.equal(page.type('states toggle'), 'Checkbox');
  assert.equal(page.none.hidden, true);
  page.enter();
  assert.equal(page.shown(), 'parts/checkbox');
  assert.equal(page.type('nothing'), '');
  assert.equal(page.none.hidden, false);
  page.enter();
  assert.equal(page.shown(), 'parts/checkbox');
  assert.equal(page.type(''), 'Overview,Pop-up,Checkbox');
  page.type('Checkbox');
  page.enter();
  assert.equal(page.shown(), 'parts/checkbox');
});
