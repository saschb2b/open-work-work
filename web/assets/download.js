/* Open Work Work — Download page controller:
 *  - Auto-detects visitor OS and promotes its row to the Best Pick card
 *  - Hydrates live GitHub latest release download URLs, sizes, and SHA-256 digests
 *  - Opens the Buy Me a Coffee thank-you modal after every download click without
 *    blocking the browser download, and restores it via sessionStorage if the browser
 *    briefly leaves and returns to the page.
 */
'use strict';

(() => {
  const BEST_TITLES = {
    windows: 'Recommended for your Windows PC',
    macos: 'Recommended for your Mac (Apple Silicon)',
    linux: 'Recommended for your Linux PC',
    deck: 'Recommended for your Steam Deck',
    android: 'Recommended for your Android device',
    portmaster: 'Recommended for your PortMaster handheld',
  };

  const entryFor = (os) => Object.hasOwn(BEST_TITLES, os)
    ? document.querySelector(`#systems .os-row[data-os="${os}"]`) : null;

  function pickBest(os, detected) {
    const best = document.getElementById('best');
    const entry = entryFor(os);
    if (!best || !entry) return;
    const copy = entry.cloneNode(true);
    best.querySelector('.best-slot').replaceChildren(copy);
    best.dataset.os = os;
    const title = document.getElementById('best-title');
    if (title) title.textContent = os === detected ? BEST_TITLES[os] : 'Selected platform';
    best.hidden = false;
  }

  function initBestPick() {
    const asked = location.hash.slice(1);
    const detected = window.OWW.detectPlatform();
    pickBest(entryFor(asked) ? asked : detected, detected);

    window.addEventListener('hashchange', () => {
      const h = location.hash.slice(1);
      if (!h || !entryFor(h)) return;
      pickBest(h, detected);
      const best = document.getElementById('best');
      if (best) best.scrollIntoView({ block: 'start' });
    });
  }

  function formatSize(bytes) {
    if (!Number.isFinite(bytes) || bytes <= 0) return '';
    return `${(bytes / 1048576).toFixed(1)} MB`;
  }

  async function hydrateRelease() {
    const pill = document.getElementById('release-hint');
    const rel = window.OWW ? await window.OWW.fetchLatestRelease() : null;
    if (!rel || !Array.isArray(rel.assets)) return;

    const date = rel.published_at
      ? new Date(rel.published_at).toLocaleDateString('en-US', { year: 'numeric', month: 'short', day: 'numeric' })
      : '';

    if (pill) {
      pill.replaceChildren();
      const link = document.createElement('a');
      link.href = rel.html_url;
      link.target = '_blank';
      link.rel = 'noopener';
      link.textContent = rel.tag_name;
      pill.append('Latest release: ', link, date ? ` · ${date}` : '');
    }

    const matchAsset = (pattern) => {
      try {
        const re = new RegExp(pattern, 'i');
        return rel.assets.find((a) => re.test(a.name)) || null;
      } catch (_) {
        return null;
      }
    };

    for (const a of document.querySelectorAll('a[data-asset-pattern]')) {
      const asset = matchAsset(a.dataset.assetPattern);
      const row = a.closest('.os-row');
      const isPrimary = a.classList.contains('primary-dl');

      if (asset) {
        a.href = asset.browser_download_url;
        if (asset.digest) a.title = asset.digest;
        if (isPrimary && row) {
          const meta = row.querySelector('.os-meta');
          if (meta) {
            meta.textContent = `${rel.tag_name} · ${formatSize(asset.size)} · ${asset.name}`;
          }
        }
      } else {
        console.warn('Using packaged download for missing release asset', a.href);
      }
    }

    const sums = rel.assets.find((a) => a.name === 'SHA256SUMS.txt');
    const sumsLink = document.getElementById('sha256sums-link');
    if (sums && sumsLink) sumsLink.href = sums.browser_download_url;
  }

  function initThanksDialog() {
    const dialog = document.getElementById('thanks');
    if (!dialog || typeof dialog.showModal !== 'function') return;

    const KEY = 'oww-thanks';
    const OWED_MS = 10 * 60 * 1000;
    const fileBadge = document.getElementById('thanks-file');
    let opener = null;
    let pressedOutside = false;

    const owe = (file, platform) => {
      try { sessionStorage.setItem(KEY, JSON.stringify({ file, platform, at: Date.now() })); } catch (_) { /* ignore */ }
    };
    const settle = () => {
      try { sessionStorage.removeItem(KEY); } catch (_) { /* ignore */ }
    };
    const owed = () => {
      try {
        const raw = sessionStorage.getItem(KEY);
        if (!raw) return null;
        const kept = JSON.parse(raw);
        if (kept && Date.now() - kept.at < OWED_MS) return kept;
      } catch (_) { /* ignore */ }
      settle();
      return null;
    };

    function openThanks(fileName, platform, on) {
      if (dialog.open) return;
      if (fileBadge) {
        if (fileName) {
          fileBadge.textContent = `Downloading: ${fileName}`;
          fileBadge.hidden = false;
        } else {
          fileBadge.hidden = true;
        }
      }
      dialog.showModal();
      window.trackSiteEvent?.('thanks-open', { platform, on });
    }

    document.addEventListener('click', (e) => {
      const link = e.target.closest('a[data-download-trigger]');
      if (!link || dialog.open || e.defaultPrevented) return;
      opener = link;
      const fileName = link.pathname.split('/').pop();
      const platform = link.closest('.os-row').dataset.os;
      owe(fileName, platform);
      setTimeout(() => openThanks(fileName, platform, 'download'), 60);
    });

    window.addEventListener('pageshow', () => {
      const kept = owed();
      if (!kept || dialog.open) return;
      openThanks(kept.file || '', kept.platform || 'unknown', 'return');
    });

    const closeBtn = dialog.querySelector('.thanks-close');
    if (closeBtn) closeBtn.addEventListener('click', () => dialog.close());

    dialog.addEventListener('keydown', (e) => {
      if (e.key !== 'Tab') return;
      const stops = dialog.querySelectorAll('a[href], button:not([disabled])');
      if (!stops.length) return;
      const first = stops[0];
      const last = stops[stops.length - 1];
      if (document.activeElement !== (e.shiftKey ? first : last)) return;
      e.preventDefault();
      (e.shiftKey ? last : first).focus();
    });

    dialog.addEventListener('pointerdown', (e) => { pressedOutside = e.target === dialog; });
    dialog.addEventListener('click', (e) => {
      if (e.target.closest('a[href]')) settle();
      if (e.target === dialog && pressedOutside) dialog.close();
      pressedOutside = false;
    });

    dialog.addEventListener('close', () => {
      settle();
      if (opener && opener.isConnected) opener.focus({ preventScroll: true });
      opener = null;
    });
  }

  document.addEventListener('DOMContentLoaded', () => {
    initBestPick();
    hydrateRelease();
    initThanksDialog();
  });
})();
