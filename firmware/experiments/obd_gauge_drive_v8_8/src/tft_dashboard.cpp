#include "tft_dashboard.hpp"
#include "hal/tft_init_gate.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#if GAUGE_LED_CONTROL
#include <Arduino.h>
#include <board_pins.hpp>
#endif

namespace {
constexpr uint16_t gray=0x7bef,dim=0x4208,orange=0xfd20;
bool missing(const std::array<char,8>& v) {return v[0]=='-' && v[1]=='-';}
}

bool TftDashboard::begin() {
  begun_=false;hasPrevious_=false;statusDirty_=true;slowCell_=0;
#if GAUGE_PCB_REVA
  setBacklight(false);
  digitalWrite(7,HIGH);pinMode(7,OUTPUT);delay(20);
#endif
  panel_.init();panel_.setRotation(1);
  if(!tft_init::hasExpectedGeometry(panel_.width(),panel_.height()))return false;
  // Compose erase + redraw in RAM; send only completed dirty rectangles.
  // 8-bit canvas uses ~154 KB without changing PSRAM/pin/clock configuration.
  tft_.setColorDepth(8);
  if(!tft_.createSprite(480,320))return false; // setup locks CAN on allocation failure.
  tft_.setTextWrap(false,false);tft_.fillScreen(TFT_BLACK);begun_=true;
  for(int y:{71,255,302})tft_.drawFastHLine(0,y,480,dim);
  for(int x:{154,302,396,438})tft_.drawFastVLine(x,72,183,dim);
  for(int y:{132,193})tft_.drawFastHLine(303,y,93,dim);
  for(int x:{160,320})tft_.drawFastVLine(x,256,46,dim);
#if GAUGE_RPM_ANIMATION
  text("x1000",24,20,1,gray,42);
#else
  text("RPM x1000",48,1,1,gray,94);
#endif
  for(int i=1;i<=8;++i){char label[2]={static_cast<char>('0'+i),0};
    const int x=4+i*59;text(label,std::min(470,x),14,2,TFT_WHITE,20);
    tft_.drawFastVLine(std::min(475,x),32,5,gray);}
  text("TPMS",64,75,2,TFT_WHITE,92);text("REF",135,79,1,gray,26);
  text("psi / C",77,241,1,gray,146);
  text("RPM",228,195,1,gray,96);
  tft_.pushSprite(0,0);
  return true;
}

void TftDashboard::push(int x,int y,int w,int h) {tft_.pushSprite(x,y,x,y,w,h);}

void TftDashboard::setBacklight(bool on) {
#if GAUGE_LED_CONTROL
  digitalWrite(pins::kTftBacklight,on?HIGH:LOW);
  pinMode(pins::kTftBacklight,OUTPUT);
#else
  (void)on; // r7: LED tied to 3.3V, never drive GPIO13.
#endif
}
void TftDashboard::startBootSweep() {
#if GAUGE_LED_CONTROL
  sweep_.start(millis());hasPrevious_=false;statusDirty_=true;
#endif
}
bool TftDashboard::bootSweepActive() const {
#if GAUGE_LED_CONTROL
  return sweep_.active(millis());
#else
  return false;
#endif
}
void TftDashboard::setSleeping(bool asleep) {
  if(asleep){sweep_.cancel();drawingSweep_=false;}

#if GAUGE_LED_CONTROL
  setBacklight(false);
#if GAUGE_PCB_REVA
  if(asleep){
    if(begun_){panel_.writecommand(0x28);panel_.writecommand(0x10);delay(120);}
    digitalWrite(7,LOW);pinMode(7,OUTPUT);
    return;
  }
  if(!begun_)return;
  digitalWrite(7,HIGH);delay(20);
  // RevA removes panel VCC. Sleep-out alone cannot restore its registers.
  panel_.init();panel_.setRotation(1);tft_.pushSprite(0,0);
  hasPrevious_=false;statusDirty_=true;
#else
  if(!begun_)return;
  if(asleep){panel_.writecommand(0x28);panel_.writecommand(0x10);delay(120);}
  else {panel_.writecommand(0x11);delay(120);panel_.writecommand(0x29);hasPrevious_=false;statusDirty_=true;}
#endif
#else
  (void)asleep;
#endif
}
void TftDashboard::setCanStatus(CanPhase phase) {
  if(canPhase_!=phase){canPhase_=phase;statusDirty_=true;}
}
void TftDashboard::setTrialRate(unsigned rate) {
  if(trialRate_!=rate){trialRate_=rate;statusDirty_=true;}
}
void TftDashboard::text(const char* value,int x,int y,int font,uint16_t color,int width,uint16_t background) {
  // Use real font metrics on hardware, falling back for long/negative values.
  while(tft_.textWidth(value,font)>width && font>1)font=font==8?4:font==4?2:1;
  tft_.setTextDatum(TC_DATUM);tft_.setTextColor(color,background);
  tft_.drawString(value,x,y,font);
}

void TftDashboard::rpm(const gaugev4::model::Frame& frame) {
  const auto& d=frame.dashboard;
  const bool zoneChanged=!hasPrevious_ || frame.oilZoneRpm!=previous_.oilZoneRpm;
  const int filled=std::min<unsigned>(480,d.rpmBarPixels)*472/480;
  const int yellowRpm=frame.oilZoneRpm ? frame.oilZoneRpm : config::kRpmYellowStart;
  const int yellow=yellowRpm*472/8000,red=config::kRpmRedStart*472/8000;
#if GAUGE_RPM_ANIMATION
  tft_.fillRect(4,39,red,25,dim);
  if (frame.warmingUp()) tft_.fillRect(4+yellow,39,red-yellow,25,0x8320);
#else
  tft_.fillRect(4,39,472,25,missing(d.rpmText)?TFT_BLACK:dim);
#endif
  if(filled>0)tft_.fillRect(4,39,std::min(filled,yellow),25,TFT_CYAN);
  if(filled>yellow)tft_.fillRect(4+yellow,39,std::min(filled,red)-yellow,25,TFT_YELLOW);
#if GAUGE_RPM_ANIMATION
  const int oldFill=std::min<unsigned>(480,previous_.dashboard.rpmBarPixels)*472/480;
  if (!hasPrevious_ || std::max(filled,red)!=std::max(oldFill,red)
#if GAUGE_THERMAL_HUD
      || prior_.rpmX>=red+2
#endif
      ) {
    const int width=472-red;
    tft_.fillRect(4+red,39,width,25,TFT_BLACK);
    if (filled>red) tft_.fillRect(4+red,39,filled-red,25,0x7800);
    for (int row=0;row<25;++row) {
      for (int x=-(row%12);x<width;x+=12) {
        const int left=std::max(0,x),end=std::min(width,x+3);
        if (end>left) tft_.fillRect(4+red+left,39+row,end-left,1,TFT_RED);
      }
    }
  }
#if GAUGE_THERMAL_HUD
  if(const int x=hud_.ui.rpmX){
    tft_.fillRect(x-2,39,5,25,TFT_BLACK);
    tft_.fillRect(x-1,39,3,25,TFT_WHITE);
  }
  if(zoneChanged){
    // Restore scale ticks covered by the previous pointer without touching the labels.
    tft_.fillRect(4,30,472,9,TFT_BLACK);
    for(int i=1;i<=8;++i)tft_.drawFastVLine(std::min(475,4+i*59),32,5,gray);
    if(frame.warmingUp())for(int i=0;i<=7;++i)tft_.fillRect(4+yellow-i,38-i,1+2*i,1,TFT_YELLOW);
    push(4,30,472,9);
  }
#endif
  if (zoneChanged) {
    tft_.fillRect(4,65,472,2,TFT_BLACK);
    const auto lampX=[](unsigned i) {
      return 4+std::max(0,GAUGE_SHIFT_RPM-gaugev4::alerts::kLampLeadRpm[i])*472/8000;
    };
    const int first=lampX(0),warn=lampX(4),urgent=lampX(8);
    if (frame.warmingUp()) {
      tft_.fillRect(4+yellow,65,urgent-4-yellow,2,TFT_YELLOW);
    } else {
      tft_.fillRect(first,65,warn-first,2,TFT_WHITE);
      tft_.fillRect(warn,65,urgent-warn,2,TFT_YELLOW);
    }
    tft_.fillRect(urgent,65,476-urgent,2,TFT_RED);
  }
#else
  if(filled>red)tft_.fillRect(4+red,39,filled-red,25,TFT_RED);
  tft_.fillRect(4+red,65,472-red,2,TFT_RED);
#endif
  if(zoneChanged || !gaugev4::kDriveUi)push(4,39,472,28);
  else {
    const int old=std::min<unsigned>(480,previous_.dashboard.rpmBarPixels)*472/480;
    if(old!=filled)push(4+std::min(old,filled),39,std::abs(old-filled),25);
#if GAUGE_THERMAL_HUD
    if(prior_.rpmX!=hud_.ui.rpmX){
      if(prior_.rpmX)push(prior_.rpmX-2,39,5,25);
      if(hud_.ui.rpmX)push(hud_.ui.rpmX-2,39,5,25);
    }
#endif
  }
}

void TftDashboard::gearCell(const DashboardFrame& d,uint16_t bg,bool whole) {
  const auto& old=previous_.dashboard;
  const bool light=bg==TFT_WHITE || bg==TFT_YELLOW;
  const uint16_t ink=light ? TFT_BLACK : TFT_WHITE;
  const uint16_t caption=bg==TFT_BLACK ? gray : ink;
  if(whole) {
    tft_.fillRect(155,72,147,183,bg);
    text("RPM",228,195,1,caption,96,bg);
  }
  if(whole || !hasPrevious_ || d.rpmText!=old.rpmText) {
    if(!whole)tft_.fillRect(180,205,96,26,bg);
    text(d.rpmText.data(),228,205,4,missing(d.rpmText)?caption:ink,94,bg);
    if(!whole)push(180,205,96,26);
  }
  const bool reverse=d.gearText[0]=='R',neutral=d.gearText[0]=='N';
  if(whole || !hasPrevious_ || d.gearText!=old.gearText) {
    if(!whole)tft_.fillRect(155,116,147,78,bg);
    const bool letter=reverse || neutral;
    tft_.setTextSize(letter?3:1);
    uint16_t digitColor=bg!=TFT_BLACK?ink:missing(d.gearText)?gray:orange;
#if GAUGE_THERMAL_HUD
    if(hud_.ui.arrows()&&!missing(d.gearText))digitColor=TFT_WHITE;
#endif
    text(d.gearText.data(),228,116,letter?4:8,digitColor,140,bg);
    tft_.setTextSize(1);
#if GAUGE_THERMAL_HUD
    if(!whole&&!hud_.ui.arrows())push(155,116,147,78);
#else
    if(!whole)push(155,116,147,78);
#endif
  }
  if(whole || !hasPrevious_ || reverse!=(old.gearText[0]=='R') || neutral!=(old.gearText[0]=='N')) {
    if(!whole)tft_.fillRect(155,235,147,16,bg);
    text(gaugev4::kDriveUi ? (reverse?"R REF":neutral?"N EST":"GEAR EST") : "GEAR",228,235,2,caption,138,bg);
    if(!whole)push(155,235,147,16);
  }
#if GAUGE_THERMAL_HUD
  alertOverlay(bg,whole,d.gearText!=old.gearText);
#endif
  if(whole)push(155,72,147,183);
}
#if GAUGE_THERMAL_HUD
void TftDashboard::alertOverlay(uint16_t bg,bool whole,bool gearChanged) {
  using namespace gaugev4::hud;
  const auto& ui=hud_.ui;
  const uint16_t signal=ui.red()?TFT_RED:TFT_YELLOW;
  if(whole || prior_.notice!=ui.notice){
    const bool done=ui.notice==Notice::Complete;
    const uint16_t fill=ui.arrows()?signal:done?TFT_CYAN:bg;
    if(ui.notice!=Notice::None){
      tft_.fillRect(155,72,147,32,fill);
      if(ui.arrows()){
        for(int y=0;y<19;++y)tft_.fillRect(170-y/2,78+y,1+2*(y/2),1,TFT_BLACK);
        text("!",170,85,1,fill,8,TFT_BLACK);
      }
      text(ui.message(),ui.arrows()?240:228,80,2,ui.arrows()||done||fill==TFT_WHITE||fill==TFT_YELLOW?TFT_BLACK:TFT_WHITE,ui.arrows()?118:143,fill);
    }else if(!whole)tft_.fillRect(155,72,147,32,bg);
    if(!whole)push(155,72,147,32);
  }
  if(!ui.arrows() || (!whole&&!gearChanged&&ui.phase==prior_.phase&&ui.red()==prior_.red()))return;
  // Keep clear of the center glyph, including wide N/R and missing-gear dashes.
  for(int x:{177,280}){
    for(int i=0;i<3;++i){
      const uint16_t c=ui.phase==i?signal:ui.red()?0x8000:0x8300;
      for(int j=-10;j<=10;++j)
        tft_.fillRect(x+j,127+i*15+5-std::abs(j)/2,1,6,c);
    }
    if(!whole&&!gearChanged)push(x-12,126,24,44);
  }
  if(!whole&&gearChanged)push(155,116,147,78);
}
#endif
void TftDashboard::wheel(int x,int y,const std::array<char,8>& psi,
                          const std::array<char,8>& temp,bool valid,bool pressureChanged,bool temperatureChanged) {
  tft_.fillRect(x-36,y,72,70,TFT_BLACK);
  uint16_t fill=valid?TFT_CYAN:dim;
  uint16_t ink=valid?TFT_BLACK:gray;
#if GAUGE_THERMAL_HUD
  if(valid){
    fill=gaugev4::hud::tire(temp);
    if(fill==0x22ff||fill==0xe126||fill==dim)ink=TFT_WHITE;
  }
#endif
  tft_.fillRoundRect(x-31,y+2,62,38,12,fill);
  // Font4 has heavier 26px glyphs; all values fit the unchanged 72x70 cell.
  text(psi.data(),x,y+8,4,ink,58,fill);
  text(temp.data(),x,y+43,4,valid?TFT_WHITE:gray,68);
  if(!hasPrevious_ || !gaugev4::kDriveUi || (pressureChanged && temperatureChanged))push(x-36,y,72,70);
  else if(pressureChanged)push(x-36,y+2,72,38);
  else if(temperatureChanged)push(x-36,y+43,72,27);
}
void TftDashboard::temperature(int y,const char* label,const std::array<char,8>& value,uint16_t color,bool hot,bool changed) {
  uint16_t bg=TFT_BLACK;
#if GAUGE_THERMAL_HUD
  if(hot)bg=gaugev4::hud::hotBackground;
#endif
  tft_.fillRect(303,y,93,59,bg);
  text(label,349,y+2,2,hot?TFT_WHITE:gray,86,bg);
  text(value.data(),339,y+25,4,missing(value)?gray:color,62,bg);
  text("C",382,y+35,1,hot?TFT_WHITE:gray,14,bg);
  if(!hasPrevious_ || changed || !gaugev4::kDriveUi)push(303,y,93,59);
  else push(303,y+25,93,34);
}
void TftDashboard::pedal(const std::array<char,8>& value) {
  tft_.fillRect(397,73,41,181,TFT_BLACK);
  text("ACC",417,78,2,TFT_WHITE,38);
  tft_.drawRect(405,99,24,120,gray);
  if(!missing(value)) {
    const int h=std::clamp(std::atoi(value.data()),0,100)*118/100;
    if(h)tft_.fillRect(406,218-h,22,h,TFT_CYAN);
  }
  text(value.data(),417,227,2,missing(value)?gray:TFT_WHITE,38);
  text("%",417,246,1,gray,38);
  if(!hasPrevious_ || !gaugev4::kDriveUi)push(397,73,41,181);
  else {
    const auto& before=previous_.dashboard.accelText;
    const int oldH=missing(before)?0:std::clamp(std::atoi(before.data()),0,100)*118/100;
    const int newH=missing(value)?0:std::clamp(std::atoi(value.data()),0,100)*118/100;
    if(oldH!=newH)push(406,218-std::max(oldH,newH),22,std::abs(oldH-newH));
    push(397,227,41,18);
  }
}
void TftDashboard::boost(const DashboardFrame& d) {
  tft_.fillRect(439,73,41,181,TFT_BLACK);
  text(gaugev4::kDriveUi?"REL":"BST",459,78,2,TFT_WHITE,38);
  tft_.drawRect(443,99,17,120,gray);
  const int zero=218-static_cast<int>(d.boostZeroPixels)*118/480;
  if(d.boostValid) {
    const int end=218-std::min<unsigned>(480,d.boostEndpointPixels)*118/480;
    const int top=std::min(end,zero),h=std::abs(end-zero);
    if(h)tft_.fillRect(444,top,15,h,TFT_CYAN);
  }
  tft_.drawFastHLine(441,zero,21,TFT_WHITE);
  text("2",470,98,1,gray,15);text("0",470,zero-4,1,gray,15);
  text("-1",470,211,1,gray,18);
  text(d.boostText.data(),459,229,1,d.boostValid?TFT_WHITE:gray,40);
  text("bar",459,246,1,gray,38);
#if GAUGE_THERMAL_HUD
  if(const int y=hud_.ui.boostY){
    tft_.fillRect(441,y-2,22,5,TFT_BLACK);
    tft_.fillRect(441,y-1,22,3,TFT_WHITE);
  }
#endif
  if(!hasPrevious_ || !gaugev4::kDriveUi)push(439,73,41,181);
  else {
    const auto& before=previous_.dashboard;
    const int oldZero=static_cast<int>(before.boostZeroPixels)*118/480;
    const int newZero=static_cast<int>(d.boostZeroPixels)*118/480;
    const int oldH=before.boostValid?std::min<unsigned>(480,before.boostEndpointPixels)*118/480:oldZero;
    const int newH=d.boostValid?std::min<unsigned>(480,d.boostEndpointPixels)*118/480:newZero;
    // Missing means no fill at the zero reference, including below-zero bars.
    if(oldZero!=newZero)push(441,99,21,120);
    else if(oldH!=newH)push(444,218-std::max(oldH,newH),15,std::abs(oldH-newH));
#if GAUGE_THERMAL_HUD
    if(prior_.boostY!=hud_.ui.boostY){
      if(prior_.boostY)push(441,prior_.boostY-2,22,5);
      if(hud_.ui.boostY)push(441,hud_.ui.boostY-2,22,5);
    }
#endif
    if(before.boostText!=d.boostText || before.boostValid!=d.boostValid)push(439,229,41,9);
  }
}
void TftDashboard::bottom(int x,const char* label,const char* value,const char* unit) {
  tft_.fillRect(x+1,256,159,46,TFT_BLACK);
  text(label,x+80,258,1,gray,152);
  text(value,x+72,273,4,TFT_WHITE,108);
  text(unit,x+139,286,1,gray,36);
  if(!hasPrevious_ || !gaugev4::kDriveUi)push(x+1,256,159,46);
  // Refresh the full old/new value cell, but not the unchanged label/unit.
  // The centered text is bounded to 108px and font4 is 26px high.
  else push(x+18,273,108,26);
}
void TftDashboard::footer(const gaugev4::model::Frame& f) {
  using namespace gaugev4::alerts;
  tft_.fillRect(0,303,480,17,TFT_BLACK);
  if(drawingSweep_){
    text(drawingWait_?"WAITING FOR DATA - DEMO":"STARTUP DEMO",240,307,1,TFT_CYAN,470);
    tft_.fillRect(4,68,472,2,TFT_BLACK);
    push(0,303,480,17);push(4,68,472,2);statusDirty_=false;return;
  }
  const char* can=canPhase_==CanPhase::Active?"CAN ACTIVE":
    canPhase_==CanPhase::ListenOnly?"DISCOVER":
    canPhase_==CanPhase::Boot?(trialRate_?"ARMED 3S":"WAIT START"):"CAN OFF";
  text(can,46,307,1,gray,90);
  text(dataLabel(f.dataState),156,307,1,f.dataState==DataState::Stale?TFT_YELLOW:gray,116);
  const char* cue=shiftLabel(f.shift);
  uint16_t cueColor=f.shift==ShiftState::Shift ? TFT_WHITE : gray;
#if GAUGE_NO_SLEEP_CEREMONY
  if (f.shift==ShiftState::WarmUp || f.shift==ShiftState::Caution)
    cueColor=TFT_YELLOW;
  else if (f.shift==ShiftState::HighCaution)
    cueColor=TFT_RED;
  else if (!f.oilZoneRpm && f.shift==ShiftState::Ready)
    cue="OIL --";
#endif
#if GAUGE_THERMAL_HUD
  if(hud_.ui.hot()){cue=hud_.ui.message();cueColor=TFT_RED;}
#endif
  text(cue,290,307,1,cueColor,136);
  text("OIL P N/A",421,307,1,dim,112);
  tft_.fillRect(4,68,472,2,f.shift==ShiftState::Shift && cueColor==TFT_WHITE?TFT_WHITE:TFT_BLACK);
  push(0,303,480,17);push(4,68,472,2);
  statusDirty_=false;
}
gaugev4::model::Frame TftDashboard::nextSlice(const gaugev4::model::Frame& incoming) {
  auto f=incoming;
  if(drawingSweep_ || !gaugev4::kPairDrive || canPhase_!=CanPhase::Active || !hasPrevious_)return f;
  // Keep fast fields current. Cache only values actually sent to the panel:
  // deferred slow fields remain dirty until their own round-robin turn.
  auto& d=f.dashboard;const auto& old=previous_.dashboard;const auto& latest=incoming.dashboard;
  std::array<char,8>* dest[]={&d.tpmsFlPsi,&d.tpmsFrPsi,&d.tpmsRlPsi,&d.tpmsRrPsi,
    &d.tpmsFlTemp,&d.tpmsFrTemp,&d.tpmsRlTemp,&d.tpmsRrTemp,&d.coolantText,&d.oilText,&d.intakeText,&d.voltageText};
  const std::array<char,8>* before[]={&old.tpmsFlPsi,&old.tpmsFrPsi,&old.tpmsRlPsi,&old.tpmsRrPsi,
    &old.tpmsFlTemp,&old.tpmsFrTemp,&old.tpmsRlTemp,&old.tpmsRrTemp,&old.coolantText,&old.oilText,&old.intakeText,&old.voltageText};
  const std::array<char,8>* after[]={&latest.tpmsFlPsi,&latest.tpmsFrPsi,&latest.tpmsRlPsi,&latest.tpmsRrPsi,
    &latest.tpmsFlTemp,&latest.tpmsFrTemp,&latest.tpmsRlTemp,&latest.tpmsRrTemp,&latest.coolantText,&latest.oilText,&latest.intakeText,&latest.voltageText};
  for(unsigned i=0;i<12;++i)*dest[i]=*before[i];
  f.reference.tpmsCandidateVisible=previous_.reference.tpmsCandidateVisible;
  constexpr unsigned slots[]={0,1,3,2};
  for(unsigned tries=0;tries<8;++tries){
    const unsigned cell=slowCell_;slowCell_=(slowCell_+1)%8;
    if(cell<4){
      const unsigned slot=slots[cell];
      if(*before[cell]==*after[cell] && *before[cell+4]==*after[cell+4] &&
         f.reference.tpmsCandidateVisible[slot]==incoming.reference.tpmsCandidateVisible[slot])continue;
      *dest[cell]=*after[cell];*dest[cell+4]=*after[cell+4];
      f.reference.tpmsCandidateVisible[slot]=incoming.reference.tpmsCandidateVisible[slot];
    }else{
      const unsigned field=cell+4;
      if(*before[field]==*after[field])continue;
      *dest[field]=*after[field];
    }
    break;
  }
  return f;
}
#if GAUGE_RPM_ANIMATION
namespace {
constexpr uint16_t shiftColors[]={TFT_WHITE,TFT_WHITE,TFT_YELLOW,TFT_YELLOW,TFT_RED};
constexpr uint16_t shiftTipColor(int count) {
  return count > 0 ? shiftColors[(count-1)/2] : TFT_BLACK;
}
}
void TftDashboard::shiftLamps(uint8_t count, uint32_t now) {
  constexpr uint16_t offMs=120;
  const uint16_t onMs=count==0 ? 0 : count<=4 ? 650 : count<=8 ? 480 : 220;
  bool lit=lampPattern_>0;
  if (!hasPrevious_ || !onMs || !shiftOnMs_ || (lit && onMs!=shiftOnMs_)) {
    shiftStarted_=now;
    lit=onMs!=0;
  } else if (!lit && now-shiftStarted_>=offMs) {
    shiftStarted_+=offMs;
    lit=true;
  }
  if (lit) {
    const uint32_t offset=(now-shiftStarted_)%(onMs+offMs);
    lit=offset<onMs;
    shiftStarted_=now-(lit ? offset : offset-onMs);
  }
  shiftOnMs_=onMs;
#if GAUGE_THERMAL_HUD
  if(drawingSweep_)lit=true;
#endif
  const int pattern=lit ? count : 0;
  if (hasPrevious_ && pattern == lampPattern_) return;
  lampPattern_ = pattern;

  for (int i=0;i<10;++i) {
    const int group=i/2;
    const int x=4+95*group+47*(i%2);
    const uint16_t color=i<pattern ? shiftColors[group] : 0x2104;
    tft_.fillRoundRect(x,1,44,11,3,color);
  }
  push(4,1,471,11);
}

uint16_t TftDashboard::smoothRpmBar(uint16_t target, uint32_t now, bool reset) {
  constexpr uint32_t duration = 75;
  if (reset) {
    barOrigin_ = barTarget_ = target;
    barStarted_ = now;
  } else if (target != barTarget_) {
    barOrigin_ = previous_.dashboard.rpmBarPixels;
    barTarget_ = target;
    barStarted_ = now - std::min<uint32_t>(25, now - lastBarFrame_);
  }
  lastBarFrame_ = now;
  const int elapsed = std::min<uint32_t>(now - barStarted_, duration);
  return barOrigin_ + (int(barTarget_) - int(barOrigin_)) * elapsed / int(duration);
}
#endif

void TftDashboard::render(const gaugev4::model::Frame& incoming) {
  if(!begun_)return;
  auto source=incoming;
#if GAUGE_LED_CONTROL
  if(incoming.dataState==gaugev4::alerts::DataState::Off)sweep_.cancel();
  sweep_.update(millis(),incoming);
  const bool demo=bootSweepActive();
  if(drawingSweep_!=demo){hasPrevious_=false;statusDirty_=true;}
  drawingSweep_=demo;
  const bool waiting=sweep_.waiting(millis());
  if(drawingWait_!=waiting)statusDirty_=true;
  drawingWait_=waiting;
  if(demo)source=sweep_.frame(millis());
#endif
  auto f=nextSlice(source);
  uint16_t gearBackground=TFT_BLACK;
  bool refreshGearCell=false;
#if GAUGE_RPM_ANIMATION
  const uint32_t now = millis();
#if GAUGE_THERMAL_HUD
  if(!hasPrevious_)hud_={};
  prior_=hud_.ui;
  hud_.update(source,now,drawingSweep_);
  // Move thermal cells together with their warning transitions, including invalidation.
  if(hud_.ui.water!=prior_.water)f.dashboard.coolantText=source.dashboard.coolantText;
  if(hud_.ui.intake!=prior_.intake)f.dashboard.intakeText=source.dashboard.intakeText;
  if(hud_.ui.oil!=prior_.oil || source.oilZoneRpm!=previous_.oilZoneRpm)
    f.dashboard.oilText=source.dashboard.oilText;
  f.shift=source.shift;
#endif
  const bool live = !drawingSweep_ && !missing(f.dashboard.rpmText) &&
                    f.dataState != gaugev4::alerts::DataState::Off;
  f.dashboard.rpmBarPixels = smoothRpmBar(f.dashboard.rpmBarPixels, now,
      !live || !hasPrevious_ || missing(previous_.dashboard.rpmText));
  const bool showLamps = (live || drawingSweep_) &&
#if GAUGE_THERMAL_HUD
      !hud_.ui.hot() &&
#endif
      (f.shift == gaugev4::alerts::ShiftState::Ready || f.shift == gaugev4::alerts::ShiftState::Shift);
  const uint16_t previousBackground=shiftTipColor(lampPattern_);
  shiftLamps(showLamps ? f.shiftLampCount : 0, now);
  gearBackground=shiftTipColor(lampPattern_);
  refreshGearCell=!hasPrevious_ || gearBackground!=previousBackground;
#if GAUGE_THERMAL_HUD
  refreshGearCell=refreshGearCell||hud_.ui.arrows()!=prior_.arrows();
#endif
#endif
  const auto& d=f.dashboard;const auto& p=previous_.dashboard;
  const bool zoneChanged=f.oilZoneRpm!=previous_.oilZoneRpm;
  bool rpmDirty=zoneChanged || d.rpmBarPixels!=p.rpmBarPixels || d.rpmText!=p.rpmText;
  bool boostDirty=d.boostText!=p.boostText || d.boostValid!=p.boostValid || d.boostEndpointPixels!=p.boostEndpointPixels || d.boostZeroPixels!=p.boostZeroPixels;
#if GAUGE_THERMAL_HUD
  rpmDirty|=prior_.rpmX!=hud_.ui.rpmX;
  boostDirty|=prior_.boostY!=hud_.ui.boostY;
  if(prior_.oil!=hud_.ui.oil || prior_.water!=hud_.ui.water)statusDirty_=true;
#endif
  if(!hasPrevious_ || rpmDirty)rpm(f);
  gearCell(d,gearBackground,refreshGearCell);
  if(!hasPrevious_ || d.accelText!=p.accelText)pedal(d.accelText);
  if(!hasPrevious_ || boostDirty)boost(d);
  if(!hasPrevious_ || d.brakeText!=p.brakeText)bottom(0,"BRK REF",d.brakeText.data(),"");
  if(!hasPrevious_ || d.speedText!=p.speedText)bottom(160,"SPEED",d.speedText.data(),"km/h");
  if(!hasPrevious_ || statusDirty_ || zoneChanged ||
     f.dataState!=previous_.dataState || f.shift!=previous_.shift)footer(f);
  // Fast digits/bars and status reach the panel before any slow cell.
  const std::array<char,8>* ps[]={&d.tpmsFlPsi,&d.tpmsFrPsi,&d.tpmsRlPsi,&d.tpmsRrPsi};
  const std::array<char,8>* ts[]={&d.tpmsFlTemp,&d.tpmsFrTemp,&d.tpmsRlTemp,&d.tpmsRrTemp};
  const std::array<char,8>* pp[]={&p.tpmsFlPsi,&p.tpmsFrPsi,&p.tpmsRlPsi,&p.tpmsRrPsi};
  const std::array<char,8>* pt[]={&p.tpmsFlTemp,&p.tpmsFrTemp,&p.tpmsRlTemp,&p.tpmsRrTemp};
  const unsigned slots[]={0,1,3,2};
  for(unsigned i=0;i<4;++i)if(!hasPrevious_ || *ps[i]!=*pp[i] || *ts[i]!=*pt[i] ||
     f.reference.tpmsCandidateVisible[slots[i]]!=previous_.reference.tpmsCandidateVisible[slots[i]])
    wheel(i%2?115:38,i<2?98:171,*ps[i],*ts[i],f.reference.tpmsCandidateVisible[slots[i]],
      !hasPrevious_ || *ps[i]!=*pp[i] ||
#if GAUGE_THERMAL_HUD
      gaugev4::hud::tire(*ts[i])!=gaugev4::hud::tire(*pt[i]) ||
#endif
      f.reference.tpmsCandidateVisible[slots[i]]!=previous_.reference.tpmsCandidateVisible[slots[i]],
      !hasPrevious_ || *ts[i]!=*pt[i] || f.reference.tpmsCandidateVisible[slots[i]]!=previous_.reference.tpmsCandidateVisible[slots[i]]);
#if GAUGE_THERMAL_HUD
  const auto& ui=hud_.ui;
  if(!hasPrevious_ || d.coolantText!=p.coolantText || ui.water!=prior_.water)
    temperature(73,"WTR",d.coolantText,TFT_WHITE,ui.water,ui.water!=prior_.water);
  if(!hasPrevious_ || d.oilText!=p.oilText || ui.oil!=prior_.oil || f.warmingUp()!=previous_.warmingUp())
    temperature(134,"OIL~",d.oilText,f.warmingUp()&&!drawingSweep_?TFT_YELLOW:TFT_WHITE,ui.oil,ui.oil!=prior_.oil);
  if(!hasPrevious_ || d.intakeText!=p.intakeText || ui.intake!=prior_.intake)
    temperature(195,"ITK",d.intakeText,TFT_WHITE,ui.intake,ui.intake!=prior_.intake);
#else
  if(!hasPrevious_ || d.coolantText!=p.coolantText)temperature(73,"WTR",d.coolantText);
  if(!hasPrevious_ || d.oilText!=p.oilText || f.warmingUp()!=previous_.warmingUp())
    temperature(134,"OIL~",d.oilText,f.warmingUp()?TFT_YELLOW:TFT_WHITE);
  if(!hasPrevious_ || d.intakeText!=p.intakeText)temperature(195,"ITK",d.intakeText);
#endif
  if(!hasPrevious_ || d.voltageText!=p.voltageText)bottom(320,"ECU V",d.voltageText.data(),"V");
  previous_=f;hasPrevious_=true;
}
