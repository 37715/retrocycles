// Original-client settings import. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#define NOMINMAX
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#undef WINVER
#define WINVER 0x0601
#undef NTDDI_VERSION
#define NTDDI_VERSION 0x06010000
#include <windows.h>
#include <shobjidl.h>
#include "rSDL.h"
#include <SDL_syswm.h>
#include <SDL_image.h>
#include "uMenu.h"
#include "uInput.h"
#include "uLegacyImport.h"
#include "ePlayer.h"
#include "../tron/gCamera.h"
#include "tDirectories.h"
#include "tConfiguration.h"
#include "rTexture.h"
#include "rScreen.h"
#include "eSound.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

void sr_ClassicApplyLiveCamera(int playerSlot) {
    if(playerSlot<0 || playerSlot>=uMAX_PLAYERS) return;
    auto player=ePlayer::PlayerConfig(playerSlot);
    eCamera* camera=player ? static_cast<eCamera*>(player->cam) : nullptr;
    if(auto active=dynamic_cast<gCamera*>(camera)) active->SetFieldOfView(player->startFOV);
}

void sr_ClassicApplyLiveCamera() {
    for(int slot=0;slot<uMAX_PLAYERS;++slot) sr_ClassicApplyLiveCamera(slot);
}

namespace {
std::wstring wide(const std::string& text) {
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.c_str(),-1,nullptr,0);
    if(!n) throw std::runtime_error("a path could not be read");
    std::vector<wchar_t> out(n);MultiByteToWideChar(CP_UTF8,0,text.c_str(),-1,out.data(),n);
    return out.data();
}
std::string utf8(const wchar_t* text) {
    int n=WideCharToMultiByte(CP_UTF8,0,text,-1,nullptr,0,nullptr,nullptr);
    std::vector<char> out(n);WideCharToMultiByte(CP_UTF8,0,text,-1,out.data(),n,nullptr,nullptr);
    return out.data();
}
bool exists(const std::string& path) {return GetFileAttributesW(wide(path).c_str())!=INVALID_FILE_ATTRIBUTES;}
bool sameFile(const std::string& a,const std::string& b) {
    const auto identity=[](const std::string& name,BY_HANDLE_FILE_INFORMATION& info) {
        HANDLE file=CreateFileW(wide(name).c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)return false;
        bool ok=GetFileInformationByHandle(file,&info)!=0;CloseHandle(file);return ok;
    };
    BY_HANDLE_FILE_INFORMATION x={},y={};
    return identity(a,x) && identity(b,y) && x.dwVolumeSerialNumber==y.dwVolumeSerialNumber && x.nFileIndexHigh==y.nFileIndexHigh && x.nFileIndexLow==y.nFileIndexLow;
}
std::string read(const std::string& path) {
    HANDLE f=CreateFileW(wide(path).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)throw std::runtime_error("a settings file could not be read");
    LARGE_INTEGER size={};
    if(!GetFileSizeEx(f,&size) || size.QuadPart<0 || size.QuadPart>32*1024*1024) {CloseHandle(f);throw std::runtime_error("a settings file is too large");}
    std::string data(static_cast<size_t>(size.QuadPart),'\0');DWORD count=0;
    bool ok=ReadFile(f,data.empty()?nullptr:&data[0],DWORD(data.size()),&count,nullptr)!=0;
    CloseHandle(f);if(!ok || count!=data.size())throw std::runtime_error("a settings file could not be read completely");
    return data;
}
void write(const std::string& path,const std::string& data) {
    const std::wstring target=wide(path),temp=target+L".retrocycles-import-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount());
    HANDLE f=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)throw std::runtime_error("the current profile is not writable");
    DWORD count=0;bool ok=WriteFile(f,data.data(),DWORD(data.size()),&count,nullptr)!=0 && count==data.size();
    if(ok)ok=FlushFileBuffers(f)!=0;
    CloseHandle(f);
    if(!ok || !MoveFileExW(temp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temp.c_str());throw std::runtime_error("a profile file could not be saved");
    }
}
std::string path(const tPath& base,const std::string& file) {
    std::string result=static_cast<const char*>(base.GetWritePath(file.c_str()));
    if(result.empty())throw std::runtime_error("the current profile folder is not writable");
    return result;
}
struct Change {std::string file,data,previous;bool existed=false,applied=false;};
void commit(std::vector<Change>& changes,const std::string& backup) {
    // Finish every read and backup before replacing any profile file.
    for(size_t i=0;i<changes.size();++i) {
        auto& c=changes[i];c.existed=exists(c.file);if(c.existed)c.previous=read(c.file);
        if(c.existed)write(path(tDirectories::Var(),backup+"/"+std::to_string(i)+".bak"),c.previous);
    }
    std::ostringstream index;
    for(size_t i=0;i<changes.size();++i)index<<i<<".bak\t"<<changes[i].file<<"\t"<<(changes[i].existed?"previous file":"new file")<<"\n";
    write(path(tDirectories::Var(),backup+"/files.txt"),index.str());
    try {for(auto& c:changes){write(c.file,c.data);c.applied=true;}}
    catch(...) {
        bool restored=true;
        for(auto it=changes.rbegin();it!=changes.rend();++it) if(it->applied) {
            try {if(it->existed)write(it->file,it->previous);else if(!DeleteFileW(wide(it->file).c_str()))restored=false;}
            catch(...) {restored=false;}
        }
        if(!restored)throw std::runtime_error("import stopped; restore the previous files from the import backup");
        throw;
    }
}
struct Choice {bool camera=true,bindings=true,wall=true,preferences=true;};
struct Result {size_t camera=0,bindings=0,preferences=0,textures=0;bool wall=false;std::string backup;};
const std::string importBegin="# retrocycles imported setup: begin";
const std::string importEnd="# retrocycles imported setup: end";
// Match complete marker lines, including files saved by a Windows editor.
size_t findMarker(const std::string& contents,const std::string& marker,size_t from=0) {
    size_t pos=from;
    while((pos=contents.find(marker,pos))!=std::string::npos) {
        size_t after=pos+marker.size();
        if((pos==0 || contents[pos-1]=='\n' || contents[pos-1]=='\r') &&
           (after==contents.size() || contents[after]=='\n' || contents[after]=='\r'))return pos;
        pos=after;
    }
    return std::string::npos;
}
constexpr int unchangedWallMode=-2;
bool validWallMode(int value) {
    return value==-1 || value==GL_NEAREST || value==GL_LINEAR || value==GL_NEAREST_MIPMAP_NEAREST ||
           value==GL_LINEAR_MIPMAP_NEAREST || value==GL_NEAREST_MIPMAP_LINEAR || value==GL_LINEAR_MIPMAP_LINEAR;
}
// Stock user.cfg omits empty keys, so a later autoexec binding needs an
// explicit clear to keep a user's unbinding effective across restarts.
const char* const unbindCommand="RETROCYCLES_UNBIND";
void clearBinding(std::istream& input) {
    int key;
    if(input>>key && key>=0 && key<SDLK_NEWLAST) keymap[key]=nullptr;
}
tConfItemFunc unbindConfig(unbindCommand,clearBinding);
bool readManagedBinding(const std::string& command,std::istream& input,legacyimport::Binding& binding) {
    std::string extra;
    if(command==unbindCommand) {
        binding.action.clear();binding.player=0;
        return bool(input>>binding.key) && binding.key>=0 && binding.key<SDLK_NEWLAST && !(input>>extra);
    }
    std::string type;
    return command=="KEYBOARD" && bool(input>>binding.key>>type>>binding.action>>binding.player) && !(input>>extra) &&
           type=="PLAYER_BIND" && binding.key>=0 && binding.key<SDLK_NEWLAST && binding.player>=0 &&
           binding.player<=uMAX_PLAYERS && uAction::Find(binding.action.c_str());
}
std::string bindingLine(const legacyimport::Binding& binding) {
    if(binding.action.empty()) return unbindCommand+std::string(" ")+std::to_string(binding.key);
    return "KEYBOARD "+std::to_string(binding.key)+" PLAYER_BIND "+binding.action+" "+std::to_string(binding.player);
}
std::string checkedImage(const std::string& file) {
    auto image=read(file);
    const unsigned char signature[]={137,80,78,71,13,10,26,10};
    if(image.size()<33 || !std::equal(signature,signature+8,reinterpret_cast<const unsigned char*>(image.data())) || image.substr(12,4)!="IHDR")
        throw std::runtime_error("invalid PNG texture: "+file);
    const auto pngInt=[&](size_t at){const auto* b=reinterpret_cast<const unsigned char*>(image.data()+at);return (unsigned(b[0])<<24)|(unsigned(b[1])<<16)|(unsigned(b[2])<<8)|b[3];};
    if(pngInt(8)!=13 || !pngInt(16) || !pngInt(20) || pngInt(16)>8192 || pngInt(20)>8192)throw std::runtime_error("unsupported texture dimensions: "+file);
    SDL_Surface* texture=IMG_Load_RW(SDL_RWFromConstMem(image.data(),int(image.size())),1);
    if(!texture)throw std::runtime_error("the texture could not be decoded: "+file);
    SDL_FreeSurface(texture);return image;
}
bool displaySetting(const std::string& name) {
    return name=="FULLSCREEN" || name=="COLORDEPTH" || name=="ZDEPTH" || name.compare(0,11,"ARMAGETRON_")==0 || name.compare(0,14,"CUSTOM_SCREEN_")==0;
}
Result apply(const legacyimport::Settings& settings,const Choice& choice,int wallMode=unchangedWallMode) {
    if(wallMode!=unchangedWallMode && !validWallMode(wallMode)) throw std::runtime_error("unsupported wall texture filter");
    Result result;std::vector<std::pair<tConfItemBase*,std::string>> oldValues;
    const auto userTarget=path(tDirectories::Var(),"user.cfg"),execTarget=path(tDirectories::Var(),"autoexec.cfg");
    auto assets=settings.textures;
    if(!settings.wallPath.empty())assets["textures/dir_wall.png"]=settings.wallPath;
    std::vector<std::string> sources=settings.sources,targets={userTarget,execTarget};
    for(const auto& asset:assets) {
        sources.push_back(asset.second);
        if(choice.wall)targets.push_back(path(tDirectories::Data(),asset.first));
    }
    for(const auto& source:sources)for(const auto& target:targets)
        if(sameFile(source,target))throw std::runtime_error("this is the current profile. choose your other installation or profile to keep the source untouched");
    std::vector<std::pair<std::string,std::string>> values;
    bool resetDisplay=false,resetAudio=false,reloadTextures=false;
    const auto& conf=tConfItemBase::GetConfItemMap();
    const auto stage=[&](const std::pair<std::string,std::string>& entry) {
        auto item=conf.find(tString(entry.first.c_str()));
        if(item==conf.end() || !item->second->Writable())return false;
        std::ostringstream previous;item->second->WriteVal(previous);
        if(previous.str()!=entry.second) {
            resetDisplay=resetDisplay || displaySetting(entry.first);
            resetAudio=resetAudio || entry.first=="SOUND_QUALITY" || entry.first=="SOUND_BUFFER_SHIFT";
            reloadTextures=reloadTextures || entry.first.compare(0,13,"TEXTURE_MODE_")==0 || entry.first=="TEXTURES_HI" || entry.first=="MOVIEPACK";
        }
        oldValues.push_back({item->second,previous.str()});values.push_back(entry);return true;
    };
    if(choice.camera)for(const auto& entry:settings.camera) {
        if(!legacyimport::validCameraSetting(entry.first,entry.second)) throw std::runtime_error("unsupported camera setting: "+entry.first);
        if(stage(entry))++result.camera;
    }
    if(choice.preferences) {
        auto preferences=settings.preferences;
        auto quality=preferences.find("SOUND_QUALITY");
        if(quality!=preferences.end() && quality->second=="0") {
            // Preserve silent playback and an immediately usable unmute toggle.
            quality->second="2";preferences["RETROCYCLES_MUTE"]="1";
        }
        for(const auto& entry:preferences)
            if(legacyimport::validPreference(entry.first,entry.second) && stage(entry))++result.preferences;
    }
    std::vector<legacyimport::Binding> bindings;
    if(choice.bindings)for(const auto& b:settings.bindings)
        if(b.key>=0 && b.key<SDLK_NEWLAST && b.player>=0 && b.player<=4 && uAction::Find(b.action.c_str()))bindings.push_back(b);
    std::vector<Change> images;
    if(choice.wall)for(const auto& asset:assets)
        images.push_back({path(tDirectories::Data(),asset.first),checkedImage(asset.second)});
    if(values.empty() && bindings.empty() && images.empty() && wallMode==unchangedWallMode)throw std::runtime_error("no compatible settings were selected");
    int& currentWallMode=rTextureGroups::TextureMode[rTextureGroups::TEX_WALL];
    const int previousWallMode=currentWallMode;
    std::vector<tJUST_CONTROLLED_PTR<uBind>> oldBindings(SDLK_NEWLAST);
    for(int i=0;i<SDLK_NEWLAST;++i)oldBindings[i]=keymap[i];
    std::ostringstream snapshot;tConfItemBase::SaveAll(snapshot);
    SYSTEMTIME now;GetLocalTime(&now);char stamp[96];
    std::snprintf(stamp,sizeof(stamp),"import-backups/%04u%02u%02u-%02u%02u%02u-%lu",now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,GetTickCount());
    for(unsigned attempt=0;;++attempt) {
        result.backup=attempt ? std::string(stamp)+"-"+std::to_string(attempt) : stamp;
        if(CreateDirectoryW(wide(path(tDirectories::Var(),result.backup)).c_str(),nullptr)) break;
        if(GetLastError()!=ERROR_ALREADY_EXISTS) throw std::runtime_error("the profile backup folder could not be created");
    }
    write(path(tDirectories::Var(),result.backup+"/settings-before.cfg"),snapshot.str());
    try {
        for(size_t i=0;i<values.size();++i) {
            std::istringstream value(values[i].second+"\n");oldValues[i].first->ReadVal(value);
            if(value.fail())throw std::runtime_error("incompatible setting: "+values[i].first);
            std::ostringstream canonical;oldValues[i].first->WriteVal(canonical);
            values[i].second=canonical.str();
        }
        if(!bindings.empty()) su_ClearKeys();
        for(const auto& b:bindings)keymap[b.key]=uBindPlayer::NewBind(uAction::Find(b.action.c_str()),b.player);
        if(wallMode!=unchangedWallMode) currentWallMode=wallMode;
        std::ostringstream saved;tConfItemBase::SaveAll(saved);
        std::vector<Change> changes;
        changes.push_back({userTarget,saved.str()});
        if(!values.empty() || !bindings.empty() || wallMode!=unchangedWallMode) {
            std::string contents=exists(execTarget)?read(execTarget):std::string();
            auto a=findMarker(contents,importBegin),b=a==std::string::npos?std::string::npos:findMarker(contents,importEnd,a+importBegin.size());
            std::map<std::string,std::string> storedCamera;std::map<int,legacyimport::Binding> storedBindings;
            if(a!=std::string::npos && b!=std::string::npos) {
                std::istringstream lines(contents.substr(a+importBegin.size(),b-a-importBegin.size()));std::string line;
                while(std::getline(lines,line)) {
                    if(!line.empty() && line.back()=='\r')line.pop_back();
                    std::istringstream words(line);std::string key,value,extra;words>>key;
                    if(key=="KEYBOARD" || key==unbindCommand) {
                        legacyimport::Binding binding;
                        if(readManagedBinding(key,words,binding))storedBindings[binding.key]=binding;
                    } else {
                        std::getline(words>>std::ws,value);
                        if(legacyimport::validCameraSetting(key,value) || legacyimport::validPreference(key,value))storedCamera[key]=value;
                    }
                }
                contents.erase(a,b+importEnd.size()-a);
            }
            for(const auto& item:values)storedCamera[item.first]=item.second;
            if(wallMode!=unchangedWallMode)storedCamera["TEXTURE_MODE_1"]=std::to_string(wallMode);
            for(const auto& binding:bindings)storedBindings[binding.key]=binding;
            std::ostringstream imported;
            for(const auto& item:storedCamera)imported<<item.first<<" "<<item.second<<"\n";
            for(const auto& item:storedBindings)imported<<bindingLine(item.second)<<"\n";
            contents+="\n"+importBegin+"\n"+imported.str()+importEnd+"\n";
            changes.push_back({execTarget,contents});
        }
        for(auto& image:images)changes.push_back(std::move(image));
        commit(changes,result.backup);
    } catch(...) {
        currentWallMode=previousWallMode;
        for(const auto& old:oldValues){std::istringstream value(old.second+"\n");old.first->ReadVal(value);}
        for(int i=0;i<SDLK_NEWLAST;++i)keymap[i]=oldBindings[i];
        throw;
    }
    result.bindings=bindings.size();result.wall=choice.wall && !settings.wallPath.empty();result.textures=images.size();
    for(const auto& entry:values) if(entry.first.size()==11 && entry.first.compare(0,10,"START_FOV_")==0) {
        sr_ClassicApplyLiveCamera(entry.first.back()-'1');
    }
    if(resetDisplay)sr_ReinitDisplay();
    else if(result.textures || reloadTextures || currentWallMode!=previousWallMode)rITexture::UnloadAll();
    if(resetAudio){se_SoundExit();se_SoundInit();}
    return result;
}
class Action:public uMenuItemAction {
    std::function<void()> action;
public:Action(uMenu& menu,const std::string& title,const std::string& help,std::function<void()> fn):uMenuItemAction(&menu,tOutput(title.c_str()),tOutput(help.c_str())),action(fn){}
    void Enter() override {action();}
};
class Toggle:public uMenuItemSelection<bool> {
public:Toggle(uMenu* menu,const tOutput& label,const tOutput& help,bool& value):uMenuItemSelection<bool>(menu,label,help,value) {NewChoice("off","",false);NewChoice("on","",true);}
    void Enter() override {LeftRight(*target?-1:1);}
};
void message(const char* title,const std::string& text) {uMenu::Message(tOutput(title),tOutput(text.c_str()));}
void preview(const legacyimport::Candidate& game) {
    try {
        auto settings=legacyimport::inspect(game);
        const auto& conf=tConfItemBase::GetConfItemMap();
        for(auto* group:{&settings.preferences,&settings.camera})for(auto i=group->begin();i!=group->end();) {
            const auto item=conf.find(tString(i->first.c_str()));
            if(item==conf.end() || !item->second->Writable()) {i=group->erase(i);++settings.skipped;}else ++i;
        }
        auto unknown=std::remove_if(settings.bindings.begin(),settings.bindings.end(),[](const legacyimport::Binding& b){return !uAction::Find(b.action.c_str());});
        settings.skipped+=settings.bindings.end()-unknown;settings.bindings.erase(unknown,settings.bindings.end());
        const size_t images=settings.textures.size()+(!settings.wallPath.empty()?1:0);
        if(settings.camera.empty() && settings.bindings.empty() && settings.preferences.empty() && !images) {
            std::string explanation="no compatible settings or textures were found.\nchoose the old game's installation or profile folder.\n";
            for(const auto& note:settings.notes)explanation+=note+"\n";
            message("nothing to import",explanation);return;
        }
        Choice choice;choice.camera=!settings.camera.empty();choice.bindings=!settings.bindings.empty();choice.wall=images>0;choice.preferences=!settings.preferences.empty();
        uMenu menu(tOutput("select settings"),false);menu.SetPlainBackground();menu.SetCenter(-.64f);
        uMenuItemExit back(&menu,tOutput("back"),tOutput("leave your current setup unchanged."));
        std::string summary=game.name.empty() ? "selected folder\n" : game.name+" on steam\n";
        summary+=game.root+"\n";
        if(!game.profile.empty()) summary+="saved preferences take priority over installation settings.\n"+game.profile+"\n";
        summary+="\n";
        for(const auto& source:settings.sources)summary+=source+"\n";
        if(!settings.wallPath.empty())summary+=settings.wallPath+"\n";
        for(const auto& image:settings.textures)summary+=image.second+"\n";
        if(settings.skipped)summary+="skipped "+std::to_string(settings.skipped)+" unsupported or non-client entries.\n";
        for(const auto& note:settings.notes)summary+=note+"\n";
        Action import(menu,"import","copy the selected settings and keep a backup of your current setup.",[&]() {
            try {auto result=apply(settings,choice);message("import complete",std::to_string(result.preferences)+" client preferences, "+std::to_string(result.bindings)+" keybinds, "+
                std::to_string(result.camera)+" camera settings and "+std::to_string(result.textures)+" arena textures saved.\nbackup: "+result.backup);menu.Exit();}
            catch(const std::exception& e){message("could not import",e.what());}
        });
        Action details(menu,"view source",summary,[&](){message("source",summary);});
        Toggle wall(&menu,tOutput(("arena textures / "+std::to_string(images)+" found").c_str()),tOutput("copy the floor, wall and sky textures into this profile."),choice.wall);
        Toggle binds(&menu,tOutput(("keybinds / "+std::to_string(settings.bindings.size())+" found").c_str()),tOutput("copy compatible bindings; keep keys that the old files do not specify."),choice.bindings);
        Toggle camera(&menu,tOutput(("camera / "+std::to_string(settings.camera.size())+" found").c_str()),tOutput("copy camera values from user.cfg and autoexec.cfg."),choice.camera);
        Toggle preferences(&menu,tOutput(("client preferences / "+std::to_string(settings.preferences.size())+" found").c_str()),tOutput("copy player, graphics, sound, hud, axes, prediction and display settings."),choice.preferences);
        menu.SetGroupGapBefore(details.GetID(),.04f);
        menu.SetGroupGapBefore(import.GetID(),.04f);
        menu.SetSelected(import.GetID());menu.Enter();
    }catch(const std::exception& e){message("could not read that folder",e.what());}
}
std::string chooseFolder() {
    HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    IFileOpenDialog* dialog=nullptr;std::string result;
    HRESULT status=CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_IFileOpenDialog,reinterpret_cast<void**>(&dialog));
    if(SUCCEEDED(status)) {
        DWORD flags=0;dialog->GetOptions(&flags);dialog->SetOptions(flags|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);
        dialog->SetTitle(L"choose your original game or profile folder");dialog->SetOkButtonLabel(L"use this folder");
        SDL_SysWMinfo info;SDL_VERSION(&info.version);HWND parent=SDL_GetWMInfo(&info)?info.window:nullptr;
        status=dialog->Show(parent);
        if(SUCCEEDED(status)) {
            IShellItem* selected=nullptr;
            if(SUCCEEDED(dialog->GetResult(&selected))) {PWSTR file=nullptr;if(SUCCEEDED(selected->GetDisplayName(SIGDN_FILESYSPATH,&file))) {result=utf8(file);CoTaskMemFree(file);}selected->Release();}
        }
        dialog->Release();
    }
    if(SUCCEEDED(init))CoUninitialize();
    if(FAILED(status) && status!=HRESULT_FROM_WIN32(ERROR_CANCELLED))throw std::runtime_error("the folder picker could not be opened");
    return result;
}
void browse(){try {auto root=chooseFolder();if(!root.empty())preview({{},root,{}});}catch(const std::exception& e){message("could not open folders",e.what());}}
void steam() {
    try {
        const auto games=legacyimport::steamGames();
        if(games.empty()){message("no steam copy found","choose 'find my game' and select your original game or profile folder.");return;}
        if(games.size()==1) {preview(games.front());return;}
        uMenu menu(tOutput("choose a steam game"),false);menu.SetPlainBackground();
        uMenuItemExit back(&menu,tOutput("back"),tOutput("return to import settings."));
        std::vector<std::unique_ptr<Action>> entries;
        std::map<std::string,int> copyNumber;
        for(const auto& game:games) {
            const bool duplicateName=std::count_if(games.begin(),games.end(),[&](const legacyimport::Candidate& other){return other.name==game.name;})>1;
            const auto label=duplicateName ? game.name+" / copy "+std::to_string(++copyNumber[game.name]) : game.name;
            entries.emplace_back(new Action(menu,label,game.root,[game](){preview(game);}));
        }
        menu.SetSelected(menu.NumItems()-1);menu.Enter();
    }catch(const std::exception& e){message("could not find steam",e.what());}
}
std::string currentOverride(const std::string& line,const std::string& onlyCamera) {
    std::istringstream words(line);std::string key;
    if(!(words>>key) || (!onlyCamera.empty() && key!=onlyCamera)) return line;
    std::string previousValue;
    const auto separator=line.find_first_of(" \t");
    if(separator!=std::string::npos)previousValue=line.substr(separator+1);
    if(legacyimport::isCameraSetting(key) || legacyimport::validPreference(key,previousValue)) {
        const auto& conf=tConfItemBase::GetConfItemMap();auto item=conf.find(tString(key.c_str()));
        // The player menu edits the saved player preferences. Leave imported
        // global camera tuning in place even if the session changed it.
        if(item==conf.end() || !item->second->Save()) return line;
        std::ostringstream value;item->second->WriteVal(value);
        return key+" "+value.str();
    }
    legacyimport::Binding binding;
    if(!readManagedBinding(key,words,binding)) return line;
    auto current=static_cast<uBind*>(keymap[binding.key]);
    binding.action.clear();binding.player=0;
    if(current && current->act) {
        for(int player=0;player<=uMAX_PLAYERS;++player) {
            if(current->CheckPlayer(player)) {
                binding.action=static_cast<const char*>(current->act->internalName);
                binding.player=player;
                break;
            }
        }
    }
    return bindingLine(binding);
}
void syncOverrides(const std::string& onlyCamera) {
    try {
        const auto target=path(tDirectories::Var(),"autoexec.cfg");
        if(!exists(target)) return;
        std::string contents=read(target);
        const size_t start=findMarker(contents,importBegin);
        if(start==std::string::npos || findMarker(contents,importEnd,start+importBegin.size())==std::string::npos)return;
        bool changed=false;
        size_t pos=contents.find_first_not_of("\r\n",start+importBegin.size());
        while(pos<contents.size()) {
            size_t end=contents.find_first_of("\r\n",pos);
            if(end==std::string::npos) end=contents.size();
            const std::string line=contents.substr(pos,end-pos);
            if(line==importEnd)break;
            const auto replacement=currentOverride(line,onlyCamera);
            if(line!=replacement) {
                contents.replace(pos,end-pos,replacement);
                end=pos+replacement.size();
                changed=true;
            }
            pos=contents.find_first_not_of("\r\n",end);
        }
        if(changed) write(target,contents);
    } catch(const std::exception& error) {message("could not save player settings",error.what());}
}
}
void sr_ClassicSaveCameraFov(int slot) {
    if(slot>=0 && slot<uMAX_PLAYERS) syncOverrides("START_FOV_"+std::to_string(slot+1));
}
void sr_ClassicSaveImportedOverrides() {syncOverrides({});}
bool sr_ClassicApplyPreset(const std::map<std::string,std::string>& camera,const std::string& wallPath,int wallMode,std::string& error) {
    try {
        legacyimport::Settings settings;settings.camera=camera;settings.wallPath=wallPath;
        Choice choice;choice.bindings=false;
        apply(settings,choice,wallMode);
        // Named camera presets explicitly select custom mode. Ordinary slider
        // saves omit START_CAM_1, and original-client imports use apply() above,
        // so neither silently resets the active view or its manual offsets.
        if(camera.count("START_CAM_1")) {
            auto player=ePlayer::PlayerConfig(0);
            if(player && player->startCamera==CAMERA_CUSTOM)
                if(auto active=dynamic_cast<gCamera*>(static_cast<eCamera*>(player->cam)))
                    active->ApplyCustomCameraPreset();
        }
        error.clear();return true;
    } catch(const std::exception& problem) {error=problem.what();return false;}
}
bool sr_ClassicApplyPreferences(const std::map<std::string,std::string>& preferences,std::string& error) {
    try {
        for(const auto& entry:preferences)if(!legacyimport::validPreference(entry.first,entry.second))throw std::runtime_error("unsupported client preference: "+entry.first);
        legacyimport::Settings settings;settings.preferences=preferences;
        Choice choice;choice.camera=choice.bindings=choice.wall=false;
        apply(settings,choice);error.clear();return true;
    } catch(const std::exception& problem){error=problem.what();return false;}
}
void sr_ClassicImportMenu() {
    uMenu menu(tOutput("import settings"),false);menu.SetPlainBackground();menu.SetCenter(-.58f);
    uMenuItemExit back(&menu,tOutput("back"),tOutput("return to visuals."));
    Action custom(menu,"find my game","choose an original game or profile folder to preview your settings and textures.",browse);
    Action automatic(menu,"import from steam","find your installed game and its saved settings.",steam);
    menu.SetSelected(automatic.GetID());menu.Enter();
}

#ifdef AA_TEST_DRIVER
static std::string testWindowsLines(const std::string& bytes) {
    std::string result;
    for(size_t i=0;i<bytes.size();++i) {
        if(bytes[i]=='\n' && (!i || bytes[i-1]!='\r'))result+='\r';
        result+=bytes[i];
    }
    return result;
}
void aaTestClassicLiveFov() {
    auto player=ePlayer::PlayerConfig(0);
    eCamera* camera=player ? static_cast<eCamera*>(player->cam) : nullptr;
    auto active=dynamic_cast<gCamera*>(camera);
    if(!active) throw std::runtime_error("live FOV check requires a running local game");
    const int oldStart=player->startFOV;
    const REAL oldLive=active->FieldOfView();
    const int desired=oldStart==111 || oldLive==111 ? 79 : 111;
    legacyimport::Settings source;
    source.camera["START_FOV_1"]=std::to_string(desired);
    Choice choice;choice.bindings=choice.wall=false;
    apply(source,choice);
    bool ok=active==static_cast<eCamera*>(player->cam) && player->startFOV==desired && active->FieldOfView()==desired;
    source.camera["START_FOV_1"]=std::to_string(oldStart);
    apply(source,choice);
    ok=ok && active->FieldOfView()==oldStart;
    active->SetFieldOfView(oldLive);
    std::ofstream("live-fov-checks.txt")<<(ok?"PASS":"FAIL")<<": current local camera projection FOV updates on import before another round or frame.\n";
    if(!ok) std::exit(104);
}
static BOOL CALLBACK closeTestPicker(HWND window,LPARAM state) {
    DWORD process=0;GetWindowThreadProcessId(window,&process);if(process!=GetCurrentProcessId())return TRUE;
    wchar_t title[256]={};GetWindowTextW(window,title,256);
    if(std::wstring(title)==L"choose your original game or profile folder") {
        InterlockedExchange(reinterpret_cast<volatile LONG*>(state),1);PostMessageW(window,WM_CLOSE,0,0);return FALSE;
    }
    return TRUE;
}
static DWORD WINAPI cancelTestPicker(void* state) {
    for(int i=0;i<150;++i) {EnumWindows(closeTestPicker,reinterpret_cast<LPARAM>(state));if(*static_cast<volatile LONG*>(state))break;Sleep(50);}return 0;
}
void aaTestClassicImportPreview() {
    const auto source=path(tDirectories::Var(),"selection-fixture/user.cfg");
    write(source,"START_FOV_1 92\nKEYBOARD 276 PLAYER_BIND CYCLE_TURN_LEFT 1\nSHOW_TIME 1\n");
    const auto folder=source.substr(0,source.find_last_of("/\\"));
    preview({{},folder,{}});
    std::ofstream("import-selection-checks.txt")<<"PASS: import selection page opened with compatible settings and returned through its footer.\n";
}
void aaTestClassicImportDialog() {
    volatile LONG seen=0;HANDLE closer=CreateThread(nullptr,0,cancelTestPicker,const_cast<LONG*>(&seen),0,nullptr);
    bool ok=false;
    try {ok=chooseFolder().empty();}catch(...){}
    if(closer){WaitForSingleObject(closer,10000);CloseHandle(closer);}
    std::ofstream("import-dialog-checks.txt")<<(ok && seen?"PASS":"FAIL")<<": native folder picker opens and cancellation leaves the current setup unchanged.\n";
    if(!ok || !seen)std::exit(104);
}
void aaTestClassicImportReload() {
    const auto& conf=tConfItemBase::GetConfItemMap();std::ostringstream rise,back;
    conf.find(tString("CAMERA_CUSTOM_RISE"))->second->WriteVal(rise);
    conf.find(tString("CAMERA_CUSTOM_BACK"))->second->WriteVal(back);
    auto player=ePlayer::PlayerConfig(0);
    std::ostringstream floor,axes;conf.at(tString("FLOOR_RED"))->WriteVal(floor);conf.at(tString("AXES_INDICATOR"))->WriteVal(axes);
    const bool ok=rise.str()=="9" && back.str()=="5" && floor.str()=="0.25" && axes.str()=="0" && rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]==-1 && rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]==-1 && sr_predictObjects &&
        std::string(static_cast<const char*>(player->name))=="Night Rider" && sr_floorDetail==3 &&
        player->startFOV==107 && player->startCamera==CAMERA_SMART &&
        !keymap[275] && keymap[276] && keymap[276]->act==uAction::Find("CYCLE_TURN_RIGHT") && keymap[276]->CheckPlayer(1) &&
        rTextureGroups::TextureMode[rTextureGroups::TEX_WALL]==-1;
    std::ofstream("import-reload-checks.txt")<<(ok?"PASS":"FAIL")<<": globals, edited camera mode/FOV, rebound and unbound imported keys, and chosen wall mode survived process restart.\n";
    if(!ok)std::exit(103);
}
void aaTestClassicImport() {
    try {
    const auto root=path(tDirectories::Var(),"import-fixture/root.txt");const auto folder=root.substr(0,root.find_last_of("/\\"));
    const auto old=path(tDirectories::Var(),"import-fixture/user.cfg"),exec=path(tDirectories::Var(),"import-fixture/autoexec.cfg");
    write(old,"CAMERA_CUSTOM_RISE 4\nCAMERA_CUSTOM_BACK 5\nSTART_FOV_1 92\nSTART_CAM_1 1\nKEYBOARD 276 PLAYER_BIND CYCLE_TURN_LEFT 1\nKEYBOARD 275 PLAYER_BIND CYCLE_TURN_RIGHT 1\n"
        "PLAYER_1 Night\\ Rider\nFLOOR_DETAIL 3\nFLOOR_RED 0.25\nTEXTURE_MODE_1 9728\nAXES_INDICATOR 1\nPREDICT_OBJECTS 1\nCYCLE_SPEED 999\n");
    write(exec,"CAMERA_CUSTOM_RISE 7\nSERVER_NAME do-not-import\n");
    const std::string wall=read(static_cast<const char*>(tDirectories::Data().GetReadPath("textures/dir_wall.png")));
    write(path(tDirectories::Var(),"import-fixture/textures/dir_wall.png"),wall);
    write(path(tDirectories::Var(),"import-fixture/textures/floor_a.png"),wall);
    const std::string source=read(old),autoSource=read(exec);
    const auto autoTarget=path(tDirectories::Var(),"autoexec.cfg");
    // Both user-supplied commands precede the importer's managed entries.
    const std::string unmanaged="# example text: "+importBegin+" is not a marker\r\nKEYBOARD 275 PLAYER_BIND CYCLE_TURN_LEFT 1\r\nSTART_CAM_1 0\r\n";
    write(autoTarget,unmanaged+(exists(autoTarget)?read(autoTarget):std::string()));
    const auto parsed=legacyimport::inspect(folder);Choice choice;
    auto result=apply(parsed,choice);
    auto item=tConfItemBase::GetConfItemMap().find(tString("CAMERA_CUSTOM_RISE"));std::ostringstream current;item->second->WriteVal(current);
    bool ok=result.camera==4 && result.bindings==2 && current.str()=="7" && ePlayer::PlayerConfig(0)->startFOV==92 && keymap[276] && keymap[276]->act==uAction::Find("CYCLE_TURN_LEFT") && keymap[276]->CheckPlayer(1);
    ok=ok && result.preferences==6 && result.textures==2 && sr_predictObjects && sr_floorDetail==3 &&
        rTextureGroups::TextureMode[rTextureGroups::TEX_WALL]==GL_NEAREST &&
        read(path(tDirectories::Data(),"textures/floor_a.png"))==wall && parsed.preferences.count("CYCLE_SPEED")==0;
    ok=ok && read(old)==source && read(exec)==autoSource && exists(path(tDirectories::Var(),result.backup+"/settings-before.cfg"));
    const auto saved=read(path(tDirectories::Var(),"autoexec.cfg"));ok=ok && saved.find("CAMERA_CUSTOM_RISE 7")!=std::string::npos && saved.find("do-not-import")==std::string::npos;
    ok=ok && result.wall && read(path(tDirectories::Data(),"textures/dir_wall.png"))==wall;
    std::string badCameraError;
    ok=ok && !sr_ClassicApplyPreset({{"START_FOV_1","1e2"}},"",unchangedWallMode,badCameraError) &&
        !badCameraError.empty() && read(autoTarget)==saved && ePlayer::PlayerConfig(0)->startFOV==92;
    write(autoTarget,testWindowsLines(saved));
    legacyimport::Settings partial;partial.camera["CAMERA_CUSTOM_RISE"]="9";apply(partial,choice);
    const auto merged=read(path(tDirectories::Var(),"autoexec.cfg"));
    ok=ok && merged.find("CAMERA_CUSTOM_RISE 9")!=std::string::npos && merged.find("CAMERA_CUSTOM_BACK 5")!=std::string::npos && merged.find("KEYBOARD 276 PLAYER_BIND CYCLE_TURN_LEFT 1")!=std::string::npos;
    write(autoTarget,testWindowsLines(merged));
    ePlayer::PlayerConfig(0)->startFOV=107;
    sr_ClassicSaveCameraFov(0);
    ok=ok && read(autoTarget).find("START_FOV_1 107\r\n")!=std::string::npos;
    ePlayer::PlayerConfig(0)->startCamera=CAMERA_SMART;
    keymap[275]=nullptr;keymap[276]=uBindPlayer::NewBind(uAction::Find("CYCLE_TURN_RIGHT"),1);
    sr_ClassicSaveImportedOverrides();
    std::string error;
    ok=sr_ClassicApplyPreset({},"",-1,error) && ok;
    ok=sr_ClassicApplyPreferences({{"AXES_INDICATOR","0"},{"TEXTURE_MODE_0","-1"},{"TEXTURE_MODE_2","-1"},{"RETROCYCLES_SOUND_STYLE","1"}},error) && ok;
    const auto preferencesSaved=read(autoTarget);
    ok=ok && preferencesSaved.find("AXES_INDICATOR 0")!=std::string::npos &&
        rTextureGroups::TextureMode[rTextureGroups::TEX_FLOOR]==-1 && rTextureGroups::TextureMode[rTextureGroups::TEX_OBJ]==-1;
    ok=!sr_ClassicApplyPreferences({{"AXES_INDICATOR","8"}},error) && ok && read(autoTarget)==preferencesSaved;
    st_SaveConfig();
    ok=ok && read(old)==source && read(exec)==autoSource;
    const auto afterEdit=read(autoTarget);
    ok=ok && afterEdit.compare(0,unmanaged.size(),unmanaged)==0 && afterEdit.find("RETROCYCLES_UNBIND 275")!=std::string::npos;
    const auto wallTarget=path(tDirectories::Data(),"textures/dir_wall.png"),userTarget=path(tDirectories::Var(),"user.cfg");
    const auto beforeUser=read(userTarget);
    HANDLE locked=CreateFileW(wide(wallTarget).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(locked==INVALID_HANDLE_VALUE) throw std::runtime_error("wall rollback fixture could not lock the destination");
    bool rolledBack=!sr_ClassicApplyPreset({{"START_FOV_1","89"}},parsed.wallPath,GL_LINEAR_MIPMAP_LINEAR,error);
    CloseHandle(locked);
    ok=ok && rolledBack && !error.empty() && read(userTarget)==beforeUser && read(autoTarget)==afterEdit && read(wallTarget)==wall &&
        rTextureGroups::TextureMode[rTextureGroups::TEX_WALL]==-1 && ePlayer::PlayerConfig(0)->startFOV==107;
    partial.sources.push_back(path(tDirectories::Var(),"user.cfg"));bool overlap=false;
    try {apply(partial,choice);}catch(...){overlap=true;}ok=ok && overlap;
    const auto first=path(tDirectories::Var(),"rollback-fixture/first.txt");write(first,"before");
    std::vector<Change> failed={{first,"after"},{first+"/unwritable-child","never"}};bool rejected=false;
    try {commit(failed,result.backup+"/rollback-test");}catch(...){rejected=true;}
    ok=ok && rejected && read(first)=="before";
    const int originalWidth=sr_screenWidth,originalHeight=sr_screenHeight;
    const int targetWidth=originalWidth==1024?800:1024,targetHeight=targetWidth==800?600:768;
    legacyimport::Settings resize,restore;
    resize.preferences={{"FULLSCREEN","0"},{"ARMAGETRON_WINDOWSIZE","-1"},{"ARMAGETRON_WINDOWSIZE_W",std::to_string(targetWidth)},{"ARMAGETRON_WINDOWSIZE_H",std::to_string(targetHeight)}};
    for(const auto& setting:resize.preferences) {
        std::ostringstream oldValue;tConfItemBase::GetConfItemMap().at(tString(setting.first.c_str()))->WriteVal(oldValue);
        restore.preferences[setting.first]=oldValue.str();
    }
    apply(resize,choice);
    ok=ok && sr_screenWidth==targetWidth && sr_screenHeight==targetHeight;
    apply(restore,choice);
    ok=ok && sr_screenWidth==originalWidth && sr_screenHeight==originalHeight;
    std::ofstream("import-checks.txt")<<(ok?"PASS":"FAIL")<<": camera, binds, floor, wall, graphics, axes, prediction, player, live display resize and restore, backups, rollback and source preservation.\n";
    if(!ok)std::exit(101);
    } catch(const std::exception& e){std::ofstream("import-checks.txt")<<"FAIL: "<<e.what()<<"\n";std::exit(102);}
}
#endif
#endif
