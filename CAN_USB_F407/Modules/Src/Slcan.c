/*
 *  Slcan.c
 */

#include "Slcan.h"
#include "Can_Bx.h"
#include "Usb_Cdc.h"
#include "Launching.h"

static void    ParseLine(const char *c, uint8_t len);
static uint8_t ParseFrame(const char *c, uint8_t len);
static uint8_t ParseHex(const char *s, uint8_t n, uint32_t *out);
static int8_t  HexValue(char c);
static void    SendFlags(void);
static void    ReplyOk(void);
static void    ReplyError(void);

static const char HEX_CHARS[] = "0123456789ABCDEF";

/*
 *  APB1 = 36 MHz, 18 tq ailesi (Grid_IO_Board ile aynı).
 *  0 = desteklenmiyor.
 */
static const uint16_t prescaler_table[SLCAN_BITRATE_COUNT] = {
    [SLCAN_BITRATE_10K]  = 200U,
    [SLCAN_BITRATE_20K]  = 100U,
    [SLCAN_BITRATE_50K]  = 40U,
    [SLCAN_BITRATE_100K] = 20U,
    [SLCAN_BITRATE_125K] = 16U,
    [SLCAN_BITRATE_250K] = 8U,
    [SLCAN_BITRATE_500K] = 4U,
    [SLCAN_BITRATE_800K] = 0U,                          // 36M / 18 / 800k = 2,5
    [SLCAN_BITRATE_1M]   = 2U,
};

static char    line[SLCAN_LINE_MAX];
static uint8_t line_len = 0;
static uint8_t line_overflow = 0;                       // 1 = satır çok uzun, CR'ye kadar at


void Slcan_Init(void){
    line_len      = 0;
    line_overflow = 0;
    bridge.can.bitrate = SLCAN_BITRATE_DEFAULT;
}


/*
 *  Byte'ları satıra toplar; CR veya LF gelince satırı işler.
 *  Docklight CR+LF gönderirse LF boş satır olur ve yok sayılır.
 */
void Slcan_Task(void){
    uint8_t ch;

    while (Usb_ReadByte(&ch)){
        if ((ch == '\r') || (ch == '\n')){
            if (!line_overflow){
                ParseLine(line, line_len);
            }
            line_len      = 0;
            line_overflow = 0;
        }
        else if (line_len < (SLCAN_LINE_MAX - 1U)){
            line[line_len++] = (char)ch;
        }
        else{
            line_overflow = 1;
        }
    }
}


/* --- Komut ayrıştırma ------------------------------------------------- */

static void ParseLine(const char *c, uint8_t len){
    uint8_t idx;

    if (len == 0U) return;

    switch (c[0]){

        case 'S':
            if (can_bus.is_open || (len != 2U) || (c[1] < '0') || (c[1] > '8')){
                ReplyError();
                break;
            }
            idx = (uint8_t)(c[1] - '0');
            if (prescaler_table[idx] == 0U){
                ReplyError();
                break;
            }
            bridge.can.bitrate = idx;
            ReplyOk();
            break;

        case 'O':
        case 'L':
            if (can_bus.is_open ||
                !CAN_BusOpen(prescaler_table[bridge.can.bitrate],
                             (c[0] == 'L') ? CAN_BUS_SILENT : CAN_BUS_NORMAL)){
                ReplyError();
                break;
            }
            ReplyOk();
            break;

        case 'C':
            CAN_BusClose();
            ReplyOk();
            break;

        case 'V':
            Usb_Write(SLCAN_VERSION "\r", (uint16_t)(sizeof(SLCAN_VERSION)));
            break;

        case 'N':
            Usb_Write(SLCAN_SERIAL "\r", (uint16_t)(sizeof(SLCAN_SERIAL)));
            break;

        case 'F':
            SendFlags();
            break;

        case 't':
        case 'T':
        case 'r':
        case 'R':
            if (!ParseFrame(c, len)){
                ReplyError();
                break;
            }
            Usb_Write(((c[0] == 'T') || (c[0] == 'R')) ? "Z\r" : "z\r", 2U);
            break;

        default:
            ReplyError();
            break;
    }
}


/*
 *  t/T/r/R satırını frame'e çevirip TX ring'e koyar.
 *  Silent modda gönderim yasaktır: dinleyici hatta asla bit basmamalı.
 *
 *  Dönüş: 1 = kuyruğa alındı, 0 = format hatası / kanal kapalı / kuyruk dolu.
 */
static uint8_t ParseFrame(const char *c, uint8_t len){
    can_frame_t f = {0};
    uint8_t     id_len;
    uint32_t    value;

    if (!can_bus.is_open || (can_bus.mode == CAN_BUS_SILENT)) return 0U;

    f.ide  = ((c[0] == 'T') || (c[0] == 'R')) ? 1U : 0U;
    f.rtr  = ((c[0] == 'r') || (c[0] == 'R')) ? 1U : 0U;
    id_len = f.ide ? 8U : 3U;

    if (len < (uint8_t)(2U + id_len)) return 0U;

    if (!ParseHex(&c[1], id_len, &f.id)) return 0U;
    if (f.ide  && (f.id > 0x1FFFFFFFU))   return 0U;
    if (!f.ide && (f.id > 0x7FFU))        return 0U;

    if (!ParseHex(&c[1U + id_len], 1U, &value) || (value > 8U)) return 0U;
    f.dlc = (uint8_t)value;

    if (f.rtr){
        if (len != (uint8_t)(2U + id_len)) return 0U;
    }
    else{
        if (len != (uint8_t)(2U + id_len + (f.dlc * 2U))) return 0U;

        for (uint8_t i = 0; i < f.dlc; i++){
            if (!ParseHex(&c[2U + id_len + (i * 2U)], 2U, &value)) return 0U;
            f.data[i] = (uint8_t)value;
        }
    }

    if (!CAN_Post(&f)) return 0U;

    bridge.comm.tx_frames++;
    bridge.led.tx_pulse = 1;
    return 1U;
}


static int8_t HexValue(char c){
    if ((c >= '0') && (c <= '9')) return (int8_t)(c - '0');
    if ((c >= 'A') && (c <= 'F')) return (int8_t)(c - 'A' + 10);
    if ((c >= 'a') && (c <= 'f')) return (int8_t)(c - 'a' + 10);
    return -1;
}


static uint8_t ParseHex(const char *s, uint8_t n, uint32_t *out){
    uint32_t v = 0;

    for (uint8_t i = 0; i < n; i++){
        int8_t h = HexValue(s[i]);
        if (h < 0) return 0U;
        v = (v << 4) | (uint32_t)h;
    }
    *out = v;
    return 1U;
}


/* --- Cevaplar --------------------------------------------------------- */

static void ReplyOk(void){
    char r = SLCAN_CHAR_OK;
    Usb_Write(&r, 1U);
}


static void ReplyError(void){
    char r = SLCAN_CHAR_ERR;
    Usb_Write(&r, 1U);
}


/* Taşma bayrakları okununca sıfırlanır (Lawicel davranışı) */
static void SendFlags(void){
    static uint16_t last_rx_dropped = 0;
    static uint16_t last_tx_dropped = 0;
    uint8_t flags = 0;
    char    r[4];

    if (can_stats.rx_dropped != last_rx_dropped) flags |= SLCAN_FLAG_RX_FULL;
    if (can_stats.tx_dropped != last_tx_dropped) flags |= SLCAN_FLAG_TX_FULL;
    if (can_stats.error_warning)                 flags |= SLCAN_FLAG_ERR_WARNING;
    if (can_stats.error_passive)                 flags |= SLCAN_FLAG_ERR_PASSIVE;
    if (can_stats.bus_off)                       flags |= SLCAN_FLAG_BUS_OFF;

    last_rx_dropped = can_stats.rx_dropped;
    last_tx_dropped = can_stats.tx_dropped;

    r[0] = 'F';
    r[1] = HEX_CHARS[(flags >> 4) & 0x0FU];
    r[2] = HEX_CHARS[flags & 0x0FU];
    r[3] = SLCAN_CHAR_OK;
    Usb_Write(r, 4U);
}


/* --- CAN -> PC -------------------------------------------------------- */

/*
 *  Can_Bx'in weak tanımını ezer. Main loop context'inde çalışır.
 *  Format:  t iii l dd..  /  T iiiiiiii l dd..  (boşluksuz, sonda CR)
 */
void CAN_RxHandler(const can_frame_t *f){
    char    s[32];
    uint8_t n = 0;

    if (f->ide){
        s[n++] = f->rtr ? 'R' : 'T';
        for (int8_t i = 7; i >= 0; i--) s[n++] = HEX_CHARS[(f->id >> (i * 4)) & 0x0FU];
    }
    else{
        s[n++] = f->rtr ? 'r' : 't';
        for (int8_t i = 2; i >= 0; i--) s[n++] = HEX_CHARS[(f->id >> (i * 4)) & 0x0FU];
    }

    s[n++] = HEX_CHARS[f->dlc & 0x0FU];

    if (!f->rtr){
        for (uint8_t i = 0; i < f->dlc; i++){
            s[n++] = HEX_CHARS[(f->data[i] >> 4) & 0x0FU];
            s[n++] = HEX_CHARS[f->data[i] & 0x0FU];
        }
    }
    s[n++] = SLCAN_CHAR_OK;

    Usb_Write(s, n);

    bridge.comm.rx_frames++;
    bridge.led.rx_pulse = 1;
}
