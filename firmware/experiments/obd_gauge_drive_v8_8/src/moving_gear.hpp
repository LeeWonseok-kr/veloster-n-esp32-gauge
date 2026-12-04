#pragma once
#include "drive_gear.hpp"
#include <algorithm>

namespace gaugev4 {
// Display filter for the paired RPM/speed firmware. The base estimator and
// confirmed numeric gear remain available for diagnostics.
class MovingGear : public DriveGear {
 public:
  void update(const Sample& rpm, const Sample& speed, const Sample& reverse,
              uint32_t now, const Sample& pedal = {}) {
    DriveGear::update(rpm,speed,reverse,now,pedal);
    if (!usable(rpm,speed,reverse,now)) { resetDisplay(); return; }
    const bool lifted = pedal.present && pedal.requestOrdinal && now-pedal.at < 800 &&
        std::isfinite(pedal.value) && pedal.value >= 0 && pedal.value <= 100 &&
        std::lround(pedal.value*2.55f)<=43;
    if (!lifted) {
      resetCoast();
      if (shown_.neutralEstimate) shown_={};
    }
    if (rpm.requestOrdinal == lastOrdinal_) return;
    if (lastOrdinal_ && now-lastPair_ > 400) resetDisplay();
    lastOrdinal_ = rpm.requestOrdinal;
    lastPair_ = now;
    const auto raw = DriveGear::presentation(rpm,speed,reverse,now);
    pedalAt_ = pedal.at;
    if (!lifted) { resetDisplay(); shown_=raw; lastGood_=now; return; }

    if (coasting(rpm.value,speed.value,now)) {
      shown_={0,GearConfidence::Candidate,true}; candidate_=0; return;
    }
    if (shown_.neutralEstimate) shown_={};
    if (raw.gear && raw.gear==shown_.gear) {
      shown_=raw; candidate_=0; lastGood_=now; return;
    }
    if (candidate_!=raw.gear) { candidate_=raw.gear; candidateSince_=now; }
    if (raw.gear && now-candidateSince_>=150) { shown_=raw; lastGood_=now; return; }
    if (now-lastGood_>300) shown_={};
  }

  GearPresentation presentation(const Sample& rpm, const Sample& speed,
                                const Sample& reverse, uint32_t now) const {
    // Display convention only: 0x0D also occurs repeatedly at measured zero speed.
    // None of these three values proves the lever is in neutral.
    if (speed.present && speed.requestOrdinal && speed.value==0 && now-speed.at<1000 &&
        reverse.present && now-reverse.at<2500 && forwardEstimationAllowed(reverse.value))
      return {0,GearConfidence::Candidate,true};
    if (!usable(rpm,speed,reverse,now) || now-lastPair_>300) return {};
    if (shown_.neutralEstimate && now-pedalAt_>=800) return {};
    if (shown_.gear && now-lastGood_>300) return {};
    return shown_;
  }

 private:
  static bool usable(const Sample& r,const Sample& s,const Sample& rev,uint32_t now) {
    return r.present && s.present && rev.present && r.requestOrdinal &&
           r.requestOrdinal==s.requestOrdinal && r.at==s.at &&
           now-r.at<1000 && now-rev.at<2500 && forwardEstimationAllowed(rev.value) &&
           s.value>=10 && r.value>=700;
  }
  void resetCoast() { idle_=belowSixth_=decoupled_=false; }

  bool coasting(float rpm,float speed,uint32_t now) {
    if (rpm>1000) { resetCoast(); return false; }
    if (!idle_ || std::max(high_,rpm)-std::min(low_,rpm)>120) {
      resetCoast();
      idle_=true; idleSince_=anchorAt_=now; low_=high_=anchorRpm_=rpm; anchorSpeed_=speed;
    }
    low_=std::min(low_,rpm); high_=std::max(high_,rpm);

    // Fresh idle below every gear band is the least ambiguous observation.
    const bool below = rpm/speed < 22.76f*0.93f;
    if (below && !belowSixth_) belowSince_=now;
    belowSixth_=below;

    // At lower speeds idle crosses the gear bands. If the engine remained
    // coupled, RPM would fall proportionally. Allow 1 km/h for speed rounding.
    const float drop=anchorSpeed_-speed;
    if (now-anchorAt_>2000 || speed>anchorSpeed_ || drop>=3) {
      if (now-anchorAt_<=2000 && drop>=3) {
        const float coupledDrop=(drop-1)*anchorRpm_/(anchorSpeed_+0.5f);
        decoupled_=std::fabs(anchorRpm_-rpm)<=std::min(60.0f,coupledDrop*0.5f);
        if (decoupled_) { proofAt_=now; proofRpm_=rpm; proofSpeed_=speed; }
      }
      anchorAt_=now; anchorRpm_=rpm; anchorSpeed_=speed;
    }
    if (decoupled_ && (now-proofAt_>=1300 || speed>proofSpeed_+1 ||
                       std::fabs(rpm-proofRpm_)>60)) decoupled_=false;
    return (below && now-belowSince_>=650) || (decoupled_ && now-idleSince_>=1000);
  }
  void resetDisplay() { shown_={}; candidate_=0; resetCoast(); }
  GearPresentation shown_{};
  unsigned candidate_=0;
  uint32_t candidateSince_=0,lastGood_=0,lastOrdinal_=0,lastPair_=0,pedalAt_=0,idleSince_=0;
  uint32_t belowSince_=0,anchorAt_=0,proofAt_=0;
  float anchorRpm_=0,anchorSpeed_=0,proofRpm_=0,proofSpeed_=0;
  bool idle_=false,belowSixth_=false,decoupled_=false;
  float low_=0,high_=0;
};
}
