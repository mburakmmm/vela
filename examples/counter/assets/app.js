(() => {
  "use strict";
  const countEl = document.getElementById("count-val");
  const statusEl = document.getElementById("status");
  const incBtn = document.getElementById("inc-btn");
  const decBtn = document.getElementById("dec-btn");

  async function update(delta) {
    try {
      const res = await window.vela.invoke("counter.increment", { delta });
      countEl.textContent = String(res.count);
      statusEl.textContent = "Synced with Nox host.";
    } catch (err) {
      statusEl.textContent = "Error: " + (err && err.message ? err.message : String(err));
    }
  }

  incBtn.addEventListener("click", () => update(1));
  decBtn.addEventListener("click", () => update(-1));
})();
