#pragma once

#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_serial.h>
#include <furi_hal_serial_control.h>
#include <stm32wbxx_ll_usart.h>
#include <dolphin/dolphin.h>
#include <cli/cli_vcp.h>

/* 1. Fix missing DOLPHIN_DEED macro */
#ifndef DOLPHIN_DEED
#define DOLPHIN_DEED(deed) dolphin_deed(deed)
#endif

/* 2. Suppress deprecated view_dispatcher_enable_queue warning */
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

/* 3. Fix old Cli / cli_vcp API */
typedef CliVcp Cli;
#ifndef RECORD_CLI
#define RECORD_CLI RECORD_CLI_VCP
#endif
#define cli_session_open(cli, arg) cli_vcp_enable(cli)
#define cli_session_close(cli) cli_vcp_disable(cli)

/* 4. Map old FuriHalUartId & furi_hal_uart_* calls to modern furi_hal_serial_* + Inversion */
#define FuriHalUartIdUSART1  FuriHalSerialIdUsart
#define FuriHalUartIdLPUART1 FuriHalSerialIdLpuart

typedef enum {
    UartIrqEventRXNE = FuriHalSerialRxEventData,
} UartIrqEvent;

typedef void (*LegacyUartIrqCb)(UartIrqEvent ev, uint8_t data, void* context);

static FuriHalSerialHandle* _compat_handles[FuriHalSerialIdMax] = {NULL};
static LegacyUartIrqCb _compat_cbs[FuriHalSerialIdMax] = {NULL};
static void* _compat_ctxs[FuriHalSerialIdMax] = {NULL};

static inline void _compat_apply_invert(uint8_t ch) {
    USART_TypeDef* usart = (ch == FuriHalSerialIdUsart) ? USART1 : LPUART1;
    LL_USART_Disable(usart);
    LL_USART_SetTXPinLevel(usart, LL_USART_TXPIN_LEVEL_INVERTED);
    LL_USART_SetRXPinLevel(usart, LL_USART_RXPIN_LEVEL_INVERTED);
    LL_USART_Enable(usart);
}

static inline void _compat_rx_trampoline(
    FuriHalSerialHandle* handle,
    FuriHalSerialRxEvent event,
    void* context) {
    uint8_t ch = (uint8_t)(uintptr_t)context;
    if((event & FuriHalSerialRxEventData) && _compat_cbs[ch]) {
        while(furi_hal_serial_async_rx_available(handle)) {
            uint8_t data = furi_hal_serial_async_rx(handle);
            _compat_cbs[ch](UartIrqEventRXNE, data, _compat_ctxs[ch]);
        }
    }
}

static inline void furi_hal_console_disable(void) {
    if(!_compat_handles[FuriHalSerialIdUsart]) {
        _compat_handles[FuriHalSerialIdUsart] =
            furi_hal_serial_control_acquire(FuriHalSerialIdUsart);
        furi_hal_serial_init(_compat_handles[FuriHalSerialIdUsart], 115200);
        _compat_apply_invert(FuriHalSerialIdUsart);
    }
}

static inline void furi_hal_console_enable(void) {
    if(_compat_handles[FuriHalSerialIdUsart]) {
        furi_hal_serial_async_rx_stop(_compat_handles[FuriHalSerialIdUsart]);
        furi_hal_serial_deinit(_compat_handles[FuriHalSerialIdUsart]);
        furi_hal_serial_control_release(_compat_handles[FuriHalSerialIdUsart]);
        _compat_handles[FuriHalSerialIdUsart] = NULL;
    }
}

static inline void furi_hal_uart_init(uint8_t ch, uint32_t baud) {
    if(!_compat_handles[ch]) {
        _compat_handles[ch] = furi_hal_serial_control_acquire(ch);
        furi_hal_serial_init(_compat_handles[ch], baud);
        _compat_apply_invert(ch);
    }
}

static inline void furi_hal_uart_deinit(uint8_t ch) {
    if(_compat_handles[ch]) {
        furi_hal_serial_async_rx_stop(_compat_handles[ch]);
        furi_hal_serial_deinit(_compat_handles[ch]);
        furi_hal_serial_control_release(_compat_handles[ch]);
        _compat_handles[ch] = NULL;
    }
}

static inline void furi_hal_uart_set_br(uint8_t ch, uint32_t baud) {
    if(_compat_handles[ch]) {
        furi_hal_serial_set_br(_compat_handles[ch], baud);
        _compat_apply_invert(ch);
    }
}

static inline void furi_hal_uart_set_irq_cb(uint8_t ch, LegacyUartIrqCb cb, void* ctx) {
    _compat_cbs[ch] = cb;
    _compat_ctxs[ch] = ctx;
    if(_compat_handles[ch]) {
        if(cb) {
            furi_hal_serial_async_rx_start(
                _compat_handles[ch], _compat_rx_trampoline, (void*)(uintptr_t)ch, false);
        } else {
            furi_hal_serial_async_rx_stop(_compat_handles[ch]);
        }
    }
}

static inline void furi_hal_uart_tx(uint8_t ch, const uint8_t* data, size_t size) {
    if(_compat_handles[ch]) {
        furi_hal_serial_tx(_compat_handles[ch], data, size);
    }
}

/* 5. Stub missing ActiveConnection icon so no extra PNG is needed */
#include <gui/icon.h>
#include <gui/icon_i.h>
static const uint8_t _dummy_icon_data[] = {0x00};
static const uint8_t* const _dummy_icon_frames[] = {_dummy_icon_data};
static const Icon I_ActiveConnection_50x64 = {
    .width = 1,
    .height = 1,
    .frame_count = 1,
    .frame_rate = 0,
    .frames = _dummy_icon_frames,
};

