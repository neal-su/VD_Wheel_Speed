# BZRDAQ CAN Node — Speed + Left Wheel Angle

## CAN message
- Standard CAN identifier: `0x21`
- DLC: `3`
- Byte 1: `speed` (`uint8_t`, km/h)
- Bytes 2–3: `wheel_angle_left` (`int16_t`, 0.1 degree units, high byte first)

Example: speed 65 km/h and wheel angle 125.6° (`1256 = 0x04E8`) produces:
`41 04 E8`

## Hardware
- CH32V203C6T6
- Omron speed sensor pulse input: PA0, TIM2 channel 1 input capture, falling edge
- MT6835: SPI1, PA4 CS, PA5 SCK, PA6 MISO, PA7 MOSI
- CAN1: PB9 TX, PB8 RX through a CAN transceiver; connect CANH/CANL to the bus
- Existing BZRDAQ LED pins/driver retained

## Timer allocation
- TIM1: existing BZRDAQ LED PWM
- TIM2: Omron speed input capture and overflow timing (from speed.c)
- TIM3: existing BZRDAQ 1 ms system clock and CAN-health monitor (bsp.c)
- TIM4: 1 ms MT6835 SPI sampling trigger

TIM2 is deliberately not used for the MT6835 scheduler because the speed driver owns it.

## Clock assumptions
The BZRDAQ platform configuration is retained at 72 MHz. The speed driver configures TIM2 for a 100 kHz counter using PSC=719, and TIM4 uses PSC=7199/ARR=9 for a 1 ms trigger, assuming a 72 MHz timer clock.

## Files retained
The CAN BSP and LED implementation are carried over from `BZRDAQ-main`. Sensor drivers are taken from the supplied speed and WheelAngle projects. UART and standalone sensor-test mains are omitted because CAN is the output interface for this node.

## Build / hardware validation
This project has been assembled from the supplied source files. Verify the PlatformIO build and hardware operation on the target board before vehicle use. In particular, confirm the APB1 timer clock is 72 MHz with the selected framework clock configuration and confirm the Omron output is electrically compatible with the MCU's 3.3 V input.
