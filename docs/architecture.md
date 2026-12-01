
# System Architecture

## 1. Overview

The Smart Chiller Controller is a bare-metal embedded
application based on the STM32 NUCLEO-C031C6
microcontroller and the STM32 HAL library.

The firmware uses a super-loop architecture to monitor
inputs, process temperature data, manage outputs and
handle system faults.

## 2. System Block Diagram

```mermaid
flowchart TD
    NTC[NTC Temperature Sensor] --> ADC[12-bit ADC]
    BTN[Setpoint Buttons] --> GPIO[GPIO Inputs]
    SW[Fault Injection Switch] --> GPIO

    ADC --> MCU[STM32 Controller]
    GPIO --> MCU

    MCU --> TEMP[Temperature Control]
    MCU --> FAULT[Fault Handling]

    TEMP --> HYST[Hysteresis Logic]
    HYST --> PROT[Compressor Protection]
    FAULT --> PROT

    PROT --> COMP[Compressor GPIO]
    TEMP --> PWM[Fan PWM]
    FAULT --> PWM
    FAULT --> ALARM[Alarm GPIO]
    TEMP --> ALARM

    MCU --> UART[UART Diagnostics]
```

## 3. Hardware Layer

| Peripheral | Responsibility |
|---|---|
| ADC1 | NTC temperature measurement |
| GPIO | Digital inputs and outputs |
| TIM3 | PWM fan speed control |
| USART2 | Serial diagnostics |
| SysTick | Software timing and scheduling |

## 4. Firmware Layers

### Hardware Abstraction

The STM32 HAL library provides interfaces for
microcontroller peripherals.

### Input Processing

- NTC temperature acquisition
- Temperature conversion using the Beta equation
- Button debouncing
- Fault injection switch monitoring

### Control Logic

- Temperature difference calculation
- Compressor hysteresis
- Fan speed calculation
- High temperature detection
- Compressor minimum OFF time

### Output Management

- Compressor GPIO output
- Fan PWM duty cycle
- Alarm GPIO output
- UART diagnostic messages

## 5. Execution Model

The application uses a continuous super loop.

The main control routine executes every 1000 ms
or when a setpoint or fault input changes.

HAL_GetTick() provides timing information for
button debouncing and compressor protection.

The compressor protection timer does not require
a blocking 10-second delay.

## 6. Compressor Control

The compressor has three conceptual operating states:

- OFF
- RUNNING
- LOCKED

```mermaid
stateDiagram-v2
    [*] --> LOCKED
    LOCKED --> OFF: Minimum OFF time elapsed
    OFF --> RUNNING: Cooling demand and no fault
    RUNNING --> LOCKED: Target reached or sensor fault
```

These states describe the system behaviour.
The firmware implements them using a Boolean
compressor status and an elapsed-time calculation,
rather than an explicit state machine enumeration.

A sensor fault prevents compressor activation
even when the protection timer has expired.

## 7. Fault Handling

The controller supports two fault sources:

- Invalid ADC readings or ADC acquisition errors
- Intentional software fault injection

When a fault is detected, the cooling outputs
are disabled and the alarm is activated.

The compressor can restart after the fault is
cleared, provided that cooling is required and
the minimum OFF time has elapsed.

## 8. Design Limitations

- Simulation-based prototype
- No physical compressor or fan connected
- Simplified fan control strategy
- Demonstration-only compressor protection interval
- Limited sensor fault coverage
- No RTOS implementation
- No OLED interface in the current version
- Blocking HAL peripheral operations remain in use

The project is intended for embedded systems
education and is not production-ready firmware.
