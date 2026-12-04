(() => {
  "use strict";
  const form = document.getElementById("echo-form");
  const input = document.getElementById("msg-input");
  const output = document.getElementById("echo-output");

  form.addEventListener("submit", async (e) => {
    e.preventDefault();
    output.textContent = "Sending...";
    try {
      const res = await window.vela.invoke("app.echo", { message: input.value });
      output.textContent = JSON.stringify(res);
    } catch (err) {
      output.textContent = "Error: " + (err && err.message ? err.message : String(err));
    }
  });
})();
