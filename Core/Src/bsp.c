#include "bsp.h"

#include <stdio.h>
#include <string.h>

#include "stm32f4xx_hal.h"
#include "main.h"
#include "tim.h"
#include "usb_device.h"
#include "gpio.h"

#include "usbd_cdc_if.h"

#include "sg90.h"
#include "HC_SR04.h"

// Sensores y actuadores de la APP
extern Motor APP_motor;
extern Distancia APP_distancia;

#define HCSR04_MEASUREMENT_INTERVAL_MS 60
#define HCSR04_TIMEOUT_ECO_MS 80

#define SG90_MAX_ANGLE 270
#define SG90_PWM_MIN_PULSE 500
#define SG90_PWM_MAX_PULSE 2500
#define SG90_DELAY_IN_MS_PER_DEGREE 12

#define TELEMETRIA_MS 500

// Perifericos
HCSR04_HandleTypeDef hcsr04_medidor_dist;
SG90_HandleTypeDef sg90_servo_motor;

// Variables de estado
volatile uint32_t hcsr04_last_tick_read = 0;
volatile uint32_t hcsr04_start_tick = 0;
volatile bool hcsr04_is_measurement = false;

// Variables para la entrada y salida del USB
extern volatile uint8_t usb_cmd_ready;
extern char usb_cmd_line[];
volatile uint32_t last_tick_telemetria = 0;

void SystemClock_Config(void);
void Error_Handler(void);

// Funciones externas
BSP_State BSP_Init() {
	/* Reset of all peripherals, Initializes the Flash interface and the Systick. */
	HAL_Init();

	/* Configure the system clock */
	SystemClock_Config();

	/* Initialize all configured peripherals */
	MX_GPIO_Init();
	MX_TIM2_Init();
	MX_USB_DEVICE_Init();

	if (HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1) != HAL_OK) {
		return BSP_ERROR;
	}

	// Se inicializa el medidor de distancia
	hcsr04_medidor_dist.htim = &htim2;
	hcsr04_medidor_dist.IC_Channel = TIM_CHANNEL_2;
	hcsr04_medidor_dist.Trig_Pin = Trigger_Pin;
	hcsr04_medidor_dist.Trig_Port = Trigger_GPIO_Port;
	hcsr04_init(&hcsr04_medidor_dist);

	// Se inicializa el servo motor
	sg90_servo_motor.htim = &htim2;
	sg90_servo_motor.channel = TIM_CHANNEL_1;
	SG90_Init(&sg90_servo_motor, SG90_MAX_ANGLE, SG90_PWM_MIN_PULSE, SG90_PWM_MAX_PULSE);

	APP_distancia = (HCSR04_HandleTypeDef*)&hcsr04_medidor_dist;
	APP_motor = (SG90_HandleTypeDef*)&sg90_servo_motor;

	return BSP_OK;
}

// Funciones utilizadas para el servomotor SG90
void BSP_MOTOR_Update() {
	if (APP_motor == NULL) {
		Error_Handler();
	}

	SG90_Update_Angle((SG90_HandleTypeDef*)APP_motor);
}

bool BSP_MOTOR_IsMoving() {
	if (APP_motor == NULL) {
		Error_Handler();
	}

	bool is_moving = ((SG90_HandleTypeDef*)APP_motor)->is_moving;
	return is_moving;
}

void BSP_MOTOR_SetAngle(uint16_t angle) {
	if (APP_motor == NULL) {
		Error_Handler();
	}

	SG90_Set_Angle_Target((SG90_HandleTypeDef*)APP_motor, angle, SG90_DELAY_IN_MS_PER_DEGREE);
}

// Funciones utilizadas para el medidor de distancia ultrasonico HC-SR04
bool BSP_DISTANCIA_CanMeasure() {
	if (APP_distancia == NULL) {
		Error_Handler();
	}

	bool can_measure = !hcsr04_is_measurement &&
			(HAL_GetTick() - hcsr04_last_tick_read > HCSR04_MEASUREMENT_INTERVAL_MS);

	return can_measure;
}

void BSP_DISTANCIA_StartMeasurement() {
	if (APP_distancia == NULL) {
		Error_Handler();
	}

	hcsr04_is_measurement = true;
	hcsr04_start_tick = HAL_GetTick();
	hcsr04_start_measurement((HCSR04_HandleTypeDef*)APP_distancia);
}

bool BSP_DISTANCIA_IsDataRedy() {
	if (APP_distancia == NULL) {
		Error_Handler();
	}

	bool is_data_ready = hcsr04_is_data_ready((HCSR04_HandleTypeDef*)APP_distancia);

	return is_data_ready;
}

float BSP_DISTANCIA_GetDistance() {
	if (APP_distancia == NULL) {
		Error_Handler();
	}

	hcsr04_is_measurement = false;
	hcsr04_last_tick_read = HAL_GetTick();

	float distancia_cm = hcsr04_get_distance_cm((HCSR04_HandleTypeDef*)APP_distancia);

	return distancia_cm;
}

bool BSP_DISTANCIA_IsTimeout() {
	if (APP_distancia == NULL) {
		Error_Handler();
	}

	bool is_timeout = hcsr04_is_measurement
			&& ((HAL_GetTick() - hcsr04_start_tick) > HCSR04_TIMEOUT_ECO_MS);

	return is_timeout;
}

BSP_State BSP_DISTANCIA_Reset() {
	if (APP_distancia == NULL) {
		Error_Handler();
	}

	hcsr04_is_measurement = false;
	hcsr04_last_tick_read = HAL_GetTick();

	// Limpiar channel del timer
	TIM_HandleTypeDef* 	htim = ((HCSR04_HandleTypeDef*)APP_distancia)->htim;
	uint32_t            chanel = ((HCSR04_HandleTypeDef*)APP_distancia)->IC_Channel;
	if (HAL_TIM_IC_Stop_IT(htim, chanel) != HAL_OK) {
		return BSP_ERROR;
	}

	return BSP_OK;
}

void BSP_led_distancia(float distancia, float centro_viga, float error_tolerable) {
	if (distancia <= centro_viga + error_tolerable && distancia >= centro_viga - error_tolerable) {
		HAL_GPIO_WritePin(GPIOD, LD3_Pin, GPIO_PIN_RESET);
		HAL_GPIO_WritePin(GPIOD, LD6_Pin, GPIO_PIN_RESET);

		HAL_GPIO_WritePin(GPIOD, LD4_Pin, GPIO_PIN_SET);
		HAL_GPIO_WritePin(GPIOD, LD5_Pin, GPIO_PIN_SET);
	} else if (distancia < centro_viga - error_tolerable) {
		HAL_GPIO_WritePin(GPIOD, LD6_Pin, GPIO_PIN_RESET);
		HAL_GPIO_WritePin(GPIOD, LD4_Pin, GPIO_PIN_RESET);
		HAL_GPIO_WritePin(GPIOD, LD5_Pin, GPIO_PIN_RESET);

		HAL_GPIO_WritePin(GPIOD, LD3_Pin, GPIO_PIN_SET);
	} else if (distancia > centro_viga + error_tolerable) {
		HAL_GPIO_WritePin(GPIOD, LD3_Pin, GPIO_PIN_RESET);
		HAL_GPIO_WritePin(GPIOD, LD4_Pin, GPIO_PIN_RESET);
		HAL_GPIO_WritePin(GPIOD, LD5_Pin, GPIO_PIN_RESET);

		HAL_GPIO_WritePin(GPIOD, LD6_Pin, GPIO_PIN_SET);
	}
}

bool USB_CMDIsReady() {
	if (usb_cmd_ready) {
		usb_cmd_ready = 0U;

		return true;
	}

	return false;
}

void USB_ChangeCteKForPID(float *kp_curr, float *ki_curr, float *kd_curr) {
	char tx_msg[96];
	float val;
	float k1, k2, k3;
	int len = 0;

	if (sscanf(usb_cmd_line, "KP:%f", &val) == 1) {
		*kp_curr = val;
		len = snprintf(tx_msg, sizeof(tx_msg), "#OK KP=%.4f\r\n", *kp_curr);
	} else if (sscanf(usb_cmd_line, "KI:%f", &val) == 1)	{
		*ki_curr = val;
		len = snprintf(tx_msg, sizeof(tx_msg), "#OK KI=%.4f\r\n", *ki_curr);
	} else if (sscanf(usb_cmd_line, "KD:%f", &val) == 1)	{
		*kd_curr = val;
		len = snprintf(tx_msg, sizeof(tx_msg), "#OK KD=%.4f\r\n", *kd_curr);
	} else if (sscanf(usb_cmd_line, "PID:%f,%f,%f", &k1, &k2, &k3) == 3) {
		*kp_curr = k1;
		*ki_curr = k2;
		*kd_curr = k3;
		len = snprintf(tx_msg, sizeof(tx_msg),
					   "#OK KP=%.4f KI=%.4f KD=%.4f\r\n",
					   *kp_curr, *ki_curr, *kd_curr);
	} else {
		len = snprintf(tx_msg, sizeof(tx_msg), "#ERR CMD desconocido: %s\r\n", usb_cmd_line);
	}

	if (len > 0) {
		CDC_Transmit_FS((uint8_t *)tx_msg, (uint16_t)len);
	}
}

void USB_SendData(float distancia_cm, float distancia_cm_filtrada, float angulo_servo) {
	uint32_t curr_tick = HAL_GetTick();
	if ((curr_tick - last_tick_telemetria) >= TELEMETRIA_MS) {
		last_tick_telemetria = curr_tick;

		char tx_buf[96];
		int len = snprintf(tx_buf, sizeof(tx_buf),
						   "%.2f,%.2f,%.1f\r\n",
						   distancia_cm,
						   distancia_cm_filtrada,
						   angulo_servo);
		if (len > 0) {
			CDC_Transmit_FS((uint8_t *)tx_buf, (uint16_t)len);
		}
	}
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
	RCC_OscInitTypeDef RCC_OscInitStruct = {0};
	RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

	/** Configure the main internal regulator output voltage
	 */
	__HAL_RCC_PWR_CLK_ENABLE();
	__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

	/** Initializes the RCC Oscillators according to the specified parameters
	 * in the RCC_OscInitTypeDef structure.
	 */
	RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI | RCC_OSCILLATORTYPE_HSE;
	RCC_OscInitStruct.HSEState = RCC_HSE_ON;
	RCC_OscInitStruct.HSIState = RCC_HSI_ON;
	RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
	RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
	RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
	RCC_OscInitStruct.PLL.PLLM = 4;
	RCC_OscInitStruct.PLL.PLLN = 72;
	RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
	RCC_OscInitStruct.PLL.PLLQ = 3;
	if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
	{
		Error_Handler();
	}

	/** Initializes the CPU, AHB and APB buses clocks
	 */
	RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
	RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
	RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
	RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
	RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

	if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
	{
		Error_Handler();
	}
}

// Callback para realizar las mediciones del medidor de distancia
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim) {
	if (APP_distancia == NULL) return;

	hcsr04_tim_ic_callback((HCSR04_HandleTypeDef*)APP_distancia, htim);
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
	/* USER CODE BEGIN Error_Handler_Debug */
	/* User can add his own implementation to report the HAL error return state */
	__disable_irq();
	while (1)
	{
	}
	/* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
 * @brief  Reports the name of the source file and the source line number
 *         where the assert_param error has occurred.
 * @param  file: pointer to the source file name
 * @param  line: assert_param error line source number
 * @retval None
 */
void assert_failed(uint8_t *file, uint32_t line)
{
	/* USER CODE BEGIN 6 */
	/* User can add his own implementation to report the file name and line number,
	   ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
	/* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
