/*
 *  Usb_Cdc.h
 *  USB CDC (sanal COM port) tampon katmanı
 *
 *  Veri akışı:
 *      CDC_Receive_FS (ISR) -> Usb_RxPush() -> rx_ring -> Usb_ReadByte()  (main loop)
 *      Usb_Write()          -> tx tamponu   -> Usb_TxPump() (main loop)   -> CDC_Transmit_FS
 *
 *  TX çift tamponludur: biri USB'de gönderilirken diğerine yazılır.
 *  PC portu açmamışsa (veya okumuyorsa) veri USB_TX_WAIT_MS sonra düşer;
 *  ana döngü hiçbir zaman USB yüzünden kilitlenmez.
 */

#ifndef USB_CDC_H_
#define USB_CDC_H_

#include "main.h"

#define USB_RX_RING_SIZE    1024U               // 2'nin kuvveti
#define USB_RX_RING_MASK    (USB_RX_RING_SIZE - 1U)
#define USB_TX_BUF_SIZE     512U                // Her bir TX tamponu
#define USB_TX_WAIT_MS      5U                  // Tampon doluyken bekleme sınırı

typedef struct{
    uint8_t  connected;                         // 1 = USB enumerate edildi (CONFIGURED)
    uint16_t rx_dropped;                        // RX ring dolu -> düşen byte
    uint16_t tx_dropped;                        // TX tamponu dolu -> düşen yazma
} usb_stats_t;

extern usb_stats_t usb_stats;

void    Usb_RxPush(const uint8_t *buf, uint32_t len);   // CDC_Receive_FS içinden (ISR)
uint8_t Usb_ReadByte(uint8_t *c);               // 1 = byte okundu, 0 = boş
void    Usb_Write(const char *s, uint16_t len); // TX tamponuna ekle
void    Usb_TxPump(void);                       // Tamponu USB'ye bas (main loop)

#endif /* USB_CDC_H_ */
