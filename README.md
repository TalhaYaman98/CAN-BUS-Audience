# CAN ↔ USB Çevirici, CAN Monitör ve CAN Test Düğümleri

- STM32F407 Discovery ile yapılmış bir **CAN → USB (SLCAN) çevirici**
- STM32F103C6T6 ile yapılmış, **OLED ekranlı ve otomatik hız tespitli CAN monitör** (CAN → UART → USB-TTL)
- Bunları test etmek için iki adet **STM32F103C8T6 bluepill CAN düğümü**

Amaç: CAN hattını bilgisayardan (Docklight) dinlemek, hatta mesaj göndermek ve bilinmeyen bir hattı yazılım değiştirmeden izleyebilmek.

Tüm projeler `Grid_IO_Board` projesinin klasör yapısını, kod stilini ve **CAN parametrelerini birebir** kullanır.

---

## 1. Projeler

| Proje | Kart | Görev | Konum |
|---|---|---|---|
| `CAN_USB_F407` | STM32F407G-DISC1 | CAN hattını dinler, USB sanal COM port üzerinden PC'ye aktarır (SLCAN / Lawicel ASCII) | `Desktop\Calismalar\StmCalismalar\CAN_USB_F407` |
| `CAN_Monitor_F103C6` | STM32F103C6T6 + SSD1306 OLED | Hattın hızını kendisi bulur, dinler; UART (SLCAN) ile PC'ye aktarır, OLED'de gösterir | `Desktop\Calismalar\StmCalismalar\CAN_Monitor_F103C6` |
| `CAN_Node_F103` | 2 × STM32F103C8T6 bluepill | Periyodik heartbeat / uptime yayınlar, PC'den komut alır | `Desktop\Calismalar\StmCalismalar\CAN_Node_F103` |

CubeIDE'de açmak için: **File → Import → Existing Projects into Workspace** → proje klasörünü seç.

### Modül ağaçları

```
CAN_USB_F407                              CAN_Node_F103
main.c                                    main.c
  └─ Launching   ana döngü, LED             └─ Launching   ana döngü, LED
       └─ Slcan  ASCII protokol                  └─ Can_Message  PGN / ACK / heartbeat
            ├─ Can_Bx   bxCAN donanımı                ├─ Can_Bx   bxCAN (Grid ile aynı dosya)
            └─ Usb_Cdc  USB tamponları                └─ Node_Id  PB0 jumper → adres

CAN_Monitor_F103C6
main.c
  └─ Launching            ana döngü, LED
       ├─ Slcan           ASCII protokol
       │    ├─ Can_Bx     bxCAN donanımı (hız başına tam zamanlama)
       │    ├─ Can_Auto   otomatik hız tespiti
       │    └─ Uart_Com   USART1 tamponları (PA9/PA10 → USB-TTL)
       └─ Display         OLED düzeni (başlık, hız, sayaçlar, frame günlüğü)
            └─ Ssd1306    128x64 sürücü
                 └─ Soft_I2c   PB10/PB11 bit-bang I2C
```

Uygulama kodu `Modules/Inc` ve `Modules/Src` altındadır. `main.c` sadece `Launch_Init()` ve `Launch_Handler()` çağırır.

---

## 2. CAN Parametreleri (Grid_IO_Board ile aynı)

| Parametre | Değer |
|---|---|
| Bit hızı | **500 kbit/s** |
| APB1 | 36 MHz (F103C8 / F103C6: 72 MHz / 2 — F407: 144 MHz / 4) |
| Prescaler / BS1 / BS2 / SJW | **4 / 15 tq / 2 tq / 2 tq** (toplam 18 tq) |
| Örnekleme noktası | %88,9 |
| ABOM, AutoRetransmission, TXFP | Açık |

> **Not:** F407 normalde 168 MHz'de çalışır (APB1 = 42 MHz) ama bu frekansta 18 tq ile 500 kbit/s tam bölünmez.
> Bu yüzden F407 **144 MHz**'de çalıştırılır: APB1 = 36 MHz olur, USB yine 48 MHz kalır (PLLM=4, PLLN=144, PLLP=2, PLLQ=6).
>
> CAN hızları **kbit/s** (saniyedeki bit) ile ifade edilir, kHz değil: 500 kbit/s'lik bir CAN sinyalinin
> en yüksek temel frekansı 250 kHz'dir.
>
> CAN Monitör açılışta varsayılan olarak bu değerlerle başlar, ama hızı hattan kendisi bulur (bkz. bölüm 7).

---

## 3. Donanım Bağlantısı

```
CAN_H ──┬──────────────┬──────────────┬──  120Ω
CAN_L ──┴──────────────┴──────────────┴──  120Ω   (hattın İKİ ucunda)
        │              │              │
   [Transceiver]  [Transceiver]  [Transceiver]
        │              │              │
   Bluepill-1     Bluepill-2     F407 Discovery
   PB8 = CAN_RX   PB8 = CAN_RX   PD0 = CAN1_RX
   PB9 = CAN_TX   PB9 = CAN_TX   PD1 = CAN1_TX
   PB0 = boş      PB0 = GND      micro-USB (CN5) → PC  = COM port
```

- Transceiver: **TJA1050 / MCP2551 → 5 V** ile beslenmeli. (SN65HVD230 → 3,3 V.) ST-Link V2 sadece 3,3 V verir; bluepill'i yalnızca ST-Link'ten beslerken 5 V'luk transceiver çalışmaz.
- Tüm kartların **GND'si ortak** olmalı.
- F407'de PA11/PA12 USB'ye ayrıldığı için CAN1 **PD0/PD1** üzerindedir.
- F407 Discovery'nin **iki** USB'si de takılı olmalı: mini-USB (ST-Link, programlama, COM3) + **micro-USB (çevirici, COM7)**.
- CAN Monitör (F103C6) bağlantısı bölüm 7.1'dedir; hatta F407 ile aynı şekilde bir transceiver üzerinden bağlanır.

### Düğüm seçimi (bluepill)

İki bluepill'e **aynı** yazılım yüklenir. Kimliği PB0 belirler, **sadece açılışta** okunur (değiştirdikten sonra RESET):

| PB0 | Düğüm | CAN adresi | Heartbeat periyodu | Açılışta LED |
|---|---|---|---|---|
| Boş (pull-up) | 1 | `0x61` | 500 ms | 1 kez yanıp söner |
| GND | 2 | `0x62` | 700 ms | 2 kez yanıp söner |

---

## 4. Docklight ile Kullanım

1. Docklight'ta **COM7**'yi seç (baud rate önemsiz), iletişimi başlat.
2. Komutları **HEX** olarak tanımla ki sondaki `0D` (CR) kesin gitsin:

| Sequence | HEX | Anlamı |
|---|---|---|
| S6 500k | `53 36 0D` | Bit hızı 500 kbit/s |
| L listen | `4C 0D` | Kanalı **dinleyici** (silent) modda aç — hatta hiç bit basmaz |
| O normal | `4F 0D` | Kanalı **normal** modda aç — dinler, gönderir, ACK verir |
| C close | `43 0D` | Kanalı kapat |
| F flags | `46 0D` | Hata bayraklarını oku |
| V | `56 0D` | Versiyon (`V0101`) |

3. Sırayla gönder: **C → S6 → L**. Mesajlar akmaya başlar.

> F407 her reset'te / USB yeniden takıldığında kanal **kapalı** başlar; her seferinde S6 + L (veya O) gönder.
> Docklight projesini **File → Save Project As** ile kaydet, sequence'lar kaybolmasın.

---

## 5. SLCAN Protokolü (F407)

Her komut `\r` (CR) ile biter. `\n` yok sayılır.

| Komut | Açıklama |
|---|---|
| `S0`…`S8` | Bit hızı (sadece kanal kapalıyken): S0=10k, S1=20k, S2=50k, S3=100k, S4=125k, S5=250k, **S6=500k**, S8=1M. S7 (800k) desteklenmez. |
| `O` / `L` / `C` | Normal aç / dinleyici aç / kapat |
| `tiiildd…` | Standart ID (3 hex) frame gönder |
| `Tiiiiiiiildd…` | Extended ID (8 hex) frame gönder |
| `riiil` / `Riiiiiiiil` | Remote frame gönder |
| `V` / `N` / `F` | Versiyon / seri no / durum bayrakları |

**Cevaplar:** `\r` = OK, `\a` (BEL) = hata, `z\r` / `Z\r` = frame kuyruğa alındı.
Dinleyici (L) modunda gönderim **yasaktır**, BEL döner.

**Gelen frame formatı:** `T` + 8 hex ID + DLC + veri + `\r` (boşluksuz).

**F bayrakları:** `0x01` RX taşması, `0x02` TX taşması, `0x04` error warning, `0x20` error passive, `0x80` bus-off. `F00` = sorun yok.

---

## 6. Düğüm Protokolü (Grid_IO_Board formatı)

29-bit extended ID, J1939 benzeri:

```
 [28:24] öncelik = 0x1C
 [23:16] PGN     (<0xC0 P2P, >=0xC0 broadcast)
 [15: 8] hedef   (P2P'de düğüm adresi, broadcast'te 0x00)
 [ 7: 0] kaynak  (gönderen adresi; PC = 0x02)
```

### Yayınlanan mesajlar

| PGN | Mesaj | Örnek ID (Düğüm 1) | Payload |
|---|---|---|---|
| `0xD0` | Heartbeat | `1CD00061` | [0] düğüm no, [1-4] sayaç (LSB first), [5] karşı düğümün son sayacı, [6-7] toplam alınan frame |
| `0xD1` | Uptime (2 s) | `1CD10061` | [0-3] saniye (LSB first) |
| `0xD2` | Ping cevabı | `1CD20061` | [0] düğüm no, [1..] gelen payload |
| `0xD9` | Bilgi cevabı | `1CD90061` | [0] düğüm no, [1] HW, [2] SW, [3-4] periyot ms, [5] LED modu, [6-7] uptime |
| `0x12` | ACK | `1C120261` | [0] komutun PGN'i, [1] sonuç (`41`=OK, `E2`=parametre hatası, `E4`=bilinmeyen komut) |

Heartbeat'teki **[5] alanı** iki düğümün birbirini gerçekten duyduğunu gösterir.

### PC'den gönderilebilecek komutlar (önce `C` → `O` ile normal modda aç)

| Docklight'a yaz | Anlamı | Beklenen cevap |
|---|---|---|
| `T1C8061023AABBCC` | Düğüm 1'e ping | `T1CD20061401AABBCC` |
| `T1C81620226400` | Düğüm 2 heartbeat periyodu = 100 ms | `T1C12026228141` |
| `T1C826102101` | Düğüm 1 LED sürekli yanık (0=otomatik, 1=yanık, 2=sönük) | `T1C12026128241` |
| `T1C8961020` | Düğüm 1 bilgi sorgusu | `T1CD900618…` |

---

## 7. CAN Monitör (STM32F103C6T6 + SSD1306)

PC'ye bağlı olmadan da kullanılabilen bağımsız bir hat dinleyici. Hattın **bit hızını kendisi bulur**,
gelen frame'leri **OLED'de gösterir** ve aynı anda **UART üzerinden SLCAN** formatında PC'ye gönderir.
Farklı hızdaki bir sisteme takıldığında yazılım güncellemesi gerekmez.

### 7.1 Bağlantı

| Sinyal | Pin | Not |
|---|---|---|
| CAN_RX / CAN_TX | **PB8 / PB9** | Remap; transceiver üzerinden hatta |
| UART TX / RX | **PA9 / PA10** | USART1, 115200 8N1 → USB-TTL çevirici → PC |
| OLED SCL / SDA | **PB10 / PB11** | SSD1306 128x64, adres 0x3C (bulunamazsa 0x3D denenir) |
| LED | PC13 | Aktif LOW |
| SWD | PA13 / PA14 | ST-Link |

USB-TTL: çeviricinin **TX → PA10**, **RX → PA9**, GND ortak.

> **Neden yazılımsal I2C?** STM32F103C6 (low-density) üzerinde yalnızca **I2C1** vardır: PB6/PB7 veya remap
> ile PB8/PB9. PB8/PB9 CAN'e ayrıldığı için OLED PB10/PB11'e bağlandı; bu pinler C6'da donanım I2C'si
> değildir. Ekran bu yüzden `Soft_I2c` modülüyle (bit-bang) sürülür ve sayfa sayfa (128 byte, ~4 ms)
> güncellenir; CAN ve UART pompaları beklemez.

### 7.2 Otomatik hız tespiti (`Can_Auto`)

Aday hızlar **silent (dinleyici) modda** sırayla denenir. Silent modda bxCAN hatta hiç bit basmaz
(ACK yok, hata frame'i yok); yanlış hız denenirken karşı sistem rahatsız edilmez.

| Durum | Karar |
|---|---|
| CRC'si geçerli **2 frame** geldi | Hız doğru → kilitlen |
| Frame gelmeden stuff / form / CRC hatası geldi | Hız yanlış → sıradaki |
| 1 saniye boyunca hiçbir şey yok | Hat sessiz → sıradaki |
| Kilitliyken **3 saniye** geçerli frame yok | Hat koptu / sistem değişti → yeniden tara |

**Tarama sırası:** 500 → 250 → 125 → 1000 → 100 → 50 → 83,3 → 800 → 20 → 33,3 → 10 kbit/s.
Yeniden taramada son bulunan hız ilk denenir (sadece RAM'de tutulur, **flash'a yazılmaz**; her açılışta
hız baştan taranır).

| Hız | Prescaler | BS1 | BS2 | SJW | Örnekleme |
|---|---|---|---|---|---|
| 10 / 20 / 33,3 / 50 / 83,3 / 100 / 125 / 250 / 500 / 1000 kbit/s | 200 / 100 / 60 / 40 / 24 / 20 / 16 / 8 / 4 / 2 | 15 | 2 | 2 | %88,9 |
| 800 kbit/s | 3 | 12 | 2 | 2 | %86,7 (15 tq) |

**Sınırlar:**
- Hatta trafik olmalı; sessiz hatta hız bulunamaz (tarama sürer).
- Hatta en az **iki aktif düğüm** olmalı. Monitör silent olduğu için ACK vermez; tek başına gönderen
  düğümün frame'leri ACK hatasıyla geçersiz sayılır.
- Sadece klasik CAN; CAN FD frame'leri hata olarak görünür.

### 7.3 OLED ekran

```
BARBAROS Robotic Lab.      ← başlık (Display.h: DISPLAY_TITLE)
Hiz:500 kbit/s (oto)       ← hız + kaynağı; tarama sırasında "Araniyor:250 kbit/s"
R:00123 T:00004 OK         ← sayaçlar + hata durumu
<1CD00061 0101000000       ┐
<1CD00062 0200010000       │ son 5 frame, en yenisi altta
>1C806102 AABBCC           │ '<' hattan alındı, '>' PC'den hatta gönderildi
<1CD10061 C0000000         │
<1CD00061 0101000000       ┘ hat sessizken bu satır: "Hat bekleniyor..." / "Hiz araniyor..." / "Kanal kapali"
```

| Alan | Anlamı |
|---|---|
| `(oto)` / `(L)` / `(O)` | Hız otomatik bulundu / PC'den elle açıldı, dinleyici / PC'den elle açıldı, normal |
| `R:` | Hattan alınan frame sayısı (99999'da durur) |
| `T:` | PC'den hatta gönderilen frame sayısı |
| `OK` / `WR` / `EP` / `BO` | Hata yok / error warning / error passive / bus-off |

Hat 2 s sessiz kalınca ekran **silinmez**: son frame'ler yerinde kalır, sadece en alt satır değişir.
Extended ID 8 hex, standart ID 3 hex gösterilir; satıra sığmayan veri kesilir (tam içerik UART'tan gider).

### 7.4 PC tarafı (UART / SLCAN)

- Protokol F407 çeviriciyle **aynı SLCAN**'dır (bölüm 5). Docklight'ta USB-TTL'nin COM portunu seç, **115200 8N1**.
- `CAN_USB_SLCAN.ptp` Docklight projesi aynen kullanılır; sadece Project Settings'ten COM portu değiştirilir.
- Açılışta kanal **otomatik** olarak silent modda açılır; S6 / L göndermek gerekmez.

| Komut | Fark |
|---|---|
| `A` | **Otomatik hız taramasını başlat** (standart dışı komut, HEX `41 0D`) |
| `S0`…`S8` | Elle hız seçimi; otomatik tarama durur. Bu projede **S7 = 800 kbit/s desteklenir** |
| `O` / `L` / `C` | Elle moda geçer (tarama durur). Önce `C` ile kapat, sonra `Sn` + `O`/`L` |
| `N` | `NF103` döner |

> 115200 baud ~11,5 kB/s taşır (en uzun SLCAN satırı 27 byte → ~400 frame/s). Daha yoğun hatlar için
> CubeMX'te baud yükseltilmeli (USB-TTL'nin desteklediği 460800 / 921600).

### 7.5 LED (PC13)

| Davranış | Anlamı |
|---|---|
| 1 Hz yanıp sönme | Kanal kapalı |
| Saniyede bir kısa yanma | Kanal açık, çalışıyor |
| Her frame'de kısa yanma | Hattan frame alınıyor |

### 7.6 Ayarlar

| Dosya | Tanım | Varsayılan |
|---|---|---|
| `Display.h` | `DISPLAY_TITLE` | `"BARBAROS Robotic Lab."` (en fazla 21 karakter) |
| `Display.h` | `DISPLAY_IDLE_TIMEOUT_MS` | 2000 ms — "Hat bekleniyor" gecikmesi |
| `Ssd1306.h` | `SSD1306_FLIP_180` | 1 — ekran ters monte; normal montajda 0 |
| `Can_Auto.h` | `CAN_AUTO_WINDOW_MS` | 1000 ms — bir adayda en uzun bekleme |
| `Can_Auto.h` | `CAN_AUTO_LOCK_FRAMES` | 2 — kilitlenmek için geçerli frame |
| `Can_Auto.h` | `CAN_AUTO_RELOCK_MS` | 3000 ms — frame gelmezse yeniden tarama |

Kaynak: 22 KB / 32 KB flash, ~5 KB / 10 KB RAM.

---

## 8. LED'ler

**F407 Discovery**

| LED | Anlamı |
|---|---|
| Yeşil | Çalışıyor — kanal kapalıyken yavaş, açıkken hızlı yanıp söner |
| Turuncu | Hattan frame alındı |
| Mavi | Hatta frame gönderildi |
| Kırmızı | Error passive veya bus-off |

**Bluepill (PC13)**

| Davranış | Anlamı |
|---|---|
| Açılışta 1 / 2 kez | Düğüm numarası |
| Her frame'de kısa yanma | Karşı düğüm duyuluyor |
| 1 Hz yavaş yanıp sönme | 2 s boyunca karşı düğüm duyulmadı (kapalı / hat sorunu) |

---

## 9. Yazılım Yükleme

CubeIDE'den normal şekilde derleyip yükleyebilirsin. Komut satırından:

```powershell
# Bağlı ST-Link'leri listele
D:\Stm32Programmer\bin\STM32_Programmer_CLI.exe -l st

# F407 (Discovery'nin kendi ST-Link'i)
D:\Stm32Programmer\bin\STM32_Programmer_CLI.exe -c port=SWD sn=066BFF575377524867043227 mode=UR -w <proje>\Debug\CAN_USB_F407.elf -v -rst

# Bluepill (ayrı ST-Link V2)
D:\Stm32Programmer\bin\STM32_Programmer_CLI.exe -c port=SWD sn=13330B049418303030303032 mode=UR -w <proje>\Debug\CAN_Node_F103.elf -v -rst

# CAN Monitör (aynı ST-Link V2)
D:\Stm32Programmer\bin\STM32_Programmer_CLI.exe -c port=SWD sn=13330B049418303030303032 mode=UR -w <proje>\Debug\CAN_Monitor_F103C6.elf -v -rst
```

> İki ST-Link aynı anda takılıysa **mutlaka `sn=`** ver; yoksa yanlış karta yüklenebilir.
> Yüklemeden önce chip ID kontrolü: F407 = `0x413`, F103C8 (bluepill) = `0x410`, **F103C6 (monitör) = `0x412`**.
> Bluepill ve monitör aynı ST-Link V2'yi kullandığı için chip ID, hangi kartın takılı olduğunu ayırt etmenin en güvenli yoludur.

ST-Link V2 → bluepill: `3.3V`, `GND`, `SWDIO (PA13)`, `SWCLK (PA14)`. BOOT0 jumper'ı 0'da olmalı.

---

## 10. Sorun Giderme

| Belirti | Sebep / Çözüm |
|---|---|
| Docklight ekranı boş, komutlara cevap yok | Komut sonunda **CR yok**. Sequence'ları HEX (`… 0D`) olarak tanımla. |
| COM7 Aygıt Yöneticisi'nde yok | Discovery'nin **micro-USB**'si takılı değil. (COM3 sadece ST-Link'tir.) |
| "General I/O error on COM7" | USB yeniden takıldı / kart resetlendi. Docklight'ta iletişimi **durdur → başlat**. |
| "COM7 erişim reddedildi" | Portu başka program tutuyor (ör. ikinci bir Docklight penceresi). Sadece bir program açık olsun. |
| Kanal açık ama frame yok, `F` → `F24` / `FA4` | Hatta geçerli trafik yok: transceiver beslemesi (5 V), CAN_H/CAN_L ters/kısa, 120 Ω, ortak GND kontrol et. |
| Bluepill LED'i 1 Hz yanıp sönüyor | Karşı düğümü duymuyor — karşı kart kapalı veya hat sorunu. |
| İki bluepill de 1 kez yanıp söndü | İkincinin PB0'ı GND'ye bağlı değil → ikisi de Düğüm 1. PB0'ı GND'ye bağla, RESET'e bas. |
| Tek düğüm hatta, gönderim takılı | CAN'de ACK verecek ikinci düğüm gerekir. F407 **L** modunda ACK vermez; tek düğümle test için F407'yi **O** modunda aç. |
| Monitör sürekli "Araniyor:" gösteriyor | Hatta trafik yok veya tek düğüm var (silent monitör ACK vermez). Transceiver beslemesi ve bağlantıyı kontrol et. |
| Monitör ekranı boş | OLED 0x3C / 0x3D'de cevap vermiyor: PB10 = SCL, PB11 = SDA ve 3,3 V beslemeyi kontrol et. |
| Monitör yazıları ters | `Ssd1306.h` → `SSD1306_FLIP_180` değerini değiştir. |
| USB-TTL'de veri yok | TX/RX çaprazlanmalı (çevirici TX → PA10, RX → PA9), baud 115200. |

---

## 11. CubeMX ile Yeniden Kod Üretme

- Uygulama kodu `USER CODE` blokları ve `Modules/` klasöründe olduğu için yeniden üretimde kaybolmaz.
- `usbd_cdc_if.c` içindeki `Usb_RxPush()` çağrısı ve `line_coding` de `USER CODE` bloklarındadır.
- CubeMX'in yeniden ürettiği `.cproject`'te `Modules/Inc` include yolu ve `Modules` kaynak klasörü kaybolursa tekrar ekle:
  **Project → Properties → C/C++ General → Paths and Symbols** (Includes + Source Location).
- CubeMX komut satırından (headless) çalıştırıldığında `.cproject`'e **yinelenen Debug/Release yapılandırmaları**
  ekleyebilir; yenilerinde `Modules` yolları olmaz ve derleme `Launching.h: No such file` hatası verir.
  Fazla `<cconfiguration>` bloklarını silip ilk Debug + Release'i bırakmak yeterlidir.
- CAN_Node_F103'ün hızını değiştirirken CubeMX'teki **Prescaler** ile `Can_Bx.h` içindeki `CAN_EXP_PRESCALER`
  birlikte değiştirilmelidir (ör. 16 → 125 kbit/s).
