const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

for (const page of ['index.html', 'download/index.html', 'parity/index.html']) {
  test(`${page} keeps the five section links in Explore and offers browser play`, () => {
    const html = fs.readFileSync(path.join(__dirname, '../web', page), 'utf8');
    const header = html.match(/<header class="site-header">([\s\S]*?)<\/header>/)[1];
    assert.doesNotMatch(header, /data-set-edition/);
    const sections = header.match(/<summary>Explore<\/summary>([\s\S]*?)<\/details>/)[1];
    for (const id of ['features', 'performance', 'editor', 'compare', 'gallery']) {
      assert.ok(sections.includes('#' + id));
    }
    assert.match(header, /href="(?:\.\.\/)?play\/"/);
  });
}

test('the homepage pairs direct downloads with the official launcher badge', () => {
  const html = fs.readFileSync(path.join(__dirname, '../web/index.html'), 'utf8');
  const hero = html.match(/<header class="hero">([\s\S]*?)<\/header>/)[1];
  assert.match(hero, /id="hero-download-cta" href="download\/"/);
  assert.match(hero, /href="https:\/\/recomplauncher.com"[^>]*>\s*<img [^>]*alt="Get it on RecompLauncher"/);
});
