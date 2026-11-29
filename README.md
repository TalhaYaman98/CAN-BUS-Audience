# CAN ↔ USB Çevirici ve CAN Test Düğümleri

STM32F407 Discovery ile yapılmış bir **CAN → USB (SLCAN) çevirici** ve onu test etmek için iki adet **STM32F103C8T6 bluepill CAN düğümü**.
Amaç: CAN hattını bilgisayardan (Docklight) dinlemek ve hatta mesaj göndermek.

Her iki proje de `Grid_IO_Board` projesinin klasör yapısını, kod stilini ve **CAN parametrelerini birebir** kullanır.

---

## 1. Projeler

| Proje | Kart | Görev | Konum |
|---|---|---|---|
| `CAN_USB_F407` | STM32F407G-DISC1 | CAN hattını dinler, USB sanal COM port üzerinden PC'ye aktarır (SLCAN / Lawicel ASCII) | `Desktop\Calismalar\StmCalismalar\CAN_USB_F407` |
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
```

Uygulama kodu `Modules/Inc` ve `Modules/Src` altındadır. `main.c` sadece `Launch_Init()` ve `Launch_Handler()` çağırır.

---

## 2. CAN Parametreleri (Grid_IO_Board ile aynı)

| Parametre | Değer |
|---|---|
| Bit hızı | **500 kbit/s** |
| APB1 | 36 MHz (F103: 72 MHz / 2 — F407: 144 MHz / 4) |
| Prescaler / BS1 / BS2 / SJW | **4 / 15 tq / 2 tq / 2 tq** (toplam 18 tq) |
| Örnekleme noktası | %88,9 |
| ABOM, AutoRetransmission, TXFP | Açık |

> **Not:** F407 normalde 168 MHz'de çalışır (APB1 = 42 MHz) ama bu frekansta 18 tq ile 500 kbit/s tam bölünmez.
> Bu yüzden F407 **144 MHz**'de çalıştırılır: APB1 = 36 MHz olur, USB yine 48 MHz kalır (PLLM=4, PLLN=144, PLLP=2, PLLQ=6).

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
| `T1C80610203AABBCC` | Düğüm 1'e ping | `T1CD20061401AABBCC` |
| `T1C816202026400` | Düğüm 2 heartbeat periyodu = 100 ms | `T1C12026228141` |
| `T1C8261020101` | Düğüm 1 LED sürekli yanık (0=otomatik, 1=yanık, 2=sönük) | `T1C12026128241` |
| `T1C89610200` | Düğüm 1 bilgi sorgusu | `T1CD900618…` |

---

## 7. LED'ler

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

## 8. Yazılım Yükleme

CubeIDE'den normal şekilde derleyip yükleyebilirsin. Komut satırından:

```powershell
# Bağlı ST-Link'leri listele
D:\Stm32Programmer\bin\STM32_Programmer_CLI.exe -l st

# F407 (Discovery'nin kendi ST-Link'i)
D:\Stm32Programmer\bin\STM32_Programmer_CLI.exe -c port=SWD sn=066BFF575377524867043227 mode=UR -w <proje>\Debug\CAN_USB_F407.elf -v -rst

# Bluepill (ayrı ST-Link V2)
D:\Stm32Programmer\bin\STM32_Programmer_CLI.exe -c port=SWD sn=13330B049418303030303032 mode=UR -w <proje>\Debug\CAN_Node_F103.elf -v -rst
```

> İki ST-Link aynı anda takılıysa **mutlaka `sn=`** ver; yoksa yanlış karta yüklenebilir.
> Yüklemeden önce chip ID kontrolü: F407 = `0x413`, F103 = `0x410`.

ST-Link V2 → bluepill: `3.3V`, `GND`, `SWDIO (PA13)`, `SWCLK (PA14)`. BOOT0 jumper'ı 0'da olmalı.

---

## 9. Sorun Giderme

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

---

## 10. CubeMX ile Yeniden Kod Üretme

- Uygulama kodu `USER CODE` blokları ve `Modules/` klasöründe olduğu için yeniden üretimde kaybolmaz.
- `usbd_cdc_if.c` içindeki `Usb_RxPush()` çağrısı ve `line_coding` de `USER CODE` bloklarındadır.
- CubeMX'in yeniden ürettiği `.cproject`'te `Modules/Inc` include yolu ve `Modules` kaynak klasörü kaybolursa tekrar ekle:
  **Project → Properties → C/C++ General → Paths and Symbols** (Includes + Source Location).
