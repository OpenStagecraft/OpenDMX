#include "stm32_tx.h"
#include "boards/generic_stm32f107_dual.h"
#include <libopencm3/cm3/cortex.h>
#include <libopencm3/cm3/dwt.h>
#include <libopencm3/cm3/nvic.h>
#include <libopencm3/cm3/scs.h>
#include <libopencm3/stm32/dma.h>
#include <libopencm3/stm32/timer.h>
#include "stm32_rx.h"

/* Distinct UARTs, DMA channels and timers; the DWT counter is shared. */
struct tx_port {
    struct odn_event_tx engine;
    uint32_t uart, timer, data_port, enable_port, epoch;
    uint16_t tx_pin, enable_pin;
    uint8_t dma_channel, timer_irq, dma_irq, uart_irq;
    bool initialized, aborted;
};
static struct tx_port ports[BOARD_DMX_PORT_COUNT] = {
    { .uart = USART1, .timer = TIM2, .data_port = BOARD_DMX1_DATA_PORT,
      .enable_port = BOARD_DMX1_ENABLE_PORT, .tx_pin = BOARD_DMX1_TX,
      .enable_pin = BOARD_DMX1_ENABLE, .dma_channel = DMA_CHANNEL4,
      .timer_irq = NVIC_TIM2_IRQ, .dma_irq = NVIC_DMA1_CHANNEL4_IRQ, .uart_irq = NVIC_USART1_IRQ },
    { .uart = USART2, .timer = TIM3, .data_port = BOARD_DMX2_DATA_PORT,
      .enable_port = BOARD_DMX2_ENABLE_PORT, .tx_pin = BOARD_DMX2_TX,
      .enable_pin = BOARD_DMX2_ENABLE, .dma_channel = DMA_CHANNEL7,
      .timer_irq = NVIC_TIM3_IRQ, .dma_irq = NVIC_DMA1_CHANNEL7_IRQ, .uart_irq = NVIC_USART2_IRQ }
};
static uint32_t now_us(struct tx_port *p) { return (DWT_CYCCNT - p->epoch) / 72u; }
static void level(void *ctx, bool low)
{
    struct tx_port *p = ctx;
    if (low) { p->epoch = DWT_CYCCNT; gpio_clear(p->data_port, p->tx_pin); }
    else gpio_set(p->data_port, p->tx_pin);
    gpio_set_mode(p->data_port, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, p->tx_pin);
}
static void timer(void *ctx, uint32_t delay)
{
    struct tx_port *p = ctx;
    timer_disable_counter(p->timer);
    timer_set_counter(p->timer, 0);
    timer_clear_flag(p->timer, TIM_SR_UIF);
    nvic_clear_pending_irq(p->timer_irq);
    if (delay) {
        timer_set_period(p->timer, delay - 1);
        timer_generate_event(p->timer, TIM_EGR_UG);
        timer_clear_flag(p->timer, TIM_SR_UIF);
        timer_enable_counter(p->timer);
    }
}
static void stop(void *ctx)
{
    struct tx_port *p = ctx;
    usart_disable_tx_dma(p->uart);
    USART_CR1(p->uart) &= ~USART_CR1_TCIE;
    dma_disable_channel(DMA1, p->dma_channel);
    dma_clear_interrupt_flags(DMA1, p->dma_channel, DMA_FLAGS);
    nvic_clear_pending_irq(p->dma_irq);
    nvic_clear_pending_irq(p->uart_irq);
    gpio_clear(p->enable_port, p->enable_pin);
    gpio_set_mode(p->data_port, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOAT, p->tx_pin);
}
static bool start_dma(void *ctx, const uint8_t *bytes, size_t length)
{
    struct tx_port *p = ctx;
    dma_channel_reset(DMA1, p->dma_channel);
    dma_clear_interrupt_flags(DMA1, p->dma_channel, DMA_FLAGS);
    dma_set_peripheral_address(DMA1, p->dma_channel, (uint32_t)&USART_DR(p->uart));
    dma_set_memory_address(DMA1, p->dma_channel, (uint32_t)bytes);
    dma_set_number_of_data(DMA1, p->dma_channel, length);
    dma_set_read_from_memory(DMA1, p->dma_channel);
    dma_set_peripheral_size(DMA1, p->dma_channel, DMA_CCR_PSIZE_8BIT);
    dma_set_memory_size(DMA1, p->dma_channel, DMA_CCR_MSIZE_8BIT);
    dma_enable_memory_increment_mode(DMA1, p->dma_channel);
    dma_set_priority(DMA1, p->dma_channel, DMA_CCR_PL_HIGH);
    dma_enable_transfer_error_interrupt(DMA1, p->dma_channel);
    dma_enable_transfer_complete_interrupt(DMA1, p->dma_channel);
    USART_SR(p->uart) = ~USART_SR_TC;
    gpio_set_mode(p->data_port, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_ALTFN_PUSHPULL, p->tx_pin);
    dma_enable_channel(DMA1, p->dma_channel);
    usart_enable_tx_dma(p->uart);
    return true;
}
static void wait_uart(void *ctx) { struct tx_port *p = ctx; USART_CR1(p->uart) |= USART_CR1_TCIE; }
static const struct odn_event_tx_io io = {level, start_dma, wait_uart, stop, timer};
static void configure_uart(struct tx_port *p)
{
    rcc_periph_reset_pulse(p->uart == USART1 ? RST_USART1 : RST_USART2);
    usart_set_baudrate(p->uart, 250000);
    usart_set_databits(p->uart, 8);
    usart_set_stopbits(p->uart, USART_STOPBITS_2);
    usart_set_parity(p->uart, USART_PARITY_NONE);
    usart_set_flow_control(p->uart, USART_FLOWCONTROL_NONE);
    usart_set_mode(p->uart, USART_MODE_TX);
    usart_enable(p->uart);
}
bool odn_stm32_tx_init(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT) return false;
    struct tx_port *p = &ports[port];
    if (p->initialized) return true;
    rcc_periph_clock_enable(RCC_GPIOA); rcc_periph_clock_enable(RCC_GPIOC);
    rcc_periph_clock_enable(RCC_GPIOD); rcc_periph_clock_enable(RCC_DMA1);
    rcc_periph_clock_enable(port == 0 ? RCC_USART1 : RCC_USART2);
    rcc_periph_clock_enable(port == 0 ? RCC_TIM2 : RCC_TIM3);
    SCS_DEMCR |= SCS_DEMCR_TRCENA;
    DWT_CTRL |= DWT_CTRL_CYCCNTENA;
    configure_uart(p);
    level(p, false);
    gpio_set(p->enable_port, p->enable_pin);
    gpio_set_mode(p->enable_port, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, p->enable_pin);
    odn_event_tx_init(&p->engine, &io, p);
    rcc_periph_reset_pulse(port == 0 ? RST_TIM2 : RST_TIM3);
    timer_set_prescaler(p->timer, 71);
    timer_one_shot_mode(p->timer);
    timer_enable_irq(p->timer, TIM_DIER_UIE);
    p->initialized = true;
    nvic_enable_irq(p->timer_irq); nvic_enable_irq(p->dma_irq); nvic_enable_irq(p->uart_irq);
    return true;
}
bool odn_stm32_tx_submit(unsigned port, const uint8_t *frame, size_t length)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].initialized) return false;
    /* The idle engine cannot consume its buffer until start; only this main
     * context submits frames. Do not mask RX interrupts for the 513-byte copy. */
    if (!odn_event_tx_prepare(&ports[port].engine, frame, length)) return false;
    uint32_t mask = cm_mask_interrupts(1);
    bool ok = odn_event_tx_start_prepared(&ports[port].engine, 0);
    cm_mask_interrupts(mask);
    return ok;
}
enum odn_event_tx_state odn_stm32_tx_status(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].initialized) return EVT_FAILED;
    uint32_t mask = cm_mask_interrupts(1);
    enum odn_event_tx_state state = ports[port].engine.state;
    cm_mask_interrupts(mask);
    return state;
}
void odn_stm32_tx_pause(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].initialized) return;
    uint32_t mask = cm_mask_interrupts(1); odn_event_tx_pause(&ports[port].engine); cm_mask_interrupts(mask);
}
void odn_stm32_tx_abort_pause(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].initialized) return;
    uint32_t mask = cm_mask_interrupts(1);
    odn_event_tx_abort_pause(&ports[port].engine); ports[port].aborted = true;
    cm_mask_interrupts(mask);
}
void odn_stm32_tx_reset(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].initialized) return;
    uint32_t mask = cm_mask_interrupts(1); struct tx_port *p = &ports[port];
    p->epoch = DWT_CYCCNT;
    odn_event_tx_reset(&p->engine, 0);
    configure_uart(p); level(p, false); gpio_set(p->enable_port, p->enable_pin);
    nvic_clear_pending_irq(p->uart_irq); nvic_enable_irq(p->uart_irq);
    p->aborted = false;
    cm_mask_interrupts(mask);
}
void odn_stm32_tx_resume(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].initialized) return;
    uint32_t mask = cm_mask_interrupts(1); struct tx_port *p = &ports[port];
    if (p->aborted) odn_stm32_tx_reset(port);
    odn_event_tx_resume(&p->engine);
    cm_mask_interrupts(mask);
}
static void timer_isr(unsigned port)
{
    struct tx_port *p = &ports[port];
    if (!(TIM_SR(p->timer) & TIM_SR_UIF)) return;
    timer_clear_flag(p->timer, TIM_SR_UIF);
    odn_event_tx_timer(&p->engine, now_us(p));
}
static void dma_isr(unsigned port)
{
    struct tx_port *p = &ports[port];
    bool error = dma_get_interrupt_flag(DMA1, p->dma_channel, DMA_TEIF);
    bool complete = dma_get_interrupt_flag(DMA1, p->dma_channel, DMA_TCIF);
    if (!error && !complete) return;
    dma_clear_interrupt_flags(DMA1, p->dma_channel, DMA_FLAGS);
    usart_disable_tx_dma(p->uart); dma_disable_channel(DMA1, p->dma_channel);
    odn_event_tx_dma_done(&p->engine, !error, now_us(p));
}
static void uart_isr(unsigned port)
{
    struct tx_port *p = &ports[port];
    if (!(USART_CR1(p->uart) & USART_CR1_TCIE) || !(USART_SR(p->uart) & USART_SR_TC)) return;
    USART_CR1(p->uart) &= ~USART_CR1_TCIE;
    odn_event_tx_uart_done(&p->engine, now_us(p));
}
void tim2_isr(void) { timer_isr(0); }
void tim3_isr(void) { timer_isr(1); }
void dma1_channel4_isr(void) { dma_isr(0); }
void dma1_channel7_isr(void) { dma_isr(1); }
void usart1_isr(void) { if (odn_stm32_rx_active(0)) odn_stm32_rx_uart_isr(0); else uart_isr(0); }
void usart2_isr(void) { if (odn_stm32_rx_active(1)) odn_stm32_rx_uart_isr(1); else uart_isr(1); }
