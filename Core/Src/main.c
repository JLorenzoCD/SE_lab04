#include <stdlib.h>
#include <stdint.h>

#include "bsp.h"
#include "pid.h"
#include "utils.h"

// #define USE_USB

#define VIGA_HORIZON_DEG 165.0f
#define VIGA_MIN_DEG 80.0f
#define VIGA_MAX_DEG 250.0f

#define VIGA_CENTRO 26.0f
#define ERROR_RANGO_CENTRO 2.10f

Motor APP_motor = NULL;
Distancia APP_distancia = NULL;
PID_Controller APP_pid;

float kp = -1.92f;
float ki = -0.663f;
float kd = -1.39f;
float distancia_cm = 0.0f;
float distancia_cm_filtrada = 0.0f;
float angulo_servo = 0.0f;

bool is_ball_in_center_range(float distancia);
bool is_servo_angle_near_horizontal(float angulo_servo);

int main(void)
{
	BSP_Init();

	// K_u >= -3.2, oscilacion de aprox 5.58 ~ 6 seg
	PID_Init(
		&APP_pid,
		kp, ki, kd,
		0.06f,
		VIGA_MIN_DEG - VIGA_HORIZON_DEG, VIGA_MAX_DEG - VIGA_HORIZON_DEG,
		-60.0f, 60.0f);
	// Distancia hasta el centro
	PID_SetTarget(&APP_pid, VIGA_CENTRO);

	while (1)
	{
		BSP_MOTOR_Update();

		if (BSP_DISTANCIA_CanMeasure()) {
			BSP_DISTANCIA_StartMeasurement();
		}
		else if (BSP_DISTANCIA_IsDataRedy()) {
			distancia_cm = BSP_DISTANCIA_GetDistance();
			distancia_cm_filtrada = filter_distance_cm(distancia_cm);
			float delta = PID_Compute(
				&APP_pid,
				distancia_cm_filtrada);
			angulo_servo = VIGA_HORIZON_DEG + delta;

			if (angulo_servo < VIGA_MIN_DEG) {
				angulo_servo = VIGA_MIN_DEG;
			}
			if (angulo_servo > VIGA_MAX_DEG) {
				angulo_servo = VIGA_MAX_DEG;
			}

			if (
				is_ball_in_center_range(distancia_cm_filtrada) &&
				is_servo_angle_near_horizontal(angulo_servo)
			) {
				BSP_MOTOR_SetAngle((uint16_t)VIGA_HORIZON_DEG);
			} else {
				BSP_MOTOR_SetAngle((uint16_t)angulo_servo);
			}

			BSP_led_distancia(distancia_cm_filtrada, VIGA_CENTRO, ERROR_RANGO_CENTRO);
		} else if (BSP_DISTANCIA_IsTimeout()) {
			BSP_DISTANCIA_Reset();
			filter_reset();
		}

#ifdef USE_USB
		if (USB_CMDIsReady()) {
			USB_ChangeCteKForPID(&kp, &ki, &kd);
		}

		USB_SendData(distancia_cm, distancia_cm_filtrada, angulo_servo);
#endif
	}
}

bool is_ball_in_center_range(float distancia) {
	if (
		distancia <= VIGA_CENTRO + ERROR_RANGO_CENTRO &&
		distancia >= VIGA_CENTRO - ERROR_RANGO_CENTRO
	) {
		return true;
	}

	return false;
}

bool is_servo_angle_near_horizontal(float angulo_servo) {
	if (
		angulo_servo <= VIGA_HORIZON_DEG + 5.0f &&
		angulo_servo >= VIGA_HORIZON_DEG - 5.0f
	) {
		return true;
	}

	return false;
}
