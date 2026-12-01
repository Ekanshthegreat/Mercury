(() => {
  const data = JSON.parse(document.querySelector('#fill-data').textContent);
  const chart = document.querySelector('#fill-chart');
  const slider = document.querySelector('#tape-time');
  const play = document.querySelector('#play-tape');
  const group = document.querySelector('#policy-buttons');
  const namespace = 'http://www.w3.org/2000/svg';
  let regime = data.regimes[0], selected = '', running = false, previous = null, clock = 0;
  slider.max = data.seconds;
  const element = (name, attributes, text) => {
    const node = document.createElementNS(namespace, name);
    for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, value);
    if (text !== undefined) node.textContent = text;
    chart.append(node);
    return node;
  };
  function draw() {
    chart.replaceChildren();
    const policies = data.traces[regime];
    const time = Number(slider.value);
    const maximum = Math.max(data.quantity, ...Object.values(policies).map(points => points.at(-1)?.[1] ?? 0), 1);
    const x = value => 70 + value / data.seconds * 890;
    const y = value => 245 - value / maximum * 210;
    for (let i = 0; i <= 4; i++) {
      const quantity = maximum * i / 4;
      element('line', {x1:70, x2:960, y1:y(quantity), y2:y(quantity), stroke:'#e1e7e8'});
      element('text', {x:55, y:y(quantity)+4, 'text-anchor':'end', class:'axis-label'}, Math.round(quantity).toLocaleString());
    }
    for (let i = 0; i <= 4; i++) element('text', {x:x(data.seconds*i/4), y:275, 'text-anchor':'middle', class:'axis-label'}, `${data.seconds*i/4}s`);
    element('text', {x:70, y:18, class:'axis-label'}, 'Filled shares');
    const names = Object.keys(policies).sort((a,b) => (a === selected) - (b === selected));
    for (const name of names) {
      let path = `M${x(0)},${y(0)}`, quantity = 0;
      for (const [at, filled] of policies[name]) {
        if (at > time) break;
        path += `H${x(at)}V${y(filled)}`;
        quantity = filled;
      }
      path += `H${x(time)}`;
      element('path', {d:path, fill:'none', stroke:name === selected ? '#276773' : '#bcc8cb', 'stroke-width':name === selected ? 3 : 1.5});
      if (name === selected) {
        element('circle', {cx:x(time), cy:y(quantity), r:5, fill:'#276773'});
        document.querySelector('#filled-value').textContent = `${quantity.toLocaleString()} / ${data.quantity.toLocaleString()} shares`;
      }
    }
    if (!names.length) document.querySelector('#filled-value').textContent = 'No fills exported';
    element('line', {x1:x(time), x2:x(time), y1:30, y2:245, stroke:'#526d75', 'stroke-dasharray':'3 5'});
    document.querySelector('#tape-clock').textContent = `${time.toFixed(1)} / ${data.seconds}s`;
    for (const button of group.children) button.setAttribute('aria-pressed', button.dataset.policy === selected);
  }
  function stop() { running = false; previous = null; play.textContent = 'Play · 4×'; }
  function frame(now) {
    if (!running) return;
    if (previous !== null) clock = Math.min(data.seconds, clock + Math.min((now-previous)/1000, 0.25)*4);
    slider.value = clock;
    previous = now;
    draw();
    if (Number(slider.value) >= data.seconds) stop(); else requestAnimationFrame(frame);
  }
  function chooseRegime() {
    stop(); clock = data.seconds / 2; slider.value = clock;
    regime = data.regimes[Number(document.querySelector('#regime').value)];
    const names = Object.keys(data.traces[regime]);
    if (!names.includes(selected)) selected = names.includes('twap') ? 'twap' : names[0];
    group.replaceChildren();
    for (const name of names) {
      const button = document.createElement('button');
      button.type = 'button'; button.textContent = name === 'twap' ? 'TWAP' : name === 'pov' ? 'POV' : name[0].toUpperCase()+name.slice(1);
      button.dataset.policy = name;
      button.addEventListener('click', () => { selected = name; draw(); });
      group.append(button);
    }
    draw();
  }
  play.addEventListener('click', () => {
    if (running) { stop(); return; }
    if (Number(slider.value) >= data.seconds) slider.value = 0;
    clock = Number(slider.value);
    running = true; previous = null; play.textContent = 'Pause'; requestAnimationFrame(frame);
  });
  slider.addEventListener('input', () => { stop(); clock = Number(slider.value); draw(); });
  document.querySelector('#regime').addEventListener('change', chooseRegime);
  document.addEventListener('visibilitychange', () => { if (document.hidden) stop(); });
  chooseRegime();
})();
