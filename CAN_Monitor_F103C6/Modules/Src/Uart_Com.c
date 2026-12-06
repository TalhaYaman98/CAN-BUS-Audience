/*
 *  Uart_Com.c
 */

#include "Uart_Com.h"
#include <string.h>

uart_stats_t uart_stats = {0};

static uint8_t           rx_ring[UART_RX_RING_SIZE];
static volatile uint16_t rx_head = 0, rx_tail = 0;
static uint8_t           rx_byte;                       // HAL'in tek byte'lık alım tamponu

static uint8_t  tx_buf[2][UART_TX_BUF_SIZE];
static uint16_t tx_len = 0;                             // Yazılan tampondaki byte sayısı
static uint8_t  tx_idx = 0;                             // Yazılan tamponun indeksi


void Uart_Init(void){
    rx_head = rx_tail = 0;
    tx_len  = 0;
    tx_idx  = 0;

    if (HAL_UART_Receive_IT(&huart1, &rx_byte, 1U) != HAL_OK){
        Error_Handler();
    }
}


/* --- RX --------------------------------------------------------------- */

/* ISR: byte'ı ring'e koy, alımı yeniden kur. */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h){
    if (h->Instance != USART1) return;

    uint16_t next = (uint16_t)((rx_head + 1U) & UART_RX_RING_MASK);

    if (next != rx_tail){
        rx_ring[rx_head] = rx_byte;
        rx_head = next;
    }
    else{
        if (uart_stats.rx_dropped < 0xFFFFU) uart_stats.rx_dropped++;
    }

    HAL_UART_Receive_IT(&huart1, &rx_byte, 1U);
}


/*
 *  Overrun / framing hatasında HAL alımı iptal eder.
 *  Burada sayacı artırıp alımı yeniden kurmazsak UART sağır kalır.
 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *h){
    if (h->Instance != USART1) return;

    if (uart_stats.rx_errors < 0xFFFFU) uart_stats.rx_errors++;
    HAL_UART_Receive_IT(&huart1, &rx_byte, 1U);
}


uint8_t Uart_ReadByte(uint8_t *c){
    if (rx_tail == rx_head) return 0U;

    *c      = rx_ring[rx_tail];
    rx_tail = (uint16_t)((rx_tail + 1U) & UART_RX_RING_MASK);
    return 1U;
}


/* --- TX --------------------------------------------------------------- */

/*
 *  Dolu tamponu kesmeyle gönderir ve yazmayı diğer tampona çevirir.
 *  Önceki gönderim bitmediyse hiçbir şey yapmaz.
 */
void Uart_TxPump(void){
    if (tx_len == 0U) return;
    if (huart1.gState != HAL_UART_STATE_READY) return;      // Önceki paket hâlâ hatta

    if (HAL_UART_Transmit_IT(&huart1, tx_buf[tx_idx], tx_len) == HAL_OK){
        tx_idx ^= 1U;
        tx_len  = 0;
    }
}


/*
 *  Hiç beklemez: tampon doluysa bir kez boşaltmayı dener, yine sığmıyorsa
 *  satırı bütün olarak düşürür (yarım SLCAN satırı gönderilmez).
 *  Hat UART'tan hızlı aktığında ana döngü (ekran, hız taraması) yavaşlamaz.
 */
void Uart_Write(const char *s, uint16_t len){
    if (((uint32_t)tx_len + len) > UART_TX_BUF_SIZE){
        Uart_TxPump();
    }

    if (((uint32_t)tx_len + len) > UART_TX_BUF_SIZE){
        if (uart_stats.tx_dropped < 0xFFFFU) uart_stats.tx_dropped++;
        return;                                         // Hat yetişmiyor: düşür
    }

    memcpy(&tx_buf[tx_idx][tx_len], s, len);
    tx_len = (uint16_t)(tx_len + len);
}
