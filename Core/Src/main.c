#include <stdlib.h>
#include <stdint.h>

#include "bsp.h"
#include "pid.h"
#include "utils.h"

#define VIGA_HORIZON_DEG 165.0f
#define VIGA_MIN_DEG 80.0f
#define VIGA_MAX_DEG 250.0f

#define VIGA_CENTRO 28.0f
#define ERROR_RANGO_CENTRO 0.5f

#define MOTOR_DELAY_IN_MS_PER_DEGREE 10

Motor APP_motor = NULL;
Distancia APP_distancia = NULL;
PID_Controller APP_pid;

float distancia_cm = 0.0f;
float distancia_cm_filtrada = 0.0f;
float angulo_servo = 0.0f;

int main(void)
{
	BSP_Init();

	// K_u == 2.65, T_u ~ 7 seg => 1.59f, 0.46f, 1.40f
	PID_Init(
		&APP_pid,
		1.59f, 0.60f, 1.30f,
		0.06f, // El tiempo de muestreo del sensor de distancia es de 60ms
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

			BSP_MOTOR_SetAngle((uint16_t)angulo_servo, MOTOR_DELAY_IN_MS_PER_DEGREE);

			// Puesto para poder darme una idea visual de si la bola esta ~ en el centro
			BSP_led_distancia(distancia_cm_filtrada, VIGA_CENTRO, ERROR_RANGO_CENTRO);
		} else if (BSP_DISTANCIA_IsTimeout()) {
			BSP_DISTANCIA_Reset();
			filter_reset();
		}

		// En caso de conectar el USB, se puede enviar y recibir info
		if (USB_CMDIsReady()) {
			USB_ChangeCteKForPID(&APP_pid.kp, &APP_pid.ki, &APP_pid.kd);
		}
		USB_SendData(distancia_cm, distancia_cm_filtrada, angulo_servo);
	}
}
