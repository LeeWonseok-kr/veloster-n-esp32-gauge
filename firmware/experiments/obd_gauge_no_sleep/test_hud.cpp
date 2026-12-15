#include <Arduino.h>
#include "../obd_gauge_drive_v8_8/src/tft_dashboard.hpp"
#include <cstdio>
#include <cstring>
std::vector<FakePinOperation> fakePinOperations;
uint32_t fakeArduinoMillis=0,fakeMillisAdvanceOnce=0;
std::vector<FakeTftCommand> TFT_eSPI::commands;
int TFT_eSPI::fakeWidth=480,TFT_eSPI::fakeHeight=320;
using namespace gaugev4;
using K=FakeTftCommand::Kind;
static int failures=0;
#define REQUIRE(expr) do {if(!(expr)){std::printf("FAIL %d: %s\n",__LINE__,#expr);++failures;}}while(false)
bool wrote(const char* s,int y) {
 for(const auto& c:TFT_eSPI::commands) if(c.text==s&&c.y==y)return true;
 return false;
}
bool rect(int x,int y,int w,int color,K kind=K::FillRect) {
 for(const auto& c:TFT_eSPI::commands)
   if(c.kind==kind&&c.x==x&&c.y==y&&c.width==w&&(color<0||c.color==color))return true;
 return false;
}
int tireColor() {
 for(const auto& c:TFT_eSPI::commands)if(c.radius==12&&c.x==7&&c.y==100)return c.color;
 return -1;
}
int main(){
 TftDashboard screen;
 REQUIRE(screen.begin());
 model::Frame f{};
 f.dataState=alerts::DataState::Receiving;
 auto& v=f.dashboard;
 auto num=[](auto& a,int value){std::snprintf(a.data(),a.size(),"%d",value);};
 auto rpm=[&](int r){
   num(v.rpmText,r); v.rpmBarPixels=r*480/8000;
   f.shift=alerts::shiftState(r,true); f.shiftLampCount=alerts::shiftLampCount(r);
 };
 auto oil=[&](int t){num(v.oilText,t);f.oilZoneRpm=alerts::oilZoneStart(t);};
 auto render=[&](unsigned t){fakeArduinoMillis=UINT32_MAX-1500+t;TFT_eSPI::resetFake();screen.render(f);
   for(const auto& c:TFT_eSPI::commands)if(c.kind==K::PushSprite)
     REQUIRE(c.x>=0 && c.y>=0 && c.x+c.width<=480 && c.y+c.height<=320);
 };
 oil(51);rpm(4250);num(v.coolantText,89);num(v.intakeText,59);num(v.gearText,3);
 render(0);
 REQUIRE(wrote("RPM CAUTION",80));
 REQUIRE(rect(254,38,1,TFT_YELLOW));
 REQUIRE(rect(303,195,93,TFT_BLACK));
 render(250);REQUIRE(rect(165,126,24,-1,K::PushSprite));
 REQUIRE(!rect(155,72,147,-1,K::PushSprite));
 rpm(4151);render(300);REQUIRE(!rect(155,72,147,TFT_BLACK));
 rpm(4150);render(350);REQUIRE(rect(155,72,147,TFT_BLACK));
 rpm(6800);render(400);REQUIRE(rect(155,72,147,TFT_RED));
 oil(85);rpm(3000);render(500);REQUIRE(wrote("WARM UP COMPLETE",80));
 render(2499);REQUIRE(!rect(155,72,147,TFT_BLACK));
 render(2500);REQUIRE(rect(155,72,147,TFT_BLACK));
 num(v.intakeText,60);render(2550);REQUIRE(rect(303,195,93,0xb883));
 REQUIRE(!rect(155,72,147,-1,K::PushSprite));
 num(v.intakeText,58);render(2600);REQUIRE(rect(303,195,93,0xb883));
 num(v.intakeText,57);render(2700);REQUIRE(rect(303,195,93,TFT_BLACK));
 REQUIRE(rect(303,195,93,-1,K::PushSprite));
 oil(130);rpm(6900);render(2800);REQUIRE(wrote("OIL HOT",80));REQUIRE(rect(303,134,93,0xb883));
 REQUIRE(!rect(4,1,44,TFT_WHITE));
 num(v.coolantText,110);render(2900);REQUIRE(wrote("OIL + WTR HOT",80));
 oil(128);render(3000);REQUIRE(rect(303,134,93,0xb883));
 oil(127);render(3100);REQUIRE(wrote("WTR HOT",80));
 num(v.coolantText,107);render(3200);REQUIRE(rect(4,1,44,TFT_WHITE));
 f.oilZoneRpm=0;std::strcpy(v.oilText.data(),"--");rpm(4010);render(3300);REQUIRE(wrote("OIL --",80));
 oil(92);render(3400);REQUIRE(!wrote("WARM UP COMPLETE",80));
 f.reference.tpmsCandidateVisible[0]=true;std::strcpy(v.tpmsFlPsi.data(),"37.0");
 int last=-1;
 for(int t:{24,25,35,55,70}){
   num(v.tpmsFlTemp,t);render(3500+t);
   REQUIRE(tireColor()>=0&&tireColor()!=last);last=tireColor();
   REQUIRE(rect(2,98,72,-1,K::PushSprite)||rect(2,100,72,-1,K::PushSprite));
 }
 rpm(6000);v.boostValid=true;v.boostEndpointPixels=400;render(8000);render(8100);
 rpm(3000);v.boostEndpointPixels=160;render(8200);render(8300);
 REQUIRE(rect(357,39,3,TFT_WHITE));
 render(11100);REQUIRE(!rect(356,39,5,-1,K::PushSprite));
 render(11350);REQUIRE(rect(268,39,3,TFT_WHITE));
 REQUIRE(rect(441,149,22,TFT_WHITE));
 render(11600);REQUIRE(rect(267,39,5,-1,K::PushSprite));
 REQUIRE(rect(441,148,22,-1,K::PushSprite));
 v.boostValid=false;render(11900);
 rpm(8000);v.boostValid=true;v.boostEndpointPixels=8;render(12000);
 rpm(2000);v.boostEndpointPixels=0;render(12100);
 REQUIRE(rect(472,39,3,TFT_WHITE));
 REQUIRE(rect(441,215,22,TFT_WHITE));
 v.boostValid=false;std::strcpy(v.rpmText.data(),"--");v.rpmBarPixels=0;
 render(12200);
 REQUIRE(rect(471,39,5,-1,K::PushSprite));
 REQUIRE(rect(441,214,22,-1,K::PushSprite));
 oil(131);render(12300);f={};f.dataState=alerts::DataState::Off;render(12400);
 REQUIRE(!wrote("OIL HOT",80));REQUIRE(rect(303,134,93,TFT_BLACK));
 std::printf("HUD failures: %d\n",failures);return failures?1:0;
}
