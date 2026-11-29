/*
 *  Node_Id.h
 *  Test düğümü kimliği  --  PB0 jumper'ından adres çözümü
 *
 *  İki bluepill'e AYNI firmware yüklenir; kimliği PB0 belirler:
 *
 *      PB0 boş  (dahili pull-up)  -> Düğüm 1 -> adres 0x61
 *      PB0 GND'ye bağlı           -> Düğüm 2 -> adres 0x62
 *
 *  Jumper sadece açılışta okunur; değiştirildikten sonra RESET gerekir.
 */

#ifndef NODE_ID_H_
#define NODE_ID_H_

#include "main.h"

#define NODE_UNIT_BASE      0x60U               // Test düğümü adreslerinin başlangıcı
#define NODE_HOST_ADDR      0x02U               // PC (Docklight + F407 çevirici)
#define NODE_BROADCAST_ADDR 0xFFU               // Tüm node'lar

#define NODE_INDEX_MIN      1U
#define NODE_INDEX_MAX      2U

typedef struct{
    uint8_t jumper;                             // Ham PB0 seviyesi (1 = boş, 0 = GND)
    uint8_t index;                              // Düğüm sırası: 1 / 2
    uint8_t address;                            // CAN adresi (NODE_UNIT_BASE + index)
} node_id_t;

extern node_id_t node_id;

void    NodeId_Read(void);                      // PB0'ı oku, node_id yapısını doldur
uint8_t NodeId_Address(void);                   // Kısayol: CAN adresi

#endif /* NODE_ID_H_ */
