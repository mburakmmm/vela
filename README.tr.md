<div align="center">

# Vela

**Native güç. Web özgürlüğü. Nox ile geliştirildi.**

[![CI](https://github.com/mburakmmm/vela/actions/workflows/ci.yml/badge.svg)](https://github.com/mburakmmm/vela/actions/workflows/ci.yml)
[![Security](https://github.com/mburakmmm/vela/actions/workflows/security.yml/badge.svg)](https://github.com/mburakmmm/vela/actions/workflows/security.yml)
[![Release](https://github.com/mburakmmm/vela/actions/workflows/release.yml/badge.svg)](https://github.com/mburakmmm/vela/actions/workflows/release.yml)
[![Nox](https://img.shields.io/badge/Nox-2.9.0-blue)](https://github.com/mburakmmm/nox-lang)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

[English](README.md) · [Türkçe](README.tr.md) · [Yol Haritası (`todo.md`)](todo.md) · [Durum ve Kanıtlar](docs/status.md) · [Tehdit Modeli](docs/security/threat-model.md)

</div>

---

Vela, [Nox](https://github.com/mburakmmm/nox-lang) programlama dili ile yazılan, AOT derlenen ve güvenlik odaklı bir masaüstü uygulama framework'üdür. Üretim uygulamalarında **gömülü Chromium olmadan**, **Node.js runtime'ı zorunlu kılmadan** ve **gizli yerel HTTP sunucusu açmadan** doğrudan işletim sisteminin yerleşik WebView motorlarını (`WKWebView`, `WebView2`, `WebKitGTK`) kullanır.

> **Mevcut Aşama:** `v0.20.0+` (3 işletim sisteminde canlı WebView IPC doğrulandı, 16 resmi plugin, gerçek paketleme ve Release Gate) — `macos-arm64`, Windows (`WebView2`) ve Linux (`WebKitGTK 4.1`) üzerinde canlı WebView IPC testleri, 16 resmi plugin, 6 altyapılı vitrin (Vanilla, Nox WASM, Nyx, React 19, Vue 3, Svelte 5) ve Tauri/Wails/Electron rakip kıyası doğrulanmıştır; ayrıntılar [`docs/compatibility.md`](docs/compatibility.md) içindedir.

## Öne Çıkan İlkeler

- **Nox-First Mimari**: Yaşam döngüsü, katı konfigürasyon, capability motoru, CSP, asset doğrulama, Wire 1 IPC ve CLI mantığının %100'ü statik tipli `.nox` modüllerindedir.
- **Sadece Yaprak Native ABI**: [`vela_platform.h`](native/include/vela_platform.h) ve [`vela_macos.m`](native/macos/vela_macos.m) yalnızca OS pencere/WebView adaptasyonu yapar; içinde izin veya iş mantığı bulunmaz.
- **Default-Deny Güvenlik**: Başlangıçta yetki kümesi boştur; her IPC mesajında platformun doğruladığı `is_main_frame`, `origin` ve `nav_generation` denetlenir.
- **Küçük İkili Boyutu (`v0.9.0` Apple M4)**: Minimal bundle açık `0.65 MiB`, `.tar.gz` `0.23 MiB`, canlı `WKWebView` 1 KiB IPC p50 `88–97 us` (karşılaştırma: [Apple M4 Rakip Kıyası](docs/performance/competitor-comparison-macos-arm64.md)).
- **Tekrarlanabilir Sürüm Kapısı**: `./build/vela release-gate` ile her sürüm öncesi tüm testler, görsel 6-stack vitrin ve `AGENTS.md §15` istatistikleri doğrulanır ([`docs/release-gate.md`](docs/release-gate.md)).

## Hızlı Başlangıç (macOS arm64)

Önkoşullar: [`noxc 2.9.0+`](https://github.com/mburakmmm/nox-lang) ve Xcode Command Line Tools (`clang`).

```sh
# 1. macOS yaprak shim'ini derle
mkdir -p build
clang -shared -fobjc-arc -Wall -Wextra -Werror \
  -framework Cocoa -framework WebKit -framework Security \
  -I native/include native/macos/vela_macos.m \
  -o build/libvela_macos.dylib

# 2. C ABI ASan/UBSan testini çalıştır
clang -Wall -Wextra -Werror -fsanitize=address,undefined \
  -I native/include tests/abi/vela_abi_test.c build/libvela_macos.dylib \
  -Wl,-rpath,@loader_path/../../build -o build/vela_abi_test
./build/vela_abi_test

# 3. Tüm Nox birim, sözleşme ve canlı WKWebView testlerini çalıştır
noxc test tests/

# 4. Vela CLI'ı derle ve çalıştır
noxc build -o build/vela vela/cli/main.nox
./build/vela doctor
./build/vela check examples/hello/vela.json
./build/vela plugin list
./build/vela permissions
./build/vela sbom --out build/vela.cdx.json
./build/vela measure-source
```

## Ek Belgeler (Faz 0–4 & 1.0 Hazırlığı)
- **Masaüstü & WebView Yetenekleri (Faz 1)**: Pencere durumları/vibrancy/tema, WebView zoom/navigasyon/cookie/download politikası/PDF çıktısı, ekran/imleç, menü, tray ve drag-drop (`macos-arm64` canlı doğrulandı).
- **16 Modüler Resmi Plugin (Faz 2–3)**: [`packages/`](packages/) altında bağımsız paketler (`vela plugin new|list|add|remove|enable|disable|inspect|audit` + `WasmPluginBoundary`).
- **DX, İmza & Tedarik Zinciri (Faz 4 & P6)**: `vela create|bundle|icon|permissions|sign|verify|sbom`, [`docs/api-stability.md`](docs/api-stability.md), [`docs/migration.md`](docs/migration.md), [`NOTICE`](NOTICE).
- Detaylı faz takibi ve kanıtlar için [`todo.md`](todo.md) ve [`docs/status.md`](docs/status.md) dosyalarına bakın.
