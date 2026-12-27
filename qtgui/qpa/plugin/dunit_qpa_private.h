#ifndef DUNIT_QPA_PRIVATE_H
#define DUNIT_QPA_PRIVATE_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Private QPA adapter, same-process C ABI. Not part of Dunit's public SDK ABI. */
enum dunit_qpa_event_kind {
    DUNIT_QPA_NONE = 0, DUNIT_QPA_RESIZE = 1, DUNIT_QPA_INPUT = 2,
    DUNIT_QPA_CLOSE = 3, DUNIT_QPA_SCREEN = 4, DUNIT_QPA_INTERNAL = 5
};
enum dunit_qpa_input_kind {
    DUNIT_QPA_MOVE = 1, DUNIT_QPA_DOWN = 2, DUNIT_QPA_UP = 3,
    DUNIT_QPA_LEAVE = 4, DUNIT_QPA_KEY = 5, DUNIT_QPA_SCROLL = 6,
    DUNIT_QPA_KEY_UP = 7, DUNIT_QPA_FOCUS_IN = 8, DUNIT_QPA_QUIT = 9,
    DUNIT_QPA_FOCUS_OUT = 10, DUNIT_QPA_RELATIVE = 11, DUNIT_QPA_POINTER_MODE = 12
};
typedef struct { uint32_t width,height; } dunit_qpa_size_t;
typedef struct { int32_t x,y; uint32_t width,height; } dunit_qpa_rect_t;
typedef struct {
    dunit_qpa_rect_t screen,work_area;
    uint32_t scale_milli;
} dunit_qpa_screen_t;
typedef struct {
    uint32_t kind,input_kind;
    int32_t x,y;
    uint32_t value;
    dunit_qpa_size_t size;
    dunit_qpa_screen_t screen;
} dunit_qpa_event_t;

/* Init once on the native Qt GUI owner thread, after musl CRT.
 * No SDK argv/env globals are used by this narrow Window bridge; no loader
 * pointers are retained and no application main() hook is required.
 * All other calls must be on that owner thread. Outputs must be writable and
 * naturally aligned. Successful status=0 unless otherwise documented;
 * errors return negative native Dunit errno directly. No Linux translation. */
int32_t dunit_qpa_init(void);
/* Authenticated compositor connection, no surface creation. No real geometry
 * means EOPNOTSUPP and session consumed; never manufacture a default screen. */
int32_t dunit_qpa_connect(dunit_qpa_screen_t *output);
int32_t dunit_qpa_query_screen(dunit_qpa_screen_t *output);
int32_t dunit_qpa_open(uint32_t width,uint32_t height,dunit_qpa_size_t *actual);
int32_t dunit_qpa_query_size(dunit_qpa_size_t *output);
/* 0=no event, 1=event (including INTERNAL); negative errno on failure.
 * No receive wait; a received Configure may require the existing bounded
 * synchronous native ACK transaction. INPUT x/y/value follow native INP1. */
int32_t dunit_qpa_next_event(dunit_qpa_event_t *output);
/* Complete XRGB native-endian u32 image (Qt Format_RGB32 on x86_64).
 * Non-null 4-byte aligned storage immutable and mapped until return,
 * dimensions 1..4096, stride and byte length divisible by 4 and bounded.
 * 0=FRAME_DONE success; 1=geometry changed, query size and supply new image.
 * No retained pointers or published caller-owned memory. */
int32_t dunit_qpa_present(const uint32_t *pixels,size_t byte_len,
    uint32_t width,uint32_t height,size_t stride_bytes);
/* Session can never reopen after close or a failed bootstrap/open. */
int32_t dunit_qpa_close(void);

#ifdef __cplusplus
}
#endif
#endif
