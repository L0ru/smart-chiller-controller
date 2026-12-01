// Smart Chiller Controller V1.7
// STM32 NUCLEO-C031C6
// GPIO, ADC, PWM, UART, Buttons
// Compressor Anti-Short-Cycling Protection
// Sensor Fault Detection and Software Fault Injection

#include <stm32c0xx_hal.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

// ==================================================
// SYSTEM CONFIGURATION
// ==================================================

#define NTC_BETA                 3950.0f
#define ADC_MAX                  4095.0f
#define PWM_PERIOD               1000U

#define ALARM_THRESHOLD          20.0f

#define TARGET_MIN               2.0f
#define TARGET_MAX               15.0f
#define TARGET_STEP              0.5f

#define HYSTERESIS               2.0f
#define DEBOUNCE_MS              30U
#define CONTROL_INTERVAL_MS      1000U
#define COMPRESSOR_MIN_OFF_MS    10000U

#define FAULT_SWITCH_PORT        GPIOA
#define FAULT_SWITCH_PIN         GPIO_PIN_9

// ==================================================
// PERIPHERAL HANDLES
// ==================================================

static UART_HandleTypeDef huart2;
static ADC_HandleTypeDef hadc1;
static TIM_HandleTypeDef htim3;

// ==================================================
// DATA STRUCTURES
// ==================================================

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t pin;

    GPIO_PinState lastReading;
    GPIO_PinState stableState;

    uint32_t lastChange;

} Button;

typedef struct
{
    bool status;
    uint32_t offTime;

} Compressor;

// ==================================================
// BUTTON CONFIGURATION
// ==================================================

static Button increaseButton =
{
    GPIOA,
    GPIO_PIN_10,
    GPIO_PIN_SET,
    GPIO_PIN_SET,
    0
};

static Button decreaseButton =
{
    GPIOB,
    GPIO_PIN_10,
    GPIO_PIN_SET,
    GPIO_PIN_SET,
    0
};

// ==================================================
// FUNCTION PROTOTYPES
// ==================================================

static void clock_init(void);
static void led_init(void);
static void uart_init(void);
static void adc_init(void);
static void timer_init(void);
static void buttons_init(void);
static void fault_switch_init(void);

static void require_ok(HAL_StatusTypeDef status);
static void debug_print(const char *message);

static bool buttonPressed(Button *button);
static bool isFaultInjected(void);

static bool readTemperature(
    float *temperature,
    uint32_t *adcValue
);

static int calculateFanSpeed(float difference);
static bool isHighTemperature(float temperature);

static void updateCompressor(
    Compressor *compressor,
    float difference,
    bool sensorFault,
    uint32_t now
);

static uint32_t getProtectionRemaining(
    const Compressor *compressor,
    uint32_t now
);

// ==================================================
// MAIN APPLICATION
// ==================================================

int main(void)
{
    HAL_Init();

    clock_init();
    led_init();
    uart_init();
    adc_init();
    timer_init();
    buttons_init();
    fault_switch_init();

    require_ok(
        HAL_TIM_PWM_Start(
            &htim3,
            TIM_CHANNEL_1
        )
    );

    float waterTemperature = 0.0f;
    float targetTemperature = 5.0f;

    bool highTemperatureAlarm = false;
    bool sensorFault = false;
    bool adcFault = false;
    bool injectedFault = false;
    bool previousInjectedFault = false;

    int fanSpeed = 0;

    unsigned long cycle = 0;
    uint32_t adcValue = 0;

    char message[300];

    Compressor compressor =
    {
        .status = false,
        .offTime = HAL_GetTick()
    };

    debug_print(
        "\r\n"
        "================================\r\n"
        "SMART CHILLER CONTROLLER V1.7\r\n"
        "STM32 NUCLEO-C031C6\r\n"
        "================================\r\n"
        "System initialized\r\n"
        "Compressor protection: ENABLED\r\n"
        "Minimum OFF time: 10 seconds\r\n"
        "Sensor fault detection: ENABLED\r\n"
        "Software fault injection: ENABLED\r\n"
        "OLED interface: DISABLED\r\n"
        "================================\r\n\r\n"
    );

    uint32_t lastControl =
        HAL_GetTick() - CONTROL_INTERVAL_MS;

    // ==============================================
    // MAIN CONTROL LOOP
    // ==============================================

    while (1)
    {
        bool targetChanged = false;

        // Increase target temperature

        if (buttonPressed(&increaseButton))
        {
            if (targetTemperature < TARGET_MAX)
            {
                targetTemperature += TARGET_STEP;

                targetChanged = true;

                debug_print(
                    "TARGET INCREASED\r\n"
                );
            }
        }

        // Decrease target temperature

        if (buttonPressed(&decreaseButton))
        {
            if (targetTemperature > TARGET_MIN)
            {
                targetTemperature -= TARGET_STEP;

                targetChanged = true;

                debug_print(
                    "TARGET DECREASED\r\n"
                );
            }
        }

        // Read fault injection switch

        injectedFault = isFaultInjected();

        bool faultChanged =
            injectedFault != previousInjectedFault;

        if (faultChanged)
        {
            if (injectedFault)
            {
                debug_print(
                    "FAULT INJECTION ACTIVATED\r\n"
                );
            }
            else
            {
                debug_print(
                    "FAULT INJECTION DEACTIVATED\r\n"
                );
            }

            previousInjectedFault = injectedFault;
        }

        uint32_t now = HAL_GetTick();

        // Run control periodically or when an input changes

        if (
            now - lastControl >= CONTROL_INTERVAL_MS ||
            targetChanged ||
            faultChanged
        )
        {
            lastControl = now;

            // Read the actual temperature sensor

            adcFault = !readTemperature(
                &waterTemperature,
                &adcValue
            );

            // Combine ADC faults and injected faults

            sensorFault = adcFault || injectedFault;

            now = HAL_GetTick();

            float difference = 0.0f;

            // ======================================
            // TEMPERATURE CONTROL
            // ======================================

            if (sensorFault)
            {
                fanSpeed = 0;

                highTemperatureAlarm = false;
            }
            else
            {
                difference =
                    waterTemperature - targetTemperature;

                fanSpeed =
                    calculateFanSpeed(difference);

                highTemperatureAlarm =
                    isHighTemperature(waterTemperature);
            }

            // ======================================
            // COMPRESSOR CONTROL
            // ======================================

            updateCompressor(
                &compressor,
                difference,
                sensorFault,
                now
            );

            uint32_t remainingMs =
                getProtectionRemaining(
                    &compressor,
                    now
                );

            unsigned long remainingSeconds =
                (remainingMs + 999U) / 1000U;

            // ======================================
            // HARDWARE OUTPUTS
            // ======================================

            // Compressor LED

            HAL_GPIO_WritePin(
                GPIOA,
                GPIO_PIN_5,
                compressor.status
                    ? GPIO_PIN_SET
                    : GPIO_PIN_RESET
            );

            // Fan PWM

            __HAL_TIM_SET_COMPARE(
                &htim3,
                TIM_CHANNEL_1,
                (uint32_t)fanSpeed *
                PWM_PERIOD / 100U
            );

            // Alarm LED

            HAL_GPIO_WritePin(
                GPIOA,
                GPIO_PIN_15,
                (highTemperatureAlarm || sensorFault)
                    ? GPIO_PIN_SET
                    : GPIO_PIN_RESET
            );

            // ======================================
            // UART DIAGNOSTICS
            // ======================================

            int water = 0;

            if (!sensorFault)
            {
                water = (int)roundf(
                    fabsf(waterTemperature) * 10.0f
                );
            }

            int target = (int)roundf(
                targetTemperature * 10.0f
            );

            const char *alarmText = "OFF";

            if (adcFault && injectedFault)
            {
                alarmText =
                    "ADC + INJECTED FAULT";
            }
            else if (adcFault)
            {
                alarmText = "ADC SENSOR FAULT";
            }
            else if (injectedFault)
            {
                alarmText = "INJECTED SENSOR FAULT";
            }
            else if (highTemperatureAlarm)
            {
                alarmText = "HIGH TEMP";
            }

            const char *protectionText =
                remainingMs > 0
                    ? "LOCKED"
                    : "READY";

            if (sensorFault)
            {
                snprintf(
                    message,
                    sizeof(message),

                    "Cycle: %lu | "
                    "Sensor fault | "
                    "Target: %d.%d C | "
                    "Compressor: OFF | "
                    "Fan: 0%% | "
                    "Alarm: %s | "
                    "Protection: %s (%lu s)\r\n",

                    cycle,
                    target / 10,
                    target % 10,
                    alarmText,
                    protectionText,
                    remainingSeconds
                );
            }
            else
            {
                snprintf(
                    message,
                    sizeof(message),

                    "Cycle: %lu | "
                    "ADC: %lu | "
                    "Water: %s%d.%d C | "
                    "Target: %d.%d C | "
                    "Compressor: %s | "
                    "Fan: %d%% | "
                    "Alarm: %s | "
                    "Protection: %s (%lu s)\r\n",

                    cycle,
                    (unsigned long)adcValue,

                    waterTemperature < 0.0f
                        ? "-"
                        : "",

                    water / 10,
                    water % 10,

                    target / 10,
                    target % 10,

                    compressor.status
                        ? "ON"
                        : "OFF",

                    fanSpeed,
                    alarmText,
                    protectionText,
                    remainingSeconds
                );
            }

            debug_print(message);

            cycle++;
        }

        HAL_Delay(1);
    }
}

// ==================================================
// FAULT INJECTION
// ==================================================

static bool isFaultInjected(void)
{
    return HAL_GPIO_ReadPin(
        FAULT_SWITCH_PORT,
        FAULT_SWITCH_PIN
    ) == GPIO_PIN_RESET;
}

// ==================================================
// COMPRESSOR CONTROL
// ==================================================

static void updateCompressor(
    Compressor *compressor,
    float difference,
    bool sensorFault,
    uint32_t now
)
{
    // Sensor fault overrides normal operation

    if (sensorFault)
    {
        if (compressor->status)
        {
            compressor->status = false;
            compressor->offTime = now;
        }

        return;
    }

    // Compressor currently running

    if (compressor->status)
    {
        if (difference <= 0.0f)
        {
            compressor->status = false;
            compressor->offTime = now;
        }

        return;
    }

    // Compressor currently stopped

    uint32_t elapsed =
        now - compressor->offTime;

    if (
        difference >= HYSTERESIS &&
        elapsed >= COMPRESSOR_MIN_OFF_MS
    )
    {
        compressor->status = true;
    }
}

// ==================================================
// COMPRESSOR PROTECTION TIMER
// ==================================================

static uint32_t getProtectionRemaining(
    const Compressor *compressor,
    uint32_t now
)
{
    if (compressor->status)
    {
        return 0;
    }

    uint32_t elapsed =
        now - compressor->offTime;

    if (elapsed >= COMPRESSOR_MIN_OFF_MS)
    {
        return 0;
    }

    return COMPRESSOR_MIN_OFF_MS - elapsed;
}

// ==================================================
// UART OUTPUT
// ==================================================

static void debug_print(const char *message)
{
    HAL_UART_Transmit(
        &huart2,
        (uint8_t *)message,
        strlen(message),
        100
    );
}

// ==================================================
// BUTTON DEBOUNCE
// ==================================================

static bool buttonPressed(Button *button)
{
    GPIO_PinState reading =
        HAL_GPIO_ReadPin(
            button->port,
            button->pin
        );

    uint32_t now = HAL_GetTick();

    if (reading != button->lastReading)
    {
        button->lastChange = now;
        button->lastReading = reading;
    }

    if (
        now - button->lastChange >= DEBOUNCE_MS
    )
    {
        if (reading != button->stableState)
        {
            button->stableState = reading;

            if (reading == GPIO_PIN_RESET)
            {
                return true;
            }
        }
    }

    return false;
}

// ==================================================
// HIGH TEMPERATURE ALARM
// ==================================================

static bool isHighTemperature(float temperature)
{
    return temperature >= ALARM_THRESHOLD;
}

// ==================================================
// FAN SPEED CONTROL
// ==================================================

static int calculateFanSpeed(float difference)
{
    if (difference >= 5.0f)
    {
        return 100;
    }
    else if (difference >= 3.0f)
    {
        return 75;
    }
    else if (difference >= 1.0f)
    {
        return 50;
    }
    else if (difference > 0.0f)
    {
        return 25;
    }

    return 0;
}

// ==================================================
// NTC TEMPERATURE SENSOR
// ==================================================

static bool readTemperature(
    float *temperature,
    uint32_t *adcValue
)
{
    if (HAL_ADC_Start(&hadc1) != HAL_OK)
    {
        return false;
    }

    if (
        HAL_ADC_PollForConversion(
            &hadc1,
            100
        ) != HAL_OK
    )
    {
        HAL_ADC_Stop(&hadc1);

        return false;
    }

    *adcValue = HAL_ADC_GetValue(&hadc1);

    if (HAL_ADC_Stop(&hadc1) != HAL_OK)
    {
        return false;
    }

    // Detect invalid ADC readings

    if (*adcValue == 0 || *adcValue >= 4095)
    {
        return false;
    }

    // Convert ADC reading to resistance ratio

    float resistanceRatio =
        (float)(*adcValue) /
        (ADC_MAX - (float)(*adcValue));

    // NTC Beta equation

    float temperatureKelvin =
        1.0f /
        (
            logf(resistanceRatio) / NTC_BETA
            +
            1.0f / 298.15f
        );

    // Convert Kelvin to Celsius

    *temperature =
        temperatureKelvin - 273.15f;

    return isfinite(*temperature);
}

// ==================================================
// ERROR HANDLING
// ==================================================

static void require_ok(HAL_StatusTypeDef status)
{
    if (status != HAL_OK)
    {
        for (;;)
        {
            // Peripheral initialization failed
        }
    }
}

// ==================================================
// SYSTEM CLOCK
// ==================================================

static void clock_init(void)
{
    RCC_OscInitTypeDef osc = {0};

    osc.OscillatorType =
        RCC_OSCILLATORTYPE_HSI;

    osc.HSIState = RCC_HSI_ON;

    osc.HSIDiv = RCC_HSI_DIV1;

    osc.HSICalibrationValue =
        RCC_HSICALIBRATION_DEFAULT;

    require_ok(
        HAL_RCC_OscConfig(&osc)
    );

    RCC_ClkInitTypeDef clk = {0};

    clk.ClockType =
        RCC_CLOCKTYPE_SYSCLK |
        RCC_CLOCKTYPE_HCLK |
        RCC_CLOCKTYPE_PCLK1;

    clk.SYSCLKSource =
        RCC_SYSCLKSOURCE_HSI;

    clk.SYSCLKDivider =
        RCC_SYSCLK_DIV1;

    clk.AHBCLKDivider =
        RCC_HCLK_DIV1;

    clk.APB1CLKDivider =
        RCC_APB1_DIV1;

    require_ok(
        HAL_RCC_ClockConfig(
            &clk,
            FLASH_LATENCY_1
        )
    );
}

// ==================================================
// LED INITIALIZATION
// ==================================================

static void led_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();

    HAL_GPIO_WritePin(
        GPIOA,
        GPIO_PIN_5 | GPIO_PIN_15,
        GPIO_PIN_RESET
    );

    GPIO_InitTypeDef led = {0};

    led.Pin =
        GPIO_PIN_5 | GPIO_PIN_15;

    led.Mode = GPIO_MODE_OUTPUT_PP;
    led.Pull = GPIO_NOPULL;
    led.Speed = GPIO_SPEED_FREQ_LOW;

    HAL_GPIO_Init(GPIOA, &led);
}

// ==================================================
// BUTTON INITIALIZATION
// ==================================================

static void buttons_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;

    gpio.Pin = GPIO_PIN_10;

    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_GPIO_Init(GPIOB, &gpio);
}

// ==================================================
// FAULT SWITCH INITIALIZATION
// ==================================================

static void fault_switch_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    gpio.Pin = FAULT_SWITCH_PIN;

    gpio.Mode = GPIO_MODE_INPUT;

    gpio.Pull = GPIO_PULLDOWN;

    gpio.Speed = GPIO_SPEED_FREQ_LOW;

    HAL_GPIO_Init(
        FAULT_SWITCH_PORT,
        &gpio
    );
}

// ==================================================
// UART INITIALIZATION
// ==================================================

static void uart_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    gpio.Pin =
        GPIO_PIN_2 | GPIO_PIN_3;

    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF1_USART2;

    HAL_GPIO_Init(GPIOA, &gpio);

    huart2.Instance = USART2;

    huart2.Init.BaudRate = 115200;

    huart2.Init.WordLength =
        UART_WORDLENGTH_8B;

    huart2.Init.StopBits =
        UART_STOPBITS_1;

    huart2.Init.Parity =
        UART_PARITY_NONE;

    huart2.Init.Mode =
        UART_MODE_TX_RX;

    huart2.Init.HwFlowCtl =
        UART_HWCONTROL_NONE;

    huart2.Init.OverSampling =
        UART_OVERSAMPLING_16;

    huart2.Init.OneBitSampling =
        UART_ONE_BIT_SAMPLE_DISABLE;

    huart2.Init.ClockPrescaler =
        UART_PRESCALER_DIV1;

    huart2.AdvancedInit.AdvFeatureInit =
        UART_ADVFEATURE_NO_INIT;

    require_ok(
        HAL_UART_Init(&huart2)
    );
}

// ==================================================
// ADC INITIALIZATION
// ==================================================

static void adc_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_ADC_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    gpio.Pin = GPIO_PIN_0;
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;

    HAL_GPIO_Init(GPIOA, &gpio);

    hadc1.Instance = ADC1;

    hadc1.Init.ClockPrescaler =
        ADC_CLOCK_SYNC_PCLK_DIV2;

    hadc1.Init.Resolution =
        ADC_RESOLUTION_12B;

    hadc1.Init.DataAlign =
        ADC_DATAALIGN_RIGHT;

    hadc1.Init.ScanConvMode =
        ADC_SCAN_DISABLE;

    hadc1.Init.EOCSelection =
        ADC_EOC_SINGLE_CONV;

    hadc1.Init.LowPowerAutoWait =
        DISABLE;

    hadc1.Init.LowPowerAutoPowerOff =
        DISABLE;

    hadc1.Init.ContinuousConvMode =
        DISABLE;

    hadc1.Init.NbrOfConversion = 1;

    hadc1.Init.DiscontinuousConvMode =
        DISABLE;

    hadc1.Init.ExternalTrigConv =
        ADC_SOFTWARE_START;

    hadc1.Init.ExternalTrigConvEdge =
        ADC_EXTERNALTRIGCONVEDGE_NONE;

    hadc1.Init.DMAContinuousRequests =
        DISABLE;

    hadc1.Init.Overrun =
        ADC_OVR_DATA_PRESERVED;

    hadc1.Init.SamplingTimeCommon1 =
        ADC_SAMPLETIME_79CYCLES_5;

    hadc1.Init.SamplingTimeCommon2 =
        ADC_SAMPLETIME_79CYCLES_5;

    hadc1.Init.OversamplingMode =
        DISABLE;

    hadc1.Init.TriggerFrequencyMode =
        ADC_TRIGGER_FREQ_HIGH;

    require_ok(
        HAL_ADC_Init(&hadc1)
    );

    ADC_ChannelConfTypeDef channel = {0};

    channel.Channel = ADC_CHANNEL_0;

    channel.Rank = ADC_REGULAR_RANK_1;

    channel.SamplingTime =
        ADC_SAMPLINGTIME_COMMON_1;

    require_ok(
        HAL_ADC_ConfigChannel(
            &hadc1,
            &channel
        )
    );
}

// ==================================================
// PWM TIMER INITIALIZATION
// ==================================================

static void timer_init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_TIM3_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    gpio.Pin = GPIO_PIN_4;

    gpio.Mode = GPIO_MODE_AF_PP;

    gpio.Pull = GPIO_NOPULL;

    gpio.Speed = GPIO_SPEED_FREQ_LOW;

    gpio.Alternate = GPIO_AF1_TIM3;

    HAL_GPIO_Init(GPIOB, &gpio);

    htim3.Instance = TIM3;

    htim3.Init.Prescaler = 47;

    htim3.Init.CounterMode =
        TIM_COUNTERMODE_UP;

    htim3.Init.Period =
        PWM_PERIOD - 1U;

    htim3.Init.ClockDivision =
        TIM_CLOCKDIVISION_DIV1;

    htim3.Init.AutoReloadPreload =
        TIM_AUTORELOAD_PRELOAD_DISABLE;

    require_ok(
        HAL_TIM_PWM_Init(&htim3)
    );

    TIM_OC_InitTypeDef pwm = {0};

    pwm.OCMode = TIM_OCMODE_PWM1;

    pwm.Pulse = 0;

    pwm.OCPolarity =
        TIM_OCPOLARITY_HIGH;

    pwm.OCFastMode =
        TIM_OCFAST_DISABLE;

    require_ok(
        HAL_TIM_PWM_ConfigChannel(
            &htim3,
            &pwm,
            TIM_CHANNEL_1
        )
    );
}
