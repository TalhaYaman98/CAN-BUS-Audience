/*
 *  Uart_Com.h
 *  USART1 tampon katmanı  (PA9 = TX, PA10 = RX  ->  USB-TTL çevirici  ->  PC)
 *
 *  Veri akışı:
 *      RX ISR (1 byte)  -> rx_ring    -> Uart_ReadByte()  (main loop)
 *      Uart_Write()     -> tx tamponu -> Uart_TxPump()    (main loop) -> HAL_UART_Transmit_IT
 *
 *  TX çift tamponludur: biri kesmeyle gönderilirken diğerine yazılır.
 *  Tampon doluysa satır beklemeden düşer (uart_stats.tx_dropped);
 *  ana döngü hiçbir zaman UART yüzünden yavaşlamaz veya kilitlenmez.
 *
 *  Bant genişliği notu: 115200 baud ~ 11,5 kB/s. En uzun SLCAN satırı 27 byte
 *  olduğundan ~400 frame/s taşınabilir. Daha yoğun hatlarda CubeMX'te baud
 *  yükseltilmeli (USB-TTL çeviricinin desteklediği: 460800 / 921600).
 */

#ifndef UART_COM_H_
#define UART_COM_H_

#include "main.h"

extern UART_HandleTypeDef huart1;               // CubeMX tarafından üretilir

#define UART_RX_RING_SIZE   256U                // 2'nin kuvveti
#define UART_RX_RING_MASK   (UART_RX_RING_SIZE - 1U)
#define UART_TX_BUF_SIZE    256U                // Her bir TX tamponu

typedef struct{
    uint16_t rx_dropped;                        // RX ring dolu -> düşen byte
    uint16_t tx_dropped;                        // TX tamponu dolu -> düşen yazma
    uint16_t rx_errors;                         // Overrun / framing / noise
} uart_stats_t;

extern uart_stats_t uart_stats;

void    Uart_Init(void);                        // Byte byte RX kesmesini başlat
uint8_t Uart_ReadByte(uint8_t *c);              // 1 = byte okundu, 0 = boş
void    Uart_Write(const char *s, uint16_t len);// TX tamponuna ekle
void    Uart_TxPump(void);                      // Tamponu hatta bas (main loop)

#endif /* UART_COM_H_ */
