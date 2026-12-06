#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>
using namespace std;
constexpr double PI = 3.14159265358979323846;
// Consistent physical surface height for the chassis, controls and keybed.
constexpr double DECK_HEIGHT = 30.0;
// Keyboard controls and keys intentionally have different mounting planes.
constexpr double CONTROL_DECK_HEIGHT = 58.0;
constexpr double KEYBED_DECK_HEIGHT = 20.0;
// MIDREATION_UNIVERSAL_KEYBED_V1
// Physical design defaults in mm. Lengths called exposed exclude the rear cover.
constexpr double WHITE_KEY_WIDTH=22.0;
constexpr double WHITE_KEY_GAP=.65;
constexpr double WHITE_KEY_PITCH=WHITE_KEY_WIDTH+WHITE_KEY_GAP;
constexpr double WHITE_KEY_HEIGHT=21.0;
constexpr double WHITE_KEY_LENGTH=150.0;
constexpr double BLACK_KEY_WIDTH=11.5;
constexpr double BLACK_KEY_LENGTH=88.0;
constexpr double BLACK_KEY_RISE=11.5;
constexpr double BLACK_KEY_HEIGHT=WHITE_KEY_HEIGHT+BLACK_KEY_RISE;
constexpr double BLACK_NOTCH_CLEARANCE=.35;
constexpr double KEYBED_REAR_COVER_THICKNESS=4.2;
struct KeybedProfile {
  double exposedLength, minimumDepth, whiteHeight, blackHeight;
};
KeybedProfile keyboardProfile(const string& action){
  double bodyDepth=280.;
  if(action=="synth"||action=="synth-action"||action=="unweighted"||action=="waterfall")bodyDepth=265.;
  else if(action=="weighted"||action=="hammer"||action=="hammer-action")bodyDepth=330.;
  return {WHITE_KEY_LENGTH,bodyDepth,WHITE_KEY_HEIGHT,BLACK_KEY_HEIGHT};
}
// 88-key pianos start at A; common compact keybeds start at C. The 76-key
// profile starts on E, matching a common extended-keyboard layout.
int keyboardStartSemitone(int count){return count==88?9:(count==76?4:0);}
bool blackKeySemitone(int semitone){
  const int p=(semitone%12+12)%12;
  return p==1||p==3||p==6||p==8||p==10;
}
int keyboardWhiteCount(int count){
  int n=0;for(int i=0;i<count;i++)if(!blackKeySemitone(i+keyboardStartSemitone(count)))++n;
  return n;
}
namespace fs = std::filesystem;

struct Vec3 {double x=0,y=0,z=0;};
struct Part {string type,group,color; double x=0,z=0,w=0,d=0,h=0; double notchLeft=0,notchRight=0,notchDepth=0;};
// MIDREATION_PHASE3_EDIT4_COMPONENTS_V1
// Standard faders use a 17 mm footprint and 8 mm clearance at each end.
// The slot includes the shaft radius at both extremes of the center travel.
// Keep custom legacy widths/depths footprint-safe too.
struct FaderGeometry {double capW,capD,shaftR,end,travel,slotD;};
FaderGeometry faderGeometry(double w,double d){
  const double s=min(min(w,d)/20.,1.8);
  const double capD=min(d*.42,max(5.,w*.64));
  const double shaftR=min({w*.32*.29,1.25*s,d*.10});
  const double end=min(d*.30,max(capD*.5+2.56,shaftR+.5));
  const double travel=d-2.*end;
  return {w*.90,capD,shaftR,end,travel,travel+2.*shaftR};
}
string padBorder(const string& face){
  return face=="pad-black-blue"?"pad-blue-border":"pad-black-border";
}
struct Rect {double x,z,w,d;};
struct Group {string type,zone,color; int count=0,cols=0; double w=0,d=0,h=0,space=8; string layout="auto";};
struct Spec {
  string kind="board",color="navy",material="aluminum",panels="rounded",keyAction="synth",keyColor="ivory";
  double width=0,depth=0,tilt=0,caseRadius=12.5,keybedOverhang=15.5; bool fixedWidth=false,fixedDepth=false;
  double exposedKeyLength=0.; // zero means the selected profile default
  int keys=0; bool keySpecified=false;
  string finish="satin";
  string rearIO="standard";
  string brand="MIDREATION";
  string brandPosition="auto";
  bool rearBrand=false;
  // MIDREATION_PHASE3_HINGED_SYNTH_V1: alternate keybed control-deck profile.
  string synthPanel="flat"; double panelAngle=30.0;
  // MIDREATION_PHASE3_DECK_SIZING_V5: 0=Auto; otherwise usable control space.
  double controlDeckDepth=0.0;
  // MIDREATION_PHASE3B_MODERN_WORKSTATION_V1: opt-in sculpted enclosure.
  string chassisStyle="classic";
  // MIDREATION_PHASE3B5_ARCHITECTURES_V1
  string deckElevation="medium";
  // MIDREATION_PHASE3_COMPLETE_3C
  string manufacturing="standard";
  bool printLabels=true;
  vector<Group> groups;
  int pitch=0,mod=0;
  string wheelPlacement="auto",wheelStyle="standard";
  vector<string> advisories;
};


// MIDREATION_PHASE3_EDIT6_WHEELS_V1
constexpr double WHEEL_WIDTH=24., WHEEL_DEPTH=34., WHEEL_GAP=4., WHEEL_RADIUS=12.;
constexpr double WHEEL_RECESS=16., WHEEL_SLOT_DEPTH=28.;
double wheelGripWidth(const Spec& s){return s.wheelStyle=="thin"?5.:10.;}
double wheelSlotWidth(const Spec& s){return wheelGripWidth(s)+4.;}
bool wheelStrip(const Spec& s){
  return s.keys>0 && (s.wheelPlacement=="left-strip-horizontal" || s.wheelPlacement=="left-strip-vertical");
}
bool flushKeyboardWheels(const Spec& s){return s.keys>0 && s.pitch+s.mod>0 && !wheelStrip(s);}
double keybedLeftMargin(const Spec& s){return s.pitch+s.mod>0?(wheelStrip(s)?80.:12.):24.;}
double keybedRightMargin(const Spec& s){return flushKeyboardWheels(s)?12.:20.;}

// Shared mounting plane for the white keys and their supporting tray.
bool isUnweightedKeybed(const string& action){
  return action=="synth"||action=="synth-action"||action=="unweighted"||action=="waterfall";
}
double keyboardTrayHeight(const string& /*action*/){
  return KEYBED_DECK_HEIGHT; // all action profiles share a mounting plane
}
double exposedWhiteKeyLength(const Spec& s){
  return s.exposedKeyLength>0?s.exposedKeyLength:keyboardProfile(s.keyAction).exposedLength;
}
double keyboardKeyDepth(const Spec& s){
  // The rear cover is not playable surface: reserve its full overlap.
  return exposedWhiteKeyLength(s)+s.keybedOverhang;
}
string lower(string s){transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return (char)tolower(c);});return s;}
string trim(string s){auto a=s.find_first_not_of(" \t\r\n"), b=s.find_last_not_of(" \t\r\n");return a==string::npos?"":s.substr(a,b-a+1);}
string get(const map<string,string>&a,const string&k,string d=""){auto i=a.find(k);return i==a.end()?d:i->second;}
int getInt(const map<string,string>&a,const string&k,int d=0){auto v=get(a,k);return v.empty()?d:stoi(v);}
double getDouble(const map<string,string>&a,const string&k,double d=0){auto v=get(a,k);return v.empty()?d:stod(v);}
pair<int,int> parseGrid(string s){auto x=s.find('x');if(x==string::npos)throw runtime_error("grid must look like 4x2");int a=stoi(s.substr(0,x)),b=stoi(s.substr(x+1));if(a<1||b<1||a>50||b>50)throw runtime_error("grid dimensions must be 1..50");return {a,b};}
string jsonEscape(const string&s){string t;for(char c:s){if(c=='"'||c=='\\'){t+='\\';t+=c;}else if(c=='\n')t+="\\n";else if((unsigned char)c<32)t+=' ';else t+=c;}return t;}
void positive(int x,const string&label){if(x<0||x>256)throw runtime_error(label+" count must be between 0 and 256");}

// MIDREATION_PHASE3_EDIT4_CONTROL_LIMITS_V1
// Control budget counts configured components, not piano keys or automatic rear I/O.
int instrumentControlLimit(int keys){
  if(keys<=0)return 200; // desktop and foot controllers
  if(keys<=25)return 64;
  if(keys<=37)return 80;
  if(keys<=49)return 100;
  if(keys<=61)return 128;
  if(keys<=73)return 150;
  if(keys<=76)return 160;
  return 200;
}
void validateControlBudget(const Spec& s){
  static const map<string,pair<int,string>> limits={
    {"knob",{56,"Knobs / encoders"}}, {"fader",{48,"Faders"}},
    {"button",{56,"Regular buttons"}}, {"clicky",{56,"Latch buttons"}},
    {"pad",{64,"Drum pads"}}};
  map<string,long long> counts;
  long long total=static_cast<long long>(s.pitch)+s.mod;
  for(const Group& g:s.groups){
    counts[g.type]+=g.count;
    total+=g.count;
  }
  for(const auto& entry:limits){
    const auto n=counts[entry.first];
    if(n>entry.second.first)
      throw runtime_error(entry.second.second+" limit is "+to_string(entry.second.first)+
                          " (requested "+to_string(n)+").");
  }
  const int cap=instrumentControlLimit(s.keys);
  if(total>cap){
    const string instrument=s.keys>0?to_string(s.keys)+"-key keyboard":
      (s.kind.find("foot")!=string::npos?"foot controller":"desktop controller");
    throw runtime_error("Total control limit for "+instrument+" is "+to_string(cap)+
                        " (requested "+to_string(total)+"). Reduce the number of controls.");
  }
}

Spec parse(const string&path){
  ifstream f(path);if(!f)throw runtime_error("Cannot open specification: "+path);
  Spec s;string line;int ln=0;
  while(getline(f,line)){
    ++ln;
    // Allow '# comment' and hex color values (color=#aabbcc).
    auto comment=line.find(" #");if(comment!=string::npos)line.resize(comment);
    line=trim(line);if(line.empty()||line[0]=='#'||line.rfind("//",0)==0)continue;
    istringstream in(line);string cmd,word;in>>cmd;cmd=lower(cmd);map<string,string> a;
    while(in>>word){auto eq=word.find('=');if(eq==string::npos||eq==0||eq==word.size()-1)throw runtime_error("Line "+to_string(ln)+": expected key=value; got '"+word+"'");a[lower(word.substr(0,eq))]=lower(word.substr(eq+1));}
    try {
      if(cmd=="controllertype"||cmd=="instrument")s.kind=get(a,"controller",get(a,"type",s.kind));
      else if(cmd=="body"||cmd=="controller"){
        if(a.count("width")){s.width=getDouble(a,"width");s.fixedWidth=true;}
        if(a.count("depth")){s.depth=getDouble(a,"depth");s.fixedDepth=true;}
        s.material=get(a,"material",s.material);
        s.color=get(a,"color",s.color);
      } else if(cmd=="style"){
        s.color=get(a,"color",get(a,"body_color",s.color));s.material=get(a,"material",s.material);
        s.panels=get(a,"panels",get(a,"corners",s.panels));s.finish=get(a,"finish",s.finish);s.rearIO=get(a,"rear_io",s.rearIO);
        s.brand=get(a,"brand",s.brand);
        s.brandPosition=get(a,"brand_position",s.brandPosition);
        const string rearBrand=get(a,"rear_brand",s.rearBrand?"on":"off");
        if(rearBrand!="on"&&rearBrand!="off")throw runtime_error("rear_brand must be on or off");
        s.rearBrand=rearBrand=="on";
        s.synthPanel=get(a,"synth_panel",s.synthPanel);
        s.panelAngle=getDouble(a,"panel_angle",s.panelAngle);
        s.controlDeckDepth=getDouble(a,"control_deck_depth",s.controlDeckDepth);
        s.chassisStyle=get(a,"chassis_style",s.chassisStyle);
        s.deckElevation=get(a,"deck_elevation",s.deckElevation);
        s.manufacturing=get(a,"manufacturing",s.manufacturing);
        const string labels=get(a,"labels",s.printLabels?"on":"off");
        if(labels!="on"&&labels!="off")throw runtime_error("labels must be on or off");
        s.printLabels=labels=="on";s.tilt=getDouble(a,"tilt",s.tilt);
        s.caseRadius=getDouble(a,"corner_radius",s.caseRadius);
        s.keybedOverhang=getDouble(a,"keybed_overhang",s.keybedOverhang);
      } else if(cmd=="keybed"){
        s.keys=getInt(a,"keys",49);s.keySpecified=true;
        s.keyAction=get(a,"type",get(a,"action",s.keyAction));
        // The key action controls the *visible keycap profile*, not the internal mechanics.
        static const set<string> actions={"synth","synth-action","unweighted","waterfall",
          "semi-weighted","semiweighted","weighted","hammer","hammer-action"};
        if(!actions.count(s.keyAction))throw runtime_error("Unsupported keybed type. Use unweighted, semi-weighted, weighted, or hammer");
        if(a.count("exposed_length")){
          s.exposedKeyLength=getDouble(a,"exposed_length");
          if(!isfinite(s.exposedKeyLength)||s.exposedKeyLength<110.||s.exposedKeyLength>190.)
            throw runtime_error("KEYBED exposed_length must be 110..190 mm");
        }
        s.keyColor=get(a,"color",s.keyColor);
      } else if(cmd=="wheels"){
        s.pitch=getInt(a,"pitch",s.pitch);s.mod=getInt(a,"mod",s.mod);
        s.wheelPlacement=get(a,"placement",s.wheelPlacement);s.wheelStyle=get(a,"style",s.wheelStyle);
        if(s.pitch<0||s.pitch>1||s.mod<0||s.mod>1)throw runtime_error("Pitch and mod wheel counts must each be 0 or 1");
      } else {
        string type,zone="auto",color="";int count=0,cols=0;
        double w=0,d=0,h=0,space=8;
        if(cmd=="knobs"||cmd=="encoders"){type="knob";w=12;d=12;h=8;space=10;color="slate";}
        else if(cmd=="faders"||cmd=="sliders"){type="fader";w=17;d=61;h=5;space=12;color="cyan";}
        else if(cmd=="pads"||cmd=="drumpads"){type="pad";w=27;d=27;h=5;space=5;color="pad-ivory";}
        else if(cmd=="buttons"){type="button";w=21;d=16;h=4;space=7;color="cyan";}
        else if(cmd=="switches"){type="switch";w=15;d=19;h=12;space=8;color="steel";}
        else if(cmd=="display"||cmd=="displays"){type="display";w=94;d=49;h=3;space=12;color="screen";}
        else if(cmd=="leds"||cmd=="indicators"){type="led";w=8;d=8;h=2;space=7;color="cyan";}
        else if(cmd=="footswitches"||cmd=="pedals"){type="footswitch";w=28;d=28;h=15;space=19;color="steel";}
        else if(cmd=="joystick"){type="joystick";w=35;d=35;h=20;space=12;color="purple";}
        else if(cmd=="xypad"||cmd=="touchpad"){type="xypad";w=80;d=58;h=2;space=12;color="screen";}
        else if(cmd=="ribbon"){type="ribbon";w=100;d=16;h=2;space=12;color="cyan";}
        else if(cmd=="ports"||cmd=="connections"){type="port";w=18;d=13;h=4;space=7;color="steel";}
        else throw runtime_error("Unsupported command '"+cmd+"'");
        count=getInt(a,"count",(type=="display"||type=="joystick"||type=="xypad"||type=="ribbon")?1:0);
        if(a.count("grid")){auto [c,r]=parseGrid(a.at("grid"));cols=c;count=c*r;}
        if(cmd=="buttons" && (a.count("regular")||a.count("soft")||a.count("clicky")||a.count("mechanical"))){
          int normal=getInt(a,"regular",getInt(a,"soft",0));int clicky=getInt(a,"clicky",getInt(a,"mechanical",0));
          positive(normal,"Regular buttons");positive(clicky,"Clicky buttons");
          double buttonSpacing=getDouble(a,"spacing",7);
          if(buttonSpacing<0||buttonSpacing>80)throw runtime_error("Button spacing out of range");
          // MIDREATION_PHASE3_EDIT4_DISPLAY_BUTTONS_V1
          if(normal){
            const string regularColor=get(a,"regular_color","cyan");
            if(regularColor!="cyan"&&regularColor!="black")throw runtime_error("Regular button color must be cyan or black");
            s.groups.push_back({"button",get(a,"zone","auto"),regularColor,normal,cols,21,16,4,buttonSpacing,get(a,"layout","auto")});
          }
          if(clicky){
            const string finish=get(a,"latch_color","grey");
            if(finish!="grey"&&finish!="gray"&&finish!="red")throw runtime_error("Latch color must be grey or red");
            s.groups.push_back({"clicky",get(a,"zone","auto"),finish=="red"?"latch-red":"latch-grey",clicky,0,20,18,11,buttonSpacing,get(a,"layout","auto")});
          }
          continue;
        }
        if(type=="knob"){
          if(a.count("diameter")){
            if(a.count("width")||a.count("depth"))throw runtime_error("Knob diameter cannot be combined with width or depth");
            const double diameter=getDouble(a,"diameter",12.);
            if(diameter!=12.&&diameter!=18.&&diameter!=25.)throw runtime_error("Knob diameter must be 12, 18 or 25 mm");
            w=d=diameter;h=diameter==12.?8.:(diameter==18.?12.:15.);
          }else if(a.count("width")||a.count("depth")){
            // Preserve legacy explicit width/depth grammar defaults.
            w=d=19.;h=12.;
          }
        }else if(type=="fader" && a.count("travel")){
          if(a.count("width")||a.count("depth"))throw runtime_error("Fader travel cannot be combined with width or depth");
          const double travel=getDouble(a,"travel",45.);
          if(travel!=30.&&travel!=45.&&travel!=60.)throw runtime_error("Fader travel must be 30, 45 or 60 mm");
          w=17.;d=travel+16.;
        }else if(type=="fader" && (a.count("width")||a.count("depth"))){
          d=59.; // Legacy explicit footprint grammar remains available.
        }else if(type=="pad" && a.count("finish")){
          if(a.count("color"))throw runtime_error("Pad finish cannot be combined with color");
          const string finish=get(a,"finish","ivory-black");
          if(finish=="ivory-black")color="pad-ivory";
          else if(finish=="black-blue")color="pad-black-blue";
          else throw runtime_error("Pad finish must be ivory-black or black-blue");
        }
        if(type=="button" && a.count("regular_color")){
          if(a.count("color"))throw runtime_error("Use either regular_color or color, not both");
          color=get(a,"regular_color","cyan");
          if(color!="cyan"&&color!="black")throw runtime_error("Regular button color must be cyan or black");
        }
        if(type=="display"){
          const string size=get(a,"size","medium");
          if(size=="small"){w=62;d=37;}
          else if(size=="large"){w=120;d=67;}
          else if(size!="medium")throw runtime_error("Display size must be small, medium or large");
        }
        w=getDouble(a,"width",w);d=getDouble(a,"depth",d);space=getDouble(a,"spacing",space);
        positive(count,type);
        if(w<4||d<4||w>400||d>300||space<0||space>80)throw runtime_error("Component sizes or spacing out of range");
        string arrangement=get(a,"layout",get(a,"orientation","auto"));
        if(arrangement=="horizontal")arrangement="row";
        if(arrangement=="vertical")arrangement="column";
        if(arrangement!="auto"&&arrangement!="row"&&arrangement!="column"&&arrangement!="grid")throw runtime_error("layout must be auto, row, column or grid");
        if(count>0)s.groups.push_back({type,get(a,"zone",zone),get(a,"color",color),count,cols,w,d,h,space,arrangement});
      }
    }catch(const exception&e){throw runtime_error("Line "+to_string(ln)+": "+e.what());}
  }
  if(s.kind.find("keyboard")!=string::npos||s.kind.find("synth")!=string::npos){
    if(!s.keySpecified){s.keys=49;s.advisories.push_back("No keybed size specified; inferred a 49-key keybed. Override with KEYBED keys=... .");}
  }
  if(s.kind.find("foot")!=string::npos && s.keys>0)throw runtime_error("Foot controllers cannot include a piano keybed in this prototype");
  if(s.brandPosition!="auto"&&s.brandPosition!="front-left"&&s.brandPosition!="front-center"&&s.brandPosition!="front-right"&&s.brandPosition!="rear-left"&&s.brandPosition!="rear-center"&&s.brandPosition!="rear-right")
    throw runtime_error("brand_position must be auto, front-left, front-center, front-right, rear-left, rear-center or rear-right");
  if(s.brand.empty()||s.brand.size()>24)throw runtime_error("brand must contain 1..24 characters");
  for(char& ch:s.brand){
    if(ch>='a'&&ch<='z')ch=char(ch-'a'+'A');
    if(ch=='_')ch=' ';
    if(!((ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='-'||ch==' '))
      throw runtime_error("brand supports letters, digits, hyphens and underscores");
  }
  if(s.rearIO!="standard"&&s.rearIO!="none")throw runtime_error("rear_io must be standard or none");
  if(s.material=="abs")s.material="plastic";
  if(s.material!="aluminum"&&s.material!="steel"&&s.material!="plastic")
    throw runtime_error("Material must be aluminum, steel, or plastic");
  if(s.finish!="matte"&&s.finish!="satin"&&s.finish!="gloss"&&s.finish!="brushed")
    throw runtime_error("Finish must be matte, satin, gloss, or brushed");
  if(s.material=="plastic"&&s.finish=="brushed")throw runtime_error("Brushed finish requires a metal body");
  if(s.synthPanel!="flat"&&s.synthPanel!="hinged")
    throw runtime_error("synth_panel must be flat or hinged");
  if(!isfinite(s.panelAngle)||s.panelAngle<12.||s.panelAngle>65.)
    throw runtime_error("panel_angle must be 12..65 degrees");
  if(s.synthPanel=="hinged"&&s.keys==0)
    throw runtime_error("Hinged synth panel requires a keyboard");
  // MIDREATION_PHASE3_DECK_RANGE_V5_2: intentionally compact 50–250 mm range.
  if(!isfinite(s.controlDeckDepth) || (s.controlDeckDepth!=0. &&
      (s.controlDeckDepth<50. || s.controlDeckDepth>250.)))
    throw runtime_error("control_deck_depth must be 50..250 mm, or omit it for Auto");
  if(s.controlDeckDepth>0. && s.keys==0)
    throw runtime_error("control_deck_depth is available only for keyboards");
  // MIDREATION_PHASE3B5_ARCHITECTURES_V1
  if(s.chassisStyle=="minimal-controller")s.chassisStyle="elevated-controller";
  if(s.chassisStyle!="classic"&&s.chassisStyle!="modern-workstation"&&
     s.chassisStyle!="vintage-synth"&&s.chassisStyle!="stage-piano"&&
     s.chassisStyle!="elevated-controller")
    throw runtime_error("chassis_style must be classic, modern-workstation, vintage-synth, stage-piano or elevated-controller");
  if(s.deckElevation!="low"&&s.deckElevation!="medium"&&s.deckElevation!="high")
    throw runtime_error("deck_elevation must be low, medium or high");
  if(s.chassisStyle!="classic"&&s.synthPanel=="hinged")
    throw runtime_error("hinged synth_panel is available only with Classic chassis style");
  if((s.chassisStyle=="modern-workstation"||s.chassisStyle=="vintage-synth"||
      s.chassisStyle=="stage-piano")&&s.keys==0)
    throw runtime_error("This chassis style requires a keyboard");
  if(s.manufacturing!="standard"&&s.manufacturing!="precision")
    throw runtime_error("manufacturing must be standard or precision");
  if(s.keys<0||s.keys>88)throw runtime_error("Key count must be 0..88");
  if(s.wheelPlacement=="auto")s.wheelPlacement=s.keys?"left-strip-vertical":"bottom-left-flush";
  if(s.wheelPlacement!="top-left-flush"&&s.wheelPlacement!="bottom-left-flush"&&
     s.wheelPlacement!="left-strip-horizontal"&&s.wheelPlacement!="left-strip-vertical")
    throw runtime_error("Unsupported wheel placement");
  if(s.wheelStyle!="standard"&&s.wheelStyle!="thin"&&s.wheelStyle!="metallic")
    throw runtime_error("Wheel style must be standard, thin or metallic");
  if(!s.keys&&(s.pitch+s.mod)>0&&s.wheelPlacement.find("left-strip-")==0)
    throw runtime_error("Left-strip wheel placement requires a keyboard; choose a flush placement");
  validateControlBudget(s);
  if(s.tilt<-20||s.tilt>25)throw runtime_error("Tilt must be from -20 to 25 degrees");
  if(s.caseRadius<2||s.caseRadius>25)throw runtime_error("corner_radius must be 2..25 mm");
  if(s.keybedOverhang<6||s.keybedOverhang>23)throw runtime_error("keybed_overhang must be 6..23 mm");
  if(s.fixedWidth && (s.width<180||s.width>4000))throw runtime_error("Width must be 180..4000 mm");
  if(s.fixedDepth && (s.depth<130||s.depth>1800))throw runtime_error("Depth must be 130..1800 mm");
  if(!s.fixedWidth)s.width=(s.keys?
      max(340.,keyboardWhiteCount(s.keys)*WHITE_KEY_PITCH-WHITE_KEY_GAP+keybedLeftMargin(s)+keybedRightMargin(s)):
      (s.kind.find("foot")!=string::npos?360.:420.));
  if(s.keys){
    const double minWidth=keyboardWhiteCount(s.keys)*WHITE_KEY_PITCH-WHITE_KEY_GAP+keybedLeftMargin(s)+keybedRightMargin(s);
    if(s.fixedWidth && s.width+1e-6<minWidth)
      throw runtime_error("Body width too small for full-size keybed; increase width to at least "+to_string((int)ceil(minWidth))+" mm");
    // Fixed depth remains a real constraint; never silently shorten the keys.
    const double minFit=keyboardKeyDepth(s)+44.;
    // V5: topLimit()-margin is the front boundary for controls, so their
    // usable Z span is bodyDepth - physicalKeyDepth - 44 mm.  Explicitly
    // reserve this clearance instead of treating body depth as panel depth.
    const double wantedDepth=s.controlDeckDepth>0.
      ? keyboardKeyDepth(s)+44.+s.controlDeckDepth : 0.;
    if(s.fixedDepth && s.controlDeckDepth>0. && s.depth+1e-6<wantedDepth)
      throw runtime_error("BODY depth is too small for control_deck_depth; "
                          "increase BODY depth or leave BODY depth on Auto");
    if(s.fixedDepth && s.depth<minFit)
      throw runtime_error("Body depth too small for selected keybed; increase depth to at least "+to_string((int)ceil(minFit))+" mm or reduce KEYBED exposed_length");
    if(!s.fixedDepth){
      s.depth=max(keyboardProfile(s.keyAction).minimumDepth,minFit+35.);
      // MIDREATION_PHASE3_SPACE_HINGE_V4
      // Control footprints are measured ALONG the plate, so tilting the
      // plate does not reduce its usable area. Do not lengthen the entire
      // chassis as the angle increases: that created the huge rear wedge.
      // Keep the original auto depth for small keyboard configurations;
      // dense, multi-family setups receive an ergonomically useful deck.
      int controlCount=0,controlFamilies=0;
      bool needsLongDeck=false;
      for(const Group& g:s.groups)if(g.count>0){
        controlCount+=g.count;controlFamilies++;
        if(g.type=="fader"||g.type=="pad"||g.type=="display"||
           g.type=="xypad"||g.type=="ribbon")needsLongDeck=true;
      }
      double deckTarget=0.;
      if(controlCount>=22 && controlFamilies>=2)deckTarget=175.;
      else if(controlCount>=14 && controlFamilies>=2)deckTarget=155.;
      else if(controlCount>=8 && needsLongDeck)deckTarget=135.;
      // MIDREATION_PHASE3_DECK_SIZING_V5
      // A user-selected deck overrides ONLY the automatic V4 deck target;
      // it never shortens the selected key-action minimum body depth.
      // Auto retains the exact V4 algorithm, including its dense-layout rule.
      if(s.controlDeckDepth>0.)
        s.depth=max(s.depth,ceil(wantedDepth));
      else if(deckTarget>0.)
        s.depth=max(s.depth,keyboardKeyDepth(s)+20.+deckTarget);
      // Explicit BODY depth is still authoritative; no angle-based growth.
    }
  }else if(!s.fixedDepth)s.depth=(s.kind.find("foot")!=string::npos?200.:260.);
  return s;
}

bool overlaps(Rect a,Rect b,double pad=3){return a.x<b.x+b.w+pad&&a.x+a.w+pad>b.x&&a.z<b.z+b.d+pad&&a.z+a.d+pad>b.z;}
struct Layout {
  Spec spec; vector<Part> parts;vector<Rect> used;vector<string> warnings;
  mt19937 rng;int id=0;
  Layout(Spec s,unsigned seed,int variant):spec(s),rng(seed),id(variant){}
  double margin=12;
  void add(string type,string group,string color,double x,double z,double w,double d,double h){parts.push_back({type,group,color,x,z,w,d,h});}
  static bool isBlack(int semitone){int p=(semitone%12+12)%12;return p==1||p==3||p==6||p==8||p==10;}
  void addKeys(){
    double x=0,z=0,d=0;
    if(spec.keys){
      const int n=spec.keys;
      const double side=keybedLeftMargin(spec);
      const int whites=keyboardWhiteCount(n);
      const double span=whites*WHITE_KEY_PITCH-WHITE_KEY_GAP;
      const double spare=spec.width-side-keybedRightMargin(spec)-span;
      if(spare < -.001)throw runtime_error("Body width too small for full-size keybed; increase width");
      x=side+max(0.,spare)*.5;
      d=keyboardKeyDepth(spec);
      z=spec.depth-d-12.;
      const double blackDepth=spec.keybedOverhang+BLACK_KEY_LENGTH;
      const double trim=(BLACK_KEY_WIDTH-WHITE_KEY_GAP)*.5+BLACK_NOTCH_CLEARANCE;
      const int start=keyboardStartSemitone(n);
      // Reserve a little extra room for a possible terminal black note.
      used.push_back({x-3,z-3,span+12.,d+6.});
      int wi=0;
      for(int i=0;i<n;i++){
        if(!blackKeySemitone(i+start)){
          add("white_key","keybed",spec.keyColor,x+wi*WHITE_KEY_PITCH,z,
              WHITE_KEY_WIDTH,d,WHITE_KEY_HEIGHT);
          Part& key=parts.back();
          key.notchLeft=(i>0&&blackKeySemitone(i-1+start))?trim:0.;
          key.notchRight=(i+1<n&&blackKeySemitone(i+1+start))?trim:0.;
          key.notchDepth=blackDepth+.65;
          ++wi;
        }else{
          add("black_key","keybed","black",x+wi*WHITE_KEY_PITCH-WHITE_KEY_GAP*.5-BLACK_KEY_WIDTH*.5,
              z,BLACK_KEY_WIDTH,blackDepth,BLACK_KEY_HEIGHT);
        }
      }
    }
    const int wheelCount=spec.pitch+spec.mod;
    if(wheelCount){
      const bool strip=wheelStrip(spec),vertical=strip&&spec.wheelPlacement=="left-strip-vertical";
      const double bw=vertical?WHEEL_WIDTH:wheelCount*WHEEL_WIDTH+(wheelCount-1)*WHEEL_GAP;
      const double bd=vertical?wheelCount*WHEEL_DEPTH+(wheelCount-1)*WHEEL_GAP:WHEEL_DEPTH;
      double wx=margin+5.,wz=0.;
      if(strip){
        double edge=x;
        for(const Part& k:parts)if(k.type=="white_key"||k.type=="black_key")edge=min(edge,k.x);
        // Center the entire bank in the dedicated left pod. Never shrink a wheel.
        wx=(1.8+edge-2.-bw)*.5;
        wz=z+min(15.,d*.08);
        // MIDREATION_PHASE3_EDIT6_HORIZONTAL_POSITION_V2
        // Align the front edges of the horizontal wheel surrounds with the
        // PLAYER-facing black-key tips. Leave vertical placement unchanged.
        if(spec.wheelPlacement=="left-strip-horizontal"){
          double blackFront=z+spec.keybedOverhang+BLACK_KEY_LENGTH;
          for(const Part& k:parts)if(k.type=="black_key")
            blackFront=max(blackFront,k.z+k.d);
          // The visible surround extends 0.65 mm beyond the slot.
          wz=blackFront-bd*.5-WHEEL_SLOT_DEPTH*.5-.65;
        }
        if(wx<4. || wx+bw>edge-4. || wz+bd>spec.depth-16.)
          throw runtime_error("Left wheel strip cannot fit the selected wheels");
      }else{
        // Reserve one rectangular bank before any other controls are packed.
        // Keep clear of the Modern Workstation rear roll and the keybed cover.
        const double rear=(spec.keys&&spec.chassisStyle=="modern-workstation")?28.:margin+5.;
        const double front=topLimit()-margin;
        wz=spec.wheelPlacement=="bottom-left-flush"?front-bd:rear;
        if(wx+bw>spec.width-margin || wz<rear-1e-6 || wz+bd>front+1e-6)
          throw runtime_error("Wheel bank cannot fit on the control deck; increase deck depth or width");
      }
      used.push_back({wx,wz,bw,bd});
      for(int i=0;i<wheelCount;++i){
        const double xx=wx+(vertical?0.:i*(WHEEL_WIDTH+WHEEL_GAP));
        const double zz=wz+(vertical?i*(WHEEL_DEPTH+WHEEL_GAP):0.);
        add("wheel","wheels",i<spec.pitch?"cyan":"purple",xx,zz,WHEEL_WIDTH,WHEEL_DEPTH,WHEEL_RADIUS-2.5);
      }
    }
  }
  double topLimit() const {
    return spec.keys?spec.depth-keyboardKeyDepth(spec)-20.:spec.depth-margin;
  }
  pair<double,double> preferred(string zone,double gw,double gd) const {
    string z=lower(zone);
    double x=(spec.width-gw)/2.,y=margin;
    if(z.find("left")!=string::npos||z=="auto")x=margin+5;
    if(z.find("right")!=string::npos)x=spec.width-gw-margin-5;
    if(z=="center")y=(topLimit()-gd)/2.;
    if(z.find("bottom")!=string::npos)y=topLimit()-gd-margin;
    if(id%3==2)y+=min(14.,gd*.18);  // Alternative layouts still respect the requested region.
    if(id%3==0 && z=="auto")x+=24;
    return {x,y};
  }
  struct Candidate {double score,x,z;int cols;};
  // A shared rectangle search for individual groups and paired control banks.
  // The rectangle may move to a nearby free region, but its internal alignment never changes.
  vector<Candidate> findLocations(const string&zone,double gw,double gd,int cols,double penalty=0){
    vector<Candidate> out;
    if(gw>spec.width-2*margin||gd>topLimit()-2*margin)return out;
    auto [px,pz]=preferred(zone,gw,gd);
    uniform_real_distribution<double> fuzz(0,3.5);
    for(double zz=margin;zz+gd<=topLimit()-margin+1e-6;zz+=5){
      for(double xx=margin;xx+gw<=spec.width-margin+1e-6;xx+=5){
        Rect r{xx,zz,gw,gd};bool clear=true;
        for(const auto&q:used)if(overlaps(r,q,4)){clear=false;break;}
        if(clear){
          const double deviation=hypot((xx-px)*.85,(zz-pz)*1.3);
          out.push_back({deviation+penalty+fuzz(rng),xx,zz,cols});
        }
      }
    }
    return out;
  }
  static Candidate pickBest(const vector<Candidate>&c){
    if(c.empty())throw runtime_error("No valid placement found");
    return *min_element(c.begin(),c.end(),[](const Candidate&a,const Candidate&b){return a.score<b.score;});
  }
  vector<int> choices(const Group&g) const {
    if(g.cols)return {g.cols};
    vector<int> cols;
    if(g.layout=="column")return {1};
    if(g.layout=="row")return {g.count};
    if(g.layout=="grid"){
      int natural=max(1,(int)ceil(sqrt((double)g.count)));
      return {natural};
    }
    // Horizontal rows are the default for knobs and faders, especially in a
    // center/top zone. A bank wraps only if a single row cannot fit.
    const bool strip=(g.type=="knob"||g.type=="fader") &&
      (g.zone=="center"||g.zone=="top"||g.zone=="auto"||g.zone=="top-left"||g.zone=="top-right");
    if(strip){for(int c=g.count;c>=1;--c)cols.push_back(c);return cols;}
    int natural=(g.type=="footswitch")?min(4,g.count):
      (g.type=="display")?1:min(6,g.count);
    cols={natural};
    if(natural>1)cols.push_back(natural-1);
    if(natural<g.count)cols.push_back(natural+1);
    return cols;
  }
  void addGroup(const Group&g){
    if(g.count<=0)return;
    vector<Candidate> candidates;
    for(int cols:choices(g)){
      int rows=(g.count+cols-1)/cols;
      double gw=cols*g.w+(cols-1)*g.space;
      double gd=rows*g.d+(rows-1)*g.space;
      // Prefer horizontal channels without overriding the user's explicit grid/column choice.
      double penalty=(g.layout=="auto" && (g.type=="knob"||g.type=="fader"))?(g.count-cols)*14.:0.;
      auto options=findLocations(g.zone,gw,gd,cols,penalty);
      candidates.insert(candidates.end(),options.begin(),options.end());
      if(g.layout=="auto"&&!candidates.empty()&&cols==g.count)break;
    }
    if(candidates.empty())throw runtime_error("Not enough room for "+to_string(g.count)+" "+g.type+" controls. Increase body dimensions or change layout.");
    Candidate best=pickBest(candidates);
    int rows=(g.count+best.cols-1)/best.cols;
    double gw=best.cols*g.w+(best.cols-1)*g.space,gd=rows*g.d+(rows-1)*g.space;
    used.push_back({best.x,best.z,gw,gd});
    for(int i=0;i<g.count;i++){
      double x=best.x+(i%best.cols)*(g.w+g.space),z=best.z+(i/best.cols)*(g.d+g.space);
      add(g.type,g.type,g.color,x,z,g.w,g.d,g.h);
    }
    if(g.zone!="auto"){
      auto [px,pz]=preferred(g.zone,gw,gd);
      if(hypot(best.x-px,best.z-pz)>75)warnings.push_back(g.type+" group was repositioned to avoid collisions.");
    }
  }
  // Treat matching knob/fader groups as one channel bank: one knob directly
  // above each fader, all channels evenly spaced left-to-right. This fixes
  // the old behavior of placing center-zone groups independently.
  void addChannelBank(const Group&knob,const Group&fader){
    const int count=knob.count;
    const double step=max(knob.w+knob.space,fader.w+fader.space);
    const double cellW=max(knob.w,fader.w);
    const double padZ=max(10.,min(knob.space,fader.space));
    const double cellD=knob.d+padZ+fader.d;
    vector<Candidate> candidates;
    int requestedCols=count;
    if(knob.cols)requestedCols=knob.cols;
    if(fader.cols)requestedCols=fader.cols;
    bool explicitGrid=knob.cols||fader.cols||knob.layout=="grid"||fader.layout=="grid";
    bool column=knob.layout=="column"||fader.layout=="column";
    bool row=knob.layout=="row"||fader.layout=="row";
    int lo=explicitGrid?requestedCols:(column?1:(row?count:1));
    int hi=explicitGrid?requestedCols:(column?1:count);
    for(int cols=hi;cols>=lo;--cols){
      int rows=(count+cols-1)/cols;
      double gw=cellW+(cols-1)*step,gd=rows*cellD+(rows-1)*12;
      double penalty=(count-cols)*18.;
      auto opts=findLocations(knob.zone,gw,gd,cols,penalty);
      candidates.insert(candidates.end(),opts.begin(),opts.end());
      if(!opts.empty()&&!explicitGrid&&!column)break;
    }
    if(candidates.empty())throw runtime_error("Paired knob/fader bank cannot fit. Increase body size or reduce controls.");
    Candidate best=pickBest(candidates);
    int rows=(count+best.cols-1)/best.cols;
    double gw=cellW+(best.cols-1)*step,gd=rows*cellD+(rows-1)*12;
    used.push_back({best.x,best.z,gw,gd});
    for(int i=0;i<count;i++){
      int c=i%best.cols,r=i/best.cols;
      double center=best.x+cellW/2+c*step;
      double z=best.z+r*(cellD+12);
      add("knob","channel_bank",knob.color,center-knob.w/2,z,knob.w,knob.d,knob.h);
      add("fader","channel_bank",fader.color,center-fader.w/2,z+knob.d+padZ,fader.w,fader.d,fader.h);
    }
    warnings.push_back("Aligned "+to_string(count)+" knob/fader channels in a shared control bank.");
  }
  void build(){
    add("body","chassis",spec.color,0,0,spec.width,spec.depth,17);
    addKeys();
    vector<Group> gs=spec.groups;
    // Pair equally sized control groups only when the customer asked for the
    // same zone and compatible layout; never override conflicting regions.
    vector<bool> merged(gs.size(),false);
    for(size_t i=0;i<gs.size();i++){
      if(gs[i].type!="knob"||merged[i])continue;
      for(size_t j=0;j<gs.size();j++){
        if(gs[j].type!="fader"||merged[j]||gs[i].count!=gs[j].count||gs[i].zone!=gs[j].zone)continue;
        if((gs[i].cols&&gs[j].cols&&gs[i].cols!=gs[j].cols)||
          (gs[i].layout!="auto"&&gs[j].layout!="auto"&&gs[i].layout!=gs[j].layout))continue;
        addChannelBank(gs[i],gs[j]);merged[i]=merged[j]=true;break;
      }
    }
    vector<Group> rest;
    for(size_t i=0;i<gs.size();++i)if(!merged[i])rest.push_back(gs[i]);
    stable_sort(rest.begin(),rest.end(),[](const Group&a,const Group&b){
      auto area=[](const Group&v){int c=v.cols?v.cols:min(v.count,(v.type=="display"?1:6));
        return (c*v.w+(c-1)*v.space)*(((v.count+c-1)/c)*v.d+(((v.count+c-1)/c)-1)*v.space);};
      return area(a)>area(b);
    });
    for(const auto&g:rest)addGroup(g);
  }
  // Auto Best Fit for desktop boards: preserve each control bank's internal
  // geometry and spacing, then pack the banks into centered, balanced rows.
  // Explicit placement zones, foot controllers and keybeds keep their own solver.
  void fitAutoBoard(){
    if(spec.kind!="board" || spec.keys>0 || spec.groups.empty() || spec.pitch+spec.mod>0)return;
    for(const auto& g:spec.groups)if(g.zone!="auto")return;

    struct Block {
      size_t first,last;
      double x,z,w,d;
      string type;
    };
    vector<Block> blocks;
    // The existing generator appends the parts of each group consecutively.
    // Keeping these groups intact respects explicit grids, row/column layouts,
    // physical component dimensions, and paired knob/fader channel alignment.
    for(size_t first=1;first<parts.size();){
      size_t last=first+1;
      while(last<parts.size() && parts[last].group==parts[first].group)++last;
      double x0=1e100,z0=1e100,x1=-1e100,z1=-1e100;
      for(size_t j=first;j<last;j++){
        x0=min(x0,parts[j].x);z0=min(z0,parts[j].z);
        x1=max(x1,parts[j].x+parts[j].w);z1=max(z1,parts[j].z+parts[j].d);
      }
      blocks.push_back({first,last,x0,z0,x1-x0,z1-z0,parts[first].type});
      first=last;
    }
    if(blocks.empty())return;

    // Offer meaningful alternatives without changing individual components:
    // design 1 is control-oriented, 2 is area-oriented, 3 is width-oriented.
    auto priority=[](const string& type){
      if(type=="knob")return 0;
      if(type=="fader")return 1;
      if(type=="display")return 2;
      if(type=="pad")return 3;
      if(type=="button" || type=="clicky")return 4;
      if(type=="wheel")return 9;
      return 5;
    };
    stable_sort(blocks.begin(),blocks.end(),[&](const Block& a,const Block& b){
      if(a.type=="wheel" && b.type!="wheel")return false;
      if(b.type=="wheel" && a.type!="wheel")return true;
      if(id%3==1)return priority(a.type)<priority(b.type);
      if(id%3==2)return a.w*a.d>b.w*b.d;
      return a.w>b.w;
    });

    const double edge=20.,groupGap=18.;
    struct Row {vector<size_t> members;double w=0,d=0;};
    auto makeRows=[&](double limit){
      vector<Row> rows;Row row;
      for(size_t i=0;i<blocks.size();i++){
        const Block& b=blocks[i];
        if(b.w>limit+1e-6)return vector<Row>{};
        if(!row.members.empty() && row.w+groupGap+b.w>limit+1e-6){
          rows.push_back(row);row=Row{};
        }
        if(!row.members.empty())row.w+=groupGap;
        row.w+=b.w;row.d=max(row.d,b.d);row.members.push_back(i);
      }
      if(!row.members.empty())rows.push_back(row);
      return rows;
    };

    vector<Row> bestRows;
    double bestScore=1e100,newWidth=spec.width,newDepth=spec.depth;
    const double targetAspect=(id%3==1?2.3:(id%3==2?1.9:2.7));
    auto consider=[&](double limit){
      auto rows=makeRows(limit);
      if(rows.empty())return;
      double usedWidth=0,usedDepth=groupGap*(rows.size()-1);
      for(const Row& row:rows){usedWidth=max(usedWidth,row.w);usedDepth+=row.d;}
      double requiredWidth=usedWidth+2*edge,requiredDepth=usedDepth+2*edge;
      double w=spec.fixedWidth?spec.width:max(140.,requiredWidth);
      double d=spec.fixedDepth?spec.depth:max(100.,requiredDepth);
      if(requiredWidth>w+1e-6 || requiredDepth>d+1e-6 || w>4000 || d>1800)return;
      double aspect=w/d;
      double score=w*d*(1.+.20*abs(log(aspect/targetAspect)))+70.*rows.size();
      if(score<bestScore){bestScore=score;bestRows=move(rows);newWidth=w;newDepth=d;}
    };

    if(spec.fixedWidth){
      consider(spec.width-2*edge);
    }else{
      double minContentWidth=0,totalContentWidth=groupGap*(blocks.size()-1);
      for(const Block& b:blocks){minContentWidth=max(minContentWidth,b.w);totalContentWidth+=b.w;}
      const double step=max(8.,(totalContentWidth-minContentWidth)/80.);
      for(double limit=minContentWidth;limit<=totalContentWidth+1e-6;limit+=step)consider(limit);
      consider(totalContentWidth);
    }
    // The original collision-free placement remains intact if no candidate
    // meets a tightly specified width/depth constraint.
    if(bestRows.empty())return;

    spec.width=newWidth;spec.depth=newDepth;
    parts.front().w=newWidth;parts.front().d=newDepth;
    double baseDepth=groupGap*(bestRows.size()-1);
    for(const Row& row:bestRows)baseDepth+=row.d;
    double extraZ=0;
    if(spec.fixedDepth && bestRows.size()>1)
      extraZ=min(60.,max(0.,(newDepth-2*edge-baseDepth)/(bestRows.size()-1)));
    const double rowGap=groupGap+extraZ;
    double z=(newDepth-(baseDepth+extraZ*(bestRows.size()-1)))/2.;
    used.clear();
    for(const Row& row:bestRows){
      double extraX=0;
      if(spec.fixedWidth && row.members.size()>1)
        extraX=min(48.,max(0.,(newWidth-2*edge-row.w)/(row.members.size()-1)));
      double x=(newWidth-(row.w+extraX*(row.members.size()-1)))/2.;
      for(size_t index:row.members){
        const Block& b=blocks[index];
        double blockZ=z+(row.d-b.d)/2.;
        for(size_t j=b.first;j<b.last;j++){
          parts[j].x+=x-b.x;
          parts[j].z+=blockZ-b.z;
        }
        used.push_back({x,blockZ,b.w,b.d});
        x+=b.w+groupGap+extraX;
      }
      z+=row.d+rowGap;
    }
    if(!spec.fixedWidth || !spec.fixedDepth)
      warnings.push_back("Auto Best Fit sized the enclosure around its controls.");
  }
  bool tryBuild(){
    const double startWidth=spec.width,startDepth=spec.depth;
    for(int attempt=0;attempt<14;attempt++){
      parts.clear();used.clear();warnings.clear();
      try{
        build();fitAutoBoard();
        if(attempt>0 && (spec.width>startWidth+1e-6 || spec.depth>startDepth+1e-6))
          warnings.push_back("Automatically enlarged enclosure to fit all controls.");
        return true;
      }
      catch(const runtime_error&){
        if(spec.fixedWidth&&spec.fixedDepth)throw;
        if(attempt==13)throw;
        if(flushKeyboardWheels(spec)&&spec.fixedDepth)throw;
        if(!spec.fixedWidth&&!flushKeyboardWheels(spec))spec.width=min(4000.,spec.width+max(45.,spec.width*.085));
        if(!spec.fixedDepth)spec.depth=min(1800.,spec.depth+max(30.,spec.depth*.11));
      }
    }
    return false;
  }
};

Vec3 color(string c){
  static const map<string,Vec3> colors={{"navy",{.10,.15,.28}},{"black",{.065,.073,.105}},{"dark",{.065,.073,.105}},
  {"white",{.93,.94,.97}},{"ivory",{.93,.93,.89}},{"red",{.90,.26,.32}},
  {"bright-red",{.96,.075,.11}},{"blue",{.26,.50,.91}},
  {"pad-ivory",{.94,.93,.89}},{"pad-black-blue",{.075,.08,.09}},
  {"pad-black-border",{.045,.047,.052}},{"pad-blue-border",{.10,.42,.95}},
  {"latch-grey",{.48,.49,.51}},{"latch-red",{.79,.105,.15}},
  {"cyan",{.31,.84,.83}},{"teal",{.22,.76,.72}},{"purple",{.63,.48,.98}},{"pink",{.92,.40,.73}},
  {"steel",{.62,.69,.77}},{"silver",{.75,.77,.83}},{"slate",{.34,.43,.60}},{"wood",{.55,.36,.23}},
  {"screen",{.075,.35,.48}},{"green",{.32,.81,.55}},{"gold",{.91,.70,.31}},
  {"graphite-grey",{0.333333333,0.345098039,0.364705882}},
  {"vintage-cream",{0.909803922,0.874509804,0.792156863}},
  {"mustard-yellow",{0.835294118,0.674509804,0.262745098}},
  {"electric-orange",{0.960784314,0.509803922,0.196078431}},
  {"forest-green",{0.141176471,0.298039216,0.239215686}},
  {"dark-rosewood",{0.321568627,0.188235294,0.223529412}},
  {"natural-oak",{0.788235294,0.666666667,0.501960784}}
};
  auto it=colors.find(c);if(it!=colors.end())return it->second;
  if(c.size()==7&&c[0]=='#')try{return {stoi(c.substr(1,2),nullptr,16)/255.,stoi(c.substr(3,2),nullptr,16)/255.,stoi(c.substr(5,2),nullptr,16)/255.};}catch(...){}
  return {.31,.40,.55};
}
string css(string c){Vec3 v=color(c);ostringstream f;f<<"#"<<hex<<setfill('0');for(double a:{v.x,v.y,v.z})f<<setw(2)<<int(max(0.,min(255.,round(a*255.))));return f.str();}
// MIDREATION_ADVANCED_MATERIALS_V1
// Per-vertex surface kind is independent of RGB and optical properties.
// 0 smooth, 1 walnut, 2 oak, 3 maple, 4 brushed metal, 5 molded plastic.
struct SurfaceStyle {double metal,rough,kind;};
string panelStyle(const string& p){
  if(p=="wood")return "walnut"; // legacy grammar remains supported
  if(p=="walnut"||p=="oak"||p=="maple"||p=="black-metal"||p=="silver-metal")return p;
  return "matching"; // rounded/square legacy corner modes
}
SurfaceStyle chassisStyle(const Spec& s){
  const bool plastic=s.material=="plastic"||s.material=="abs";
  const bool bare=s.finish=="brushed";
  double metal=plastic?0.0:(bare?(s.material=="steel"?.94:.87):.46);
  double rough=s.finish=="matte"?.67:s.finish=="gloss"?.16:bare?.30:.38;
  return {metal,rough,plastic?5.0:bare?4.0:0.0};
}
SurfaceStyle endPanelStyle(const string& p){
  if(p=="walnut")return {0.,.46,1.};
  if(p=="oak")return {0.,.52,2.};
  if(p=="maple")return {0.,.44,3.};
  return {p=="silver-metal"?.86:.42,.34,4.};
}
string endPanelColor(const string& p){
  if(p=="walnut")return "#795036";
  if(p=="oak")return "#bd9460";
  if(p=="maple")return "#dfc29a";
  if(p=="silver-metal")return "#b7bec8";
  return "#292d33";
}
struct Vertex {Vec3 p,n,c; double metal=0.08, roughness=0.42, surface=0.;};
struct Mesh {
  vector<Vertex> vertices;int faceCount=0;double angle=0;
  bool modernRearV2Active=false;
  bool modernRearInputsActive=false;
  bool rearBrandRendered=false;
  double currentMetal=.12,currentRoughness=.36,currentSurface=0.;
  static Vec3 shade(Vec3 c,double f){return {min(1.,max(0.,c.x*f)),min(1.,max(0.,c.y*f)),min(1.,max(0.,c.z*f))};}
  void tri(Vec3 a,Vec3 b,Vec3 c,Vec3 rgb){
    Vec3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
    Vec3 n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    double l=sqrt(n.x*n.x+n.y*n.y+n.z*n.z);if(l>1e-9){n.x/=l;n.y/=l;n.z/=l;}
    for(auto p:{a,b,c})vertices.push_back({p,n,rgb,currentMetal,currentRoughness,currentSurface});
    faceCount++;
  }
  void quad(Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 rgb){tri(a,b,c,rgb);tri(a,c,d,rgb);}
  void cube(double x,double y,double z,double w,double h,double d,Vec3 c){
    if(w<=0||h<=0||d<=0)return;
    Vec3 a{x,y,z},b{x+w,y,z},cc{x+w,y,z+d},dd{x,y,z+d};
    Vec3 A{x,y+h,z},B{x+w,y+h,z},C{x+w,y+h,z+d},D{x,y+h,z+d};
    quad(A,D,C,B,c);quad(a,b,cc,dd,shade(c,.60));
    quad(a,A,B,b,shade(c,.82));quad(b,B,C,cc,shade(c,.75));
    quad(cc,C,D,dd,shade(c,.70));quad(dd,D,A,a,shade(c,.90));
  }
  void cylinder(double x,double y,double z,double rad,double h,Vec3 col,int seg=24){
    if(rad<=0||h<=0)return;
    for(int i=0;i<seg;i++){
      double p=2*PI*i/seg,q=2*PI*(i+1)/seg;
      Vec3 a{x+cos(p)*rad,y,z+sin(p)*rad},b{x+cos(q)*rad,y,z+sin(q)*rad};
      Vec3 A{a.x,y+h,a.z},B{b.x,y+h,b.z};
      quad(a,A,B,b,shade(col,.83));tri({x,y+h,z},B,A,col);
    }
  }
  // Sloped, tapered surfaces make knobs and metal knobs visibly different from cylinders.
  void taperedCylinder(double x,double y,double z,double bottomR,double topR,double h,Vec3 col,int seg=40){
    if(bottomR<=0||topR<=0||h<=0)return;
    for(int i=0;i<seg;i++){
      double p=2*PI*i/seg,q=2*PI*(i+1)/seg;
      Vec3 a{x+cos(p)*bottomR,y,z+sin(p)*bottomR};
      Vec3 b{x+cos(q)*bottomR,y,z+sin(q)*bottomR};
      Vec3 A{x+cos(p)*topR,y+h,z+sin(p)*topR};
      Vec3 B{x+cos(q)*topR,y+h,z+sin(q)*topR};
      quad(a,A,B,b,shade(col,.87));tri({x,y+h,z},B,A,shade(col,1.08));
    }
  }
  void ring(double x,double y,double z,double inner,double outer,Vec3 col,int seg=48){
    if(inner>=outer)return;
    for(int i=0;i<seg;i++){
      double p=2*PI*i/seg,q=2*PI*(i+1)/seg;
      auto xy=[&](double a,double r){return Vec3{x+cos(a)*r,y,z+sin(a)*r};};
      quad(xy(p,outer),xy(p,inner),xy(q,inner),xy(q,outer),col);
    }
  }
  vector<Vec3> outline(double x,double z,double w,double d,double r,double y,int steps=10){
    r=max(0.,min({r,w*.49,d*.49}));
    vector<Vec3> out;out.reserve((steps+1)*4);
    array<tuple<double,double,double>,4> cs={
      make_tuple(x+w-r,z+r,-PI/2),make_tuple(x+w-r,z+d-r,0.),
      make_tuple(x+r,z+d-r,PI/2),make_tuple(x+r,z+r,PI)
    };
    for(const auto &c:cs){auto [cx,cz,theta]=c;
      for(int i=0;i<=steps;i++){
        double a=theta+PI/2*i/steps;out.push_back({cx+r*cos(a),y,cz+r*sin(a)});
      }
    }
    return out;
  }
  // Rounded, stepped, chamfered panel: rounded footprint, bevel around its upper edge,
  // and physically distinct side/top material shading. No textures are required.
  void roundedPrism(double x,double y,double z,double w,double h,double d,double radius,double bevel,Vec3 c){
    if(w<=0||d<=0||h<=0)return;
    bevel=max(0.,min({bevel,w*.18,d*.18,h*.43}));
    auto base=outline(x,z,w,d,radius,y);
    auto shoulders=outline(x,z,w,d,radius,y+h-bevel);
    auto top=outline(x+bevel,z+bevel,w-2*bevel,d-2*bevel,max(0.,radius-bevel),y+h);
    Vec3 topCenter{x+w*.5,y+h,z+d*.5},botCenter{x+w*.5,y,z+d*.5};
    for(size_t i=0;i<base.size();++i){size_t j=(i+1)%base.size();
      quad(base[i],shoulders[i],shoulders[j],base[j],shade(c,.77));
      quad(shoulders[i],top[i],top[j],shoulders[j],shade(c,.91));
      tri(topCenter,top[j],top[i],shade(c,1.035));
      tri(botCenter,base[i],base[j],shade(c,.56));
    }
  }
  void bevelPlate(double x,double y,double z,double w,double h,double d,double r,Vec3 c){
    roundedPrism(x,y,z,w,h,d,r,min(.85,h*.35),c);
  }
  // A thin cylindrical shaft from a to b. Used for realistically inclined switch levers.
  void rod(Vec3 a,Vec3 b,double r0,double r1,Vec3 c,int seg=16){
    Vec3 dir{b.x-a.x,b.y-a.y,b.z-a.z};double len=sqrt(dir.x*dir.x+dir.y*dir.y+dir.z*dir.z);
    if(len<1e-5)return;
    dir={dir.x/len,dir.y/len,dir.z/len};
    Vec3 temp=fabs(dir.y)<.9?Vec3{0,1,0}:Vec3{1,0,0};
    Vec3 u{dir.y*temp.z-dir.z*temp.y,dir.z*temp.x-dir.x*temp.z,dir.x*temp.y-dir.y*temp.x};
    double ul=sqrt(u.x*u.x+u.y*u.y+u.z*u.z);u={u.x/ul,u.y/ul,u.z/ul};
    Vec3 v{dir.y*u.z-dir.z*u.y,dir.z*u.x-dir.x*u.z,dir.x*u.y-dir.y*u.x};
    auto pt=[&](Vec3 p,double rad,double t){return Vec3{p.x+rad*(u.x*cos(t)+v.x*sin(t)),p.y+rad*(u.y*cos(t)+v.y*sin(t)),p.z+rad*(u.z*cos(t)+v.z*sin(t))};};
    for(int i=0;i<seg;i++){
      double p=2*PI*i/seg,q=2*PI*(i+1)/seg;
      quad(pt(a,r0,p),pt(b,r1,p),pt(b,r1,q),pt(a,r0,q),shade(c,.88));
      tri(b,pt(b,r1,q),pt(b,r1,p),shade(c,1.05));
    }
  }
  // One notched white-key volume with a continuous top and beveled shoulders.
  // The two rear side cutouts leave actual space for neighboring black keys.
  void notchedKeyPrism(double x,double y,double z,double w,double h,double d,
                       double left,double right,double notch,double bevel,Vec3 c){
    if(w<=0||h<=0||d<=0)return;
    if(left<=0&&right<=0){roundedPrism(x,y,z,w,h,d,1.35,bevel,c);return;}
    if(notch>=d-2.0){roundedPrism(x+left,y,z,w-left-right,h,d,.8,bevel,c);return;}
    bevel=min({bevel,h*.35,(w-left-right)*.20,(d-notch)*.2});
    auto ringPoints=[&](double yy,double b){
      vector<Vec3> q;
      q.push_back({x+left+b,yy,z+b});
      q.push_back({x+w-right-b,yy,z+b});
      if(right>0){q.push_back({x+w-right-b,yy,z+notch+b});q.push_back({x+w-b,yy,z+notch+b});}
      q.push_back({x+w-b,yy,z+d-b});
      q.push_back({x+b,yy,z+d-b});
      if(left>0){q.push_back({x+b,yy,z+notch+b});q.push_back({x+left+b,yy,z+notch+b});}
      return q;
    };
    const auto base=ringPoints(y,0.),shoulder=ringPoints(y+h-bevel,0.),top=ringPoints(y+h,bevel);
    for(size_t i=0;i<base.size();++i){
      size_t j=(i+1)%base.size();
      quad(base[i],shoulder[i],shoulder[j],base[j],shade(c,.83));
      quad(shoulder[i],top[i],top[j],shoulder[j],shade(c,.96));
    }
    // Two non-overlapping rectangles cap the concave outline; no fan crosses a notch.
    auto cap=[&](double yy,double b,bool upper){
      const double split=z+notch+b;
      auto rect=[&](double a,double r,double back,double front){
        Vec3 A{a,yy,back},B{r,yy,back},C{r,yy,front},D{a,yy,front};
        if(upper)quad(A,D,C,B,c);else quad(A,B,C,D,shade(c,.72));
      };
      rect(x+left+b,x+w-right-b,z+b,split);
      rect(x+b,x+w-b,split,z+d-b);
    };
    cap(y,0.,false);cap(y+h,bevel,true);
  }
  void keyWhite(const Part&p,const string&profile){
    const double x=p.x,z=p.z,w=p.w,d=p.d,deck=keyboardTrayHeight(profile);
    Vec3 ivory=shade(color(p.color),1.035);
    auto segment=[&](double y,double h,double inset,double reveal,double bevel,Vec3 c){
      const double backInset=inset>0?.35:0.;
      notchedKeyPrism(x+inset,y,z+backInset,w-2*inset,h,d-backInset-reveal,
        max(0.,p.notchLeft-inset),max(0.,p.notchRight-inset),p.notchDepth-backInset,bevel,c);
    };
    if(profile=="waterfall"){
      // Preserve the approved 20 mm molded undercut from Phase 1B V6.
      segment(deck,12.50,.70,20.0,.46,shade(ivory,.85));
      segment(deck+12.15,p.h-12.15,0.,0.,.92,ivory);
    }else if(profile=="semi-weighted"){
      // A modest lower-front step distinguishes this from the solid hammer cap.
      segment(deck,14.30,.22,2.8,.65,shade(ivory,.94));
      segment(deck+14.0,p.h-14.0,0.,0.,.85,ivory);
    }else{
      segment(deck,p.h,0.,0.,1.0,ivory);
    }
  }
  void keyBlack(const Part&p,const string&profile){
    const double x=p.x,z=p.z,w=p.w,d=p.d,deck=keyboardTrayHeight(profile);
    const double whiteTop=deck+WHITE_KEY_HEIGHT;
    const double top=deck+p.h;
    Vec3 base=shade(color("black"),1.34);
    // A narrow shank fits inside the actual white-key notches, rather than
    // resting on or intersecting their playing surfaces.
    roundedPrism(x+.65,deck,z+.25,w-1.30,WHITE_KEY_HEIGHT+.12,d-.5,1.1,.45,shade(base,.83));
    // Molded black cap, tapered across its width and sloped at the front.
    // Each section is a six-sided cross section in x/y; positive z faces the player.
    auto crossSection=[&](double zz,double peak,double inset){
      const double a=x+inset,b=x+w-inset,lo=whiteTop-.12;
      const double bevel=.7;
      return array<Vec3,6>{{{a,lo,zz},{b,lo,zz},{b-.5,peak-bevel,zz},
                            {b-1.0,peak,zz},{a+1.0,peak,zz},{a+.5,peak-bevel,zz}}};
    };
    auto rear=crossSection(z,top,0.);
    auto shoulder=crossSection(z+d-8.,top,.24);
    auto nose=crossSection(z+d,whiteTop+4.6,.55);
    auto join=[&](const array<Vec3,6>&a,const array<Vec3,6>&b){
      for(size_t i=0;i<a.size();++i){size_t j=(i+1)%a.size();
        double f=(i==3)?1.10:(i==0?.70:.91);
        // Section traverses bottom left -> bottom right -> top -> left.
        quad(a[i],a[j],b[j],b[i],shade(base,f));
      }
    };
    join(rear,shoulder);join(shoulder,nose);
    for(size_t i=1;i+1<rear.size();++i){
      tri(rear[0],rear[i+1],rear[i],shade(base,.87));
      tri(nose[0],nose[i],nose[i+1],shade(base,.94));
    }
  }
  // Vertically mounted wheel: unlike an upright knob, the curved tread rotates
  // in the Y-Z plane. Upper half visibly emerges from its recessed well.
  void verticalWheel(double cx,double centerY,double cz,double radius,double thickness,Vec3 col,bool metallic=false){
    const int segments=48;
    double x0=cx-thickness*.5,x1=cx+thickness*.5;
    for(int i=0;i<segments;i++){
      double a=2*PI*i/segments,b=2*PI*(i+1)/segments;
      auto p=[&](double x,double angle,double r){return Vec3{x,centerY+sin(angle)*r,cz+cos(angle)*r};};
      quad(p(x0,a,radius),p(x0,b,radius),p(x1,b,radius),p(x1,a,radius),shade(col,.85));
      tri({x1,centerY,cz},p(x1,a,radius),p(x1,b,radius),shade(col,1.04));
      tri({x0,centerY,cz},p(x0,b,radius),p(x0,a,radius),shade(col,.72));
    }
    for(int i=0;i<18;i++){
      double a=2*PI*i/18;
      Vec3 a0{x0-.1,centerY+sin(a)*(radius+.23),cz+cos(a)*(radius+.23)};
      Vec3 b0{x1+.1,a0.y,a0.z};
      rod(a0,b0,metallic?.21:.32,metallic?.21:.32,metallic?shade(color("steel"),.60):shade(col,1.32),6);
    }
  }
  // MIDREATION_RECESSED_KEYBED_V2
  // Enclosure heights are tied to the mounting planes, so controls do not float.
  // Keyboard instruments use a raised *rear* control housing and a physically
  // distinct keybed tray. Both are constructed as meshes; this is not a shader trick.
  // Independent mirrored cheek plates; neither depends on wheel count.
  // MIDREATION_PHASE3B_REAL_PROFILES_V4
  // MIDREATION_PHASE3B5_ARCHITECTURES_V1
  // Exterior cheeks are extrusions of genuinely different side silhouettes.
  // They occupy the outermost 4.2 mm in X; no controls or lettering are placed there.
  // Classic retains its original end-panel implementation verbatim. Modern now gets a fully sculpted, tapered MX88-inspired side/back cheek.
  // MIDREATION_PHASE3B6_REFINEMENTS_V1
  // Each non-Classic profile is a true closed end extrusion. No material
  // is ever placed over controls or keyboard keycaps.
  // MIDREATION_MODERN_REAR_PROFILE_V2
  // External enclosure profile. Negative Z extends toward the rear.
  bool modernRearProfile(const Layout& l)const{
    return l.spec.keys>0 && l.spec.chassisStyle=="modern-workstation" &&
           l.spec.synthPanel!="hinged";
  }
  vector<pair<double,double>> modernRearSection(double z,double pivot,double deck)const{
    using P=pair<double,double>; // (Z,Y)
    const double a=3.0*PI/180.;
    const double join=pivot+(z+8.0-pivot)*cos(a);
    const double joinY=deck+(pivot-(z+8.0))*sin(a)+.34;
    const double roof=pivot+(z+23.0-pivot)*cos(a);
    const double roofY=deck+(pivot-(z+23.0))*sin(a)+.34;
    vector<P> q;
    auto line=[&](P a,P b,int n){
      for(int i=1;i<=n;++i){const double t=double(i)/n;
        q.push_back({a.first+(b.first-a.first)*t,a.second+(b.second-a.second)*t});}
    };
    auto curve=[&](P a,P b,P c,P d,int n){
      for(int i=1;i<=n;++i){const double t=double(i)/n,u=1.0-t;
        q.push_back({u*u*u*a.first+3*u*u*t*b.first+3*u*t*t*c.first+t*t*t*d.first,
                     u*u*u*a.second+3*u*u*t*b.second+3*u*t*t*c.second+t*t*t*d.second});}
    };
    // Lower return, short rounded rear nose, then the long upper diagonal.
    // The tip is deliberately OUTSIDE every legacy housing surface.
    const P base{z+3.0,18.7}, heel{z-29.,31.5}, noseLower{z-37.,36.0};
    const P noseUpper{z-37.,41.0}, shoulder{z-9.,joinY-2.4};
    q.push_back(base);
    line(base,heel,16);
    line(heel,noseLower,12);
    curve(noseLower,{z-40.5,37.9},{z-40.0,39.2},noseUpper,24);
    // Strong diagonal, not a vertical rear wall. Round the upper shoulder
    // into the existing deck, retaining its actual three-degree tangent.
    line(noseUpper,shoulder,48);
    curve(shoulder,{z-4.,joinY+1.2},{join-6.,joinY+6.*tan(a)},
          {join,joinY},48);
    line({join,joinY},{roof,roofY},80);
    return q;
  }
  // A rear overhang makes the full cheek concave. A fan from the lower
  // corner would draw triangles OUTSIDE the silhouette and hide the bevel.
  vector<array<size_t,3>> modernProfileTriangles(const vector<pair<double,double>>& p)const{
    vector<array<size_t,3>> result;
    vector<size_t> ids;
    for(size_t i=0;i<p.size();++i)ids.push_back(i);
    auto turn=[&](size_t a,size_t b,size_t c){
      return (p[b].first-p[a].first)*(p[c].second-p[a].second)
            -(p[b].second-p[a].second)*(p[c].first-p[a].first);
    };
    double area=0.0;
    for(size_t i=0;i<p.size();++i){const auto& a=p[i];const auto& b=p[(i+1)%p.size()];
      area+=a.first*b.second-b.first*a.second;}
    const double sign=area>=0.0?1.0:-1.0;
    while(ids.size()>3){
      bool found=false;
      for(size_t i=0;i<ids.size();++i){
        const size_t a=ids[(i+ids.size()-1)%ids.size()],b=ids[i],c=ids[(i+1)%ids.size()];
        const double t=turn(a,b,c)*sign;
        if(fabs(t)<1e-8){ids.erase(ids.begin()+i);found=true;break;}
        if(t<0.0)continue;
        bool inside=false;
        for(size_t j:ids){if(j==a||j==b||j==c)continue;
          if(turn(a,b,j)*sign>=-1e-8 && turn(b,c,j)*sign>=-1e-8 &&
             turn(c,a,j)*sign>=-1e-8){inside=true;break;}}
        if(inside)continue;
        result.push_back({a,b,c});ids.erase(ids.begin()+i);found=true;break;
      }
      if(!found)throw runtime_error("Modern rear profile triangulation failed");
    }
    if(ids.size()==3 && fabs(turn(ids[0],ids[1],ids[2]))>1e-8)
      result.push_back({ids[0],ids[1],ids[2]});
    return result;
  }

  void renderEndPanels(const Layout& l,const Part& p,double deck){
    const string& family=l.spec.chassisStyle;
    if(family=="modern-workstation"||family=="vintage-synth"||
       family=="stage-piano"||family=="elevated-controller"){
      const string panel=panelStyle(l.spec.panels);
      const auto surface=panel=="matching"?chassisStyle(l.spec):endPanelStyle(panel);
      const Vec3 tint=panel=="matching"?color(p.color):color(endPanelColor(panel));
      const double oldM=currentMetal,oldR=currentRoughness,oldS=currentSurface;
      currentMetal=surface.metal;currentRoughness=surface.rough;currentSurface=surface.kind;
      const double x=p.x,z=p.z,w=p.w,d=p.d;
      const double thick=family=="modern-workstation"?7.5:4.2;
      if(w>=90.0&&d>=130.0){
        const double back=z+3.5,front=z+d-3.5;
        double keyBack=1e100;
        for(const Part& q:l.parts)if(q.type=="white_key")keyBack=min(keyBack,q.z);
        const double pivot=keyBack<1e90?keyBack-10.0:z+d-10.0;
        const double endH=l.spec.keys?22.0:max(9.,deck*.52);
        vector<pair<double,double>> cross;
        if(family=="modern-workstation"){
          // MIDREATION_PHASE3B7_WORKSTATION_STAGE_V1
          // V2: lower cheek stays in place; the new rear section is exterior.
          const double a=3.0*PI/180.;
          cross={{z+15.5,1.0},{z+15.5,18.7}};
          const auto section=modernRearSection(z,pivot,deck);
          cross.insert(cross.end(),section.begin(),section.end());
          for(int i=1;i<=6;++i){
            const double zz=z+23.0+(pivot-(z+23.0))*i/6.;
            cross.push_back({zz,deck+max(0.,pivot-zz)*sin(a)+.20});
          }
          cross.push_back({min(front-35.,pivot+13.),max(endH+15.,deck*.79)});
          cross.push_back({front-23.,endH+9.});
          cross.push_back({front-13.,endH+5.});
          cross.push_back({front-6.,endH+1.});
          cross.push_back({front,endH-4.});
          cross.push_back({front,1.});
        }else if(family=="vintage-synth"){
          // Top of the actual CHEEK samples the identical curved roof rise.
          // The former tall 14-degree straight side wall is gone.
          cross={{back,1.},{back,deck+vintageRise(l)+2.2}};
          const double zr=vintageRearZ(l),zf=max(zr+1.0,pivot);
          for(int i=0;i<=24;++i){
            const double zz=zr+(zf-zr)*i/24.0;
            cross.push_back({zz,deck+vintageLiftAt(l,zz)+2.2});
          }
          cross.push_back({min(front-32.,pivot+12.),max(endH+14.,deck*.77)});
          cross.push_back({front-23.,endH+9.});
          cross.push_back({front-13.,endH+4.});
          cross.push_back({front-5.,endH});
          cross.push_back({front,endH-4.});
          cross.push_back({front,1.});
        }else if(family=="stage-piano"){
          // MIDREATION_STAGE_PIANO_CONVEX_EDGES_V3
          // Convex rear (not inverted). Same profile as the full-width shell.
          // MIDREATION_STAGE_PIANO_UPPER_FRONT_V7: the lower keybed cheek returns
          // to a NORMAL full-length profile. Only the actual upper shell rolls.
          const double rearR=11.0;
          const double stageRear=z+0.8;
          cross={{stageRear,1.0},{stageRear,deck-rearR}};
          for(int i=1;i<=32;++i){
            const double t=(PI*.5)*i/32.0;
            cross.push_back({stageRear+rearR*(1.0-cos(t)),
                             deck-rearR+rearR*sin(t)});
          }
          cross.push_back({z+d*.48,deck});
          cross.push_back({min(front-52.,pivot+10.),max(endH+13.,deck*.70)});
          cross.push_back({front-40.,endH+4.});
          cross.push_back({front-16.,endH+2.});
          cross.push_back({front,endH});
          cross.push_back({front,1.});
        }else{
          const double up=styleElevation(l);
          if(!l.spec.keys){
            cross={{back,1.},{back,deck+up+2.5},
                   {front,deck+up+2.5},{front,1.}};
          }else{
            cross={{back,1.},{back,deck+up+2.5},
                   {z+10.,deck+up+2.5},{pivot,deck+up+2.5},
                   {min(front,pivot+23.),deck*.54},
                   {front,endH},{front,1.}};
          }
        }
        auto extrude=[&](double px){
          auto at=[&](size_t i,double xx)->Vec3{
            return {xx,cross[i].second,cross[i].first};
          };
          if(modernRearProfile(l)){
            double area=0.;
            for(size_t i=0;i<cross.size();++i){
              const auto& a=cross[i];const auto& b=cross[(i+1)%cross.size()];
              area+=a.first*b.second-b.first*a.second;
            }
            for(const auto& t:modernProfileTriangles(cross)){
              const size_t a=t[0],b=area>0.?t[1]:t[2],c=area>0.?t[2]:t[1];
              tri(at(a,px),at(b,px),at(c,px),shade(tint,.93));
              tri(at(a,px+thick),at(c,px+thick),at(b,px+thick),tint);
            }
            for(size_t i=0;i<cross.size();++i){
              const size_t j=(i+1)%cross.size();
              for(int k=0;k<2;++k){
                const double a=px+thick*k/2.,b=px+thick*(k+1)/2.;
                quad(at(i,a),at(j,a),at(j,b),at(i,b),shade(tint,.96));
              }
            }
          }else{
            for(size_t i=1;i+1<cross.size();++i){
              tri(at(0,px),at(i,px),at(i+1,px),shade(tint,.93));
              tri(at(0,px+thick),at(i+1,px+thick),at(i,px+thick),tint);
            }
            for(size_t i=0;i<cross.size();++i){
              const size_t j=(i+1)%cross.size();
              quad(at(i,px),at(j,px),at(j,px+thick),at(i,px+thick),shade(tint,.80));
            }
          }
        };
        extrude(x+.55);extrude(x+w-thick-.55);
      }
      currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
      return;
    }
    // Classic: retain the original end panel geometry verbatim.
    const string style=panelStyle(l.spec.panels);
    if(style=="matching")return;
    const double x=p.x,z=p.z,w=p.w,d=p.d;
    const auto surface=endPanelStyle(style);
    const double oldM=currentMetal,oldR=currentRoughness,oldS=currentSurface;
    currentMetal=surface.metal;currentRoughness=surface.rough;currentSurface=surface.kind;
    const Vec3 tint=color(endPanelColor(style));
    const double panelWidth=5.0;
    for(double px:{x,x+w-panelWidth}){
      roundedPrism(px,1.0,z+3.5,panelWidth,deck-2.0,d-7.0,1.25,.72,tint);
    }
    currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
  }
  // MIDREATION_PRINTED_LABELS_V1
  // Silkscreen ink is a thin, planar triangle mesh. It follows the same
  // global tilt as the instrument and has no image/font runtime dependency.
  static double inkWidth(const string& t,double h){return t.empty()?0.:(6.*t.size()-1.)*h/7.;}
  void printInk(const string& t,double center,double y,double z,double h,bool rear,Vec3 tint){
    static const map<char,string> glyphs={
      {'A',"01110100011000111111100011000110001"},
      {'B',"11110100011000111110100011000111110"},
      {'C',"01111100001000010000100001000001111"},
      {'D',"11110100011000110001100011000111110"},
      {'E',"11111100001000011110100001000011111"},
      {'F',"11111100001000011110100001000010000"},
      {'G',"01111100001000010111100011000101111"},
      {'H',"10001100011000111111100011000110001"},
      {'I',"01110001000010000100001000010001110"},
      {'J',"00111000100001000010100101001001100"},
      {'K',"10001100101010011000101001001010001"},
      {'L',"10000100001000010000100001000011111"},
      {'M',"10001110111010110101100011000110001"},
      {'N',"10001110011010110011100011000110001"},
      {'O',"01110100011000110001100011000101110"},
      {'P',"11110100011000111110100001000010000"},
      {'Q',"01110100011000110001101011001001101"},
      {'R',"11110100011000111110101001001010001"},
      {'S',"01111100001000001110000010000111110"},
      {'T',"11111001000010000100001000010000100"},
      {'U',"10001100011000110001100011000101110"},
      {'V',"10001100011000110001100010101000100"},
      {'W',"10001100011000110101101011010101010"},
      {'X',"10001100010101000100010101000110001"},
      {'Y',"10001100010101000100001000010000100"},
      {'Z',"11111000010001000100010001000011111"},
      {'0',"01110100011001110101110011000101110"},
      {'1',"00100011000010000100001000010001110"},
      {'2',"01110100010000100010001000100011111"},
      {'3',"11110000010000101110000010000111110"},
      {'4',"00010001100101010010111110001000010"},
      {'5',"11111100001000011110000010000111110"},
      {'6',"01110100001000011110100011000101110"},
      {'7',"11111000010001000100010000100001000"},
      {'8',"01110100011000101110100011000101110"},
      {'9',"01110100011000101111000010000101110"},
      {'-',"00000000000000011111000000000000000"},
      {' ',"00000000000000000000000000000000000"},
    };
    const double om=currentMetal,orr=currentRoughness,os=currentSurface;
    currentMetal=0.;currentRoughness=.84;currentSurface=0.;
    const double unit=h/7.,width=inkWidth(t,h);
    // Rear face is viewed from negative Z, so reverse the X basis there.
    auto at=[&](double u,double v){return rear?Vec3{center+width*.5-u,y+h-v,z}:Vec3{center-width*.5+u,y,z+v};};
    for(size_t i=0;i<t.size();++i){
      auto g=glyphs.find(t[i]);if(g==glyphs.end())continue;
      for(int r=0;r<7;++r)for(int c=0;c<5;){
        if(g->second[r*5+c]!='1'){++c;continue;}
        int end=c+1;while(end<5&&g->second[r*5+end]=='1')++end;
        double a=(i*6+c)*unit,b=(i*6+end)*unit,v=r*unit;
        quad(at(a,v),at(a,v+unit),at(b,v+unit),at(b,v),tint);
        c=end;
      }
    }
    currentMetal=om;currentRoughness=orr;currentSurface=os;
  }
  Vec3 markingColor(Vec3 c){
    return .2126*c.x+.7152*c.y+.0722*c.z>.55?Vec3{.065,.075,.09}:Vec3{.94,.95,.93};
  }
  void renderPrintedLabels(const Layout& l,const Part& body,double deck){
    if(!l.spec.printLabels)return;
    const double x=body.x,z=body.z,w=body.w,d=body.d;
    const Vec3 ink=markingColor(color(body.color));
    // Only place ink on the flat rear control platform (or desktop deck).
    // Avoid the curved edges, keybed, wheel pod, screws and existing vents.
    double front=z+d-12.;
    if(l.spec.keys){
      double keyBack=1e100;
      for(const Part& p:l.parts)if(p.type=="white_key")keyBack=min(keyBack,p.z);
      front=keyBack-13.;
    }
    const double margin=max(16.,l.spec.caseRadius+5.);
    const double left=x+margin,right=x+w-margin,back=z+17.;
    vector<Rect> occupied;
    for(const Part& p:l.parts)if(p.type!="body")occupied.push_back({p.x,p.z,p.w,p.d});
    auto fits=[&](double a,double b,double ww,double dd){
      if(a<left||a+ww>right||b<back||b+dd>front)return false;
      for(const Rect& r:occupied)if(a<r.x+r.w+1.4&&a+ww>r.x-1.4&&b<r.z+r.d+1.4&&b+dd>r.z-1.4)return false;
      return true;
    };
    auto put=[&](const string& label,double cx,double zz,double h){
      double ww=inkWidth(label,h),a=cx-ww*.5;
      if(!fits(a,zz,ww,h))return false;
      printInk(label,cx,deck+.035,zz,h,false,ink);
      occupied.push_back({a,zz,ww,h});return true;
    };
    // MIDREATION_LOGO_PLACEMENT_V2: constrain explicit choices to their
    // selected deck region. Never silently move a logo to the opposite side.
    if(l.spec.brand!="NONE"){
      bool done=false;
      const string& position=l.spec.brandPosition;
      if(position=="auto"){
        for(double h:{5.,4.,3.}){
          double ww=inkWidth(l.spec.brand,h);
          for(double zz:{front-h-1.,back+1.}){
            for(double cx:{left+ww*.5+1.,x+w*.5,right-ww*.5-1.})
              if(!done&&put(l.spec.brand,cx,zz,h))done=true;
          }
          for(double zz=back;!done&&zz+h<=front;zz+=4.)
            for(double cx=left+ww*.5;!done&&cx+ww*.5<=right;cx+=4.)
              done=put(l.spec.brand,cx,zz,h);
          if(done)break;
        }
      }else if(right>left&&front>back){
        const double third=(right-left)/3.,half=(front-back)*.5;
        const int col=position.find("left")!=string::npos?0:
                      position.find("right")!=string::npos?2:1;
        const bool nearFront=position.find("front-")==0;
        const double a=left+third*col,b=a+third;
        const double low=nearFront?back+half:back,high=nearFront?front:back+half;
        // Prefer the corresponding edge and alignment, then search nearest
        // free locations in that region only. Reduce font size if needed.
        for(double h:{5.,4.,3.,2.5,2.}){
          const double ww=inkWidth(l.spec.brand,h);
          if(ww>b-a||h>high-low)continue;
          const double xmin=a+ww*.5,xmax=b-ww*.5;
          const double preferredX=col==0?xmin:col==2?xmax:(xmin+xmax)*.5;
          const double preferredZ=nearFront?high-h:low;
          if(put(l.spec.brand,preferredX,preferredZ,h)){done=true;break;}
          vector<double> xx{preferredX,xmin,xmax},zz{preferredZ,low,high-h};
          // Candidates at collision boundaries are sufficient for the
          // axis-aligned occupied rectangles, and avoid a dense grid scan.
          for(const Rect& r:occupied){
            for(double q:{r.x-1.41-ww*.5,r.x+r.w+1.41+ww*.5})
              if(q>=xmin&&q<=xmax)xx.push_back(q);
            for(double q:{r.z-1.41-h,r.z+r.d+1.41})
              if(q>=low&&q<=high-h)zz.push_back(q);
          }
          sort(xx.begin(),xx.end());xx.erase(unique(xx.begin(),xx.end()),xx.end());
          sort(zz.begin(),zz.end());zz.erase(unique(zz.begin(),zz.end()),zz.end());
          double best=1e100,bx=0.,bz=0.;
          for(double cz:zz)for(double cx:xx){
            if(!fits(cx-ww*.5,cz,ww,h))continue;
            const double score=(cx-preferredX)*(cx-preferredX)+(cz-preferredZ)*(cz-preferredZ);
            if(score<best){best=score;bx=cx;bz=cz;}
          }
          if(best<1e99){done=put(l.spec.brand,bx,bz,h);if(done)break;}
        }
      }
    }
    // Stable per-family identifiers follow the actual generated parts, not
    // hardcoded counts or presets. Fallback locations avoid adjacent banks.
    const map<string,string> prefix={{"knob","K"},{"fader","F"},{"pad","P"},{"button","B"},{"clicky","M"},{"switch","S"},{"display","D"},{"xypad","XY"},{"led","L"},{"footswitch","FS"},{"joystick","J"},{"ribbon","R"},{"port","IO"}};
    map<string,int> counts;
    for(const Part& p:l.parts){
      auto it=prefix.find(p.type);if(it==prefix.end())continue;
      const string label=it->second+to_string(++counts[p.type]);
      // Every pad is labeled on its own flat silicone playing surface.
      // This mirrors the height of premiumControl's rounded pad body.
      if(p.type=="pad"){
        const double m=min(p.w,p.d),scale=min(m/20.,1.8);
        const double top=deck+.85*scale+max(2.5*scale,p.h);
        const double h=min({3.4,m*.20,p.w*.55*7./(6.*label.size()-1.)});
        printInk(label,p.x+p.w*.5,top+.035,p.z+(p.d-h)*.5,h,false,
                 markingColor(shade(color(p.color),.93)));
        continue; // Never fall back to side or chassis labels for pads.
      }
      bool done=false;
      for(double h:{2.8,2.2,1.8}){
        double cx=p.x+p.w*.5,ww=inkWidth(label,h);
        for(double zz:{p.z+p.d+1.7,p.z-h-1.7})if(!done)done=put(label,cx,zz,h);
        if(!done)done=put(label,p.x-1.7-ww*.5,p.z+(p.d-h)*.5,h);
        if(!done)done=put(label,p.x+p.w+1.7+ww*.5,p.z+(p.d-h)*.5,h);
        if(done)break;
      }
    }
  }

  // MIDREATION_MANUFACTURING_DETAILS_V4
  // Visual rear I/O: vertically centered on the keyboard enclosure,
  // single USB-C on desktop boards, existing five-port foot-controller bank.
  void rearRing(double cx,double cy,double z,double inner,double outer,Vec3 tint,int n=32){
    if(inner<0.||outer<=inner)return;
    auto at=[&](double a,double r){return Vec3{cx+cos(a)*r,cy+sin(a)*r,z};};
    for(int i=0;i<n;++i){
      double a=2*PI*i/n,b=2*PI*(i+1)/n;
      quad(at(a,outer),at(a,inner),at(b,inner),at(b,outer),tint);
    }
  }
  void rearCylinder(double cx,double cy,double z,double radius,double depth,Vec3 tint,int n=24){
    auto at=[&](double a,double zz){return Vec3{cx+cos(a)*radius,cy+sin(a)*radius,zz};};
    for(int i=0;i<n;++i){double a=2*PI*i/n,b=2*PI*(i+1)/n;
      tri({cx,cy,z},at(b,z),at(a,z),tint);
      quad(at(a,z),at(b,z),at(b,z+depth),at(a,z+depth),shade(tint,.78));
    }
  }
  struct RearOpening {double x,y,w,h;};
  void rearFrame(double x,double y,double z,double w,double h,double depth,
                 const vector<RearOpening>& holes,Vec3 tint){
    vector<double> xs{x,x+w},ys{y,y+h};
    for(const auto& a:holes){xs.push_back(a.x);xs.push_back(a.x+a.w);ys.push_back(a.y);ys.push_back(a.y+a.h);}
    auto uniqueSort=[](vector<double>& v){sort(v.begin(),v.end());v.erase(unique(v.begin(),v.end()),v.end());};
    uniqueSort(xs);uniqueSort(ys);
    for(size_t i=0;i+1<xs.size();++i)for(size_t j=0;j+1<ys.size();++j){
      double a=xs[i],b=xs[i+1],c=ys[j],e=ys[j+1],mx=(a+b)*.5,my=(c+e)*.5;
      if(a<x||b>x+w||c<y||e>y+h||b-a<1e-7||e-c<1e-7)continue;
      bool hole=false;
      for(const auto& p:holes)if(mx>p.x&&mx<p.x+p.w&&my>p.y&&my<p.y+p.h){hole=true;break;}
      if(!hole)cube(a,c,z,b-a,e-c,depth,tint);
    }
  }
  void renderRearAssembly(const Layout& l,const Part& p,bool isolated=false){
    if(l.spec.rearIO=="none")return;
    const bool desktop=!l.spec.keys && l.spec.kind.find("foot")==string::npos;
    const bool keyboard=l.spec.keys>0;
    const double x=p.x,z=p.z,w=p.w;
    const double oldM=currentMetal,oldR=currentRoughness,oldS=currentSurface;
    const double center=x+w*.5,edge=max(5.,l.spec.caseRadius);
    const double deck=keyboard?CONTROL_DECK_HEIGHT:DECK_HEIGHT;
    const double plateW=desktop?54.:min(154.,w-2*edge-4.);
    const double pitch=desktop?0.:min(27.,(plateW-46.)/4.);
    const double cy=keyboard?deck*.5:(desktop?deck*.5:9.15);
    const double h=desktop?8.2:15.3;
    const double y=cy-h*.5;
    const double left=center-plateW*.5,right=center+plateW*.5;
    const double face=z+.35,back=z+2.65;
    const Vec3 paint=color(p.color),plate=shade(color("slate"),.43),dark=shade(color("black"),.40),steel=shade(color("silver"),.72);

    currentSurface=0.;currentMetal=.08;currentRoughness=.82;
    cube(left,y,back,plateW,h,.65,dark);
    currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
    // Rebuild the inset rear wall above and below the service panel, so
    // moving the aperture does not leave a gap in the lower enclosure.
    const double wallBottom=1.5,wallTop=keyboard?
        (l.spec.chassisStyle=="stage-piano"?deck-11.0:deck-1.5):deck-3.9; // MIDREATION_STAGE_PIANO_CONVEX_EDGES_V3
    const double wallLeft=x+edge,wallRight=x+w-edge;
    auto wall=[&](double ax,double ay,double aw,double ah){
      if(aw>1e-6&&ah>1e-6)cube(ax,ay,face,aw,ah,3.0-.35,shade(paint,.82));
    };
    if(!isolated){
    wall(wallLeft,wallBottom,wallRight-wallLeft,y-wallBottom);
    wall(wallLeft,y+h,wallRight-wallLeft,wallTop-y-h);
    wall(wallLeft,y,left-wallLeft-.65,h);
    wall(right+.65,y,wallRight-right-.65,h);
    }

    currentSurface=0.;currentMetal=.46;currentRoughness=.46;
    vector<RearOpening> holes;
    if(desktop){
      holes.push_back({center-4.7,cy-2.1,9.4,4.2});
    }else{
      const double usbBX=center-2*pitch;
      const double midiInX=center-pitch;
      const double midiOutX=center;
      const double sustainX=center+pitch;
      const double powerX=center+2*pitch;
      holes.push_back({usbBX-6.4,cy-5.4,12.8,10.8});
      holes.push_back({midiInX-6.65,cy-6.65,13.3,13.3});
      holes.push_back({midiOutX-6.65,cy-6.65,13.3,13.3});
      holes.push_back({sustainX-4.7,cy-4.7,9.4,9.4});
      holes.push_back({powerX-4.7,cy-4.7,9.4,9.4});
    }
    holes.push_back({left+3.,cy-2.1,4.2,4.2});
    holes.push_back({right-7.2,cy-2.1,4.2,4.2});
    rearFrame(left,y,face,plateW,h,back-face,holes,plate);

    if(desktop){
      currentMetal=.76;currentRoughness=.27;
      cube(center-4.7,cy-2.1,face+.10,9.4,.52,1.0,steel);
      cube(center-4.7,cy+1.58,face+.10,9.4,.52,1.0,steel);
      cube(center-4.7,cy-1.58,face+.10,.45,3.16,1.0,steel);
      cube(center+4.25,cy-1.58,face+.10,.45,3.16,1.0,steel);
      currentMetal=0.;currentRoughness=.69;
      cube(center-3.1,cy-.43,z+1.72,6.2,.86,.78,shade(color("black"),1.55));
    }else{
      const double usbBX=center-2*pitch;
      const double midiInX=center-pitch;
      const double midiOutX=center;
      const double sustainX=center+pitch;
      const double powerX=center+2*pitch;
      currentMetal=.78;currentRoughness=.29;
      cube(usbBX-6.4,cy-5.4,face+.10,12.8,.65,1.1,steel);
      cube(usbBX-6.4,cy+4.75,face+.10,12.8,.65,1.1,steel);
      cube(usbBX-6.4,cy-4.75,face+.10,.65,9.5,1.1,steel);
      cube(usbBX+5.75,cy-4.75,face+.10,.65,9.5,1.1,steel);
      currentMetal=0.;currentRoughness=.68;
      cube(usbBX-3.75,cy-1.15,z+1.75,7.5,2.3,.75,shade(color("black"),1.55));
      currentMetal=.78;currentRoughness=.31;
      for(double dx:{-2.7,-.9,.9,2.7})cube(usbBX+dx-.22,cy+1.14,z+1.8,.44,.13,.55,steel);

      for(double cx:{midiInX,midiOutX}){
        currentMetal=.70;currentRoughness=.32;
        rearRing(cx,cy,face+.12,5.25,6.5,steel);
        currentMetal=0.;currentRoughness=.80;
        rearCylinder(cx,cy,z+2.32,5.20,.25,dark,32);
        currentMetal=.75;currentRoughness=.32;
        for(int i=0;i<5;++i){double a=PI*.15+i*PI*.85/4.;
          rearCylinder(cx+3.15*cos(a),cy+3.15*sin(a),z+1.85,.43,.48,steel,12);
        }
        currentMetal=0.;currentRoughness=.68;
        cube(cx-.6,cy-5.0,z+1.55,1.2,1.0,.85,shade(color("black"),1.25));
      }

      currentMetal=.83;currentRoughness=.25;
      rearRing(sustainX,cy,face+.12,3.05,4.55,steel,36);
      currentMetal=0.;currentRoughness=.75;
      rearRing(powerX,cy,face+.12,3.25,4.55,shade(color("black"),1.45),36);
      currentMetal=.78;currentRoughness=.27;
      rearRing(powerX,cy,z+1.0,2.45,3.1,steel,28);
      rearCylinder(powerX,cy,z+1.05,.85,1.4,steel,20);
    }

    currentMetal=.80;currentRoughness=.36;
    for(double cx:{left+5.1,right-5.1}){
      rearRing(cx,cy,z+1.02,1.65,2.03,steel,24);
      auto cap=[&](double start,double stop){
        const double r=1.65,zz=z+1.16;
        Vec3 pivot{cx,cy+(start>PI?-.20:.20),zz};
        for(int j=0;j<12;++j){double a=start+(stop-start)*j/12.,b=start+(stop-start)*(j+1)/12.;
          tri(pivot,{cx+r*cos(b),cy+r*sin(b),zz},{cx+r*cos(a),cy+r*sin(a),zz},steel);
        }
      };
      cap(.13,PI-.13);cap(PI+.13,2*PI-.13);
    }
    // Port labels on the solid surround ABOVE the service plate, not on
    // the sockets, and oriented for a person looking at the rear wall.
    if(l.spec.printLabels && !isolated){
      const Vec3 ink=markingColor(paint);
      const double textY=y+h+(desktop?1.8:3.2),inkZ=face-.035;
      if(desktop)printInk("USB-C",center,textY,inkZ,2.8,true,ink);
      else{
        const vector<string> names={"USB-B","MIDI IN","MIDI OUT","SUSTAIN","DC IN"};
        const double size=min(2.8,(pitch-2.)*7./47.);
        for(int i=0;i<5;++i)printInk(names[i],center+(i-2)*pitch,textY,inkZ,size,true,ink);
      }
    }
    currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
  }
  // MIDREATION_STAGE_PIANO_VERTICAL_FRONT_V8
  // An actual Y/Z round-over. The top bends DOWN into the front wall.
  // X never changes with the curve, so it cannot accidentally turn the
  // left-side wall into the front or shrink a wheel-pod corner in plan view.
  void stagePianoTopFrontRoll(double x,double y,double z,double w,double h,
                             double d,double desiredR,Vec3 paint){
    if(w<=0.0||h<=0.0||d<=0.0)return;
    const double r=max(0.0,min({desiredR,d*.82,h-1.2}));
    if(r<.8){cube(x,y,z,w,h,d,paint);return;}
    const double tangent=z+d-r,shoulder=y+h-r;
    const Vec3 top=shade(paint,1.035),wall=shade(paint,.78);
    // The flat portion retains the original mounting plane.
    if(tangent-z>.5)
      roundedPrism(x,y,z,w,h,tangent-z,1.2,.30,paint);
    // A CLOSED structural core beneath the curved top, not a hollow surface.
    cube(x,y,tangent,w,h-r,r,wall);
    for(int i=0;i<48;++i){
      const double a=(PI*.5)*i/48.0,b=(PI*.5)*(i+1)/48.0;
      auto at=[&](double t,double xx)->Vec3{
        return {xx,shoulder+r*cos(t),tangent+r*sin(t)};
      };
      const Vec3 al=at(a,x),ar=at(a,x+w),bl=at(b,x),br=at(b,x+w);
      quad(al,ar,br,bl,top);
      // Side faces are sealed all the way down to the structural core.
      quad({x,shoulder,al.z},al,bl,{x,shoulder,bl.z},wall);
      quad({x+w,shoulder,al.z},{x+w,shoulder,bl.z},br,ar,wall);
    }
  }

  // MIDREATION_STAGE_PIANO_RIGHT_CHEEK_V9
  // The keybed end cheek remains full height where it supports the rear
  // control housing, then drops smoothly into the lower case before the
  // curved Stage Piano front nose. This stops the narrow upright tab from
  // piercing the roll-over. The rear Stage shell and wheel apertures stay put.
  void stagePianoTaperKeybedCheek(double x,double y,double z,double w,
                                 double h,double d,Vec3 paint){
    if(w<=0.0||h<=0.0||d<=0.0)return;
    const double nose=min(d*.40,52.0);
    const double straight=d-nose;
    if(straight>0.1)
      roundedPrism(x,y,z,w,h,straight,2.0,1.0,paint);
    const double tipHeight=min(2.5,max(1.0,h*.12));
    const int divisions=32;
    auto topY=[&](double t)->double{
      // Cosine ease removes the sudden step of a rectangular end cap.
      return y+tipHeight+(h-tipHeight)*.5*(1.0+cos(PI*t));
    };
    for(int i=0;i<divisions;++i){
      const double t0=double(i)/divisions,t1=double(i+1)/divisions;
      const double z0=z+straight+nose*t0,z1=z+straight+nose*t1;
      const double a=topY(t0),b=topY(t1);
      quad({x,a,z0},{x+w,a,z0},{x+w,b,z1},{x,b,z1},shade(paint,1.03));
      quad({x,y,z0},{x,a,z0},{x,b,z1},{x,y,z1},shade(paint,.85));
      quad({x+w,y,z0},{x+w,y,z1},{x+w,b,z1},{x+w,a,z0},shade(paint,.76));
    }
    // Close the short forward tip at the low keybed-tray height.
    quad({x,y,z+d},{x+w,y,z+d},
         {x+w,y+tipHeight,z+d},{x,y+tipHeight,z+d},shade(paint,.78));
  }

  // MIDREATION_MODERN_REAR_INPUTS_V1
  // Right when viewed from the rear (negative Z) is the low-X end.
  // Keep the entire cavity BELOW the approved V2 overhang (Y=18.7+).
  bool modernRearInputs(const Layout& l)const{
    return modernRearProfile(l) && l.spec.rearIO=="standard";
  }
  struct ModernInputRecess {double left,right,bottom,top,face,cutEnd;};
  ModernInputRecess modernInputRecess(const Layout& l,const Part& p)const{
    const double margin=max(25.0,l.spec.caseRadius+9.0);
    const double width=min(154.0,p.w-2.0*margin);
    return {p.x+margin,p.x+margin+width,1.70,17.00,p.z+5.15,p.z+8.50};
  }
  // Subtract a rectangular recess from ONLY the new lower-shell triangles.
  // Each triangle is partitioned by the five planes: keep all outside pieces,
  // discard the intersection. This removes the old rear wall AND the V2
  // shallow closing strip, rather than hiding ports behind opaque geometry.
  // Untouched triangles retain exactly their original vertices and materials.
  void cutModernInputRecess(size_t first,const Layout& l,const Part& p){
    if(!modernRearInputs(l)||first>=vertices.size())return;
    const auto r=modernInputRecess(l,p);
    if(r.right-r.left<60.0)return;
    vector<Vertex> original(vertices.begin()+first,vertices.end());
    vertices.resize(first);faceCount-=int(original.size()/3);
    auto dist=[&](const Vertex& v,int k)->double{
      switch(k){
        case 0:return v.p.x-r.left;
        case 1:return r.right-v.p.x;
        case 2:return v.p.y-r.bottom;
        case 3:return r.top-v.p.y;
        default:return r.cutEnd-v.p.z;
      }
    };
    auto interpolate=[](const Vertex& a,const Vertex& b,double t){
      Vertex v=a;
      v.p={a.p.x+(b.p.x-a.p.x)*t,a.p.y+(b.p.y-a.p.y)*t,a.p.z+(b.p.z-a.p.z)*t};
      return v;
    };
    auto emit=[&](const vector<Vertex>& poly){
      for(size_t i=1;i+1<poly.size();++i){
        const Vec3 a=poly[0].p,b=poly[i].p,c=poly[i+1].p;
        const Vec3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
        const Vec3 n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        if(n.x*n.x+n.y*n.y+n.z*n.z<1e-18)continue;
        vertices.push_back(poly[0]);vertices.push_back(poly[i]);vertices.push_back(poly[i+1]);++faceCount;
      }
    };
    for(size_t i=0;i+2<original.size();i+=3){
      vector<Vertex> inside{original[i],original[i+1],original[i+2]};
      bool untouched=false;
      for(int k=0;k<5;++k){
        if(dist(inside[0],k)<=0.0 && dist(inside[1],k)<=0.0 && dist(inside[2],k)<=0.0){
          untouched=true;break;
        }
      }
      if(untouched){
        vertices.insert(vertices.end(),inside.begin(),inside.end());++faceCount;continue;
      }
      for(int k=0;k<5&&!inside.empty();++k){
        vector<Vertex> keep,discard;
        Vertex a=inside.back();double da=dist(a,k);
        for(const Vertex& b:inside){
          const double db=dist(b,k);
          if((da>=0.0)!=(db>=0.0)){
            const Vertex q=interpolate(a,b,da/(da-db));
            keep.push_back(q);discard.push_back(q);
          }
          if(db>=0.0)keep.push_back(b);else discard.push_back(b);
          a=b;da=db;
        }
        emit(discard);inside.swap(keep);
      }
      // Remaining polygon is inside the recess: intentionally not emitted.
    }
  }
  void renderModernRearInputs(const Layout& l,const Part& p){
    if(!modernRearInputs(l))return;
    const auto r=modernInputRecess(l,p);
    const double width=r.right-r.left,center=(r.left+r.right)*.5,cy=(r.bottom+r.top)*.5;
    if(width<60.0)return;
    const double oldM=currentMetal,oldR=currentRoughness,oldS=currentSurface;
    const Vec3 paint=color(p.color),lining=shade(paint,.66);
    currentSurface=0.;currentMetal=.12;currentRoughness=.55;
    // Four reveal walls join the existing lower rear surface to the recessed
    // service plate. No projection into the approved upper shell.
    const double z=p.z,f=r.face;
    quad({r.left,r.bottom,z},{r.left,r.bottom,f},{r.left,r.top,f},{r.left,r.top,z},lining);
    quad({r.right,r.bottom,z},{r.right,r.top,z},{r.right,r.top,f},{r.right,r.bottom,f},lining);
    quad({r.left,r.bottom,z},{r.right,r.bottom,z},{r.right,r.bottom,f},{r.left,r.bottom,f},shade(lining,.87));
    quad({r.left,r.top,z},{r.left,r.top,f},{r.right,r.top,f},{r.right,r.top,z},shade(lining,.80));
    // Reuse the established five-port geometry at its original size. A
    // synthetic body is only a coordinate carrier for the isolated panel;
    // it never enters Layout or changes any Part dimensions.
    Part bank=p;
    const double edge=max(5.0,l.spec.caseRadius);
    bank.w=width+2.0*edge+4.0;
    bank.x=center-bank.w*.5;
    bank.z=f-.35;
    const size_t start=vertices.size();
    renderRearAssembly(l,bank,true);
    for(size_t i=start;i<vertices.size();++i)vertices[i].p.y+=cy-CONTROL_DECK_HEIGHT*.5;
    // The 18.7-mm lower shell has little vertical room. Small labels fit
    // in the solid top margin of the existing panel, not over its holes.
    if(l.spec.printLabels){
      const double pitch=min(27.,(width-46.)/4.);
      const vector<string> names={"USB-B","MIDI IN","MIDI OUT","SUSTAIN","DC IN"};
      const Vec3 ink=markingColor(shade(color("slate"),.43));
      for(int i=0;i<5;++i)printInk(names[i],center+(i-2)*pitch,16.06,f-.035,.78,true,ink);
    }
    currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
  }

  void renderChassis(const Layout &l,const Part &p,Vec3 c,double deck){
    const double x=p.x,z=p.z,w=p.w,d=p.d;
    const Vec3 side=shade(c,.71);
    const double shellInset=panelStyle(l.spec.panels)=="matching"?0.:.85;
    const double rearInset=l.spec.rearIO=="none"?0.:3.0;
    if(!l.spec.keys){
      // Standard desktop/foot controller: a single full-size top deck. Its
      // outer shell always rises to the same mounting height as the controls.
      roundedPrism(x+shellInset,0,z+rearInset,w-2*shellInset,max(4.,deck-3.9),d-rearInset,l.spec.caseRadius,3.8,shade(c,.77));
      roundedPrism(x+1.8,deck-5.6,z+1.8,w-3.6,5.6,d-3.6,10.0,1.35,shade(c,1.12));
      roundedPrism(x+1.8,3.8,z+14,5.5,max(5.,deck-10.7),d-28,2.4,1.0,side);
      roundedPrism(x+w-7.3,3.8,z+14,5.5,max(5.,deck-10.7),d-28,2.4,1.0,side);
      roundedPrism(x+7,5.1,z+d-5.3,w-14,max(5.,deck-16.4),3.2,1.2,.85,shade(c,.57));
      roundedPrism(x+9,deck-6.8,z+d-4.8,w-18,.75,2.2,.9,.18,shade(color("black"),.82));
      for(double px:{x+9,x+w-9})for(double pz:{z+10,z+d-10}){
        cylinder(px,deck,pz,1.8,.35,color("steel"),16);
        cube(px-1,deck+.36,pz-.20,2,.16,.4,color("dark"));
      }
      for(int i=0;i<7&&w>300;i++){
        double px=x+w*.39+i*8.5;
        roundedPrism(px,deck+.05,z+5,4.2,.17,12,1,.08,shade(c,.48));
      }
    }else{
      // Locate the actual generated keybed, rather than hardcoding 61/88 keys.
      double keyLeft=1e100,keyRight=-1e100,keyBack=1e100,keyFront=-1e100;
      for(const Part &k:l.parts)if(k.type=="white_key"){
        keyLeft=min(keyLeft,k.x);keyRight=max(keyRight,k.x+k.w);
        keyBack=min(keyBack,k.z);keyFront=max(keyFront,k.z+k.d);
      }
      if(keyLeft>=keyRight)return;
      const double keyW=keyRight-keyLeft,keyD=keyFront-keyBack;
      // MIDREATION_PHASE3_EDIT5_KEYBED_CLEARANCE_V1
      // Preserve a real visual/mechanical clearance; never move or resize keys.
      // Include terminal black notes for nonstandard key counts.
      const double keySideClearance=2.0;
      double keyEdgeLeft=keyLeft,keyEdgeRight=keyRight;
      for(const Part& k:l.parts)if(k.type=="black_key"){
        keyEdgeLeft=min(keyEdgeLeft,k.x);
        keyEdgeRight=max(keyEdgeRight,k.x+k.w);
      }
      const double leftCheekInner=keyEdgeLeft-keySideClearance;
      const double rightCheekInner=keyEdgeRight+keySideClearance;
      // Keep the established exterior edge and widen only towards the keys.
      // For an unusual terminal black note, retain structural cheek thickness.
      const double leftCheekOuter=min(keyLeft-9.5,leftCheekInner-6.2);
      const double rightCheekOuter=max(keyRight+9.5,rightCheekInner+6.2);
      const double lowShellTop=18.7;
      // Lower case is continuous, but does not fill the height below the rear
      // control panel. The keys are mounted a few millimeters above a dark tray.
      // MIDREATION_STAGE_PIANO_CONVEX_EDGES_V3
      // MIDREATION_STAGE_PIANO_UPPER_FRONT_V7: restore the original lower outer shell.
      const size_t lowerInputStart=vertices.size();
      roundedPrism(x+shellInset,0,z+rearInset,w-2*shellInset,
                     lowShellTop,d-rearInset,l.spec.caseRadius,2.6,
                     shade(c,.74));
      cutModernInputRecess(lowerInputStart,l,p);

      const double trayM=currentMetal,trayR=currentRoughness,trayS=currentSurface;
      currentMetal=0.;currentRoughness=.90;currentSurface=5.;
      roundedPrism(keyLeft-4.5,lowShellTop-1.1,keyBack-3.6,
                   keyW+9.0,keyboardTrayHeight(l.spec.keyAction)-lowShellTop+1.1,keyD+5.5,
                   2.8,.65,shade(color("black"),.80));
      currentMetal=trayM;currentRoughness=trayR;currentSurface=trayS;
      // Upper control platform: only occupies space *behind* the keys. Its
      // upper surface and all encoders/faders share CONTROL_DECK_HEIGHT.
      // MIDREATION_PHASE3_CLOSED_HINGE_V3: the moving-panel base stops
      // at the hinge line rather than projecting into the keybed.
      const double panelFront=(l.spec.synthPanel=="hinged")?keyBack-11.0:keyBack-7.0;
      // Leave the same rear cavity behind the raised connector bank as
      // behind the lower shell, without moving the front edge of the deck.
      const double rearPanelStart=z+max(1.8,rearInset);
      const double panelDepth=panelFront-rearPanelStart;
      // MIDREATION_STAGE_PIANO_CLOSED_EDGES_V2
      // MIDREATION_STAGE_PIANO_MOUNTING_SIDES_V4: flat mounting platform begins BEFORE any control; no rear overhang.
      const double stageRearRoll=l.spec.chassisStyle=="stage-piano"?8.0:0.0;
      // MIDREATION_STAGE_PIANO_JOIN_NOSE_V6: extend the structural panel to the KEYBED, not short of it.
    const double stageEdgeRoom=0.0;
      // Modern V2: retreat the old square rear edge to the new shoulder.
      // Leave the rest of the original deck and every wheel well intact.
      const bool rearV2=modernRearProfile(l);
      const double modernRoll=rearV2?max(0.0,z+8.0-rearPanelStart):0.0;
      if(rearV2 && rearInset>0.0){
        const size_t rearInputStripStart=vertices.size();
        roundedPrism(x+shellInset,0,z,w-2*shellInset,lowShellTop,
                     rearInset+1.0,1.0,.20,shade(c,.74));
        cutModernInputRecess(rearInputStripStart,l,p);
      }
      if(panelDepth>2.0){
        roundedPrism(x+1.8,lowShellTop-1.1,rearPanelStart+stageRearRoll+modernRoll,w-3.6,
                     deck-(lowShellTop-1.1),max(1.0,panelDepth-stageRearRoll-stageEdgeRoom-modernRoll),
                     10.0,2.0,shade(c,1.10));
        roundedPrism(x+3.8,deck-.9,z+3.8+stageRearRoll+modernRoll,w-7.6,.9,max(1.0,panelFront-(z+1.8)-3.2-stageRearRoll-stageEdgeRoom-modernRoll),
                     8.5,.27,shade(c,1.07));
      }
      // MIDREATION_STAGE_PIANO_MOUNTING_SIDES_V4: flat mounting land.
      // The bevel retreats at the rear; this flat structural skin supports
      // the rear control row and all printed ink at the actual 58-mm plane.
      // The 9.5-mm side setbacks preserve the exposed exterior curves.
      if(l.spec.chassisStyle=="stage-piano"){
        const double landRear=z+11.8;
        const double landFront=panelFront-2.5;
        if(landFront>landRear+1.0&&w>25.0)
          cube(x+9.5,deck-1.4,landRear,w-19.0,1.4,
               landFront-landRear,shade(c,1.12));
      }
      // MIDREATION_FLUSH_WHEEL_POD_V3
      // Flush left-hand side housing: same 45-mm mounting plane as rear controls.
      // Always present, including on keyboards with pitch=0 and mod=0.
      // Aperture geometry is generated from the actual procedural wheel parts.
      {
        const double podX=x+1.8;
        const double podRight=leftCheekInner;  // joins raised inner keybed cheek
        // Stage: the ORIGINAL square wheel-pod front may not mask the curved stage edge.
        const double podStart=max(z+1.8,panelFront-5.5);
        // Stage wheel housing stops at the start of the lower exterior nose.
        const double podEnd=min(z+d-4.5,keyFront+6.0);
        const double lowerY=lowShellTop-1.1;
        const double recessY=deck-16.0; // true well floor below the wheel arc
        if(podRight-podX>14.0 && podEnd-podStart>14.0){
          // Structural core and enclosed exterior (no exposed void beneath).
          roundedPrism(podX,lowerY,podStart,
                       podRight-podX,recessY-lowerY,podEnd-podStart,
                       3.4,1.15,shade(c,.98));

          vector<Rect> wells;
          for(const Part &wheel:l.parts)if(wheel.type=="wheel"&&wheelStrip(l.spec)){
            // Wheel opening is narrower than its mounting area so each wheel
            // has a solid surround rather than a disconnected shallow shelf.
            const double slotW=wheelSlotWidth(l.spec);
            const double xa=max(podX+2.2,wheel.x+wheel.w*.5-slotW*.5);
            const double xb=min(podRight-2.2,wheel.x+wheel.w*.5+slotW*.5);
            const double za=max(podStart+2.0,wheel.z+wheel.d*.5-WHEEL_SLOT_DEPTH*.5);
            const double zb=min(podEnd-2.0,wheel.z+wheel.d*.5+WHEEL_SLOT_DEPTH*.5);
            if(xb-xa>0.0 && zb-za>0.0)wells.push_back({xa,za,xb-xa,zb-za});
          }

          // Partition a planar deck along hole edges; skip cells inside wells.
          // No CSG library is required and the top is exactly deck-high.
                    // MIDREATION_STAGE_PIANO_UPPER_FRONT_V7: curve the existing left wheel-pod top, not
          // a second decorative shell; the lower structural core stays intact.
          // MIDREATION_STAGE_PIANO_VERTICAL_FRONT_V8: protect the existing wheel openings. Only the
          // empty forward nose receives a vertical Y/Z top-to-front roll.
          double lastWellZ=podStart;
          for(const Rect& r:wells)lastWellZ=max(lastWellZ,r.z+r.d);
          const double stagePodRoll=l.spec.chassisStyle=="stage-piano"?
            max(0.0,min({13.0,deck-recessY-1.5,podEnd-lastWellZ-3.0})):0.0;
          const double stagePodCurveStart=podEnd-stagePodRoll;
          vector<double> xs{podX,podRight},zs{podStart,podEnd};
          if(stagePodRoll>.8)zs.push_back(stagePodCurveStart);
        for(const Rect &r:wells){
            xs.push_back(r.x);xs.push_back(r.x+r.w);
            zs.push_back(r.z);zs.push_back(r.z+r.d);
          }
          auto distinct=[](vector<double>&values){
            sort(values.begin(),values.end());
            values.erase(unique(values.begin(),values.end(),
              [](double a,double b){return fabs(a-b)<.001;}),values.end());
          };
          distinct(xs);distinct(zs);
          for(size_t i=0;i+1<xs.size();++i){
            for(size_t j=0;j+1<zs.size();++j){
              const double ax=xs[i],bx=xs[i+1],az=zs[j],bz=zs[j+1];
              if(bx-ax<.001 || bz-az<.001)continue;
              const double mx=(ax+bx)*.5,mz=(az+bz)*.5;
              bool opening=false;
              for(const Rect &r:wells)
                if(mx>r.x && mx<r.x+r.w && mz>r.z && mz<r.z+r.d)
                  {opening=true;break;}
                            if(!opening && !(stagePodRoll>.8 &&
                   az>=stagePodCurveStart-0.001))
                cube(ax,recessY,az,bx-ax,deck-recessY,bz-az,
                     shade(c,1.07));
            }
          }
                    // MIDREATION_STAGE_PIANO_VERTICAL_FRONT_V8: the roof rolls from TOP to FRONT; the
          // existing side-to-front plan-view rounding is intentionally gone.
          if(stagePodRoll>.8)
            stagePianoTopFrontRoll(podX,recessY,stagePodCurveStart,
                                   podRight-podX,deck-recessY,stagePodRoll,
                                   stagePodRoll,shade(c,1.07));
          // Narrow satin front edge, continuously cast with the left housing.
                    // Stage trim follows the shortened, curved front edge.
          // Terminate satin trim BEFORE the curved top-to-front roll.
          roundedPrism(podX+1.1,deck-1.05,
                       podEnd-(stagePodRoll>.8?stagePodRoll:0.0)-2.3,
                       podRight-podX-2.2,1.05,1.6,.7,.25,
                       shade(c,.91));
        }
      }
      // Rear keybed cover: the lip extends ~15 mm over the backs of the black
      // keys but stays physically ABOVE their molded top surfaces.
      const double coverThickness=KEYBED_REAR_COVER_THICKNESS;
      roundedPrism(keyLeft-7.0,deck-coverThickness,keyBack-7.5,keyW+14.0,coverThickness,
                   7.5+l.spec.keybedOverhang,
                   2.3,1.0,shade(c,.96));
      roundedPrism(keyLeft-5.8,deck-coverThickness-.12,keyBack+13.1,keyW+11.6,.33,1.15,
                   .45,.08,shade(color("black"),.83));
      // Raised end cheeks and front fallboard lip frame the exposed white keys.
      // Their x/z footprints stay outside the playable key rectangles.
      roundedPrism(leftCheekOuter,lowShellTop-1.0,keyBack-1.5,leftCheekInner-leftCheekOuter,
                   deck-lowShellTop-3.2,keyD+6.5,2.0,1.0,side);
      // MIDREATION_STAGE_PIANO_RIGHT_CHEEK_V9: the former full-height
      // keybed cheek poked through the new convex top-to-front roll.
      // Only Stage tapers its forward end; other styles keep this exact prism.
      if(l.spec.chassisStyle=="stage-piano")
        stagePianoTaperKeybedCheek(rightCheekInner,lowShellTop-1.0,keyBack-1.5,
                                   rightCheekOuter-rightCheekInner,deck-lowShellTop-3.2,keyD+6.5,side);
      else
        roundedPrism(rightCheekInner,lowShellTop-1.0,keyBack-1.5,rightCheekOuter-rightCheekInner,
                     deck-lowShellTop-3.2,keyD+6.5,2.0,1.0,side);
      // Complete the outer keyboard end cheeks so their rear ends
      // overlap the raised deck. This closes the seam at the keybed sides.
      // Stage: match the right-side join to the exposed front roll as well.
      const double jointStart=panelFront-3.7;
      // Stage right side join also stops before the exterior nose.
      const double jointEnd=min(z+d-4.8,keyFront+6.5);
      const double jointDepth=jointEnd-jointStart;
      if(jointDepth>2.0){
        const double rightStart=rightCheekInner-.2; // retain the existing 0.2 mm join overlap
        const double rightWidth=x+w-1.8-rightStart;
        if(rightWidth>1.5)
          if(l.spec.chassisStyle=="stage-piano"){
            // MIDREATION_STAGE_PIANO_VERTICAL_FRONT_V8: actual top-to-front roll on right outer end.
            stagePianoTopFrontRoll(rightStart,lowShellTop-1.2,jointStart,
                                   rightWidth,deck-(lowShellTop-1.2),jointDepth,
                                   19.0,side);
          }else
            roundedPrism(rightStart,lowShellTop-1.2,jointStart,
                         rightWidth,deck-(lowShellTop-1.2),jointDepth,
                         2.0,.65,side);
      }
      roundedPrism(x+6.5,4.7,z+d-8.4,w-13,14.9,5.3,1.6,1.0,shade(c,.58));
      roundedPrism(x+8.2,19.5,z+d-6.4,w-16.4,.7,1.9,.5,.18,
                   shade(color("black"),.70));
      // A narrow rear top seam and a few recessed fasteners emphasize the
      // join between the raised control housing and the lower keybed shell.
      if(panelDepth>22.0 && l.spec.chassisStyle!="stage-piano" && !modernRearProfile(l)){
        roundedPrism(x+8.0,deck+.04,z+6,w-16,.16,1.15,.4,.05,shade(c,.63));
        for(double px:{x+10,x+w-10}){
          cylinder(px,deck+.02,z+10,1.7,.32,color("steel"),16);
          cube(px-.9,deck+.35,z+9.82,1.8,.14,.36,color("dark"));
        }
      }
    }
    const double footM=currentMetal,footR=currentRoughness,footS=currentSurface;
    currentMetal=0.;currentRoughness=.92;currentSurface=5.;
    // Rubber feet work for both controller-only boards and keyboards.
    for(double fx:{x+23,x+w-23})for(double fz:{z+20,z+d-20})
      roundedPrism(fx-11,-4.0,fz-7,22.,4.,14.,3.0,.8,shade(color("black"),.63));
    currentMetal=footM;currentRoughness=footR;currentSurface=footS;
  }

  // MIDREATION_PHOTOREAL_MATERIALS_V1 — subtle manufactured details
  // Paint, rubber, glass and aluminum carry their own optical properties.
  void photorealDetails(const Layout &l,const Part &body,double deck){
    double x=body.x,z=body.z,w=body.w,d=body.d;
    double oldMetal=currentMetal,oldRough=currentRoughness;
    Vec3 paint=color(body.color);
    // Fine assembly-line seams just below the deck; the main case remains
    // welded to the deck generated by renderChassis().
    currentMetal=.52;currentRoughness=.29;
    if(!l.spec.keys){
      roundedPrism(x+7.5,deck-.96,z+7.5,w-15.,.36,1.15,.4,.08,
                   shade(paint,.65));
      roundedPrism(x+7.5,deck-.96,z+d-9.1,w-15.,.35,1.15,.4,.08,
                   shade(paint,.60));
    }else{
      double keyL=1e100,keyR=-1e100,keyBack=1e100,keyFront=-1e100;
      for(const Part &p:l.parts)if(p.type=="white_key"){
        keyL=min(keyL,p.x);keyR=max(keyR,p.x+p.w);
        keyBack=min(keyBack,p.z);keyFront=max(keyFront,p.z+p.d);
      }
      if(keyL<keyR){
        // The black felt dust strip is recessed under the rear of the keys.
        // Don't place solid housing across the playable portion of the keycaps.
        currentMetal=.01;currentRoughness=.91;
        roundedPrism(keyL-1.,keyboardTrayHeight(l.spec.keyAction)-.85,keyBack+1.2,
                     keyR-keyL+2.,.8,3.4,.38,.12,shade(color("black"),.61));
        // Narrow reveal at the front where the keys emerge from the housing.
        roundedPrism(keyL-1.,18.9,keyFront+1.2,
                     keyR-keyL+2.,.45,1.5,.45,.10,shade(color("black"),.46));
        currentMetal=.62;currentRoughness=.27;
        // A satin extrusion joins the upper control deck and keybed rim.
        roundedPrism(keyL-5.4,deck-4.36,keyBack-9.5,
                     keyR-keyL+10.8,.35,2.0,.65,.11,shade(paint,.77));
        // Tiny mechanical fasteners on the raised rear panel. Kept outside
        // the keys and away from keyboard-specific control banks.
        for(double px:{keyL+8.,keyR-8.}){
          cylinder(px,deck+.02,keyBack-12.,1.30,.30,color("steel"),22);
          cube(px-.75,deck+.33,keyBack-12.18,1.5,.11,.36,
               shade(color("black"),.78));
        }
      }
    }
    currentMetal=oldMetal;currentRoughness=oldRough;
  }

  // MIDREATION_CGI_REALISM_V2: manufactured, procedural surface details.
  // These additions are secondary to the existing recessed enclosure, rather
  // than replacing the lip, tray, side cheeks, or user's key profile.
  void cgiHousingDetails(const Layout &l,const Part &p,double deck){
    const double x=p.x,z=p.z,w=p.w,d=p.d;
    const Vec3 paint=color(p.color);
    const double oldMetal=currentMetal,oldRough=currentRoughness;
    // Very narrow seam at the front of the enclosure, not a decal.
    currentMetal=.45;currentRoughness=.35;
    roundedPrism(x+10,6.2,z+d-4.5,w-20,.50,1.05,.35,.09,shade(paint,.48));
    // Dark anodized line around the outer edge of the raised rear panel.
    if(l.spec.keys){
      double left=1e100,right=-1e100,back=1e100,front=-1e100;
      for(const Part &key:l.parts)if(key.type=="white_key"){
        left=min(left,key.x);right=max(right,key.x+key.w);
        back=min(back,key.z);front=max(front,key.z+key.d);
      }
      if(left<right){
        const double span=right-left;
        // Felt dust guard at the rear of the piano mechanism: below the key
        // tops so it never looks like a solid strip lying across the keys.
        currentMetal=0.;currentRoughness=.94;
        roundedPrism(left-1.8,keyboardTrayHeight(l.spec.keyAction)-.55,back+4.,
                     span+3.6,.9,5.,.55,.22,shade(color("black"),.72));
        // Thin satin-metal reveal directly behind the black-key hinge region.
        // The original deck overhang continues to carry the structure.
        currentMetal=.62;currentRoughness=.27;
        roundedPrism(left-5.0,deck-4.45,back-6.2,
                     span+10.0,.31,1.25,.42,.10,shade(paint,.77));
        // Twin hinge fasteners are modeled in the raised enclosure.
        for(double px:{left+12.,right-12.}){
          cylinder(px,deck+.06,back-12.,1.15,.28,color("silver"),18);
          cube(px-.7,deck+.35,back-12.14,1.4,.13,.28,color("dark"));
        }
        // Inlaid front keybed reveal, below the white-key fronts.
        currentMetal=.02;currentRoughness=.87;
        if(front+1.2<z+d-2.5){
          roundedPrism(left-1.2,19.2,front+1.2,
                       span+2.4,.48,1.0,.3,.10,shade(color("black"),.55));
        }
      }
    }else{
      // Independent controller bodies also receive a subtle assembly seam.
      currentMetal=.46;currentRoughness=.36;
      roundedPrism(x+10,deck-1.32,z+d-8,w-20,.36,1.2,.3,.08,
                   shade(paint,.54));
    }
    currentMetal=oldMetal;currentRoughness=oldRough;
  }

  void cgiControlDetails(const Part &p,double deck,const string & /*profile*/){
    const double x=p.x,z=p.z,w=p.w,d=p.d;
    const double cx=x+w*.5,cz=z+d*.5;
    const double oldMetal=currentMetal,oldRough=currentRoughness;
    if(p.type=="knob"){
      const double r=min(w,d)*.43;
      // Knurling highlight / turned aluminum bezel within the knob footprint.
      currentMetal=.88;currentRoughness=.21;
      ring(cx,deck+1.33,cz,r*.99,min(min(w,d)*.475,r*1.08),
           shade(color("silver"),.83),48);
    }else if(p.type=="button"){
      // A tiny recessed illuminated dot integrated into the molded button.
      currentMetal=.02;currentRoughness=.28;
      cylinder(x+w-3.1,deck+4.05,z+3.0,.65,.12,
               shade(color(p.color),1.34),12);
    }
    currentMetal=oldMetal;currentRoughness=oldRough;
  }

  // MIDREATION_PREMIUM_CONTROLS_V1
  // Profile of a turned part: ordered (height,radius) rings, in millimeters.
  // Optional knurling is geometry on intermediate rings, not a texture.
  void turnedControl(double cx,double cz,const vector<pair<double,double>>& profile,
                     Vec3 c,int segments=48,double knurl=0.){
    if(profile.size()<2)return;
    auto at=[&](size_t k,int i){
      double a=2*PI*i/segments;
      double r=profile[k].second;
      if(k>0&&k+1<profile.size())r+=((i%2)?-knurl:knurl);
      return Vec3{cx+r*cos(a),profile[k].first,cz+r*sin(a)};
    };
    for(size_t k=0;k+1<profile.size();++k)for(int i=0;i<segments;++i){
      int j=(i+1)%segments;
      quad(at(k,i),at(k+1,i),at(k+1,j),at(k,j),c);
    }
    for(int i=0;i<segments;++i){
      int j=(i+1)%segments;
      tri({cx,profile.front().first,cz},at(0,i),at(0,j),c);
      tri({cx,profile.back().first,cz},at(profile.size()-1,j),at(profile.size()-1,i),c);
    }
  }
  // Open rectangular frame: the pocket is below the rim, not a dark decal
  // painted over a solid top. Each strip stays within the allocated footprint.
  void controlFrame(double x,double y,double z,double w,double d,double h,
                    double side,double end,Vec3 c){
    if(w<=2*side||d<=2*end||h<=0)return;
    cube(x,y,z,side,h,d,c);
    cube(x+w-side,y,z,side,h,d,c);
    cube(x+side,y,z,w-2*side,h,end,c);
    cube(x+side,y,z+d-end,w-2*side,h,end,c);
  }
  bool premiumControl(const Part&p,double deck){
    const string& t=p.type;
    if(t!="knob"&&t!="fader"&&t!="pad"&&t!="button"&&t!="clicky"&&
       t!="display"&&t!="xypad"&&t!="switch"&&t!="led"&&t!="footswitch"&&
       t!="joystick"&&t!="ribbon"&&t!="port")return false;
    const double x=p.x,z=p.z,w=p.w,d=p.d,cx=x+w*.5,cz=z+d*.5;
    const double m=min(w,d),s=min(m/20.,1.8);
    const Vec3 c=color(p.color),dark=color("black"),steel=color("steel"),silver=color("silver");
    const double oldMetal=currentMetal,oldRough=currentRoughness;
    auto mat=[&](double metal,double rough){currentMetal=metal;currentRoughness=rough;};
    // All dimensions are scaled or bounded by the layout footprint. There is
    // no fixed-width decorative overhang, even for 4 mm grammar overrides.
    if(t=="knob"){
      const double r=m*.5,h=max(4.*s,p.h);
      mat(.82,.28);
      turnedControl(cx,cz,{{deck,r*.76},{deck+.65*s,r*.86},{deck+1.15*s,r*.82}},steel);
      mat(.03,.52);
      turnedControl(cx,cz,{{deck+.8*s,r*.59},{deck+1.4*s,r*.66},{deck+2.0*s,r*.66}},shade(dark,1.35));
      const double b=deck+min(h*.28,2.0*s),top=deck+h;
      mat(.48,.35);
      turnedControl(cx,cz,{{b,r*.66},{b+(top-b)*.13,r*.982},{b+(top-b)*.25,r*.96},
        {b+(top-b)*.77,r*.91},{b+(top-b)*.88,r*.82},{top,r*.68}},shade(c,.95),64,r*.018);
      mat(.82,.23);
      turnedControl(cx,cz,{{top-.16*s,r*.57},{top+.24*s,r*.57},{top+.45*s,r*.51}},shade(silver,.93));
      mat(.0,.46);
      roundedPrism(cx-r*.055,top+.45*s,cz-r*.48,r*.11,.16*s,r*.32,r*.035,.04*s,color("ivory"));
      // Scale ticks stay on the deck inside the allocated component footprint.
      for(int i=0;i<11;++i){
        double a=PI*.65+i*PI*1.7/10.,ra=r*.88,rb=r*.96;
        rod({cx+ra*cos(a),deck+.12*s,cz+ra*sin(a)},
            {cx+rb*cos(a),deck+.12*s,cz+rb*sin(a)},min(r*.016,.09*s),min(r*.016,.09*s),shade(silver,.85),5);
      }
    }else if(t=="fader"){
      const auto fg=faderGeometry(w,d);
      const double rim=min(1.4,m*.16),slotW=w*.32,slotD=fg.slotD;
      const double y=deck+min(1.35,m*.12),floor=deck+.12*s;
      mat(.76,.32);
      controlFrame(x,deck,z,w,d,y-deck,(w-slotW)*.5,(d-slotD)*.5,shade(steel,.72));
      mat(.01,.85);
      cube(cx-slotW*.5,floor,z+(d-slotD)*.5,slotW,.12*s,slotD,shade(dark,.65));
      mat(.62,.35);
      cube(cx-slotW*.11,floor+.12*s,z+(d-slotD)*.5,slotW*.22,.14*s,slotD,shade(steel,.62));
      for(int i=0;i<11;++i){
        double zz=z+fg.end+fg.travel*i/10.,len=(i%5==0)?.19*w:.11*w;
        double tickD=min(.45,d*.025);
        mat(.0,.58);
        cube(x+rim*.25,y,zz,len,.09*s,tickD,shade(silver,1.04));
        cube(x+w-rim*.25-len,y,zz,len,.09*s,tickD,shade(silver,1.04));
      }
      const double capW=fg.capW,capD=fg.capD,capZ=cz;
      const double capH=max(3.0*s,min(7.,p.h+1.5)),bottom=y+.90*s;
      mat(.75,.32);
      cylinder(cx,floor+.12*s,capZ,fg.shaftR,bottom-floor+.03*s,steel,16);
      mat(.02,.55);
      roundedPrism(cx-capW*.5,bottom,capZ-capD*.5,capW,capH,capD,min(2.5,capD*.22),min(1.3,capH*.27),shade(dark,1.55));
      mat(.06,.40);
      roundedPrism(cx-capW*.39,bottom+capH-.22*s,capZ-capD*.33,capW*.78,.55*s,capD*.66,capD*.15,.18*s,shade(c,.88));
      mat(.0,.48);
      for(int i=-2;i<=2;++i)
        roundedPrism(cx-capW*.28,bottom+capH+.33*s,capZ+i*capD*.10-capD*.018,
                     capW*.56,.16*s,capD*.036,capD*.012,.035*s,shade(dark,1.28));
    }else if(t=="pad"){
      const double rim=m*.065,h=max(2.5*s,p.h),y=deck+.85*s;
      mat(.04,.55);
      const Vec3 border=color(padBorder(p.color));
      roundedPrism(x,deck,z,w,.90*s,d,m*.12,.24*s,border);
      mat(.0,.72);
      roundedPrism(x+rim,y,z+rim,w-2*rim,h,d-2*rim,m*.12,min(h*.30,1.3*s),shade(c,.93));
      // A rounded satin playing surface, without a floating second block.
    }else if(t=="button"||t=="clicky"){
      const bool mechanical=t=="clicky";
      const double rim=m*.09,h=mechanical?max(4.,p.h):max(2.,p.h),base=.95*s;
      mat(.04,.55);
      roundedPrism(x,deck,z,w,base,d,m*.15,.30*s,shade(dark,1.25));
      if(mechanical){
        mat(.42,.45);
        roundedPrism(cx-w*.27,deck+base-.1*s,cz-d*.27,w*.54,h*.40,d*.54,m*.09,.36*s,shade(steel,.76));
      }
      const double capBase=deck+base+(mechanical?h*.36:0.);
      const double capH=mechanical?h*.64:h;
      mat(.0,mechanical?.43:.32);
      roundedPrism(x+rim,capBase,z+rim,w-2*rim,capH,d-2*rim,m*.14,min(capH*.29,.85*s),shade(c,.96));
      mat(.0,.45);
      roundedPrism(cx-w*.19,capBase+capH,cz-d*.025,w*.38,.10*s,d*.05,m*.018,.025*s,color("ivory"));
    }else if(t=="display"||t=="xypad"){
      const double bezel=m*.075,frameH=min(3.2,m*.13),glassY=deck+frameH*.70;
      mat(.08,.48);
      roundedPrism(x,deck,z,w,frameH*.45,d,m*.09,frameH*.12,shade(dark,1.15));
      mat(.63,.30);
      controlFrame(x+bezel*.25,deck+frameH*.40,z+bezel*.25,w-bezel*.5,d-bezel*.5,
                   frameH*.60,bezel*.75,bezel*.75,shade(steel,.70));
      mat(.02,.14);
      roundedPrism(x+bezel,glassY,z+bezel,w-2*bezel,frameH*.13,d-2*bezel,m*.03,frameH*.04,shade(color("screen"),.67));
      const double inkY=glassY+frameH*.13+.015;
      mat(.0,.38);
      if(t=="display"){
        // Geometry-only waveform, header and level meters inside the glass.
        double pad=bezel+m*.07;
        for(int i=1;i<23;++i){
          auto pt=[&](int j){return Vec3{x+pad+(w-2*pad)*j/22.,inkY,z+d*(.48+.12*sin(j*.47)+.035*sin(j*1.19))};};
          rod(pt(i-1),pt(i),m*.006,m*.006,shade(color("cyan"),1.1),6);
        }
        cube(x+w*.14,inkY,z+d*.20,w*.30,frameH*.045,d*.025,color("cyan"));
        for(int i=0;i<5;++i){
          double ht=d*(.055+.026*(i%3));
          cube(x+w*(.57+.048*i),inkY,z+d*.79-ht,w*.026,frameH*.045,ht,color("teal"));
        }
      }else{
        for(int i=1;i<4;++i){
          double xx=x+w*(.16+.17*i),zz=z+d*(.16+.17*i);
          cube(xx,inkY,z+d*.16,w*.007,frameH*.04,d*.68,shade(steel,.65));
          cube(x+w*.16,inkY,zz,w*.68,frameH*.04,d*.009,shade(steel,.65));
        }
        cylinder(cx,inkY,cz,m*.035,frameH*.055,color("cyan"),24);
      }
    }else if(t=="switch"||t=="footswitch"||t=="led"||t=="joystick"){
      const double r=m*.5;
      mat(.72,.31);
      turnedControl(cx,cz,{{deck,r*.72},{deck+.7*s,r*.87},{deck+1.25*s,r*.77}},shade(steel,.86),36);
      if(t=="switch"){
        mat(.72,.24);
        turnedControl(cx,cz,{{deck+1.15*s,r*.49},{deck+2.5*s,r*.46},{deck+2.9*s,r*.35}},silver,12);
        const double y=deck+max(5.*s,p.h);
        Vec3 a{cx,deck+2.8*s,cz},b{cx+r*.22,y,cz-r*.17};
        rod(a,b,min(r*.17,1.7*s),min(r*.13,1.3*s),silver,20);
        turnedControl(b.x,b.z,{{y-.30*s,r*.14},{y+.55*s,r*.26},{y+2.1*s,r*.22}},shade(steel,.96),24);
      }else if(t=="footswitch"){
        mat(.85,.24);
        const double y=deck+max(5.*s,p.h);
        turnedControl(cx,cz,{{deck+1.2*s,r*.54},{deck+2.9*s,r*.54},{deck+3.3*s,r*.40}},steel,12);
        turnedControl(cx,cz,{{deck+3.2*s,r*.26},{y-1.5*s,r*.26},{y-.6*s,r*.42},{y+.45*s,r*.42},{y+.85*s,r*.34}},silver,36);
      }else if(t=="led"){
        mat(.0,.25);
        turnedControl(cx,cz,{{deck+1.1*s,r*.49},{deck+2.5*s,r*.49},{deck+3.5*s,r*.39},{deck+3.9*s,r*.16}},shade(c,1.26),36);
      }else{
        mat(.01,.72);
        turnedControl(cx,cz,{{deck+1.2*s,r*.65},{deck+2.7*s,r*.54},{deck+4.*s,r*.24}},shade(dark,1.36),40);
        const double y=deck+max(6.*s,p.h*.80);
        Vec3 a{cx,deck+3.5*s,cz},b{cx+r*.12,y,cz-r*.12};
        mat(.68,.31);rod(a,b,min(r*.095,1.7*s),min(r*.085,1.5*s),steel,20);
        mat(.01,.54);
        turnedControl(b.x,b.z,{{y-.65*s,r*.20},{y+.3*s,r*.34},{y+2.0*s,r*.38},{y+3.3*s,r*.28}},shade(c,.85),40);
      }
    }else if(t=="ribbon"){
      const double rim=m*.12;
      mat(.03,.48);
      roundedPrism(x,deck,z,w,1.25*s,d,m*.20,.32*s,shade(dark,1.22));
      mat(.0,.69);
      roundedPrism(x+rim,deck+1.15*s,z+rim,w-2*rim,.40*s,d-2*rim,m*.12,.13*s,shade(c,.85));
      mat(.0,.52);
      cube(cx-w*.005,deck+1.55*s,z+d*.23,w*.01,.07*s,d*.54,shade(silver,.88));
    }else if(t=="port"){
      const double rim=m*.17,h=max(1.0,m*.16);
      mat(.72,.30);
      controlFrame(x,deck,z,w,d,h,rim,rim,shade(steel,.78));
      mat(.0,.87);
      cube(x+rim,deck+.03,z+rim,w-2*rim,.10*s,d-2*rim,dark);
      mat(.48,.42);
      for(int i=0;i<4;++i)
        cube(x+w*(.27+.13*i),deck+.03+.10*s,z+d*.28,w*.045,.18*s,d*.35,color("gold"));
    }
    currentMetal=oldMetal;currentRoughness=oldRough;
    return true;
  }

  // MIDREATION_PHASE3_HINGED_SYNTH_V1
  // Rotate a newly emitted geometry range around the horizontal front hinge.
  // Negative Z is the rear of the instrument: lifting the rear gives +Y.
  void inclinePanelMesh(size_t first,double pivotZ,double deck,double degrees,
                        double lift=0.){
    if(first>=vertices.size())return;
    const double a=degrees*PI/180.,co=cos(a),si=sin(a);
    for(size_t i=first;i<vertices.size();++i){
      Vertex &v=vertices[i];
      const double yy=v.p.y+lift-deck,zz=v.p.z-pivotZ;
      v.p.y=deck+yy*co-zz*si;
      v.p.z=pivotZ+yy*si+zz*co;
      const double ny=v.n.y,nz=v.n.z;
      v.n.y=ny*co-nz*si;
      v.n.z=ny*si+nz*co;
    }
  }
  // Physically constructed fold-up control plate with two side supports and
  // a full-width hinge barrel. This intentionally leaves the original, solid
  // rear chassis beneath as a base; this is not an animated mechanism.
  // MIDREATION_PHASE3B_MODERN_WORKSTATION_V1
  // MIDREATION_PHASE3B_SURFACE_PROTECTION_V4
  // Chassis styling must never intrude upon the editable control plane.
  // This feature changes *only* low, external enclosure geometry. Critically,
  // no Modern-specific triangles are added on the 58-mm control deck, so logo
  // ink, faders, knobs, pads, displays and buttons remain exactly as Classic.
  // The already-generated original panel / hinged panel stays untouched.
  void renderModernWorkstation(const Layout& l,const Part& body,double deck){
    if(l.spec.chassisStyle!="modern-workstation" || !l.spec.keys)return;
    (void)deck; // outer-shell accents deliberately do not reach deck height
    const double x=body.x,z=body.z,w=body.w,d=body.d;
    if(w<90. || d<145.)return;
    double keyBack=1e100,keyFront=-1e100;
    for(const Part& k:l.parts)if(k.type=="white_key"){
      keyBack=min(keyBack,k.z);
      keyFront=max(keyFront,k.z+k.d);
    }
    if(keyBack>=keyFront)return;
    const Vec3 paint=color(body.color);
    const Vec3 dark=shade(color("black"),.69);
    const Vec3 bright=shade(color("steel"),.76);
    const double oldM=currentMetal,oldR=currentRoughness,oldS=currentSurface;

    // Sculpted front fascia, entirely AHEAD of the physical keycap fronts.
    // Height stays below 26 mm, well beneath the keyboard control plane.
    // All additional Modern geometry remains within the existing body size.
    const double front=z+d,left=x+12.0,right=x+w-12.0;
    currentMetal=.60;currentRoughness=.31;
    quad({left,6.7,front-.35},{right,6.7,front-.35},
         {right,19.2,front-7.7},{left,19.2,front-7.7},shade(paint,.83));
    roundedPrism(left,18.73,front-10.4,right-left,6.2,7.35,2.4,1.50,
                 shade(paint,.90));
    currentMetal=.18;currentRoughness=.61;
    roundedPrism(left,24.72,front-9.55,right-left,.38,1.24,.35,.10,dark);
    currentMetal=.76;currentRoughness=.28;
    roundedPrism(left,25.00,front-8.4,right-left,.55,1.35,.40,.16,bright);

    // Low side shoulders next to the keybed, not on the control surface.
    // This preserves the original flagship profile without covering controls.
    const double shoulderStart=keyBack+19.0;
    const double shoulderEnd=min(front-16.0,keyFront+1.0);
    if(shoulderEnd-shoulderStart>20.){
      for(double sx:{x+6.4,x+w-10.7}){
        currentMetal=.39;currentRoughness=.36;
        roundedPrism(sx,19.35,shoulderStart,4.3,5.3,
                     shoulderEnd-shoulderStart,1.7,1.15,shade(paint,.91));
        currentMetal=.72;currentRoughness=.29;
        roundedPrism(sx+.75,24.25,shoulderStart+5.,2.8,.43,
                     shoulderEnd-shoulderStart-10.,.75,.14,shade(bright,.69));
      }
    }

    // NO cosmetic perimeter rails, cross-bars, or raised framing on the deck.
    // Splitting such rails around footprints is insufficient at shallow
    // camera angles and still obscures nearby printing. Remove them entirely.
    // Hinge mechanics, actual controls and branding are never transformed here.
    currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
  }

  // MIDREATION_PHASE3_COMPLETE_3B
  // MIDREATION_PHASE3B_DISTINCT_EXTERIORS_V2
  // Contrasting side-cheek and front-wall cladding makes each Phase 3B
  // silhouette immediately distinguishable without ever changing the original
  // chassis, the movable panel, keybed, wheels, controls or the silkscreen.
  // No new mesh reaches the 58-mm keyboard deck or 30-mm board deck.
  // All original OBJ vertices must remain unchanged, in the same order.
  // MIDREATION_PHASE3_COMPLETE_3B
  // MIDREATION_PHASE3B_DISTINCT_EXTERIORS_V2
  // MIDREATION_PHASE3B_REAL_PROFILES_V4
  // The underlying keyboard geometry, controls, branding and wheels are
  // untouched. Shaped left and right end panels are built separately by
  // renderEndPanels; this method completes the corresponding FRONT FASCIA.
  // MIDREATION_PHASE3_COMPLETE_3B
  // MIDREATION_PHASE3B_DISTINCT_EXTERIORS_V2
  // MIDREATION_PHASE3B_VINTAGE_MATCHED_TRIM_V3
  // MIDREATION_PHASE3B_REAL_PROFILES_V4
  // MIDREATION_PHASE3B5_ARCHITECTURES_V1
  // Keep fascia work entirely on the OUTER shell. Never put trim on the controls.
  // MIDREATION_PHASE3B6_REFINEMENTS_V1
  void renderPhase3BStyles(const Layout& l,const Part& body,double deck){
    const string& family=l.spec.chassisStyle;
    if(family!="vintage-synth"&&family!="stage-piano"&&
       family!="elevated-controller")return;
    const double x=body.x,z=body.z,w=body.w,d=body.d;
    if(w<90.||d<130.)return;
    const Vec3 paint=color(body.color);
    const double oldM=currentMetal,oldR=currentRoughness,oldS=currentSurface;
    if(family=="vintage-synth"){
      if(!l.spec.keys)return;
      // Preserve the user's matched wood/metal front inlay; no extra tabs.
      const string panel=panelStyle(l.spec.panels);
      const auto fin=panel=="matching"?chassisStyle(l.spec):endPanelStyle(panel);
      const Vec3 inlay=panel=="matching"?shade(paint,1.18):color(endPanelColor(panel));
      currentMetal=.18;currentRoughness=.73;currentSurface=0.;
      cube(x+16.,4.7,z+d-.12,w-32.,21.,.28,shade(color("black"),.86));
      currentMetal=fin.metal;currentRoughness=fin.rough;currentSurface=fin.kind;
      roundedPrism(x+29.,16.,z+d+.20,w-58.,1.65,.40,.16,.12,inlay);
    }else if(family=="stage-piano"){
      // MIDREATION_STAGE_PIANO_CONVEX_EDGES_V3
      // Convex, solid, end-capped rear radius; no floating fin or square rear bar.
      // Printed logos and controls stay at exactly their existing deck height.
      currentMetal=.24;currentRoughness=.46;currentSurface=0.;
      const Vec3 finish=shade(paint,.91);
      const Vec3 wall=shade(paint,.80);
      const double left=x+1.0,right=x+w-1.0;
      // MIDREATION_STAGE_PIANO_MOUNTING_SIDES_V4 — rear roll is clear of the unchanged control layout.
      const double rearZ=z+0.8,rearR=11.0;
      const double level=deck-rearR;
      const double shellBase=17.6;
      // Solid fill from rear to the flat top at z+17.5.
      cube(left,shellBase,rearZ,right-left,
           level-shellBase,rearR,wall);
      for(int i=0;i<36;++i){
        const double a=(PI*.5)*i/36.,b=(PI*.5)*(i+1)/36.;
        auto curve=[&](double t,double xx)->Vec3{
          return {xx,level+rearR*sin(t),
                  rearZ+rearR*(1.0-cos(t))};
        };
        const double za=rearZ+rearR*(1.0-cos(a));
        const double zb=rearZ+rearR*(1.0-cos(b));
        quad(curve(a,left),curve(b,left),curve(b,right),curve(a,right),finish);
        // Fill both side triangles down to the continuous core.
        quad({left,level,za},curve(a,left),curve(b,left),
             {left,level,zb},wall);
        quad({right,level,za},{right,level,zb},curve(b,right),
             curve(a,right),wall);
      }
      // MIDREATION_STAGE_PIANO_JOIN_NOSE_V6: do not roll the join between controls and keys.
      // The upper panel meets the classic keybed cover on a full flat land.
      // Visible rounding belongs to the outer NOSE, not this junction.
      // No separate low nose overlay. The lower shell in renderChassis
      // now has the REAL matching convex profile, with solid end caps.
    }else{
      // Elevated Controller obtains closed side and rear supports below;
      // keep this front reveal small and below the control plane.
      currentMetal=.33;currentRoughness=.51;currentSurface=0.;
      roundedPrism(x+8.,5.,z+d-3.5,w-16.,2.8,1.5,.65,.55,
                   shade(paint,.75));
    }
    currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
  }


  // MIDREATION_PHASE3_COMPLETE_3C
  // Front-wall captive fasteners and subtle low seams, below controls and keys.
  // MIDREATION_REAR_BRANDING_V1
  // Project pixel ink onto the EXISTING visible rear envelope. Work in
  // local coordinates before global BODY tilt, with no changes to shell,
  // ports, wheel housings or other components. Looking from -Z, left is +X.
  void renderRearBrand(const Layout& l,const Part& body,double deck,size_t first){
    if(!l.spec.rearBrand || l.spec.brand=="NONE" ||
       l.spec.brand.find_first_not_of(' ')==string::npos)return;
    const double x=body.x,z=body.z,w=body.w;
    const double edge=max(18.0,l.spec.caseRadius+6.0);
    const double right=x+w-edge; // rear viewer's LEFT edge
    const double half=x+w*.5+2.0;
    if(right<=half+4.0)return;
    struct Face {Vec3 a,b,c;double det,x0,x1,y0,y1;};
    vector<Face> faces;
    // Only triangles in the rear zone of this body; no controls have been
    // generated at the time of this call. Reject edge-on projected faces.
    for(size_t i=first;i+2<vertices.size();i+=3){
      const Vec3 a=vertices[i].p,b=vertices[i+1].p,c=vertices[i+2].p;
      const double det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
      if(fabs(det)<1e-9 || min({a.z,b.z,c.z})>z+22.0)continue;
      const double x0=min({a.x,b.x,c.x}),x1=max({a.x,b.x,c.x});
      const double y0=min({a.y,b.y,c.y}),y1=max({a.y,b.y,c.y});
      if(x1<half||x0>right||y1<3.0)continue;
      faces.push_back({a,b,c,det,x0,x1,y0,y1});
    }
    auto depth=[&](double xx,double yy){
      double best=1e100;
      for(const Face& f:faces){
        if(xx<f.x0-1e-7||xx>f.x1+1e-7||yy<f.y0-1e-7||yy>f.y1+1e-7)continue;
        const double u=((xx-f.a.x)*(f.c.y-f.a.y)-(yy-f.a.y)*(f.c.x-f.a.x))/f.det;
        const double v=((f.b.x-f.a.x)*(yy-f.a.y)-(f.b.y-f.a.y)*(xx-f.a.x))/f.det;
        if(u< -1e-7||v< -1e-7||u+v>1.0+1e-7)continue;
        const double zz=f.a.z+u*(f.b.z-f.a.z)+v*(f.c.z-f.a.z);
        if(zz<=z+22.0)best=min(best,zz);
      }
      return best;
    };
    const bool modern=modernRearProfile(l);
    const bool desktop=!l.spec.keys&&l.spec.kind.find("foot")==string::npos;
    const double portEdge=max(5.0,l.spec.caseRadius);
    const double portWidth=desktop?54.0:min(154.0,w-2.0*portEdge-4.0);
    // Centered legacy bank plus clearance. Modern's bank is low-X and low-Y,
    // so the high-X upper face is entirely separate from its recess.
    const double portRight=x+w*.5+portWidth*.5+3.0;
    const double portTop=l.spec.keys?43.0:(desktop?24.0:23.0);
    struct Band {double lo,hi;};
    vector<Band> bands;
    if(modern){
      // Stay on the long diagonal ABOVE the rounded rear nose.
      bands.push_back({43.0,56.0});
    }else if(l.spec.keys){
      if(l.spec.chassisStyle=="stage-piano")bands.push_back({30.0,45.5});
      else bands.push_back({32.0,52.0});
      // Compact keyboards can still use space above centered rear sockets.
      bands.push_back({43.5,l.spec.chassisStyle=="stage-piano"?46.0:54.0});
    }else{
      if(l.spec.chassisStyle=="elevated-controller")
        bands.push_back({deck+1.0,deck+styleElevation(l)-1.6});
      bands.push_back({6.0,22.5});
      bands.push_back({portTop+.4,25.5});
    }
    // A candidate must lie entirely on a continuous rear-facing patch.
    // Reject gaps, corner transitions and abrupt changes in depth. The
    // long angled Modern rear is permitted (it is not a vertical plane).
    auto continuous=[&](double a,double b,double y,double h){
      const int nx=max(2,int(ceil((b-a)/8.0))),ny=max(2,int(ceil(h/.65)));
      vector<double> previous(nx+1,0.0);
      for(int j=0;j<=ny;++j){
        double last=0.0;
        for(int i=0;i<=nx;++i){
          const double zz=depth(a+(b-a)*i/nx,y+h*j/ny);
          if(zz>1e90)return false;
          if(i&&fabs(zz-last)>.35)return false;
          if(j&&fabs(zz-previous[i])>2.6*h/ny+.05)return false;
          previous[i]=zz;last=zz;
        }
      }
      return true;
    };
    double chosenH=0.0,chosenY=0.0,chosenX=0.0;
    const double units=inkWidth(l.spec.brand,1.0);
    if(units<=0.0)return;
    for(const Band& band:bands){
      for(bool avoidPorts:{true,false}){
        double lo=half;
        if(avoidPorts&&l.spec.rearIO=="standard"&&!modern)lo=max(lo,portRight);
        const double hmax=min({l.spec.keys?15.0:11.0,band.hi-band.lo,(right-lo)/units});
        for(double h=floor(hmax*2.0)/2.0;h>=1.5 && h>chosenH;h-=.5){
          const double a=right-units*h;
          if(a<lo-1e-6)continue;
          for(double y=(band.lo+band.hi-h)*.5;y>=band.lo-1e-6;y-=.5){
            if(!modern&&l.spec.rearIO=="standard"&&a<portRight&&y<portTop+.15)continue;
            if(continuous(a,right,y,h)){
              chosenH=h;chosenY=y;chosenX=(a+right)*.5;break;
            }
          }
          if(chosenH>=h)break;
        }
      }
    }
    if(chosenH<=0.0)return;
    // Reuse the established 5x7 glyph generator. It emits two triangles
    // per horizontal pixel run. Turn each run into narrow surface-mapped
    // strips so the artwork follows the bevel instead of floating over it.
    const size_t inkStart=vertices.size();
    const int oldCount=faceCount;
    const double om=currentMetal,orr=currentRoughness,os=currentSurface;
    const Vec3 ink=markingColor(color(body.color));
    printInk(l.spec.brand,chosenX,chosenY,0.0,chosenH,true,ink);
    vector<Vertex> glyph(vertices.begin()+inkStart,vertices.end());
    vertices.resize(inkStart);faceCount=oldCount;
    vector<array<Vec3,4>> patches;
    for(size_t i=0;i+5<glyph.size();i+=6){
      double a=1e100,b=-1e100,c=1e100,d=-1e100;
      for(size_t j=i;j<i+6;++j){const Vec3 p=glyph[j].p;
        a=min(a,p.x);b=max(b,p.x);c=min(c,p.y);d=max(d,p.y);}
      const int nx=max(1,int(ceil((b-a)/2.5))),ny=max(1,int(ceil((d-c)/.30)));
      for(int j=0;j<ny;++j)for(int k=0;k<nx;++k){
        const double ax=a+(b-a)*k/nx,bx=a+(b-a)*(k+1)/nx;
        const double ay=c+(d-c)*j/ny,by=c+(d-c)*(j+1)/ny;
        const double za=depth(ax,ay),zb=depth(ax,by),zc=depth(bx,by),zd=depth(bx,ay);
        if(max({za,zb,zc,zd})>1e90)return; // do not emit a partial word
        // Negative Z points out of the rear. Thin ink, not raised lettering.
        patches.push_back({Vec3{ax,ay,za-.075},Vec3{ax,by,zb-.075},
                           Vec3{bx,by,zc-.075},Vec3{bx,ay,zd-.075}});
      }
    }
    currentMetal=0.;currentRoughness=.84;currentSurface=0.;
    for(const auto& p:patches)quad(p[0],p[1],p[2],p[3],ink);
    currentMetal=om;currentRoughness=orr;currentSurface=os;
    rearBrandRendered=!patches.empty();
  }

  void renderPhase3CManufacture(const Layout& l,const Part& body,double deck){
    if(l.spec.manufacturing!="precision")return;
    (void)deck;
    const double x=body.x,z=body.z,w=body.w,d=body.d;
    if(w<110.||d<130.)return;
    const Vec3 screw=shade(color("silver"),.73);
    const Vec3 groove=shade(color("black"),.65);
    const double oldM=currentMetal,oldR=currentRoughness,oldS=currentSurface;
    const double fy=z+d-.12;
    // Physically separated machined screw surrounds on the front casing.
    for(double cx:{x+19.0,x+w-19.0}){
      currentMetal=.82;currentRoughness=.27;currentSurface=0.;
      rearRing(cx,10.2,fy,1.20,2.30,screw,32);
      // Small engraved cross recess in the captive fastener head.
      currentMetal=.11;currentRoughness=.68;
      cube(cx-.95,10.05,fy+.025,1.9,.28,.10,groove);
      cube(cx-.14,9.25,fy+.025,.28,1.9,.10,groove);
    }
    currentMetal=.37;currentRoughness=.44;currentSurface=0.;
    roundedPrism(x+25.,5.5,fy-1.35,w-50.,.45,.85,.22,.12,
                 shade(color(body.color),.56));
    currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
  }

  // MIDREATION_PHASE3B5_ARCHITECTURES_V1
  // These are fixed architectural deck profiles, NOT the Classic hinge.
  // Shared by roof, physical control meshes, and printed ink so they never
  // separate or intersect when the user chooses a different family.
  double styleElevation(const Layout& l)const{
    if(l.spec.chassisStyle!="elevated-controller")return 0.;
    if(l.spec.deckElevation=="low")return 12.;
    if(l.spec.deckElevation=="high")return 40.;
    return 24.; // medium
  }
  // MIDREATION_PHASE3B6_REFINEMENTS_V1
  // A modest, eased rear rise. The same profile is used for the roof,
  // cheek tops, controls and printed ink. Z grows towards the keys.
  double vintageRearZ(const Layout& l)const{
    for(const Part& p:l.parts)if(p.type=="body")return p.z+10.0;
    return 10.0;
  }
  double vintageRise(const Layout& l)const{
    const double run=max(1.0,styleFrontZ(l)-vintageRearZ(l));
    return min(14.0,max(6.0,run*.087));
  }
  double vintageLiftAt(const Layout& l,double zz)const{
    const double rear=vintageRearZ(l),front=styleFrontZ(l);
    if(front<=rear+1.0)return 0.0;
    const double t=max(0.0,min(1.0,(front-zz)/(front-rear)));
    return vintageRise(l)*(t*t*(3.0-2.0*t));
  }
  double vintageAngleAt(const Layout& l,double zz)const{
    const double rear=vintageRearZ(l),front=styleFrontZ(l);
    if(front<=rear+1.0)return 0.0;
    const double t=max(0.0,min(1.0,(front-zz)/(front-rear)));
    const double dydz=-vintageRise(l)*6.0*t*(1.0-t)/(front-rear);
    return atan(-dydz);
  }
  double styleSlope(const Layout& l)const{
    // Modern is intentionally a gentle MX88-like rise; Vintage is curved,
    // and is calculated by vintageLiftAt rather than any fixed angle.
    if(l.spec.chassisStyle=="modern-workstation")return 3.0;
    return 0.0;
  }
  double styleFrontZ(const Layout& l)const{
    double back=1e100;
    for(const Part& p:l.parts)if(p.type=="white_key")back=min(back,p.z);
    return back<1e90?back-10.0:0.;
  }
  bool hasStyleDeck(const Layout& l)const{
    return (l.spec.chassisStyle=="modern-workstation"||
            l.spec.chassisStyle=="vintage-synth"||
            l.spec.chassisStyle=="elevated-controller") &&
           (l.spec.keys>0 || l.spec.chassisStyle=="elevated-controller");
  }
  // MIDREATION_PHASE3B6_REFINEMENTS_V1
  void transformStyleDeck(size_t begin,const Layout& l,double deck,
                          const Part* part=nullptr){
    if(!hasStyleDeck(l)||begin>=vertices.size())return;
    if(l.spec.chassisStyle=="elevated-controller"){
      const double lift=styleElevation(l);
      for(size_t i=begin;i<vertices.size();++i)vertices[i].p.y+=lift;
    }else if(l.spec.chassisStyle=="vintage-synth"){
      // Rotate each solid control as a rigid piece about its footprint center.
      // Printed lettering has no Part; warp its very thin surface ink along
      // the SAME eased roof profile without displacing its chosen position.
      for(size_t i=begin;i<vertices.size();++i){
        Vec3& v=vertices[i].p;
        const double origin=part?(part->z+part->d*.5):v.z;
        const double a=vintageAngleAt(l,origin),sn=sin(a),cs=cos(a);
        const double dy=v.y-deck,dz=v.z-origin;
        const double lift=vintageLiftAt(l,origin);
        v.y=deck+lift+dy*cs-dz*sn+.45;
        v.z=origin+dy*sn+dz*cs;
      }
    }else{
      const double hinge=styleFrontZ(l);
      if(hinge>0.0)inclinePanelMesh(begin,hinge,deck,styleSlope(l),.45);
    }
  }
  // The actual roof follows the same transform as every physical control.
  // The original lower chassis and wheels remain a stationary base underneath.
  // MIDREATION_PHASE3B6_REFINEMENTS_V1
  void renderStyleDeckAssembly(const Layout& l,const Part& body,double deck){
    if(!hasStyleDeck(l))return;
    const double x=body.x,z=body.z,w=body.w,d=body.d;
    const bool keyboard=l.spec.keys>0;
    const double rear=z+(keyboard?10.:5.);
    const double front=keyboard?styleFrontZ(l):z+d-5.;
    const double oldM=currentMetal,oldR=currentRoughness,oldS=currentSurface;
    const auto surface=chassisStyle(l.spec);
    currentMetal=surface.metal;currentRoughness=surface.rough;
    currentSurface=surface.kind;
    const Vec3 paint=color(body.color),side=shade(paint,.81);
    if(front-rear<20.||w<45.){
      currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
      return;
    }
    if(l.spec.chassisStyle=="elevated-controller"){
      const double lift=styleElevation(l);
      // Unlike the old riser, the core reaches into BOTH end caps and all
      // the way to their REAR line; no lateral/rear daylight remains.
      const double left=x+4.1,right=x+w-4.1,back=z+3.5;
      const double top=deck+lift-.18;
      roundedPrism(left,deck-3.0,back,right-left,top-(deck-3.0),
                   front-back,2.2,.45,side);
      // This finished roof is below the printed text and control bases.
      roundedPrism(left+.35,top-.15,back+.35,right-left-.7,.25,
                   front-back-.7,1.8,.1,shade(paint,1.05));
      // Long continuous side seams reinforce the intentionally raised case.
      currentSurface=0.;currentMetal=.46;currentRoughness=.46;
      for(double xx:{left+1.,right-2.2})
        roundedPrism(xx,deck-1.8,back+2.,1.2,lift+.85,
                     front-back-4.,.35,.16,shade(paint,.67));
    }else if(l.spec.chassisStyle=="vintage-synth"){
      // A smooth variable-slope roof, tessellated into real curved strips.
      // Every segment has closed left/right support walls down to the
      // original shell. This replaces the tall, straight triangular wedge.
      const double left=x+4.1,right=x+w-4.1,bottom=deck-3.0;
      const double sealedRear=z+3.5; // close the back-to-roof transition
      const int slices=32;
      for(int i=0;i<slices;++i){
        const double z0=sealedRear+(front-sealedRear)*i/slices;
        const double z1=sealedRear+(front-sealedRear)*(i+1)/slices;
        const double y0=deck+vintageLiftAt(l,z0)+.16;
        const double y1=deck+vintageLiftAt(l,z1)+.16;
        quad({left,y0,z0},{right,y0,z0},{right,y1,z1},
             {left,y1,z1},shade(paint,1.055));
        quad({left,bottom,z0},{left,y0,z0},{left,y1,z1},
             {left,bottom,z1},shade(side,.91));
        quad({right,bottom,z0},{right,bottom,z1},{right,y1,z1},
             {right,y0,z0},shade(side,.74));
      }
      const double yr=deck+vintageLiftAt(l,sealedRear)+.16;
      const double yf=deck+vintageLiftAt(l,front)+.16;
      quad({left,bottom,sealedRear},{right,bottom,sealedRear},{right,yr,sealedRear},
           {left,yr,sealedRear},shade(side,.74));
      quad({left,bottom,front},{left,yf,front},{right,yf,front},
           {right,bottom,front},shade(side,.83));
    }else{
      // MIDREATION_PHASE3B7_WORKSTATION_STAGE_V1
      // MX88 workstation: a gentle existing 3-degree control slope, plus
      // an explicitly OVERHANGING REAR HOUSING (22 mm fore/aft shoulder).
      // The rest of the deck, controls and labeling keep the same transform.
      const double left=x+4.3,right=x+w-4.3,deg=styleSlope(l);
      const double a=deg*PI/180.;
      const double deckRear=z+23.0;
      const double rise=(front-deckRear)*sin(a);
      const double projectedRear=front+(deckRear-front)*cos(a);
      const size_t begin=vertices.size();
      roundedPrism(left,deck-.25,deckRear,right-left,.20,front-deckRear,
                   2.8,.075,shade(paint,1.065));
      inclinePanelMesh(begin,front,deck,deg,.45);
      const double bottom=deck-3.,topBack=deck+rise+.34,topFront=deck+.34;
      const Vec3 B0{left,bottom,projectedRear},B1{right,bottom,projectedRear};
      const Vec3 F0{left,bottom,front},F1{right,bottom,front};
      const Vec3 U0{left,topBack,projectedRear},U1{right,topBack,projectedRear};
      const Vec3 V0{left,topFront,front},V1{right,topFront,front};
      quad(B0,U0,U1,B1,shade(side,.79));
      quad(B1,U1,V1,F1,shade(side,.75));
      quad(B0,F0,V0,U0,shade(side,.93));
      quad(F0,F1,V1,V0,shade(side,.76));

      // V2: actual full-width rear housing, matching the end cheek profile.
      // The cheek's inner face is x+8.05 (0.55 + 7.5); do not overlap its
      // exterior skin. This prevents duplicate surfaces/z-fighting.
      const auto section=modernRearSection(z,front,deck);
      const double outerLeft=x+8.05,outerRight=x+w-8.05;
      auto point=[](const pair<double,double>& p,double xx)->Vec3{
        return {xx,p.second,p.first};
      };
      for(size_t i=1;i<section.size();++i){
        const auto& p0=section[i-1];const auto& p1=section[i];
        quad(point(p0,outerLeft),point(p1,outerLeft),
             point(p1,outerRight),point(p0,outerRight),shade(paint,1.00));
      }
      // The underside closes against the lower enclosure and the original
      // sloped deck. Its closure is inside the outer silhouette.
      const auto base=section.front(),top=section.back();
      const pair<double,double> inner{top.first,base.second};
      quad(point(base,outerLeft),point(base,outerRight),
           point(inner,outerRight),point(inner,outerLeft),shade(side,.80));
      quad(point(inner,outerLeft),point(inner,outerRight),
           point(top,outerRight),point(top,outerLeft),shade(side,.82));
    }
    currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
  }

  void renderHingedSynthPanel(const Layout& l,const Part& body,double deck){
    if(l.spec.synthPanel!="hinged" || !l.spec.keys)return;
    double keyBack=1e100;
    for(const Part &part:l.parts)
      if(part.type=="white_key")keyBack=min(keyBack,part.z);
    if(keyBack==1e100)return;
    const double hingeZ=keyBack-11.0;
    const double panelBack=body.z+9.0;
    // Keep the TOP of the moving plate behind the hinge at every angle.
    // A thicker, steeper plate needs a larger setback at its front edge.
    const double frontSetback=max(1.5,1.70*tan(l.spec.panelAngle*PI/180.)+.75);
    const double panelFront=hingeZ-frontSetback;
    const double span=panelFront-panelBack;
    if(span<17.)return;
    const double a=l.spec.panelAngle*PI/180.,co=cos(a),si=sin(a);
    const Vec3 chassis=color(body.color);
    const size_t start=vertices.size();
    // Plate is a genuinely tilted, chamfered mesh rather than a shader slope.
    roundedPrism(body.x+9.5,deck+.05,panelBack,body.w-19.0,1.65,span,
                 4.2,.65,shade(chassis,1.05));
    inclinePanelMesh(start,hingeZ,deck,l.spec.panelAngle);
    // MIDREATION_PHASE3_DECK_SIZING_V5: restrained manufactured plate trim.
    // These pieces follow the tilted panel and stay inside the hinge line;
    // no changes to the flat chassis, moving controls, or wheel apertures.
    const size_t edgeStart=vertices.size();
    const Vec3 edgeTint=shade(color("steel"),.56);
    roundedPrism(body.x+11.2,deck+1.71,panelBack+2.2,
                 body.w-22.4,.23,1.15,.35,.06,edgeTint);
    const double railDepth=max(1.,span-8.0);
    for(double px:{body.x+10.5,body.x+body.w-11.5})
      roundedPrism(px,deck+1.71,panelBack+3.8,
                   1.0,.22,railDepth,.33,.06,shade(chassis,.79));
    inclinePanelMesh(edgeStart,hingeZ,deck,l.spec.panelAngle);
    // MIDREATION_PHASE3_CLOSED_HINGE_V3
    // The V1 supports left a large see-through opening under the raised
    // plate. Close the entire rear and both ends with a continuous tapered
    // metal enclosure. Match the plate UNDERSIDE, not a guessed height, so
    // the skin has no visible rear seam at any supported hinge angle.
    const double backZ=hingeZ+(panelBack-hingeZ)*co+.05*si;
    const double backY=deck-(panelBack-hingeZ)*si+.05*co;
    const double frontZ=hingeZ+(panelFront-hingeZ)*co+.05*si;
    const double frontY=deck-(panelFront-hingeZ)*si+.05*co;
    // All the enclosure surfaces end AT OR BEHIND the hinge axis. Both
    // sidewalls fit inside the hinge barrel's left/right endpoints.
    const double left=body.x+9.5,right=body.x+body.w-9.5;
    const Vec3 shell=shade(chassis,.78);
    // Solid, full-width rear wall: eliminates the hole at the back.
    quad({left,deck,backZ},{right,deck,backZ},
         {right,backY,backZ},{left,backY,backZ},shade(shell,.91));
    // Integral tapered end cheeks: no triangular openings along either side.
    quad({left,deck,backZ},{left,backY,backZ},
         {left,frontY,frontZ},{left,deck,frontZ},shade(shell,.88));
    quad({right,deck,frontZ},{right,frontY,frontZ},
         {right,backY,backZ},{right,deck,backZ},shade(shell,.82));
    // The short front cap stops flush with the actual end of the moving plate.
    // It is tucked just behind the stationary hinge barrel.
    quad({left,deck,frontZ},{right,deck,frontZ},
         {right,frontY,frontZ},{left,frontY,frontZ},shade(shell,.72));
    // Metal hinge axis is separate geometry, fixed to the stationary body.
    const Vec3 metal=shade(color("steel"),.76);
    rod({body.x+9.,deck+1.1,hingeZ},
        {body.x+body.w-9.,deck+1.1,hingeZ},1.7,1.7,metal,12);
    for(double px:{body.x+13.,body.x+body.w-13.})
      rod({px,deck+.6,hingeZ},{px+2.0,deck+.6,hingeZ},2.2,2.2,
          shade(metal,.75),12);
  }
  double synthHingeZ(const Layout& l)const{
    double back=1e100;
    for(const Part &p:l.parts)if(p.type=="white_key")back=min(back,p.z);
    return back==1e100?0.:back-11.0;
  }

  // MIDREATION_PHASE3_SPACE_HINGE_V4
  // Truncate the rigid lower case at the projected rear edge of the tilted
  // plate. The controller coordinates themselves stay in panel-local space
  // and rotate onto the same raised surface; they must NOT be compressed.
  Part hingedOuterShell(const Layout& l,const Part& original)const{
    if(l.spec.synthPanel!="hinged" || !l.spec.keys)return original;
    const double pivot=synthHingeZ(l);
    const double a=l.spec.panelAngle*PI/180.;
    const double backLocal=original.z+9.0;
    const double projectedBack=pivot+(backLocal-pivot)*cos(a)+.05*sin(a);
    // Leave a sub-millimeter overlap to eliminate rear hairline seams.
    const double rear=max(original.z+1.0,projectedBack-.75);
    if(rear>=original.z+original.d-35.)return original;
    Part shell=original;
    shell.z=rear;
    shell.d=original.z+original.d-rear;
    return shell;
  }


  // Wheel pocket geometry uses the same rigid frame for the cut, liner and wheel.
  // Dedicated side-strip wheels stay on the fixed housing; deck wheels follow
  // the hinged / inclined / elevated control surface like the other controls.
  struct WheelFrame {
    double y,z,co,si,deck,cz;
    Vec3 local(Vec3 p)const{
      double dy=p.y-y,dz=p.z-z;
      return {p.x,deck+dy*co+dz*si,cz-dy*si+dz*co};
    }
    Vec3 world(Vec3 p)const{
      double dy=p.y-deck,dz=p.z-cz;
      return {p.x,y+dy*co-dz*si,z+dy*si+dz*co};
    }
  };
  WheelFrame wheelFrame(const Layout& l,const Part& p,double deck)const{
    const double cz=p.z+p.d*.5;
    WheelFrame f{deck,cz,1.,0.,deck,cz};
    if(wheelStrip(l.spec))return f;
    auto incline=[&](double pivot,double a,double lift){
      f.co=cos(a);f.si=sin(a);
      f.y=deck+lift*f.co-(cz-pivot)*f.si;
      f.z=pivot+lift*f.si+(cz-pivot)*f.co;
    };
    if(l.spec.synthPanel=="hinged"&&l.spec.keys)
      incline(synthHingeZ(l),l.spec.panelAngle*PI/180.,1.8);
    else if(l.spec.chassisStyle=="modern-workstation"&&l.spec.keys)
      incline(styleFrontZ(l),styleSlope(l)*PI/180.,.45);
    else if(l.spec.chassisStyle=="vintage-synth"&&l.spec.keys){
      const double a=vintageAngleAt(l,cz);
      f.co=cos(a);f.si=sin(a);f.y=deck+vintageLiftAt(l,cz)+.45;
    }else if(l.spec.chassisStyle=="elevated-controller")f.y+=styleElevation(l);
    return f;
  }
  void transformWheelMesh(size_t first,const WheelFrame& f){
    for(size_t i=first;i<vertices.size();++i){
      Vertex& v=vertices[i];v.p=f.world(v.p);
      const double ny=v.n.y,nz=v.n.z;
      v.n.y=ny*f.co-nz*f.si;v.n.z=ny*f.si+nz*f.co;
    }
  }
  // Subtract an open-topped rectangular pocket from ALL housing layers.
  // Preserve the original normals/materials and clip triangles at exact
  // aperture edges rather than deleting whole intersecting triangles.
  void cutWheelPocket(size_t first,const Layout& l,const Part& p,double deck){
    const auto f=wheelFrame(l,p,deck);
    const double cx=p.x+p.w*.5,cz=p.z+p.d*.5,sw=wheelSlotWidth(l.spec);
    const double xa=cx-sw*.5,xb=cx+sw*.5,za=cz-WHEEL_SLOT_DEPTH*.5,zb=cz+WHEEL_SLOT_DEPTH*.5;
    auto dist=[&](const Vertex& v,int k){
      const Vec3 q=f.local(v.p);
      switch(k){case 0:return q.x-xa;case 1:return xb-q.x;
        case 2:return q.z-za;case 3:return zb-q.z;
        default:return q.y-(deck-WHEEL_RECESS);}
    };
    vector<Vertex> original(vertices.begin()+first,vertices.end());
    vertices.resize(first);faceCount-=int(original.size()/3);
    auto emit=[&](const vector<Vertex>& poly){
      for(size_t i=1;i+1<poly.size();++i){
        const Vec3 a=poly[0].p,b=poly[i].p,c=poly[i+1].p;
        const Vec3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
        const Vec3 n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
        if(n.x*n.x+n.y*n.y+n.z*n.z<1e-18)continue;
        vertices.push_back(poly[0]);vertices.push_back(poly[i]);vertices.push_back(poly[i+1]);++faceCount;
      }
    };
    for(size_t i=0;i+2<original.size();i+=3){
      const Vertex& a=original[i];const Vertex& b=original[i+1];const Vertex& c=original[i+2];
      bool outside=false;
      for(int k=0;k<5;++k)if(dist(a,k)<=0.&&dist(b,k)<=0.&&dist(c,k)<=0.){outside=true;break;}
      if(outside){vertices.push_back(a);vertices.push_back(b);vertices.push_back(c);++faceCount;continue;}
      vector<Vertex> inside{a,b,c};
      for(int k=0;k<5&&!inside.empty();++k){
        vector<Vertex> keep,discard;
        Vertex prev=inside.back();double da=dist(prev,k);
        for(const Vertex& next:inside){
          const double db=dist(next,k);
          if((da>=0.)!=(db>=0.)){
            const double t=da/(da-db);Vertex q=prev;
            q.p={prev.p.x+(next.p.x-prev.p.x)*t,prev.p.y+(next.p.y-prev.p.y)*t,prev.p.z+(next.p.z-prev.p.z)*t};
            keep.push_back(q);discard.push_back(q);
          }
          if(db>=0.)keep.push_back(next);else discard.push_back(next);
          prev=next;da=db;
        }
        emit(discard);inside.swap(keep);
      }
    }
  }
  void renderWheelSection(const Layout& l,const Part& p,double deck){
    const auto f=wheelFrame(l,p,deck);const size_t first=vertices.size();
    const double cx=p.x+p.w*.5,cz=p.z+p.d*.5;
    const double sw=wheelSlotWidth(l.spec),sd=WHEEL_SLOT_DEPTH;
    // Slight inset avoids coplanar faces against the existing pod's cut walls.
    const double xa=cx-sw*.5+.045,xb=cx+sw*.5-.045,za=cz-sd*.5+.045,zb=cz+sd*.5-.045;
    const double floor=deck-WHEEL_RECESS+.05,top=deck;
    const double oldM=currentMetal,oldR=currentRoughness,oldS=currentSurface;
    currentMetal=.02;currentRoughness=.78;currentSurface=0.;
    const Vec3 dark=shade(color("black"),.53);
    quad({xa,floor,za},{xa,floor,zb},{xb,floor,zb},{xb,floor,za},dark);
    quad({xa,floor,za},{xa,top,za},{xa,top,zb},{xa,floor,zb},dark);
    quad({xb,floor,za},{xb,floor,zb},{xb,top,zb},{xb,top,za},dark);
    quad({xa,floor,za},{xb,floor,za},{xb,top,za},{xa,top,za},dark);
    quad({xa,floor,zb},{xa,top,zb},{xb,top,zb},{xb,floor,zb},dark);
    currentMetal=.48;currentRoughness=.47;
    const Vec3 rim=shade(color("steel"),.57);
    // Four thin edge trims; no plate across the opening.
    const double rx=cx-sw*.5,rz=cz-sd*.5,lip=.65;
    roundedPrism(rx-lip,deck+.02,rz-lip,lip,.28,sd+2*lip,.2,.05,rim);
    roundedPrism(rx+sw,deck+.02,rz-lip,lip,.28,sd+2*lip,.2,.05,rim);
    roundedPrism(rx,deck+.02,rz-lip,sw,.28,lip,.2,.05,rim);
    roundedPrism(rx,deck+.02,rz+sd,sw,.28,lip,.2,.05,rim);
    const bool metal=l.spec.wheelStyle=="metallic";
    const double thickness=wheelGripWidth(l.spec),centerY=deck-2.5;
    currentMetal=metal?.88:.025;currentRoughness=metal?.27:.58;
    verticalWheel(cx,centerY,cz,WHEEL_RADIUS,thickness,
                  metal?shade(color("silver"),.98):shade(color("black"),1.45),metal);
    const double mark=thickness*.30;
    currentMetal=metal?.12:.02;currentRoughness=.5;
    rod({cx-mark,centerY+WHEEL_RADIUS+.30,cz},{cx+mark,centerY+WHEEL_RADIUS+.30,cz},
        .23,.23,metal?color("dark"):color("ivory"),8);
    transformWheelMesh(first,f);
    currentMetal=oldM;currentRoughness=oldR;currentSurface=oldS;
  }

  void build(const Layout &l){
    angle=l.spec.tilt*PI/180.;
    modernRearV2Active=modernRearProfile(l);
    modernRearInputsActive=modernRearInputs(l);
    const double deck = l.spec.keys ? CONTROL_DECK_HEIGHT : DECK_HEIGHT;
    string keyProfile=l.spec.keyAction;
    if(keyProfile=="synth"||keyProfile=="unweighted"||keyProfile=="synth-action"||keyProfile=="waterfall")keyProfile="waterfall";
    else if(keyProfile=="weighted"||keyProfile=="hammer"||keyProfile=="hammer-action")keyProfile="weighted";
    else keyProfile="semi-weighted";
    int index=0;
    for(const Part&p:l.parts){
      const size_t partStart=vertices.size();
      auto c=color(p.color);double x=p.x,z=p.z,w=p.w,d=p.d;
      double cx=x+w*.5,cz=z+d*.5;
      // Keep per-object material identity through OBJ export. These values
      // are not guessed from color: metal/rubber/ivory have different surfaces.
      currentMetal=.10;currentRoughness=.38;currentSurface=0.;
      if(p.type=="body") {const auto surface=chassisStyle(l.spec);currentMetal=surface.metal;currentRoughness=surface.rough;currentSurface=surface.kind;}
      else if(p.type=="white_key") {currentMetal=.01;currentRoughness=.24;}
      else if(p.type=="black_key") {currentMetal=.01;currentRoughness=.36;}
      else if(p.type=="knob" || p.type=="switch" || p.type=="footswitch")
        {currentMetal=.77;currentRoughness=.24;}
      else if(p.type=="fader" || p.type=="port")
        {currentMetal=.63;currentRoughness=.30;}
      else if(p.type=="pad") {currentMetal=.005;currentRoughness=.71;}
      else if(p.type=="display" || p.type=="xypad")
        {currentMetal=.04;currentRoughness=.12;}
      else if(p.type=="button" || p.type=="clicky" || p.type=="wheel")
        {currentMetal=.025;currentRoughness=.40;}
      if(p.type=="body"){
        // V4: trim ONLY the rigid hinged shell, not the flat version and
        // not the moving panel's original component-space coordinates.
        const Part shell=hingedOuterShell(l,p);
        renderChassis(l,shell,c,deck);
        renderStyleDeckAssembly(l,p,deck);
        if(modernRearProfile(l))renderModernRearInputs(l,shell);
        else renderRearAssembly(l,shell);
        const size_t labelStart=vertices.size();
        renderPrintedLabels(l,p,deck);
        if(l.spec.synthPanel=="hinged")
          inclinePanelMesh(labelStart,synthHingeZ(l),deck,l.spec.panelAngle,1.8);
        transformStyleDeck(labelStart,l,deck);
        renderEndPanels(l,shell,deck);
        currentSurface=0.; // fasteners and trim keep their own optical values
        cgiHousingDetails(l,shell,deck);
        photorealDetails(l,shell,deck);
        renderHingedSynthPanel(l,p,deck);
        renderModernWorkstation(l,p,deck);
        renderPhase3BStyles(l,p,deck);
        renderPhase3CManufacture(l,p,deck);
        renderRearBrand(l,shell,deck,partStart);
        for(const Part& wheel:l.parts)if(wheel.type=="wheel")cutWheelPocket(partStart,l,wheel,deck);
      }else if(premiumControl(p,deck)){
        // Component was generated by the footprint-safe physical mesh builder.
      }else if(p.type=="wheel"){
        renderWheelSection(l,p,deck);
      }else if(p.type=="white_key")keyWhite(p,keyProfile);
      else if(p.type=="black_key")keyBlack(p,keyProfile);
      else roundedPrism(x,deck,z,w,p.h,d,1.5,.5,c);

      if(l.spec.synthPanel=="hinged" && p.type!="body" &&
         p.type!="wheel" && p.type!="white_key" && p.type!="black_key")
        inclinePanelMesh(partStart,synthHingeZ(l),deck,l.spec.panelAngle,1.8);
      if(p.type!="body"&&p.type!="wheel"&&p.type!="white_key"&&p.type!="black_key")
        transformStyleDeck(partStart,l,deck,&p);
      ++index;
    }
  }
  void obj(const string&path)const{
    ofstream o(path);if(!o)throw runtime_error("Cannot write OBJ: "+path);
    o<<"# Midreation C++ procedural OBJ; units=mm; vertex colors embedded\n";
    if(modernRearV2Active)o<<"# MIDREATION_MODERN_REAR_PROFILE_V2\n";
    if(modernRearInputsActive)o<<"# MIDREATION_MODERN_REAR_INPUTS_V1; lower-right recessed bank\n";
    if(rearBrandRendered)o<<"# MIDREATION_REAR_BRANDING_V1; rear-view left surface ink\n";
    o<<fixed<<setprecision(4);
    double ca=cos(angle),sa=sin(angle);
    for(auto v:vertices){double yy=v.p.y*ca+v.p.z*sa,zz=-v.p.y*sa+v.p.z*ca;
      o<<"v "<<v.p.x<<' '<<yy<<' '<<zz<<' '<<v.c.x<<' '<<v.c.y<<' '<<v.c.z<<" #mr "<<v.metal<<' '<<v.roughness<<' '<<v.surface<<'\n';
    }
    for(size_t i=0;i<vertices.size();i+=3)o<<"f "<<i+1<<' '<<i+2<<' '<<i+3<<'\n';
  }
};
void svg(const Layout &l,const string &path){
  ofstream f(path);double w=l.spec.width,d=l.spec.depth;
  f<<"<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"-18 -18 "<<w+36<<' '<<d+36<<"\">\n";
  f<<"<rect x=\"-18\" y=\"-18\" width=\""<<w+36<<"\" height=\""<<d+36<<"\" fill=\"#f4f7fb\"/>\n";
  for(const Part&p:l.parts){
    const string c=css(p.color);double x=p.x,z=p.z,ww=p.w,dd=p.d,cx=x+ww*.5,cz=z+dd*.5;
    if(p.type=="body"){
      f<<"<rect x=\"0\" y=\"3\" width=\""<<w<<"\" height=\""<<d<<"\" rx=\"11\" fill=\"#c8d0df\"/>\n";
      f<<"<rect x=\"0\" y=\"0\" width=\""<<w<<"\" height=\""<<d<<"\" rx=\"11\" fill=\""<<c<<"\" stroke=\"#aab6c9\" stroke-width=\"1.2\"/>\n";
      const string sideStyle=panelStyle(l.spec.panels);
      if(sideStyle!="matching")for(double px:{0.,w-5.})
        f<<"<rect x=\""<<px<<"\" y=\"3.5\" width=\"5\" height=\""<<d-7.<<"\" rx=\"1\" fill=\""<<endPanelColor(sideStyle)<<"\"/>\n";
      for(double px:{10.,w-10.})for(double zz:{10.,d-10.})f<<"<circle cx=\""<<px<<"\" cy=\""<<zz<<"\" r=\"1.35\" fill=\"#96a0ae\"/>\n";
    }else if(p.type=="knob"){
      double r=min(ww,dd)*.5;
      f<<"<circle cx=\""<<cx<<"\" cy=\""<<cz<<"\" r=\""<<r<<"\" fill=\"#313a49\" stroke=\"#9cabbc\" stroke-width=\".9\"/>\n";
      f<<"<circle cx=\""<<cx<<"\" cy=\""<<cz<<"\" r=\""<<r*.68<<"\" fill=\""<<c<<"\" stroke=\"#202d3f\" stroke-width=\".5\"/>\n";
      f<<"<line x1=\""<<cx<<"\" y1=\""<<cz-r*.25<<"\" x2=\""<<cx<<"\" y2=\""<<cz-r*.60<<"\" stroke=\"#ffffff\" stroke-width=\"1.3\"/>\n";
    }else if(p.type=="fader"){
      const auto fg=faderGeometry(ww,dd);
      const double slotW=ww*.32,slotZ=cz-fg.slotD*.5;
      f<<"<rect x=\""<<x<<"\" y=\""<<z<<"\" width=\""<<ww<<"\" height=\""<<dd<<"\" rx=\"1.3\" fill=\"#626c79\"/>\n";
      f<<"<rect x=\""<<cx-slotW*.5<<"\" y=\""<<slotZ<<"\" width=\""<<slotW<<"\" height=\""<<fg.slotD<<"\" rx=\""<<min(1.3,slotW*.25)<<"\" fill=\"#202838\"/>\n";
      for(int i=0;i<=10;++i){
        const double zz=z+fg.end+fg.travel*i/10.,len=ww*(i%5==0?.19:.11);
        for(double xx:{x+ww*.02,x+ww*.98-len})
          f<<"<rect x=\""<<xx<<"\" y=\""<<zz<<"\" width=\""<<len<<"\" height=\""<<min(.45,dd*.025)<<"\" fill=\"#c4c9d0\"/>\n";
      }
      f<<"<rect x=\""<<cx-fg.capW*.5<<"\" y=\""<<cz-fg.capD*.5<<"\" width=\""<<fg.capW<<"\" height=\""<<fg.capD<<"\" rx=\""<<min(2.,fg.capD*.22)<<"\" fill=\"#3b4454\"/>\n";
      f<<"<rect x=\""<<cx-fg.capW*.39<<"\" y=\""<<cz-fg.capD*.33<<"\" width=\""<<fg.capW*.78<<"\" height=\""<<fg.capD*.66<<"\" rx=\""<<fg.capD*.15<<"\" fill=\""<<c<<"\"/>\n";
    }else if(p.type=="pad"){
      const double m=min(ww,dd),rim=m*.065;
      f<<"<rect x=\""<<x<<"\" y=\""<<z<<"\" width=\""<<ww<<"\" height=\""<<dd<<"\" rx=\""<<m*.12<<"\" fill=\""<<css(padBorder(p.color))<<"\"/>\n";
      f<<"<rect x=\""<<x+rim<<"\" y=\""<<z+rim<<"\" width=\""<<ww-2*rim<<"\" height=\""<<dd-2*rim<<"\" rx=\""<<m*.12<<"\" fill=\""<<c<<"\"/>\n";
    }else if(p.type=="clicky"||p.type=="button"){
      double radius=p.type=="pad"?3.3:2.4;
      f<<"<rect x=\""<<x<<"\" y=\""<<z+1<<"\" width=\""<<ww<<"\" height=\""<<dd<<"\" rx=\""<<radius<<"\" fill=\"#3b4555\"/>\n";
      f<<"<rect x=\""<<x+1<<"\" y=\""<<z<<"\" width=\""<<ww-2<<"\" height=\""<<dd-2<<"\" rx=\""<<radius<<"\" fill=\""<<c<<"\" stroke=\"#ffffff\" stroke-opacity=\".35\"/>\n";
    }else if(p.type=="display"||p.type=="xypad"){
      f<<"<rect x=\""<<x<<"\" y=\""<<z<<"\" width=\""<<ww<<"\" height=\""<<dd<<"\" rx=\"3\" fill=\"#131c2b\" stroke=\"#8799af\"/>\n";
      const double inset=p.type=="display"?min(ww,dd)*.075:4.;
      f<<"<rect x=\""<<x+inset<<"\" y=\""<<z+inset<<"\" width=\""<<ww-2*inset<<"\" height=\""<<dd-2*inset<<"\" rx=\"1.6\" fill=\"#123c50\"/>\n";
      if(p.type=="display")for(int i=0;i<5;i++)f<<"<rect x=\""<<x+9+i*(ww-18)/6<<"\" y=\""<<z+dd*.38<<"\" width=\"2\" height=\""<<dd*.32*(.4+(i%3)*.2)<<"\" fill=\"#59d9dd\"/>\n";
    }else if(p.type=="footswitch"||p.type=="switch"||p.type=="joystick"||p.type=="led"){
      double r=min(ww,dd)*.43;
      f<<"<circle cx=\""<<cx<<"\" cy=\""<<cz<<"\" r=\""<<r<<"\" fill=\"#4b5667\" stroke=\"#8394a8\"/>\n";
      f<<"<circle cx=\""<<cx<<"\" cy=\""<<cz<<"\" r=\""<<r*.60<<"\" fill=\""<<c<<"\"/>\n";
    }else if(p.type=="wheel"){
      const double sw=wheelSlotWidth(l.spec),grip=wheelGripWidth(l.spec);
      const bool metal=l.spec.wheelStyle=="metallic";
      f<<"<rect x=\""<<cx-sw*.5-.65<<"\" y=\""<<cz-WHEEL_SLOT_DEPTH*.5-.65<<"\" width=\""<<sw+1.3<<"\" height=\""<<WHEEL_SLOT_DEPTH+1.3<<"\" rx=\"1\" fill=\"#555b65\"/>\n";
      f<<"<rect x=\""<<cx-sw*.5<<"\" y=\""<<cz-WHEEL_SLOT_DEPTH*.5<<"\" width=\""<<sw<<"\" height=\""<<WHEEL_SLOT_DEPTH<<"\" rx=\"1\" fill=\"#111319\"/>\n";
      f<<"<rect x=\""<<cx-grip*.5<<"\" y=\""<<cz-WHEEL_RADIUS<<"\" width=\""<<grip<<"\" height=\""<<2*WHEEL_RADIUS<<"\" rx=\"1.5\" fill=\""<<(metal?"#c1c5d0":"#353940")<<"\"/>\n";
      for(int j=-4;j<=4;++j)f<<"<line x1=\""<<cx-grip*.42<<"\" x2=\""<<cx+grip*.42<<"\" y1=\""<<cz+j*2.2<<"\" y2=\""<<cz+j*2.2<<"\" stroke=\""<<(metal?"#777d88":"#686e77")<<"\" stroke-width=\".45\"/>\n";
    }else if(p.type=="white_key"){
      const string mode=l.spec.keyAction;
      const bool waterfall=(mode=="synth"||mode=="synth-action"||mode=="unweighted"||mode=="waterfall");
      f<<"<rect x=\""<<x<<"\" y=\""<<z<<"\" width=\""<<ww<<"\" height=\""<<dd<<"\" rx=\""<<(waterfall?1.9:1.1)<<"\" fill=\""<<c<<"\" stroke=\"#a8adb4\" stroke-width=\".55\"/>\n";
      if(!waterfall){
        // A thin front-apron seam is visible on piano-style keycaps but not waterfall keys.
        f<<"<line x1=\""<<x+.5<<"\" x2=\""<<x+ww-.5<<"\" y1=\""<<z+dd-5<<"\" y2=\""<<z+dd-5<<"\" stroke=\"#a8acb3\" stroke-width=\".65\"/>\n";
      }
    }else if(p.type=="black_key"){
      f<<"<rect x=\""<<x<<"\" y=\""<<z<<"\" width=\""<<ww<<"\" height=\""<<dd<<"\" rx=\"2.1\" fill=\"#191b21\" stroke=\"#090c12\" stroke-width=\".5\"/>\n";
      f<<"<line x1=\""<<x+2<<"\" y1=\""<<z+2<<"\" x2=\""<<x+ww-2<<"\" y2=\""<<z+2<<"\" stroke=\"#646772\" stroke-opacity=\".6\"/>\n";
    }else{
      f<<"<rect x=\""<<x<<"\" y=\""<<z<<"\" width=\""<<ww<<"\" height=\""<<dd<<"\" rx=\"1.6\" fill=\""<<c<<"\" stroke=\"#8090aa\" stroke-width=\".6\"/>\n";
    }
  }
  f<<"</svg>\n";
}
void json(const Layout &l,const Mesh &mesh,const string &path){
  ofstream o(path);if(!o)throw runtime_error("Cannot write JSON: "+path);
  o<<fixed<<setprecision(3);
  o<<"{\"kind\":\""<<jsonEscape(l.spec.kind)<<"\",\"width\":"<<l.spec.width<<",\"depth\":"<<l.spec.depth<<",\"tilt\":"<<l.spec.tilt;
  string profile=l.spec.keyAction;
  if(profile=="synth"||profile=="synth-action"||profile=="unweighted"||profile=="waterfall")profile="waterfall";
  else if(profile=="weighted"||profile=="hammer"||profile=="hammer-action")profile="weighted";
  else profile="semi-weighted";
  o<<",\"material\":\""<<jsonEscape(l.spec.material)<<"\",\"bodyColor\":\""<<jsonEscape(l.spec.color)<<"\",\"variant\":"<<l.id;
  o<<",\"brandPosition\":\""<<jsonEscape(l.spec.brandPosition)<<"\"";
  o<<",\"rearBrand\":"<<(l.spec.rearBrand?"true":"false");
  o<<",\"rearBrandRendered\":"<<(mesh.rearBrandRendered?"true":"false");
  o<<",\"brand\":\""<<jsonEscape(l.spec.brand)<<"\",\"printedLabels\":"<<(l.spec.printLabels?"true":"false");
  o<<",\"rearIO\":\""<<jsonEscape(l.spec.rearIO)<<"\"";
  o<<",\"synthPanel\":\""<<jsonEscape(l.spec.synthPanel)<<"\"";
  o<<",\"panelAngle\":"<<l.spec.panelAngle;
  o<<",\"chassisStyle\":\""<<jsonEscape(l.spec.chassisStyle)<<"\"";
  o<<",\"deckElevation\":\""<<jsonEscape(l.spec.deckElevation)<<"\"";
  o<<",\"manufacturing\":\""<<jsonEscape(l.spec.manufacturing)<<"\"";
  o<<",\"finish\":\""<<jsonEscape(l.spec.finish)<<"\",\"sidePanels\":\""<<panelStyle(l.spec.panels)<<"\"";
  o<<",\"keyAction\":\""<<jsonEscape(l.spec.keyAction)<<"\",\"keycapProfile\":\""<<profile<<"\"";
  o<<",\"cgi\":{\"cornerRadius\":"<<l.spec.caseRadius
   <<",\"keybedOverhang\":"<<l.spec.keybedOverhang<<"}";
  if(l.spec.keys){
    o<<",\"keybed\":{\"exposedWhiteKeyLength\":"<<exposedWhiteKeyLength(l.spec)
     <<",\"physicalWhiteKeyLength\":"<<keyboardKeyDepth(l.spec)
     <<",\"recommendedAutoDepth\":"<<max(keyboardProfile(l.spec.keyAction).minimumDepth,keyboardKeyDepth(l.spec)+79.)
     <<",\"whiteWidth\":"<<WHITE_KEY_WIDTH<<",\"whiteHeight\":"<<WHITE_KEY_HEIGHT
     <<",\"whitePitch\":"<<WHITE_KEY_PITCH<<",\"exposedBlackKeyLength\":"<<BLACK_KEY_LENGTH
     <<",\"blackWidth\":"<<BLACK_KEY_WIDTH<<",\"blackRise\":"<<BLACK_KEY_RISE
     <<",\"trayHeight\":"<<KEYBED_DECK_HEIGHT<<",\"controlDeckHeight\":"<<CONTROL_DECK_HEIGHT<<"}";
  }
  if(l.spec.keys){
    const double usable=max(0.,l.spec.depth-keyboardKeyDepth(l.spec)-44.);
    o<<",\"controlDeck\":{\"requestedUsableDepth\":"<<l.spec.controlDeckDepth
     <<",\"actualUsableDepth\":"<<usable
     <<",\"mode\":\""<<(l.spec.controlDeckDepth>0.?"selected":"auto")<<"\"}";
  }
  o<<",\"wheelPlacement\":\""<<jsonEscape(l.spec.wheelPlacement)<<"\",\"wheelStyle\":\""<<jsonEscape(l.spec.wheelStyle)<<"\"";
  o<<",\"triangles\":"<<mesh.faceCount<<",\"parts\":[";
  for(size_t i=0;i<l.parts.size();i++){
    if(i)o<<',';
    auto &p=l.parts[i];
    o<<"{\"type\":\""<<jsonEscape(p.type)<<"\",\"group\":\""<<jsonEscape(p.group)<<"\",\"x\":"<<p.x<<",\"z\":"<<p.z<<",\"w\":"<<p.w<<",\"d\":"<<p.d<<",\"h\":"<<p.h<<",\"color\":\""<<css(p.color)<<"\"";
    if(p.type=="wheel")o<<",\"wheelRole\":\""<<(p.color=="cyan"?"pitch":"mod")<<"\",\"diameterMm\":"<<2*WHEEL_RADIUS<<",\"gripWidthMm\":"<<wheelGripWidth(l.spec);
    if(p.type=="knob")o<<",\"diameterMm\":"<<min(p.w,p.d);
    if(p.type=="fader")o<<",\"travelMm\":"<<faderGeometry(p.w,p.d).travel;
    if(p.type=="pad")o<<",\"borderColor\":\""<<css(padBorder(p.color))<<"\"";
    o<<"}";
  }
  o<<"],\"warnings\":[";for(size_t i=0;i<l.warnings.size();i++){if(i)o<<',';o<<'"'<<jsonEscape(l.warnings[i])<<'"';}
  o<<"]}\n";
}
int main(int argc,char**argv){
  if(argc<2){cerr<<"Usage: midi_generator <spec.board> [output_dir] [seed] [variants]\n";return 1;}
  try{
    string output=argc>2?argv[2]:"output";int seed=argc>3?stoi(argv[3]):7,variants=argc>4?stoi(argv[4]):3;
    if(variants<1||variants>12)throw runtime_error("Number of variations must be 1..12");
    fs::create_directories(output);Spec spec=parse(argv[1]);
    for(int n=0;n<variants;n++){
      Layout l(spec,seed+101*n,n+1);l.tryBuild();Mesh m;m.build(l);
      string name=output+"/design_"+to_string(n+1);
      m.obj(name+".obj");svg(l,name+".svg");json(l,m,name+".json");
      cout<<"Generated "<<name<<" ("<<l.parts.size()<<" parts, "<<m.faceCount<<" triangles, "<<l.spec.width<<"x"<<l.spec.depth<<" mm)\n";
    }
    for(auto &a:spec.advisories)cerr<<"Note: "<<a<<"\n";
  }catch(const exception &e){cerr<<"Error: "<<e.what()<<"\n";return 2;}
}
