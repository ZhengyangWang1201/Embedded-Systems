static volatile uint32_t ms, period_in, high_in, last_valid;
static void capture_setup(void) {
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN | RCC_APB1ENR_USART3EN;
    (void)RCC->APB1ENR;
    GPIOA->AFR[0]=(GPIOA->AFR[0]&~15u)|1;
    GPIOA->PUPDR=(GPIOA->PUPDR&~3u)|2;
    GPIOA->MODER=(GPIOA->MODER&~3u)|2;
    GPIOD->AFR[1]=(GPIOD->AFR[1]&~15u)|7;
    GPIOD->MODER=(GPIOD->MODER&~(3u<<16))|(2u<<16);
    USART3->BRR=139;
    USART3->CR1=USART_CR1_UE|USART_CR1_TE;
    TIM2->ARR=0xffffffffu;
    TIM2->CCMR1=1u|(2u<<8); // Both channels sample TI1
    TIM2->CCER=TIM_CCER_CC1E|TIM_CCER_CC2E|TIM_CCER_CC2P;
    TIM2->DIER=TIM_DIER_CC1IE;
    NVIC_EnableIRQ(TIM2_IRQn);
    TIM2->CR1=1;
}
// 捕获 PWM 周期和高电平时间
void TIM2_IRQHandler(void) {
    static uint32_t previous;
    uint32_t flags=TIM2->SR, rise=TIM2->CCR1, fall=TIM2->CCR2;
    uint32_t p=rise-previous,h=fall-previous;
    previous=rise;
    TIM2->SR=~(TIM_SR_CC1OF|TIM_SR_CC2OF);
    if ((flags&TIM_SR_CC2IF) && p>0 && p<160000 && h>0 && h<p) {
        period_in=p; high_in=h; last_valid=ms;
    }
}
static void putch(char c) {
    while (!(USART3->SR&USART_SR_TXE)) {}
    USART3->DR=c;
}
static void field(uint32_t v,char end) {
    char buf[10]; unsigned i=0;
    do {buf[i++]='0'+v%10; v/=10;} while(v);
    while(i) putch(buf[--i]);
    putch(end);
}
static void report(void) {
    __disable_irq();
    uint32_t t=ms,p=period_in,h=high_in,valid=p && t-last_valid<5;
    uint32_t level=GPIOA->IDR&1, a=adc_filtered, mode=state.automatic, on=state.enabled;
    __enable_irq();
    putch('P'); putch(',');
    field(t,','); field(valid?p:0,','); field(valid?h:0,',');
    field(level,','); field(a,','); field(mode,','); field(on,'\n');
}
