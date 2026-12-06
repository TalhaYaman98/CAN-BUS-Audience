/*
 *  Soft_I2c.c
 */

#include "Soft_I2c.h"

soft_i2c_stats_t soft_i2c_stats = {0};

/* HAL_GPIO_WritePin yerine doğrudan BSRR/BRR: bit-bang için belirgin şekilde hızlı */
#define SCL_HIGH()   (OLED_SCL_GPIO_Port->BSRR = OLED_SCL_Pin)
#define SCL_LOW()    (OLED_SCL_GPIO_Port->BRR  = OLED_SCL_Pin)
#define SDA_HIGH()   (OLED_SDA_GPIO_Port->BSRR = OLED_SDA_Pin)  // Open-drain: hattı bırakır
#define SDA_LOW()    (OLED_SDA_GPIO_Port->BRR  = OLED_SDA_Pin)
#define SDA_READ()   ((OLED_SDA_GPIO_Port->IDR & OLED_SDA_Pin) != 0U)

static void    I2c_Delay(void);
static void    I2c_Start(void);
static void    I2c_Stop(void);
static uint8_t I2c_WriteByte(uint8_t b);


static void I2c_Delay(void){
    for (volatile uint8_t i = 0; i < SOFT_I2C_DELAY; i++){
        __NOP();
    }
}


static void I2c_Start(void){
    SDA_HIGH();
    SCL_HIGH();
    I2c_Delay();
    SDA_LOW();                                          // SCL yüksekken SDA düşer -> START
    I2c_Delay();
    SCL_LOW();
}


static void I2c_Stop(void){
    SDA_LOW();
    I2c_Delay();
    SCL_HIGH();
    I2c_Delay();
    SDA_HIGH();                                         // SCL yüksekken SDA yükselir -> STOP
    I2c_Delay();
}


/* MSB önce 8 bit, ardından 9. saatte slave'in ACK'ini oku. Dönüş: 1 = ACK */
static uint8_t I2c_WriteByte(uint8_t b){
    uint8_t ack;

    for (uint8_t i = 0; i < 8U; i++){
        if (b & 0x80U) SDA_HIGH(); else SDA_LOW();
        b <<= 1;
        I2c_Delay();
        SCL_HIGH();
        I2c_Delay();
        SCL_LOW();
    }

    SDA_HIGH();                                         // Hattı slave'e bırak
    I2c_Delay();
    SCL_HIGH();
    I2c_Delay();
    ack = SDA_READ() ? 0U : 1U;                         // ACK = slave SDA'yı çeker
    SCL_LOW();

    return ack;
}


void SoftI2c_Init(void){
    SDA_HIGH();
    SCL_HIGH();
    I2c_Stop();                                         // Yarım kalmış bir transferi temizle
}


/*
 *  START | addr+W | control | data... | STOP
 *  SSD1306 için control: 0x00 = komut akışı, 0x40 = veri akışı.
 */
uint8_t SoftI2c_Write(uint8_t addr7, uint8_t control, const uint8_t *data, uint16_t len){
    uint8_t ok = 1;

    I2c_Start();

    if (!I2c_WriteByte((uint8_t)(addr7 << 1))){
        ok = 0;                                         // Cihaz yok: veriyi boşuna basma
    }
    else{
        ok &= I2c_WriteByte(control);
        for (uint16_t i = 0; i < len; i++){
            ok &= I2c_WriteByte(data[i]);
        }
    }

    I2c_Stop();

    if (!ok){
        if (soft_i2c_stats.nack_count < 0xFFFFU) soft_i2c_stats.nack_count++;
    }
    return ok;
}
