
# Smart Chiller Controller

An embedded systems project that simulates a water chiller controller using Embedded C and an STM32 microcontroller.


## Live Demo

[![Run on Wokwi](https://img.shields.io/badge/Run%20on-Wokwi-blue)](https://wokwi.com/projects/482065154622650369)

Explore the interactive simulation directly in your browser.

### How to use

1. Open the Wokwi simulation.
2. Start the simulation using the Play button.
3. Click the NTC sensor to adjust the water temperature.
4. Use the green button to increase the target temperature.
5. Use the blue button to decrease the target temperature.
6. Toggle the slide switch to simulate a sensor fault.
7. Monitor the system behaviour through the LEDs and Serial Monitor.

### LED Indicators

| LED | Function |
|---|---|
| Green (onboard) | Compressor status |
| Red | Fan speed (PWM) |
| Yellow | High temperature or sensor fault alarm |

The compressor has a 10-second minimum OFF time for demonstration purposes.


## Project Overview

This project was developed as a personal learning project to explore embedded systems, refrigeration control logic, microcontroller peripherals and firmware development.

The controller monitors water temperature, manages cooling outputs, protects the compressor and handles sensor faults.

## Technologies Used

- Embedded C
- STM32 NUCLEO-C031C6
- ARM Cortex-M0+
- STM32 HAL
- Wokwi Simulator
- Git and GitHub

## Key Features

- NTC temperature sensor with 12-bit ADC
- Adjustable temperature setpoint
- Compressor ON/OFF control
- Temperature hysteresis
- PWM fan speed control
- Compressor anti-short-cycling protection
- High temperature alarm
- Sensor fault detection
- Software fault injection
- Automatic fault recovery
- Button debouncing
- UART diagnostics at 115200 baud

## Hardware Configuration

| Component | STM32 Pin | Function |
|---|---|---|
| NTC Sensor | PA0 | ADC |
| Compressor Indicator | PA5 | GPIO Output |
| Fan Indicator | PB4 | PWM |
| Alarm Indicator | PA15 | GPIO Output |
| Increase Button | PA10 | GPIO Input |
| Decrease Button | PB10 | GPIO Input |
| Fault Injection Switch | PA9 | GPIO Input |
| UART TX | PA2 | Serial Communication |
| UART RX | PA3 | Serial Communication |

## Control Logic

### Compressor

The compressor starts when the water temperature reaches 2°C above the target temperature and stops when the target temperature is reached or a sensor fault is detected.

A minimum OFF time of 10 seconds prevents rapid compressor restarting in the simulation.

### Fan

The fan speed is controlled using PWM based on the difference between the water temperature and the target temperature.

| Temperature Difference | Fan Speed |
|---|---|
| >= 5°C | 100% |
| >= 3°C | 75% |
| >= 1°C | 50% |
| > 0°C | 25% |
| <= 0°C | 0% |

### Fault Handling

When an invalid ADC reading or an injected sensor fault is detected:

- The compressor is switched OFF.
- The fan speed is set to 0%.
- The alarm indicator is activated.
- A diagnostic message is transmitted through UART.

Normal operation can resume after the fault is cleared, subject to the compressor protection timer.

## System Architecture

    NTC Sensor ---- ADC --------+
                                |
    Buttons ------- GPIO -------+
                                |
    Fault Switch -- GPIO -------+
                                |
                          STM32 Controller
                                |
                 +--------------+--------------+
                 |              |              |
              Compressor       Fan           Alarm
                GPIO           PWM           GPIO
                                |
                         UART Diagnostics

## Testing

The following behaviours were verified in the Wokwi simulator:

- Temperature measurement
- Compressor hysteresis
- Startup protection
- PWM fan control
- Temperature setpoint adjustment
- High temperature alarm
- Invalid ADC reading detection
- Software fault injection
- Fault recovery
- Compressor restart lockout after fault recovery

## Project Structure

    smart-chiller-controller/
    |-- main.c
    |-- diagram.json
    |-- README.md
    |-- LICENSE

## Current Status

Version 1.7 - Functional simulation prototype.

## Limitations

This is an independent educational project, not production-ready refrigeration firmware.

LEDs represent the compressor, fan and alarm outputs. The protection interval and fan control strategy are simplified for demonstration purposes.

Physical hardware validation has not yet been performed.

## Future Improvements

- OLED display integration
- FreeRTOS implementation
- Interrupt-driven inputs
- Hardware prototype validation
- Watchdog timer
- Extended sensor diagnostics
- Additional refrigeration safety mechanisms

## License

This project is released under the MIT License.
