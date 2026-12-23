# 02: Harden UART command parser, SW UART RX, and telemetry formatting

**What to build:** Prevent corrupted/malformed serial input (embedded `NUL` or control bytes, extreme interval wraps, short mid-frame glitches) from triggering false commands or corrupting decoding, report truncation cleanly from UART status formatting, and tighten host-test compiler warnings—while keeping valid `DEMO` / `NORMAL` / `TOGGLE` command parsing and `9600`-baud `EXTI10` decoding (`ADR-0003`) 100% intact.

**Blocked by:** None (can start immediately)

**Status:** ready-for-agent

## Allowed Scope
- Modify **only**: `telemetry.c`, `tests/Makefile`, `tests/test_pomodoro.c`.
- Do **not** remove or disable `SwUartRx_t` (`ADR-0003`) or change `SW_UART_BIT_US`, `UART_CMD_BUF_SIZE`, or LCD formatting layout (`16x2`).

## Detailed Instructions
1. In `telemetry.c` inside `sw_uart_rx_isr_edge()` and `sw_uart_rx_flush()`:
   - Check `if (dt > (12U * SW_UART_BIT_US))` **before** computing `uint32_t nbits = (dt + (SW_UART_BIT_US / 2U)) / SW_UART_BIT_US;` so extreme `dt` values cannot wrap.
   - When `dt > (12U * SW_UART_BIT_US)`: if `rx->last_level == 1U && rx->bit_pos < 9U`, advance remaining bits as `1U` (`9U - rx->bit_pos`) and push the completed byte; always set `rx->in_frame = false`.
   - Compute `9U - rx->bit_pos` **inside** the `rx->bit_pos < 9U` guard (never before).
   - In `sw_uart_rx_isr_edge()`, when `dt <= 12U * SW_UART_BIT_US` and `nbits == 0U`, abort the malformed frame (`rx->in_frame = false`).
2. In `telemetry.c` inside `telemetry_uart_cmd_feed_char()`:
   - After handling `\r`/`\n` and leading `is_uart_space(ch)`, reject control/non-printable bytes while **still allowing tab/space**:
     ```c
     if (!is_uart_space(ch) && ((unsigned char)ch < 0x20U || (unsigned char)ch > 0x7EU)) {
         parser->overflow = true;
         return UART_CMD_NONE;
     }
     ```
   - This ensures `"DEMO\0GARBAGE\n"` is rejected and `"DEMO\t\n"` still parses as `UART_CMD_DEMO`.
3. In `telemetry.c` inside `telemetry_format_uart_status()`:
   - Store `snprintf` result in `int ret` and return `-1` if `ret < 0 || (size_t)ret >= buf_size`; otherwise return `ret`.
4. In `tests/Makefile`:
   - Change `CFLAGS` to `-std=c11 -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wshadow -pedantic -I..`.
5. In `tests/test_pomodoro.c`:
   - Add assertions for:
     - Embedded `'\0'` (`"DEMO\0GARBAGE\n"` fed byte-by-byte with explicit length) -> `UART_CMD_NONE`, followed by `"NORMAL\n"` -> `UART_CMD_NORMAL` (proves no leak).
     - Control byte (e.g., `0x01`) inside a command -> `UART_CMD_NONE`.
     - Trailing tab (`"DEMO\t\n"`) -> `UART_CMD_DEMO`.
     - `sw_uart_rx` short mid-frame glitch (`dt < SW_UART_BIT_US / 2U`) and extreme timeout (`now_us = start + 0xFFFFFFF0U`) do not push garbage bytes.
     - `telemetry_format_uart_status` with an undersized buffer (e.g., `16` bytes) returns `-1`.

## Acceptance Criteria
- [ ] All existing valid UART command and 9600-baud SW RX tests (`"NORMAL\n"`, `"  demo \r\n"`, `"Toggle\r"`, trailing MSB=`1` `0x81`) still pass unchanged.
- [ ] Embedded `'\0'` and control bytes are rejected without leaking into the next valid command; trailing `\t` still works.
- [ ] `sw_uart_rx` checks timeout before arithmetic and drops short mid-frame glitches safely.
- [ ] `telemetry_format_uart_status` returns `-1` on truncation.
- [ ] `make -C tests test` compiles and passes with zero warnings under `-Wconversion -Wsign-conversion -Wshadow`.
