#ifndef LAUNCHING_H_
#define LAUNCHING_H_

#include "main.h"

#define SW_VERSION      0x01U                   // Yazılım versiyonu
#define HW_VERSION      0x01U                   // Donanım versiyonu (STM32F407G-DISC1)

#define LAUNCH_MONITOR_PERIOD_MS  100U          // CAN hata sayacı izleme

#define LED_PULSE_MS              20U           // RX / TX frame başına LED süresi
#define LED_HEARTBEAT_CLOSED_MS   500U          // Kanal kapalıyken yeşil yanıp sönme
#define LED_HEARTBEAT_OPEN_MS     100U          // Kanal açıkken yeşil yanıp sönme

typedef struct{
    struct{
        uint8_t hw_version;
        uint8_t sw_version;
    } id;

    struct{
        uint8_t is_open;                        // 1 = kanal açık
        uint8_t silent;                         // 1 = L (dinleyici) modu
        uint8_t bitrate;                        // slcan_bitrate_e
    } can;

    struct{
        uint32_t rx_frames;                     // Hattan alınıp PC'ye yazılan frame
        uint32_t tx_frames;                     // PC'den gelip kuyruğa alınan frame

        uint8_t  tec;                           // CAN gönderim hata sayacı
        uint8_t  rec;                           // CAN alım hata sayacı
        uint8_t  error_passive;                 // 1 = error passive
        uint8_t  bus_off;                       // 1 = CAN bus-off
        uint16_t can_rx_dropped;                // CAN RX ring taşması
        uint16_t can_tx_dropped;                // CAN TX ring taşması

        uint8_t  usb_connected;                 // 1 = USB enumerate edildi
        uint16_t usb_rx_dropped;                // USB RX ring taşması
        uint16_t usb_tx_dropped;                // USB TX tamponu taşması
    } comm;

    struct{
        uint8_t rx_pulse;                       // 1 = turuncu LED kısa yakılacak
        uint8_t tx_pulse;                       // 1 = mavi LED kısa yakılacak
    } led;

} bridge_t;

extern bridge_t bridge;

void Launch_Init(void);                         // Durum + SLCAN kurulumu (kanal kapalı başlar)
void Launch_Handler(void);                      // Ana döngüde çağrılır

#endif /* LAUNCHING_H_ */
