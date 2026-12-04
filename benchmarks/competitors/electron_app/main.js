const { app, BrowserWindow, ipcMain } = require("electron");
const { execFileSync } = require("child_process");
const path = require("path");

app.disableHardwareAcceleration = false;
const mode = process.argv.includes("--mode=cold") ? "cold" : "bench";

let count = 0;
let lastNs = 0n;
let firstNs = 0n;
let endNs = 0n;
const latNs = [];

function sampleTreePs(rootPid) {
  const out = execFileSync("/bin/sh", [
    "-c",
    `ps -eo pid=,ppid=,rss= | awk -v root=${rootPid} -v probe=$$ '{p[$1]=$2; r[$1]=$3} END {for (i in p) {if (i==probe || p[i]==probe) continue; c=i; ok=0; while (c>1) {if (c==root) {ok=1; break} c=p[c]} if (ok) {t+=r[i]; if (i!=root) ch++}} print r[root], t, ch+0}'`
  ], { encoding: "utf8" }).trim().split(/\s+/);
  return {
    host_rss_kib: parseInt(out[0] || "0", 10),
    tree_rss_kib: parseInt(out[1] || "0", 10),
    child_procs: parseInt(out[2] || "0", 10)
  };
}

ipcMain.handle("bench.mode", () => mode);

ipcMain.handle("bench.echo", (_ev, d) => {
  const now = process.hrtime.bigint();
  if (count === 10) firstNs = now;
  if (count > 10 && lastNs > 0n) {
    latNs.push(Number(now - lastNs));
    endNs = now;
  }
  lastNs = now;
  count += 1;
  return { ok: true, len: typeof d === "string" ? d.length : 0 };
});

ipcMain.handle("bench.done", () => {
  if (mode === "cold") {
    app.exit(0);
    return { done: true };
  }
  setTimeout(() => {
    const sorted = [...latNs].sort((a, b) => a - b);
    const n = sorted.length;
    const p50 = n > 0 ? Math.floor(sorted[Math.floor((n * 50) / 100)] / 1000) : 0;
    const p95 = n > 0 ? Math.floor(sorted[Math.floor((n * 95) / 100)] / 1000) : 0;
    const p99 = n > 0 ? Math.floor(sorted[Math.floor((n * 99) / 100)] / 1000) : 0;
    const durNs = Number(endNs - firstNs);
    const rps = durNs > 0 ? Math.floor((n * 1e9) / durNs) : 0;
    const mem = sampleTreePs(process.pid);
    console.log(JSON.stringify({
      framework: "electron",
      ok: n >= 140,
      samples: n,
      ipc_1k_p50_us: p50,
      ipc_1k_p95_us: p95,
      ipc_1k_p99_us: p99,
      ipc_1k_rps: rps,
      host_rss_kib: mem.host_rss_kib,
      tree_rss_kib: mem.tree_rss_kib,
      child_procs: mem.child_procs
    }));
    app.exit(0);
  }, 1500);
  return { done: true };
});

app.whenReady().then(() => {
  const win = new BrowserWindow({
    width: 480,
    height: 320,
    show: false,
    webPreferences: {
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      devTools: false,
      preload: path.join(__dirname, "preload.js")
    }
  });
  win.loadFile(path.join(__dirname, "index.html"));
});
