# Vela Geliştirme ve Faz Takip Planı (`todo.md`)

> **Native power. Web freedom. Built with Nox.**
>
> Kaynak sözleşme: [`AGENTS.md`](AGENTS.md)
>
> Son güncelleme: 2026-12-04
>
> Hedef sürüm başlangıcı: `0.1.0-dev` (Nox compiler sabitlenen sürüm: `noxc 2.2.183`)

Bu dosya Vela framework'ünün tek faz ve teslimat takip listesidir. Her faz ve madde yalnızca gerçek kodu, otomatik testleri, gerekli dokümantasyonu ve çalıştırılmış komut kanıtları birlikte tamamlandığında `[x]` olarak işaretlenir. Çalıştırılamayan kontroller ve doğrulanmayan platformlar açıkça `NOT VERIFIED` veya `BLOCKED` olarak kaydedilir.

---

## 0. Takip Kuralları ve Tamamlanma Kapısı

### Durum İşaretleri
- `[ ]`: Başlanmadı veya devam ediyor.
- `[x]`: Tamamlandı ve doğrulama kanıtı `docs/status.md` + bu dosyaya işlendi.
- `BLOCKED`: Eksik Nox yeteneği, dış karar veya doğrulanmamış teknik kısıt nedeniyle durdu.
- `NOT VERIFIED`: Kod/tasarım mevcut olabilir; ancak ilgili hedef platformda veya ortamda gerçek komutla doğrulanmadı.

### Her Faz / Alt-İş Tamamlanma Şartları
- [ ] Davranış yalnızca `.nox` dosyalarında (Nox-first; native shim'lerde iş/izin/IPC mantığı yok).
- [ ] Tüm kullanıcı-facing API'ler statik tipli; özel/belgelenmemiş runtime ABI yok.
- [ ] Başarı, hata, sınır, güvenlik (negative) ve yaşam döngüsü testleri yazıldı ve geçti.
- [ ] Değişen tüm `.nox` dosyaları `noxc fmt` ve `noxc check` ile doğrulandı.
- [ ] Testler `noxc test` (ve native shim testleri ASan/UBSan) ile çalıştırıldı; skip/gevşetme yok.
- [ ] Kaynak oranı (`measure-source`) ölçüldü ve raporlandı.
- [ ] `docs/status.md` çalıştırılan tam komutlar ve gerçek çıktılarla güncellendi.

---

## P0 — Fizibilite ve Mimari (0.0.x)

Hedef: Nox toolchain/FFI/ABI sınırlarını macOS arm64 üzerinde gerçek derleme ve çalıştırma ile kanıtlamak, depo iskeletini ve ADR'leri kurmak, leaf native ABI sözleşmesini (`vela_platform.h`) ve ilk WKWebView yaprak shim'ini doğrulamak.

### P0.1 Toolchain, Ortam ve ABI Probları
- [x] `noxc 2.2.183` (`check`, `build`, `test`, `fmt`, `run`) ve Apple clang/SDK ortamı macOS arm64 üzerinde doğrulandı (`--backend qbe` dylib FFI probu dahil).
- [x] `extern def` ile `.dylib` dinamik kütüphane (`-framework Cocoa -framework WebKit -fobjc-arc`) bağlama ve `ptr`/`i32`/`int`/`str` geçişleri test edildi.
- [x] `docs/compatibility.md` dosyasına macOS arm64 gerçek probe sonuçları işlendi.
- `NOT VERIFIED` Windows x64 (`WebView2`), Linux x64 (`WebKitGTK 4.1`), macOS x64, Linux arm64 hedefleri bu makinede erişilemediği için doğrulanmadı.

### P0.2 Depo İskeleti, ADR'ler ve Tehdit Modeli
- [x] `nox.json`, `.gitignore`, `README.md`, `ROADMAP.md`, `CHANGELOG.md`, `SECURITY.md` oluşturuldu.
- [x] `docs/adr/ADR-0001-platform-abi.md` (Versioned C ABI, opak handle, generation token, leaf shim sınırı).
- [x] `docs/adr/ADR-0002-scheduler-integration.md` (OS ana döngüsü birincil, main-thread event drain, <=2ms slice).
- [x] `docs/adr/ADR-0003-ipc-and-origin-security.md` (Vela Wire 1, `vela://app` özel şema, default-deny capability, main-frame + origin + nav_generation).
- [x] `docs/adr/ADR-0004-packaging-and-nox-ratio.md` (>=95% Nox executable hedefi, `measure-source` kuralları, gömülü engine yok).
- [x] `docs/adr/ADR-0005-linux-gtk-baseline.md` (WebKitGTK 4.1 / GTK3 / libsoup3 başlangıç tabanı; Linux host `NOT VERIFIED`).
- [x] `docs/security/threat-model.md` ve `docs/status.md` oluşturuldu.

### P0.3 C ABI Sözleşmesi ve macOS WKWebView Yaprak Shim Prototipi
- [x] `native/include/vela_platform.h` (`VELA_PLATFORM_ABI_VERSION = 1`, sabit genişlikli tipler, opak `uint64_t` handle'lar, hata kodları, capability bitleri, main-thread event poll/drain API'si).
- [x] `native/macos/vela_macos.m` (AppKit `NSWindow` + `WKWebView`, `WKURLSchemeHandler` `vela://`, `WKScriptMessageHandlerWithReply`, `WKNavigationDelegate` fail-closed navigation, `nav_gen` takibi, sıfır iş/izin/JSON mantığı).
- [x] `tests/abi/vela_abi_test.c` ASan + UBSan ile derlendi ve çalıştırıldı (`vela_abi_test: PASS (ABI v1, caps=0xff)`).

### P0.4 Kaynak Oranı ve Temel Ölçüm Aracı
- [x] `scripts/measure_source.nox` ve `vela/cli/source_stats.nox` (Nox tabanlı kaynak satırı sayacı; `--json` destekli, production/test/example/config ayrımı; ölçülen ilk oran: `60.81%` prod Nox, `65.87%` tüm el yazımı exec — P1 çekirdek küçükken native shim sabit maliyetinden dolayı `>=%95` 1.0 hedefi P2–P5'te Nox modülleri büyüdükçe izlenecektir).

---

## P1 — Native Çekirdek / Güvenli Minimum (0.1.x)

Hedef: Platformdan bağımsız çekirdeği %100 `.nox` olarak kurmak, origin/frame/generation doğrulamalı IPC, katı config ve asset sağlayıcısı, vanilla offline örnekler ve en az 100 create-close döngüsü dahil otomatik testlerle kanıtlamak.

### P1.1 Çekirdek Modüller (`vela/core/`)
- [x] `vela/core/errors.nox`: Tipli `VelaError`, kararlı hata kodları, release için güvenli `public_message`, `CapabilityState` ve `CapabilityReport`.
- [x] `vela/core/lifecycle.nox`: `AppState` (`CREATED -> STARTING -> RUNNING -> CLOSING -> CLOSED | FAILED`) ve `WindowState` durum makineleri.
- [x] `vela/core/config.nox`: `AppConfig`, `WindowSpec`, katı JSON ayrıştırıcı (`parse_app_config_json` bilinmeyen anahtarları ve taşan limitleri reddeder, `dev_mode` varsayılan `False`).
- [x] `vela/core/app.nox`: `App` / `AppContext` yaşam döngüsü, boot'ta policy ve registry dondurma, IPC/resource/navigation/close/shutdown orkestrasyonu.

### P1.2 Güvenlik ve Asset Katmanı (`vela/security/`, `vela/assets/`)
- [x] `vela/security/path.nox`: `validate_asset_path` ve `validate_scoped_path` (`..`, `%2e`, `%2f`, `%5c`, `%25`, NUL, `C:`, `//` UNC engelleme).
- [x] `vela/security/csp.nox`: `build_default_csp` (`default-src 'none'`, `unsafe-inline`/`unsafe-eval` yok).
- [x] `vela/security/policy.nox`: Default-deny `PolicyEngine`, `Provenance` (`is_main_frame`, `origin`, `nav_generation`), `deny` önceliği, `freeze()` sonrası değişiklik reddi.
- [x] `vela/assets/provider.nox`: `AssetProvider`, manifest kaydı, katı MIME eşleme, 404 fail-closed, güvenli SPA fallback sınırı.

### P1.3 IPC, Event Bus, Pencere Kaydı ve Platform Adaptörleri
- [x] `vela/ipc/wire.nox`: Vela Wire 1 ayrıştırıcı/kodlayıcı (1 MiB ön-kontrol, max derinlik 32, `__proto__`/`constructor`/`prototype` reddi, `NaN`/`Infinity` reddi, sahte `origin`/`principal` reddi).
- [x] `vela/ipc/dispatcher.nox`: `CommandDispatcher`, `CommandSpec`, `CommandHandler` protokolü, pencere bazlı rate limiter (200 req/s, burst 50), in-flight limiti (128), release hata sanitizasyonu.
- [x] `vela/events/bus.nox`: `EventBus`, pencere/navigasyon nesli bazlı abonelik ve otomatik iptal, capability doğrulamalı yayın.
- [x] `vela/window/registry.nox`: `WindowRegistry`, monoton `nav_generation` artışı, ID çakışma koruması, temiz kapama/silme.
- [x] `vela/platform/adapter.nox`: `PlatformAdapter` protokolü + testler için deterministik `FakePlatformAdapter` desteği.
- [x] `vela/platform/macos/adapter.nox`: `build/libvela_macos.dylib` için gerçek `extern def` Nox adaptörü.

### P1.4 Minimal JS Köprüsü, Nox CLI ve Vanilla Örnekler
- [x] `bridge/vela_bridge.js`: Küçük, denetlenmiş IIFE (`window.vela = Object.freeze({ invoke, subscribe })`), iş/izin mantığı sıfır.
- [x] `vela/cli/main.nox`: `vela version`, `vela doctor [--json]`, `vela check [config]`, `vela measure-source [--json]`.
- [x] `examples/hello/` (`main.nox`, `vela.json`, `assets/index.html`, `assets/style.css`, `assets/app.js` — `build/vela-hello` 562 KiB derlendi).
- [x] `examples/counter/` (`main.nox`, `assets/index.html`, `assets/app.js` — `build/vela-counter` 562 KiB derlendi).

### P1.5 P1 Test ve Doğrulama Kapısı
- [x] `tests/unit/lifecycle_test.nox`
- [x] `tests/unit/config_test.nox`
- [x] `tests/unit/security_policy_test.nox`
- [x] `tests/unit/path_and_assets_test.nox`
- [x] `tests/unit/ipc_wire_and_dispatch_test.nox`
- [x] `tests/contract/app_lifecycle_cycles_test.nox` (100 create-close döngüsü + navigation revocation + IPC echo)
- [x] `tests/contract/macos_hidden_wkwebview_test.nox` (gerçek macOS `WKWebView` + `WKURLSchemeHandler` + `WKScriptMessageHandlerWithReply` + Wire 1 echo doğrulandı: `origin=vela://app, nav_gen=2`)
- [x] Tüm `.nox` dosyaları `noxc fmt`, `noxc check`, `noxc test` (7/7), `noxc build` ile doğrulandı; ikili boyut ve kaynak oranı `docs/status.md`'ye işlendi.
- `NOT VERIFIED` Windows x64 (`WebView2`), Linux x64 (`WebKitGTK 4.1`), macOS x64, Linux arm64 adaptörleri ve kullanıcı etkileşimli görünür pencere duman testi (`examples/hello` manuel tıklama) bu ortamda doğrulanmadı.

---

## P2 — Geliştirici Platformu ve Tipli IPC (0.2.x–0.3.x)

- [x] Wire 1 chunked streaming, credit-based flow control ve backpressure (`vela/ipc/stream.nox`, 1 KiB–256 KiB chunk, 16 MiB kota, navigasyon/kapanış iptali).
- [x] Tek doğruluk kaynağından (IDL/schema: `vela/codegen/schema.nox`, `generator.nox`) tipli Nox doğrulama stub'ları (`vela_bindings_gen.nox`), TypeScript tanımları (`vela_client.gen.d.ts`) ve JS istemci (`vela_client.gen.js`) üretimi + drift kontrolü (`vela bindings --check`). (`Nox WASM` istemci üretimi P4'e bırakıldı.)
- [x] Görev zaman aşımı (deadline), işbirlikçi iptal belirteci (`CancellationToken`) ve sınırlı yürütücü kuyruğu (`vela/tasks/executor.nox`, max 512 kuyruk).
- [x] Çoklu pencere ve trust-domain tabanlı izole profil kaydı (`vela/window/profile.nox`, `examples/multiwindow/`) + macOS native `WKWebsiteDataStore.nonPersistentDataStore` (`VELA_WIN_EPHEMERAL_PROFILE`) canlı testi (`tests/contract/macos_live_wasm_and_profile_test.nox`).
- [x] CLI genişlemesi: `vela new --template vanilla|nox|nyx|react|vue|svelte`, `vela init`, `vela bindings`, `vela check --bindings`, `vela build [--release]`, `vela dev [--watch]` (mtime dosya izleyici ile yeniden derleme doğrulandı).
- [x] Kabul kapısı (Nox çekirdek + macOS arm64): 1000-istek sürekli IPC yük testi, flood/malformed/cancel/nav/crash dayanıklılık testi (`tests/contract/p2_load_and_resilience_test.nox`), `vela new`/`init`/`bindings --check` duman testi ve `22/22` `noxc test` geçişi.
- [ ] `NOT VERIFIED` Bare engine / Tauri başlangıç ve IPC benchmark kıyası (P5/P6 çoklu framework benchmark paketi ile ölçümlenecek).

---

## P3 — Masaüstü Servisleri ve Modern UI (0.4.x–0.5.x)

- [x] P3 servisleri (tipli, capability manifestli, pure Nox): `fs/path` (`vela/services/fs.nox`: `ScopedFsService`, `resolve_app_dir`), `storage` (`vela/services/storage.nox`: `SettingsStore` + sürüm geçişleri + atomik kayıt), `shell` (`vela/services/shell.nox`: `https/http/mailto` URL doğrulama + allowlist süreç), `dialog` (`vela/services/dialog.nox`: dar süreli `DialogGrant`), `clipboard` (`vela/services/clipboard.nox`: default-deny okuma + boyut sınırı), `menu/tray` (`vela/services/menu_tray.nox`: açık `CAP_UNSUPPORTED`), `notifications` (`vela/services/notifications.nox`), `shortcuts` (`vela/services/shortcuts.nox`: çakışma ve global izin kontrolü).
- [x] `vela/ui/` opsiyonel tasarım tokenları (`vela/ui/tokens.nox`: light/dark `light-dark()`, reduced-motion, high-contrast, `:focus-visible`) ve bileşen yardımcıları (`vela/ui/components.nox`: dialog, toast live region, sanal liste düzeni); `examples/hello` tarafından import edilmediği test ile doğrulandı.
- [x] `examples/dashboard/` modern arayüz örneği (`build/vela-dashboard` 597 KiB, 10.000 satırlı sanal tablo, `Ctrl/Cmd+K` komut paleti, dar salt-okunur yetki).
- [x] P3 birim testleri (`tests/unit/services_fs_and_storage_test.nox`, `tests/unit/services_desktop_test.nox`, `tests/unit/vela_ui_tokens_test.nox`) ve `15/15` `noxc test` geçişi.
- [ ] `NOT VERIFIED` Gerçek OS native dialog/tray/notification C/ObjC köprü çağrıları, `notes`/`settings`/`files` ek örnekleri, 100/150/200% HiDPI görsel anlık görüntüleri, VoiceOver/Narrator/Orca ekran okuyucu dumanı, Türkçe/RTL/CJK/IME testleri ve 60Hz/120Hz kare bütçesi izleri.

---

## P4 — Nox-First Frontend ve Üretim Paketleme (0.6.x–0.8.x)

- [x] Nyx UI in-process transport adaptörü (`vela/adapters/nyx/transport.nox`: wildcard yasaklı RPC allowlist, idempotency anahtarı, sunucusuz Wire 1 çevirisi) ve `nox wasm32-freestanding` frontend köprüsü (`vela/adapters/wasm/bridge.nox` + `examples/wasm_app/frontend.nox` -> `build/wasm_frontend.wasm` 34 KiB).
- [x] P4 servisleri (tipli, capability manifestli, pure Nox): `keychain` (`vela/services/keychain.nox`: metadata-first), `deep-link` / `single-instance` (`vela/services/deeplink.nox`), `drag/drop` (`vela/services/drag_drop.nox`: dar süreli grant + 64 dosya sınırı), `autostart` / `power` (`vela/services/autostart_power.nox`), `http` / `sidecar` (`vela/services/http_sidecar.nox`: loopback/RFC1918/link-local/IPv6 SSRF engelli + allowlist sidecar).
- [x] Paketleyiciler (`vela/packager/`): macOS `.app` paketleyici (`vela/packager/macos.nox`: `Info.plist`, least-privilege `entitlements.plist`, `@executable_path/../Frameworks/libvela_macos.dylib` bağlama, `+x` izinli), Windows NSIS/manifest üreticisi (`vela/packager/windows.nox`), Linux `.desktop`/`deb control` üreticisi (`vela/packager/linux.nox`).
- [x] CLI paketleme/denetim komutları (`vela/cli/main.nox` `0.6.0-dev`): `vela package`, `vela inspect`, `vela clean`.
- [x] P4 birim testleri (`tests/unit/adapters_nyx_wasm_test.nox`, `tests/unit/services_p4_test.nox`, `tests/unit/packager_test.nox`) + canlı `WKWebView` içi Nox WASM yükleme/çalıştırma sözleşme testi (`tests/contract/macos_live_wasm_and_profile_test.nox`: `{"ok":true,"exports":true}`) ve `22/22` `noxc test` geçişi.
- [ ] `NOT VERIFIED` Yetkili imza/notarization (`vela sign`/`verify` üretim anahtarları), temiz makine/VM kurulum-kaldırma testleri ve gerçek Windows NSIS/WiX & Linux `.deb`/AppImage çalıştırması.

---

## P5 — Sertleştirilmiş Platform, Ekosistem ve Optimizasyon (0.9.x)

- [x] Opsiyonel imzalı güncelleyici doğrulayıcısı (`vela/updater/verifier.nox`): gerçek `nox.ed25519` imza doğrulama, anahtar döndürme/iptal, süre dolumu (replay koruması), downgrade/rollback reddi, HTTPS ve SHA-256 artifact kontrolü (`tests/unit/updater_ed25519_test.nox`). (OS installer uygulama/geri alma akışı `NOT VERIFIED`.)
- [x] Opsiyonel NNI v1 Plugin ABI ve izin yöneticisi (`vela/plugin/manager.nox`): Ed25519 imzalı eklenti manifesti, ABI/hedef kontrolü, açık kullanıcı onayı ve `PolicyEngine` olmadan IPC kaydının engellenmesi (`tests/unit/plugin_manager_test.nox`).
- [x] Fuzz ve sanitizer kapıları: ASan/UBSan C ABI (`tests/abi/vela_abi_test.c`) + 320+ deterministik tohumlu adversarial test (`tests/fuzz/wire_and_path_fuzz_test.nox`) + `22/22` `noxc test` geçişi.
- [x] Native shim küçültme (`ADR-0006` + `native/macos/vela_macos.m` `916 -> 550` executable LOC, `%40.0` azalma -> üretim Nox oranı `%86.00`) ve anlık runloop uyandırma optimizasyonu (`NSEventTypeApplicationDefined`: canlı `WKWebView` 1 KiB E2E IPC `11,096 us -> 89 us` p50, **124x** hızlanma).
- [x] Gerçek macOS arm64 (Apple M4) benchmark ölçümleri (`docs/performance/macos-arm64-baseline.md`): `vela bench` host Wire 1 (`p50=9 us`, `98k–127k req/s`), canlı `WKWebView` E2E 1 KiB IPC (`p50=89 us`, `p95=106 us`, `p99=340 us`), canlı soğuk başlatma 10 koşu (`min=188 ms`, `p50=194 ms`, `p95=274 ms`), canlı host RSS (`67,632 KiB`).
- [x] Tekrarlanabilir Sürüm Kapısı ve Görsel 6-Altyapı Vitrin Süiti (`docs/release-gate.md`, `vela release-gate`, `examples/release_showcase/`): Vanilla, Nox WASM, Nyx RPC, React 19, Vue 3, Svelte 5'in tek `WKWebView` içinde offline `vela://app` + sıkı CSP altında canlı IPC & PNG anlık görüntü doğrulaması + `AGENTS.md §15` metrik karne raporu (`build/release-gate-report.md` & `.json`).
- [x] Eşdeğer iş yükü rakip benchmark kıyası — Apple M4 macOS arm64 (`benchmarks/competitors/`, `docs/performance/competitor-comparison-macos-arm64.md`): Vela vs Tauri 2.4.1 vs Wails 2.16.0 vs Electron 35.2.0 (`0.71 MiB` / `68.7 MiB RSS` / `88 us` IPC p50 / `325 ms` launch p50). (Windows/Linux rakip koşuları henüz `NOT VERIFIED`.)
- [x] P0 çekirdek & güvenlik sertleştirme (`v0.9.1` hazırlığı): gerçek non-blocking `spawn` Async IPC + `timeout_ms` + `nav_gen` iptali (`tests/contract/async_ipc_nonblocking_test.nox`), DNS-sonrası SSRF IP kilidi (`nox.dns` + `nox.ip`), gerçek POSIX symlink kaçış testi, disk-içi eklenti SHA-256 ve atomik güncelleyici yedeği/geri alma (`rollback_update`).
- [x] P1 altyapı ve yerel servisler (`v0.9.2` hazırlığı): `vela embed` deterministik static asset gömme + drift kontrolü (`vela/codegen/embed.nox`, `tests/unit/codegen_embed_test.nox`), `SidecarManager.run_sidecar` gerçek `nox.process.Command` süreç çalıştırma (`tests/unit/services_p4_test.nox`), macOS `NSPasteboard` + `NSOpenPanel`/`NSSavePanel`/`NSAlert` C ABI yaprak köprüleri (`vela/platform/macos/services.nox`, `tests/contract/macos_native_services_test.nox` — canlı pano roundtrip geçti), ve randomize 10-koşu + WebKit XPC raporlamalı rakip benchmark güncellemesi (`benchmarks/competitors/run_comparison.nox`, `noxc test tests/` **25/25 PASS**, `release-gate --quick` **PASS**).
- [x] Async IPC standart `App.run()` / `process_pending_events()` entegrasyonu, `_cancel_pending_async()` çift `in_flight` azaltma düzeltmesi, global `max_queued` kotası, `shutdown()` slot temizliği ve gerçek macOS `WKWebView` üzerinde canlı eşzamanlı async+sync testi (`tests/contract/macos_live_async_ipc_test.nox`: `order=fast:true,slow:v1-1`, `noxc test tests/` **26/26 PASS**).
- [x] Varsayılan Vela marka ikonu fallback desteği (`assets/brand/vela-icon.{icns,ico}` + `-256/-512.png`, `vela/core/config.nox` `icon`, `vela/packager/`, `vela package --icon`, `tests/unit/packager_test.nox`) + sıcak-yol performans optimizasyonları (`VELA_WAKE_SUBTYPE`, `q_count > 0` fast-path, kilit-azaltılmış event okuma, tek geçiş Wire 1 tarayıcı, JS paylaşımlı deadline zamanlayıcısı; `vela_abi_test` **PASS**, `noxc test tests/` **26/26 PASS**) ve 10-koşu randomize rakip benchmark doğrulaması (Vela Cold p50 `326 ms`, IPC p50 `90 us` / p99 **`146 us`**, **`8,635 req/s`**, Host RSS `69.2 MiB`).
- [ ] `NOT VERIFIED` Modal `NSOpenPanel`/`NSSavePanel`/`NSAlert` etkileşimli UI tıklama testi, aktif pencere sırasında `WKWebView` XPC bellek örneklemesi, Windows/Linux canlı masaüstü GUI & rakip kıyası ve `ADR-0006` üretim Nox oranı final kararı.

---

## P6 — 1.0 Kararlı Sürüm Sertifikasyonu

- [x] Desteklenen Nox sürüm aralığı, public API, Wire 1, ABI v1, manifest şemaları ve SemVer/deprecation politikası (`docs/api-stability.md`, `docs/compatibility.md`)
- [x] İki dilli (EN/TR) hızlı başlangıç, kılavuzlar ve migration notları (`README.md`, `README.tr.md`, `docs/migration.md`, `docs/api-stability.md`)
- [x] `LICENSE`, `NOTICE`, CycloneDX 1.5 SBOM ve SHA-256 doğrulama üreticisi (`NOTICE`, `vela/packager/sbom.nox`, `vela sbom`, `tests/unit/sbom_and_checksum_test.nox`)
- [ ] `NOT VERIFIED` Kısmi sertifikasyon (`36/36` test + `tests/contract/lifecycle_1000_cycles_test.nox` 1000 yaşam döngüsü geçti; 30dk kesintisiz yük, Windows/Linux canlı GUI + kurulum ve bağımsız güvenlik denetimi açık)
- [ ] Proje sahibinin açık onayı sonrasında yetkili CI release iş akışı ile yayın.

---

## Vela 2.0 Hedef Programı (`0.10.x` – `2.0.0`)

Kaynak yol haritası: [`ROADMAP.md`](ROADMAP.md) (Tauri 2.x işlevsellik kapsamı, modüler plugin mimarisi, desktop + mobile 5 platform, minimal core `<= 1 MiB`).

### Faz 0 (`0.10.x`) — Core Hardening & Kabul Kapıları
- [x] Completion-driven event loop uyandırma (`vela_platform_wake`: macOS/Linux/Windows yaprak hook + `App._await_and_wake` tamamlama uyanışı)
- [x] Binary-safe `vela embed` & `AssetProvider.register_base64` (`.png`, `.wasm`, `.woff2`, NUL bayt birebir `sha256` + `byte_len` doğrulaması: `tests/unit/codegen_embed_test.nox`)
- [x] Async IPC stres & hata aktarımı kapısı (`tests/contract/async_ipc_stress_test.nox`: 64 eşzamanlı görev, `wake_calls=96`, 65. istek `ERR_RATE_LIMITED`, 32 görevlik navigasyon iptal fırtınası)
- [x] Binary ikili updater izin (`preserve_exec_bit` / `chmod 755`), gömülü NUL yedekleme & otomatik bütünlük geri alma (`verify_post_update_or_rollback` — `tests/unit/updater_ed25519_test.nox`)
- [x] Aktif pencere sırasında `WKWebView` XPC helper (`WebContent`/`Networking`/`GPU`) toplam RAM ölçümü: `baseline 0.0 MiB`, **aktif pencere medyan `71.5 MiB` (`73,296 KiB`)**, `post-run 0.0 MiB` (`docs/performance/competitor-comparison-macos-arm64.md` — toplam `141.0 MiB` vs Electron `341.8 MiB`)
- [x] Linux Xvfb canlı WebKitGTK 4.1 E2E IPC probu (`native/linux/vela_linux.c` 8 MiB OS GTK pthread + `WebKitSecurityManager`, GitHub Actions `47548583940` 6/6 yeşil: `xvfb_webview_probe: PASS (origin=vela://app, nav_gen=2)`, `elapsed_ms=665`, `vela_abi_test: PASS (ABI v1, caps=0xd3)`)
- [ ] `NOT VERIFIED` Gerçek Windows (`WebView2`) canlı WebView GUI testi ve optimize edilmiş Tauri A/B kıyası
- [ ] `NOT VERIFIED` Gerçek imzalı ikili `.app`/Windows kullanımda-dosya updater akışı ve gerçek NNI dinamik eklenti yükleme yaşam döngüsü

### Faz 1 (`0.11.x`) — Gelişmiş Pencere & UI Yönetimi
- [x] `vela.window` pencere durum kontrolleri (`minimize`, `maximize`, `restore`, `fullscreen`, `focus`, `always-on-top` — `vela_window_set_state` 3 OS yaprak ABI + macOS canlı testi)
- [x] `vela.effects` & `vela.theme` (`NSVisualEffectView` macOS vibrancy `SIDEBAR`/`HUD`/`NONE`, `MICA`/`ACRYLIC` üzerinde açık `ERR_UNSUPPORTED`, `vela_platform_system_theme` 3 OS + `tests/contract/macos_window_effects_test.nox`)
- [x] `vela.webview` zoom (`25..500%`), navigation kontrolleri (`reload`/`back`/`forward`/`stop`), cookie/data temizliği (`vela_webview_clear_data`), PDF yazdırma (`vela_webview_print_pdf` canlı `%PDF-` testi) + varsayılan-kapalı `CookiePolicy`/`DownloadPolicy` (`vela/webview/policy.nox`; Windows/Linux canlı GUI `NOT VERIFIED`)
- [x] `vela.menu`, `vela.tray`, `vela.screen`, `vela.dragdrop` macOS canlı yaprak köprüleri (`NSMenu`, `NSStatusBar`, `NSScreen` + `NSEvent.mouseLocation`, `NSWindow registerForDraggedTypes` + `vela/services/screen.nox`; Linux/Windows canlı GUI `NOT VERIFIED`)

### Faz 2 & Faz 3 (`0.12.x–0.14.x`) — Modüler Resmi Plugin Ekosistemi & SDK
- [x] Dosya & veri plugin'leri: `vela-plugin-fs`, `vela-plugin-dialog`, `vela-plugin-clipboard`, `vela-plugin-store`, `vela-plugin-sql` (standalone `packages/vela-plugin-*` + audit `0` hata/`0` uyarı; `secure-store`/`keychain` çekirdek servisler `vela/services/` altında mevcut)
- [x] Ağ & süreç plugin'leri: `vela-plugin-http`, `vela-plugin-websocket`, `vela-plugin-shell` (varsayılan kapalı, SSRF/allowlist kuralları ile; `upload`/`localhost` ek eklentileri opsiyonel açık)
- [x] Sistem plugin'leri: `vela-plugin-notification`, `vela-plugin-shortcut`, `vela-plugin-autostart`, `vela-plugin-deeplink`, `vela-plugin-single-instance`, `vela-plugin-os`, `vela-plugin-updater`, `vela-plugin-log` (`16/16` resmi katalog tam denetimli)
- [x] Plugin SDK & Runtime Sınırı: `vela/plugin/{sdk,registry,runtime}.nox`, `vela plugin new|list|add|remove|enable|disable|inspect|audit` CLI, varsayılan-kapalı `vela.plugins.json`, `load_and_authorize_project_plugins` + `WasmPluginBoundary` (`32/32` test geçti)

### Faz 4 (`0.15.x–0.16.x`) — Geliştirici Deneyimi & Paketleme 2.0
- [x] `vela new|create`, `vela dev`, `vela package|bundle`, `vela icon`, `vela permissions`, `vela sign`, `vela verify` CLI komutları (`vela/cli/{main,permissions}.nox`, `tests/unit/faz4_packaging_and_dx_test.nox`)
- [x] macOS `.app` + ad-hoc `codesign` + sıkıştırılmış `.dmg` (`hdiutil create/verify`) canlı doğrulandı (`tests/contract/macos_dmg_and_sign_test.nox`: `1,483,983` bayt); Windows `.msi`/`.exe` (`render_wix_msi_manifest`, NSIS), Linux `.deb`/`.rpm`/AppImage şablon üreticileri eklendi (cross-OS kurulum ve Apple notarization `NOT VERIFIED`)

### Faz 5 & Faz 6 (`0.17.x–2.0.0`) — Nox FFI 2.0 & Vela Mobile
- `BLOCKED` (upstream Nox FFI 2.0 bağımlı) macOS/Windows/Linux C/C++/ObjC shim'lerinin Nox'a taşınması (`>= %95` / `%98` hedefi)
- `BLOCKED` (upstream Nox iOS/Android compiler target bağımlı) Vela Mobile (`iOS` `WKWebView` + `Android` `System WebView`, `.ipa`/`.apk`/`.aab`, `biometric`/`geolocation`/`barcode`/`nfc`/`haptics`/`camera`/`share`)

