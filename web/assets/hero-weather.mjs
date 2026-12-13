// Only the fully visible storm gets lightning. The channel fades before the
// clouds stop glowing, then a short damped tremor reaches the camera.
export function lightning(time) {
  const t = time % 26;
  const second = t >= 20.25;
  const age = t - (second ? 20.25 : 14.2);
  if (age < 0 || age > 1.4) return { x: 0, y: 0, flash: 0, bolt: 0 };
  const rise = Math.min(1, age / .06);
  const flash = rise * Math.exp(-3.8 * Math.max(0, age - .06));
  const bolt = rise * Math.exp(-6 * Math.max(0, age - .1)) * (second ? -1 : 1);
  const delay = Math.max(0, age - .22);
  const shake = .0028 * Math.exp(-5.4 * delay);
  return {
    x: .62 * shake * Math.sin(37 * delay),
    y: shake * Math.sin(48 * delay),
    flash, bolt,
  };
}
