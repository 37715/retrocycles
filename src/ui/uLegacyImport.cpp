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
            } else if(ends(key,L".cfg") || key==L"dir_wall.png") {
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
    static const std::set<std::string> personal={"CAMCENTER_","CAMWOBBLE_","START_CAM_","START_FOV_","SMART_GLANCE_CUSTOM_"};
    return personal.count(key.substr(0,key.size()-1))!=0;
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
            note(settings,"Reached the configuration include limit.");return;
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
            auto hash=line.find('#');
            if(hash!=std::string::npos) line.resize(hash);
            std::istringstream words(line);
            std::string command,value,extra;
            if(!(words>>command)) continue;
            command=upper(command);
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
                    note(settings,"Skipped named or scancode bindings; this client uses numeric SDL 1.2 keys.");
                    continue;
                }
                if(!(words>>kind>>action>>slot) || words>>extra || upper(kind)!="PLAYER_BIND" ||
                   keycode<0 || keycode>=337 || !integer(slot,player) || player<0 || player>4) continue;
                action=upper(action);
                if(action.size()>80 || action.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos) continue;
                bindings[keycode]={keycode,action,player};
            } else if(cameraKey(command) && words>>value && !(words>>extra) && numeric(value)) {
                settings.camera[command]=value;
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
        note(result,"The selected folder could not be opened.");return result;
    }
    index.scan({},0);
    if(index.count>=maxEntries) note(result,"Reached the folder scan limit. Select a more specific game or profile folder if needed.");
    std::set<Path> groups;
    for(const auto& f:index.files) {
        Path name=base(f.first);
        if(name==L"user.cfg" || name==L"autoexec.cfg") groups.insert(owner(f.first));
    }
    Path profile;
    if(groups.count(L"profile")) profile=L"profile";
    else if(!groups.count(L"") && groups.size()==1) profile=*groups.begin();
    else if(!groups.count(L"") && groups.size()>1) {
        note(result,"Multiple player profiles were found. Select the folder for one profile.");return result;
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
        for(const auto& f:index.files) if(base(f.first)==L"dir_wall.png" && under(f.first,profile)) {
            bool anotherProfile=false;
            for(const auto& group:groups) if(!group.empty() && group!=profile && under(f.first,group)) anotherProfile=true;
            if(!anotherProfile) walls.push_back(f.second);
        }
        if(walls.size()==1) result.wallPath=utf8(walls.front());
        else if(walls.size()>1) note(result,"Multiple wall textures were found. Select the folder containing the intended texture.");
    }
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
}

bool isCameraSetting(const std::string& name) {return cameraKey(name);}
std::vector<Candidate> steamGames() {
    std::vector<Candidate> games;
    std::set<Path> seen,steamRoots,libraries;
    const auto add=[&](const std::string& name,const Path& path) {
        Path root=absolute(path);
        if(!root.empty() && directory(root) && seen.insert(lower(root)).second) games.push_back({name,utf8(root)});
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
               install.find_first_of(L"\\/:")==Path::npos) add(title+" (Steam)",join(join(apps,L"common"),install));
        } while(++count<5000 && FindNextFileW(search,&entry));
        FindClose(search);
    }
    for(auto var:{L"APPDATA",L"LOCALAPPDATA"}) {
        const Path appdata=env(var);
        if(appdata.empty()) continue;
        for(auto name:{L"Armagetron",L"Armagetron Advanced",L"ArmagetronAd",L"Retrocycles"})
            add(utf8(name)+" ("+(var==std::wstring(L"APPDATA")?"roaming":"local")+" profile)",join(appdata,name));
    }
    return games;
}
}
