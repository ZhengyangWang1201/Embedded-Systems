#include "stm32f429xx.h"
#include "control.h"

// Reset clock HSI 16 MHz, APB1 and APB2 prescalers 1.
Control state = {.enabled = 1};
volatile uint32_t adc_raw, adc_filtered, pwm_ticks, samples;

#include "capture.h"
static void setup(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN | RCC_APB1ENR_TIM6EN;
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;
    (void)RCC->APB2ENR;
    GPIOA->MODER |= 3u << 6;             // PA3 / A0
    GPIOA->PUPDR &= ~(3u << 6);
    GPIOC->MODER &= ~(3u << 26);         // PC13 / B1
    GPIOC->PUPDR = (GPIOC->PUPDR & ~(3u << 26)) | (2u << 26);
    GPIOB->AFR[0] = (GPIOB->AFR[0] & ~15u) | 2u;
    GPIOB->MODER = (GPIOB->MODER & ~3u) | 2u; // PB0 / LD1 AF2
    // TIM3 输出固定 1 kHz 的 PWM
    TIM3->PSC = 0;
    TIM3->ARR = PERIOD - 1;
    TIM3->CCR3 = 0;
    TIM3->CCMR2 = (6u << 4) | TIM_CCMR2_OC3PE;
    TIM3->CCER = TIM_CCER_CC3E;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;

    ADC1->SMPR2 = 7u << 9;               // Channel 3, 480 cycles
    ADC1->SQR1 = 0;
    ADC1->SQR3 = 3;
    ADC1->CR2 = ADC_CR2_ADON;
    capture_setup();
    TIM6->PSC = 15;
    TIM6->ARR = 999;
    TIM6->EGR = TIM_EGR_UG;
    TIM6->SR = 0;
    TIM6->DIER = TIM_DIER_UIE;
    NVIC_EnableIRQ(TIM6_DAC_IRQn);
    TIM6->CR1 = TIM_CR1_CEN;
}

void TIM6_DAC_IRQHandler(void) {
    static uint32_t accumulator, started;
    TIM6->SR = 0;
    if (ADC1->SR & ADC_SR_EOC) {
        // 读取电位器电压（ADC 值 0～4095）
        adc_raw = ADC1->DR;
        if (!started) { accumulator = adc_raw * 16; started = 1; }
        else accumulator = accumulator - (accumulator >> 4) + adc_raw;
        adc_filtered = accumulator >> 4;
        ++samples;
    }
    ADC1->CR2 |= ADC_CR2_SWSTART;
    ++ms;
    pwm_ticks = step(&state, (GPIOC->IDR >> 13) & 1u, adc_filtered);
    // 只改占空比调节亮度，频率不变
    TIM3->CCR3 = pwm_ticks;
}

int main(void) {
    setup();
    uint32_t sent=0;
    for (;;) {
        __WFI();
        if (ms-sent>=40) {sent=ms; report();}
    }
}


