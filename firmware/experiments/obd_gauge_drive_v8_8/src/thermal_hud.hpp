#pragma once
#include "model.hpp"
#include <cstdlib>

namespace gaugev4::hud {
// Display policy only. None of these values represents an OEM control limit.
constexpr int oilLimit=130, waterLimit=110, intakeLimit=60, releaseGap=3;
constexpr unsigned peakHoldMs=3000, peakReturnMs=500;
constexpr uint16_t hotBackground=0xb883;
using Field=std::array<char,8>;
inline bool available(const Field& f) {return f[0] && !(f[0]=='-'&&f[1]=='-');}
inline bool high(const Field& f,int limit,bool latched) {
  if(!available(f))return false;
  const int degrees=std::atoi(f.data());
  return degrees>=limit || (latched && degrees>limit-releaseGap);
}
inline uint16_t tire(const Field& temp) {
  if(!available(temp))return 0x4208;
  const int t=std::atoi(temp.data());
  return t<25?0x22ff:t<35?0x4e7f:t<55?0x4731:t<70?0xfd05:0xe126;
}
struct Peak {
  int value=0;
  uint32_t at=0;
  int update(int current,bool valid,uint32_t now){
    const uint32_t elapsed=now-at;
    if(!valid||current>=value||elapsed>=peakHoldMs+peakReturnMs){
      at=now;value=valid?current:0;
      return 0;
    }
    const float x=elapsed<=peakHoldMs?0.f:float(elapsed-peakHoldMs)/peakReturnMs;
    const int mark=value-std::lround((value-current)*x*x*(3-2*x));
    return mark>current?mark:0;
  }
};
enum class Notice : uint8_t {None, Cold, Severe, Oil, Water, Both, Complete, NoOil, NoWater, Missing};
struct Display {
  bool oil=false,water=false,intake=false,warming=false,complete=false,held=false;
  uint32_t completedAt=0,arrowAt=0;
  int phase=0,rpmX=0,boostY=0;
  Notice notice=Notice::None;
  bool hot() const {return oil||water;}
  bool arrows() const {return hot()||held;}
  bool red() const {return hot()||notice==Notice::Severe;}
  const char* message() const {
    switch(notice){
      case Notice::Cold: case Notice::Severe:return "RPM CAUTION";
      case Notice::Oil:return "OIL HOT";
      case Notice::Water:return "WTR HOT";
      case Notice::Both:return "OIL + WTR HOT";
      case Notice::Complete:return "WARM UP COMPLETE";
      case Notice::NoOil:return "OIL --";
      case Notice::NoWater:return "WTR --";
      case Notice::Missing:return "OIL --  WTR --";
      default:return "";
    }
  }
};
struct State {
  Peak rpm,boost;
  Display ui{};
  void update(model::Frame& f,uint32_t now,bool demo){
    const auto& d=f.dashboard;
    if(!demo&&f.dataState==alerts::DataState::Off){*this={};return;}
    const bool valid=available(d.rpmText);
    const int r=valid?std::atoi(d.rpmText.data()):0;
    // Peak positions use the live inputs before bar easing. A demo has its own lifetime.
    const int pr=rpm.update(r,valid,now);
    const int pb=boost.update(d.boostEndpointPixels,d.boostValid,now);
    ui.rpmX=pr?std::clamp(4+pr*472/8000,6,473):0;
    ui.boostY=pb?std::clamp(218-pb*118/480,102,216):0;
    if(demo)return;
    const bool wasArrows=ui.arrows();
    ui.water=high(d.coolantText,waterLimit,ui.water);
    ui.oil=high(d.oilText,oilLimit,ui.oil);
    ui.intake=high(d.intakeText,intakeLimit,ui.intake);
    const bool oilOk=f.oilZoneRpm&&available(d.oilText),waterOk=available(d.coolantText);
    const bool cold=oilOk&&f.warmingUp();
    if(!oilOk||!waterOk||cold||ui.hot()||now-ui.completedAt>=2000)ui.complete=false;
    if(ui.warming&&oilOk&&waterOk&&!cold&&!ui.hot()){
      ui.complete=true;ui.completedAt=now;
    }
    ui.warming=cold&&waterOk&&!ui.hot();
    const int excess=r-int(f.oilZoneRpm);
    ui.held=cold&&valid&&(excess>=0||(ui.held&&excess>-100));
    if(ui.held)f.shift=r>=6800?alerts::ShiftState::HighCaution:alerts::ShiftState::Caution;
    ui.notice=ui.hot()?(ui.oil&&ui.water?Notice::Both:ui.oil?Notice::Oil:Notice::Water):
      ui.held?(r>=6800?Notice::Severe:Notice::Cold):
      ui.complete?Notice::Complete:!oilOk?(!waterOk?Notice::Missing:Notice::NoOil):
      !waterOk?Notice::NoWater:Notice::None;
    if(!ui.arrows()||!wasArrows){ui.arrowAt=now;ui.phase=0;}
    else {
      const unsigned period=ui.hot()?125:235-155*std::clamp(excess,0,1850)/1850;
      const uint32_t steps=(now-ui.arrowAt)/period;
      ui.phase=(ui.phase+steps)%3;ui.arrowAt+=steps*period;
    }
  }
};
} // namespace gaugev4::hud
