/* The design pages: the address picks the page (#components/checkbox) or a heading in it (#components/checkbox/states).
 * The other pages are hidden, the list at the side can be searched, and a phone gets a select in its place. Without this
 * script all pages stand below each other and every link still works. */
'use strict';

(() => {
  const picker = document.querySelector('.picker');
  const search = picker.querySelector('input');
  const select = picker.querySelector('select');
  const links = [...document.querySelectorAll('.topics a')];
  const pages = [...document.querySelectorAll('.articles > article')];
  const site = document.title;
  let current, focus;

  const find = hash => document.getElementById(decodeURIComponent(hash.slice(1)));
  // "popup" finds the pop-up.
  const plain = text => text.toLowerCase().replaceAll('-', '');

  function filter() {
    const words = plain(search.value).split(/\s+/);
    for (const link of links) {
      const page = find(link.hash);
      const text = plain(page.textContent + ' ' + (page.dataset.tags || ''));
      link.hidden = !words.every(word => text.includes(word));
    }
    for (const group of document.querySelectorAll('.topics div')) {
      group.hidden = !group.querySelector('a:not([hidden])');
    }
    picker.querySelector('p').hidden = links.some(link => !link.hidden);
  }

  function show() {
    const target = find(location.hash);
    const page = target?.closest('.articles > article') || pages[0];
    const heading = page.querySelector('h2');
    const first = !current;
    const changed = page !== current;
    // Whoever chose a page reads on from its title. The select keeps the focus for the next choice.
    if (changed && !first) focus = document.activeElement === select ? select : heading;
    current = page;
    for (const other of pages) other.hidden = other !== page;
    for (const link of links) {
      if (link.hash.slice(1) === page.id) link.setAttribute('aria-current', 'page');
      else link.removeAttribute('aria-current');
    }
    select.value = page.id;
    document.title = page === pages[0] ? site : heading.textContent + ' · ' + site;
    // On Back, Forward and a reload the browser puts the reader where they were.
    if (history.state === 'seen') return;
    history.replaceState('seen', '');
    if (target || !first) (target || page).scrollIntoView({ behavior: changed ? 'instant' : 'auto' });
  }

  for (const link of links) {
    const title = link.closest('.topics div')?.querySelector('h2').textContent;
    let group = title ? [...select.children].find(child => child.label === title) : select;
    if (!group) {
      group = document.createElement('optgroup');
      group.label = title;
      select.append(group);
    }
    group.append(new Option(link.textContent, link.hash.slice(1)));
  }
  select.addEventListener('change', () => { location.hash = select.value; });
  search.addEventListener('input', filter);
  search.addEventListener('keydown', event => {
    if (event.key !== 'Enter') return;
    const found = links.filter(link => !link.hidden);
    (found.find(link => plain(link.textContent).includes(plain(search.value).trim())) || found[0])?.click();
  });
  // popstate comes before the browser puts the reader back, so the page is there again by then. hashchange comes last,
  // when the browser has taken the focus away.
  window.addEventListener('popstate', show);
  window.addEventListener('hashchange', () => {
    show();
    focus?.focus({ preventScroll: true });
    focus = null;
  });
  picker.hidden = false;
  show();
})();
