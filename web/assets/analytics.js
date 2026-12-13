/* Umami's automatic link handler cancels navigation before replaying it.
 * Observe clicks instead so downloads and dialogs work independently of analytics. */
'use strict';

(() => {
  function track(name, data) {
    if (location.hostname !== 'saschb2b.github.io') return;
    try {
      window.umami?.track(name, data);
    } catch (error) {
      console.warn('Umami event unavailable', error);
    }
  }

  window.trackSiteEvent = track;

  function placement(link) {
    if (link.closest('#thanks')) return 'thanks';
    if (link.closest('.site-header')) return 'nav';
    if (link.closest('footer')) return 'footer';
    if (link.closest('.hero')) return 'hero';
    if (link.closest('.cta-card')) return 'cta';
    return link.closest('section[id]')?.id || 'page';
  }

  document.addEventListener('click', event => {
    const link = event.target.closest('a[href]');
    if (!link || 'lightbox' in link.dataset) return;
    if ('downloadTrigger' in link.dataset) {
      const [version, file] = link.pathname.split('/').slice(-2);
      track('download', {
        platform: link.closest('.os-row').dataset.os,
        slot: link.closest('#best') ? 'best' : 'list',
        version, file,
      });
      return;
    }

    const from = placement(link);
    const path = link.pathname;
    if (link.hostname === 'buymeacoffee.com') {
      track('outbound', { from, to: 'coffee' });
    } else if (link.hostname === 'github.com') {
      const to = link.id === 'sha256sums-link' ? 'checksums'
        : path.includes('/issues') ? 'issues' : path.includes('/releases') ? 'release' : 'github';
      track('outbound', { from, to });
    } else if (link.hostname === 'recomplauncher.com') {
      track('outbound', { from, to: 'recomplauncher' });
    } else if (path.includes('/docs/')) {
      track('go-wiki', { from, page: path.split('/docs/')[1] || 'index' });
    } else if (path.endsWith('/play/')) {
      track('go-play', { from });
    } else if (path.endsWith('/download/') && !link.getAttribute('href').startsWith('#')) {
      const platform = link.hash === '#systems' ? 'all' : link.hash.slice(1) || 'all';
      track('go-download', { from, platform });
    } else if (link.hash) {
      track('navigate', { from, to: link.hash.slice(1) });
    }
  });

  document.addEventListener('toggle', event => {
    const details = event.target;
    if (!details.open || details.tagName !== 'DETAILS') return;
    if (details.closest('.history') || details.closest('.site-nav')) return;
    const row = details.closest('.os-row');
    if (row) {
      track('install-guide', { platform: row.dataset.os, slot: details.closest('#best') ? 'best' : 'list' });
    } else {
      track('requirements');
    }
  }, true);
})();
