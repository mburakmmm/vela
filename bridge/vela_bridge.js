/*
 * Vela Browser Bridge (Vela Wire 1)
 * Minimal audited transport & subscription bootstrap; zero policy authority.
 */
(() => {
  "use strict";

  const WIRE_VERSION = 1;
  const DEFAULT_TIMEOUT_MS = 30000;
  let nextSeq = 1;
  const listeners = new Map();

  function sendNative(rawWire) {
    if (
      window.webkit &&
      window.webkit.messageHandlers &&
      window.webkit.messageHandlers.vela &&
      typeof window.webkit.messageHandlers.vela.postMessage === "function"
    ) {
      return window.webkit.messageHandlers.vela.postMessage(rawWire);
    }
    if (
      window.chrome &&
      window.chrome.webview &&
      typeof window.chrome.webview.postMessage === "function"
    ) {
      window.chrome.webview.postMessage(rawWire);
      return Promise.resolve(null);
    }
    return Promise.reject(new Error("ERR_UNSUPPORTED: native Vela transport unavailable"));
  }

  function invoke(cmd, args, options) {
    if (typeof cmd !== "string" || cmd.length === 0) {
      return Promise.reject(new Error("ERR_WIRE_INVALID: command must be a non-empty string"));
    }
    const opts = options || {};
    const timeoutMs =
      typeof opts.timeout === "number" && opts.timeout > 0 ? opts.timeout : DEFAULT_TIMEOUT_MS;
    const signal = opts.signal || null;

    if (signal && signal.aborted) {
      return Promise.reject(new Error("ERR_ABORTED: request aborted"));
    }

    const reqId = "v1-" + String(nextSeq++);
    const payload = JSON.stringify({
      v: WIRE_VERSION,
      kind: "req",
      id: reqId,
      cmd: cmd,
      args: args === undefined || args === null ? {} : args
    });

    return new Promise((resolve, reject) => {
      let settled = false;
      const timer = setTimeout(() => {
        if (!settled) {
          settled = true;
          reject(new Error("ERR_TIMEOUT: command timed out"));
        }
      }, timeoutMs);

      function finishOk(res) {
        if (settled) return;
        settled = true;
        clearTimeout(timer);
        if (signal && onAbort) signal.removeEventListener("abort", onAbort);
        resolve(res);
      }

      function finishErr(err) {
        if (settled) return;
        settled = true;
        clearTimeout(timer);
        if (signal && onAbort) signal.removeEventListener("abort", onAbort);
        reject(err instanceof Error ? err : new Error(String(err)));
      }

      const onAbort = signal
        ? () => finishErr(new Error("ERR_ABORTED: request aborted"))
        : null;
      if (signal && onAbort) {
        signal.addEventListener("abort", onAbort, { once: true });
      }

      sendNative(payload).then(
        (rawReply) => {
          if (settled) return;
          if (typeof rawReply !== "string") {
            finishErr(new Error("ERR_WIRE_INVALID: non-string native reply"));
            return;
          }
          try {
            const msg = JSON.parse(rawReply);
            if (!msg || msg.v !== WIRE_VERSION || msg.kind !== "res" || msg.id !== reqId) {
              finishErr(new Error("ERR_WIRE_INVALID: mismatched wire response"));
              return;
            }
            if (msg.ok === true) {
              finishOk(msg.result);
            } else {
              const code = msg.error && msg.error.code ? msg.error.code : "ERR_INTERNAL";
              const text = msg.error && msg.error.message ? msg.error.message : "command failed";
              finishErr(new Error(code + ": " + text));
            }
          } catch (e) {
            finishErr(e);
          }
        },
        (err) => finishErr(err)
      );
    });
  }

  function subscribe(eventName, handler) {
    if (typeof eventName !== "string" || eventName.length === 0 || typeof handler !== "function") {
      throw new Error("ERR_WIRE_INVALID: invalid subscribe arguments");
    }
    let set = listeners.get(eventName);
    if (!set) {
      set = new Set();
      listeners.set(eventName, set);
    }
    set.add(handler);
    return () => {
      const current = listeners.get(eventName);
      if (current) {
        current.delete(handler);
        if (current.size === 0) listeners.delete(eventName);
      }
    };
  }

  Object.defineProperty(window, "__vela_dispatch_event", {
    value: (rawJson) => {
      if (typeof rawJson !== "string") return;
      try {
        const msg = JSON.parse(rawJson);
        if (!msg || msg.v !== WIRE_VERSION || msg.kind !== "event") return;
        const set = listeners.get(msg.event);
        if (!set) return;
        for (const fn of set) {
          try {
            fn(msg.data);
          } catch (_) {
            /* isolate listener errors */
          }
        }
      } catch (_) {
        /* ignore malformed event frames */
      }
    },
    writable: false,
    configurable: false
  });

  Object.defineProperty(window, "vela", {
    value: Object.freeze({ invoke, subscribe }),
    writable: false,
    configurable: false
  });
})();
