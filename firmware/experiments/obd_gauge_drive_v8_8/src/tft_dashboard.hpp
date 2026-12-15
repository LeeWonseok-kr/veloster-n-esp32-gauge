#pragma once
#include "model.hpp"
#include <TFT_eSPI.h>
#include <safety_state.hpp>
#include "startup_sweep.hpp"
#if GAUGE_NO_SLEEP_CEREMONY && GAUGE_RPM_ANIMATION
#include "thermal_hud.hpp"
#define GAUGE_THERMAL_HUD 1
#else
#define GAUGE_THERMAL_HUD 0
#endif

class TftDashboard final {
 public:
  bool begin();
  void startBootSweep();
  bool bootSweepActive() const;
  void render(const gaugev4::model::Frame& frame);
  void setCanStatus(CanPhase phase);
  void setBacklight(bool on);
  void setSleeping(bool asleep);
  void setTrialRate(unsigned hz);
 private:
  void text(const char* value,int x,int y,int font,uint16_t color,int width,uint16_t background=TFT_BLACK);
  void gearCell(const DashboardFrame& frame,uint16_t bg,bool whole);
  void rpm(const gaugev4::model::Frame& frame);
  void wheel(int x,int y,const std::array<char,8>& psi,const std::array<char,8>& temp,bool valid,bool pressureChanged,bool temperatureChanged);
  void temperature(int y,const char* label,const std::array<char,8>& value,uint16_t color=TFT_WHITE,bool hot=false,bool changed=false);
  void pedal(const std::array<char,8>& value);
  void boost(const DashboardFrame& frame);
  void bottom(int x,const char* label,const char* value,const char* unit);
  void footer(const gaugev4::model::Frame& frame);
  void push(int x,int y,int w,int h);
  gaugev4::model::Frame nextSlice(const gaugev4::model::Frame& frame);
#if GAUGE_THERMAL_HUD
  gaugev4::hud::State hud_{};
  gaugev4::hud::Display prior_{};
  void alertOverlay(uint16_t bg,bool whole,bool gearChanged);
#endif
  TFT_eSPI panel_{};
  TFT_eSprite tft_{&panel_};
  gaugev4::model::Frame previous_{};
  CanPhase canPhase_{CanPhase::Boot};
  bool hasPrevious_{false},begun_{false},statusDirty_{true};
  unsigned trialRate_{0};
  unsigned slowCell_{0};
  gaugev4::startup::Sweep sweep_;
  bool drawingSweep_{false};
  bool drawingWait_{false};
#if GAUGE_RPM_ANIMATION
  void shiftLamps(uint8_t count, uint32_t now);
  int lampPattern_ = -1;
  uint16_t shiftOnMs_ = 0;
  uint16_t smoothRpmBar(uint16_t target, uint32_t now, bool reset);
  uint16_t barOrigin_{0}, barTarget_{0};
  uint32_t barStarted_{0}, lastBarFrame_{0}, shiftStarted_{0};
#endif
};
