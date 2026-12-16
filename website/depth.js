(() => {
  if (
    !matchMedia("(hover: hover) and (pointer: fine)").matches ||
    matchMedia("(prefers-reduced-motion: reduce)").matches
  )
    return;
  const drawing = document.querySelector(".book-sculpture > svg");
  if (!drawing) return;
  let frame = 0;
  window.addEventListener(
    "pointermove",
    (event) => {
      cancelAnimationFrame(frame);
      frame = requestAnimationFrame(() => {
        const x = Math.max(
          -1,
          Math.min(1, (event.clientX / innerWidth) * 2 - 1),
        );
        const y = Math.max(
          -1,
          Math.min(1, (event.clientY / innerHeight) * 2 - 1),
        );
        drawing.style.setProperty("--depth-x", `${(-y * 2).toFixed(2)}deg`);
        drawing.style.setProperty("--depth-y", `${(x * 3).toFixed(2)}deg`);
        frame = 0;
      });
    },
    { passive: true },
  );
  window.addEventListener("blur", () => {
    cancelAnimationFrame(frame);
    drawing.style.removeProperty("--depth-x");
    drawing.style.removeProperty("--depth-y");
  });
})();

// Sweep the static opening asks. Prices are offsets from the midpoint.
(() => {
  const asks = [...document.querySelectorAll(".depth-level")]
    .filter(level => Number(level.dataset.tick) > 0)
    .sort((a, b) => Number(a.dataset.tick) - Number(b.dataset.tick));
  if (!asks.length) return;
  const slider = document.querySelector("#shares");
  slider.max = asks.reduce((total, level) => total + Number(level.dataset.size), 0);
  slider.value = Math.min(750, Number(slider.max));
  function quote() {
    const quantity = slider.valueAsNumber;
    let remaining = quantity;
    let cost = 0;
    let count = 0;
    for (const level of asks) {
      const take = Math.min(remaining, Number(level.dataset.size));
      level.classList.toggle("taken", take > 0);
      if (take) count++;
      cost += take * Number(level.dataset.tick);
      remaining -= take;
    }
    document.querySelector("#size").value = quantity.toLocaleString("en-US");
    document.querySelector("#fill").value =
      count + (count === 1 ? " level" : " levels") +
      " · avg +" + (cost / quantity).toFixed(2) + " ticks vs mid";
  }
  slider.addEventListener("input", quote);
  quote();
  document.querySelector("#baseline").hidden = true;
  document.querySelector("#sweep").hidden = false;
})();
