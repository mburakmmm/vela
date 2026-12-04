const { contextBridge, ipcRenderer } = require("electron");

contextBridge.exposeInMainWorld("benchApi", {
  getMode: () => ipcRenderer.invoke("bench.mode"),
  echo: (d) => ipcRenderer.invoke("bench.echo", d),
  done: () => ipcRenderer.invoke("bench.done")
});
