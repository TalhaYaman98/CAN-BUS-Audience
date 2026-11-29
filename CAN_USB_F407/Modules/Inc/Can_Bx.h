/*
 *  Can_Bx.h
 *  STM32F407 bxCAN donanım katmanı  (bus monitörü: standart + extended, data + remote)
 *
 *  Grid_IO_Board Can_Bx ile aynı mimari. Farkları:
 *      - Filtre her şeyi kabul eder (hat dinleyici)
 *      - Frame yapısında IDE ve RTR bilgisi taşınır
 *      - Kanal çalışma anında açılıp kapanır; hız (prescaler) ve mod
 *        (normal / silent) PC'den gelen komutla değişir
 *
 *  Katman sınırı:
 *      Bu dosya SADECE fiziksel/donanım işini yapar.
 *      ASCII dönüşümü ve komut ayrıştırma Slcan.c'de.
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

extern CAN_HandleTypeDef hcan1;                 // CubeMX tarafından üretilir

#define CAN_TX_RING_SIZE    16U                 // 2'nin kuvveti
#define CAN_RX_RING_SIZE    128U                // 2'nin kuvveti -- USB gecikmesine karşı derin
#define CAN_TX_RING_MASK    (CAN_TX_RING_SIZE - 1U)
#define CAN_RX_RING_MASK    (CAN_RX_RING_SIZE - 1U)

/*
 *  --- Bit timing beklentisi ---------------------------------------------
 *
 *  Grid_IO_Board ile BİREBİR aynıdır. Bunun için F407 144 MHz'de çalıştırılır:
 *  APB1 = 36 MHz olur ve F103 ile aynı 18 tq ailesi kullanılabilir.
 *  (168 MHz'de APB1 = 42 MHz; 18 tq ile 500 kbit/s tam bölünmez.)
 *
 *  bxCAN donanım sınırları:  BS1 <= 16 tq, BS2 <= 8 tq, SJW <= 4 tq
 *
 *  APB1 = 36 MHz, 18 tq ailesi — BS1/BS2/SJW sabit, hızı prescaler belirler:
 *
 *      Prescaler  2 -> 1 Mbit/s      Prescaler  8 -> 250 kbit/s
 *      Prescaler  4 -> 500 kbit/s    Prescaler 16 -> 125 kbit/s
 *      Prescaler  5 -> 400 kbit/s
 *
 *  Örnekleme noktası: (1 + BS1) / (1 + BS1 + BS2) = 16/18 = %88,9
 *
 *  Prescaler çalışma anında değiştiği için mismatch kontrolü sadece
 *  BS1 / BS2 / SJW üzerinden yapılır.
 */
#define CAN_EXP_PRESCALER   4U                  // CubeMX: Prescaler (açılış varsayılanı, 500k)
#define CAN_EXP_BS1_TQ      15U                 // CubeMX: Time Quanta in Bit Segment 1
#define CAN_EXP_BS2_TQ      2U                  // CubeMX: Time Quanta in Bit Segment 2
#define CAN_EXP_SJW_TQ      2U                  // CubeMX: ReSynchronization Jump Width

/* Örnekleme noktası için kabul edilebilir bant (x10: 750 = %75,0) */
#define CAN_SP_MIN_X10      750U
#define CAN_SP_MAX_X10      900U

typedef enum{
    CAN_BUS_NORMAL = 0,                         // Dinler + gönderir + ACK verir
    CAN_BUS_SILENT,                             // Sadece dinler; hatta HİÇ bit basmaz
} can_bus_mode_e;

typedef struct{
    uint32_t id;                                // 11-bit veya 29-bit ham ID
    uint8_t  ide;                               // 1 = extended (29-bit)
    uint8_t  rtr;                               // 1 = remote frame
    uint8_t  dlc;                               // Veri uzunluğu (0-8)
    uint8_t  data[8];                           // Payload
} can_frame_t;

/* Kanalın anlık durumu */
typedef struct{
    uint8_t  is_open;                           // 1 = HAL_CAN_Start yapıldı
    uint8_t  mode;                              // can_bus_mode_e
    uint16_t prescaler;                         // Aktif prescaler
} can_bus_t;

extern can_bus_t can_bus;

/* Saha teşhisi için sayaçlar */
typedef struct{
    uint8_t  tec;                               // Transmit Error Counter (ESR)
    uint8_t  rec;                               // Receive Error Counter  (ESR)
    uint8_t  lec;                               // Last Error Code        (ESR)
    uint8_t  error_warning;                     // 1 = TEC veya REC >= 96
    uint8_t  error_passive;                     // 1 = TEC veya REC >= 128
    uint8_t  bus_off;                           // 1 = bus-off durumunda
    uint16_t tx_dropped;                        // TX ring dolu -> düşen frame
    uint16_t rx_dropped;                        // RX ring dolu -> düşen frame
    uint16_t busoff_count;                      // Toplam bus-off girişi
} can_stats_t;

extern can_stats_t can_stats;

/*
 *  Gerçek bit timing, BTR register'ından okunur — varsayım yapılmaz.
 *  Debugger'da izlemek için.
 */
typedef struct{
    uint32_t bitrate;                           // Hesaplanan gerçek baud (bit/s)
    uint32_t pclk1;                             // APB1 frekansı (Hz)
    uint16_t sample_point_x10;                  // Örnekleme noktası %  x10 (889 = %88,9)
    uint16_t prescaler;
    uint8_t  bs1_tq;
    uint8_t  bs2_tq;
    uint8_t  sjw_tq;
    uint8_t  total_tq;                          // 1 + BS1 + BS2
    uint8_t  mismatch;                          // 1 = CubeMX ayarı CAN_EXP_* ile uyuşmuyor
    uint8_t  sp_warning;                        // 1 = örnekleme noktası güvenli bandın dışında
} can_timing_t;

extern can_timing_t can_timing;

/* --- API --- */
uint8_t  CAN_BusOpen(uint16_t prescaler, can_bus_mode_e mode);   // Init + filtre + kesme + start
void     CAN_BusClose(void);                    // Stop + kuyrukları boşalt
uint8_t  CAN_Post(const can_frame_t *frame);    // TX ring'e koy (ISR'dan da güvenli)
void     CAN_TxPump(void);                      // TX ring -> mailbox   (main loop)
void     CAN_RxPump(void);                      // RX ring -> handler   (main loop)
void     CAN_ErrorMonitor(void);                // ESR oku, bus-off izle (main loop, periyodik)
void     CAN_TimingRead(void);                  // BTR'den gerçek timing'i çöz, can_timing'i doldur

/*
 *  Protokol katmanı tarafından implemente edilir (Slcan.c).
 *  Burada weak tanımı vardır.
 */
void     CAN_RxHandler(const can_frame_t *frame);

#endif /* CAN_BX_H_ */
