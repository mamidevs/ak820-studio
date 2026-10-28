# AK820 Studio – Game Mode / Gecikme Araştırması

Tarih: 2026-10-28
İncelenen kaynak: `mamidevs/ak820-studio` (studio-v3.2 overlay + patch) ve pinlenmiş üst kaynak `fpb/qmk_firmware @ 8777e05` (keyboard.json, config.h, `drivers/led/sn32f2xx.c`, `bluetooth/ch582f_ajazz.c`, `quantum/keyboard.c`, debounce modülleri).

---

## 1. Kısa sonuç

Gecikme hissi gerçek ve kaynağı büyük ölçüde firmware içinde. Tuş basıldıktan sonra rapor gönderilene kadar geçen süre şu an kabaca **10–15 ms** (ortalama ~10 ms). Bunun iki büyük parçası var ve ikisi de yazılımla düzeltilebilir:

| Aşama | Şu an | Game mode ile hedef |
|---|---|---|
| Tuş matrisi taraması (bir tuşun fark edilmesi) | 0–8,3 ms (ort. ~4 ms) | 0–1,4 ms (ort. ~0,7 ms) |
| Debounce (`sym_defer_g`, 5 ms) | +5 ms basışta, +5 ms bırakışta | basışta **0 ms**, bırakışta 5 ms (`asym_eager_defer_pk`) |
| Ana döngü (LCD şerit çizimi, RGB efekt hesabı) | 0–1 ms jitter | ~0 (LCD duraklatılır, efekt sabitlenir) |
| USB | 1 ms polling (zaten `USB_POLLING_INTERVAL_MS 1`) | değişmez |
| 2.4G dongle (CH582F UART 115200 + hava + dongle USB) | ~2–3 ms | değişmez (modül firmware'i bizde değil) |

**Rapid trigger bu klavyede mümkün değil.** AK820 Pro mekanik switch kullanıyor; rapid trigger analog (Hall effect / TMR) switch gerektirir. Mekanikte yapılabilen "oyun" özellikleri: SOCD/Snap Tap (son basılan yön kazanır), Win kilidi, tarama+debounce hızlandırma, LCD/RGB yükünü düşürme.

---

## 2. Gecikme kaynakları – kodda nerede

### 2.1 Tuş taraması LED PWM kesmesine bağlı (en büyük kaynak)

`config.h` → `SN32F2XX_PWM_CONTROL HARDWARE_PWM`, kolonlar LED matrisi ile paylaşılıyor (`SHARED_MATRIX`). Tarama `drivers/led/sn32f2xx.c` içindeki `rgb_callback` → `update_pwm_channels` → `shared_matrix_scan_keys` zincirinde, **main loop'ta değil PWM kesmesinde** yapılıyor.

Zamanlama:

- PWM periyodu = `RGB_MATRIX_MAXIMUM_BRIGHTNESS+1` = 256 tik; frekans = `8·16·16·16·LED_PROCESS_LIMIT(17)` = 557 kHz → **bir periyot ≈ 0,46 ms**.
- 18 donanım LED satırı var (6 tuş satırı × R,G,B). Tuş satırı sayacı yalnızca `current_row % 3 == 2` olduğunda ilerliyor (`update_pwm_channels`).
- `shared_matrix_scan_keys` (COL2ROW == PWM yönü dalı) her çağrıda **sadece o anki tek tuş satırını** okuyor ve `matrix_scanned = true` yapıyor.
- Sonuç: 6 satırın tamamı ancak 18 periyotta (≈ **8,3 ms**) bir okunuyor. Bir tuşa bastığınızda satırının sırası gelene kadar ortalama ~4 ms, en kötü ~8 ms bekliyor.

`ak820pro.c` içindeki yorum ("~1396 Hz tarama") `DEBUG_MATRIX_SCAN_RATE` ile ölçülmüş; bu sayı tek satır okumalarının sayısı, tam matris turu değil. Konsoldan (`qmk console`) tekrar ölçülebilir.

**Çözüm (kritik):** Tuş satırı taramasını LED satırından ayırmak. Elektriksel olarak sorun yok: tuş satır pinleri (`B14,B15,B19,D19,A19,A18`) LED satır pinlerinden bağımsız, sadece kolonlar ortak; ve tarama zaten `shared_matrix_rgb_disable_output()` ile LED çıkışı kapalıyken yapılıyor. Seçenekler:

1. **Ayrı bir `scan_row` sayacı**, her PWM periyodunda bir satır ilerler → tam tur 6 periyot ≈ **2,8 ms** (ort. 1,4 ms). ISR maliyeti sıfır ekstra. Her modda açılabilir.
2. Game mode'da periyot başına **2 satır** → tam tur ≈ **1,4 ms** (ort. 0,7 ms). ISR'de +~40 µs.
3. Game mode'da **6 satırın tamamı** her periyotta → tam tur ≈ 0,46 ms. ISR'de ~240 µs (periyodun yarısı) → LED'ler fark edilir kararır, CPU yükü artar. RGB kapalıysa kabul edilebilir.

Öneri: (1) kalıcı + game mode'da (2). Yan etki: `MATRIX_IO_DELAY` (30 µs) ISR içinde `TIME_US2I` ile sayılıyor (`matrix_output_unselect_delay`), yani gerçekte çok kısa; `MATRIX_UNSELECT_DRIVE_HIGH` zaten kolon toparlanmasını hızlandırıyor, ek risk düşük ama donanımda doğrulanmalı (ghosting/çift basış kontrolü).

### 2.2 Debounce: `sym_defer_g` 5 ms

Build'de `DEBOUNCE_TYPE` ayarlanmamış → QMK varsayılanı `sym_defer_g` (`builddefs/common_features.mk:684`), `keyboard.json` → `"debounce": 5`. Bu algoritma **herhangi bir tuş** değişince 5 ms bekleyip tüm matrisi öyle gönderiyor; basış ve bırakışa düz 5 ms ekliyor.

**Çözüm:** `keymaps/studio/rules.mk` içine `DEBOUNCE_TYPE = asym_eager_defer_pk` (basış anında, bırakış 5 ms ertelemeli – oyun klavyelerinin standart yaklaşımı) veya `sym_eager_pk` (ikisi de anında). Per-key RAM maliyeti 90 tuş için önemsiz. Debounce süresi olarak 5 ms korunabilir; eager modda bu süre gecikme değil, yalnızca sekme kilidi.

Game mode'u runtime toggle yapmak istiyorsanız: QMK debounce tipi derleme zamanı seçiliyor. İki yol var: (a) her zaman `asym_eager_defer_pk` kullanmak (yazı için de zararsız), (b) `DEBOUNCE_TYPE = custom` ile `debounce()` fonksiyonunu kendiniz yazıp game mode bayrağına göre eager/defer seçmek.

### 2.3 Ana döngüde LCD şerit çizimi

`graphics/display_app.c` → `app_display_task`: her 4 ms'de 8 satırlık bir RGB565 şerit render + SPI yazımı, yorumda belirtildiği gibi **~1 ms CPU+SPI**, main loop'u bloke ediyor. 50 ms'lik "typing wins" koruması var ama oyunda tuşlar sürekli basılı tutulduğu için (WASD) `last_matrix_activity` güncellenmiyor ve çizim devam ediyor → tuş işlemeye 0–1 ms jitter.

**Çözüm:** Game mode'da `display_set_paused(true)` veya sabit, bir kez çizilen "GAME" yüzü (band hash zaten değişmeyen bantları atlıyor; saat/halkalar gibi canlı veriyi kapatınca çizim doğal olarak durur). Kesinlikle animasyon/medya (`anim_active`) kapalı.

### 2.4 RGB efekt hesabı

`rgb_matrix_task` her döngüde 17 LED işliyor; `typing_heatmap` gibi efektler ek yük. Etkisi küçük (~100 µs) ama game mode'da `rgb_matrix_mode_noeeprom(SOLID_COLOR)` ya da tamamen kapatmak döngüyü kısaltır. Not: RGB kapalı olsa bile PWM kesmesi çalışmalı, çünkü tarama orada; `rgb_matrix_disable` LED verisini sıfırlar, timer durmaz – uygun.

### 2.5 Housekeeping

`housekeeping_task_kb` 10 Hz'e kısılmış; RTC I2C okuması, pil anketi (`A6 53`, 5 s'de bir), LED durumları. Etkisi ihmal edilebilir. RTC I2C'nin game mode'da atlanması isteğe bağlı mikro-iyileştirme.

### 2.6 2.4G dongle yolu (`ch582f_ajazz.c`)

- Rapor `bluetooth_send_keyboard` → `ch582_send_command(0xA1, 8 bayt)` → kuyruk; `ch582_tx_pump` aynı `keyboard_task` turunda (`bluetooth_task`) gönderiyor → ekstra döngü gecikmesi yok.
- UART 115200 baud, 10 baytlık A1 çerçevesi ≈ **0,9 ms** hat süresi. Modül her çerçeveye ACK veriyor; aynı anda tek çerçeve uçuşta, ACK gelmeden sıradaki gitmiyor (`CH582_TX_ACK_TIMEOUT_MS 10`). Hızlı basış+bırakış = 2 çerçeve ≈ 2 ms seri.
- Modül → dongle hava protokolü ve dongle'ın USB polling'i CH582F stok firmware'inde; buradan değiştirilemez. Satıcı 2.4G için 1000 Hz iddia ediyor.
- **Buradan kazanılacak çok şey yok.** Olası küçük iyileştirmeler: baud artırma modül firmware'i izin vermediği için yok; `CH582_ACK_FRAMES` ACK trafiği zaten küçük. 6KRO sınırı (boot report) oyun için yeterli.
- Dikkat: `is_module_connected` iken kuyruk doluysa `ch582_send_keyboard_report` 50 ms'ye kadar busy-wait yapıyor; oyun hızında kuyruk (24) dolmaz.

Pratik öneri: en düşük gecikme için oyunda **USB kablo**. 2.4G'de kazanım yine de firmware taraflı 2.1 + 2.2 iyileştirmelerinden gelecek (~8–10 ms düşüş), çünkü o kısım bağlantı türünden bağımsız.

### 2.7 USB

`USB_POLLING_INTERVAL_MS` bu QMK'da varsayılan 1 (`usb_descriptor.c:532`), NKRO açık. Değiştirecek bir şey yok.

---

## 3. Game mode kapsamı – öneri

### 3.1 Giriş / çıkış
- Keycode: `GAME_TOG` (`ak820pro.h` enum'una, `AK820PRO_SAFE_RANGE` öncesi) – Fn+G gibi. Fn katmanlarında `_______` olan bir yere.
- LCD menüsü: `app_menu.c` `items[]` tablosuna "Oyun" sayfası (`APP_PAGE_GAME`), içinde aç/kapat, SOCD seçimi, Win kilidi, RGB davranışı satırları (mevcut `APP_PAGE_DISPLAY` liste sayfası kalıbı kullanılabilir).
- Kalıcılık: `kb_config_t` içinde 3 bayt `_pad` boş; biri `game_flags` olur. `EECONFIG_KB_DATA_VERSION` artırılır.
- Ekranda küçük "GAME" rozeti (home face) ve toast.

### 3.2 Game mode açıkken yapılacaklar
1. Tarama: hızlı satır taraması (2.1 seçenek 2).
2. Debounce: eager (2.2).
3. LCD: duraklat / statik yüz; animasyon kapalı.
4. RGB: sabit renk veya kapalı (`*_noeeprom`, EEPROM yazma yok).
5. Win kilidi: `keymap_config.no_gui = true` (mevcut WinLock LED'i otomatik yanar).
6. İsteğe bağlı: Fn+Esc bootloader kombinasyonunu kilitle, Caps Lock'u devre dışı bırak (yanlışlıkla basmaya karşı).
7. SOCD / Snap Tap (aşağıda).
8. Uyku zamanlayıcısı: tuş değişimi olduğu sürece zaten uyumaz; sorun yok.

### 3.3 SOCD / Snap Tap (mekanikte yapılabilen "rapid trigger" muadili)
`process_record_kb` içinde A/D ve W/S çiftleri için "son basılan kazanır": D basılınca A basılıysa A'yı release et; D bırakılınca A hâlâ fiziksel basılıysa A'yı tekrar bas. Modlar: last-input, neutral, kapalı. Referans: getreuer `qmk-modules` SOCD Cleaner.
**Uyarı:** Valve CS2'de Snap Tap/SOCD kullanımını yasakladı (tespit edince kick). Varsayılanı kapalı yapın, kullanıcı açsın.

### 3.4 Rapid trigger hakkında net durum
Mekanik switch tek bir temas noktası veriyor; aktüasyon noktası ve geri çekilme mesafesi ölçülemez. Rapid trigger için AK820 **MAX HE** gibi manyetik switch'li model gerekir. Bu firmware'de yapılabilecek en yakın şey: eager debounce (basış anında) + hızlı tarama + SOCD.

---

## 4. Ölçüm planı (değişiklik öncesi/sonrası)
1. `DEBUG_MATRIX_SCAN_RATE` zaten açık: `qmk console` ile "matrix scan frequency" al. Satır ayrıştırma sonrası tam tur süresi için ISR'de ayrı bir sayaç (`full_pass_count`) eklemek daha anlamlı.
2. Uçtan uca: tek bir GPIO/LED'i basış anında değiştiren ölçüm yerine, host tarafında basit bir ölçüm aracı (ör. tuş → USB raporu zaman damgası) veya ikinci bir mikrodenetleyici ile tuş kısa devresi tetikleme. En azından "debounce 5 ms defer → eager" ve "8 ms → 1,4 ms tarama" teorik kazanımları kesin.
3. Ghosting/çift basış testi: hızlı tarama + eager debounce sonrası 10 dk yazı + oyun testi, `Fn` katmanı kombinasyonlarının (Fn+Q..R BT seçimi) kazara tetiklenmediğini doğrulama.

---

## 5. Uygulama sırası (önerilen)
1. `keymaps/studio/rules.mk`: `DEBOUNCE_TYPE = asym_eager_defer_pk` – tek satır, en büyük kazanım/risk oranı. Flash et, test et.
2. `sn32f2xx.c` yama (üst kaynağa `patches/` altında yeni bir diff): tuş satırını LED satırından ayıran `scan_row` sayacı. Flash, test, scan rate ölç.
3. `GAME_TOG` keycode + `kb_config` bayrağı + LCD menü sayfası; mode açıkken LCD pause, RGB sabit, Win lock, 2 satır/periyot tarama.
4. SOCD (varsayılan kapalı) + menüden seçim.
5. README/firmware notları: debounce ve tarama değişiklikleri hardware-validated olarak işaretlenene kadar "deneysel".

Dosya haritası:
- `firmware/overlay/keyboards/a_jazz/ak820pro/keymaps/studio/rules.mk` – debounce tipi
- `firmware/overlay/keyboards/a_jazz/ak820pro/ak820pro.c` / `ak820pro.h` – GAME_TOG, kb_config, Win lock, RGB/LCD ayarı
- `firmware/overlay/keyboards/a_jazz/ak820pro/app_menu/app_menu.{c,h}` – menü sayfası, rozet
- `firmware/overlay/keyboards/a_jazz/ak820pro/graphics/display_app.c` – pause/statik yüz
- üst kaynak `drivers/led/sn32f2xx.c` – tarama ayrıştırma (yeni patch dosyası `firmware/patches/matrix_fast_scan.diff` + `upstream.json` sırası)
