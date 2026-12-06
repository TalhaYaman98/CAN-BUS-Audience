#ifndef LAUNCHING_H_
#define LAUNCHING_H_

#include "main.h"

#define SW_VERSION      0x01U                   // Yazılım versiyonu
#define HW_VERSION      0x01U                   // Donanım versiyonu (F103C6 + SSD1306)

#define LAUNCH_MONITOR_PERIOD_MS  100U          // CAN hata sayacı izleme

#define LED_PULSE_MS              20U           // Hattan frame başına LED yanma süresi
#define LED_ALIVE_PERIOD_MS       1000U         // Kanal açıkken "çalışıyorum" kısa yanması
#define LED_ALIVE_ON_MS           50U
#define LED_CLOSED_HALF_MS        500U          // Kanal kapalıyken 1 Hz yanıp sönme

typedef struct{
    struct{
        uint8_t hw_version;
        uint8_t sw_version;
    } id;

    struct{
        uint8_t is_open;                        // 1 = kanal açık
        uint8_t silent;                         // 1 = L (dinleyici) modu
        uint8_t rate;                           // can_rate_e (denenen / bulunan / elle seçilen)
        uint8_t auto_state;                     // can_auto_state_e
    } can;

    struct{
        uint32_t rx_frames;                     // Hattan alınıp PC'ye yazılan frame
        uint32_t tx_frames;                     // PC'den gelip kuyruğa alınan frame

        uint8_t  tec;                           // CAN gönderim hata sayacı
        uint8_t  rec;                           // CAN alım hata sayacı
        uint8_t  error_warning;                 // 1 = error warning
        uint8_t  error_passive;                 // 1 = error passive
        uint8_t  bus_off;                       // 1 = CAN bus-off
        uint16_t can_rx_dropped;                // CAN RX ring taşması
        uint16_t can_tx_dropped;                // CAN TX ring taşması

        uint16_t uart_rx_dropped;               // UART RX ring taşması
        uint16_t uart_tx_dropped;               // UART TX tamponu taşması
        uint16_t uart_rx_errors;                // Overrun / framing

        uint8_t  oled_present;                  // 1 = SSD1306 cevap verdi
        uint16_t oled_nack;                     // Cevapsız I2C yazması
    } comm;

    struct{
        uint8_t rx_pulse;                       // 1 = LED kısa yakılacak
    } led;

} bridge_t;

extern bridge_t bridge;

void Launch_Init(void);                         // UART + OLED + SLCAN kurulumu
void Launch_Handler(void);                      // Ana döngüde çağrılır

#endif /* LAUNCHING_H_ */
