/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <stdbool.h>
#include <math.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static bool     joy_pressed_prev  = false;
static uint32_t joy_press_start_ts= 0;
static bool home_freeze  = false;      /* 1 = ignorăm axe după HOME */
static uint32_t home_ts = 0;           /* momentul când am făcut HOME */
#define HOME_FREEZE_MS   300           /* cât timp ignorăm axe (ms)  */

#define BTN_DEBOUNCE_MS       50     /* filtrare bounce  */
#define BTN_LONG_PRESS_MS   2000     /* 5 s = long press */
#define LOOP_DT            0.01f
#define MAX_SPEED_DPS      90.0f
#define SERVO_MIN_US       500
#define SERVO_MAX_US       2500
#define SERVO_CENTER_DEG   90.0f
#define JOY_DEADBAND_ADC   50      /* ±50 ADC (~0,6 %) în jurul centrului */
#define JOY_MAX_ADC        4095.0f
#define JOY_RANGE_DEG      90.0f

#define CALIB_FLASH_ADDR  0x0800FC00U      /* pagina 63 (64 kB device) */
#define CALIB_MAGIC       0xA5A5A5A5U

static void calib_load_from_flash(void);
static void calib_save_to_flash (void);

volatile uint16_t adc_buf[2];
uint16_t adc_raw_x, adc_raw_y;
/* centre autocalibrate ale joystick-ului */
static uint16_t joy_center_x = 2048;
static uint16_t joy_center_y = 2048;
float pan_zero_deg   = SERVO_CENTER_DEG;
float tilt_zero_deg  = SERVO_CENTER_DEG;
float pan_target_deg = SERVO_CENTER_DEG;
float tilt_target_deg= SERVO_CENTER_DEG;

#ifndef JOYSTICK_Pin          /* dacă nu există deja în main.h */
#define JOYSTICK_Pin        GPIO_PIN_0   /* PB0 */
#define JOYSTICK_GPIO_Port  GPIOB
#endif
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);

/* USER CODE BEGIN PFP */
static void set_servo_deg (TIM_HandleTypeDef*, uint32_t, float);
static void read_joystick (void);
static void handle_joy_button(void);
static void process_axes  (void);
static void calibrate_joystick_center(void);
/* USER CODE END PFP */


/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();

  /* USER CODE BEGIN 2 */
HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adc_buf, 2);
HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);
calibrate_joystick_center();           /* citeşte centru joystick            */
calib_load_from_flash();               /* ← adaugă: restore Pan/Tilt zero    */
set_servo_deg(&htim2, TIM_CHANNEL_1, pan_target_deg);    /* PAN  pe PA0  */
set_servo_deg(&htim2, TIM_CHANNEL_2, tilt_target_deg);   /* TILT pe PA1  */

printf("\r\n=== GIMBAL – JOYSTICK → MG996R (±90°) ===\r\n");

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
while (1)
{
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // check_user_button();        /* PC13 -> memorare zero */
    handle_joy_button();     /* detectează short / long press */

read_joystick();
process_axes();
set_servo_deg(&htim2, TIM_CHANNEL_1, pan_target_deg);    /* PAN  pe PA0  */
set_servo_deg(&htim2, TIM_CHANNEL_2, tilt_target_deg);   /* TILT pe PA1  */

HAL_Delay(10);            /* 100 Hz */


  /* USER CODE END 3 */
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
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
static void set_servo_deg(TIM_HandleTypeDef *htim,
                          uint32_t channel,
                          float    deg)
{
    if (deg < 0.0f)   deg = 0.0f;
    if (deg > 180.0f) deg = 180.0f;
    uint16_t pulse = (uint16_t)(
        ((deg / 180.0f) * (SERVO_MAX_US - SERVO_MIN_US)) + SERVO_MIN_US);
    __HAL_TIM_SET_COMPARE(htim, channel, pulse);
}


static void read_joystick(void)
{
    /* X = PA2 (ADC_CH2),  Y = PA3 (ADC_CH3)  – vezi schema fizică */
    adc_raw_x = adc_buf[0];   /* joystick stânga/dreapta */
    adc_raw_y = adc_buf[1];   /* joystick sus/jos        */
}
static void handle_joy_button(void)
{
    bool raw = (HAL_GPIO_ReadPin(JOYSTICK_GPIO_Port,
                                 JOYSTICK_Pin) == GPIO_PIN_RESET); // LOW = apăsat

    /* front ↓ */
    if (raw && !joy_pressed_prev &&
        HAL_GetTick() - joy_press_start_ts > BTN_DEBOUNCE_MS)
    {
        joy_press_start_ts = HAL_GetTick();
    }

    /* front ↑ */
    if (!raw && joy_pressed_prev &&
        HAL_GetTick() - joy_press_start_ts > BTN_DEBOUNCE_MS)
    {
        uint32_t held = HAL_GetTick() - joy_press_start_ts;
        if (held >= BTN_LONG_PRESS_MS) {                 /* LONG press */
            pan_target_deg  = pan_zero_deg;
            tilt_target_deg = tilt_zero_deg;
            home_freeze = true;                       /* << nou */
            home_ts     = HAL_GetTick();
            printf("[JOY] long press (%lus) → HOME\r\n", held/1000);
        } else {                                         /* SHORT press */
            pan_zero_deg  = pan_target_deg;
            tilt_zero_deg = tilt_target_deg;
            calib_save_to_flash();          /* scrie în Flash */
            printf("[JOY] short press (%lums) → ZERO saved\r\n", held);
        }
    }
    joy_pressed_prev = raw;
}
/* ------------------------------------------------------------------------- */
static void calibrate_joystick_center(void)
{
    uint32_t sum_x = 0, sum_y = 0;
    const uint16_t samples = 100;

    HAL_Delay(20);                       /* lasă DMA să aducă primele valori */
    for (uint16_t i = 0; i < samples; ++i)
    {
        sum_x += adc_buf[0];
        sum_y += adc_buf[1];
        HAL_Delay(2);
    }
    joy_center_x = sum_x / samples;
    joy_center_y = sum_y / samples;

    printf("[CAL] Joy centre  X=%u  Y=%u\r\n", joy_center_x, joy_center_y);
}


 static void process_axes(void)
 {
    /* (corp vechi) … */
    /* mică pauză după HOME */
    if (home_freeze && (HAL_GetTick() - home_ts < HOME_FREEZE_MS))
        return;
    home_freeze = false;

    /* deviația față de centrul autocalibrat */
    int16_t dx = (int16_t)adc_raw_x - (int16_t)joy_center_x;
    int16_t dy = (int16_t)adc_raw_y - (int16_t)joy_center_y;

    /* ── PAN: stânga / dreapta ────────────────────────────── */
    float v_pan = 0.0f;
    if (abs(dx) > JOY_DEADBAND_ADC)
    {
        float n = (dx < 0) ? (-(float)dx) / (float)joy_center_x
                           :  ((float)dx) / (4095.0f - joy_center_x);
        v_pan = (dx < 0 ? -1.0f : 1.0f) * n * MAX_SPEED_DPS;
    }
    pan_target_deg += v_pan * LOOP_DT;

    /* ── TILT: sus / jos (Y invers față de X) ─────────────── */
    float v_tilt = 0.0f;
    if (abs(dy) > JOY_DEADBAND_ADC)
    {
        float n = (dy < 0) ? (-(float)dy) / (float)joy_center_y
                           :  ((float)dy) / (4095.0f - joy_center_y);
        v_tilt = (dy < 0 ? 1.0f : -1.0f) * n * MAX_SPEED_DPS;
    }
    tilt_target_deg += v_tilt * LOOP_DT;

    /* limite ±90° față de zero-urile salvate */
    float e_pan  = pan_target_deg  - pan_zero_deg;
    float e_tilt = tilt_target_deg - tilt_zero_deg;

    if ( e_pan  >  JOY_RANGE_DEG) pan_target_deg  = pan_zero_deg + JOY_RANGE_DEG;
    if ( e_pan  < -JOY_RANGE_DEG) pan_target_deg  = pan_zero_deg - JOY_RANGE_DEG;
    if ( e_tilt >  JOY_RANGE_DEG) tilt_target_deg = tilt_zero_deg + JOY_RANGE_DEG;
    if ( e_tilt < -JOY_RANGE_DEG) tilt_target_deg = tilt_zero_deg - JOY_RANGE_DEG;
 }

/* ========================================================================== */
/*  FLASH  – save / load Pan & Tilt zero                                       */
/* ========================================================================== */
static void calib_save_to_flash(void)
{
    HAL_FLASH_Unlock();

    /* 1) şterge pagina 63 */
    FLASH_EraseInitTypeDef ers;
    ers.TypeErase   = FLASH_TYPEERASE_PAGES;
    ers.PageAddress = CALIB_FLASH_ADDR;
    ers.NbPages     = 1;

    uint32_t err;
    HAL_FLASHEx_Erase(&ers, &err);

    /* 2) scrie magic + două float-uri */
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, CALIB_FLASH_ADDR,
                      CALIB_MAGIC);
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, CALIB_FLASH_ADDR + 4,
                      *(uint32_t*)&pan_zero_deg);
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, CALIB_FLASH_ADDR + 8,
                      *(uint32_t*)&tilt_zero_deg);

    HAL_FLASH_Lock();
    printf("[FLASH] Zero stored: Pan %.1f°, Tilt %.1f°\r\n",
           pan_zero_deg, tilt_zero_deg);
}

static void calib_load_from_flash(void)
{
    uint32_t magic = *(uint32_t*)CALIB_FLASH_ADDR;

    if (magic == CALIB_MAGIC)
    {
        pan_zero_deg  = *(float*)(CALIB_FLASH_ADDR + 4);
        tilt_zero_deg = *(float*)(CALIB_FLASH_ADDR + 8);
        printf("[FLASH] Zero restored: Pan %.1f°, Tilt %.1f°\r\n",
               pan_zero_deg, tilt_zero_deg);
    }
    else
    {
        printf("[FLASH] No calib found – using defaults.\r\n");
    }
}

static void user_calibrate_zero(void)
{
    pan_zero_deg  = pan_target_deg;
    tilt_zero_deg = tilt_target_deg;

    printf("[USER] Zero calibrated. Pan=%.1f°, Tilt=%.1f°\r\n",
           pan_zero_deg, tilt_zero_deg);
}


/* USER CODE END 4 */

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

#ifdef  USE_FULL_ASSERT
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
