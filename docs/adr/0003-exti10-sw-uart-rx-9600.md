# EXTI10 + `micros()` 9600-baud software UART RX fallback in Wokwi

Status: accepted (2026-12-08)

Ticket 04 originally polled `Serial.available()` (`USART1` RX on `PA10`, configured at `115200 8N1` alongside `Serial` TX on `PA9`). A live instrumented Wokwi probe on `board-stm32-bluepill` proved two emulator quirks:

```text
[UART-PROBE] rx_edges=46 SR=0x40 CR1=0x20AC BRR=0x271 CRH=0x44444894
[UART-US] 0:32133 1:208 0:313 1:208 0:104 1:104 0:104 1:105 0:416 1:209 0:108 1:100 0:104 1:208 0:105 1:208
```

1. `$serialMonitor:TX` drives `PA10` at **9600 baud** (`104 µs/bit`, exact 46 bit-edges for `"NORMAL\n"`), ignoring `USART1->BRR = 0x271` (`115200` baud) and RFC2217 `SET-BAUDRATE 115200`.
2. `USART1->SR` remained `0x40` (`RXNE = 0`, `FE = 0`, `ORE = 0`) even with `CR1 = 0x20AC` (`UE=1, RXNEIE=1, RE=1`) and `PA10` receiving all 46 edges.

## Decision

Keep `Serial.begin(115200)` (`PA9` TX) and `Serial.available()` polling intact for standard hardware, and add a non-blocking `SwUartRx_t` 9600-baud decoder (`telemetry.h/.c`, TDD'd in `tests/test_pomodoro.c`) driven by `EXTI10` (`CHANGE` on `PA10`) + `micros()` timestamps in `sketch.ino`.

## Consequences

- Runtime `DEMO`/`NORMAL`/`TOGGLE` commands typed into the Wokwi Serial Monitor work reliably without degrading `115200` baud TX telemetry.
- Requires zero blocking delays (`isr_uart_rx_exti` records bit transitions in O(1); `sw_uart_rx_flush`/`sw_uart_rx_pop` drain in `Task_DisplayTelemetry`).
- Documented alongside `ADR-0001` and `ADR-0002` as an observed Wokwi `board-stm32-bluepill` peripheral-emulation limitation for the ELEE426 final report.
