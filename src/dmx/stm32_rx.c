#include "stm32_rx.h"
#include "rx_uart_events.h"
#include "boards/board.h"
#include <libopencm3/cm3/cortex.h>
#include <libopencm3/cm3/nvic.h>
#include <lwip/sys.h>

enum { QUEUE_SIZE = 1024 };
struct rx_port {
    uint32_t uart, data_port, enable_port;
    uint16_t rx_pin, enable_pin;
    uint8_t irq;
    volatile uint16_t queue[QUEUE_SIZE], head, tail;
#ifdef ODN_DEBUG
    volatile uint16_t queue_peak;
#endif
    volatile uint32_t queue_overflows;
    volatile uint32_t last_event_ms;
    volatile bool queue_failed;
    bool active, paused;
    struct odn_rx_uart_events uart_events;
    struct odn_rx_engine engine;
};
static struct rx_port ports[BOARD_DMX_PORT_COUNT] = {
    { .uart = USART1, .data_port = BOARD_DMX1_DATA_PORT, .rx_pin = BOARD_DMX1_RX,
      .enable_port = BOARD_DMX1_ENABLE_PORT, .enable_pin = BOARD_DMX1_ENABLE, .irq = NVIC_USART1_IRQ },
    { .uart = USART2, .data_port = BOARD_DMX2_DATA_PORT, .rx_pin = BOARD_DMX2_RX,
      .enable_port = BOARD_DMX2_ENABLE_PORT, .enable_pin = BOARD_DMX2_ENABLE, .irq = NVIC_USART2_IRQ }
};
static void enqueue(void *ctx, uint16_t event)
{
    struct rx_port *p = ctx;
    if (p->queue_failed) return;
    uint16_t next = (uint16_t)((p->head + 1u) % QUEUE_SIZE);
    if (next == p->tail) { ++p->queue_overflows; p->queue_failed = true; return; }
    p->queue[p->head] = event;
    __asm__ volatile ("dmb" ::: "memory");
    p->head = next;
#ifdef ODN_DEBUG
    uint16_t used = (uint16_t)((next + QUEUE_SIZE - p->tail) % QUEUE_SIZE);
    if (used > p->queue_peak) p->queue_peak = used;
#endif
}
bool odn_stm32_rx_start(unsigned port, odn_rx_frame_fn deliver, void *ctx)
{
    if (port >= BOARD_DMX_PORT_COUNT || !deliver || ports[port].active) return false;
    struct rx_port *p = &ports[port];
    rcc_periph_clock_enable(RCC_GPIOA); rcc_periph_clock_enable(RCC_GPIOC); rcc_periph_clock_enable(RCC_GPIOD);
    rcc_periph_clock_enable(port == 0 ? RCC_USART1 : RCC_USART2);
    uint32_t mask = cm_mask_interrupts(1);
    nvic_disable_irq(p->irq);
    gpio_clear(p->enable_port, p->enable_pin);
    gpio_set_mode(p->enable_port, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, p->enable_pin);
    gpio_set_mode(p->data_port, GPIO_MODE_INPUT, GPIO_CNF_INPUT_FLOAT, p->rx_pin);
    rcc_periph_reset_pulse(port == 0 ? RST_USART1 : RST_USART2);
    p->head = p->tail = 0; p->queue_failed = false; p->queue_overflows = 0; p->last_event_ms = sys_now();
    p->uart_events = (struct odn_rx_uart_events){0};
#ifdef ODN_DEBUG
    p->queue_peak = 0;
#endif
    odn_rx_init(&p->engine, deliver, ctx);
    usart_set_baudrate(p->uart, 250000); usart_set_databits(p->uart, 8);
    usart_set_stopbits(p->uart, USART_STOPBITS_2); usart_set_parity(p->uart, USART_PARITY_NONE);
    usart_set_flow_control(p->uart, USART_FLOWCONTROL_NONE); usart_set_mode(p->uart, USART_MODE_RX);
    USART_CR2(p->uart) |= USART_CR2_LINEN | USART_CR2_LBDL | USART_CR2_LBDIE;
    USART_CR1(p->uart) |= USART_CR1_RXNEIE;
    p->paused = false; p->active = true;
    usart_enable(p->uart); nvic_clear_pending_irq(p->irq); nvic_enable_irq(p->irq);
    cm_mask_interrupts(mask);
    return true;
}
void odn_stm32_rx_pause(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].active || ports[port].paused) return;
    struct rx_port *p = &ports[port]; uint32_t mask = cm_mask_interrupts(1);
    p->paused = true; nvic_disable_irq(p->irq);
    USART_CR1(p->uart) &= ~(USART_CR1_RXNEIE | USART_CR1_RE);
    USART_CR2(p->uart) &= ~USART_CR2_LBDIE;
    (void)USART_SR(p->uart); (void)USART_DR(p->uart); USART_SR(p->uart) = ~USART_SR_LBD;
    nvic_clear_pending_irq(p->irq);
    p->tail = p->head; p->queue_failed = false; p->uart_events.pending_framing = false;
    cm_mask_interrupts(mask);
    odn_rx_reset(&p->engine);
}
void odn_stm32_rx_resume(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].active || !ports[port].paused) return;
    struct rx_port *p = &ports[port]; uint32_t mask = cm_mask_interrupts(1);
    (void)USART_SR(p->uart); (void)USART_DR(p->uart); USART_SR(p->uart) = ~USART_SR_LBD;
    nvic_clear_pending_irq(p->irq); USART_CR2(p->uart) |= USART_CR2_LBDIE;
    USART_CR1(p->uart) |= USART_CR1_RE | USART_CR1_RXNEIE;
    p->paused = false; nvic_enable_irq(p->irq); cm_mask_interrupts(mask);
}
void odn_stm32_rx_stop(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].active) return;
    odn_stm32_rx_pause(port);
    struct rx_port *p = &ports[port]; uint32_t mask = cm_mask_interrupts(1);
    usart_disable(p->uart); p->active = false; p->paused = false;
    gpio_clear(p->enable_port, p->enable_pin);
    cm_mask_interrupts(mask);
}
bool odn_stm32_rx_active(unsigned port)
{ return port < BOARD_DMX_PORT_COUNT && ports[port].active; }
void odn_stm32_rx_uart_isr(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].active) return;
    struct rx_port *p = &ports[port]; const uint32_t status = USART_SR(p->uart);
    unsigned flags = 0;
    if (status & USART_SR_RXNE) flags |= ODN_RX_FLAG_BYTE;
    if (status & USART_SR_LBD) flags |= ODN_RX_FLAG_BREAK;
    if (status & USART_SR_FE) flags |= ODN_RX_FLAG_FRAMING;
    if (status & USART_SR_ORE) flags |= ODN_RX_FLAG_OVERRUN;
    if (status & USART_SR_NE) flags |= ODN_RX_FLAG_NOISE;
    if (flags) p->last_event_ms = sys_now();
    uint8_t byte = 0;
    if (flags & (ODN_RX_FLAG_BYTE | ODN_RX_FLAG_FRAMING | ODN_RX_FLAG_OVERRUN | ODN_RX_FLAG_NOISE))
        byte = (uint8_t)USART_DR(p->uart);
    if (flags & ODN_RX_FLAG_BREAK) USART_SR(p->uart) = ~USART_SR_LBD;
    odn_rx_uart_event(&p->uart_events, flags, byte, enqueue, p);
}
void odn_stm32_rx_service(unsigned port)
{
    if (port >= BOARD_DMX_PORT_COUNT || !ports[port].active || ports[port].paused) return;
    struct rx_port *p = &ports[port];
    for (unsigned i = 0; i < QUEUE_SIZE; ++i) {
        uint32_t mask = cm_mask_interrupts(1);
        if (p->queue_failed) {
            p->tail = p->head; p->queue_failed = false; p->uart_events.pending_framing = false;
            cm_mask_interrupts(mask); odn_rx_reset(&p->engine); break;
        }
        if (p->tail == p->head) { cm_mask_interrupts(mask); break; }
        uint16_t event = p->queue[p->tail]; p->tail = (uint16_t)((p->tail + 1u) % QUEUE_SIZE);
        cm_mask_interrupts(mask);
        if (event == ODN_RX_UART_BREAK) odn_rx_break(&p->engine);
        else if (event == ODN_RX_UART_ERROR) odn_rx_byte(&p->engine, 0, true);
        else odn_rx_byte(&p->engine, (uint8_t)event, false);
    }
    /* E1.11 permits a mark shorter than one second between slots. After a
     * longer idle, deliver the last packet once, then wait for a new break.
     * Account for pending UART/queue events before deciding the line is idle. */
    uint32_t mask = cm_mask_interrupts(1);
    bool idle = p->engine.collecting && !p->queue_failed && p->tail == p->head &&
        !(USART_SR(p->uart) & (USART_SR_RXNE | USART_SR_LBD | USART_SR_FE | USART_SR_ORE | USART_SR_NE)) &&
        (uint32_t)(sys_now() - p->last_event_ms) >= 1100;
    cm_mask_interrupts(mask);
    if (idle) odn_rx_end(&p->engine);
}
bool odn_stm32_rx_get_stats(unsigned port, struct odn_stm32_rx_stats *stats)
{
    if (port >= BOARD_DMX_PORT_COUNT || !stats || !ports[port].active) return false;
    struct rx_port *p = &ports[port];
    *stats = (struct odn_stm32_rx_stats){ p->engine.breaks, p->engine.frames,
        p->engine.invalid_frames, p->engine.errors, p->engine.overflows, p->queue_overflows };
    return true;
}

#ifdef ODN_DEBUG
bool odn_stm32_rx_get_debug(unsigned port, struct odn_rx_debug_stats *stats)
{
    if (port >= BOARD_DMX_PORT_COUNT || !stats || !ports[port].active) return false;
    struct rx_port *p = &ports[port];
    uint32_t mask = cm_mask_interrupts(1);
    *stats = (struct odn_rx_debug_stats){ p->uart_events.raw_noise, p->uart_events.raw_overrun,
        p->uart_events.raw_framing, p->uart_events.deferred_framing, p->queue_peak };
    cm_mask_interrupts(mask);
    return true;
}
#endif
