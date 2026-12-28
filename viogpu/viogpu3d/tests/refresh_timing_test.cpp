// SPDX-License-Identifier: MPL-2.0
// Standalone host test. Build with cl /W4 /WX /UNDEBUG refresh_timing_test.cpp
#ifdef NDEBUG
#error This test requires assertions.
#endif
#include <cassert>
#include <cstdint>

using LONG = int32_t;

// Model the return values of the WDK primitives for sequential transitions.
LONG InterlockedExchange(volatile LONG *value, LONG next)
{
    LONG previous = *value;
    *value = next;
    return previous;
}
LONG InterlockedCompareExchange(volatile LONG *value, LONG next, LONG expected)
{
    LONG previous = *value;
    if (previous == expected)
        *value = next;
    return previous;
}

using UINT = uint32_t;
using ULONG = uint32_t;
using LONG64 = int64_t;
using ULONG64 = uint64_t;
constexpr UINT D3DKMDT_FREQUENCY_NOTSPECIFIED = ~1u;
struct D3DDDI_RATIONAL
{
    UINT Numerator, Denominator;
};
struct DXGKARG_GETSCANLINE
{
    bool InVerticalBlank;
    UINT ScanLine;
};
ULONG64 KeQueryInterruptTimePrecise(ULONG64 *);

#include "../viogpu_timing.h"

int main()
{
    using namespace VioGpuTiming;
    VSyncInterrupt interrupt;
    assert(!interrupt.Consume());
    assert(interrupt.Signal());
    interrupt.Enable(false);
    assert(!interrupt.Signal());
    assert(!interrupt.Consume());
    interrupt.Enable(true);
    assert(!interrupt.Consume());
    assert(interrupt.Signal());
    assert(interrupt.Signal());
    interrupt.Enable(true);
    assert(interrupt.Consume());
    assert(!interrupt.Consume());

    assert(RefreshRateOf({0, 0}) == 0);
    assert(RefreshRateOf({D3DKMDT_FREQUENCY_NOTSPECIFIED, 1}) == 0);
    assert(RefreshRateOf({120000, 1001}) == 120);
    assert(RefreshRateOf({240, 1}) == 240);
    assert(RefreshRateOf({241, 1}) == 0);
    assert(RefreshRateOf({30, 1}) == 0);

    for (ULONG hz = 60; hz <= 240; ++hz)
    {
        const LONG64 period = Period(hz);
        const LONG64 blank = period / 10;
        const LONG64 edge = period * 10000000;
        assert(NextVSync(edge - 1, period) == edge);
        assert(NextVSync(edge, period) == edge + period);
        assert(NextVSync(edge + 3 * period + period / 2, period) == edge + 4 * period);

        DXGKARG_GETSCANLINE scan = {};
        ScanLine(&scan, edge + blank - 1, hz, 1440);
        assert(scan.InVerticalBlank && scan.ScanLine == 0);
        ScanLine(&scan, edge + blank, hz, 1440);
        assert(!scan.InVerticalBlank && scan.ScanLine == 0);
        ScanLine(&scan, edge + period - 1, hz, 1440);
        assert(!scan.InVerticalBlank && scan.ScanLine == 1439);
        ScanLine(&scan, edge + period, hz, 1440);
        assert(scan.InVerticalBlank && scan.ScanLine == 0);
    }
}
