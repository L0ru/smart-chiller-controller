
# Firmware Test Report

## 1. Test Environment

- Project: Smart Chiller Controller
- Firmware version: V1.7
- Platform: STM32 NUCLEO-C031C6
- Environment: Wokwi Simulator
- Test date: 1 December 2026
- Testing method: Manual functional testing

## 2. Test Objectives

Verify temperature control, compressor protection,
peripheral operation, fault handling and system recovery.

## 3. Functional Test Results

| ID | Test | Expected Result | Status |
|---|---|---|---|
| T01 | Temperature acquisition | Stable NTC temperature reading | PASS |
| T02 | Compressor activation | Starts at target + 2°C when protection permits | PASS |
| T03 | Compressor deactivation | Stops at or below target temperature | PASS |
| T04 | Temperature hysteresis | Maintains previous compressor state within hysteresis range | PASS |
| T05 | PWM fan control | Duty cycle changes with temperature difference | PASS |
| T06 | Increase setpoint | Target increases by 0.5°C | PASS |
| T07 | Decrease setpoint | Target decreases by 0.5°C | PASS |
| T08 | Button debounce | One adjustment per sustained button press | PASS |
| T09 | High temperature alarm | Alarm activates at 20°C or above | PASS |
| T10 | Startup protection | Compressor remains OFF for at least 10 seconds | PASS |
| T11 | Invalid ADC input | Sensor fault detected with ADC input connected to GND | PASS |
| T12 | Software fault injection | Cooling outputs disabled and alarm activated | PASS |
| T13 | Persistent sensor fault | Compressor remains OFF after protection expires | PASS |
| T14 | Fault recovery | Normal operation resumes after protection expires | PASS |
| T15 | Early fault recovery | Compressor remains OFF during remaining protection time | PASS |
| T16 | Restart after early recovery | Compressor restarts after remaining protection expires | PENDING |

## 4. Test Evidence

### Startup Protection

Initial conditions:

- Water temperature: 15°C
- Target temperature: 5°C
- Minimum compressor OFF time: 10 seconds

Observed behaviour:

    Cycle: 0
    ADC: 2510
    Water: 15.0 C
    Compressor: OFF
    Protection: LOCKED (10 s)

    Cycle: 10
    ADC: 2510
    Water: 15.0 C
    Compressor: ON
    Protection: READY (0 s)

Result: PASS

### Software Fault Injection

A fault was injected while the compressor was running.

    FAULT INJECTION ACTIVATED
    Cycle: 29
    Compressor: OFF
    Fan: 0%
    Alarm: INJECTED SENSOR FAULT
    Protection: LOCKED (10 s)

The compressor remained OFF even after the
protection timer expired while the fault was active.

Result: PASS

### Automatic Fault Recovery

The injected fault was cleared after the minimum
compressor OFF time had elapsed.

    FAULT INJECTION DEACTIVATED
    Cycle: 43
    ADC: 2510
    Water: 15.0 C
    Compressor: ON
    Fan: 100%
    Alarm: OFF
    Protection: READY (0 s)

Result: PASS

### Early Fault Recovery

The injected fault was cleared before the minimum
compressor OFF time had elapsed.

    FAULT INJECTION DEACTIVATED
    Cycle: 16
    Water: 15.0 C
    Compressor: OFF
    Fan: 100%
    Alarm: OFF
    Protection: LOCKED (7 s)

    Cycle: 19
    Compressor: OFF
    Protection: LOCKED (4 s)

The compressor correctly remained OFF during
the remaining protection interval.

Result: PASS for restart lockout.

The final restart was not captured in this log.

## 5. Issues Encountered

### OLED Display Integration

The OLED display could not be successfully
integrated into the current simulation.

Hardware I2C, software I2C and logic analyser
diagnostics were explored.

The root cause was not conclusively identified.

Resolution: OLED integration was deferred to
a future version.

### Analogue Fault Injection

Routing the NTC signal through a slide switch
resulted in unstable ADC readings.

Resolution: The NTC was reconnected directly
to the ADC input, and the slide switch was
repurposed as a digital fault injection input.

Stable temperature readings were restored.

## 6. Test Limitations

- All tests were performed in simulation.
- Physical hardware validation remains outstanding.
- The compressor and fan are represented by LEDs.
- The 10-second protection interval is for demonstration.
- Sensor diagnostics do not cover every possible failure.
- Long-duration and electrical stress tests were not performed.
- Software fault injection tests the firmware response,
  not every physical sensor failure mechanism.

## 7. Conclusion

The firmware demonstrated the expected temperature
control, compressor protection, PWM output,
UART diagnostics and fault handling behaviour
in the tested simulation scenarios.

The project is suitable as an educational embedded
systems prototype, but is not validated for
production refrigeration equipment.
