/*
 *  Usb_Cdc.c
 */

#include "Usb_Cdc.h"
#include "usbd_cdc_if.h"
#include <string.h>

extern USBD_HandleTypeDef hUsbDeviceFS;

usb_stats_t usb_stats = {0};

static uint8_t           rx_ring[USB_RX_RING_SIZE];
static volatile uint16_t rx_head = 0, rx_tail = 0;

static uint8_t  tx_buf[2][USB_TX_BUF_SIZE];
static uint16_t tx_len = 0;                             // Yazılan tampondaki byte sayısı
static uint8_t  tx_idx = 0;                             // Yazılan tamponun indeksi


/* --- RX --------------------------------------------------------------- */

/*
 *  CDC_Receive_FS (USB ISR) içinden çağrılır. Sadece ring'e kopyalar.
 */
void Usb_RxPush(const uint8_t *buf, uint32_t len){
    for (uint32_t i = 0; i < len; i++){
        uint16_t next = (uint16_t)((rx_head + 1U) & USB_RX_RING_MASK);

        if (next == rx_tail){
            if (usb_stats.rx_dropped < 0xFFFFU) usb_stats.rx_dropped++;
            break;                                      // Dolu: kalanı düşer
        }
        rx_ring[rx_head] = buf[i];
        rx_head = next;
    }
}


uint8_t Usb_ReadByte(uint8_t *c){
    if (rx_tail == rx_head) return 0U;

    *c      = rx_ring[rx_tail];
    rx_tail = (uint16_t)((rx_tail + 1U) & USB_RX_RING_MASK);
    return 1U;
}


/* --- TX --------------------------------------------------------------- */

/*
 *  Dolu tamponu USB'ye verir ve yazmayı diğer tampona çevirir.
 *  Önceki gönderim bitmediyse (TxState != 0) hiçbir şey yapmaz.
 */
void Usb_TxPump(void){
    USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef *)hUsbDeviceFS.pClassData;

    usb_stats.connected = ((hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) && (hcdc != NULL)) ? 1U : 0U;

    if (tx_len == 0U) return;

    if (!usb_stats.connected){
        tx_len = 0;                                     // Kablo yok: biriktirmenin anlamı yok
        return;
    }

    if (hcdc->TxState != 0U) return;                    // Önceki paket hâlâ hatta

    if (CDC_Transmit_FS(tx_buf[tx_idx], tx_len) == USBD_OK){
        tx_idx ^= 1U;
        tx_len  = 0;
    }
}


void Usb_Write(const char *s, uint16_t len){
    uint32_t start = HAL_GetTick();

    while (((uint32_t)tx_len + len) > USB_TX_BUF_SIZE){
        Usb_TxPump();
        if ((HAL_GetTick() - start) > USB_TX_WAIT_MS){
            if (usb_stats.tx_dropped < 0xFFFFU) usb_stats.tx_dropped++;
            return;                                     // PC okumuyor: düşür
        }
    }

    memcpy(&tx_buf[tx_idx][tx_len], s, len);
    tx_len = (uint16_t)(tx_len + len);
}
