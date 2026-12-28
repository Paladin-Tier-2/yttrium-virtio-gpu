/*
 * Copyright (C) 2026 Zededa, Inc.
 *
 * Written By: Mikhail Malyshev <mike.malyshev@gmail.com>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met :
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and / or other materials provided with the distribution.
 * 3. Neither the names of the copyright holders nor the names of their contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */
#pragma once

// Timing grid and scanline model adapted from Mikhail Malyshev and Ngo Quoc Dat,
// virtio-win/kvm-guest-drivers-windows b225915f76 and 918c70dc91.
namespace VioGpuTiming
{
// The timer and ISR run at different IRQLs. Keep the interrupt mask and
// pending bit in one word so a disabled tick cannot survive a re-enable.
class VSyncInterrupt
{
  public:
    void Enable(bool enabled)
    {
        if (enabled)
            InterlockedCompareExchange(&m_state, Armed, Masked);
        else
            InterlockedExchange(&m_state, Masked);
    }

    bool Signal()
    {
        // Retry the interrupt NOP next tick if the queue was full.
        return InterlockedCompareExchange(&m_state, Pending, Armed) != Masked;
    }

    bool Consume()
    {
        return InterlockedCompareExchange(&m_state, Armed, Pending) == Pending;
    }

  private:
    enum : LONG { Masked, Armed, Pending };
    volatile LONG m_state = Armed;
};

inline ULONG RefreshRateOf(const D3DDDI_RATIONAL &frequency)
{
    if (!frequency.Denominator || frequency.Denominator == D3DKMDT_FREQUENCY_NOTSPECIFIED ||
        frequency.Numerator == D3DKMDT_FREQUENCY_NOTSPECIFIED)
    {
        return 0;
    }
    ULONG rate = (ULONG)(((ULONG64)frequency.Numerator + frequency.Denominator / 2) / frequency.Denominator);
    return rate >= 60 && rate <= 240 ? rate : 0;
}

inline LONG64 InterruptTime()
{
    ULONG64 qpc;
    return (LONG64)KeQueryInterruptTimePrecise(&qpc);
}

inline LONG64 Period(ULONG rate)
{
    return 10000000LL / rate;
}

// Align each tick to the same interrupt-time grid as GetScanLine. After
// a late callback, skip missed blanks rather than issuing back-to-back flips.
inline LONG64 NextVSync(LONG64 now, LONG64 period)
{
    return (now / period + 1) * period;
}

inline void ScanLine(DXGKARG_GETSCANLINE *result, LONG64 now, ULONG rate, ULONG lines)
{
    LONG64 period = Period(rate);
    LONG64 blank = period / 10;
    LONG64 phase = now % period;
    result->InVerticalBlank = phase < blank;
    result->ScanLine = phase < blank ? 0 : (UINT)(lines * (phase - blank) / (period - blank));
}
}
