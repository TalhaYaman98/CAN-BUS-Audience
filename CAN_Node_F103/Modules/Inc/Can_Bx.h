/*
 *  Can_Bx.h
 *  STM32F103 bxCAN donanım katmanı  (klasik CAN, 29-bit extended ID)
 *
 *  Katman sınırı:
 *      Bu dosya SADECE fiziksel/donanım işini yapar.
 *      PGN, ACK, komut ayrıştırma gibi protokol işleri Can_Message.c'de.
 *
 *  Veri akışı:
 *      RX ISR  -> rx_ring        -> CAN_RxPump()  (main loop) -> CAN_RxHandler()
 *      CAN_Post() -> tx_ring     -> CAN_TxPump()  (main loop) -> mailbox
 *
 *      ISR içinde HİÇBİR gönderim veya bekleme yapılmaz.
 */

#ifndef CAN_BX_H_
#define CAN_BX_H_

#include "main.h"

extern CAN_HandleTypeDef hcan;                  // CubeMX tarafından üretilir

#define CAN_TX_RING_SIZE    16U                 // 2'nin kuvveti
#define CAN_RX_RING_SIZE    16U                 // 2'nin kuvveti
#define CAN_TX_RING_MASK    (CAN_TX_RING_SIZE - 1U)
#define CAN_RX_RING_MASK    (CAN_RX_RING_SIZE - 1U)

#define CAN_HEADER_DEFAULT  0x1CU               // 29-bit ID'nin [28:24] alanı (öncelik/rezerv)

/*
 *  --- Bit timing beklentisi ---------------------------------------------
 *
 *  Bu değerler CubeMX'te girilen ayarların AYNISI olmalıdır. Firmware açılışta
 *  BTR register'ını okuyup karşılaştırır; uyuşmazsa can_timing.mismatch = 1 olur.
 *
 *  bxCAN donanım sınırları:  BS1 <= 16 tq, BS2 <= 8 tq, SJW <= 4 tq
 *  (Bu yüzden 20 tq'luk BS1 mümkün değildir.)
 *
 *  APB1 = 36 MHz, 18 tq ailesi — BS1/BS2/SJW sabit, hızı prescaler belirler:
 *
 *      Prescaler  2 -> 1 Mbit/s      Prescaler  8 -> 250 kbit/s
 *      Prescaler  4 -> 500 kbit/s    Prescaler 16 -> 125 kbit/s
 *      Prescaler  5 -> 400 kbit/s
 *
 *  Örnekleme noktası: (1 + BS1) / (1 + BS1 + BS2) = 16/18 = %88,9
 *
 *  Alternatif (daha bol resenkronizasyon payı):  BS1 = 14, BS2 = 3, SJW = 3 -> %83,3
 */
/*
 *  Grid_IO_Board ile aynı: 500 kbit/s. Hızı değiştirirken CubeMX'teki
 *  Prescaler ile birlikte değiştirin (ör. 16 -> 125 kbit/s).
 */
#define CAN_EXP_PRESCALER   4U                  // CubeMX: Prescaler (500 kbit/s)
#define CAN_EXP_BS1_TQ      15U                 // CubeMX: Time Quanta in Bit Segment 1
#define CAN_EXP_BS2_TQ      2U                  // CubeMX: Time Quanta in Bit Segment 2
#define CAN_EXP_SJW_TQ      2U                  // CubeMX: ReSynchronization Jump Width

/* Örnekleme noktası için kabul edilebilir bant (x10: 750 = %75,0) */
#define CAN_SP_MIN_X10      750U
#define CAN_SP_MAX_X10      900U

/*
 *  J1939 benzeri 29-bit ID yerleşimi (little-endian union):
 *
 *      bit  7..0   source_address  – gönderen node ID
 *      bit 15..8   pdu_specific    – P2P: hedef node ID | Broadcast: grup uzantısı
 *      bit 23..16  pdu_format      – PGN / komut kodu  (<0xC0 P2P, >=0xC0 broadcast)
 *      bit 28..24  header          – öncelik / rezerv (0x1C)
 *
 *  FD-CAN versiyonuyla birebir aynıdır; protokol taşınırken hiç değişmez.
 */
typedef union{
    uint32_t Identifier;                        // Ham 29-bit değer (HAL'e verilir)
    struct{
        uint8_t source_address;
        uint8_t pdu_specific;
        uint8_t pdu_format;
        uint8_t header;
    };
} CAN_Identifier_t;

/* ID alanlarından ham 29-bit ID üretir (derleme zamanı sabitleri için pratik) */
#define CAN_ID_MAKE(hdr, pf, ps, sa)                    \
    ( (((uint32_t)(hdr) & 0x1FU) << 24) |               \
      (((uint32_t)(pf)  & 0xFFU) << 16) |               \
      (((uint32_t)(ps)  & 0xFFU) <<  8) |               \
       ((uint32_t)(sa)  & 0xFFU) )

typedef struct{
    CAN_Identifier_t id;                        // Ayrıştırılmış 29-bit ID
    uint8_t          dlc;                       // Veri uzunluğu (0-8)
    uint8_t          data[8];                   // Payload
} can_frame_t;

/* Saha teşhisi için sayaçlar; statü paketine yazılması önerilir */
typedef struct{
    uint8_t  tec;                               // Transmit Error Counter (ESR)
    uint8_t  rec;                               // Receive Error Counter  (ESR)
    uint8_t  lec;                               // Last Error Code        (ESR)
    uint8_t  bus_off;                           // 1 = bus-off durumunda
    uint16_t tx_dropped;                        // TX ring dolu -> düşen frame
    uint16_t rx_dropped;                        // RX ring dolu -> düşen frame
    uint16_t busoff_count;                      // Toplam bus-off girişi
} can_stats_t;

extern can_stats_t can_stats;

/*
 *  Gerçek bit timing, BTR register'ından okunur — varsayım yapılmaz.
 *  Debugger'da izlemek veya statü paketine yazmak için.
 */
typedef struct{
    uint32_t bitrate;                           // Hesaplanan gerçek baud (bit/s)
    uint32_t pclk1;                             // APB1 frekansı (Hz)
    uint16_t sample_point_x10;                  // Örnekleme noktası %  x10 (889 = %88,9)
    uint8_t  prescaler;
    uint8_t  bs1_tq;
    uint8_t  bs2_tq;
    uint8_t  sjw_tq;
    uint8_t  total_tq;                          // 1 + BS1 + BS2
    uint8_t  mismatch;                          // 1 = CubeMX ayarı CAN_EXP_* ile uyuşmuyor
    uint8_t  sp_warning;                        // 1 = örnekleme noktası güvenli bandın dışında
} can_timing_t;

extern can_timing_t can_timing;

/* --- API --- */
void     CAN_BusInit(uint8_t nodeID);           // Filtre + kesme + start (HAL_CAN_Init CubeMX'te)
uint8_t  CAN_Post(uint32_t id, const uint8_t *data, uint8_t len);  // TX ring'e koy (ISR'dan da güvenli)
void     CAN_TxPump(void);                      // TX ring -> mailbox   (main loop)
void     CAN_RxPump(void);                      // RX ring -> handler   (main loop)
void     CAN_ErrorMonitor(void);                // ESR oku, bus-off izle (main loop, periyodik)
void     CAN_TimingRead(void);                  // BTR'den gerçek timing'i çöz, can_timing'i doldur

/*
 *  Protokol katmanı tarafından implemente edilir (Can_Message.c).
 *  Burada weak tanımı vardır; Can_Message henüz yokken de proje linklenir.
 */
void     CAN_RxHandler(const can_frame_t *frame);

#endif /* CAN_BX_H_ */
