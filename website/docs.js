(() => {
  const search = document.querySelector("#docs-search");
  const results = document.querySelector("#search-results");
  const sidebar = document.querySelector("#sidebar nav");
  const index = JSON.parse(document.querySelector("#search-index").textContent);
  search.addEventListener("input", () => {
    const terms = search.value
      .toLowerCase()
      .trim()
      .split(/\s+/)
      .filter(Boolean);
    results.replaceChildren();
    results.hidden = !terms.length;
    sidebar.hidden = !!terms.length;
    if (!terms.length) return;
    const hits = index
      .filter((item) =>
        terms.every((term) =>
          (item.title + " " + item.text).toLowerCase().includes(term),
        ),
      )
      .slice(0, 10);
    for (const hit of hits) {
      const link = document.createElement("a");
      link.href = hit.href;
      const title = document.createElement("strong");
      title.textContent = hit.title;
      const excerpt = document.createElement("small");
      const position = Math.max(
        0,
        hit.text.toLowerCase().indexOf(terms[0]) - 35,
      );
      excerpt.textContent =
        (position ? "…" : "") + hit.text.slice(position, position + 130) + "…";
      link.append(title, excerpt);
      results.append(link);
    }
    if (!hits.length) {
      const note = document.createElement("p");
      note.textContent =
        "No matching sections. Try “recovery”, “build” or “state”.";
      results.append(note);
    }
  });
  const menu = document.querySelector("#menu-toggle");
  menu.addEventListener("click", () => {
    const open = document.body.classList.toggle("menu-open");
    menu.setAttribute("aria-expanded", open);
  });
  document.addEventListener("keydown", (event) => {
    if (event.key === "Escape") {
      document.body.classList.remove("menu-open");
      menu.setAttribute("aria-expanded", false);
      search.blur();
    }
  });
  const theme = document.querySelector("#theme-toggle");
  try {
    const saved = localStorage.getItem("handbook-theme");
    if (saved === "light" || saved === "dark")
      document.documentElement.dataset.theme = saved;
  } catch {
    /* Reading remains available without storage. */
  }
  theme.addEventListener("click", () => {
    const next =
      document.documentElement.dataset.theme === "light" ? "dark" : "light";
    document.documentElement.dataset.theme = next;
    try {
      localStorage.setItem("handbook-theme", next);
    } catch {
      /* Theme still changes for this page. */
    }
  });
  for (const pre of document.querySelectorAll("pre")) {
    const code = pre.querySelector("code");
    if (!code) continue;
    const button = document.createElement("button");
    button.type = "button";
    button.className = "copy-code";
    button.textContent = "Copy";
    button.setAttribute("aria-label", "Copy code block");
    button.addEventListener("click", async () => {
      const status = document.querySelector("#copy-status");
      try {
        await navigator.clipboard.writeText(code.textContent);
        status.textContent = "Copied to clipboard";
        button.textContent = "Copied";
      } catch {
        status.textContent =
          "Clipboard unavailable. Select the code to copy it.";
      }
      setTimeout(() => {
        status.textContent = "";
        button.textContent = "Copy";
      }, 2200);
    });
    pre.append(button);
  }
  for (const map of document.querySelectorAll(".architecture-map")) {
    const description = map.querySelector("#step-description");
    const descriptions = JSON.parse(description.dataset.descriptions);
    for (const button of map.querySelectorAll("[data-step]"))
      button.addEventListener("click", () => {
        for (const other of map.querySelectorAll("[data-step]"))
          other.setAttribute("aria-pressed", other === button);
        description.textContent = descriptions[Number(button.dataset.step)];
      });
  }
  const observer = new IntersectionObserver(
    (entries) => {
      for (const entry of entries)
        if (entry.isIntersecting) {
          for (const link of document.querySelectorAll(".on-this-page a"))
            link.classList.toggle(
              "active",
              link.hash === "#" + entry.target.id,
            );
        }
    },
    { rootMargin: "-100px 0px -65% 0px" },
  );
  for (const heading of document.querySelectorAll(
    "article h2[id],article h3[id]",
  ))
    observer.observe(heading);
})();
