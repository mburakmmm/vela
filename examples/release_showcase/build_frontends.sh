#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
WORK_DIR="$ROOT_DIR/build/showcase_node"
DIST_DIR="$ROOT_DIR/build/showcase_dist"

mkdir -p "$WORK_DIR/src" "$DIST_DIR"

if [ ! -f "$WORK_DIR/package.json" ]; then
  cat > "$WORK_DIR/package.json" <<'EOF'
{
  "name": "vela-showcase-frontends",
  "private": true,
  "type": "module",
  "dependencies": {
    "react": "19.1.0",
    "react-dom": "19.1.0",
    "vue": "3.5.13",
    "svelte": "5.25.3"
  }
}
EOF
fi

if [ ! -d "$WORK_DIR/node_modules/react" ] || [ ! -d "$WORK_DIR/node_modules/vue" ] || [ ! -d "$WORK_DIR/node_modules/svelte" ]; then
  if command -v bun >/dev/null 2>&1; then
    (cd "$WORK_DIR" && bun install)
  elif command -v npm >/dev/null 2>&1; then
    (cd "$WORK_DIR" && npm install --no-audit --no-fund)
  else
    echo "error: bun or npm is required to build React/Vue/Svelte showcase bundles" >&2
    exit 1
  fi
fi

# 1. React entry (CSP-safe pure JS createElement, real React 19 + createRoot)
cat > "$WORK_DIR/src/react_entry.js" <<'EOF'
import React, { useEffect, useState } from "react";
import { createRoot } from "react-dom/client";

function VelaReactWidget({ onReady }) {
  const [ticks, setTicks] = useState(1);
  const [ipcReply, setIpcReply] = useState("Connecting...");

  async function pingHost(nextTick) {
    try {
      const res = await window.vela.invoke("showcase.stack_check", {
        stack: "react",
        framework: "React " + React.version,
        ticks: nextTick
      });
      setIpcReply("IPC OK (" + (res && res.host_us ? res.host_us + " us" : "verified") + ")");
      if (onReady) onReady({ ok: true, framework: "React " + React.version });
    } catch (e) {
      setIpcReply("ERR: " + String(e));
      if (onReady) onReady({ ok: false, error: String(e) });
    }
  }

  useEffect(() => {
    pingHost(1);
  }, []);

  return React.createElement(
    "div",
    { className: "stack-widget" },
    React.createElement(
      "div",
      { className: "widget-row" },
      React.createElement("span", { className: "tag" }, "React " + React.version),
      React.createElement("span", { className: "status-text" }, ipcReply)
    ),
    React.createElement(
      "div",
      { className: "widget-actions" },
      React.createElement(
        "button",
        {
          className: "btn",
          id: "btn-react-ping",
          onClick: () => {
            const nxt = ticks + 1;
            setTicks(nxt);
            pingHost(nxt);
          }
        },
        "Invoke Host (" + ticks + ")"
      )
    )
  );
}

window.VelaMountReact = function (container, onReady) {
  const root = createRoot(container);
  root.render(React.createElement(VelaReactWidget, { onReady }));
  return () => root.unmount();
};
EOF

# 2. Vue 3 entry (runtime-only h() render fn -> zero template eval, zero unsafe-eval)
cat > "$WORK_DIR/src/vue_entry.js" <<'EOF'
import { createApp, h, onMounted, ref, version as vueVersion } from "vue";

window.VelaMountVue = function (container, onReady) {
  const app = createApp({
    setup() {
      const ticks = ref(1);
      const ipcReply = ref("Connecting...");

      async function pingHost(nextTick) {
        try {
          const res = await window.vela.invoke("showcase.stack_check", {
            stack: "vue",
            framework: "Vue " + vueVersion,
            ticks: nextTick
          });
          ipcReply.value = "IPC OK (" + (res && res.host_us ? res.host_us + " us" : "verified") + ")";
          if (onReady) onReady({ ok: true, framework: "Vue " + vueVersion });
        } catch (e) {
          ipcReply.value = "ERR: " + String(e);
          if (onReady) onReady({ ok: false, error: String(e) });
        }
      }

      onMounted(() => {
        pingHost(1);
      });

      return () =>
        h("div", { class: "stack-widget" }, [
          h("div", { class: "widget-row" }, [
            h("span", { class: "tag" }, "Vue " + vueVersion),
            h("span", { class: "status-text" }, ipcReply.value)
          ]),
          h("div", { class: "widget-actions" }, [
            h(
              "button",
              {
                class: "btn",
                id: "btn-vue-ping",
                onClick: () => {
                  const nxt = ticks.value + 1;
                  ticks.value = nxt;
                  pingHost(nxt);
                }
              },
              "Invoke Host (" + ticks.value + ")"
            )
          ])
        ]);
    }
  });
  app.mount(container);
  return () => app.unmount();
};
EOF

# 3. Svelte 5 component precompiled to CSP-safe JS DOM client
cat > "$WORK_DIR/src/SvelteWidget.svelte" <<'EOF'
<script>
  import { onMount } from "svelte";
  let { onReady = null } = $props();
  let ticks = $state(1);
  let ipcReply = $state("Connecting...");

  async function pingHost(nextTick) {
    try {
      const res = await window.vela.invoke("showcase.stack_check", {
        stack: "svelte",
        framework: "Svelte 5",
        ticks: nextTick
      });
      ipcReply = "IPC OK (" + (res && res.host_us ? res.host_us + " us" : "verified") + ")";
      if (onReady) onReady({ ok: true, framework: "Svelte 5" });
    } catch (e) {
      ipcReply = "ERR: " + String(e);
      if (onReady) onReady({ ok: false, error: String(e) });
    }
  }

  onMount(() => {
    pingHost(1);
  });

  function handleClick() {
    const nxt = ticks + 1;
    ticks = nxt;
    pingHost(nxt);
  }
</script>

<div class="stack-widget">
  <div class="widget-row">
    <span class="tag">Svelte 5</span>
    <span class="status-text">{ipcReply}</span>
  </div>
  <div class="widget-actions">
    <button class="btn" id="btn-svelte-ping" onclick={handleClick}>Invoke Host ({ticks})</button>
  </div>
</div>
EOF

(cd "$WORK_DIR" && bun -e '
import { compile } from "svelte/compiler";
import fs from "fs";
const src = fs.readFileSync("src/SvelteWidget.svelte", "utf8");
const out = compile(src, { filename: "SvelteWidget.svelte", generate: "client", dev: false, runes: true });
fs.writeFileSync("src/SvelteWidget.compiled.js", out.js.code);
')

cat > "$WORK_DIR/src/svelte_entry.js" <<'EOF'
import { mount, unmount } from "svelte";
import SvelteWidget from "./SvelteWidget.compiled.js";

window.VelaMountSvelte = function (container, onReady) {
  const inst = mount(SvelteWidget, { target: container, props: { onReady } });
  return () => unmount(inst);
};
EOF

if command -v bun >/dev/null 2>&1; then
  (cd "$WORK_DIR" && bun build src/react_entry.js --outfile "$DIST_DIR/react_app.js" --minify --target=browser --format=iife --define:process.env.NODE_ENV='"production"')
  (cd "$WORK_DIR" && bun build src/vue_entry.js --outfile "$DIST_DIR/vue_app.js" --minify --target=browser --format=iife --define:__VUE_OPTIONS_API__='false' --define:__VUE_PROD_DEVTOOLS__='false' --define:__VUE_PROD_HYDRATION_MISMATCH_DETAILS__='false' --define:process.env.NODE_ENV='"production"')
  (cd "$WORK_DIR" && bun build src/svelte_entry.js --outfile "$DIST_DIR/svelte_app.js" --minify --target=browser --format=iife --define:process.env.NODE_ENV='"production"')
else
  echo "error: bun required to bundle showcase JS artifacts" >&2
  exit 1
fi

ls -lh "$DIST_DIR"
