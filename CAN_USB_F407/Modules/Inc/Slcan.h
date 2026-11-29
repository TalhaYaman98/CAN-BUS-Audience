/*
 *  Slcan.h
 *  SLCAN (Lawicel ASCII) protokol katmanı  --  PC <-> CAN köprüsü
 *
 *  Katman sınırı:
 *      Can_Bx.c  -> donanım  (mailbox, FIFO, filtre, timing)
 *      Usb_Cdc.c -> USB tamponları
 *      Slcan.c   -> komut ayrıştırma, frame <-> ASCII dönüşümü
 *
 *  --- Komutlar (her biri '\r' ile biter, '\n' yok sayılır) ---
 *
 *      Sn              Bit hızı (sadece kanal kapalıyken)
 *                      S0=10k S1=20k S2=50k S3=100k S4=125k S5=250k S6=500k S8=1M
 *      O               Kanalı normal modda aç (dinler + gönderir, ACK verir)
 *      L               Kanalı silent modda aç (hatta hiç bit basmaz)
 *      C               Kanalı kapat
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
 *      S6 -> 53 36 0D    L -> 4C 0D    O -> 4F 0D    C -> 43 0D
 */

#ifndef SLCAN_H_
#define SLCAN_H_

#include "main.h"

#define SLCAN_LINE_MAX      40U                 // En uzun komut: T + 8 + 1 + 16 = 26
#define SLCAN_CHAR_OK       '\r'
#define SLCAN_CHAR_ERR      '\a'

#define SLCAN_VERSION       "V0101"
#define SLCAN_SERIAL        "NF407"

/* S komutu indeksleri -- 36 MHz / 18 tq ile prescaler tablosuna bakar */
typedef enum{
    SLCAN_BITRATE_10K = 0,
    SLCAN_BITRATE_20K,
    SLCAN_BITRATE_50K,
    SLCAN_BITRATE_100K,
    SLCAN_BITRATE_125K,
    SLCAN_BITRATE_250K,
    SLCAN_BITRATE_500K,
    SLCAN_BITRATE_800K,                         // 36 MHz'den tam bölünmez -> desteklenmez
    SLCAN_BITRATE_1M,
    SLCAN_BITRATE_COUNT
} slcan_bitrate_e;

#define SLCAN_BITRATE_DEFAULT   SLCAN_BITRATE_500K

/* F komutu cevabındaki bayraklar (Lawicel bit yerleşimi) */
typedef enum{
    SLCAN_FLAG_RX_FULL       = 0x01U,           // CAN RX ring taştı
    SLCAN_FLAG_TX_FULL       = 0x02U,           // CAN TX ring taştı
    SLCAN_FLAG_ERR_WARNING   = 0x04U,           // TEC/REC >= 96
    SLCAN_FLAG_ERR_PASSIVE   = 0x20U,           // TEC/REC >= 128
    SLCAN_FLAG_BUS_OFF       = 0x80U,           // Bus-off
} slcan_flag_e;

void Slcan_Init(void);
void Slcan_Task(void);                          // USB'den gelen byte'ları işle (main loop)

#endif /* SLCAN_H_ */
