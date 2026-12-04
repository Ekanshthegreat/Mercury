(() => {
  const data = window.MERCURY_TRACES;
  const svg = document.querySelector("#market-field");
  const group = document.querySelector(".trace-policies");
  const slider = document.querySelector("#hero-time");
  const names = Object.keys(data.traces);
  let selected = "twap";
  const ns = "http://www.w3.org/2000/svg";
  const project = (time, quantity, lane) => [
    240 + time * 7 - lane * 39,
    490 - (quantity / data.quantity) * 245 - lane * 32,
  ];
  const element = (name, attrs, text) => {
    const node = document.createElementNS(ns, name);
    for (const [key, value] of Object.entries(attrs))
      node.setAttribute(key, value);
    if (text !== undefined) node.textContent = text;
    svg.append(node);
    return node;
  };
  const point = (time, quantity, lane) =>
    project(time, quantity, lane).join(",");
  const label = (name) =>
    name === "twap"
      ? "TWAP"
      : name === "pov"
        ? "POV"
        : name[0].toUpperCase() + name.slice(1);
  function draw() {
    const time = Number(slider.value);
    svg.replaceChildren();
    const defs = element("defs", {});
    const gradient = document.createElementNS(ns, "radialGradient");
    gradient.id = "market-glow";
    for (const [offset, opacity] of [
      ["0", ".13"],
      ["1", "0"],
    ]) {
      const stop = document.createElementNS(ns, "stop");
      stop.setAttribute("offset", offset);
      stop.setAttribute("stop-color", "#b0b8e1");
      stop.setAttribute("stop-opacity", opacity);
      gradient.append(stop);
    }
    defs.append(gradient);
    element("ellipse", {
      cx: 430,
      cy: 330,
      rx: 390,
      ry: 290,
      fill: "url(#market-glow)",
    });
    for (let tick = 0; tick <= 60; tick += 5)
      element("path", {
        d: `M${point(tick, 0, 0)}L${point(tick, 0, 4)}`,
        stroke: "#74819e",
        "stroke-opacity": ".2",
        fill: "none",
      });
    for (let lane = 0; lane < 5; lane++)
      element("path", {
        d: `M${point(0, 0, lane)}L${point(60, 0, lane)}`,
        stroke: "#74819e",
        "stroke-opacity": ".3",
        fill: "none",
      });
    names.forEach((name, lane) => {
      const chosen = name === selected;
      const points = data.traces[name];
      let path = `M${point(0, 0, lane)}`,
        quantity = 0;
      for (const [at, filled] of points) {
        if (at > time) break;
        path += `L${point(at, quantity, lane)}L${point(at, filled, lane)}`;
        quantity = filled;
      }
      path += `L${point(time, quantity, lane)}`;
      element("path", {
        d: path + `L${point(time, 0, lane)}L${point(0, 0, lane)}Z`,
        fill: chosen ? "#eab78b" : "#8497bf",
        "fill-opacity": chosen ? ".10" : ".025",
      });
      element("path", {
        d: path,
        fill: "none",
        stroke: chosen ? "#eab78b" : "#8292b1",
        "stroke-opacity": chosen ? ".95" : ".35",
        "stroke-width": chosen ? 2.2 : 1,
      });
      for (let tick = 0; tick <= time; tick += 3) {
        let atQuantity = 0;
        for (const [at, q] of points) {
          if (at > tick) break;
          atQuantity = q;
        }
        element("path", {
          d: `M${point(tick, 0, lane)}L${point(tick, atQuantity, lane)}`,
          stroke: chosen ? "#eab78b" : "#8292b1",
          "stroke-opacity": ".13",
          "stroke-width": ".6",
        });
      }
      const [x, y] = project(0, 0, lane);
      element(
        "text",
        {
          x: x - 12,
          y: y + 5,
          "text-anchor": "end",
          fill: chosen ? "#eab78b" : "#73809a",
          "font-size": 11,
          "font-family": "monospace",
        },
        label(name),
      );
      if (chosen) {
        element("circle", {
          cx: project(time, quantity, lane)[0],
          cy: project(time, quantity, lane)[1],
          r: 4,
          fill: "#f4cfab",
        });
        document.querySelector("#trace-readout").textContent =
          `${quantity.toLocaleString()} / ${data.quantity.toLocaleString()} shares`;
      }
    });
    for (let tick = 0; tick <= 60; tick += 15) {
      const [x, y] = project(tick, 0, 0);
      element(
        "text",
        {
          x,
          y: y + 24,
          fill: "#64748d",
          "font-size": 11,
          "font-family": "monospace",
        },
        `${tick}s`,
      );
    }
    document.querySelector("#hero-clock").textContent = time.toFixed(1) + "s";
    for (const button of group.children)
      button.setAttribute("aria-pressed", button.dataset.policy === selected);
  }
  for (const name of names) {
    const button = document.createElement("button");
    button.textContent = label(name);
    button.dataset.policy = name;
    button.type = "button";
    button.addEventListener("click", () => {
      selected = name;
      draw();
    });
    group.append(button);
  }
  slider.addEventListener("input", draw);
  draw();
})();
