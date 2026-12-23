#pragma once

namespace bench {

// Use the same source paths and animation for both executables.
#ifdef RECTBENCH_STROKE_DASH
inline constexpr bool kDashedStroke = true;
#else
inline constexpr bool kDashedStroke = false;
#endif

inline constexpr auto kStrokeTitle = kDashedStroke ? "StrokeDashbench" : "Strokebench";
inline constexpr auto kStrokeWorkload =
    kDashedStroke ? "designer-stroke-dash-v1" : "designer-strokes-v1";

// The gap exceeds the widest stroke so adjacent round caps stay separate.
inline constexpr float kDashIntervals[] = {12.0f, 10.0f};
inline constexpr float kDashPhase = 0.0f;

} // namespace bench
