/*
 * OLED_Driver.h
 *
 *  Created on: 2026. okt. 21.
 *      Author: Benjamin
 */

#ifndef OLED_DRIVER_H_
#define OLED_DRIVER_H_

#include "types.h"

typedef enum eOledMode
{
    OledMode_Off,
    OledMode_On
} dtOledMode;

extern void OLED_Driver_Runnable(void);
extern void OLED_Driver_Set(dtOledMode mode);
extern uint8 OLED_Driver_Running(void);
extern void OLED_Driver_PutString(uint8 *string);
extern void OLED_Driver_InverseSection(uint8 line_number, uint8 start, uint8 end);
extern void OLED_Driver_CopyArrayToBuf(uint8 row, uint8 column, const uint8 *const array, uint8 array_width, uint8 array_height);
extern void OLED_Driver_ClearBuffer(void);

#endif /* OLED_DRIVER_H_ */
