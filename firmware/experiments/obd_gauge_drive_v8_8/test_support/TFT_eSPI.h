#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

constexpr uint16_t TFT_BLACK = 0x0000;
constexpr uint16_t TFT_WHITE = 0xffff;
constexpr uint16_t TFT_CYAN = 0x07ff;
constexpr uint16_t TFT_YELLOW = 0xffe0;
constexpr uint16_t TFT_RED = 0xf800;
constexpr uint8_t TL_DATUM = 0;
constexpr uint8_t TC_DATUM = 1;
constexpr uint8_t TR_DATUM = 2;
constexpr uint8_t MC_DATUM = 3;
constexpr uint8_t BC_DATUM = 4;
constexpr uint8_t BR_DATUM = 5;

struct FakeTftCommand {
  enum class Kind { Text, FillRect, DrawRect, HLine, VLine, FillScreen, PushSprite } kind;
  std::string text;
  int x;
  int y;
  int width;
  int height;
  int font;
  uint16_t color;
  uint8_t datum;
  uint16_t background = TFT_BLACK;
  bool offscreen = false;
  uint8_t textSize = 1;
  int radius = 0;
};

class TFT_eSPI {
 public:
  inline static std::vector<uint8_t> registers;
  void writecommand(uint8_t command){registers.push_back(command);}
  static std::vector<FakeTftCommand> commands;
  static int fakeWidth;
  static int fakeHeight;

  static void resetFake() { commands.clear(); }
  static int glyphWidth(int font) { return font == 8 ? 40 : font == 4 ? 16 : font == 2 ? 8 : 6; }
  // ASCII width tables/heights from the pinned TFT_eSPI Font16/Font32rle/Font72rle.
  // Track geometry at the hardware boundary instead of pretending all fonts are square.
  static int characterWidth(unsigned char c,int font) {
    static constexpr uint8_t f4[96]={
      5,8,8,19,14,21,17,6,8,8,12,10,7,8,7,8,
      14,14,14,14,14,14,14,14,14,14,7,7,14,9,14,13,
      25,16,17,18,18,16,15,19,18,6,13,17,13,21,18,19,
      16,19,17,16,14,18,15,23,15,16,16,9,13,9,12,13,
      9,14,15,13,15,14,8,15,15,6,6,12,6,22,15,15,
      15,15,8,12,7,14,12,18,13,13,12,13,13,13,15,1};
    static constexpr uint8_t f2[96]={
      6,3,4,9,8,9,9,3,7,7,8,6,3,6,5,7,
      8,8,8,8,8,8,8,8,8,8,3,3,6,6,6,8,
      9,8,8,8,8,8,8,8,8,4,8,8,7,10,8,8,
      8,8,8,8,8,8,8,10,8,8,8,4,7,4,7,9,
      5,7,7,7,7,7,6,7,7,4,5,6,4,8,7,8,
      7,8,6,6,5,7,8,8,6,7,7,5,3,5,8,6};
    if(font==8)return c>='0' && c<='9'?55:29;
    if(c<32 || c>127)return 0;
    return font==4?f4[c-32]:font==2?f2[c-32]:6;
  }
  static int fontHeight(int font){return font==8?75:font==4?26:font==2?16:8;}

  inline static unsigned initCount=0;
  void init() {++initCount;}
  void setRotation(uint8_t) {}
  int width() const { return fakeWidth; }
  int height() const { return fakeHeight; }
  void setTextWrap(bool, bool) {}
  void setTextSize(uint8_t size) {textSize_=size;}
  void setTextDatum(uint8_t datum) { datum_ = datum; }
  void setTextColor(uint16_t foreground, uint16_t background) { color_ = foreground; background_=background; }
  int textWidth(const char* text, int font) const {
    int result=0;for(const unsigned char* p=reinterpret_cast<const unsigned char*>(text);*p;++p)result+=characterWidth(*p,font);
    return result*textSize_;
  }
  int drawString(const char* text, int x, int y, int font) {
    commands.push_back({FakeTftCommand::Kind::Text, text, x, y,
                        textWidth(text, font), fontHeight(font)*textSize_, font, color_, datum_,background_,offscreen_,textSize_});
    return textWidth(text, font);
  }
  void fillScreen(uint16_t color) {
    commands.push_back({FakeTftCommand::Kind::FillScreen, "", 0, 0, fakeWidth,
                        fakeHeight, 0, color, datum_,TFT_BLACK,offscreen_});
  }
  void fillRect(int x, int y, int width, int height, uint16_t color) {
    commands.push_back({FakeTftCommand::Kind::FillRect, "", x, y, width, height,
                        0, color, datum_,TFT_BLACK,offscreen_});
  }
  void drawRect(int x, int y, int width, int height, uint16_t color) {
    commands.push_back({FakeTftCommand::Kind::DrawRect, "", x, y, width, height,
                        0, color, datum_,TFT_BLACK,offscreen_});
  }
  void fillRoundRect(int x,int y,int width,int height,int radius,uint16_t color) {
    fillRect(x,y,width,height,color);
    commands.back().radius=radius;
  }
  void drawFastHLine(int x, int y, int width, uint16_t color) {
    commands.push_back({FakeTftCommand::Kind::HLine, "", x, y, width, 1, 0,
                        color, datum_,TFT_BLACK,offscreen_});
  }
  void drawFastVLine(int x, int y, int height, uint16_t color) {
    commands.push_back({FakeTftCommand::Kind::VLine, "", x, y, 1, height, 0,
                        color, datum_,TFT_BLACK,offscreen_});
  }

 protected:
  bool offscreen_=false;
 private:
  uint16_t color_ = TFT_WHITE;
  uint16_t background_ = TFT_BLACK;
  uint8_t datum_ = TL_DATUM;
  uint8_t textSize_=1;
};

class TFT_eSprite : public TFT_eSPI {
 public:
  inline static bool failAllocation=false;
  explicit TFT_eSprite(TFT_eSPI*) {offscreen_=true;}
  void setColorDepth(int) {}
  void* createSprite(int,int) {return failAllocation?nullptr:this;}
  void pushSprite(int x,int y) {pushSprite(x,y,0,0,480,320);}
  bool pushSprite(int x,int y,int,int,int w,int h) {
    commands.push_back({FakeTftCommand::Kind::PushSprite,"",x,y,w,h,0,0,0});return true;
  }
};
