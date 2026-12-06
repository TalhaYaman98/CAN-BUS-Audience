#ifndef LAUNCHING_H_
#define LAUNCHING_H_

#include "main.h"

#define SW_VERSION      0x02U                   // Yazılım versiyonu (02: kısa, 5 byte'lık mesajlar)
#define HW_VERSION      0x01U                   // Donanım versiyonu (bluepill)

#define LAUNCH_HB_NODE1_MS        500U          // Düğüm 1 heartbeat periyodu
#define LAUNCH_HB_NODE2_MS        700U          // Düğüm 2 heartbeat periyodu
#define LAUNCH_HB_UNIT_MS         10U           // PGN_SET_PERIOD / PGN_INFO periyot birimi
#define LAUNCH_HB_MIN_MS          50U           // PGN_SET_PERIOD alt sınırı  (0x05)
#define LAUNCH_HB_MAX_MS          2550U         // PGN_SET_PERIOD üst sınırı  (0xFF)
#define LAUNCH_UPTIME_PERIOD_MS   2000U         // Uptime yayını
#define LAUNCH_MONITOR_PERIOD_MS  100U          // CAN hata sayacı izleme
#define LAUNCH_PEER_TIMEOUT_MS    2000U         // Bu süre mesaj gelmezse karşı düğüm yok

#define LED_BLINK_MS              30U           // Karşı düğümden frame gelince kısa yanma
#define LED_ALONE_HALF_MS         500U          // Karşı düğüm yokken 1 Hz yanıp sönme
#define LED_STARTUP_ON_MS         150U          // Açılışta düğüm no kadar yanıp söner
#define LED_STARTUP_OFF_MS        250U

typedef enum{
    LED_MODE_AUTO = 0,                          // Haberleşmeye göre
    LED_MODE_ON,                                // Sürekli yanık
    LED_MODE_OFF,                               // Sürekli sönük
    LED_MODE_COUNT
} led_mode_e;

typedef struct{
    struct{
        uint8_t node_id;                        // CAN adresi (NODE_UNIT_BASE + index)
        uint8_t node_index;                     // Düğüm sırası: 1 / 2
        uint8_t hw_version;
        uint8_t sw_version;
    } id;

    struct{
        uint16_t hb_period_ms;                  // Heartbeat periyodu (PGN_SET_PERIOD ile değişir)
        uint8_t  led_mode;                      // led_mode_e (PGN_SET_LED ile değişir)
    } config;

    struct{
        uint8_t  tx_counter;                    // Heartbeat sayacı (00..FF dolanır)
        uint16_t rx_total;                      // Filtreden geçen toplam frame
        uint8_t  peer_counter;                  // Karşı düğümün son heartbeat sayacı
        uint8_t  peer_seen;                     // 1 = karşı düğüm en az bir kez duyuldu
        uint8_t  peer_alive;                    // 1 = son LAUNCH_PEER_TIMEOUT_MS içinde duyuldu
        uint32_t peer_last_tick;                // Karşı düğümden son frame zamanı
        uint8_t  rx_blink;                      // 1 = LED kısa yakılacak

        uint8_t  tec;                           // CAN gönderim hata sayacı
        uint8_t  rec;                           // CAN alım hata sayacı
        uint8_t  bus_off;                       // 1 = CAN bus-off
        uint16_t tx_dropped;                    // TX ring taşması
        uint16_t rx_dropped;                    // RX ring taşması
    } comm;

} node_t;

extern node_t node;

void Launch_Init(void);                         // Kimlik + CAN kurulumu
void Launch_Handler(void);                      // Ana döngüde çağrılır

#endif /* LAUNCHING_H_ */
