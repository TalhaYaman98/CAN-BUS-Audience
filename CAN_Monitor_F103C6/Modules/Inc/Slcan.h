/*
 *  Slcan.h
 *  SLCAN (Lawicel ASCII) protokol katmanı  --  PC <-> CAN köprüsü
 *
 *  Katman sınırı:
 *      Can_Bx.c   -> donanım  (mailbox, FIFO, filtre, timing)
 *      Uart_Com.c -> USART1 tamponları (USB-TTL çevirici üzerinden PC)
 *      Display.c  -> SSD1306 ekranında frame günlüğü
 *      Slcan.c    -> komut ayrıştırma, frame <-> ASCII dönüşümü
 *
 *  Açılışta hız Can_Auto ile otomatik bulunur ve kanal silent modda dinler:
 *  PC bağlı olmasa da ekran hattı gösterir. PC'den 'C' ile kapatılıp elle
 *  başka hız / modda açılabilir; 'A' ile otomatik taramaya dönülür.
 *
 *  --- Komutlar (her biri '\r' ile biter, '\n' yok sayılır) ---
 *
 *      Sn              Bit hızı, elle (sadece kanal kapalıyken)
 *                      S0=10 S1=20 S2=50 S3=100 S4=125 S5=250 S6=500 S7=800 kbit/s, S8=1 Mbit/s
 *      O               Kanalı normal modda aç (dinler + gönderir, ACK verir)  -> elle mod
 *      L               Kanalı silent modda aç (hatta hiç bit basmaz)          -> elle mod
 *      C               Kanalı kapat                                           -> elle mod
 *      A               Otomatik hız taramasını başlat (standart dışı komut)
 *      tiiildd..       Standart ID frame gönder  (iii = 3 hex, l = DLC)
 *      Tiiiiiiiildd..  Extended ID frame gönder  (8 hex ID)
 *      riiil / Riiiiiiiil   Remote frame gönder
 *      V / N           Versiyon / seri numara
 *      F               Durum bayrakları (slcan_flag_e)
 *
 *  --- Cevaplar ---
 *      '\r' = OK,  '\a' (BEL) = hata,  "z\r" / "Z\r" = frame kuyruğa alındı
 *
 *  Alınan frame'ler gönderim komutuyla aynı formatta PC'ye yazılır:
 *      T1CD000618 01xxxxxxxxyyzzzz\r   (boşluksuz)
 *
 *  Docklight'ta komutları HEX olarak tanımlayın ki sondaki 0D kesin gitsin:
 *      S6 -> 53 36 0D    L -> 4C 0D    O -> 4F 0D    C -> 43 0D    A -> 41 0D
 */

#ifndef SLCAN_H_
#define SLCAN_H_

#include "main.h"

#define SLCAN_LINE_MAX      40U                 // En uzun komut: T + 8 + 1 + 16 = 26
#define SLCAN_CHAR_OK       '\r'
#define SLCAN_CHAR_ERR      '\a'

#define SLCAN_VERSION       "V0101"
#define SLCAN_SERIAL        "NF103"

/* S komutunun hız indeksleri Can_Auto.h içindeki can_rate_e ile aynıdır (S0..S8). */

/* F komutu cevabındaki bayraklar (Lawicel bit yerleşimi) */
typedef enum{
    SLCAN_FLAG_RX_FULL       = 0x01U,           // CAN RX ring taştı
    SLCAN_FLAG_TX_FULL       = 0x02U,           // CAN TX ring taştı
    SLCAN_FLAG_ERR_WARNING   = 0x04U,           // TEC/REC >= 96
    SLCAN_FLAG_ERR_PASSIVE   = 0x20U,           // TEC/REC >= 128
    SLCAN_FLAG_BUS_OFF       = 0x80U,           // Bus-off
} slcan_flag_e;

void Slcan_Init(void);
void Slcan_Task(void);                          // UART'tan gelen byte'ları işle (main loop)

#endif /* SLCAN_H_ */
