/*
 * Vela Typed Frontend SDK (Zero-Node Browser Runtime Wrapper over window.vela)
 */
(() => {
  "use strict";

  function bridge() {
    if (typeof window === "undefined" || !window.vela) {
      throw new Error("ERR_INTERNAL: window.vela bridge is not initialized");
    }
    return window.vela;
  }

  function inv(cmd, args, opts) {
    return bridge().invoke(cmd, args || {}, opts);
  }

  const windowApi = Object.freeze({
    startDrag: (opts) => inv("vela.window.start_drag", {}, opts),
    setTitle: (title, opts) => inv("vela.window.set_title", { title }, opts),
    setBounds: (x, y, width, height, opts) => inv("vela.window.set_bounds", { x, y, width, height }, opts),
    close: (opts) => inv("vela.window.close", {}, opts),
    openDevtools: (opts) => inv("vela.window.open_devtools", {}, opts)
  });

  const fsApi = Object.freeze({
    readText: (path, opts) => inv("fs.read_text", { path }, opts),
    writeText: (path, content, opts) => inv("fs.write_text", { path, content }, opts),
    listDir: (path, opts) => inv("fs.list_dir", { path }, opts),
    mkdir: (path, opts) => inv("fs.mkdir", { path }, opts),
    remove: (path, recursive, opts) => inv("fs.remove", { path, recursive: !!recursive }, opts),
    rename: (from, to, opts) => inv("fs.rename", { from, to }, opts),
    exists: (path, opts) => inv("fs.exists", { path }, opts)
  });

  const dialogApi = Object.freeze({
    openFile: (options, opts) => inv("dialog.open_file", options || {}, opts),
    openFolder: (options, opts) => inv("dialog.open_folder", options || {}, opts),
    saveFile: (options, opts) => inv("dialog.save_file", options || {}, opts),
    message: (options, opts) => inv("dialog.message", options || {}, opts)
  });

  const clipboardApi = Object.freeze({
    readText: (opts) => inv("clipboard.read_text", {}, opts),
    writeText: (text, opts) => inv("clipboard.write_text", { text }, opts)
  });

  const shellApi = Object.freeze({
    openUrl: (url, opts) => inv("shell.open_url", { url }, opts),
    exec: (program, args, opts) => inv("shell.exec", { program, args: args || [] }, opts)
  });

  const notificationApi = Object.freeze({
    send: (spec, opts) => inv("notification.send", spec || {}, opts)
  });

  const storeApi = Object.freeze({
    get: (key, opts) => inv("store.get", { key }, opts),
    set: (key, value, opts) => inv("store.set", { key, value }, opts),
    delete: (key, opts) => inv("store.delete", { key }, opts)
  });

  const eventsApi = Object.freeze({
    subscribe: (eventName, handler) => bridge().subscribe(eventName, handler),
    onWindowResized: (handler) => bridge().subscribe("vela.window.resized", handler),
    onWindowMoved: (handler) => bridge().subscribe("vela.window.moved", handler),
    onWindowFocused: (handler) => bridge().subscribe("vela.window.focused", handler),
    onWindowBlurred: (handler) => bridge().subscribe("vela.window.blurred", handler),
    onFileDrop: (handler) => bridge().subscribe("vela.file_drop", handler),
    onMenuClick: (handler) => bridge().subscribe("vela.menu_click", handler),
    onTrayClick: (handler) => bridge().subscribe("vela.tray.click", handler),
    onShortcut: (handler) => bridge().subscribe("vela.shortcut.triggered", handler),
    onDeepLink: (handler) => bridge().subscribe("vela.deeplink.open", handler),
    onSecondInstance: (handler) => bridge().subscribe("vela.single_instance.args", handler)
  });

  const ptyApi = Object.freeze({
    spawn: (shellPath, cwd, cols, rows, opts) => inv("pty.spawn", { shell_path: shellPath, cwd: cwd || ".", cols: cols || 80, rows: rows || 24 }, opts),
    write: (ptyId, data, opts) => inv("pty.write", { pty_id: ptyId, data }, opts),
    read: (ptyId, maxBytes, opts) => inv("pty.read", { pty_id: ptyId, max_bytes: maxBytes || 4096 }, opts),
    resize: (ptyId, cols, rows, opts) => inv("pty.resize", { pty_id: ptyId, cols, rows }, opts),
    close: (ptyId, opts) => inv("pty.close", { pty_id: ptyId }, opts)
  });

  const channelsApi = Object.freeze({
    createChannel: (channelId, onMessage) => bridge().createChannel(channelId, onMessage),
    invokeBinary: (command, bytes, extraArgs, opts) => bridge().invokeBinary(command, bytes, extraArgs, opts)
  });

  const updaterApi = Object.freeze({
    check: (opts) => inv("updater.check", {}, opts),
    apply: (opts) => inv("updater.apply", {}, opts)
  });

  if (typeof window !== "undefined") {
    Object.defineProperty(window, "velaSdk", {
      value: Object.freeze({
        windowApi,
        fsApi,
        dialogApi,
        clipboardApi,
        shellApi,
        notificationApi,
        storeApi,
        eventsApi,
        ptyApi,
        channelsApi,
        updaterApi
      }),
      writable: false,
      configurable: false
    });
  }
})();
