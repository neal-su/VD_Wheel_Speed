#include "ch32fun.h"
#include "timer.h"
#include "mt6835.h"
#include "spi.h"

#define TIM_UIF   (1U << 0)
#define TIM_UIE   (1U << 0)
#define TIM_CEN   (1U << 0)

void TIM4_IRQHandler(void) __attribute__((interrupt));

void TIM4_Init(void)
{
    // TIM2 is owned by the Omron speed sensor input-capture driver.
    // Use TIM4 for the 1 ms MT6835 sampling trigger.
    RCC->APB1PCENR |= (1U << 2); // TIM4 clock

    TIM4->CTLR1 = 0;
    TIM4->PSC = 7199;            // 72 MHz / 7200 = 10 kHz
    TIM4->ATRLR = 9;             // 10 counts = 1 ms
    TIM4->SWEVGR = 1U;
    TIM4->INTFR = ~TIM_UIF;
    TIM4->DMAINTENR |= TIM_UIE;

    NVIC_EnableIRQ(TIM4_IRQn);
    TIM4->CTLR1 |= TIM_CEN;
}

void TIM4_IRQHandler(void)
{
    if (TIM4->INTFR & TIM_UIF)
    {
        TIM4->INTFR = ~TIM_UIF;

        if (!SPI1_IsBusy())
        {
            MT6835_TriggerRead();
        }
    }
}
