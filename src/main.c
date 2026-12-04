#include "ch32fun.h"
#include <stdint.h>

#include "bsp.h"
#include "speed.h"
#include "spi.h"
#include "mt6835.h"
#include "timer.h"

// Lock-free double buffer: CAN sync ISR reads active_buffer while main
// prepares the other buffer and commits it with one 8-bit index change.
static volatile CAN_Frame_t tx_buffers[2];
static volatile uint8_t active_buffer = 0;

static volatile uint8_t global_speed = 0;
static volatile int16_t global_wheel_angle = 0;

static int16_t WheelRawToTenthsDegrees(uint32_t raw_angle)
{
    // MT6835 is a 21-bit absolute angle sensor: 2^21 counts per revolution.
    return (int16_t)((raw_angle * 3600ULL) / 2097152ULL);
}

static void Sensor_Hardware_Init(void)
{
    MT6835_Init();   // SPI1: PA4 CS, PA5 SCK, PA6 MISO, PA7 MOSI
    Speed_Init();    // Omron pulse input: PA0 / TIM2 input capture
    TIM4_Init();     // 1 ms MT6835 sampling trigger; TIM2 stays with speed
}

static void Poll_Sensors(void)
{
    uint32_t raw_angle;

    // Speed is refreshed from the TIM2 capture ISR independently of the
    // wheel-angle SPI sample cadence.
    global_speed = Speed_getSpeed();

    if (MT6835_GetRawAngleIfReady(&raw_angle))
    {
        global_wheel_angle = WheelRawToTenthsDegrees(raw_angle);
    }
}

static void Update_CAN_Buffer(void)
{
    uint8_t write_buffer = (uint8_t)(active_buffer ^ 1U);

    tx_buffers[write_buffer].id = 0x21;
    tx_buffers[write_buffer].dlc = 3;

    // Payload layout:
    // Byte 1: speed (uint8_t, km/h)
    // Bytes 2-3: wheel angle (signed int16_t, 0.1 degree units)
    // Send the 16-bit angle high byte first (Motorola byte order).
    tx_buffers[write_buffer].data.WAL_SPEED_0X21.speed = global_speed;
    tx_buffers[write_buffer].data.WAL_SPEED_0X21.wheel_angle_left =
        (int16_t)__builtin_bswap16((uint16_t)global_wheel_angle);

    // Publish the completed buffer for the CAN sync ISR.
    active_buffer = write_buffer;
}

int main(void)
{
    SystemInit();

    BSP_Init();
    Background_LED_Init();
    Sensor_Hardware_Init();

    // Initialize both frame headers before the first sync pulse.
    for (uint8_t i = 0; i < 2; i++)
    {
        tx_buffers[i].id = 0x21;
        tx_buffers[i].dlc = 3;
        tx_buffers[i].data.words[0] = 0;
        tx_buffers[i].data.words[1] = 0;
    }

    uint32_t last_sensor_poll = system_ms;

    while (1)
    {
        if ((uint32_t)(system_ms - last_sensor_poll) >= 1U)
        {
            last_sensor_poll = system_ms;
            Poll_Sensors();
            Update_CAN_Buffer();
        }
    }
}

// Incoming CAN sync pulse triggers transmission of the latest sensor frame.
void USB_LP_CAN1_RX0_IRQHandler(void) __attribute__((interrupt));
void USB_LP_CAN1_RX0_IRQHandler(void)
{
    CAN_Frame_t rx_frame;

    if (CAN1->RFIFO0 & CAN_RFIFO0_FMP0)
    {
        CAN_Receive(&rx_frame, FIFO);
        last_sync_time = system_ms;
        CAN_Transmit((const CAN_Frame_t *)&tx_buffers[active_buffer]);
    }
}
