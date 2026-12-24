const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

for (const page of ['index.html', 'download/index.html', 'editor/index.html', 'parity/index.html', 'design/index.html']) {
  test(`${page} groups homepage sections in Explore and offers Map Editor, Design and browser play directly`, () => {
    const html = fs.readFileSync(path.join(__dirname, '../web', page), 'utf8');
    const header = html.match(/<header class="site-header">([\s\S]*?)<\/header>/)[1];
    assert.doesNotMatch(header, /data-set-edition/);
    const sections = header.match(/<summary>Explore<\/summary>([\s\S]*?)<\/details>/)[1];
    for (const id of ['features', 'opponents', 'performance', 'compare', 'gallery']) {
      assert.ok(sections.includes('#' + id));
    }
    for (const folder of ['editor', 'design']) {
      const link = page === `${folder}/index.html` ? './' : page === 'index.html' ? `${folder}/` : `../${folder}/`;
      assert.ok(header.split('</details>')[1].includes(`href="${link}"`), folder);
    }
    assert.match(header, /href="(?:\.\.\/)?play\/"/);
  });
}

test('the old #editor bookmark leads into the desktop tour', () => {
  const html = fs.readFileSync(path.join(__dirname, '../web/index.html'), 'utf8');
  assert.match(html.split('id="editor"')[1].split('</section>')[0], /href="editor\/"/);
});

test('the homepage pairs direct downloads with the official launcher badge', () => {
  const html = fs.readFileSync(path.join(__dirname, '../web/index.html'), 'utf8');
  const hero = html.match(/<header class="hero">([\s\S]*?)<\/header>/)[1];
  assert.match(hero, /id="hero-download-cta" href="download\/"/);
  assert.match(hero, /href="https:\/\/recomplauncher.com"[^>]*>\s*<img [^>]*alt="Get it on RecompLauncher"/);
});
