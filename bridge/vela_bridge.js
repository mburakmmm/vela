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
  const pendingReplies = new Map();
  const activeDeadlines = new Map();
  let sweepTimer = null;

  function ensureSweepTimer() {
    if (sweepTimer !== null) return;
    sweepTimer = setInterval(() => {
      if (activeDeadlines.size === 0) {
        clearInterval(sweepTimer);
        sweepTimer = null;
        return;
      }
      const now = Date.now();
      for (const [id, entry] of activeDeadlines) {
        if (now >= entry.deadline) {
          activeDeadlines.delete(id);
          entry.onTimeout();
        }
      }
      if (activeDeadlines.size === 0) {
        clearInterval(sweepTimer);
        sweepTimer = null;
      }
    }, 250);
  }

  function decodeBase64ToBytes(b64) {
    if (typeof atob === "function") {
      const bin = atob(b64);
      const out = new Uint8Array(bin.length);
      for (let i = 0; i < bin.length; i++) {
        out[i] = bin.charCodeAt(i) & 0xff;
      }
      return out;
    }
    return b64;
  }

  function encodeBytesToBase64(bytes) {
    const view = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes);
    if (typeof btoa === "function") {
      let s = "";
      for (let i = 0; i < view.length; i++) {
        s += String.fromCharCode(view[i]);
      }
      return btoa(s);
    }
    return "";
  }

  function dispatchEventMsg(msg) {
    if (!msg || msg.v !== WIRE_VERSION || msg.kind !== "event") return;
    const set = listeners.get(msg.event);
    if (!set) return;
    let payload = msg.data;
    if (payload && typeof payload === "object" && payload.data && typeof payload.data === "object" && payload.data.__vela_binary === true && typeof payload.data.data_b64 === "string") {
      payload = Object.assign({}, payload, { bytes: decodeBase64ToBytes(payload.data.data_b64) });
    }
    for (const fn of set) {
      try {
        fn(payload);
      } catch (_) {
        /* isolate listener errors */
      }
    }
  }

  function handleWebView2Incoming(raw) {
    const str = typeof raw === "string" ? raw : JSON.stringify(raw);
    try {
      const msg = typeof raw === "string" ? JSON.parse(raw) : raw;
      if (msg && msg.v === WIRE_VERSION && msg.kind === "res" && pendingReplies.has(msg.id)) {
        const resolveFn = pendingReplies.get(msg.id);
        pendingReplies.delete(msg.id);
        resolveFn(str);
        return;
      }
      dispatchEventMsg(msg);
    } catch (_) {
      /* ignore malformed frame */
    }
  }

  if (
    window.chrome &&
    window.chrome.webview &&
    typeof window.chrome.webview.addEventListener === "function"
  ) {
    window.chrome.webview.addEventListener("message", (ev) => {
      handleWebView2Incoming(ev && ev.data);
    });
  }

  function sendNative(reqId, rawWire) {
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
      return new Promise((resolve) => {
        pendingReplies.set(reqId, resolve);
        window.chrome.webview.postMessage(rawWire);
      });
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
      let timer = null;
      const onTimeout = () => {
        pendingReplies.delete(reqId);
        if (!settled) {
          settled = true;
          reject(new Error("ERR_TIMEOUT: command timed out"));
        }
      };

      if (timeoutMs < 1000) {
        timer = setTimeout(onTimeout, timeoutMs);
      } else {
        activeDeadlines.set(reqId, { deadline: Date.now() + timeoutMs, onTimeout });
        ensureSweepTimer();
      }

      function finishOk(res) {
        if (settled) return;
        settled = true;
        if (timer !== null) clearTimeout(timer);
        else activeDeadlines.delete(reqId);
        if (signal && onAbort) signal.removeEventListener("abort", onAbort);
        resolve(res);
      }

      function finishErr(err) {
        if (settled) return;
        settled = true;
        if (timer !== null) clearTimeout(timer);
        else activeDeadlines.delete(reqId);
        if (signal && onAbort) signal.removeEventListener("abort", onAbort);
        reject(err instanceof Error ? err : new Error(String(err)));
      }

      const onAbort = signal
        ? () => finishErr(new Error("ERR_ABORTED: request aborted"))
        : null;
      if (signal && onAbort) {
        signal.addEventListener("abort", onAbort, { once: true });
      }

      sendNative(reqId, payload).then(
        (rawReply) => {
          pendingReplies.delete(reqId);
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
        (err) => {
          pendingReplies.delete(reqId);
          finishErr(err);
        }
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

  function invokeBinary(command, bytes, extraArgs, options) {
    const view = bytes instanceof Uint8Array ? bytes : new Uint8Array(bytes || []);
    const payload = Object.assign({}, extraArgs || {}, {
      __vela_binary: true,
      byte_len: view.byteLength,
      data_b64: encodeBytesToBase64(view)
    });
    return invoke(command, payload, options);
  }

  function createChannel(channelId, onMessage) {
    if (typeof channelId !== "string" || channelId.length === 0 || typeof onMessage !== "function") {
      throw new Error("ERR_WIRE_INVALID: invalid createChannel arguments");
    }
    const evName = "vela.channel:" + channelId;
    const unsub = subscribe(evName, (frame) => {
      onMessage(frame);
      if (frame && frame.is_final === true) {
        unsub();
      }
    });
    return Object.freeze({ id: channelId, close: unsub });
  }

  Object.defineProperty(window, "__vela_dispatch_event", {
    value: (rawJson) => {
      if (typeof rawJson !== "string") return;
      try {
        dispatchEventMsg(JSON.parse(rawJson));
      } catch (_) {
        /* ignore malformed event frames */
      }
    },
    writable: false,
    configurable: false
  });

  if (typeof document !== "undefined") {
    document.addEventListener("mousedown", (ev) => {
      if (!ev || ev.button !== 0 || !ev.target || typeof ev.target.closest !== "function") return;
      if (ev.target.closest("button, input, textarea, select, option, a, [contenteditable]")) return;
      if (ev.target.closest("[data-vela-drag-region]")) {
        invoke("vela.window.start_drag", {}).catch(() => {});
      }
    });
  }

  Object.defineProperty(window, "vela", {
    value: Object.freeze({ invoke, invokeBinary, subscribe, createChannel }),
    writable: false,
    configurable: false
  });
})();
