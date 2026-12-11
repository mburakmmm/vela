# Nox Performans & Mimari Hızlandırma Notları (Vela Gözlemleri)

> Bu belge, **Vela** (`v0.1.0` – `v0.20.0`) geliştirme ve performans iyileştirme sürecinde doğrudan **Nox derleyicisi, çalışma zamanı (runtime), FFI ve standart kütüphanesinden (`nox 2.2.x`)** kaynaklandığı gözlemlenen darboğazları ve önerilen çözümleri özetler.
>
> Buradaki tüm tespitler Vela kod tabanındaki gerçek geçici çözümlere (*workarounds*) ve `Mac16,12` (`arm64`) üzerindeki karşılaştırmalı benchmark ölçümlerine dayanmaktadır.

---

## Özet & Öncelik Matrisi

| Öncelik | Kategori | Tespit Edilen Sınır | Vela'daki Somut Maliyet / Geçici Çözüm | Önerilen Nox İyileştirmesi |
|---|---|---|---|---|
| **P0** | FFI / Runtime | Fiber (green-thread) stack'i üzerinde C FFI çağrısı | Linux WebKitGTK / JavaScriptCore `SIGABRT`; [`native/linux/vela_linux.c`](native/linux/vela_linux.c) içinde `8 MiB` stack'li ayrı OS thread + `gtk_run_sync` mutex/condvar köprüsü | FFI 2.0 native-stack execution / thread-pinning |
| **P0** | FFI / ABI | C struct, zero-copy slice (`ptr + len`) ve C callback eksikliği | Tek event için **9 ayrı FFI çağrısı** + her string için `nox.ffi.cstr` kopyası ([`adapter.nox`](vela/platform/macos/adapter.nox)); macOS IPC p50 `87 us` (Electron `48 us`, Tauri `82 us`) | `@repr(C)` struct pass/return, zero-copy `ByteSlice`, güvenli C callback köprüsü |
| **P0** | Scheduler | Harici OS runloop'a resmi scheduler hook'u yok | [`vela/core/app.nox`](vela/core/app.nox) içinde `_drive_async_step` busy-yield (`while not t_step.is_done(): nox.time.sleep_ms(0)`) + `vela_platform_wake` | `poll_ready_bounded(budget_us)` & `register_waker` API'si |
| **P1** | Windows Runtime | Runtime exception handler bilgilendirme kodlarını yakalıyor | [`native/windows/vela_windows.cpp`](native/windows/vela_windows.cpp) içinde `vela_win_dbg_print_veh` Vectored Exception Handler (`0x40010006` / `0x4001000A`) filtresi | Windows runtime exception handler'ının ölümcül olmayan debug exception'ları geçirmesi |
| **P1** | Stdlib / String / JSON | `Bytes`/`StringBuilder`/`JsonWriter.write_raw_json` ve `memchr` eksikliği | [`wire.nox`](vela/ipc/wire.nox) içinde byte-by-byte tarama, [`channel.nox`](vela/ipc/channel.nox) içinde string dilimleme ile raw JSON ekleme, Base64 üzerinden binary IPC (`%33` şişme) | Mutable `ByteBuffer`, `StringBuilder`, `JsonWriter.write_raw_json`, SIMD byte tarama intrinsikleri |
| **P1** | Bellek / Koleksiyonlar | `Deque`/`RingBuffer`, in-place `retain` ve cold-start profiling sınırı | [`app.nox`](vela/core/app.nox), [`channel.nox`](vela/ipc/channel.nox), [`registry.nox`](vela/window/registry.nox) içinde filtreleme için yeni `list` kopyalama; soğuk başlatma p95 `746 ms` (Tauri `342 ms`) | Stdlib `RingBuffer`/`Deque`, in-place list mutasyonları, cold-start runtime init & ARC elision |
| **P2** | Derleyici / Araç Zinciri | Sıralı test koşumu, RAII/`defer` eksikliği, literal varsayılanlar | 48 testlik paket her seferinde baştan derleniyor; SQLite handle kapanmazsa Windows `FsError` ([`official_plugins_e2e_test.nox`](tests/unit/official_plugins_e2e_test.nox)); `wasm32` için harici Zig şartı | Paralel/artımlı `noxc test`, `with`/RAII/`defer` otomatik kaynak kapatma, entegre WASM linker |

---

## 1. FFI & Fiber Stack Uyumsuzluğu (Linux WebKitGTK `SIGABRT` & Thread-Affinity)

### Sorun
- Nox görevleri/fiber'ları (green threads) işletim sisteminin `pthread` ana stack sınırları dışındaki alternatif fiber stack'leri üzerinde çalışıyor.
- Linux'ta **WebKitGTK / JavaScriptCore** (`libwebkit2gtk-4.1`), bellek ve stack sınırlarını `pthread_getattr_np` ile kontrol ediyor; Nox fiber stack'i üzerinden doğrudan çağrıldığında `SIGABRT` ile çöküyor.
- Ayrıca GUI araç setleri (`AppKit`, `Win32`, `GTK3`) sıkı **main-thread / OS-thread affinity** bekliyor.

### Vela'daki Maliyet ve Geçici Çözüm
- [`native/linux/vela_linux.c`](native/linux/vela_linux.c) (satır 116–155, 559–564) içinde GTK/WebKitGTK çağrılarını izole etmek için `pthread_attr_setstacksize(..., 8 MiB)` ile ayrı bir `gtk_thread` başlatmak ve her Linux GUI/WebView çağrısını `gtk_run_sync` (`pthread_mutex_lock` + `pthread_cond_signal` + `pthread_cond_wait`) üzerinden o thread'e taşımak zorunda kaldık.
- Bu durum her pencere/IPC/bounds/menu çağrısına **2 thread context switch + condvar uyandırma gecikmesi** ekliyor ve C shim kodunu şişiriyor.

### Nox İçin Önerilen Hızlandırma
1. **Native-Stack FFI Trampoline (`extern def @native_stack`)**: FFI çağrılarının gerektiğinde fiber stack'ten otomatik olarak OS thread'in kendi native stack'ine geçerek çalışabilmesi.
2. **Thread-Pinned / Main-Thread Executor Primitive**: Nox standart runtime'ının OS ana thread'ine sabitlenebilen (`@main_thread` / single-thread OS executor) resmi bir çalıştırma bağlamı sunması — böylece `gtk_run_sync` tarzı C condvar köprülerine gerek kalmaz.

---

## 2. C ABI Veri Aktarımı: Struct, Zero-Copy Slice ve Callback Eksikliği

### Sorun
- Mevcut `extern def` sözleşmesinde C struct'ları doğrudan değer/pointer olarak geçirilemiyor; karmaşık yapılar ya out-param/JSON string'e dönüştürülüyor ya da her alan için ayrı FFI fonksiyonu çağrılıyor.
- C tarafındaki tamponların (`uint8_t * + len`) kopyalanmadan Nox'ta okunması (`ByteSlice` borrow) desteklenmediği için `nox.ffi.cstr(ptr)` çağrısı her seferinde yeni string tahsisi ve `strlen` + kopya yapıyor.
- C kütüphanelerinden (COM, AppKit delegate, GTK signal) Nox fonksiyonlarına güvenli callback geçirilemediği için olayların hepsi native tarafta kuyruklanıp poll edilmek zorunda kalıyor.

### Vela'daki Maliyet (Ölçülmüş Veri)
- [`vela/platform/macos/adapter.nox`](vela/platform/macos/adapter.nox) (satır 252–264) içinde **tek bir platform olayını okumak 8 ayrı FFI sınır geçişi gerektiriyor**:
  `vela_platform_poll_event` -> `vela_event_kind` -> `vela_event_window_id` -> `vela_event_request_id` -> `vela_event_nav_gen` -> `vela_event_is_main_frame` -> `vela_event_origin` (`cstr`) -> `vela_event_payload` (`cstr`) -> `vela_event_ack` (aslında 9 FFI çağrısı!).
- Equal-workload benchmark sonuçlarında ([`docs/performance/competitor-comparison-macos-arm64.md`](docs/performance/competitor-comparison-macos-arm64.md)):
  - **Vela `0.16.0`** 1 KiB IPC roundtrip: `87 us` p50, `8.920 req/s`
  - **Tauri v2**: `82 us` p50
  - **Electron 35.2**: `48 us` p50, `20.251 req/s`
- `monitör`, `bounds`, `cursor_pos` sorguları JSON string serileştirip geri parse etmeye zorlanıyor.

### Nox İçin Önerilen Hızlandırma
1. **`@repr(C)` Value Struct Desteği**: `VelaEvent` (kind, window_id, request_id, nav_gen, flags, origin_ptr, origin_len, payload_ptr, payload_len) tek bir FFI çağrısında dönebilirse olay başına **9 FFI geçişi -> 1 FFI geçişine** düşer.
2. **Zero-Copy Borrowed `BytesView` (`ptr + len`)**: `strlen` ve heap kopyası olmadan senkron FFI kapsamı içinde salt-okunur okuma.
3. **Resmi Typed C Callback Köprüsü**: Kuyruk/polling zorunluluğunu kaldırmak için main-thread güvenli callback kayıt mekanizması.

---

## 3. OS Event Loop ↔ Nox Scheduler Entegrasyonu

### Sorun
- Masaüstü çerçevelerinde birincil olay döngüsü işletim sistemindedir (`NSApplication`, `GetMessage/MsgWaitForMultipleObjects`, `GMainContext`).
- Nox async görevleri (`spawn` / `Task[T]`) OS runloop'uyla adım adım ve zaman bütçeli (*bounded time slice*) senkronize etmek için resmi bir scheduler API'si bulunmuyor.

### Vela'daki Maliyet ve Geçici Çözüm
- [`vela/core/app.nox`](vela/core/app.nox) (satır 205–209, 417–452) içinde `App.process_pending_events` senkron API'den async görevleri sürmek zorunda kaldığında:
  ```nox
  t_step: Task[int] = spawn self.process_pending_events_async(max_events, 0)
  while not t_step.is_done():
      nox.time.sleep_ms(0)
  ```
  şeklinde mikro yield döngüsü kullanılıyor; `run()` ve `run_async()` sırasında aktif async görev varken bekleme süresi `2 ms`'ye düşürülüyor ve task bitiminde C katmanına `vela_platform_wake()` gönderiliyor.
- `run_async()` içindeki `wait_ms` her uyandırmada ekstra task spawn + `sleep_ms(0)` döngüsü yaratıyor.

### Nox İçin Önerilen Hızlandırma
1. **`scheduler.poll_ready_until(max_tasks, budget_us)`**: Harici OS döngüsünün tek bir frame içinde en fazla örn. `<= 2 ms` hazır async devamlılıkları (*continuations*) koşturabilmesi.
2. **`scheduler.set_external_waker(fn)`**: Her `spawn` veya async tamamlamada geliştiricinin manuel `_await_and_wake` sarmalayıcısı yazmasına gerek kalmadan OS runloop uyandırma fonksiyonunun doğrudan bağlanması.

---

## 4. Windows Runtime Exception Handler Çakışması

### Sorun
- Windows üzerinde **WebView2** ve bazı Win32/COM bileşenleri normal çalışma sırasında bilgilendirme/debug amaçlı SEH exception'ları (`0x40010006` `DBG_PRINTEXCEPTION_C` ve `0x4001000A` `DBG_PRINTEXCEPTION_WIDE_C`) üretiyor.
- Nox'un Windows runtime exception handler'ı bu bilgilendirme exception'larını yakalayıp süreci sonlandırılan bir hata gibi değerlendirebiliyor.

### Vela'daki Geçici Çözüm
- [`native/windows/vela_windows.cpp`](native/windows/vela_windows.cpp) (satır 171–179, 712) içinde en yüksek öncelikli bir `VectoredExceptionHandler` (`vela_win_dbg_print_veh`) kurularak yalnız `0x40010006u` ve `0x4001000Au` kodları `EXCEPTION_CONTINUE_EXECUTION` ile bastırılıyor.

### Nox İçin Önerilen Hızlandırma
- Nox'un Windows runtime exception yakalayıcısının NT/Debug bilgilendirme exception sınıflarını (`DBG_PRINTEXCEPTION_*`, RPC/COM tanı kodları) yerleşik olarak `EXCEPTION_CONTINUE_SEARCH` / yoksayma ile geçmesi; uygulama/framework'lerin kendi VEH yaması taşımasına gerek kalmaması.

---

## 5. String, Binary Veri ve `JsonWriter` Tahsis Darboğazları

### Gözlemlenen Darboğazlar
1. **Mutable `ByteBuffer` / `Bytes` Eksikliği & Base64 Şişmesi**:
   - Büyük binary IPC mesajları ([`bridge/vela_bridge.js`](bridge/vela_bridge.js) `invokeBinary` + [`vela/ipc/channel.nox`](vela/ipc/channel.nox)) ve asset/dosya byte'ları (`read_bytes_base64`, `write_bytes_base64`) Nox tarafında `str` içinde taşındığı için Base64 kodlama/çözme (**%33 boyut artışı** + ekstra encode/decode CPU maliyeti + RC string kopyaları) gerekiyor.
2. **`JsonWriter.write_raw_json` Eksikliği**:
   - [`vela/ipc/channel.nox`](vela/ipc/channel.nox) (satır 65–76) içinde halihazırda serileştirilmiş bir JSON yükünü zarfa gömmek için önce `nox.json.parse(body)` ile ağaca parse etmek, sonra `JsonWriter` çıktısının son karakterini string dilimleme (`hdr[0:len(hdr)-1] + ",\"data\":" + body + "}"`) ile kesmek zorunda kaldık.
3. **Byte-by-Byte Tarama ve String Birleştirme Maliyeti**:
   - [`vela/ipc/wire.nox`](vela/ipc/wire.nox) (`_scan_wire_raw`, satır 42–68) ve [`vela/security/capabilities.nox`](vela/security/capabilities.nox) (`glob_match`) her byte'ı `while i < n: nox.strings.byte_at(s, i)` döngüsüyle tek tek okuyor; her iterasyonda fonksiyon çağrısı ve sınır kontrolü ödeniyor.
   - [`vela/ipc/dispatcher.nox`](vela/ipc/dispatcher.nox) ve [`vela/packager/*`](vela/packager/windows.nox) gibi kod üreticilerde arka arkaya `+` ile `str` birleştirme her adımda ara string nesnesi tahsis ediyor.

### Nox İçin Önerilen Hızlandırma
1. **`JsonWriter.write_raw_json(raw: str)`**: Parse etmeden hızlı yapısal doğrulama veya doğrudan alt-nesne yazımı.
2. **`StringBuilder` ve First-Class `Bytes` / `ByteBuffer`**: `append_bytes`, `slice_view`, sıfır-kopyalı `str` dönüştürme ve binary FFI geçişi.
3. **Döngü İçi Bounds-Check Elimination (BCE) & SIMD Intrinsics**: `nox.strings.byte_at` / indeksleme döngülerinde `i < byte_len(s)` ispatlandığında sınır kontrolünün düşürülmesi ve `nox.strings.index_of_byte` / `contains_any_byte` için `memchr`/NEON/AVX2 hızlandırması.

---

## 6. Koleksiyonlar, Bellek / ARC Trafiği & Soğuk Başlatma `p95` Kuyruğu

### Gözlemlenen Darboğazlar
1. **Soğuk Başlatma Kuyruk Gecikmesi (`p95`)**:
   - [`docs/performance/competitor-comparison-macos-arm64.md`](docs/performance/competitor-comparison-macos-arm64.md) ölçümünde Vela'nın medyan soğuk başlatması (`309 ms`) Tauri v2'den (`327 ms`) hızlı olsa da **p95 değeri `746 ms`** (Tauri `342 ms`, Wails `354 ms`) ile yüksek kuyruk varyansı gösteriyor.
2. **`Deque` / `RingBuffer` ve In-Place `retain` / `swap_remove` Eksikliği**:
   - [`vela/core/app.nox`](vela/core/app.nox) (`_cancel_pending_async`, satır 160–177), `FakeAdapter.poll_event` ve [`vela/ipc/channel.nox`](vela/ipc/channel.nox) içinde listeden eleman silerken veya FIFO kuyruktan çekerken her seferinde `remaining: list[T] = []` oluşturup tüm elemanları kopyalamak zorunda kalıyoruz (`O(N)` tahsis ve ekstra ARC retain/release).
3. **Sıcak Yolda ARC Trafiği**:
   - JSON `JsonValue` düğümleri ve geçici `str` kopyaları IPC sıcak yolunda `retain`/`release` trafiğini artırıyor.

### Nox İçin Önerilen Hızlandırma
1. **Stdlib `RingBuffer[T]` / `Deque[T]` + `list.retain` / `list.swap_remove`**: Kuyruk ve iptal yollarında `O(1)` pop ve sıfır ara liste tahsisi.
2. **Cold-Start Runtime Profiling & Lazy Subsystems**: `noxc` ikililerinde kullanılmayan stdlib/scheduler alt sistemlerinin başlangıç maliyetini azaltmak ve ilk WebView öncesi CPU/bellek ısınmasını optimize etmek.
3. **ARC Elision / Borrow Parametreleri**: Salt-okunur sıcak yol parametrelerinde (`ctx`, `str`, `list`) gereksiz `retain`/`release` çiftlerini derleyici seviyesinde düşürmek (`noxc explain` ile görünür kılmak).

---

## 7. Derleyici & Araç Zinciri Hız / Ergonomi Sınırları

1. **Test Süiti Derleme Hızı (`noxc test`)**:
   - 48 testlik (`tests/`) paketi çalıştırmak macOS arm64 üzerinde ~75–85 saniye sürüyor; modül bazlı artımlı önbellek (*incremental cache*) ve paralel test derleme/koşumu CI süresini ciddi oranda düşürür.
2. **Kaynak Yaşam Döngüsü / RAII (`defer` veya `with`) Eksikliği**:
   - `v0.18.0` Release Gate (`47564413931`) sırasında Windows üzerinde [`tests/unit/official_plugins_e2e_test.nox`](tests/unit/official_plugins_e2e_test.nox) ve [`tests/unit/ide_services_and_security_test.nox`](tests/unit/ide_services_and_security_test.nox) `nox.sqlite` handle'ı açık kaldığı için geçici dizin silinirken `nox_fs_FsError` verdi. Scope bitiminde çalışan `defer` veya `with` protokolü bu sınıf hataları ve sızıntıları ortadan kaldırır.
3. **Varsayılan Parametre Sabit Kısıtı**:
   - Fonksiyon varsayılan değerleri yalnızca literal (`262144` gibi) olabiliyor; modül sabiti (`MAX_CHANNEL_CHUNK_BYTES`) kullanılamıyor ([`vela/ipc/channel.nox`](vela/ipc/channel.nox)).
4. **WASM Bağlama (`wasm32-freestanding`) İçin Harici Zig Bağımlılığı**:
   - CI ve geliştirici makinelerinde `.wasm` frontend üretmek için harici `zig 0.16.0` kurulumu gerekiyor ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)); yerleşik `lld` veya gömülü linker geliştirici deneyimini ve build hızını iyileştirir.

---

## Önerilen Nox Hızlandırma Yol Haritası

1. **Kısa Vade (Yüksek Etki / Düşük Risk)**:
   - Windows runtime debug exception pass-through (`0x40010006` / `0x4001000A`).
   - `JsonWriter.write_raw_json`, `StringBuilder`, `list.swap_remove` / `RingBuffer`.
   - `noxc test` paralel koşum + artımlı modül önbelleği.
2. **Orta Vade (Doğrudan Vela IPC & Başlatma Kazancı)**:
   - `@repr(C)` struct pass/return + zero-copy `BytesView` (`ptr + len`).
   - `scheduler.poll_ready_until(max_tasks, budget_us)` & harici runloop waker.
   - Cold-start `p95` iyileştirmesi (`746 ms` -> `< 350 ms`) + sıcak yolda ARC elision.
3. **Uzun Vade (FFI 2.0 & Çapraz Platform Sadeleştirme)**:
   - Fiber-safe native-stack FFI çağrıları + OS thread pinning (Linux `gtk_run_sync` köprüsünü ve shim LOC yükünü kaldırmak için — bkz. [`ADR-0006`](docs/adr/ADR-0006-source-ratio-and-shim-budget.md)).
   - Dil seviyesinde `defer` / `with` deterministic cleanup.

---

## Nox 2.9.0 Durum Güncellemesi (`v2.3.0` – `v2.9.0`)

Nox `2.9.0` yükseltmesiyle birlikte bu belgedeki birçok kısıt doğrudan çözüldü veya önemli ölçüde hafifletildi; Vela `main` üzerinde entegre edilen ve açık kalan başlıklar aşağıdadır:

### Çözülen / Vela'ya Entegre Edilen İyileştirmeler
- **WASM `--reactor` (`v2.9.0`)**: `noxc build --target wasm32-freestanding --reactor`, çağrılar arası durum koruyan `@export def` işlevleri (`_initialize`, `nox_reactor_alloc`, `nox_reactor_free`) üretiyor. Vela [`vela/adapters/wasm/bridge.nox`](vela/adapters/wasm/bridge.nox) içinde Web Worker + `--reactor` desteğiyle entegre edildi ve canlı `WKWebView` testinden geçti ([`macos_live_wasm_worker_and_reactor_test.nox`](tests/contract/macos_live_wasm_worker_and_reactor_test.nox)).
- **Canlı Süreç Akışı (`Command.launch()` / `Process`, `v2.8.2`)**: [`vela/services/process_runner.nox`](vela/services/process_runner.nox) artık bloklayıcı `cmd.run()` yerine `cmd.launch()` + `proc.try_wait()` kooperatif döngüsü + `proc.kill()` iptali + artımlı `read_stdout`/`read_stderr` kullanıyor. (Not: `read_stdout` veri gelene kadar blokladığı için kooperatif iptal adına önce `proc.try_wait()` ile bekleniyor.)
- **Akışlı ve NUL-Güvenli `nox.crypto.sha256_file` (`v2.8.2`)**: [`vela/packager/sbom.nox`](vela/packager/sbom.nox) ve [`vela/updater/verifier.nox`](vela/updater/verifier.nox) dosyaları tüm dosyayı RAM'e (`read_to_string`) almadan 64 KiB parçalarla NUL-güvenli hash hesaplıyor.
- **Büyütülebilen Fiber Stack'leri (`v2.3.0`) & Windows 8 MiB Ana Stack**: Her `spawn` görevine `1 MiB` sanal büyütülebilen stack ve net `nox: stack overflow` tanısı eklendi.
- **Görev Zaman Aşımı, Havuz Denetimi & Atomik Olaylar (`v2.8.2`–`v2.9.0`)**: `nox.tasks.with_timeout`, `nox.tasks.set_pool_workers` ve `nox.atomic.Event` stdlib'e eklendi; `nox.fs.create_dir_all` yarış-güvenli hale getirildi.
- **Paket Yayınlama & Öz-Barındırma (`v2.8.0`–`v2.9.0`)**: `nox.json` doğrudan `description`, `license`, `repository`, `tags` ve `publish.ref` alanlarını destekliyor; `noxc publish --dry-run --json` argümansız doğrulanabiliyor; `noxc` ve `noxlsp` %100 Nox ile öz-barındırılıyor.

### Açık Kalan Nox Darboğazları
- **FFI 2.0 (`@native_stack`, `@repr(C)` struct, zero-copy `BytesView`, C callback)**: Linux `gtk_run_sync` 8 MiB OS thread köprüsü ve olay başına 9 FFI çağrısı hâlâ sürüyor.
- **OS Runloop ↔ Scheduler Waker (`poll_ready_until` + `set_external_waker`)**: `App.process_pending_events` sürücü köprüsü hâlâ gereken yerlerde `vela_platform_wake()` kullanıyor.
- **Windows Runtime Debug Exception Pass-Through (`0x40010006` / `0x4001000A`)**: `native/windows/vela_windows.cpp` içindeki VEH yaması hâlâ gerekli.
- **`JsonWriter.write_raw_json`, `StringBuilder` / `Bytes`, Kooperatif `Process.try_read_stdout`**: Wire/kanal sıcak yolu, `try_wait` yerine gerçek non-blocking pipe okuması ve string birleştirme maliyeti sürüyor.
- **RAII / `defer` / `with` & Paralel `noxc test` Önbelleği**: Kaynak kapatma (`sql_store.close()`) ve tam süit test süresi optimizasyonu açık.
