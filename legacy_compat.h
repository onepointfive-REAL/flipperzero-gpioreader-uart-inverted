#pragma once

#include <string.h>
#include <furi.h>
#include <furi_hal.h>
#include <furi_hal_gpio.h>
#include <furi_hal_serial.h>
#include <furi_hal_serial_control.h>
#include <stm32wbxx_ll_usart.h>
#include <dolphin/dolphin.h>

/* 1. Fix missing DOLPHIN_DEED macro */
#ifndef DOLPHIN_DEED
#define DOLPHIN_DEED(deed) dolphin_deed(deed)
#endif

/* 2. Suppress deprecated view_dispatcher_enable_queue warning */
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

/* 3. Safe no-op Cli stubs so usb_uart_vcp_init never touches missing records */
typedef void Cli;
#ifndef RECORD_CLI
#define RECORD_CLI "cli"
#endif
#define furi_record_open(name) ((strcmp((name), RECORD_CLI) == 0) ? NULL : furi_record_open(name))
#define furi_record_close(name) do { if(strcmp((name), RECORD_CLI) != 0) furi_record_close(name); } while(0)
#define cli_session_open(cli, arg) UNUSED(cli)
#define cli_session_close(cli) UNUSED(cli)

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

    /* Switch RX pin from PullUp to PullDown so 0V inverted idle doesn't float high */
    if(ch == FuriHalSerialIdUsart) {
        furi_hal_gpio_init_ex(
            &gpio_usart_rx, GpioModeAltFunctionPushPull, GpioPullDown, GpioSpeedVeryHigh, GpioAltFn7USART1);
    } else {
        furi_hal_gpio_init_ex(
            &gpio_ext_pc0, GpioModeAltFunctionPushPull, GpioPullDown, GpioSpeedVeryHigh, GpioAltFn8LPUART1);
    }

    LL_USART_Disable(usart);
    LL_USART_SetTXPinLevel(usart, LL_USART_TXPIN_LEVEL_INVERTED);
    LL_USART_SetRXPinLevel(usart, LL_USART_RXPIN_LEVEL_INVERTED);
    LL_USART_Enable(usart);
    while(!(LL_USART_IsActiveFlag_TEACK(usart) && LL_USART_IsActiveFlag_REACK(usart))) {
    }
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

static inline void furi_hal_uart_init(uint8_t ch, uint32_t baud) {
    if(!_compat_handles[ch]) {
        _compat_handles[ch] = furi_hal_serial_control_acquire(ch);
        if(_compat_handles[ch]) {
            furi_hal_serial_init(_compat_handles[ch], baud);
            _compat_apply_invert(ch);
        }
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

/* Keep console_disable/enable mapped to USART1 init/deinit as legacy usb_uart_bridge.c expects */
static inline void furi_hal_console_disable(void) {
    furi_hal_uart_init(FuriHalSerialIdUsart, 115200);
}

static inline void furi_hal_console_enable(void) {
    furi_hal_uart_deinit(FuriHalSerialIdUsart);
}

static inline void furi_hal_uart_set_br(uint8_t ch, uint32_t baud) {
    if(_compat_handles[ch]) {
        bool had_cb = (_compat_cbs[ch] != NULL);
        if(had_cb) {
            furi_hal_serial_async_rx_stop(_compat_handles[ch]);
        }
        furi_hal_serial_set_br(_compat_handles[ch], baud);
        _compat_apply_invert(ch);
        if(had_cb) {
            furi_hal_serial_async_rx_start(
                _compat_handles[ch], _compat_rx_trampoline, (void*)(uintptr_t)ch, false);
        }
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
