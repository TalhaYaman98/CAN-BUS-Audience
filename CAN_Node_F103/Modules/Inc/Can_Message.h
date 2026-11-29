/*
 *  Can_Message.h
 *  CAN protokol katmanı  --  test düğümü PGN tablosu, ACK, periyodik yayın
 *
 *  Katman sınırı:
 *      Can_Bx.c      -> donanım  (mailbox, FIFO, filtre, timing)
 *      Can_Message.c -> protokol (PGN çözümleme, cevap üretme)
 *
 *  ID yerleşimi Grid_IO_Board ile birebir aynıdır (J1939 benzeri 29-bit):
 *
 *      [28:24] header  = 0x1C
 *      [23:16] PGN     (<0xC0 P2P, >=0xC0 broadcast)
 *      [15: 8] hedef   (P2P'de node adresi, broadcast'te 0x00)
 *      [ 7: 0] kaynak  (gönderen node adresi)
 *
 *  --- Docklight örnekleri (F407 çevirici 'O' modunda, PC adresi 0x02) ---
 *
 *      Gönderilen               Anlamı                      Cevap
 *      T1C80610203AABBCC        Düğüm 1'e ping              T1CD20061401AABBCC
 *      T1C816202026400          Düğüm 2 periyot = 100 ms    T1C12026228141
 *      T1C8261020101            Düğüm 1 LED sürekli yanık   T1C12026128241
 *      T1C89610200              Düğüm 1 bilgi sorgusu       T1CD900618...
 *
 *      Heartbeat (Düğüm 1)  : T1CD000618 01 xxxxxxxx yy zzzz
 *      Uptime    (Düğüm 2)  : T1CD100624 xxxxxxxx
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
    PGN_CMD_PING        = 0x80U,                // Payload geri yansıtılır
    PGN_SET_PERIOD      = 0x81U,                // Heartbeat periyodu (ms, uint16 LSB first)
    PGN_SET_LED         = 0x82U,                // LED modu (led_mode_e)
    PGN_GET_INFO        = 0x89U,                // Bilgi sorgusu

    /* Broadcast (0xC0-0xDF) */
    PGN_HEARTBEAT       = 0xD0U,                // Periyodik canlılık + sayaçlar
    PGN_UPTIME          = 0xD1U,                // Çalışma süresi
    PGN_PING_REPLY      = 0xD2U,                // Ping cevabı
    PGN_INFO            = 0xD9U,                // Bilgi cevabı
} pgn_e;

typedef enum{
    ACK_OK              = 0x41U,                // Komut kabul edildi
    ACK_NACK            = 0x4EU,                // Komut reddedildi
    ACK_ERR_WRONG_PARAM = 0xE2U,                // Payload uzunluğu / değeri hatalı
    ACK_ERR_WRONG_CMD   = 0xE4U,                // Bilinmeyen PGN
} ack_status_e;

/*
 *  --- PGN_HEARTBEAT payload (8 byte) ---
 *      [0]   düğüm sırası (1 / 2)
 *      [1-4] heartbeat sayacı        (uint32 LSB first)
 *      [5]   karşı düğümün son sayacı (düşük byte)
 *      [6-7] toplam alınan frame     (uint16 LSB first)
 *
 *  [5] alanı iki düğümün birbirini gerçekten duyduğunu tek satırda gösterir.
 */
typedef enum{
    HB_IDX_INDEX   = 0U,
    HB_IDX_COUNTER = 1U,
    HB_IDX_PEER    = 5U,
    HB_IDX_RX      = 6U,
    HB_LEN         = 8U,
} heartbeat_idx_e;

/*
 *  --- PGN_INFO payload (8 byte) ---
 *      [0]   düğüm sırası
 *      [1]   donanım versiyonu
 *      [2]   yazılım versiyonu
 *      [3-4] heartbeat periyodu (ms, LSB first)
 *      [5]   LED modu
 *      [6-7] uptime (saniye, LSB first)
 */
typedef enum{
    INF_IDX_INDEX  = 0U,
    INF_IDX_HW     = 1U,
    INF_IDX_SW     = 2U,
    INF_IDX_PERIOD = 3U,
    INF_IDX_LED    = 5U,
    INF_IDX_UPTIME = 6U,
    INF_LEN        = 8U,
} info_idx_e;

#define UPTIME_LEN          4U                  // PGN_UPTIME: uint32 saniye, LSB first

void CAN_MessageInit(void);
void CAN_SendACK(uint8_t pgn, uint8_t status);
void CAN_SendHeartbeat(void);
void CAN_SendUptime(void);
void CAN_SendInfo(void);

#endif /* CAN_MESSAGE_H_ */
