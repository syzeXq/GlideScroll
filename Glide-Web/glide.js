(() => {
  'use strict';
  const duration = 430;
  const end = 1 - 9 * Math.exp(-8);
  const impulses = [];
  let box, frame, direction, last, gain, position, applied;
  function stop() {
    if (frame) cancelAnimationFrame(frame);
    frame = 0;
    box = null;
    impulses.length = 0;
  }
  function scrollBox(event, sign) {
    const root = document.scrollingElement;
    for (const node of event.composedPath()) {
      if (!(node instanceof HTMLElement)) continue;
      if (node.matches('textarea,select,input,video,canvas,[role="slider"]') || node.isContentEditable) return null;
      if (node === root) break;
      if (node.scrollHeight <= node.clientHeight + 1) continue;
      const css = getComputedStyle(node);
      if (!/^(auto|scroll|overlay)$/.test(css.overflowY)) continue;
      if (css.scrollSnapType !== 'none' || css.flexDirection === 'column-reverse') return null;
      if (sign > 0 ? node.scrollTop < node.scrollHeight - node.clientHeight - .5 : node.scrollTop > .5) return node;
      if (css.overscrollBehaviorY !== 'auto') return null;
    }
    if (!root || root.scrollHeight <= root.clientHeight + 1) return null;
    const css = getComputedStyle(root);
    if (css.scrollSnapType !== 'none' || /hidden|clip/.test(css.overflowY)) return null;
    if (document.body && css.overflowY === 'visible' && /hidden|clip/.test(getComputedStyle(document.body).overflowY)) return null;
    return root;
  }
  function paint() {
    frame = 0;
    if (!box?.isConnected || Math.abs(box.scrollTop - applied) > 2) return stop();
    const now = performance.now();
    let sum = 0;
    for (let i = impulses.length - 1; i >= 0; i--) {
      const p = impulses[i];
      const x = Math.min(8, 8 * (now - p.time) / duration);
      const progress = (1 - (1 + x) * Math.exp(-x)) / end;
      sum += (progress - p.done) * p.distance;
      p.done = progress;
      if (x >= 8) impulses.splice(i, 1);
    }
    const limit = box.scrollHeight - box.clientHeight;
    position = Math.min(limit, Math.max(0, position + sum));
    box.scrollTo({top: position, behavior: 'instant'});
    applied = box.scrollTop;
    if (!impulses.length || position === 0 || position === limit) return stop();
    frame = requestAnimationFrame(paint);
  }
  function wheel(event) {
    if (event.defaultPrevented || !event.cancelable || event.ctrlKey || event.altKey ||
        event.shiftKey || event.metaKey || event.deltaX || !event.deltaY ||
        event.deltaMode === 2 || (!event.deltaMode && Math.abs(event.deltaY) < 16)) return stop();
    const sign = Math.sign(event.deltaY);
    const target = scrollBox(event, sign);
    if (!target) return stop();
    const top = target.scrollTop;
    if (sign > 0 ? top >= target.scrollHeight - target.clientHeight - .5 : top <= .5) return stop();
    const now = performance.now();
    if (target !== box || sign !== direction || Math.abs(top - applied) > 2) {
      stop();
      box = target;
      position = applied = top;
      direction = sign;
      gain = 1;
      last = -Infinity;
    }
    event.preventDefault();
    const cadence = Math.max(0, Math.min(1, (140 - (now - last)) / 105));
    gain = cadence === 0 ? 1 : Math.min(2.8, gain + .46 * cadence);
    last = now;
    const delta = event.deltaY * (event.deltaMode === 1 ? 40 : 1);
    impulses.push({time: now, distance: delta * 1.12 * gain, done: 0});
    if (!frame) frame = requestAnimationFrame(paint);
  }
  window.addEventListener('wheel', wheel, {passive: false});
  for (const type of ['pointerdown', 'keydown', 'blur', 'pagehide']) window.addEventListener(type, stop, true);
  document.addEventListener('visibilitychange', stop);
})();
