<div align="center">

# Vela

**Native güç. Web özgürlüğü. Nox ile geliştirildi.**

[![CI](https://github.com/mburakmmm/vela/actions/workflows/ci.yml/badge.svg)](https://github.com/mburakmmm/vela/actions/workflows/ci.yml)
[![Security](https://github.com/mburakmmm/vela/actions/workflows/security.yml/badge.svg)](https://github.com/mburakmmm/vela/actions/workflows/security.yml)
[![Release](https://github.com/mburakmmm/vela/actions/workflows/release.yml/badge.svg)](https://github.com/mburakmmm/vela/actions/workflows/release.yml)
[![Nox](https://img.shields.io/badge/Nox-2.2.183-blue)](https://github.com/mburakmmm/nox-lang)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

[English](README.md) · [Türkçe](README.tr.md) · [Yol Haritası (`todo.md`)](todo.md) · [Durum ve Kanıtlar](docs/status.md) · [Tehdit Modeli](docs/security/threat-model.md)

</div>

---

Vela, [Nox](https://github.com/mburakmmm/nox-lang) programlama dili ile yazılan, AOT derlenen ve güvenlik odaklı bir masaüstü uygulama framework'üdür. Üretim uygulamalarında **gömülü Chromium olmadan**, **Node.js runtime'ı zorunlu kılmadan** ve **gizli yerel HTTP sunucusu açmadan** doğrudan işletim sisteminin yerleşik WebView motorlarını (`WKWebView`, `WebView2`, `WebKitGTK`) kullanır.

> **Mevcut Aşama:** `0.1.0-dev` — **P0 (Fizibilite)** ve **P1 (Native Çekirdek / Güvenli Minimum)** fazları `macos-arm64` üzerinde doğrulanmıştır. Diğer platformlar [`docs/compatibility.md`](docs/compatibility.md) dosyasında şeffaf biçimde `NOT VERIFIED` olarak izlenir.

## Öne Çıkan İlkeler

- **Nox-First Mimari**: Yaşam döngüsü, katı konfigürasyon, capability motoru, CSP, asset doğrulama, Wire 1 IPC ve CLI mantığının %100'ü statik tipli `.nox` modüllerindedir.
- **Sadece Yaprak Native ABI**: [`vela_platform.h`](native/include/vela_platform.h) ve [`vela_macos.m`](native/macos/vela_macos.m) yalnızca OS pencere/WebView adaptasyonu yapar; içinde izin veya iş mantığı bulunmaz.
- **Default-Deny Güvenlik**: Başlangıçta yetki kümesi boştur; her IPC mesajında platformun doğruladığı `is_main_frame`, `origin` ve `nav_generation` denetlenir.
- **Küçük İkili Boyutu**: `macos-arm64` üzerinde ölçülen boyutlar: `vela-hello` **562 KiB**, `vela` CLI **516 KiB**, `libvela_macos.dylib` **76 KiB**.

## Hızlı Başlangıç (macOS arm64)

```sh
# 1. macOS yaprak shim'ini derle
mkdir -p build
clang -shared -fobjc-arc -Wall -Wextra -Werror \
  -framework Cocoa -framework WebKit \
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
./build/vela measure-source
```

Detaylı faz takibi ve kanıtlar için [`todo.md`](todo.md) ve [`docs/status.md`](docs/status.md) dosyalarına bakın.
