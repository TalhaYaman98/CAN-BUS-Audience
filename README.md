# CAN-BUS Audience

CAN hattını bilgisayardan dinlemek ve hatta mesaj göndermek için üç STM32 projesi:

| Proje | Kart | Görev |
|---|---|---|
| `CAN_USB_F407` | STM32F407G-DISC1 | CAN → USB sanal COM port çevirici (SLCAN) |
| `CAN_Monitor_F103C6` | STM32F103C6T6 + SSD1306 OLED | Hızı kendisi bulan, OLED ekranlı CAN monitör; UART (SLCAN) ile PC'ye aktarır |
| `CAN_Node_F103` | 2 × STM32F103C8T6 (bluepill) | Test düğümleri: periyodik mesaj yayınlar, PC'den komut alır |

Projeler STM32CubeIDE ile açılır (**File → Import → Existing Projects into Workspace**).
Uygulama kodu her projede `Modules/Inc` ve `Modules/Src` altındadır; `main.c` sadece `Launch_Init()` ve `Launch_Handler()` çağırır.

```
CAN_USB_F407                     CAN_Node_F103
  └─ Launching                     └─ Launching
       └─ Slcan                         └─ Can_Message   PGN / ACK / heartbeat
            ├─ Can_Bx                        ├─ Can_Bx
            └─ Usb_Cdc                       └─ Node_Id   PB0 jumper → adres

CAN_Monitor_F103C6
  └─ Launching
       ├─ Slcan
       │    ├─ Can_Bx
       │    ├─ Can_Auto      otomatik hız tespiti
       │    └─ Uart_Com      USART1 (PA9/PA10 → USB-TTL)
       └─ Display            OLED düzeni
            └─ Ssd1306
                 └─ Soft_I2c PB10/PB11 bit-bang I2C
```

---

## 1. CAN Parametreleri

| Parametre | Değer |
|---|---|
| Bit hızı | **500 kbit/s** |
| APB1 | 36 MHz (F103: 72 MHz / 2 — F407: 144 MHz / 4) |
| Prescaler / BS1 / BS2 / SJW | 4 / 15 tq / 2 tq / 2 tq (toplam 18 tq) |
| Örnekleme noktası | %88,9 |
| ABOM, AutoRetransmission, TXFP | Açık |

- F407 bu yüzden **144 MHz**'de çalışır: 168 MHz'de APB1 = 42 MHz olur ve 18 tq ile 500 kbit/s tam bölünmez.
  144 MHz'de APB1 = 36 MHz, USB yine 48 MHz'dir (PLLM=4, PLLN=144, PLLP=2, PLLQ=6).
- CAN hızı **kbit/s** ile ifade edilir, kHz değil.
- CAN Monitör hızı hattan kendisi bulur (bölüm 5.2).

---

## 2. Donanım Bağlantısı

```
CAN_H ──┬─────────────┬─────────────┬─────────────┬──  120Ω
CAN_L ──┴─────────────┴─────────────┴─────────────┴──  120Ω   (hattın iki ucunda)
        │             │             │             │
   [Transceiver] [Transceiver] [Transceiver] [Transceiver]
        │             │             │             │
    Düğüm 1       Düğüm 2        F407          Monitör
    PB8 RX        PB8 RX         PD0 RX        PB8 RX
    PB9 TX        PB9 TX         PD1 TX        PB9 TX
    PB0 boş       PB0 GND        micro-USB     PA9/PA10 → USB-TTL
```

- Transceiver beslemesi: TJA1050 / MCP2551 → **5 V**, SN65HVD230 → 3,3 V. Tüm kartların GND'si ortak.
- Her kartta **CAN_TX ile 3,3 V arasına 10 kΩ pull-up** önerilir. MCU resetteyken veya programlanırken TX pini
  boşta kalır; pull-up yoksa transceiver hattı dominant'ta kilitleyebilir ve diğer düğümler haberleşemez.
- Transceiver'ın mod pini (S / Rs / RS) boşta bırakılmamalı, GND'ye bağlanmalı.
- F407'de PA11/PA12 USB'ye ayrıldığı için CAN1 **PD0/PD1** üzerindedir. Discovery'nin **micro-USB** portu
  çevirinin COM portudur; mini-USB sadece programlama (ST-Link) içindir.

---

## 3. SLCAN Protokolü (F407 ve Monitör)

Her komut `\r` (CR) ile biter, `\n` yok sayılır. Terminal programında komutları **HEX** tanımlamak
(`… 0D`) CR'nin kesin gitmesini sağlar.

| Komut | HEX | Açıklama |
|---|---|---|
| `S0`…`S8` | `53 3x 0D` | Bit hızı (kanal kapalıyken): 10 / 20 / 50 / 100 / 125 / 250 / **500** / 800 / 1000 kbit/s |
| `O` | `4F 0D` | Kanalı normal modda aç (dinler, gönderir, ACK verir) |
| `L` | `4C 0D` | Kanalı dinleyici (silent) modda aç — hatta hiç bit basmaz |
| `C` | `43 0D` | Kanalı kapat |
| `tiiildd…` | | Standart ID (3 hex) frame gönder |
| `Tiiiiiiiildd…` | | Extended ID (8 hex) frame gönder |
| `riiil` / `Riiiiiiiil` | | Remote frame gönder |
| `V` / `N` / `F` | `56 0D` / `4E 0D` / `46 0D` | Versiyon / seri no / durum bayrakları |
| `A` | `41 0D` | **Sadece monitör:** otomatik hız taramasını başlat |

- **Cevaplar:** `\r` = OK, `\a` (BEL) = hata, `z\r` / `Z\r` = frame kuyruğa alındı. Silent modda gönderim BEL döner.
- **Gelen frame:** `T` + 8 hex ID + DLC + veri + `\r` (standart ID'de `t` + 3 hex).
- **F bayrakları:** `0x01` RX taşması, `0x02` TX taşması, `0x04` error warning, `0x20` error passive, `0x80` bus-off. `F00` = sorun yok.
- 800 kbit/s (`S7`) sadece monitörde desteklenir.

---

## 4. CAN_USB_F407 — USB Çevirici

1. Discovery'nin micro-USB portunun COM portunu terminal programında aç (baud önemsiz).
2. Sırayla gönder: **C → S6 → L** (dinlemek için) veya **C → S6 → O** (göndermek için).

Kanal her reset'te veya USB yeniden takıldığında **kapalı** başlar.

| LED | Anlamı |
|---|---|
| Yeşil | Çalışıyor — kanal kapalıyken yavaş, açıkken hızlı yanıp söner |
| Turuncu | Hattan frame alındı |
| Mavi | Hatta frame gönderildi |
| Kırmızı | Error passive veya bus-off |

---

## 5. CAN_Monitor_F103C6 — OLED Ekranlı Monitör

PC'ye bağlı olmadan da çalışan hat dinleyici. Hattın **bit hızını kendisi bulur**, frame'leri **OLED'de
gösterir** ve aynı anda **UART üzerinden SLCAN** formatında PC'ye gönderir. Farklı hızdaki bir sisteme
takıldığında yazılım değişikliği gerekmez.

### 5.1 Bağlantı

| Sinyal | Pin | Not |
|---|---|---|
| CAN_RX / CAN_TX | PB8 / PB9 | Remap |
| UART TX / RX | PA9 / PA10 | USART1, **115200 8N1** → USB-TTL (çevirici TX → PA10, RX → PA9) |
| OLED SCL / SDA | PB10 / PB11 | SSD1306 128x64, adres 0x3C (bulunamazsa 0x3D) |
| LED | PC13 | Aktif LOW |

STM32F103C6'da yalnızca I2C1 vardır (PB6/PB7 veya PB8/PB9). PB8/PB9 CAN'e ayrıldığı için OLED,
PB10/PB11 üzerinden **yazılımsal I2C** ile sürülür ve sayfa sayfa güncellenir; CAN ve UART beklemez.

### 5.2 Otomatik hız tespiti

Aday hızlar **silent modda** sırayla denenir; yanlış hız denenirken hatta hiç bit basılmaz.

| Durum | Karar |
|---|---|
| CRC'si geçerli 2 frame geldi | Hız doğru → kilitlen |
| Frame gelmeden stuff / form / CRC hatası | Hız yanlış → sıradaki |
| 1 s boyunca hiçbir şey yok | Hat sessiz → sıradaki |
| Kilitliyken 3 s geçerli frame yok | Hat koptu / sistem değişti → yeniden tara |

- **Tarama sırası:** 500 → 250 → 125 → 1000 → 100 → 50 → 83,3 → 800 → 20 → 33,3 → 10 kbit/s.
  Yeniden taramada son bulunan hız ilk denenir. Hız kalıcı olarak saklanmaz; her açılışta yeniden bulunur.
- **Kilitlendikten sonra monitör ACK verir** (normal mod). Böylece hatta tek düğüm kalsa bile o düğüm
  çalışmaya devam eder. Hatta hiç bit basılmaması istenirse `Can_Auto.h` → `CAN_AUTO_ACK_WHEN_LOCKED = 0`.
- Hatta trafik olmalıdır; sessiz hatta tarama sürer. Sadece klasik CAN desteklenir (CAN FD hata olarak görünür).

| Hız (kbit/s) | Prescaler | BS1 | BS2 | SJW | Örnekleme |
|---|---|---|---|---|---|
| 10 / 20 / 33,3 / 50 / 83,3 / 100 / 125 / 250 / 500 / 1000 | 200 / 100 / 60 / 40 / 24 / 20 / 16 / 8 / 4 / 2 | 15 | 2 | 2 | %88,9 |
| 800 | 3 | 12 | 2 | 2 | %86,7 |

### 5.3 Ekran

```
BARBAROS Robotic Lab.
Hiz:500 kbit/s (oto)       ← tarama sırasında: "Araniyor:250 kbit/s"
R:00123 T:00004 OK
<1CD00061 0101000000       ┐
<1CD00062 0200010000       │ son 5 frame, en yenisi altta
>1C806102 AABBCC           │ '<' hattan alındı, '>' PC'den hatta gönderildi
<1CD10061 C0000000         │
<1CD00061 0101000000       ┘ hat sessizken: "Hat bekleniyor..." / "Hiz araniyor..." / "Kanal kapali"
```

| Alan | Anlamı |
|---|---|
| `(oto)` / `(L)` / `(O)` | Hız otomatik bulundu / PC'den elle açıldı (dinleyici / normal) |
| `R:` / `T:` | Hattan alınan / PC'den hatta gönderilen frame sayısı (99999'da durur) |
| `OK` / `WR` / `EP` / `BO` | Hata yok / error warning / error passive / bus-off |

Hat sessizleşince ekran silinmez; son frame'ler kalır, sadece en alt satır değişir.

### 5.4 PC tarafı

Protokol bölüm 3'teki SLCAN'dır. Kanal açılışta otomatik açıldığı için `S6` / `L` göndermek gerekmez.
`C`, `Sn`, `O`, `L` elle moda geçirir (tarama durur); `A` otomatik taramaya döner.

115200 baud saniyede ~400 frame taşır; daha yoğun hatlarda UART hızı yükseltilmelidir.
UART yetişemezse satırlar düşürülür, ekran ve tarama çalışmaya devam eder.

### 5.5 LED (PC13)

| Davranış | Anlamı |
|---|---|
| 1 Hz yanıp sönme | Kanal kapalı |
| Saniyede bir kısa yanma | Kanal açık |
| Her frame'de kısa yanma | Hattan frame alınıyor |

### 5.6 Ayarlar

| Dosya | Tanım | Varsayılan |
|---|---|---|
| `Display.h` | `DISPLAY_TITLE` | `"BARBAROS Robotic Lab."` (en fazla 21 karakter) |
| `Display.h` | `DISPLAY_IDLE_TIMEOUT_MS` | 2000 ms |
| `Ssd1306.h` | `SSD1306_FLIP_180` | 1 (ekran ters monte; normal montajda 0) |
| `Can_Auto.h` | `CAN_AUTO_ACK_WHEN_LOCKED` | 1 |
| `Can_Auto.h` | `CAN_AUTO_WINDOW_MS` | 1000 ms |
| `Can_Auto.h` | `CAN_AUTO_LOCK_FRAMES` | 2 |
| `Can_Auto.h` | `CAN_AUTO_RELOCK_MS` | 3000 ms |

---

## 6. CAN_Node_F103 — Test Düğümleri

İki bluepill'e **aynı** yazılım yüklenir; kimliği PB0 belirler (açılışta okunur, değiştirdikten sonra RESET):

| PB0 | Düğüm | Adres | Heartbeat periyodu | Açılışta LED |
|---|---|---|---|---|
| Boş (pull-up) | 1 | `0x61` | 500 ms | 1 kez yanıp söner |
| GND | 2 | `0x62` | 700 ms | 2 kez yanıp söner |

Hızı değiştirirken CubeMX'teki **Prescaler** ile `Can_Bx.h` içindeki `CAN_EXP_PRESCALER` birlikte
değiştirilmelidir (ör. 16 → 125 kbit/s).

### 6.1 ID yapısı (29-bit, J1939 benzeri)

```
 [28:24] öncelik = 0x1C
 [23:16] PGN     (<0xC0 P2P, >=0xC0 broadcast)
 [15: 8] hedef   (P2P'de düğüm adresi, broadcast'te 0x00)
 [ 7: 0] kaynak  (gönderen adresi; PC = 0x02)
```

### 6.2 Yayınlanan mesajlar

Her mesaj **en fazla 5 byte**'tır ve monitörün OLED satırına tam sığar. Her byte tek bir anlam taşır;
çok byte'lı değerler **MSB önce** gönderilir (hex'e bakınca sayı doğrudan okunur).

| PGN | Mesaj | Periyot | Byte | Payload |
|---|---|---|---|---|
| `0xD0` | Heartbeat | 500 / 700 ms | 4 | `[0]` düğüm no · `[1]` sayaç (00..FF) · `[2]` karşı düğümün son sayacı · `[3]` durum bayrakları |
| `0xD1` | Uptime | 2 s | 2 | `[0-1]` çalışma süresi, saniye (FFFF'de durur) |
| `0xD2` | Ping cevabı | ping ile | 1..5 | `[0]` düğüm no · `[1..4]` ping ile gelen veri aynen |
| `0xD9` | Bilgi | sorgu ile | 5 | `[0]` düğüm no · `[1]` HW · `[2]` SW · `[3]` periyot ×10 ms · `[4]` LED modu |
| `0x12` | ACK | komut ile | 2 | `[0]` komutun PGN'i · `[1]` sonuç: `41` OK, `E2` parametre hatası, `E4` bilinmeyen komut |

**Heartbeat durum bayrakları (`[3]`):**

| Bit | Değer | Anlamı |
|---|---|---|
| 0 | `01` | Karşı düğüm son 2 s içinde duyuldu |
| 1 | `02` | LED PC'den elle ayarlandı |
| 2 | `04` | CAN hata uyarısı (TEC veya REC ≥ 96) |
| 3 | `08` | Bus-off |

**Örnek okuma** (monitör ekranı):

```
<1CD00061 012A2901    Düğüm 1 · sayaç 2A · Düğüm 2'den son duyduğu sayaç 29 · karşı düğüm duyuluyor
<1CD00062 022A2A01    Düğüm 2 · sayaç 2A · Düğüm 1'den son duyduğu sayaç 2A · karşı düğüm duyuluyor
<1CD10061 0123        Düğüm 1 · 0x0123 = 291 saniyedir çalışıyor
<1CD90061 0101023200  Düğüm 1 · HW 01 · SW 02 · periyot 0x32 = 50 × 10 ms = 500 ms · LED otomatik
```

Bir düğümün `[1]` sayacı ile karşı düğümün `[2]` alanı birbirini izliyorsa iki düğüm birbirini duyuyor demektir.

### 6.3 PC'den komutlar (kanal normal modda: `C` → `S6` → `O`)

| PGN | Komut | Payload |
|---|---|---|
| `0x80` | Ping | 0..4 byte, aynen geri gelir |
| `0x81` | Heartbeat periyodu | `[0]` 10 ms birim, `05`..`FF` (50..2550 ms) |
| `0x82` | LED modu | `[0]` `00` otomatik, `01` yanık, `02` sönük |
| `0x89` | Bilgi sorgusu | yok |

| Gönder | Anlamı | Cevap |
|---|---|---|
| `T1C8061023AABBCC` | Düğüm 1'e ping | `T1CD20061401AABBCC` |
| `T1C81620210A` | Düğüm 2 heartbeat periyodu = 0x0A × 10 = 100 ms | `T1C12026228141` |
| `T1C816202146` | Düğüm 2 heartbeat periyodu = 0x46 × 10 = 700 ms | `T1C12026228141` |
| `T1C826102101` | Düğüm 1 LED sürekli yanık | `T1C12026128241` |
| `T1C826102100` | Düğüm 1 LED otomatik | `T1C12026128241` |
| `T1C8961020` | Düğüm 1 bilgi sorgusu | `T1CD9006150101023200` |

### 6.4 LED (PC13)

| Davranış | Anlamı |
|---|---|
| Açılışta 1 / 2 kez | Düğüm numarası |
| Her frame'de kısa yanma | Karşı düğüm duyuluyor |
| 1 Hz yanıp sönme | 2 s boyunca karşı düğüm duyulmadı |

---

## 7. Docklight Projesi

`Docklight/CAN_USB_SLCAN.ptp` — tüm komutlar hazır sequence olarak tanımlıdır (HEX, sonunda `0D`).
Docklight'ta **File → Open Project** ile açın, **Tools → Project Settings**'ten COM portu seçin:

| Cihaz | COM port | Baud |
|---|---|---|
| CAN_USB_F407 | Discovery micro-USB'nin sanal COM portu | önemsiz |
| CAN_Monitor_F103C6 | USB-TTL çeviricinin COM portu | **115200 8N1** |

Gelen frame'leri okumak için iletişim penceresinde **ASCII** görünümünü seçin.

| # | Sequence | Gönderilen | Not |
|---|---|---|---|
| 0 | C kapat | `C` | |
| 1 | S6 500k | `S6` | |
| 2 | L dinle | `L` | |
| 3 | O normal | `O` | Düğümlere komut göndermek için gerekli |
| 4 | F durum | `F` | |
| 5 | V versiyon | `V` | |
| 6 | D1 ping | `T1C8061023AABBCC` | |
| 7 | D2 ping | `T1C8062023AABBCC` | |
| 8 | D2 periyot 100ms | `T1C81620210A` | |
| 9 | D2 periyot 700ms | `T1C816202146` | Varsayılana dönüş |
| 10 | D1 LED yanik | `T1C826102101` | |
| 11 | D1 LED otomatik | `T1C826102100` | |
| 12 | D1 bilgi | `T1C8961020` | |
| 13 | D2 bilgi | `T1C8962020` | |
| 14 | A oto tarama | `A` | Sadece monitör |
| 15 | N seri no | `N` | |
| 16 | D1 periyot 500ms | `T1C816102132` | Varsayılana dönüş |
| 17 | D2 LED yanik | `T1C826202101` | |
| 18 | D2 LED otomatik | `T1C826202100` | |

**Tipik kullanım:**
- F407 ile dinleme: `C` → `S6` → `L`
- F407 ile komut gönderme: `C` → `S6` → `O` → komut sequence'ı
- Monitör: açılışta kendisi dinlemeye başlar; komut göndermek için `C` → `S6` → `O`, sonra otomatik moda dönmek için `A`

> Docklight'ın değerlendirme (Eval) sürümü projeyi **kaydedemez**, ama hazır `.ptp` dosyasını açabilir.

### 7.1 Gelen satırları okuma

Her satır hattan yakalanmış bir CAN frame'idir:

```
T  1CD00061  4  01 D5 73 01  <CR>
│  │         │  └────────── veri (DLC kadar byte)
│  │         └──────────── DLC: veri uzunluğu
│  └────────────────────── 29-bit ID: 1C öncelik · D0 PGN · 00 hedef · 61 kaynak
└───────────────────────── T = extended ID'li data frame (standart ID'de t + 3 hex)
```

| ID | Anlamı |
|---|---|
| `1CD00061` / `1CD00062` | Heartbeat — Düğüm 1 / Düğüm 2 |
| `1CD10061` / `1CD10062` | Uptime — Düğüm 1 / Düğüm 2 |

**Örnek akış** (iki düğüm hatta, 500 kbit/s):

```
T1CD0006240273D401
T1CD00061401D57301
T1CD00061401D67301
T1CD0006240274D601
T1CD00061401D77401
T1CD0006240275D701
T1CD00061401D87501
T1CD100612026C
T1CD100622026C
```

| Satır | Düğüm | Mesaj | Çözüm |
|---|---|---|---|
| `T1CD00062 4 02 73 D4 01` | 2 | Heartbeat | sayaç `73` (115) · Düğüm 1'den son duyduğu `D4` (212) · durum `01` |
| `T1CD00061 4 01 D5 73 01` | 1 | Heartbeat | sayaç `D5` (213) · Düğüm 2'den son duyduğu `73` (115) · durum `01` |
| `T1CD00061 4 01 D6 73 01` | 1 | Heartbeat | sayaç `D6` (214) · Düğüm 2'den son duyduğu `73` |
| `T1CD00062 4 02 74 D6 01` | 2 | Heartbeat | sayaç `74` (116) · Düğüm 1'den son duyduğu `D6` |
| `T1CD00061 4 01 D7 74 01` | 1 | Heartbeat | sayaç `D7` (215) · Düğüm 2'den son duyduğu `74` |
| `T1CD10061 2 026C` | 1 | Uptime | `0x026C` = 620 s |
| `T1CD10062 2 026C` | 2 | Uptime | `0x026C` = 620 s |

**Bu akıştan okunanlar:**

- **Düğümler birbirini duyuyor:** Düğüm 1 `D6` gönderir, Düğüm 2'nin sonraki heartbeat'inde "son duyduğu" alanı `D6` olur; ters yönde `74` → `74`. Durum byte'ı `01` (karşı düğüm duyuluyor, hata yok).
- **Frame kaybı yok:** sayaçlar atlamadan artar (`D5 → D6 → D7 …`, `73 → 74 → 75 …`); `FF`'ten sonra `00`'a döner.
- **Periyotlar doğru:** aynı sürede Düğüm 1'in sayacı ~1,4 kat fazla artar (700 ms / 500 ms). Düğüm 1 daha sık
  konuştuğu için arka arkaya iki mesajında "son duyduğu" değer aynı kalabilir (`D5 73`, `D6 73`).
- **Uptime** 2 s'de bir gelir ve 2 artar (`026C → 026E → 0270`). İki düğümün değeri aynıysa kartlar aynı anda enerjilenmiştir.
- Durum byte'ında `04` (CAN hata uyarısı) veya `08` (bus-off) görülürse hatta sorun vardır (bölüm 9).

---

## 8. Yazılım Yükleme

CubeIDE'den ya da STM32CubeProgrammer CLI ile:

```powershell
STM32_Programmer_CLI -l st                                              # bağlı ST-Link'ler
STM32_Programmer_CLI -c port=SWD sn=<ST-Link SN> mode=UR -w <proje>.elf -v -rst
```

Birden fazla ST-Link takılıysa `sn=` ile seçin. Chip ID'ler kartı ayırt etmek için kullanılabilir:
F407 = `0x413`, F103C8 = `0x410`, F103C6 = `0x412`.

---

## 9. Sorun Giderme

| Belirti | Sebep / Çözüm |
|---|---|
| Komutlara cevap yok | Komut sonunda CR yok; komutları HEX (`… 0D`) olarak gönderin (hazır Docklight projesi bölüm 7'de). |
| F407'nin COM portu görünmüyor | Discovery'nin micro-USB'si takılı değil (mini-USB sadece ST-Link'tir). |
| Kart resetlenince COM portta I/O hatası | Terminal programında bağlantıyı kapatıp yeniden açın. |
| Kanal açık ama frame yok, `F` → `F24` / `FA4` | Hatta geçerli trafik yok: transceiver beslemesi, CAN_H/CAN_L, 120 Ω, ortak GND. |
| Bir kart resetteyken diğerleri haberleşemiyor | O kartın CAN_TX pini boşta, hat dominant'ta kilitleniyor: CAN_TX – 3,3 V arası 10 kΩ pull-up. |
| Düğüm LED'i 1 Hz yanıp sönüyor | Karşı düğümü duymuyor: karşı kart kapalı veya hat sorunu. |
| İki düğüm de 1 kez yanıp söndü | İkincinin PB0'ı GND'de değil; bağlayıp RESET'e basın. |
| Tek düğüm hatta, gönderim takılı | ACK verecek ikinci bir düğüm gerekir (F407 `L` modunda ACK vermez; `O` modunda verir). |
| Monitör sürekli "Araniyor:" | Hatta trafik yok; bağlantıyı ve transceiver beslemesini kontrol edin. |
| Monitör ekranı boş | OLED cevap vermiyor: PB10 = SCL, PB11 = SDA, 3,3 V besleme. |
| Monitör yazıları ters | `Ssd1306.h` → `SSD1306_FLIP_180`. |
| USB-TTL'de veri yok | TX/RX çaprazlanmalı (çevirici TX → PA10, RX → PA9), 115200 baud. |
