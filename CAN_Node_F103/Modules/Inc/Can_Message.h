/*
 *  Can_Message.h
 *  CAN protokol katmanı  --  test düğümü PGN tablosu, ACK, periyodik yayın
 *
 *  Katman sınırı:
 *      Can_Bx.c      -> donanım  (mailbox, FIFO, filtre, timing)
 *      Can_Message.c -> protokol (PGN çözümleme, cevap üretme)
 *
 *  29-bit ID (J1939 benzeri):
 *
 *      [28:24] header  = 0x1C
 *      [23:16] PGN     (<0xC0 P2P, >=0xC0 broadcast)
 *      [15: 8] hedef   (P2P'de node adresi, broadcast'te 0x00)
 *      [ 7: 0] kaynak  (gönderen node adresi)
 *
 *  --- Payload kuralları ---
 *
 *      - Her mesaj EN FAZLA 5 byte: OLED monitör satırına (21 karakter) tam sığar
 *            '<' + 8 hex ID + ' ' + 10 hex veri = 20 karakter
 *      - Her byte tek bir anlam taşır; çok byte'lı değerler MSB ÖNCE gönderilir,
 *        hex'e bakınca sayı doğrudan okunur (0123 = 0x0123 = 291).
 *
 *  --- Örnekler (PC adresi 0x02, kanal 'O' modunda) ---
 *
 *      Gönderilen          Anlamı                       Cevap
 *      T1C8061023AABBCC    Düğüm 1'e ping               T1CD20061401AABBCC
 *      T1C81620210A        Düğüm 2 periyot = 100 ms     T1C12026228141
 *      T1C826102101        Düğüm 1 LED sürekli yanık    T1C12026128241
 *      T1C8961020          Düğüm 1 bilgi sorgusu        T1CD90061501010132 00
 *
 *      Heartbeat (Düğüm 1) : T1CD000614 01 2A 29 01    -> ekranda <1CD00061 012A2901
 *      Uptime    (Düğüm 2) : T1CD100622 0123           -> ekranda <1CD10062 0123
 */

#ifndef CAN_MESSAGE_H_
#define CAN_MESSAGE_H_

#include "Can_Bx.h"
#include "Node_Id.h"
#include "Launching.h"

/*
 *  --- Öncelik alanı (29-bit ID'nin [28:24] biti) ---
 *  ID küçük olan arbitrasyonu kazanır.
 */
#define CAN_PRIO_NORMAL     0x1CU               // Komut / statü / ACK

#define CAN_MSG_MAX_LEN     5U                  // OLED satırına sığan en uzun payload


/*
 *  --- PGN tablosu ---
 *      0x10-0x1F : Sistem
 *      0x80-0xBF : P2P kullanıcı   (pdu_format <  0xC0)  -> FIFO0
 *      0xC0-0xDF : Broadcast       (pdu_format >= 0xC0)  -> FIFO1
 */
typedef enum{
    /* Sistem */
    PGN_ACKNOWLEDGE     = 0x12U,                // ACK / NACK cevabı

    /* P2P kullanıcı (0x80-0xBF) */
    PGN_CMD_PING        = 0x80U,                // Payload (en fazla 4 byte) geri yansıtılır
    PGN_SET_PERIOD      = 0x81U,                // [0] heartbeat periyodu, 10 ms birim (05..FF)
    PGN_SET_LED         = 0x82U,                // [0] LED modu (led_mode_e)
    PGN_GET_INFO        = 0x89U,                // Bilgi sorgusu (payload yok)

    /* Broadcast (0xC0-0xDF) */
    PGN_HEARTBEAT       = 0xD0U,                // Periyodik canlılık + sayaçlar
    PGN_UPTIME          = 0xD1U,                // Çalışma süresi
    PGN_PING_REPLY      = 0xD2U,                // Ping cevabı
    PGN_INFO            = 0xD9U,                // Bilgi cevabı
} pgn_e;

typedef enum{
    ACK_OK              = 0x41U,                // 'A' -- komut kabul edildi
    ACK_NACK            = 0x4EU,                // 'N' -- komut reddedildi
    ACK_ERR_WRONG_PARAM = 0xE2U,                // Payload uzunluğu / değeri hatalı
    ACK_ERR_WRONG_CMD   = 0xE4U,                // Bilinmeyen PGN
} ack_status_e;

/*
 *  --- PGN_HEARTBEAT payload (4 byte) ---
 *      [0] düğüm no              01 / 02
 *      [1] heartbeat sayacı      00..FF, her mesajda +1 (atlama = kayıp frame)
 *      [2] karşı düğümün sayacı  en son duyulan [1] değeri
 *      [3] durum bayrakları      hb_flag_e
 *
 *  [1] ile karşı düğümdeki [2] aynı değeri izliyorsa iki düğüm birbirini duyuyor.
 */
typedef enum{
    HB_IDX_INDEX   = 0U,
    HB_IDX_COUNTER = 1U,
    HB_IDX_PEER    = 2U,
    HB_IDX_FLAGS   = 3U,
    HB_LEN         = 4U,
} heartbeat_idx_e;

typedef enum{
    HB_FLAG_PEER_ALIVE  = 0x01U,                // Karşı düğüm son 2 s içinde duyuldu
    HB_FLAG_LED_MANUAL  = 0x02U,                // LED PC'den elle ayarlandı (mod != otomatik)
    HB_FLAG_CAN_WARNING = 0x04U,                // TEC veya REC >= 96
    HB_FLAG_BUS_OFF     = 0x08U,                // Bus-off yaşandı / sürüyor
} hb_flag_e;

/*
 *  --- PGN_UPTIME payload (2 byte) ---
 *      [0-1] çalışma süresi, saniye, MSB önce (FFFF'de durur, ~18 saat)
 */
#define UPTIME_LEN          2U

/*
 *  --- PGN_PING_REPLY payload (1..5 byte) ---
 *      [0]    düğüm no
 *      [1..4] ping ile gelen payload aynen (en fazla 4 byte)
 */
#define PING_ECHO_MAX       4U

/*
 *  --- PGN_INFO payload (5 byte) ---
 *      [0] düğüm no
 *      [1] donanım versiyonu
 *      [2] yazılım versiyonu
 *      [3] heartbeat periyodu, 10 ms birim (32 = 500 ms, 46 = 700 ms)
 *      [4] LED modu (00 otomatik, 01 yanık, 02 sönük)
 */
typedef enum{
    INF_IDX_INDEX  = 0U,
    INF_IDX_HW     = 1U,
    INF_IDX_SW     = 2U,
    INF_IDX_PERIOD = 3U,
    INF_IDX_LED    = 4U,
    INF_LEN        = 5U,
} info_idx_e;

/*
 *  --- PGN_ACKNOWLEDGE payload (2 byte) ---
 *      [0] cevap verilen komutun PGN'i
 *      [1] sonuç (ack_status_e)
 */
#define ACK_LEN             2U

void CAN_MessageInit(void);
void CAN_SendACK(uint8_t pgn, uint8_t status);
void CAN_SendHeartbeat(void);
void CAN_SendUptime(void);
void CAN_SendInfo(void);

#endif /* CAN_MESSAGE_H_ */
