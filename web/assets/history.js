'use strict';

(() => {
  const list = document.querySelector('.case-list');
  const input = list.querySelector('input');
  const rows = [...list.querySelectorAll('tbody tr')];
  list.querySelector('label').hidden = false;
  input.addEventListener('input', () => {
    const query = input.value.toLowerCase().trim();
    let count = 0;
    for (const row of rows) {
      row.hidden = !row.textContent.toLowerCase().includes(query);
      if (!row.hidden) count++;
    }
    list.querySelector('output').textContent = query ? count + ' of ' + rows.length : '';
  });
})();
