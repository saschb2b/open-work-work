/* Open Work Work — shared site behaviors:
 *  - Match the launcher screenshot and poster to the homepage scene
 *  - Visitor OS detection (Windows, macOS, Steam Deck, Linux, Android)
 *  - Mobile navigation toggle
 *  - Hero showcase switcher & screenshot lightbox
 *  - Live GitHub latest release tag hydration
 */
'use strict';

window.OWW = (() => {
  const REPO = 'saschb2b/open-work-work';

  const PLATFORMS = {
    windows: 'Windows',
    macos: 'macOS',
    deck: 'Steam Deck',
    linux: 'Linux',
    android: 'Android',
    portmaster: 'PortMaster',
  };

  function detectPlatform() {
    const ua = navigator.userAgent || '';
    const plat = (navigator.userAgentData && navigator.userAgentData.platform) || navigator.platform || '';
    if (/steamos|steam deck/i.test(ua) || (/valve steam/i.test(ua) && /linux|x11/i.test(ua))) return 'deck';
    if (/android/i.test(ua)) return 'android';
    if (/iphone|ipad|ipod|cros/i.test(ua) || (/mac/i.test(plat) && navigator.maxTouchPoints > 1)) return null;
    if (/win/i.test(plat) || /windows/i.test(ua)) return 'windows';
    if (/mac/i.test(plat) || /mac os x/i.test(ua)) return 'macos';
    if (/linux|x11/i.test(plat) || /linux|x11/i.test(ua)) return 'linux';
    return null;
  }

  document.addEventListener('editionchange', () => {
    const ed = document.documentElement.dataset.edition;
    for (const img of document.querySelectorAll('img[data-tft-src][data-roc-src]')) {
      img.src = ed === 'roc' ? img.dataset.rocSrc : img.dataset.tftSrc;
      const link = img.closest('a[data-lightbox]');
      if (link) link.href = img.src;
      if (img.dataset.tftAlt && img.dataset.rocAlt) {
        img.alt = ed === 'roc' ? img.dataset.rocAlt : img.dataset.tftAlt;
      }
    }
  });

  function initNavigation() {
    const toggle = document.querySelector('.nav-toggle');
    const nav = document.getElementById('site-nav');
    if (!toggle || !nav) return;
    const explore = nav.querySelector('details');
    const summary = explore.querySelector('summary');

    function close() {
      explore.open = false;
      nav.classList.remove('open');
      toggle.setAttribute('aria-expanded', 'false');
    }
    toggle.addEventListener('click', () => {
      if (nav.classList.contains('open')) return close();
      nav.classList.add('open');
      toggle.setAttribute('aria-expanded', 'true');
      summary.focus();
    });
    document.addEventListener('keydown', event => {
      if (event.key !== 'Escape') return;
      if (explore.open) {
        explore.open = false;
        summary.focus();
      } else if (nav.classList.contains('open')) {
        close();
        toggle.focus();
      }
    });
    document.addEventListener('click', event => {
      if (toggle.contains(event.target) || summary.contains(event.target)) return;
      close();
    });
    document.addEventListener('focusin', event => {
      if (!nav.contains(event.target) && event.target !== toggle) close();
      else if (!explore.contains(event.target)) explore.open = false;
    });
  }

  function initHeroOsCta() {
    const os = detectPlatform();
    const cta = document.getElementById('hero-download-cta');
    if (!os || !cta) return;
    cta.querySelector('[data-os-label]').textContent = 'Download for ' + PLATFORMS[os];
    cta.href = 'download/#' + os;
  }

  function initShowcaseTabs() {
    const tabs = [...document.querySelectorAll('.stage-tab')];
    function activate(current, initial = false) {
      if (!initial && current.getAttribute('aria-selected') !== 'true') {
        window.trackSiteEvent?.('feature', { tab: current.getAttribute('aria-controls') });
      }
      for (const tab of tabs) {
        const active = tab === current;
        tab.setAttribute('aria-selected', String(active));
        tab.tabIndex = active ? 0 : -1;
        document.getElementById(tab.getAttribute('aria-controls')).hidden = !active;
      }
    }
    if (tabs.length) activate(tabs[0], true);
    tabs.forEach((tab, index) => {
      tab.addEventListener('click', () => activate(tab));
      tab.addEventListener('keydown', (event) => {
        const next = { ArrowRight: index + 1, ArrowLeft: index - 1, Home: 0, End: tabs.length - 1 }[event.key];
        if (next === undefined) return;
        event.preventDefault();
        const target = tabs[(next + tabs.length) % tabs.length];
        activate(target);
        target.focus();
      });
    });
  }

  function initLightbox() {
    const dialog = document.getElementById('lightbox');
    if (!dialog || typeof dialog.showModal !== 'function') return;
    const img = dialog.querySelector('img');
    const cap = dialog.querySelector('figcaption');
    const original = dialog.querySelector('.lightbox-original');
    const closeBtn = dialog.querySelector('.lightbox-close');
    let opener = null;

    document.addEventListener('click', (e) => {
      const trigger = e.target.closest('[data-lightbox]');
      if (!trigger) return;
      const srcImg = trigger.querySelector('img');
      if (!srcImg) return;
      e.preventDefault();
      opener = trigger;
      img.src = trigger.href;
      original.href = trigger.href;
      img.alt = srcImg.alt || '';
      cap.textContent = trigger.dataset.caption || srcImg.alt || '';
      dialog.showModal();
      window.trackSiteEvent?.('screenshot', {
        file: trigger.pathname.split('/').pop(),
        from: trigger.closest('#gallery') ? 'gallery' : 'features',
      });
    });

    closeBtn.addEventListener('click', () => dialog.close());
    dialog.addEventListener('click', (e) => {
      if (e.target === dialog) dialog.close();
    });
    dialog.addEventListener('close', () => {
      if (opener && opener.isConnected) opener.focus({ preventScroll: true });
      opener = null;
    });
  }

  let releasePromise = null;
  function fetchLatestRelease() {
    if (!releasePromise) {
      releasePromise = fetch('https://api.github.com/repos/' + REPO + '/releases/latest')
        .then(response => {
          if (!response.ok) throw new Error('GitHub returned ' + response.status);
          return response.json();
        })
        .catch(error => {
          console.warn('Using packaged release links', error);
          return null;
        });
    }
    return releasePromise;
  }

  function initVersionBadges() {
    const els = [...document.querySelectorAll('[data-live-version]')];
    if (!els.length) return;
    fetchLatestRelease().then((rel) => {
      if (!rel || !rel.tag_name) return;
      for (const el of els) el.textContent = rel.tag_name;
    });
  }

  document.addEventListener('DOMContentLoaded', () => {
    initNavigation();
    initHeroOsCta();
    initShowcaseTabs();
    initLightbox();
    initVersionBadges();
  });

  return { detectPlatform, fetchLatestRelease };
})();
