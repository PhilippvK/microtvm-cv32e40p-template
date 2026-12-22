#include <stdint.h>
#include <stdio.h>
#include <tvm/runtime/crt/platform.h>
#include <tvm/runtime/crt/page_allocator.h>
#include <tvm/runtime/crt/microtvm_rpc_server.h>
#ifdef CV32_GRAPH_EXECUTOR
#include <tvm/runtime/crt/graph_executor_module.h>
#endif

#define MMIO(addr) (*(volatile uint32_t *)(addr))
static uint8_t arena[2 * 1024 * 1024] __attribute__((aligned(16)));
static MemoryManagerInterface *manager;
static uint64_t cycles(void) {
    uint32_t high, low;
    do {
        high = MMIO(0x10000010);
        low = MMIO(0x10000008);
    } while (high != MMIO(0x10000010));
    return ((uint64_t)high << 32) | low;
}
static uint64_t start;
static int timing;

tvm_crt_error_t TVMPlatformInitialize(void) {
    return PageMemoryManagerCreate(&manager, arena, sizeof(arena), 8);
}
tvm_crt_error_t TVMPlatformMemoryAllocate(size_t n, DLDevice dev, void **p) {
    return manager->Allocate(manager, n, dev, p);
}
tvm_crt_error_t TVMPlatformMemoryFree(void *p, DLDevice dev) {
    return manager->Free(manager, p, dev);
}
void TVMPlatformAbort(tvm_crt_error_t code) {
    MMIO(0x10000004) = code ? code : 1;
    for (;;) {}
}
size_t TVMPlatformFormatMessage(char *buf, size_t n, const char *fmt, va_list args) {
    int count = vsnprintf(buf, n, fmt, args);
    if (count < 0 || !n) return 0;
    return (size_t)count < n ? (size_t)count : n - 1;
}
tvm_crt_error_t TVMPlatformTimerStart(void) {
    if (timing) return kTvmErrorPlatformTimerBadState;
    timing = 1;
    start = cycles();
    return kTvmErrorNoError;
}
tvm_crt_error_t TVMPlatformTimerStop(double *sec) {
    uint64_t elapsed = cycles() - start;
    if (!timing) return kTvmErrorPlatformTimerBadState;
    timing = 0;
    *sec = elapsed / 100000000.0;
    return kTvmErrorNoError;
}
tvm_crt_error_t TVMPlatformBeforeMeasurement(void) { return kTvmErrorNoError; }
tvm_crt_error_t TVMPlatformAfterMeasurement(void) { return kTvmErrorNoError; }
tvm_crt_error_t TVMPlatformGenerateRandom(uint8_t *p, size_t n) {
    static uint32_t state = 42;
    while (n--) {
        state = 1664525u * state + 1013904223u;
        *p++ = state >> 24;
    }
    return kTvmErrorNoError;
}
static ssize_t transmit(void *ctx, const uint8_t *src, size_t n) {
    for (size_t i = 0; i < n; ++i) MMIO(0x10000000) = src[i];
    return n;
}
int bench(void) {
    if (TVMPlatformInitialize()) return 1;
    microtvm_rpc_server_t server = MicroTVMRpcServerInit(transmit, NULL);
#ifdef CV32_GRAPH_EXECUTOR
    if (TVMGraphExecutorModule_Register()) return 1;
#endif
    for (;;) {
        uint8_t byte = MMIO(0x1000000c);
        uint8_t *p = &byte;
        size_t n = 1;
        while (n) {
            tvm_crt_error_t err = MicroTVMRpcServerLoop(server, &p, &n);
            if (err == kTvmErrorPlatformShutdown) return 0;
            if (err) return err;
        }
    }
}
