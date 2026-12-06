/*
 *  Display.h
 *  OLED ekran düzeni  --  durum satırları + kayan frame günlüğü
 *
 *  Ekran yerleşimi (21 karakter x 8 satır):
 *
 *      0 |BARBAROS Robotic Lab.|   başlık (DISPLAY_TITLE)
 *      1 | Hiz:500 kbit/s (oto) |   hız + kaynağı (oto / L / O) veya "Araniyor:250 kbit/s"
 *      2 | R:00123 T:00004 OK   |   R = hattan alınan, T = PC'den hatta gönderilen frame,
 *        |                      |   hata durumu: OK / WR / EP / BO
 *      3 | <1CD00061 0101000000 |   ┐
 *      4 | <1CD00062 0200010000 |   │  son DISPLAY_LOG_LINES frame
 *      5 | >1C806102 AABBCC     |   │  '<' = hattan alındı, '>' = PC'den hatta gönderildi
 *      6 | <123 DEADBEEF0102    |   │  en yenisi en altta
 *      7 | ...                  |   ┘
 *
 *  Hat DISPLAY_IDLE_TIMEOUT_MS boyunca sessiz kalırsa günlük SİLİNMEZ:
 *  son 4 frame yerinde kalır, 7. satıra "Hat bekleniyor..." (tarama sürüyorsa
 *  "Hiz araniyor...", kanal kapalıysa "Kanal kapali") yazılır.
 *  İlk yeni frame'de günlük normal akışına döner.
 *
 *  Extended ID 8 hex, standart ID 3 hex. Satıra sığmayan veri kesilir;
 *  tam içerik her zaman UART'tan (SLCAN) PC'ye gider.
 */

#ifndef DISPLAY_H_
#define DISPLAY_H_

#include "main.h"
#include "Can_Bx.h"

#define DISPLAY_TITLE           "BARBAROS Robotic Lab."     // 0. satır (en fazla 21 karakter; bu tam 21)

#define DISPLAY_STATUS_LINES    3U              // Üstteki durum satırları (başlık, hız, sayaçlar)
#define DISPLAY_LOG_LINES       5U              // Frame günlüğü satırları
#define DISPLAY_LINE_LEN        22U             // 21 karakter + '\0'
#define DISPLAY_PERIOD_MS       100U            // Durum + günlük yenileme periyodu
#define DISPLAY_IDLE_TIMEOUT_MS 2000U           // Bu süre frame gelmezse son satıra "Hat bekleniyor" yazılır
#define DISPLAY_IDLE_LINE       7U              // "Hat bekleniyor" / "Kanal kapali" satırı (en alt)

typedef enum{
    DISPLAY_DIR_RX = 0,                         // Hattan alındı
    DISPLAY_DIR_TX,                             // PC'den hatta gönderildi
} display_dir_e;

void Display_Init(void);                        // OLED'i başlat, açılış ekranı
void Display_LogFrame(const can_frame_t *f, display_dir_e dir);   // Günlüğe ekle (main loop)
void Display_Task(void);                        // Periyodik çizim + sayfa gönderimi

#endif /* DISPLAY_H_ */
