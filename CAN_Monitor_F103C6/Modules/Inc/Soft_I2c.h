/*
 *  Soft_I2c.h
 *  Yazılımsal (bit-bang) I2C master  --  sadece yazma
 *
 *  Neden yazılımsal?
 *      STM32F103C6 (low-density) üzerinde yalnızca I2C1 vardır:
 *      PB6/PB7 veya remap ile PB8/PB9. PB8/PB9 CAN'e ayrıldığı için ekran
 *      PB10/PB11'e bağlandı; bu pinler C6'da donanım I2C'si DEĞİLDİR.
 *
 *  Pinler CubeMX'te open-drain çıkış olarak ayarlanır (OLED_SCL / OLED_SDA).
 *  Pull-up dirençleri SSD1306 modülünün üzerindedir.
 *
 *  Hız: SOFT_I2C_DELAY ile ayarlanır; 72 MHz'de yaklaşık 300-400 kHz.
 *  Tam ekran (1024 byte) ~30 ms sürer; bu yüzden ekran sayfa sayfa
 *  (128 byte, ~4 ms) gönderilir.
 */

#ifndef SOFT_I2C_H_
#define SOFT_I2C_H_

#include "main.h"

#define SOFT_I2C_DELAY      4U                  // Yarım periyot bekleme döngüsü

typedef struct{
    uint16_t nack_count;                        // Cevap vermeyen yazma sayısı
} soft_i2c_stats_t;

extern soft_i2c_stats_t soft_i2c_stats;

void    SoftI2c_Init(void);                     // Hattı boşta (SCL = SDA = 1) bırak
uint8_t SoftI2c_Write(uint8_t addr7, uint8_t control,
                      const uint8_t *data, uint16_t len);   // 1 = tüm byte'lar ACK aldı

#endif /* SOFT_I2C_H_ */
