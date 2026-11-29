/*
 *  Node_Id.c
 */

#include "Node_Id.h"

node_id_t node_id = {0};


void NodeId_Read(void){
    node_id.jumper  = (HAL_GPIO_ReadPin(NODE_SEL_GPIO_Port, NODE_SEL_Pin) == GPIO_PIN_SET) ? 1U : 0U;
    node_id.index   = (node_id.jumper != 0U) ? NODE_INDEX_MIN : NODE_INDEX_MAX;
    node_id.address = (uint8_t)(NODE_UNIT_BASE + node_id.index);
}


uint8_t NodeId_Address(void){
    return node_id.address;
}
