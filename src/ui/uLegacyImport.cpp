// Read only the supported data fields from old game profiles. GPL-2.0-or-later.
#define NOMINMAX
#include <windows.h>
#include "uLegacyImport.h"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <locale>
#include <set>
#include <sstream>

namespace legacyimport {
namespace {
using Path = std::wstring;
const size_t maxEntries = 5000;
const size_t maxFileBytes = 1024 * 1024;
const std::set<Path> textureNames={L"dir_wall.png",L"rim_wall.png",L"floor.png",L"floor_a.png",L"floor_b.png",L"sky.png"};

Path wide(const std::string& s) {
    if(s.empty()) return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    if(!n) return {};
    Path out(n,0);
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),&out[0],n);
    return out;
}
std::string utf8(const Path& s) {
    if(s.empty()) return {};
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    if(!n) return {};
    std::string out(n,0);
    WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),&out[0],n,nullptr,nullptr);
    return out;
}
Path lower(Path s) {
    if(!s.empty()) CharLowerBuffW(&s[0],DWORD(s.size()));
    return s;
}
std::string upper(std::string s) {
    for(char& c:s) if(c>='a' && c<='z') c-=32;
    return s;
}
Path join(const Path& a,const Path& b) {
    if(a.empty() || b.empty()) return a+b;
    return a.back()==L'\\' ? a+b : a+L'\\'+b;
}
Path parent(const Path& path) {
    auto split=path.rfind(L'\\');
    return split==Path::npos ? Path() : path.substr(0,split);
}
Path base(const Path& path) {
    auto split=path.rfind(L'\\');
    return split==Path::npos ? path : path.substr(split+1);
}
Path absolute(const Path& path) {
    if(path.empty()) return {};
    DWORD n=GetFullPathNameW(path.c_str(),0,nullptr,nullptr);
    if(!n || n>32768) return {};
    std::vector<wchar_t> out(n);
    if(!GetFullPathNameW(path.c_str(),n,out.data(),nullptr)) return {};
    Path result(out.data());
    while(result.size()>3 && result.back()==L'\\') result.pop_back();
    return result;
}
bool directory(const Path& path) {
    DWORD attr=GetFileAttributesW(path.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && (attr&FILE_ATTRIBUTE_DIRECTORY) && !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
}
bool ignored(const Path& name) {
    return name.empty() || name.front()==L'.' || name==L"bak" || name==L"old" ||
        name==L"archive" || name==L"archives" || name.find(L"backup")!=Path::npos ||
        name.find(L"back-up")!=Path::npos || name.find(L".bak")!=Path::npos ||
        name==L"examples" || name==L"node_modules" || name==L"cache";
}
bool ends(const Path& s,const Path& suffix) {
    return s.size()>=suffix.size() && s.compare(s.size()-suffix.size(),suffix.size(),suffix)==0;
}
bool under(const Path& path,const Path& prefix) {
    return prefix.empty() || path==prefix ||
        (path.size()>prefix.size() && path.compare(0,prefix.size(),prefix)==0 && path[prefix.size()]==L'\\');
}
std::string readFile(const Path& path,size_t limit) {
    HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE) return {};
    BY_HANDLE_FILE_INFORMATION info{};
    std::string bytes;
    if(GetFileInformationByHandle(f,&info) && !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))
       && info.nFileSizeHigh==0 && info.nFileSizeLow>0 && info.nFileSizeLow<=limit) {
        bytes.resize(info.nFileSizeLow);
        DWORD done=0;
        if(!ReadFile(f,&bytes[0],info.nFileSizeLow,&done,nullptr) || done!=info.nFileSizeLow) bytes.clear();
    }
    CloseHandle(f);
    if(bytes.compare(0,3,"\xef\xbb\xbf")==0) bytes.erase(0,3);
    return bytes;
}
struct Index {
    Path root;
    std::map<Path,Path> files; // normalized relative name -> original absolute spelling
    size_t count=0;
    void scan(const Path& relative,int depth) {
        if(count>=maxEntries) return;
        WIN32_FIND_DATAW item{};
        HANDLE search=FindFirstFileW(join(join(root,relative),L"*").c_str(),&item);
        if(search==INVALID_HANDLE_VALUE) return;
        std::vector<Path> children;
        do {
            const Path name=item.cFileName;
            if(name==L"." || name==L"..") continue;
            ++count;
            if(item.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) continue;
            const Path path=join(relative,name),key=lower(name);
            if(item.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) {
                if(depth<5 && !ignored(key)) children.push_back(path);
            } else if(ends(key,L".cfg") || textureNames.count(key)) {
                files.emplace(lower(path),join(root,path));
            }
        } while(count<maxEntries && FindNextFileW(search,&item));
        FindClose(search);
        std::sort(children.begin(),children.end(),[](const Path& a,const Path& b) {
            auto rank=[](const Path& path) {
                Path name=lower(base(path));
                return name==L"profile" || name==L"config" || name==L"var" || name==L"textures" ? 0 : 1;
            };
            return rank(a)!=rank(b) ? rank(a)<rank(b) : a<b;
        });
        for(const auto& child:children) scan(child,depth+1);
    }
};

void note(Settings& result,const std::string& message) {
    if(std::find(result.notes.begin(),result.notes.end(),message)==result.notes.end()) result.notes.push_back(message);
}
bool integer(const std::string& s,int& result) {
    if(s.empty()) return false;
    char* end=nullptr;
    errno=0;
    long value=std::strtol(s.c_str(),&end,10);
    if(errno==ERANGE || end!=s.c_str()+s.size() || value<std::numeric_limits<int>::min() ||
       value>std::numeric_limits<int>::max()) return false;
    result=int(value);return true;
}
bool numeric(const std::string& s) {
    std::istringstream in(s);
    in.imbue(std::locale::classic());
    float n;
    return bool(in>>n) && in.eof() && std::isfinite(n);
}
bool cameraKey(const std::string& key) {
    static const std::set<std::string> globals={
        "CAMERA_VISIBILITY_RECOVERY_SPEED","CAMERA_VISIBILITY_WALL_DISTANCE","CAMERA_VISIBILITY_CLIP_SPEED",
        "CAMERA_VISIBILITY_EXTENSION","CAMERA_VISIBILITY_SIDESKEW","CAMERA_VISIBILITY_LOWER_WALL",
        "CAMERA_VISIBILITY_LOWER_WALL_SMART","CAMERA_IN_TURN_SPEED",
        "CAMERA_FOLLOW_START_X","CAMERA_FOLLOW_START_Y","CAMERA_FOLLOW_START_Z",
        "CAMERA_SMART_START_X","CAMERA_SMART_START_Y","CAMERA_SMART_START_Z",
        "CAMERA_FREE_START_X","CAMERA_FREE_START_Y","CAMERA_FREE_START_Z",
        "CAMERA_CUSTOM_BACK","CAMERA_CUSTOM_RISE","CAMERA_CUSTOM_BACK_FROMSPEED","CAMERA_CUSTOM_RISE_FROMSPEED",
        "CAMERA_CUSTOM_PITCH","CAMERA_CUSTOM_ZOOM","CAMERA_CUSTOM_TURN_SPEED","CAMERA_CUSTOM_TURN_SPEED_180",
        "CAMERA_GLANCE_BACK","CAMERA_GLANCE_RISE","CAMERA_GLANCE_BACK_FROMSPEED","CAMERA_GLANCE_RISE_FROMSPEED","CAMERA_GLANCE_PITCH",
        "CAMERA_SMART_DISTANCESCALE","CAMERA_SMART_MIN_DISTANCESCALE","CAMERA_SMART_MIN_DISTANCE","CAMERA_SMART_CYCLESPEED",
        "CAMERA_SMART_HEIGHT","CAMERA_SMART_DISTANCE","CAMERA_SMART_HEIGHT_EXTRA","CAMERA_SMART_HEIGHT_TURNING",
        "CAMERA_SMART_HEIGHT_GRINDING","CAMERA_SMART_HEIGHT_OBSTACLE","CAMERA_SMART_AVOID_FRONT","CAMERA_SMART_AVOID_FRONT2",
        "CAMERA_SMART_TURN_GRINDING","CAMERA_SMART_CENTER_POS_SMOOTH","CAMERA_SMART_CENTER_DIR_SMOOTH",
        "CAMERA_SMART_CENTER_LOOKAHEAD","CAMERA_SMART_CENTER_MAX_LOOKAHEAD"
    };
    if(globals.count(key)) return true;
    if(key.size()==13 && key.compare(0,10,"ALLOW_CAM_")==0)
        return key[10]>='1' && key[10]<='4' && key[11]=='_' && key[12]>='0' && key[12]<='6';
    if(key.empty() || key.back()<'1' || key.back()>'4') return false;
    static const std::set<std::string> personal={"CAMCENTER_","CAMWOBBLE_","START_CAM_","START_FOV_","SMART_GLANCE_CUSTOM_","AUTO_INCAM_"};
    return personal.count(key.substr(0,key.size()-1))!=0;
}
struct Range {double low,high;bool integral;};
// Local controls registered by rScreen, gMenus, gFloor, gCycle, ePlayer,
// eSound and the HUD. In particular none of the network rule commands
// (CYCLE_*, WALLS_*, CYCLE_SPEED, etc.) are inferred from their prefixes.
const std::map<std::string,Range>& preferenceRanges() {
    static const std::map<std::string,Range> ranges=[] {
        std::map<std::string,Range> result;
        auto add=[&](Range range,std::initializer_list<const char*> keys) {for(auto key:keys)result[key]=range;};
        add({0,1,true},{"RETROCYCLES_MENU_FONT_SIZE","AXES_INDICATOR","PREDICT_OBJECTS","PREDICT_WALLS","ALPHA_BLEND","SMOOTH_SHADING","TEXT_OUT","SHOW_FPS",
            "SHOW_RECORDING_TIME","HIGH_RIM","DITHER","UPPER_SKY","LOWER_SKY","SKY_WOBBLE","INFINITY_PLANE","LAG_O_METER","LAG_O_METER_USE_OLD",
            "TEXTURES_HI","KEEP_WINDOW_ACTIVE","SIMPLE_TRAIL","MOVIEPACK","EXPLOSION","SPARKS","WHITE_SPARKS","MOUSE_GRAB","PNG_SCREENSHOT",
            "SHOW_HUD","SHOW_FASTEST","SHOW_SCORE","SHOW_ALIVE","SHOW_PING","SHOW_SPEED","SHOW_BRAKE","SHOW_RUBBER","SHOW_TIME","SHOW_TIME_24",
            "FULLSCREEN","WRAP_MENU","FILTER_COLOR_STRINGS","FILTER_DARK_COLOR_STRINGS","RETROCYCLES_MENU_HINT","RETROCYCLES_RUBBER_VALUE","RETROCYCLES_BRAKE_VALUE","RETROCYCLES_LEGACY_UI","RETROCYCLES_MUTE","RETROCYCLES_SOUND_STYLE","SHOW_OWN_NAME"});
        add({0,3,true},{"FLOOR_DETAIL","ARMAGETRON_VSYNC","SOUND_QUALITY"});
        add({0,2,true},{"COLORDEPTH","ZDEPTH","USE_DISPLAYLISTS","SWAP_MODE"});
        add({-1,14,true},{"ARMAGETRON_SCREENMODE","ARMAGETRON_WINDOWSIZE"});
        add({0,16384,true},{"ARMAGETRON_SCREENMODE_W","ARMAGETRON_SCREENMODE_H","ARMAGETRON_WINDOWSIZE_W","ARMAGETRON_WINDOWSIZE_H"});
        add({1,16384,true},{"CUSTOM_SCREEN_WIDTH","CUSTOM_SCREEN_HEIGHT"});
        add({0.01,100,false},{"CUSTOM_SCREEN_ASPECT","HUD_MAX_WIDTH"});
        add({0,5,true},{"VIEWPORT_CONF"});
        add({0,10000,true},{"MAX_FPS","MAX_IN_RATE","MAX_OUT_RATE","PING_CHARITY"});
        add({-2,4,true},{"SOUND_BUFFER_SHIFT"});add({1,128,true},{"SOUND_SOURCES"});
        add({0,1,false},{"FLOOR_RED","FLOOR_GREEN","FLOOR_BLUE","MOVIEPACK_FLOOR_RED","MOVIEPACK_FLOOR_GREEN","MOVIEPACK_FLOOR_BLUE","FLOOR_MIRROR_INT"});
        add({0.001,10000,false},{"GRID_SIZE","GRID_SIZE_MOVIEPACK"});
        add({0,10000,false},{"LAG_O_METER_SCALE","LAG_O_METER_THRESHOLD","LAG_O_METER_BLEND","ARENA_WALL_SHADOW_SIZE","ARENA_WALL_SHADOW_SIDEDIST",
            "ARENA_WALL_SHADOW_NEAR","ARENA_WALL_SHADOW_DIST","FADEOUT_NAME_DELAY","CYCLE_BLINK_FREQUENCY"});
        add({0.1,8,false},{"RETROCYCLES_HUD_SCALE"});
        add({1,500,true},{"CONSOLE_COLUMNS","CONSOLE_ROWS","CONSOLE_ROWS_MAX"});add({0,100,true},{"CONSOLE_INDENT"});
        add({-2,2,false},{"CM_LOCY"});
        for(auto prefix:{"SPEED_GAUGE","BRAKE_GAUGE","RUBBER_GAUGE","SCORE","FASTEST","ALIVE","PING"}) {
            result[std::string(prefix)+"_SIZE"]={0,5,false};
            result[std::string(prefix)+"_LOCX"]={-2,2,false};result[std::string(prefix)+"_LOCY"]={-2,2,false};
        }
        for(int p=1;p<=4;++p) {
            const auto n=std::to_string(p);
            for(auto prefix:{"COLOR_R_","COLOR_G_","COLOR_B_"})result[prefix+n]={0,15,true};
            for(auto prefix:{"NAME_TEAM_AFTER_PLAYER_","SPECTATOR_MODE_","HIDE_IDENTITY_"})result[prefix+n]={0,1,true};
            result["FAV_NUM_PER_TEAM_PLAYER_"+n]={1,16,true};
        }
        return result;
    }();return ranges;
}
bool textPreference(const std::string& name) {
    if(name=="LANGUAGE_FIRST" || name=="LANGUAGE_SECOND")return true;
    for(int player=1;player<=4;++player) {
        const auto n=std::to_string(player);
        if(name=="PLAYER_"+n)return true;
        const auto prefix="INSTANT_CHAT_STRING_"+n+"_";
        if(name.compare(0,prefix.size(),prefix)==0) {
            int number;return integer(name.substr(prefix.size()),number) && number>=1 && number<=25 && name==prefix+std::to_string(number);
        }
    }
    return false;
}
bool preference(const std::string& name,const std::string& value) {
    if(textPreference(name)) {
        if(value.size()>512)return false;
        for(size_t i=0;i<value.size();++i) {
            const unsigned char c=value[i];
            if(c<32 || c==127)return false;
            // tString decodes a backslash-n into a literal newline, which
            // would be a second config line when stock SaveAll writes it.
            if(c=='\\' && (++i==value.size() || std::string("\\ \"'").find(value[i])==std::string::npos))return false;
        }
        return true;
    }
    int valueInt=0;
    if(name=="FLOOR_MIRROR")return integer(value,valueInt) && (valueInt==0 || valueInt==1 || valueInt==2 || valueInt==10);
    if(name.size()==14 && name.compare(0,13,"TEXTURE_MODE_")==0 && name.back()>='0' && name.back()<='3')
        return integer(value,valueInt) && (valueInt==-1 || valueInt==9728 || valueInt==9729 || (valueInt>=9984 && valueInt<=9987));
    const auto& ranges=preferenceRanges();auto entry=ranges.find(name);
    if(entry==ranges.end() || !numeric(value))return false;
    double number;
    std::istringstream input(value);input.imbue(std::locale::classic());input>>number;
    const auto range=entry->second;
    return (!range.integral || integer(value,valueInt)) && number>=range.low && number<=range.high;
}
// Resolve includes only to files already enumerated beneath the selected directory.
Path relativeFile(Path dir,Path value) {
    std::replace(value.begin(),value.end(),L'/',L'\\');
    if(value.empty() || value.front()==L'\\' || value.find(L':')!=Path::npos) return {};
    std::wistringstream parts(value);
    Path part;
    while(std::getline(parts,part,L'\\')) {
        if(part.empty() || part==L".") continue;
        if(part==L"..") {
            if(dir.empty()) return {};
            dir=parent(dir);
        } else dir=join(dir,lower(part));
    }
    return dir;
}
std::string trimmed(const std::string& s) {
    auto first=s.find_first_not_of(" \t\r"),last=s.find_last_not_of(" \t\r");
    return first==std::string::npos ? std::string() : s.substr(first,last-first+1);
}
struct Reader {
    const Index& index;
    Settings& settings;
    Path profile;
    std::set<Path> active;
    std::map<int,Binding> bindings;
    size_t reads=0,bytes=0;
    Reader(const Index& scanned,Settings& result,const Path& selected)
        :index(scanned),settings(result),profile(selected) {}
    void file(const Path& key,int depth) {
        auto found=index.files.find(key);
        if(found==index.files.end() || active.count(key)) return;
        if(depth>8 || reads>=128 || bytes>=8*maxFileBytes) {
            note(settings,"reached the configuration include limit.");return;
        }
        ++reads;
        auto content=readFile(found->second,maxFileBytes);
        if(content.empty()) return;
        bytes+=content.size();
        active.insert(key);
        auto source=utf8(found->second);
        if(std::find(settings.sources.begin(),settings.sources.end(),source)==settings.sources.end())
            settings.sources.push_back(source);
        std::istringstream lines(content);
        std::string line;
        while(std::getline(lines,line)) {
            if(line.size()>8192 || line.find('\0')!=std::string::npos) continue;
            std::istringstream words(line);
            std::string command,value,extra;
            if(!(words>>command)) continue;
            command=upper(command);
            if(command.front()=='#')continue;
            if(!textPreference(command)) {
                auto hash=line.find('#');
                if(hash!=std::string::npos) {words.str(line.substr(0,hash));words.clear();words>>value;}
            }
            if(command=="INCLUDE" || command=="SINCLUDE") {
                std::getline(words,value);value=trimmed(value);
                if(value.size()>=2 && value.front()=='"' && value.back()=='"') value=value.substr(1,value.size()-2);
                Path name=wide(value);
                if(!ends(lower(name),L".cfg") || relativeFile(parent(key),name).empty()) continue;
                // Prefer the including file's directory, then the selected profile, then install config.
                for(const Path& dir:{parent(key),join(profile,L"config"),profile,Path(L"config"),Path()}) {
                    Path target=relativeFile(dir,name);
                    if(index.files.count(target)) {file(target,depth+1);break;}
                }
            } else if(command=="KEYBOARD") {
                std::string kind,action,slot;
                int keycode,player;
                if(!(words>>value)) continue;
                if(!integer(value,keycode)) {
                    ++settings.skipped;note(settings,"skipped named or scancode bindings. this client uses numeric sdl 1.2 keys.");
                    continue;
                }
                if(!(words>>kind>>action>>slot) || words>>extra || upper(kind)!="PLAYER_BIND" ||
                   keycode<0 || keycode>=337 || !integer(slot,player) || player<0 || player>4) continue;
                action=upper(action);
                if(action.size()>80 || action.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos) continue;
                bindings[keycode]={keycode,action,player};
            } else if(cameraKey(command)) {
                if(words>>value && !(words>>extra) && validCameraSetting(command,value))settings.camera[command]=value;
                else ++settings.skipped;
            } else {
                std::getline(words,value);value=trimmed(value);
                if(command=="DETACHED_MUTE" || command=="LINE_MUTE")command="RETROCYCLES_MUTE";
                if(command=="DETACHED_HUD_SCALE" || command=="LINE_HUD_SCALE")command="RETROCYCLES_HUD_SCALE";
                if(preference(command,value))settings.preferences[command]=value;
                else ++settings.skipped;
            }
        }
        active.erase(key);
    }
};

Path owner(const Path& file) {
    Path dir=parent(file);
    Path folder=base(dir);
    return folder==L"config" || folder==L"var" || folder==L"textures" ? parent(dir) : dir;
}
}

Settings inspect(const std::string& input) {
    Settings result;
    Index index;
    index.root=absolute(wide(input));
    if(index.root.empty() || !directory(index.root)) {
        note(result,"the selected folder could not be opened.");return result;
    }
    index.scan({},0);
    if(index.count>=maxEntries) note(result,"reached the folder scan limit. select a more specific game or profile folder if needed.");
    std::set<Path> groups;
    for(const auto& f:index.files) {
        Path name=base(f.first);
        if(name==L"user.cfg" || name==L"autoexec.cfg") groups.insert(owner(f.first));
    }
    Path profile;
    if(groups.count(L"profile")) profile=L"profile";
    else if(!groups.count(L"") && groups.size()==1) profile=*groups.begin();
    else if(!groups.count(L"") && groups.size()>1) {
        note(result,"multiple player profiles were found. select the folder for one profile.");return result;
    }
    Reader reader{index,result,profile};
    std::vector<Path> roots;
    if(profile.empty() || profile==L"profile") roots.push_back({});
    if(!profile.empty()) roots.push_back(profile);
    // Install config comes first, saved profile config next, and explicit autoexec overrides last.
    for(const Path& filename:{Path(L"user.cfg"),Path(L"autoexec.cfg")}) {
        for(const auto& root:roots) {
            for(const auto& dir:{Path(),Path(L"config"),Path(L"var")}) reader.file(join(join(root,dir),filename),0);
        }
    }
    for(const auto& entry:reader.bindings) result.bindings.push_back(entry.second);
    // A profile's wall overrides the installation texture. Never take another profile's wall.
    if(profile.empty() && !groups.count(L"profile")) roots.push_back(L"profile");
    for(const auto& root:roots) {
        for(const auto& dir:{Path(),Path(L"textures")}) {
            auto wall=index.files.find(join(join(root,dir),L"dir_wall.png"));
            if(wall!=index.files.end()) result.wallPath=utf8(wall->second);
        }
    }
    if(result.wallPath.empty()) {
        std::vector<Path> walls;
        for(const auto& f:index.files) if(base(f.first)==L"dir_wall.png" && base(parent(f.first))!=L"moviepack" && under(f.first,profile)) {
            bool anotherProfile=false;
            for(const auto& group:groups) if(!group.empty() && group!=profile && under(f.first,group)) anotherProfile=true;
            if(!anotherProfile) walls.push_back(f.second);
        }
        if(walls.size()==1) result.wallPath=utf8(walls.front());
        else if(walls.size()>1) note(result,"multiple wall textures were found. select the folder containing the intended texture.");
    }
    for(const auto& root:roots) for(const auto& name:textureNames) {
        for(const auto& dir:{Path(),Path(L"textures"),Path(L"moviepack")}) {
            auto texture=index.files.find(join(join(root,dir),name));
            if(texture==index.files.end() || (name==L"dir_wall.png" && dir!=L"moviepack"))continue;
            result.textures[std::string(dir==L"moviepack"?"moviepack/":"textures/")+utf8(name)]=utf8(texture->second);
        }
    }
    return result;
}
Settings inspect(const Candidate& game) {
    Settings result=inspect(game.root);
    if(game.profile.empty()) return result;
    const Settings saved=inspect(game.profile);
    for(const auto& entry:saved.camera) result.camera[entry.first]=entry.second;
    for(const auto& entry:saved.preferences)result.preferences[entry.first]=entry.second;
    for(const auto& entry:saved.textures)result.textures[entry.first]=entry.second;
    result.skipped+=saved.skipped;
    std::map<int,Binding> byKey;
    for(const auto& bind:result.bindings) byKey[bind.key]=bind;
    for(const auto& bind:saved.bindings) byKey[bind.key]=bind;
    result.bindings.clear();
    for(const auto& entry:byKey) result.bindings.push_back(entry.second);
    if(!saved.wallPath.empty()) result.wallPath=saved.wallPath;
    result.sources.insert(result.sources.end(),saved.sources.begin(),saved.sources.end());
    for(const auto& message:saved.notes) note(result,message);
    return result;
}
namespace {
Path env(const wchar_t* name) {
    DWORD count=GetEnvironmentVariableW(name,nullptr,0);
    if(!count || count>32768) return {};
    std::vector<wchar_t> value(count);
    return GetEnvironmentVariableW(name,value.data(),count) ? Path(value.data()) : Path();
}
Path steamRegistry(HKEY hive,const wchar_t* name,REGSAM view) {
    HKEY key=nullptr;
    if(RegOpenKeyExW(hive,L"Software\\Valve\\Steam",0,KEY_QUERY_VALUE|view,&key)!=ERROR_SUCCESS) return {};
    wchar_t value[4096]={};
    DWORD type=0,length=sizeof(value)-sizeof(wchar_t);
    auto status=RegQueryValueExW(key,name,nullptr,&type,reinterpret_cast<BYTE*>(value),&length);
    RegCloseKey(key);
    return status==ERROR_SUCCESS && type==REG_SZ ? Path(value) : Path();
}
// Steam's text KeyValues files store quoted key/value pairs and nested objects.
// Retain only scalar values and their parent keys for the two schemas used here.
struct Property {std::vector<std::string> parents;std::string key,value;};
std::vector<Property> properties(const std::string& input) {
    std::vector<Property> out;
    std::vector<std::string> parents;
    std::string key;
    size_t i=0;
    while(i<input.size() && out.size()<24000) {
        char c=input[i++];
        if(c=='/' && i<input.size() && input[i]=='/') {
            i=input.find('\n',i);
            if(i==std::string::npos) break;
        } else if(c=='{') {
            if(key.empty() || parents.size()>16) break;
            parents.push_back(key);key.clear();
        } else if(c=='}') {
            if(parents.empty()) break;
            parents.pop_back();key.clear();
        } else if(c=='"') {
            std::string token;
            while(i<input.size() && input[i]!='"') {
                if(input[i]=='\\' && i+1<input.size() && (input[i+1]=='\\' || input[i+1]=='"')) ++i;
                token+=input[i++];
            }
            if(i==input.size()) break;
            ++i;
            if(key.empty()) key=upper(token);
            else {out.push_back({parents,key,token});key.clear();}
        }
    }
    return out;
}
bool steamName(const std::string& value) {
    const auto name=upper(trimmed(value));
    return name=="RETROCYCLES" || name=="ARMAGETRON" || name=="ARMAGETRON ADVANCED" || name=="ARMAGETRONAD";
}
bool libraryNumber(const std::string& key) {
    return !key.empty() && key.find_first_not_of("0123456789")==std::string::npos;
}
bool regular(const Path& file) {
    DWORD attr=GetFileAttributesW(file.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES && !(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
Path savedProfile(const Candidate& game,bool hasArmagetronInstall) {
    bool retro=upper(game.name)=="RETROCYCLES";
    std::vector<Path> names;
    if(retro) names.push_back(L"Retrocycles");
    // The stock Windows client uses Roaming\Armagetron. Both releases can
    // share that legacy name. When both are installed keep it with Armagetron.
    if(!retro || !hasArmagetronInstall) {
        names.push_back(L"Armagetron");
        names.push_back(L"Armagetron Advanced");
        names.push_back(L"ArmagetronAd");
    }
    Path textureOnly;
    for(const auto& name:names) for(const auto& var:{L"APPDATA",L"LOCALAPPDATA"}) {
        auto base=env(var);
        if(base.empty()) continue;
        auto path=join(base,name);
        if(!directory(path)) continue;
        for(const auto& dir:{L"",L"config",L"var",L"profile",L"profile\\var",L"profile\\config"})
            for(const auto& file:{L"user.cfg",L"autoexec.cfg"})
                if(regular(join(join(path,dir),file))) return path;
        if(textureOnly.empty()) for(const auto& dir:{L"",L"textures",L"profile\\textures"})
            if(regular(join(join(path,dir),L"dir_wall.png"))) textureOnly=path;
    }
    return textureOnly;
}
}

bool isCameraSetting(const std::string& name) {return cameraKey(name);}
bool validCameraSetting(const std::string& name,const std::string& value) {
    if(!cameraKey(name)) return false;
    int number;
    if(name.compare(0,10,"START_FOV_")==0)return integer(value,number) && number>=30 && number<=160;
    if(name.compare(0,10,"START_CAM_")==0)return integer(value,number) && number>=0 && number<=6;
    if(name.compare(0,7,"CAMERA_")!=0 || name=="CAMERA_VISIBILITY_LOWER_WALL" || name=="CAMERA_VISIBILITY_LOWER_WALL_SMART")
        return value=="0" || value=="1";
    return numeric(value);
}
bool validPreference(const std::string& name,const std::string& value) {return preference(name,value);}
std::vector<Candidate> steamGames() {
    std::vector<Candidate> games;
    std::set<Path> seen,steamRoots,libraries;
    const auto add=[&](const std::string& name,const Path& path) {
        Path root=absolute(path);
        if(!root.empty() && directory(root) && seen.insert(lower(root)).second) games.push_back({name,utf8(root),{}});
    };
    const auto steamRoot=[&](const Path& path) {
        auto root=absolute(path);
        if(!root.empty() && directory(root)) steamRoots.insert(lower(root));
    };
    steamRoot(steamRegistry(HKEY_CURRENT_USER,L"SteamPath",0));
    for(REGSAM view:{REGSAM(KEY_WOW64_32KEY),REGSAM(KEY_WOW64_64KEY)})
        steamRoot(steamRegistry(HKEY_LOCAL_MACHINE,L"InstallPath",view));
    for(auto var:{L"ProgramFiles(x86)",L"ProgramFiles"}) {
        auto path=env(var);
        if(!path.empty()) steamRoot(join(path,L"Steam"));
    }
    for(const auto& root:steamRoots) {
        libraries.insert(root);
        auto entries=properties(readFile(join(root,L"steamapps\\libraryfolders.vdf"),maxFileBytes));
        for(const auto& p:entries) {
            if(p.parents.empty() || p.parents[0]!="LIBRARYFOLDERS") continue;
            if((p.parents.size()==1 && libraryNumber(p.key)) ||
               (p.parents.size()==2 && libraryNumber(p.parents[1]) && p.key=="PATH")) {
                Path path=wide(p.value);
                if(path.size()>=3 && path[1]==L':' && (path[2]==L'/' || path[2]==L'\\')) libraries.insert(lower(absolute(path)));
                else if(path.compare(0,2,L"\\\\")==0) libraries.insert(lower(absolute(path)));
            }
        }
    }
    for(const auto& library:libraries) {
        Path apps=join(library,L"steamapps");
        if(!directory(apps)) continue;
        WIN32_FIND_DATAW entry{};
        HANDLE search=FindFirstFileW(join(apps,L"appmanifest_*.acf").c_str(),&entry);
        if(search==INVALID_HANDLE_VALUE) continue;
        size_t count=0;
        do {
            if(entry.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            auto values=properties(readFile(join(apps,entry.cFileName),256*1024));
            std::string title;
            Path install;
            for(const auto& p:values) if(p.parents.size()==1 && p.parents[0]=="APPSTATE") {
                if(p.key=="NAME") title=p.value;
                if(p.key=="INSTALLDIR") install=wide(p.value);
            }
            if(steamName(title) && !install.empty() && install!=L"." && install!=L".." &&
               install.find_first_of(L"\\/:")==Path::npos) add(title,join(join(apps,L"common"),install));
        } while(++count<5000 && FindNextFileW(search,&entry));
        FindClose(search);
    }
    bool hasArmagetron=std::any_of(games.begin(),games.end(),[](const Candidate& game){return upper(game.name)!="RETROCYCLES";});
    for(auto& game:games) game.profile=utf8(savedProfile(game,hasArmagetron));
    return games;
}
}
