#include <string.h>
#include <stdio.h>
#include "periph/uart.h"
#include "tsrb.h"
#include "ztimer.h"

#define PING_UART_DEV   UART_DEV(0)
#define PING_BAUDRATE   115200U
#define RX_BUF_SIZE     128U

static uint8_t _rx_mem[RX_BUF_SIZE];
static tsrb_t _rx_rb;

static void _on_rx(void *arg, uint8_t data)
{
    (void)arg;
    tsrb_add_one(&_rx_rb, data);
}

static void _send_line(const char *msg)
{
    uart_write(PING_UART_DEV, (const uint8_t *)msg, strlen(msg));
    uart_write(PING_UART_DEV, (const uint8_t *)"\n", 1);
}

int main(void)
{
    tsrb_init(&_rx_rb, _rx_mem, sizeof(_rx_mem));
    if (uart_init(PING_UART_DEV, PING_BAUDRATE, _on_rx, NULL) != UART_OK) {
        return 1;
    }

    char line[80];
    size_t idx = 0;

    while (1) {
        _send_line("PING_THINGSAT");
        printf("[UART TX] PING_THINGSAT\n");

        uint32_t start = ztimer_now(ZTIMER_MSEC);
        while ((ztimer_now(ZTIMER_MSEC) - start) < 500U) {
            int c = tsrb_get_one(&_rx_rb);
            if (c < 0) {
                ztimer_sleep(ZTIMER_MSEC, 5);
                continue;
            }
            if (c == '\r') {
                continue;
            }
            if (c == '\n') {
                line[idx] = '\0';
                if (idx > 0) {
                    printf("[UART RX] %s\n", line);
                }
                idx = 0;
            } else if (idx + 1 < sizeof(line)) {
                line[idx++] = (char)c;
            }
        }

        ztimer_sleep(ZTIMER_MSEC, 1000U);
    }

    return 0;
}
