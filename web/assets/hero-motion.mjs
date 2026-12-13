// Only start the renderer when the backdrop is on screen. The still is the
// default until a complete frame is ready, including after WebGL context loss.
export function animateHero(canvas, button, createScene) {
  const reduced = matchMedia('(prefers-reduced-motion: reduce)');
  let visible = false, paused = false, lost = false;
  let draw, frame, last, time = 0;

  function render() {
    try {
      draw(time, document.documentElement.dataset.edition);
    } catch (error) {
      console.warn('Using the still hero background', error);
      canvas.hidden = button.hidden = true;
      draw = null;
      return;
    }
    canvas.hidden = button.hidden = false;
  }

  function tick(now) {
    if (last === undefined || now - last >= 1000 / 30 - 1) {
      time += last === undefined ? 0 : Math.min(now - last, 100) / 1000;
      last = now;
      render();
    }
    if (draw) frame = requestAnimationFrame(tick);
  }

  function update() {
    cancelAnimationFrame(frame);
    last = undefined;
    if (reduced.matches || lost) {
      canvas.hidden = button.hidden = true;
      return;
    }
    if (!visible || document.hidden) return;
    if (draw === undefined) draw = createScene(canvas);
    if (!draw) return;
    if (!paused) frame = requestAnimationFrame(tick);
    else render();
  }

  button.addEventListener('click', () => {
    paused = !paused;
    button.ariaLabel = paused ? 'Play background animation' : 'Pause background animation';
    button.className = paused ? 'hero-motion paused' : 'hero-motion';
    update();
  });
  canvas.addEventListener('webglcontextlost', event => {
    event.preventDefault();
    lost = true;
    update();
  });
  canvas.addEventListener('webglcontextrestored', () => {
    lost = false;
    draw = undefined;
    update();
  });
  reduced.addEventListener('change', update);
  document.addEventListener('visibilitychange', update);
  document.addEventListener('editionchange', update);
  new IntersectionObserver(([entry]) => {
    visible = entry.isIntersecting;
    update();
  }).observe(canvas.parentElement);
}
