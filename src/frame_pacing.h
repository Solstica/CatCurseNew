#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace cat {
// Relative duration in 100 ns ticks, for Windows' one-shot waitable timer.
// Count a frame from the previous DRAW START, not from when the CPU completed
// drawing it. In a sustained overload do not queue several catch-up frames:
// complete one draw, yield for at least 1 ms, then sample current wall time again.
inline std::int64_t frameDelay100ns(double lastStartMs,double issuedMs,int targetHz){
    if(targetHz<=0 || !std::isfinite(lastStartMs) || !std::isfinite(issuedMs))return 10000;
    double budget=1000.0/targetHz;
    double spent=std::max(0.,issuedMs-lastStartMs);
    return static_cast<std::int64_t>(std::ceil(std::max(1.,budget-spent)*10000.));
}
}
