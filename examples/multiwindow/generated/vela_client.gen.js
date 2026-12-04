// GENERATED FILE — DO NOT EDIT MANUALLY.
// Vela Wire 1 Typed JS Client (schema v1, namespace: multiwindow)
(() => {
  "use strict";
  const client = {
    noteSave(args, options) {
      return window.vela.invoke("note.save", args || {}, options);
    },
    windowStatus(args, options) {
      return window.vela.invoke("window.status", args || {}, options);
    }
  };
  Object.defineProperty(window, "velaClient", {
    value: Object.freeze(client),
    writable: false,
    configurable: false
  });
})();
