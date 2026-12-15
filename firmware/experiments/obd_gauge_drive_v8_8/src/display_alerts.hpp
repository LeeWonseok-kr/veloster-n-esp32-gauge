#pragma once

#include <cmath>
#include <cstdint>

// 0 = deliberately disabled. A nonzero setting is user policy, NOT an OEM limit.
#ifndef GAUGE_SHIFT_RPM
#define GAUGE_SHIFT_RPM 0
#endif
static_assert(GAUGE_SHIFT_RPM >= 0 && GAUGE_SHIFT_RPM <= 8000,
              "Shift threshold must be disabled (0) or within the displayed RPM range");

namespace gaugev4 {
namespace alerts {
enum class DataState : uint8_t { Waiting, Receiving, Stale, Off };
enum class ShiftState : uint8_t { Disabled, Waiting, Ready, Shift, WarmUp, Caution, HighCaution };

// Display guide from the racing HUD mockup, in 50 RPM steps.
inline constexpr uint16_t kWarmRpm = 6000;
inline uint16_t oilZoneStart(float oilC) {
  if (!std::isfinite(oilC)) return 0;
  if (oilC <= 30) return 3200;
  if (oilC >= 85) return kWarmRpm;
  const float progress = (oilC - 30) / (85 - 30);
  return 3200 + 50 * std::lround(progress * (kWarmRpm - 3200) / 50);
}

inline ShiftState shiftState(float rpm, bool fresh, unsigned threshold=GAUGE_SHIFT_RPM) {
  if (!threshold || threshold>8000) return ShiftState::Disabled;
  if (!fresh || !std::isfinite(rpm) || rpm<0 || rpm>8000) return ShiftState::Waiting;
  return rpm>=threshold ? ShiftState::Shift : ShiftState::Ready;
}

// Ten half-lamps relative to the configured shift point; the final pair fills at -100 and 0 RPM.
inline constexpr int kLampLeadRpm[] = {1900,1650,1400,1150,900,650,400,200,100,0};
inline uint8_t shiftLampCount(float rpm) {
  uint8_t count = 0;
  for (int lead : kLampLeadRpm)
    if (GAUGE_SHIFT_RPM > lead && rpm >= GAUGE_SHIFT_RPM - lead) ++count;
  return count;
}

inline const char* dataLabel(DataState state) {
  switch(state) {
    case DataState::Receiving:return "DATA RX";
    case DataState::Stale:return "DATA STALE";
    case DataState::Off:return "DATA OFF";
    default:return "DATA WAIT";
  }
}
inline const char* shiftLabel(ShiftState state) {
  switch(state) {
    case ShiftState::WarmUp:return "WARM UP";
    case ShiftState::HighCaution:
    case ShiftState::Caution:return "RPM CAUTION";
    case ShiftState::Waiting:return "SHIFT WAIT";
    case ShiftState::Ready:return "SHIFT READY";
    case ShiftState::Shift:return "SHIFT";
    default:return "SHIFT OFF";
  }
}
} // namespace alerts
} // namespace gaugev4
