// Standalone software framebuffer. No guest/GPU renderer exists while this is open.
#include "startup_profile.h"
#include "switch_user_storage.h"
#include <switch.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string_view>
#include <utility>
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "../../sdk/thirdparty/imgui/imstb_truetype.h"
namespace gtav::startup {
namespace {
using Clock=std::chrono::steady_clock;
constexpr int W=1280,H=720, Rows=5, RowH=66, Top=169, ListH=Rows*RowH;
constexpr u64 Chord=HidNpadButton_ZL|HidNpadButton_ZR;
constexpr u32 Bg=RGBA8_MAXALPHA(9,11,16), Panel=RGBA8_MAXALPHA(18,24,35),
 Green=RGBA8_MAXALPHA(235,242,251), Selected=RGBA8_MAXALPHA(23,52,86),
 White=RGBA8_MAXALPHA(238,245,239), Muted=RGBA8_MAXALPHA(166,184,170),
 Border=RGBA8_MAXALPHA(42,61,85), Error=RGBA8_MAXALPHA(242,172,128), Ink=RGBA8_MAXALPHA(255,255,255);
struct Pad {
 PadState pad{};bool ready=false;
 Pad(){if(R_SUCCEEDED(hidInitialize())){ready=true;padConfigureInput(8,HidNpadStyleSet_NpadStandard);padInitializeAny(&pad);}}
 ~Pad(){if(ready)hidExit();}
 void Poll(){padUpdate(&pad);}
};
struct Display {
 Framebuffer fb{};bool created=false,pl=false;stbtt_fontinfo font{};u32* px=nullptr;u32 stride=0;
 bool Open(){
  auto r=framebufferCreate(&fb,nwindowGetDefault(),W,H,PIXEL_FORMAT_RGBA_8888,2);
  if(R_FAILED(r))return false;created=true;
  if(R_FAILED(framebufferMakeLinear(&fb)))return false;
  if(R_FAILED(plInitialize(PlServiceType_User)))return false;pl=true;
  PlFontData data{};
  if(R_FAILED(plGetSharedFontByType(&data,PlSharedFontType_Standard))||!data.address||data.size<12)return false;
  auto* bytes=static_cast<const unsigned char*>(data.address);
  const int at=stbtt_GetFontOffsetForIndex(bytes,0);
  return at>=0&&uint32_t(at)<data.size&&stbtt_InitFont(&font,bytes,at);
 }
 ~Display(){if(created)framebufferClose(&fb);if(pl)plExit();}
 bool Begin(){px=static_cast<u32*>(framebufferBegin(&fb,&stride));return px&&stride>=W*4;}
 void End(){framebufferEnd(&fb);px=nullptr;}
 void Rect(int x,int y,int w,int h,u32 color){
  const int x1=std::clamp(x,0,W),x2=std::clamp(x+w,0,W);
  for(int yy=std::clamp(y,0,H);yy<std::clamp(y+h,0,H);yy++){
   auto* dst=reinterpret_cast<u32*>(reinterpret_cast<unsigned char*>(px)+size_t(yy)*stride);
   std::fill(dst+x1,dst+x2,color);
  }
 }
 static int Codepoint(std::string_view s,size_t& i){
  unsigned char a=s[i++];if(a<128)return a;
  int n=(a&0xe0)==0xc0?1:(a&0xf0)==0xe0?2:(a&0xf8)==0xf0?3:0;
  int cp=a&((1<<(6-n))-1);if(!n||i+size_t(n)>s.size())return '?';
  for(int j=0;j<n;j++){unsigned char b=s[i];if((b&0xc0)!=0x80)return '?';++i;cp=(cp<<6)|(b&63);}
  return cp<=0x10ffff&&!(cp>=0xd800&&cp<=0xdfff)?cp:'?';
 }
 void Text(int x,int baseline,int size,std::string_view text,u32 color,int clip=1240){
  const float scale=stbtt_ScaleForPixelHeight(&font,float(size));
  for(size_t i=0;i<text.size()&&x<clip;){
   int cp=Codepoint(text,i);if(cp<32||cp==127)cp='?';
   int adv=0,lsb=0;stbtt_GetCodepointHMetrics(&font,cp,&adv,&lsb);
   int gw=0,gh=0,ox=0,oy=0;
   auto* bmp=stbtt_GetCodepointBitmap(&font,scale,scale,cp,&gw,&gh,&ox,&oy);
   if(bmp){
    for(int yy=0;yy<gh;yy++){int dy=baseline+oy+yy;if(dy<0||dy>=H)continue;
     auto* dst=reinterpret_cast<u32*>(reinterpret_cast<unsigned char*>(px)+size_t(dy)*stride);
     for(int xx=0;xx<gw;xx++){int dx=x+ox+xx;if(dx<0||dx>=clip||dx>=W)continue;
      unsigned a=bmp[yy*gw+xx];if(!a)continue;const u32 old=dst[dx];
      unsigned rr=((color&255)*a+(old&255)*(255-a))/255;
      unsigned gg=(((color>>8)&255)*a+((old>>8)&255)*(255-a))/255;
      unsigned bb=(((color>>16)&255)*a+((old>>16)&255)*(255-a))/255;
      dst[dx]=RGBA8_MAXALPHA(rr,gg,bb);
     }
    }
    stbtt_FreeBitmap(bmp,font.userdata);
   }
   x+=std::max(1,int(std::lround(adv*scale)));
  }
 }
};
size_t Visible(size_t top,size_t item,size_t count){
 if(item<top)top=item;
 else if(item>=top+Rows)top=item-Rows+1;
 return std::min(top,count>Rows?count-Rows:0);
}
void Scrollbar(Display& d,int x,size_t top,size_t count){
 d.Rect(x,Top,5,ListH,Border);
 if(count>Rows){int h=std::max(20,int(ListH*Rows/count));int y=int((ListH-h)*top/(count-Rows));d.Rect(x,Top+y,5,h,Green);}
 else d.Rect(x,Top,5,ListH,Green);
}
}
LegacyChoice ConfirmLegacySave(std::string_view nickname){
 Pad input;if(!input.ready)return LegacyChoice::Cancel;
 Display d;if(!d.Open())return LegacyChoice::Cancel;
 if(!d.Begin())return LegacyChoice::Cancel;
 d.Rect(0,0,W,H,Bg);
 d.Text(48,90,48,"GTA V",White);
 d.Text(48,155,32,"SALVAMENTO EXISTENTE",White);
 d.Text(48,230,28,"Associar a campanha antiga somente a esta conta:",White);
 d.Text(48,280,34,nickname,White);
 d.Text(48,365,25,"A  Associar meu progresso existente",White);
 d.Text(48,420,25,"X  Iniciar uma campanha separada",White);
 d.Text(48,475,25,"B  Voltar sem iniciar o jogo",White);
 d.Text(48,530,25,"O salvamento antigo não será apagado.",Muted);
 d.End();
 input.Poll();
 while(appletMainLoop()){
  input.Poll();
  if(appletGetFocusState()==AppletFocusState_InFocus){
   auto down=padGetButtonsDown(&input.pad);
   if(down&HidNpadButton_A)return LegacyChoice::Claim;
   if(down&HidNpadButton_X)return LegacyChoice::Separate;
   if(down&HidNpadButton_B)return LegacyChoice::Cancel;
  }
  svcSleepThread(16000000);
 }
 return LegacyChoice::Cancel;
}
BootGesture DetectBootGesture(){
 Pad input;if(!input.ready)return BootGesture::Error;
 Display d;if(!d.Open())return BootGesture::Error;
 hidInitializeTouchScreen();
 // Keep a separate state per controller: ZL on one and ZR on another must not reset.
 PadState pads[9]{};
 for(unsigned i=0;i<8;++i)padInitializeWithMask(&pads[i],1ull<<i);
 padInitialize(&pads[8],HidNpadIdType_Handheld);
 auto last=Clock::now();std::chrono::milliseconds elapsed{0};
 while(appletMainLoop()){
  auto now=Clock::now();bool connected=false;
  const bool focus=appletGetFocusState()==AppletFocusState_InFocus;
  for(auto& p:pads){
   padUpdate(&p);if(!padIsConnected(&p))continue;connected=true;
   if(focus&&(padGetButtons(&p)&Chord)==Chord)return BootGesture::Reset;
  }
  HidTouchScreenState t{};
  if(focus&&hidGetTouchScreenStates(&t,1)>0&&t.count==1&&
     t.touches[0].x>=395&&t.touches[0].x<885&&t.touches[0].y>=430&&t.touches[0].y<508)return BootGesture::Reset;
  if(focus&&connected)elapsed+=std::chrono::duration_cast<std::chrono::milliseconds>(now-last);
  last=now;
  if(elapsed>=std::chrono::seconds(3))return BootGesture::Continue;
  if(!d.Begin())return BootGesture::Error;
  d.Rect(0,0,W,H,Bg);d.Text(465,300,58,"GTA V-Port",White);
  d.Rect(395,430,490,78,Selected);d.Text(430,480,29,"ZL + ZR  ·  Configurações",White);
  d.Rect(395,530,490,4,Border);d.Rect(395,530,int(490*elapsed.count()/3000),4,White);
  d.End();svcSleepThread(16000000);
 }
 return BootGesture::Exit;
}

bool ShowScreen(const std::vector<Option>& options,Choice& choice,std::string notice,
                const std::function<bool(Choice)>& save_default){
 if(options.empty()||choice.profile>=options.size()||choice.language>=kLanguages.size())return false;
 Pad input;if(!input.ready)return false;
 hidInitializeTouchScreen();
 Display d;if(!d.Open()){std::fprintf(stderr,"[startup] framebuffer/font unavailable\n");return false;}
 input.Poll();bool chord_latched=(padGetButtons(&input.pad)&Chord)!=0;
 bool timing=false,dirty=true,dragged=false,touching=false;
 Clock::time_point since{};int progress=-1,focus=0,tx=0,ty=0,last_y=0,drag_delta=0,touch_pane=-1;
 size_t top_p=Visible(0,choice.profile,options.size()),top_l=Visible(0,choice.language,kLanguages.size());
 auto scroll=[&](int pane,int delta){
  size_t& top=pane==0?top_p:top_l;size_t count=pane==0?options.size():kLanguages.size();
  size_t max_top=count>Rows?count-Rows:0;
  if(delta>0)top=std::min(max_top,top+size_t(delta));else top-=std::min(top,size_t(-delta));
  dirty=true;
 };
 auto start=[&](){
  if(!options[choice.profile].valid){notice="Perfil inválido: "+options[choice.profile].description;dirty=true;return false;}
  return true;
 };
 while(appletMainLoop()){
  input.Poll();const auto held=padGetButtons(&input.pad),down=padGetButtonsDown(&input.pad);
  const bool focused=appletGetFocusState()==AppletFocusState_InFocus;
  if(!focused){timing=false;chord_latched=true;progress=-1;dirty=true;touching=false;svcSleepThread(50000000);continue;}
  if(down&HidNpadButton_B)return false;
  if((held&Chord)!=Chord){
   if((held&Chord)==0)chord_latched=false;
   if(timing||progress>=0)dirty=true;
   timing=false;progress=-1;
  }else if(!chord_latched){
   if(!timing){since=Clock::now();timing=true;dirty=true;}
   int tenth=int(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-since).count()/100);
   if(tenth!=progress){progress=std::min(100,tenth);dirty=true;}
   if(progress>=100){
    if(start()&&save_default(choice))return true;
    notice="Não foi possível salvar a configuração padrão.";
    chord_latched=true;timing=false;dirty=true;
   }
  }
  if((held&Chord)!=Chord){
   if(down&(HidNpadButton_Left|HidNpadButton_StickLLeft)){focus=0;dirty=true;}
   if(down&(HidNpadButton_Right|HidNpadButton_StickLRight)){focus=1;dirty=true;}
   const bool up=down&(HidNpadButton_Up|HidNpadButton_StickLUp);
   const bool dn=down&(HidNpadButton_Down|HidNpadButton_StickLDown);
   if(up||dn){
    auto& selected=focus==0?choice.profile:choice.language;
    size_t count=focus==0?options.size():kLanguages.size();
    if(up&&selected) --selected;else if(dn&&selected+1<count)++selected;
    if(focus==0)top_p=Visible(top_p,choice.profile,count);else top_l=Visible(top_l,choice.language,count);
    dirty=true;
   }
   if((down&HidNpadButton_A)&&start())return true;
   HidTouchScreenState t{};
   const bool now=hidGetTouchScreenStates(&t,1)>0&&t.count==1;
   if(now){
    const int x=int(t.touches[0].x),y=int(t.touches[0].y);
    if(!touching){touching=true;dragged=false;tx=x;ty=y;last_y=y;drag_delta=0;
      touch_pane=(y>=Top&&y<Top+ListH)?(x>=48&&x<745?0:x>=770&&x<1232?1:-1):-1;}
    else{
     if(std::abs(y-ty)>14||std::abs(x-tx)>14)dragged=true;
     if(dragged&&touch_pane>=0){drag_delta+=last_y-y;while(std::abs(drag_delta)>=RowH){int step=drag_delta>0?1:-1;scroll(touch_pane,step);drag_delta-=step*RowH;}}
     last_y=y;
    }
   }else if(touching){
    touching=false;
    if(!dragged){
     if(touch_pane>=0){
      size_t index=(touch_pane==0?top_p:top_l)+size_t((ty-Top)/RowH);
      focus=touch_pane;
      if(focus==0&&index<options.size())choice.profile=index;
      if(focus==1&&index<kLanguages.size())choice.language=index;
      dirty=true;
     }else if(tx>=790&&tx<1232&&ty>=581&&ty<645&&start())return true;
    }
   }
  }
  if(dirty){
   if(!d.Begin()){d.End();return false;}
   d.Rect(0,0,W,H,Bg);
   d.Text(48,66,54,"GTA V-Port",White);
   d.Text(48,99,24,"CONFIGURAÇÃO INICIAL",Green);
   d.Text(938,68,22,"NINTENDO SWITCH",Muted);
   d.Rect(48,114,1184,2,Border);
   d.Text(48,153,30,"Perfil gráfico",White);
   d.Text(770,153,30,"Idioma do jogo",White);
   d.Rect(48,Top-2,698,ListH+4,focus==0?Green:Border);
   d.Rect(770,Top-2,462,ListH+4,focus==1?Green:Border);
   d.Rect(50,Top,694,ListH,Panel);d.Rect(772,Top,458,ListH,Panel);
   for(int row=0;row<Rows;row++){
    size_t idx=top_p+size_t(row);if(idx>=options.size())break;
    const auto& o=options[idx];const int y=Top+row*RowH;
    if(idx==choice.profile)d.Rect(52,y+2,682,RowH-4,Selected);
    d.Text(68,y+42,26,o.label,o.valid?White:Error,690);
    if(idx==choice.profile)d.Rect(55,y+10,4,RowH-20,Green);
   }
   for(int row=0;row<Rows;row++){
    size_t idx=top_l+size_t(row);if(idx>=kLanguages.size())break;
    int y=Top+row*RowH;
    if(idx==choice.language)d.Rect(774,y+2,444,RowH-4,Selected);
    d.Text(792,y+42,26,kLanguages[idx].name,idx==choice.language?Green:White,1206);
   }
   Scrollbar(d,737,top_p,options.size());Scrollbar(d,1223,top_l,kLanguages.size());
   d.Rect(48,581,700,64,Selected);
   if(progress>=0)d.Rect(48,581,700*progress/100,64,Border);
   d.Text(68,622,26,"ZL + ZR  ·  Definir padrão  ·  10s",White,735);
   d.Rect(790,581,442,64,Selected);d.Text(824,623,31,"A  INICIAR JOGO",White,1225);
   if(!notice.empty()&&notice.find("salvos")==std::string::npos)
     d.Text(48,553,20,notice,Muted,1230);
   d.End();dirty=false;
  }
  svcSleepThread(16000000);
 }
 return false;
}
}
