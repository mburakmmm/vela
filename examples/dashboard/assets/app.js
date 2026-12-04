(() => {
  "use strict";
  const TOTAL = 10000;
  const ROW_H = 34;
  const viewport = document.getElementById("viewport");
  const spacer = document.getElementById("spacer");
  const filterInput = document.getElementById("filter-input");
  const summary = document.getElementById("summary");
  const toast = document.getElementById("vela-toast");
  const palette = document.getElementById("vela-palette");
  const paletteBtn = document.getElementById("palette-btn");
  const refreshBtn = document.getElementById("refresh-btn");

  const allRows = Array.from({ length: TOTAL }, (_, i) => ({
    id: i + 1,
    service: "svc-" + String((i % 97) + 1),
    status: i % 19 === 0 ? "degraded" : "healthy",
    latencyMs: (i * 7) % 45 + 1
  }));
  let filtered = allRows;
  let rafPending = false;

  function renderSlice() {
    rafPending = false;
    spacer.style.height = String(filtered.length * ROW_H) + "px";
    const scrollTop = viewport.scrollTop;
    const viewH = viewport.clientHeight || 380;
    const start = Math.max(0, Math.floor(scrollTop / ROW_H) - 4);
    const end = Math.min(filtered.length, Math.ceil((scrollTop + viewH) / ROW_H) + 4);

    const frag = document.createDocumentFragment();
    for (let i = start; i < end; i++) {
      const r = filtered[i];
      const div = document.createElement("div");
      div.className = "v-row";
      div.setAttribute("role", "row");
      div.style.transform = "translateY(" + String(i * ROW_H) + "px)";
      div.textContent = "#" + r.id + " · " + r.service + " · " + r.status + " · " + r.latencyMs + "ms";
      frag.appendChild(div);
    }
    spacer.replaceChildren(frag);
    summary.textContent = String(filtered.length) + " rows";
  }

  function scheduleRender() {
    if (!rafPending) {
      rafPending = true;
      requestAnimationFrame(renderSlice);
    }
  }

  viewport.addEventListener("scroll", scheduleRender, { passive: true });
  filterInput.addEventListener("input", () => {
    const q = filterInput.value.trim().toLowerCase();
    filtered = q ? allRows.filter((r) => r.service.includes(q) || r.status.includes(q)) : allRows;
    viewport.scrollTop = 0;
    scheduleRender();
  });

  paletteBtn.addEventListener("click", () => {
    if (palette && typeof palette.showModal === "function") palette.showModal();
  });

  window.addEventListener("keydown", (e) => {
    if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === "k") {
      e.preventDefault();
      if (palette && typeof palette.showModal === "function") palette.showModal();
    }
  });

  refreshBtn.addEventListener("click", async () => {
    try {
      const stats = await window.vela.invoke("dashboard.stats", {});
      toast.textContent = "Synced: " + JSON.stringify(stats);
    } catch (err) {
      toast.textContent = String(err);
    }
  });

  renderSlice();
})();
