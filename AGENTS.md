# AGENTS.md — Vela

> **Native power. Web freedom. Built with Nox.**
>
> Bu dosya Vela deposunda çalışan insan ve AI ajanları için bağlayıcı mühendislik sözleşmesidir. Bir tasarım hedefi, gerçekleştirilmiş özellik veya benchmark sonucu değildir. Her faz kanıt ile kapatılır. Bu belge 4 Aralık 2026 itibarıyla hazırlanmış başlangıç mimarisi ve teslimat planıdır.

## 0. Ajan çalışma protokolü

- İşe başlamadan bu dosyayı, mevcut `README.md`, `ROADMAP.md`, `docs/adr/`, `docs/status.md`, `nox.json`, `nox.lock` ve ilgili platform/test kodunu oku. Henüz yoksa P0'da oluştur; varmış gibi davranma.
- Nox'un resmi kaynak sözleşmesini ve sabitlenen sürümün dokümanını esas al. Sözde Nox sözdizimi, hayali stdlib API, private runtime sembolü veya doğrulanmamış derleyici bayrağı kullanma.
- Önce mevcut testi ve başarısızlığı yeniden üret, sonra en küçük doğru değişikliği yap. Kullanıcının ilgisiz değişikliklerine dokunma; testleri silme, gevşetme veya skip ile yeşile çevirme.
- Her görevde kapsam, önkoşullar, platformlar, güvenlik etkisi, testler ve ölçüm planını yaz. İş bitince `docs/status.md` ve roadmap maddesini kanıt bağlantıları ile güncelle. Başarısız/çalıştırılamayan testleri açıkça raporla.
- Graphify mevcutsa önce kod grafı ve kaynak:satır bağlantılarıyla bağımlılıkları analiz et. Nox ayrıştırıcısının doğruluğunu P0'da kontrol et; Nox FFI kenarlarını dahil et. Graf eskiyse yeniden üret; graf yoksa kaynak incelemesi yap. `scripts/graphify_refresh.sh` oluşturulursa değişiklik sonrasında ve commit öncesinde kullan. Grafı doğruluk kanıtı sayma.
- Büyük kararlar (renderer değişimi, ikinci runtime, zorunlu yeni bağımlılık, ABI/wire kırılması, güvenlik gevşemesi, Nox oranı bütçesi ihlali, lisans) ADR ve proje sahibinin açık onayı gerektirir. Geçici çözümler kalıcı mimariye dönüşemez.
- Ajan kendiliğinden tag atmaz, release/publish yapmaz, kimlik bilgisi istemez veya üretim imza anahtarını kullanmaz. CI yalnız yetkilendirilmiş release işinde yayın yapar.
- Kural önceliği: güvenlik ve doğruluk > platform doğruluğu > kaynak/bellek/latency bütçeleri > API ergonomisi > ek özellikler. Çelişkiyi saklama. Tamamlanmamış işi tamamlandı ilan etme.

## 1. Ürün vizyonu ve kapsam

Vela; Windows, macOS ve Linux için modern, güvenli, native derlenen web arayüzlü masaüstü uygulama framework'üdür. Electron'un web ekosistemi ve geliştirici ergonomisini, sistem WebView modelinin küçük dağıtım avantajıyla, Nox'un AOT ve otomatik bellek yönetimiyle birleştirir.

Hedefler:
- Native Nox çekirdeği, Nox CLI, Nox paketleyici, Nox IPC/policy, Nox eklenti ve native servis mantığı. Uygulamanın kendisi native executable; framework runtime'ı AOT, yorumlayıcı yok.
- Node.js, Python, Go, Rust, JVM veya .NET runtime'ı **son kullanıcı uygulamasında zorunlu değil**. React/Vue gibi araçlar geliştirmede kullanılabilir; Vela'nın kendisi bunlara bağımlı olmaz.
- WebView2 (Windows), WKWebView (macOS), WebKitGTK (Linux); sistem motoru varsayılan. Chromium, CEF, Node, Skia veya ikinci bir browser engine paketleme yok. Linux bağımlılıkları açık; WebView2 yoksa anlaşılır installer/doctor yolu.
- HTML/CSS/JS ekosistemi, Nyx UI ve Nox WASM; sıfır Node gerektiren şablonlar birinci sınıf. Vela UI modern bir opsiyonel tasarım sistemi, yeni tarayıcı/DOM motoru değil.
- Tek bir executable çekirdek, feature bazlı modüller, offline-first başlangıç, no telemetry by default. İsteğe bağlı ağ servisleri veya sidecar ancak açık manifest/izin ile.
- Electron/Tauri/Wails ile eşdeğer iş yükünde benchmark. Üstünlük iddiası ölçümsüz yapılmaz. Framework her Electron/Node API'sini emüle etmek zorunda değildir.

Kapsam dışı (1.0): mobil, browser engine geliştirme, Electron binary/drop-in uyumluluğu, OS/kernel, tüm Node ekosistemini port etme, Aura widget motorunu yeniden yazma, zorunlu local HTTP server, üretimde uzaktan kod yükleme, varsayılan self-update daemon, otomatik güvenilir olmayan plugin çalıştırma.

## 2. Değişmez ilkeler

1. Nox-first: platformdan bağımsız ürün davranışı yalnız `.nox` dosyalarında. Native shim yalnız platform ABI ve OS API adaptasyonu; içinde permission, IPC routing, business logic, JSON dispatch veya uygulama state machine'i bulunmaz.
2. Stable public API: NAPI / `extern def` / NNI / Plugin API kullan. Private runtime ABI, ARC object layout, derleyicinin private sembolleri ve tahmin edilen handle düzeni yasak. Deneysel Host ABI ancak ayrı ADR, sürüm kilidi ve conformance testiyle; varsayılan olarak Nox ana executable ve C ABI adaptörü.
3. Tüm kullanıcı-facing Nox API'leri statik tipli. `lowlevel` sadece doğrulanmış performans/ABI gereksiniminde, dar kapsam ve dokümante edilmiş invariant ile; dinamik tip kaçışı değildir. Ownership sözdizimi icat etme; Nox bellek yönetimi sözleşmesini koru.
4. UI ana thread'i hiçbir disk/network/uzun CPU işlemi, synchronous IPC, busy-loop, join veya kilit beklemesiyle bloke edilmez. OS event loop birincil; Nox görevleri kontrollü scheduler entegrasyonuyla yürür.
5. Renderer güvenilmez; varsayılan capability boş. Her mesajda gerçek frame/origin/window/webview/navigation generation doğrulaması, schema ve quota, permission kontrolü. JS tarafından beyan edilen kimliğe güvenme. İzin yoksa IPC yok.
6. Production'da loopback dahil HTTP listener, dev server, inspector ve hot-reload yok (açık ayrı özellik dışında). Asset'ler güvenli platform-local origin üzerinden; `file://` ile genel disk erişimi yok.
7. Platform farklarını saklama. Unsupported açık typed error, sessiz fallback yok; destek matrisi ve feature probe zorunlu. Her platformun WebView güvenlik güncellemelerine saygı; sandbox veya GPU'yu hız için kapatma yok.
8. Minimize copies; güvenli lifetime ve bounded memory öncelikli. Zero-copy yalnız ölçülmüş ve uçtan uca doğrulanmış durumda iddia edilebilir. JS/WASM/native ve process sınırları kopya gerektirebilir.
9. Gizli global mutable state yok. OS'nin zorunlu singleton girişleri açıkça belgeli, main-thread confined; AppContext lifecycle'ı bütün servisleri sahiplenir. Bir App içinde bir veya çok pencere.
10. Release yalnız gerçek GUI ve paket testleri, güvenlik testleri, benchmark ve bağımlılık taraması geçince. Test fixture ve stub üretim özelliği olarak sunulmaz.

## 3. Nox oranı ve bağımlılık politikası

| Katman | Uygulama dili | Kural |
|---|---|---|
| App, lifecycle, config, IPC, policy, assets, events, services | Nox | %100 first-party mantık |
| CLI, scaffolding, generators, packaging orchestration, benchmark harness | Nox | %100 mantık; sistem araçlarına kontrollü çağrı |
| Windows | Nox FFI/lowlevel + minimum C/C++ | COM ABI ve loader zorunluluğu kadar |
| macOS | Nox FFI + minimum Objective-C | AppKit/WebKit delegate, block ve ARC köprüsü kadar |
| Linux | Nox FFI | GTK/GLib/WebKit C API; gerekiyorsa küçük C shim |
| Browser bridge | Minimum JS | Transport, DOM/browser API ve platform bootstrapping; policy yok |
| Vela UI | Nox kaynak + WASM + CSS/HTML | Nyx UI yeniden kullanımı; JS sadece gerektiği kadar |

Hedef: production first-party el yazımı executable kaynak satırlarının >=%95'i Nox (1.0 hedefi; release öncesi P0 ölçümüyle fizibilite doğrula). >=%98 stretch. Core/CLI/policy/asset/IPC logic için %100 zorunlu. Oran güvenlikten önce gelmez. Hedef aşılamazsa şişirme, kod taşıma, generated code sayma veya ABI riskine girme; ADR ile gerçek gerekçe ve port planı yaz.

`scripts/measure-source` (Nox CLI üzerinden) her release için .nox, C/C++/ObjC, JS/TS ve diğer first-party executable LOC, toplam ve yüzdeyi yazmalı. Generated bindings, vendored code, boş satır, yorum ve örnek/testler ayrı raporlanır; CSS/HTML/JSON/YAML ayrı sayılır. Tüm el yazımı repo kaynaklarını içeren ikinci oran da yayımlanır. Sistem WebView kaynakları sayılmaz; platform bağımlılıkları ve kurulum boyutu ayrı gösterilir. AOT runtime'ının iç dili Nox oranı iddiasına dahil edilmez.

- Gereksiz framework, web server, JS runtime, serde katmanı veya genel amaçlı native wrapper alma. Her yeni dependency için binary/RAM/startup etkisi, lisans, güvenlik, bakım ve alternatif kaydı.
- `webview/webview` yalnız P0 karşılaştırma ve prototip için opsiyonel; kalıcı zorunlu dependency değil. İlk üretim adaptörlerinde platform resmi API'leri tercih edilir.
- Paketleri exact commit ile `nox.lock` üzerinden sabitle. Native SDK/header/loader ve üçüncü taraf kaynakları hash ve lisansla kilitle; runtime download yok. Build-time araçlar ve son kullanıcı bağımlılıkları ayrı.
- Nox derleyicisini/runtime'ı bu repo içinde fork etme, vendoring ile düzeltme yapma. Blokeri minimal repro ile upstream issue/PR olarak kaydet; gerekli sürüm çıkana dek feature gate veya açık blokaj. Self-hosted nightly zorunlu değil; stabil release ve pinli nightly CI ayrı.

## 4. Başlangıçta doğrulanan upstream durum ve P0 uyumluluk matrisi

Doküman incelemesi (4 Aralık 2026; gerçek derleme yapılmadı):
- Nox README AOT, statik tip, otomatik bellek yönetimi; public docs `extern def`, `noxc bindgen`, NAPI, NNI v1 ve Plugin API v1, async/concurrency, `noxc expand --json` (top-level `@export` için versioned metadata), `noxc build --emit-static-lib/--emit-shared-lib`, hosted desktop ve wasm32 hedeflerini belgeliyor. Host ABI deneysel; NNI/plugin yetkileri consent olup native sandbox değildir.
- Nyx README 0.30.26, CI Nox 2.2.113; `nyx-ui 1`, UI runtime, Worker, RPC allowlist, theme/layout/virtual list ve WASM yolu var. Nyx'in tüm HTTP stack'i Vela'ya taşınmayacak. Bu snapshot en son sürüm iddiası değil; exact commit/tag P0'da belirlenir.
- Aura README 1.3.1; macOS/Win32/X11/Wayland kabukları ve platform abstraction, native Skia renderer; lisans henüz seçilmemiş olarak belgelenmiş. Aura kodunu veya font/native modüllerini lisans açıklığa kavuşmadan kopyalama. Ortak platform API tasarımı koordine edilebilir, Vela build'ine Skia ve Aura otomatik bağlanmaz.
- Vela sürümü 0.1.0-dev önerilir. Nox min sürümü gerçek P0 compile/run probe ile belirle; Nyx adapter başlangıç adayı 2.2.113+; Vela core için otomatik aynı sınır varsayma.

P0 `docs/compatibility.md`: hedef başına compiler/tag/commit, backend, SDK, WebView API/runtime sürümü, minimum OS, build/test durumu, eksikler. Nox primitive ABI, ptr/null, structs/out params, UTF-8/UTF-16, callback/thread attach, teardown, host main-loop entegrasyonu, binary embedding, resource erişimi, async cancellation, wasm loader/DOM, feature elimination, code signing probe. `noxc expand` sadece belgelenmiş `@export` metadata için; Vela command metadata'ya uygunluğu test et. Gerekirse typed IDL ve Nox codegen; keyfi decorator metadata varsayma. Compiler veya runtime yeteneği yoksa blokajı kaydet; hayali API yasak.

## 5. Mimari ve depo ağacı

```
AGENTS.md                 # bu sözleşme
README.md / README.tr.md / ROADMAP.md / CHANGELOG.md / SECURITY.md / LICENSE
nox.json / nox.lock
vela/
  core/                   # AppContext, lifecycle, config, diagnostics
  platform/               # platform-neutral traits/protocols, capability probe
  platform/macos/         # Nox AppKit/WebKit adapter
  platform/windows/       # Nox Win32/WebView2 adapter
  platform/linux/         # Nox GTK/GLib/WebKitGTK adapter
  window/ webview/        # window registry, profile, navigation
  ipc/ security/          # protocol, typed codecs, dispatcher, policy
  assets/ events/ tasks/  # resource provider, event bus, cancellation
  services/               # fs, dialog, menu, tray, clipboard, notifications...
  storage/ plugin/ updater/ telemetry/  # optional feature modules
  ui/                     # Nox-first UI integration + tokens / styles
  adapters/nyx/ adapters/wasm/
  cli/ codegen/ packager/ # all in Nox
native/
  include/vela_platform.h # versioned C ABI; fixed width types
  macos/ windows/ linux/  # minimal leaf shims; no business logic
bridge/                   # browser JS bootstrap, SDK source, generated TS declarations
packages/                 # optional independently versioned extensions
schemas/                  # manifest, IPC, plugin, update schemas
examples/                 # hello, counter, files, dashboard, notes, multiwindow, nyx, wasm
benchmarks/               # comparable Electron/Tauri/Wails/Vela fixtures and runner
tests/                    # unit, contract, integration, fuzz, e2e, visual, packaging
scripts/                  # minimal bootstrap/platform tool glue, no product logic
docs/adr/ docs/status.md docs/compatibility.md docs/security/ docs/performance/
.github/workflows/
```

Names are planned paths, not existing implementation. Dependency graph: examples/CLI -> public facade -> app/service/UI adapters -> typed protocol/policy/platform interfaces -> OS adapters -> leaf native. Platform adapters never import UI or business modules; policy cannot be bypassed by plugins or IPC aliases. Platform-specific FFI is private. Core does not import Nyx/Aura/React. External dependencies hidden behind contracts. Compiler dead-code elimination verified by binary inspection; optional features use separate imports/build graph if elimination is insufficient.

## 6. Platform architecture and ABI

### 6.1 Supported targets

P0 validates macOS arm64 and x64, Windows x64, Linux x64 and arm64. Prioritize macOS arm64 proof then Windows x64 and Linux x64 before claiming cross-platform MVP. macOS x64/Linux arm64 become release Tier 1 only with real smoke/packaging evidence; Windows ARM64 experimental until noxc + SDK + WebView2 verified. Candidate floors: macOS 13+, Windows 11 supported builds, Ubuntu 24.04 LTS / supported Fedora baseline; finalize by SDK/runtime/security support matrix, not guesses. Native host builds for signed packages; no blanket cross-compile promise.

### 6.2 Platform implementations

- macOS: AppKit NSApplication/NSWindow + WKWebView; delegate and script handler with reply where available, content worlds where supported; native menu/tray/dialog, window chrome, WKWebsiteDataStore profiles. `WKURLSchemeHandler` for local assets. Respect main queue and autorelease pools. Objective-C class/block shim only where direct verified Nox ABI insufficient; no private Apple API or swizzling. Vibrancy via supported native APIs. Handle process termination.
- Windows: Win32 HWND/event loop, COM STA UI initialization and balanced uninitialize, WebView2 controller with async initialization, message/source/frame/navigation events, profile folders. Use official loader; choose static or dynamic loader by measured/legal build compatibility. Native HRESULT -> typed error. Minimal COM shim if vtable/callback ABI unsupported; preserve COM AddRef/Release/thread affinity. Use `WebResourceRequested` for embedded local assets; virtual host mapping is optional filesystem strategy only with strict isolation. No host object injection or unsafe arbitrary JS eval. DPI per monitor V2, IME, drag hit tests, system menu, DWM supported Mica/Acrylic effects with fallback. Runtime detection + secure official bootstrapper in installer.
- Linux: prefer maintained WebKitGTK 4.1 (GTK3/libsoup3) initial compatibility baseline; evaluate GTK4/WebKitGTK 6.0 as separate tested backend, not mix ABIs. GLib main context; GTK window + WebKitWebView; URI scheme + script message/reply and navigation policy. Wayland and X11 separately test. D-Bus / XDG desktop portals for dialog/open URI/notifications as appropriate; do not bypass portal restrictions. Unsupported tray/window positioning under Wayland is explicit. Respect distro security updates; no bundling obsolete GTK stack to achieve one binary.
- Common: feature probe returns explicit supported/unsupported/degraded with reason. OS-native chrome default; custom chrome opt-in; multi-monitor, DPI, theme change, fullscreen, maximize, minimize, close-veto async, restore bounds, native keyboard shortcuts, accessibility. Child WebViews/profiles created on correct thread; isolated by default across different trust domains.

### 6.3 ABI contract

`vela_platform.h` versioned, size-tagged structs where appropriate, fixed-width scalar types, opaque handles, explicit byte pointer+length, explicit result/error codes. Nox FFI only verified supported types; adapt complex structs via leaf shim/out params. No Nox class/str/list pointer internals crossing ABI; no C++ types/exceptions. Copy owned bytes or borrow only during documented synchronous scope. Allocator that allocates frees; matching release APIs and once-only cleanup. Define `create`, `destroy`, `dispatch`, `subscribe`, `unsubscribe`, `resource_reply`, `message_reply`, `capabilities` at IDL level before implementation; no source API claim until compiled.

Callbacks use opaque tokens and generation counters, reject stale handles, never enter destroyed Nox state. Foreign thread callbacks must use verified runtime attach/dispatch or a native queue drained on Nox-owned UI thread. No exceptions unwind across C ABI. Cancel/remove handlers before releasing view, userdata, delegate/COM object. Test late callback, double close, init failure, window destruction during IPC and renderer crash. Each native function documents caller thread, ownership, async completion, error behavior and ABI version. ABI test fixture compiled from C plus real Nox consumer on every target.

## 7. App lifecycle, scheduling and memory

State machine: Created -> Starting -> Running -> Closing -> Closed (or Failed); window state separate. App owns service registry, scheduler bridge, event subscriptions, cancellation root, window registry, metrics. OS main thread owns window and WebView calls. App initialization async; first window interactive before optional services/plugins load.

- Integrate Nox scheduler without nested loops or unbounded tick polling: OS wake source + bounded work/time slice; use native dispatch/GLib/Win32 message wake where appropriate. P0 verify whether public scheduler integration permits this. Fallback event-driven Nox worker + queue, only if safe and measured; no undocumented runtime internals. Coalesce wakeups; no perpetual timers. Stop idle scheduler work.
- Main thread handles small validation and dispatch; CPU/I/O on bounded workers/async runtime. Dispatch budget initial <=2ms per UI turn, tune by trace. Async IPC only; never wait synchronously for renderer. Explicit deadlines, cancellation token, bounded executor queue; shutdown rejects new work, cancels requests, drains with timeout, unregisters callbacks, destroys views, releases resources, exits. No orphan threads/processes.
- Nox memory strategy automatic (ASAP/ARC/cycle handling as actual pinned version supports). Do not manually retain Nox internal objects. Avoid self-referential subscriptions; explicit close/unsubscribe and weak/token references where supported. Use `noxc explain` to inspect hot paths. Arena/pool/raw lowlevel only after profile, document capacity/alignment/ownership, no escape across async or FFI. Avoid object churn and excessive RC traffic on message path. Do not require future concurrent Bacon–Rajan implementation; benchmark current runtime and compare later independently.
- Cache limits explicit (bytes, item count, TTL). Lazy imports/services/renderer features; do not spin up service workers, database pool or logging thread for hello app. No GC claims for WebView JS/WASM.

## 8. Public API and developer experience

Modules: `vela.app`, `vela.window`, `vela.webview`, `vela.commands`, `vela.events`, `vela.security`, `vela.assets`, `vela.tasks`, `vela.services.*`, `vela.plugin`, `vela.ui`, `vela.adapters.*`. All platform-neutral public APIs typed, documented, deterministic errors, async for I/O. Proposed API names below (not verified Nox source):

```text
App(config) -> App
App.register(command_spec, typed_handler)
App.create_window(window_spec) -> Window
App.run() -> exit_code
Window.close(), Window.set_title(), Window.set_bounds(), Window.emit(event, data)
CommandContext(window_id, webview_id, principal, cancellation, deadline)
Frontend: await invoke(command, args, {signal, timeout})
Frontend: subscribe(event, handler) -> unsubscribe
```

Use `@vela.command` only if compiler metadata/decorator support is proved; otherwise explicit typed registration plus generated adapters. `noxc expand --json` top-level @export may supply schema, NOT direct external call authority. Freeze command registry after boot; no overwrite, no wildcard dynamic lookup; IDs/version deterministic, collision detected. Registry schema source single truth; generate Nox validation/stubs and JS SDK/TS declarations, optional Nox WASM typed client. Build fails on stale generated files or unsupported type mapping.

- Map primitives, nullable, enum, typed record, list/map with restrictions, bytes; explicit JSON int64/uint64/decimal encoding (strings/tagged) to avoid JS precision loss. Reject NaN/Inf and noncanonical unexpected fields unless schema policy says otherwise. Stable error codes; don't leak paths, stack traces or secrets to renderer in release.
- `AppConfig` includes application ID, version, window defaults, data path, CSP, profiles, asset root, feature allowlist, policy, update configuration. Strict schema, unknown keys fail, dev/release distinct; no secrets in config, bundled frontend, or source maps. Runtime resolves directories through OS APIs; do not use cwd as trust root.

Proposed CLI (all core logic Nox; `nox.json` bin entry; install through noxc/noxpkg):

| Command | Contract |
|---|---|
| `vela new NAME --template vanilla|nox|nyx|react|vue|svelte` | deterministic scaffold; vanilla works without Node |
| `vela init` | add config to existing project without overwriting |
| `vela doctor [--json]` | compiler, SDK, WebView, permissions, tools, target and exact remediation |
| `vela dev` | debug run, file watch, rebuild/restart host or hot reload frontend; dev URL isolated |
| `vela check` / `vela bindings` | config, permissions, typed metadata, codegen drift |
| `vela build --release --target TARGET` | optimized native artifact with compiled assets; reproducible inputs |
| `vela package --format FORMAT` | platform-native package and metadata, dependency check |
| `vela sign` / `vela verify` | explicit signing/verification, external system tools, no key embedding |
| `vela test` / `vela bench` | deterministic test/benchmark suite and machine-readable artifacts |
| `vela inspect` / `vela clean` | binary/features/deps/source stats, safe project-owned build cache cleanup |

CLI no implicit install/update/network without clear intent. Exit codes, JSON schema, verbose mode; errors actionable. Use arg arrays not shell injection; sanitized environment, controlled cwd. Dev restart keeps last successful frontend; failed builds surfaced. Devtools never remotely bind by default. `vela build` invokes supported pinned noxc commands; no assumed unsupported flags. `vela.toml` vs `vela.json`: choose JSON initial to align Nox tools; `nox.json` package metadata separate, no duplicate version/id without verification.

## 9. IPC and event protocol (Vela Wire 1)

Transport abstraction uses native WebView messaging; no sockets or HTTP RPC on default path. JS bridge is small, audited and handshakes by view/navigation generation. It never injects untrusted text into executable JS; use structured payload APIs, or strictly encoded data argument to fixed script where unavoidable. All implementations share golden wire fixtures.

- Initial wire: UTF-8 JSON with strict schema, version, kind, correlation ID, command/event ID, args/result/error. Identity/principal is assigned by host from trusted platform context; envelope window/origin/token fields are not authority. Version negotiation fails closed. IDs scoped to connection generation; never reuse live IDs. Response exactly once; stale/duplicate replies ignored and logged without sensitive payload. Promise rejects on close, crash, timeout or protocol mismatch. Cancellation is cooperative and does not imply rollback; mutation idempotency explicit.
- Command classes: read, mutate, stream, UI-thread-only; default deny, unknown class rejected. Per-command schema, permission, max payload, deadline, execution policy and cancellation semantics. Batch only explicitly registered homogeneous operations with individual authorization and quota. Event publish checks destination capability; subscriptions scoped to view, unsubscribe on navigation/close. High-frequency state events coalesced, non-lossy events backpressure or explicit overflow error.
- Initial limits: request <=1 MiB, response <=1 MiB, nesting <=32, <=128 in-flight per view, <=512 queued per app, default timeout 30s (tighter per command), rate limit 200/s/view burst 50, configurable within bounded ceilings. Validate size before parse; account for decoded bytes, nested allocations and fan-out. Quotas are starting values, benchmark and threat-model before adjustment.
- Large data: negotiated binary/chunked stream; 64–256 KiB chunks candidate, window of bounded outstanding chunks, credit-based flow control, checksum if needed, cancellation and quota on total bytes/time. Stream handles unguessable, generation-bound, capability-scoped; expire and clean on close. No exposing shared file paths or arbitrary pointers. WebView2 shared buffers optionally when supported and verified; other platforms honest copy fallback. JSON/base64 fallback is explicitly measured; do not label zero-copy. Binary/CBOR/MessagePack only if profiling proves benefit and cross-platform conformance, optional feature with wire negotiation.
- Keep registry lookup O(1) expected, precompile schemas/permission table, no runtime reflection on hot path. Avoid double JSON conversion; decode directly to typed structures when supported, allocate bounded buffers, minimize event-loop handoffs. Optimize after profiles, not by bypassing validation.
- Tests: malformed UTF-8/JSON, integer overflow, deeply nested/huge message, unknown method, prototype pollution keys, injection, duplicate IDs, stale nav generation, iframe/remote origin, flood, cancellation races, ordering, close/crash under load, large binary throughput, ABI allocation leak.

## 10. Security model (mandatory for every phase)

Threat model: malicious/compromised frontend JS including XSS, remote document or frame, crafted IPC/asset/URL, untrusted local files/deep links, hostile plugin/update supply chain. Native app code and authorized in-process native plugins have full process authority; Vela IPC capabilities constrain renderer access, not arbitrary native code. OS/WebView sandbox is not a complete security guarantee. Document trusted assumptions, exploit mitigations, and residual risks per platform in `docs/security/threat-model.md`.

### 10.1 Capability engine

- No implicit permissions. Manifest defines command/action + scope + allowed window/webview + optional resource bounds. Typed policy compiled at start, immutable during production unless narrowly scoped user-granted token. `main` window not inherently privileged. Built-in services use same authorization path as app commands. Explicit grant required for plugin. Multiple grants union only on intended principal, deny and restricted scope take precedence; documented deterministic resolution tests.
- Local main-frame only by default. Distinguish renderer actual origin/source and current navigation generation via host event metadata. Subframes disallowed unless platform proves provenance. If an adapter cannot establish required provenance, privileged bridge disabled for that context; do not trust JS-reported URL, opaque `null` origin or nonce as sole security boundary. Remote pages separate unprivileged view/profile, no bridge, no inherited grants. Navigation/popup/redirect/reload revoke old handles, rotate connection identity, cancel outstanding requests. Disallow external frames by CSP/default, fail closed on ambiguous source.
- XSS in trusted local frontend can use granted permissions: minimize scope, validate all args, confirm high-risk actions in native UI where needed. CSP is defense in depth, not authorization. JS sandbox never receives API keys, signing keys, filesystem-wide access or native handles.
- CSP default restrictive per platform origin; no inline executable scripts/eval, external scripts, object/frame embedding, network connect, or broad wildcards. Allow local hashed/external scripts, styles, images/fonts only as needed; WASM CSP support tested, narrowly allow `wasm-unsafe-eval` when required/supported, not `unsafe-eval`. If custom scheme cannot enforce headers, use supported equivalent (including restrictive meta CSP as supplemental, not equivalent for all directives), navigation policy and document limitations. Lock production navigation to known origin/assets; external https links open OS browser only after policy. Default deny browser permissions (camera, mic, location, downloads, new windows, clipboard read) and mixed content.
- Files: scoped directory grants, canonical path validation at operation, OS handles/dir-relative safe opens, no symlink/junction/reparse/device path escape, TOCTOU safe design, traversal/percent decode/Unicode normalization tests. User file picker issues narrow path/handle grants (expiry, operation), no broad home access. Atomic writes where needed. Filesystem root and policy not from renderer.
- Shell/process: no unrestricted exec/terminal RPC; allowlist executable path + typed argument templates + sanitized environment, no shell concatenation; explicit opt-in and per-command scope. Network service optional HTTPS with host/port/method bounds, redirect revalidation and SSRF defense (private/loopback/link-local denied by default for renderer-controlled URL, DNS rebinding considerations). Deep links untrusted, validate schema, no command execution. Secrets via OS keychain/credential vault, never exposed to JS unless explicit use case and narrowly scoped design.
- Release disables DevTools, remote debugging, verbose errors and debug grant overrides. Dev profile/user data distinct. No `--no-sandbox`, `--disable-web-security`, TLS verification bypass, global host object injection or arbitrary eval. Tests assert production contains no dev privilege paths. Crash reports local opt-in upload with redaction, no telemetry by default.

### 10.2 Native plugin and update trust

Trusted Nox packages statically linked; runtime native plugin optional through NNI/Plugin API (versioned ABI, signed artifacts, explicit capability consent, platform/arch/ABI check). Native plugin consent is not isolation. Do not load untrusted libraries into main process. Future out-of-process plugin/sidecar sandbox or WASM with explicit host capabilities only after threat-model + platform test; no unsupported sandbox promises. Plugins cannot register IPC without manifest policy. Signed lock, dependency hashes, SBOM and vulnerability reporting. Security disclosure process in `SECURITY.md`; no secrets in logs or repository.

Updater is opt-in, no persistent daemon. Signed manifest+artifact hash and signature (Ed25519 or well-reviewed supported equivalent); pinned trusted public key(s), TLS, target/app/version/channel match, expiration, replay and rollback protection; key rotation policy, compromised-key recovery, explicit downgrade policy. Never execute downloaded arbitrary scripts. Stage verified update atomically, apply via OS-appropriate signed installer, recover on failure, preserve app data. OS code signing complements independent update signatures. Test interrupted download/install, signature tampering, replay, wrong arch, rollback and disk full; no homemade cryptography. If crypto primitive/library unverified, block feature.

## 11. Assets and production origin

- Asset build generates deterministic manifest (normalized path, MIME, hash, bytes, optional compressed variants). Compile/link assets or package them as immutable signed resources; choice measured. Single-file core where practical, normal `.app` bundle/installer on OS. Do not bundle compiler or frontend build tool. No temp extraction by default; if platform requires extraction, use private ACL, integrity check, atomic path and cleanup, never unsafe shared temp. No arbitrary disk fallback.
- Windows local virtual HTTPS origin via WebResourceRequested for embedded assets (folder mapping optional explicit mode); macOS custom scheme via WKURLSchemeHandler; Linux registered WebKit URI scheme. Scheme/origin semantics differ: probe module imports, relative URLs, Fetch/CORS, WASM MIME, CSP, cookies/storage, secure context and range requests on every engine. No assumption custom scheme behaves as HTTPS. Browser APIs unavailable under custom origins documented; alternative adapter only via ADR, not silently start HTTP listener.
- Validate canonical URL paths once, reject invalid encoding, NUL, encoded separators, traversal, drive/UNC paths and ambiguous double decode. Asset path resolves only manifest entry. Unknown -> 404; MIME strict; no content sniffing where supported. Support SPA fallback only for safe navigation paths, not arbitrary missing executable asset. Cache hashed immutable assets, bounded cache, streaming/range for media where engine supports. Measure compression vs startup; do not compress every resource blindly.
- Dev only explicit local address/port, auth/token and origin restrictions; never expose production privileges to untrusted dev server or network. Frontend package offline runs without internet; no CDN required. Verify no hidden listener or unexpected network on release hello.

## 12. Vela UI and frontend strategy

Three supported styles without compulsory dependency:
1. Vanilla HTML/CSS/JS; zero npm dependency template, tiny bridge, full browser capabilities within platform security policy.
2. Existing frontend (React/Vue/Svelte/others): bring-your-own static build output, optional Vite dev integration, typed generated TS client, no Node shipped. SSR frameworks only pre-render/static export by default; no promise of Node server features.
3. Nox-first: Nyx UI adapter using its existing component model, styles, DOM runtime and wire contracts where practical; Nox wasm32-freestanding frontend with small JS import/export bridge, shared typed models and validations. Nox logic runs in WASM; actual DOM/event/accessibility still browser APIs. Use Worker for expensive computations where supported. No WASM threads requirement; check secure context/COOP/COEP/engine support before optional threading. No pretend pure Nox rendering of DOM.

Vela UI is a small optional package (tokens + CSS + reusable typed components/adapters), not duplicate Nyx framework. Prefer upstream Nyx transport abstraction / in-process bridge adapter to whole HTTP server. P0 inspect actual API/license and make upstream PR where needed. Nyx server-only DB/auth imports never enter WASM bundle. Keep Nyx wire version separate from Vela IPC; contract tests check conversion, RPC auth, cancellation, idempotency, upload chunks. If adapter blocked, ship vanilla and standalone WASM examples first, report blocker. Never embed full Nyx server for tiny apps.

### 12.1 Modern design and interaction requirements

- Default starter demonstrates polished dashboard + settings, not only a blank window. Responsive CSS grid/flex, app sidebar, toolbar, breadcrumbs, command palette, search, notification/toast, dialog, tabs, split panes, skeleton/loading, status/error/empty states, forms, data table and virtual list. Tokens for semantic color, surface, typography, spacing, radius, elevation and motion. Native/system fonts first, optional locally bundled licensed fonts/icons. Icons SVG, no mandatory icon library. Theme auto/light/dark + high contrast and reduced motion, OS accent if supported. Theme change no reload.
- System chrome default, optional custom titlebar with drag regions and interactive exclusions, Windows system menu/snap/maximize/native hit testing, macOS traffic lights/toolbar, Linux compositor constraints. Native vibrancy/Mica/Acrylic/backdrop only with platform APIs and documented fallback (solid color). Transparency not universal; no expensive blur-by-default. All effects optional and power-aware. No Skia or extra GPU renderer in Vela default.
- Compositor-friendly transform/opacity animations, CSS transitions, requestAnimationFrame, no layout thrash, batch DOM patches; avoid animation timers when hidden. Browser GPU acceleration retained; detect and document software rendering fallback. Aim smooth 60Hz and 120Hz where display/engine supports; measure frame timings, not guarantee on every machine. Virtualized rows, lazy image decoding, incremental rendering. Do not block DOM with WASM long task.
- WCAG 2.2 AA as web UI target; semantic controls, accessible names, focus trap/restore, tab order, keyboard shortcuts with conflict handling, screen-reader announcements, contrast, zoom, text scaling, reduced motion, RTL/bidi and IME. Verify Turkish Unicode, emoji, CJK composition; platform screen readers VoiceOver, Narrator, Orca real smoke. Cross-platform pixel snapshots use per-engine baselines; modern appearance parity not pixel-identical Chromium/WebKit.
- Separate `vela-ui` import/feature; tree-shake styles/assets, no 3rd-party UI runtime in hello. Document component API, accessibility, performance. Ship examples: settings, notes, dashboard (10k virtual rows), files with permissions, multiwindow, Nyx UI + offline WASM. Demo not allowed to request broad OS grants by default.

## 13. Native service catalog

All services typed, async when needed, scoped permissions, capability probe and contract tests. Services loaded only if imported/declared. UI-only calls dispatch to main thread. Never pretend an unsupported OS feature worked.

| Service | Minimum contract | Phase |
|---|---|---|
| window/webview | create, close, resize, fullscreen, title, focus, theme, bounds, profile, crash event | P1–P2 |
| dialog | native open/save/folder, message, cancel, narrow file grants | P3 |
| fs/path | scoped read/write/stat/list, atomic write, app config/cache/data dirs | P3 |
| menu/tray | menu actions, check/enable, native status icon, platform constraints | P3 |
| clipboard | text, later typed images/files, no background read by default | P3 |
| notifications | native permissions, click event, explicit unsupported | P3 |
| shortcuts | in-app accelerator; opt-in global hotkeys with consent/conflicts | P3 |
| shell/open | safe external URL, file reveal/open, allowlisted process opt-in | P3 |
| storage | optional SQLite / structured settings; migrations, atomic persistence | P3 |
| keychain | OS credential vault; return minimal metadata, not browser secrets | P4 |
| deep-link/single-instance | OS registered protocol, bounded untrusted payload, forwarding | P4 |
| drag/drop | OS file grants, HTML drop scoped, no implicit directory traversal | P4 |
| autostart/power | explicit user consent; suspend/resume, battery-aware throttling | P4 |
| HTTP / sidecar | optional scoped outbound HTTP, explicit process lifecycle and grants | P4 |
| plugin/updater | optional signed distribution and verified lifecycle | P5 |
| printing/media/capture | platform capability + user permission; later feature set | post-1.0 unless proven |

SQLite and Nox ecosystem dependencies (Nova, Noxen, Rune, Quartz, Vault, Feather etc.) evaluated by actual upstream contracts, not mandatory. Prefer stdlib for small functionality, no broad dependency just for one helper. Optional Quartz property/fuzz/load testing if it supports relevant contracts. Reuse Aura's platform insights/ABI concepts only with license and dependency boundaries resolved; common library may be extracted separately after proof, no circular dependency.

## 14. Packaging, distribution and supply chain

- `vela build` deterministic asset manifest and bindings, build native host executable, link only declared features, optimize release (actual noxc LLVM/QBE/flags tested), strip release symbols with separate debug symbol artifact where supported. Evaluate LTO/linker GC only through verified toolchain. No binary packer/UPX default; avoid security tool false positives and startup penalties. Report executable, resources, installed footprint, archive, dependency downloads separately.
- macOS: `.app` bundle, Info.plist, icon/icns, entitlements least privilege, arm64/x64 builds; universal via verified lipo only if both slices tested. `.dmg`/`.pkg` optional; codesign, hardened runtime, notarization/staple on release with authorized credentials. No ad-hoc signatures claimed as notarized.
- Windows: `.exe`, portable archive, installer via NSIS or WiX candidate (choose after license/size/upgrade proof; prefer small), icon/manifest/version, DPI awareness, Authenticode signing + timestamp, WebView2 Evergreen detection/bootstrap with user notice; test offline behavior and architecture. Do not redistribute unlicensed runtime or trust insecure download.
- Linux: `.deb` and AppImage candidates, RPM after baseline; `.desktop`, icon, MIME/protocol registration, dependency metadata for WebKitGTK/GTK/portals. AppImage portability is not a guarantee of missing engine dependencies; test clean target distributions and report requirements. Flatpak/Snap later after portal/permission proof. Package/uninstall/upgrade no unintended data loss.
- Build host-native signed packaging; cross compile only where actual SDK/linker and runtime architecture verified. No credentials in artifacts or CLI args/logs. Secret signing keys via OS vault/CI secret store. Reproducible unsigned artifact goal; signing timestamps and notarization separately documented. Pin compiler, SDK where feasible, dependencies, frontend lock, third-party source hashes. SBOM CycloneDX (Nox lock + native/frontend dependencies and OS requirements), licenses/NOTICE, SHA256 sums, build provenance, artifact signing. Verify package installs/runs/uninstalls with clean VM/user accounts.
- MIT recommended for Vela core; owner approves before publish. Third-party code compatible license/notice review; fonts/icons separately. Do not copy Aura without license resolution. SemVer, pre-1.0 breaking change notes, stable 1.x public API and versioned wire/ABI/manifests. Publish registry index and releases only after owner-approved release gate; no claims of release prior to evidence.

## 15. Performance contract and engineering methodology

All values are design budgets, NOT measured. P0 records machine baseline and revises unrealistic numbers through documented ADR with owner approval; never hide failures. Targets for optimized offline hello app (single window, simple HTML/CSS, native host, no optional UI kit, fresh install with engine already installed; compare identical content):

| Metric | Initial 1.0 target | Stretch / notes |
|---|---:|---|
| Native host executable + minimum assets (uncompressed) | <=5 MiB | <=2 MiB; excludes external system engine only |
| Compressed distribution (minimal app, excludes separate engine download) | <=5 MiB | <=2 MiB, report package overhead |
| Cold launch to interactive p50 | <=500 ms | <=300 ms on reference host |
| Cold launch to interactive p95 | <=1000 ms | <=600 ms, engine cold state specified |
| Warm launch p50 | <=250 ms | <=150 ms |
| Native host private memory idle | <=20 MiB | <=10 MiB; per OS definition |
| Whole attributable app process tree idle memory | <=100 MiB target | <=60 MiB stretch; engine floor reported, not universal guarantee |
| Idle CPU | <=0.5% of one logical core average | <=0.1%; no idle busy poll, 60s sample |
| IPC echo 1 KiB end-to-end p50/p95 | <=1/5 ms | p99 <=10ms on reference machine |
| 1 KiB IPC sustained throughput | >=1000 req/s goal | bounded concurrency, valid policy, no fake dispatch |
| UI 60Hz frame budget | 16.67ms | 8.33ms for 120Hz; report p95/p99 and dropped frames |
| UI dispatch slice | <=2ms | no sync IO, profile long tasks |
| 30min steady load / 1000 create-close cycles | no unbounded retained memory/handles | engine pool/cache retention reported, host slope regression gate |
| First-party executable source Nox | >=95% | >=98%; see §3 |

Benchmark design:
- Compare Electron, Tauri, Wails and Vela pinned released versions, same frontend/assets/window size/DPI, same equivalent commands, security settings, release optimization, no DevTools. Also measure bare native WebView baseline, and vanilla vs Nyx/WASM vs React separately. No debug-vs-release comparisons, no omitting child processes, no feature mismatch hidden in headline. A minimal framework comparator cannot prove full product faster.
- Fixtures: hello, counter 1KiB echo, 64KiB/1MiB transfer, bounded stream, 10k rows virtual table, text input+IME, smooth animation, file search/background CPU, SQLite optional, 5 windows, startup after restart, renderer crash/reload, sustained event burst and repeated create-close. Measure realistic UI under concurrent tasks, not only microbenchmarks.
- Record hardware, OS version, power mode, WebView engine version, architecture, compiler/flags, package hashes, workload, DPI, sample size. Reference machines: Apple Silicon (Mac mini M4 class), x64 Windows, x64 Linux; include lower-end host as availability allows. Real GUI hardware for rendering metrics; VM/CI smoke not equivalent. >=30 launches per cold/warm condition where practical; true cold boot/cache state defined separately from fresh process; >=3 repeat runs of IPC tests. Randomized order, report median/p95/p99, variance/raw CSV/JSON; account for warmup and noise. No post-hoc cherry-picking. Cold startup to app interactivity instrument native start, first visible frame, frontend ready and successful validated ping. Do not equate process spawn with usable UI.
- Memory: host private bytes/footprint and attributed child/renderer/GPU processes; Linux PSS where available, Windows private/working set, macOS phys_footprint or documented equivalent. Avoid sum RSS double counting shared pages. Dedicated profile to distinguish unrelated shared runtime processes; report shared/unattributed separately. Cross-OS metrics not directly comparable. Measure after idle settle (30s), during load, after repeated close and after 30min. CPU normalize one core, collect wakeups and battery/power on laptop where feasible. Benchmark package download/installed size separate from preinstalled runtime and bootstrap cost.
- Instrument IPC queue length, allocation/copy counts where measurable, validation and scheduling latency, serialization, JS round trip, frame timing, renderer termination, runtime GC/cycle pause if supported. Default production no overhead-heavy tracing; optional local diagnostics. Perfetto/ETW/Instruments/Linux profiler allowed as dev tools; Nox bench harness orchestrates. Compare profile before changing lowlevel, codecs, allocator or thread count.
- CI fast gates unit+size+microbenchmark on pinned runner; dedicated performance run on stable hardware, repeated before declaring >10% regression on agreed baseline or >absolute budget. Block merge for verified regression unless explicit accepted ADR. Unstable data tagged noisy/not measured, no fabricated benchmark. Never disable security, accessibility, sandbox or test coverage to pass budget.

## 16. Testing and quality gates

Use `noxc check`, `noxc test` and formatter against pinned compiler; scripts call real commands. Tests include:
- Unit: state machine, config, typed codecs, registry, permission scopes, path canonicalization, quotas, error mapping, asset manifest, update verifier, CLI generation. Property tests for parser/path/wire/handle state; deterministic seeds preserved. Fuzz invalid inputs with bounded resource use; native sanitizer builds for shims where toolchain supports ASan/UBSan; TSAN/race tests where valid. No assume sanitizer coverage of entire Nox runtime.
- ABI/contract: C header conformance, calling convention, alignment, ownership/threading, callback attach, lifecycle, native error propagation. Fake adapter allowed for unit tests only; live WebView on each supported target for integration. Contract fixtures across platforms and bridge versions. Crash injection, repeated create/destroy, UI responsiveness/cancellation, resource leaks (FD/handle/memory), renderer crash recovery.
- Security: malicious renderer fixture, remote navigation/iframes, policy bypass, prototype pollution, origin spoof, CSP violations, path symlink/junction races, oversized payload, permission and denied command matrix, plugin tampering, updater replay, dev-disabled production, no listener, no unexpected network. Per-platform threat model review; independent security review before 1.0, record unresolved findings.
- Frontend: browser conformance on actual system engines (Playwright Chromium/WebKit supplementary, not replacement), screenshots per OS/engine, HiDPI, dark/light, reduced motion, keyboard, accessibility scanner + manual screen reader, Turkish/RTL/CJK/emoji and IME, resize and virtual lists. GPU/animation traces where hardware available. Nyx/wasm adapter offline smoke, generated TS/Nox clients compile and round-trip.
- Packaging: installed on clean OS (with/without WebView dependency where applicable), launch, icons/menu/deep-link, upgrade/rollback data migration, uninstall, signing/verification, no dev dependency. Test Linux X11 and Wayland separately, not Xvfb only. Real runners for macOS arm64/x64 and Windows x64; arm64 Linux evidence before Tier 1. Unsupported platform fails gracefully with doctor explanation.
- CI matrix: lint/check/test -> cross-platform native GUI smoke -> security/fuzz -> packaging -> perf -> release gate. Shard tests without dropping coverage. Capture logs, screenshots, crash reports, raw benchmarks, source ratio, SBOM. PR checks offline except pinned dependencies; untrusted PRs cannot access signing credentials. Scheduled compatibility jobs against supported engine updates/nightly compiler optional. Green means all required jobs executed/passed, not skipped. Waivers documented with owner approval and expiry; security-critical waivers block stable release.

## 17. Delivery roadmap and acceptance criteria

Phases are sequential release gates; parallel independent tasks within phase allowed. Each starts with design/test plan and ends with actual evidence in `docs/status.md`. Version ranges proposed, not release promises.

### P0 — Feasibility / architecture (0.0.x)
- [ ] Pin stable Nox commit/tag and verify exact API/ABI/toolchain on macOS arm64, Win x64, Linux x64. Test macOS x64/Linux arm64 availability. List blockers with reproductions. Audit latest actual Nyx UI API and Aura license. Record ADRs for platform ABI, GTK version, scheduler integration, IPC origin, packaging and Nox ratio.
- [ ] Build three tiny native WebView prototypes with official APIs; direct Nox FFI first, measured shim fallback. Open window, local asset, trusted main-frame echo, safe close. Prove callback threading and lifetime; prove denied remote/iframe calls. Probe local-origin browser APIs, WASM/ES modules and CSP.
- [ ] Establish bare engine/competitor baseline and source/size measurement, scaffold repo, CI and threat model. No phase advancement if callback/IPC provenance safety unresolved; platform feature disabled or documented block.

### P1 — Native core / secure minimum (0.1.x)
- [ ] AppContext, lifecycle, window registry, minimal platform ABI, event loop bridge, feature probe, asset provider, origin-restricted IPC. Native chrome, DPI, error handling, deterministic cleanup. No HTTP listener or bundled engine. Vanilla offline hello and counter on three primary OSes.
- [ ] Acceptance: live tests prove open/echo/close, 100 create-close cycles, invalid message/origin denied, thread safety and clean exit, initial measured host binary/startup/idle. CLI minimal run/build/doctor. Publish no performance claims without artifacts.

### P2 — Developer platform and typed IPC (0.2.x–0.3.x)
- [ ] Wire1, typed command registration, schema/codegen, JS/TS and Nox client, async tasks/events/deadlines/cancellation/backpressure, multiwindow/profile isolation, streaming minimum. `vela new/dev/check/bindings/build`; vanilla template without Node, external frontend adapter.
- [ ] Acceptance: compiled example and generated clients; stale binding check; 1000-request load, malformed/flood/cancel/nav/crash tests, no stale privilege. Hot reload/restart tested, release dev paths absent. Baseline metrics vs bare engine/Tauri and source ratio measured.

### P3 — Desktop services and modern UI (0.4.x–0.5.x)
- [ ] Services listed P3, permission manifests, native dialogs and scoped files, theme and custom chrome, menu/tray, clipboard, shortcuts, notification, optional storage. Vela UI tokens/components and polished dashboard/notes/settings/files/multiwindow.
- [ ] Acceptance: real OS capability matrix and error tests; modern UI at 100/150/200% scaling where relevant, keyboard/a11y/IME, virtual table and frame trace, native titlebar behavior, dark/light, permission negative tests. Optional UI absent from minimal bundle.

### P4 — Nox-first frontend and production packaging (0.6.x–0.8.x)
- [ ] Nyx transport adapter + Nox WASM template, shared models, bridge tests, no mandatory server or Node. Worker and browser feature fallbacks; offline demo. P4 services. Packager macOS/Windows/Linux; `vela inspect`, clean-machine tests and reproducible unsigned build inputs.
- [ ] Acceptance: full-stack Nox sample with real native command, no JS-authored app business logic, browser glue only; engine compatibility and known limitations recorded. Signed package test using authorized keys or mark signing not verified; no stable release without required signing. Installed sizes and dependencies disclosed.

### P5 — Hardened platform, ecosystem and optimization (0.9.x)
- [ ] Optional signed updater and plugin ABI; manifest validation, rollback and permissions. Native service expansion only after evidence. Independent security review and fixes. Native shim reduction guided by verified FFI, dependency/feature elimination, memory and IPC optimization, dedicated benchmark suite.
- [ ] Acceptance: signed/tampered/replay update tests, plugin consent/ABI conformance, clean installation and migration, fuzz/race/leak gates, raw competitor benchmark results for equal workloads; Nox ratio >=95% or approved documented exception. All P0–P5 blockers resolved or unsupported features removed from declared scope.

### P6 — 1.0 stable certification
- [ ] Freeze supported Nox version range, public API, manifest/wire/ABI version, supported OS/runtime matrix. SemVer/deprecation policy, tutorials, examples and migration docs; bilingual quickstart. Security policy, license, notices, SBOM, release provenance and signed artifacts.
- [ ] Run full certification on every declared Tier 1 platform; real GUI, installed app, negative security, fuzz, 30min load, 1000 lifecycle cycles, accessibility and benchmark suite. All gates pass; no hidden unsupported feature. Performance target misses documented, not marketed as achieved. Obtain explicit owner release approval, then tag/index/publish by authorized workflow.

Post-1.0 candidate backlog: GTK4/WebKitGTK6, Windows ARM64 when Nox supports, custom native menu extensions, independent plugin process/WASM sandbox, signed incremental updates, opt-in multi-view profiles, advanced streaming, native accessibility enhancements, Aura interoperability only through licensed minimal common interfaces. Do not expand to mobile or own browser until separate approved architecture.

## 18. Agent definition of done (every PR)

- [ ] Current code and upstream API checked; no invented API, private runtime ABI or unlicensed source.
- [ ] Nox-first invariant, module boundaries, dependency/license audit; source ratio effect reported when relevant.
- [ ] Thread affinity, cancellation, ownership/lifetime, errors and shutdown paths handled.
- [ ] Renderer provenance, policy, typed validation, quotas and negative tests unchanged or strengthened.
- [ ] Unit + live platform/ABI/GUI tests as relevant, formatter and codegen drift checks; failure/skip disclosed.
- [ ] Benchmark before/after for hot path/binary/dependency changes; no unsupported performance claim.
- [ ] Documentation, API examples and compatibility matrix updated; examples actually compile/run; ADR for major decision.
- [ ] No hidden network, debug privilege, secrets or broad capability. Release build inspected when packaging changes.
- [ ] Graphify refreshed if configured; change summary, test logs/artifacts and roadmap status linked. No unauthorized commit/tag/publish.

## 19. Upstream reference links and decision notes

Reviewed Nox ecosystem docs (default branches; pin exact revision in P0):
- https://github.com/mburakmmm/nox-lang/blob/main/README.md
- https://github.com/mburakmmm/nox-lang/blob/main/AGENTS.md
- https://github.com/mburakmmm/nox-lang/blob/main/docs/apis/index.md
- https://github.com/mburakmmm/nox-lang/blob/main/docs/language/index.md
- https://github.com/mburakmmm/nox-lang/blob/main/docs/tools/noxc.md
- https://github.com/mburakmmm/nyx/blob/main/README.md
- https://github.com/mburakmmm/aura/blob/main/README.md

Platform references (check SDK availability and security advisories during implementation):
- https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/working-with-local-content
- https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/security
- https://developer.apple.com/documentation/webkit/wkwebviewconfiguration
- https://developer.apple.com/documentation/webkit/wkscriptmessagehandlerwithreply
- https://webkitgtk.org/reference/webkit2gtk/stable/class.UserContentManager.html
- https://v2.tauri.app/concept/architecture/
- https://v2.tauri.app/security/capabilities/
- https://v2.tauri.app/reference/webview-versions/

This document chooses Nox-first source, system WebViews, optional UI/IPC features, MIT proposal, platform ordering, JSON-first typed IPC and explicit budgets as initial engineering decisions. The owner has requested maximum feasible Nox usage, lightness, performance and modern UI, but has not approved specific OS floors, license, source/benchmark thresholds or exact package formats. P0 verifies and records final decisions; do not present these choices as pre-approved. No Vela source was implemented, compiled or benchmarked in preparing this document.
