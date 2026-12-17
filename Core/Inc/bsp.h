#ifndef __BSP_H
#define __BSP_H

#include <stdbool.h>
#include <stdint.h>

typedef void* Motor;
typedef void* Distancia;

typedef enum
{
  BSP_OK = 0,
  BSP_ERROR_ARG,
  BSP_ERROR
}BSP_State;

BSP_State BSP_Init();

void BSP_MOTOR_Update();
bool BSP_MOTOR_IsMoving();
void BSP_MOTOR_SetAngle(uint16_t angle, uint16_t speed_ms);

bool BSP_DISTANCIA_CanMeasure();
void BSP_DISTANCIA_StartMeasurement();
bool BSP_DISTANCIA_IsDataRedy();
float BSP_DISTANCIA_GetDistance();
bool BSP_DISTANCIA_IsTimeout();
BSP_State BSP_DISTANCIA_Reset();

void BSP_led_distancia(float distancia, float centro_viga, float error_tolerable);

bool USB_CMDIsReady();
void USB_ChangeCteKForPID(float *kp_curr, float *ki_curr, float *kd_curr);
void USB_SendData(float distancia_cm, float distancia_cm_filtrada, float angulo_servo);

#endif /* __BSP_H */
