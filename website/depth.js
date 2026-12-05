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
