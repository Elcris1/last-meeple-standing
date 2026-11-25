// Solo visual: este chip no simula nada.
// Adaptador USB-ESP01 del kit (switch en UART), usado como regulador de 3V3
// y para leer el TX del ESP-01. El ESP-01 NO va pinchado en el: va en la
// breadboard, y desde el conector amarillo salen 3V3, GND y el hueco TX.
#include "wokwi-api.h"

void chip_init(void) {}
