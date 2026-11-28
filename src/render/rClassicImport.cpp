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
#include "tDirectories.h"
#include "tConfiguration.h"
#include "rTexture.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <locale>
#include <functional>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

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
struct Choice {bool camera=true,bindings=true,wall=true;};
struct Result {size_t camera=0,bindings=0;bool wall=false;std::string backup;};
Result apply(const legacyimport::Settings& settings,const Choice& choice) {
    Result result;std::vector<std::pair<tConfItemBase*,std::string>> oldValues;
    const auto userTarget=path(tDirectories::Var(),"user.cfg"),execTarget=path(tDirectories::Var(),"autoexec.cfg"),wallTarget=path(tDirectories::Data(),"textures/dir_wall.png");
    std::vector<std::string> sources=settings.sources;if(!settings.wallPath.empty())sources.push_back(settings.wallPath);
    for(const auto& source:sources)for(const auto& target:{userTarget,execTarget,wallTarget})
        if(sameFile(source,target))throw std::runtime_error("this is the current profile. choose your other installation or profile to keep the source untouched");
    std::vector<std::pair<std::string,std::string>> camera;
    const auto& conf=tConfItemBase::GetConfItemMap();
    if(choice.camera)for(const auto& entry:settings.camera) {
        auto item=conf.find(tString(entry.first.c_str()));if(item==conf.end() || !item->second->Writable())continue;
        if(entry.first.compare(0,10,"START_CAM_")==0) {
            int value=std::atoi(entry.second.c_str());if(value<0 || value>6)continue;
        }
        std::ostringstream previous;item->second->WriteVal(previous);oldValues.push_back({item->second,previous.str()});camera.push_back(entry);
    }
    std::vector<legacyimport::Binding> bindings;
    if(choice.bindings)for(const auto& b:settings.bindings)
        if(b.key>=0 && b.key<SDLK_NEWLAST && b.player>=0 && b.player<=4 && uAction::Find(b.action.c_str()))bindings.push_back(b);
    std::string image;
    if(choice.wall && !settings.wallPath.empty()) {
        image=read(settings.wallPath);
        const unsigned char signature[]={137,80,78,71,13,10,26,10};
        if(image.size()<33 || !std::equal(signature,signature+8,reinterpret_cast<const unsigned char*>(image.data())) || image.substr(12,4)!="IHDR")throw std::runtime_error("dir_wall.png is not a PNG image");
        const auto pngInt=[&](size_t at){const auto* b=reinterpret_cast<const unsigned char*>(image.data()+at);return (unsigned(b[0])<<24)|(unsigned(b[1])<<16)|(unsigned(b[2])<<8)|b[3];};
        if(pngInt(8)!=13 || !pngInt(16) || !pngInt(20) || pngInt(16)>8192 || pngInt(20)>8192)throw std::runtime_error("the wall texture must be at most 8192 pixels per side");
        SDL_Surface* texture=IMG_Load_RW(SDL_RWFromConstMem(image.data(),int(image.size())),1);
        if(!texture)throw std::runtime_error("dir_wall.png could not be loaded");
        const bool valid=texture->w>0 && texture->h>0 && texture->w<=8192 && texture->h<=8192;SDL_FreeSurface(texture);
        if(!valid)throw std::runtime_error("the wall texture must be at most 8192 pixels per side");
    }
    if(camera.empty() && bindings.empty() && image.empty())throw std::runtime_error("no compatible settings were selected");
    std::vector<tJUST_CONTROLLED_PTR<uBind>> oldBindings(SDLK_NEWLAST);
    for(int i=0;i<SDLK_NEWLAST;++i)oldBindings[i]=keymap[i];
    std::ostringstream snapshot;tConfItemBase::SaveAll(snapshot);
    SYSTEMTIME now;GetLocalTime(&now);char stamp[96];
    std::snprintf(stamp,sizeof(stamp),"import-backups/%04u%02u%02u-%02u%02u%02u-%lu",now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,GetTickCount());result.backup=stamp;
    write(path(tDirectories::Var(),result.backup+"/settings-before.cfg"),snapshot.str());
    try {
        for(size_t i=0;i<camera.size();++i) {
            std::istringstream value(camera[i].second);oldValues[i].first->ReadVal(value);
            if(value.fail())throw std::runtime_error("a camera value is incompatible with this version");
        }
        su_ClearKeys();
        for(const auto& b:bindings)keymap[b.key]=uBindPlayer::NewBind(uAction::Find(b.action.c_str()),b.player);
        std::ostringstream saved;tConfItemBase::SaveAll(saved);
        std::vector<Change> changes;
        changes.push_back({userTarget,saved.str()});
        if(!camera.empty() || !bindings.empty()) {
            std::string contents=exists(execTarget)?read(execTarget):std::string();
            const std::string begin="# retrocycles imported setup: begin",end="# retrocycles imported setup: end";
            auto a=contents.find(begin),b=a==std::string::npos?std::string::npos:contents.find(end,a);
            std::map<std::string,std::string> storedCamera;std::map<int,legacyimport::Binding> storedBindings;
            if(a!=std::string::npos && b!=std::string::npos) {
                std::istringstream lines(contents.substr(a+begin.size(),b-a-begin.size()));std::string line;
                while(std::getline(lines,line)) {
                    std::istringstream words(line);std::string key,value,extra;words>>key;
                    if(key=="KEYBOARD") {
                        legacyimport::Binding binding;std::string type;
                        if(words>>binding.key>>type>>binding.action>>binding.player && !(words>>extra) && type=="PLAYER_BIND" && binding.key>=0 && binding.key<SDLK_NEWLAST && binding.player>=0 && binding.player<=4 && uAction::Find(binding.action.c_str()))storedBindings[binding.key]=binding;
                    } else if(legacyimport::isCameraSetting(key) && words>>value && !(words>>extra)) {
                        std::istringstream number(value);number.imbue(std::locale::classic());float f;
                        if(number>>f && number.eof() && std::isfinite(f))storedCamera[key]=value;
                    }
                }
                contents.erase(a,b+end.size()-a);
            }
            for(const auto& item:camera)storedCamera[item.first]=item.second;
            for(const auto& binding:bindings)storedBindings[binding.key]=binding;
            std::ostringstream imported;
            for(const auto& item:storedCamera)imported<<item.first<<" "<<item.second<<"\n";
            for(const auto& item:storedBindings)imported<<"KEYBOARD "<<item.first<<" PLAYER_BIND "<<item.second.action<<" "<<item.second.player<<"\n";
            contents+="\n"+begin+"\n"+imported.str()+end+"\n";
            changes.push_back({execTarget,contents});
        }
        if(!image.empty())changes.push_back({wallTarget,image});
        commit(changes,result.backup);
    } catch(...) {
        for(const auto& old:oldValues){std::istringstream value(old.second);old.first->ReadVal(value);}
        for(int i=0;i<SDLK_NEWLAST;++i)keymap[i]=oldBindings[i];
        throw;
    }
    result.camera=camera.size();result.bindings=bindings.size();result.wall=!image.empty();
    if(result.wall)rITexture::UnloadAll();
    return result;
}
class Action:public uMenuItemAction {
    std::function<void()> action;
public:Action(uMenu& menu,const std::string& title,const std::string& help,std::function<void()> fn):uMenuItemAction(&menu,tOutput(title.c_str()),tOutput(help.c_str())),action(fn){}
    void Enter() override {action();}
};
class Toggle:public uMenuItemSelection<bool> {
public:Toggle(uMenu* menu,const tOutput& label,const tOutput& help,bool& value):uMenuItemSelection<bool>(menu,label,help,value) {NewChoice("off","",false);NewChoice("on","",true);}
    void Enter() override {LeftRight(1);}
};
void message(const char* title,const std::string& text) {uMenu::Message(tOutput(title),tOutput(text.c_str()));}
void preview(const std::string& root) {
    try {
        const auto settings=legacyimport::inspect(root);
        if(settings.camera.empty() && settings.bindings.empty() && settings.wallPath.empty()) {
            std::string explanation="no compatible camera settings, keybinds or dir_wall.png were found.\nchoose the old game's installation or profile folder.\n";
            for(const auto& note:settings.notes)explanation+=note+"\n";
            message("nothing to import",explanation);return;
        }
        Choice choice;choice.camera=!settings.camera.empty();choice.bindings=!settings.bindings.empty();choice.wall=!settings.wallPath.empty();
        uMenu menu(tOutput("bring your setup"),false);menu.SetPlainBackground();menu.SetCenter(-.64f);
        uMenuItemExit back(&menu,tOutput("back"),tOutput("leave your current setup unchanged."));
        std::string summary="found in: "+root+"\n";
        for(const auto& source:settings.sources)summary+=source+"\n";
        if(!settings.wallPath.empty())summary+=settings.wallPath+"\n";
        for(const auto& note:settings.notes)summary+=note+"\n";
        Action details(menu,"view source",summary,[&](){message("source",summary);});
        Toggle wall(&menu,tOutput((std::string("wall texture / ")+(choice.wall?"found":"not found")).c_str()),tOutput("copy dir_wall.png into this profile."),choice.wall);
        Toggle binds(&menu,tOutput(("keybinds / "+std::to_string(settings.bindings.size())+" found").c_str()),tOutput("copy compatible bindings; keep keys that the old files do not specify."),choice.bindings);
        Toggle camera(&menu,tOutput(("camera / "+std::to_string(settings.camera.size())+" found").c_str()),tOutput("copy camera values from user.cfg and autoexec.cfg."),choice.camera);
        Action import(menu,"import settings","copy the selected setup. your old installation is untouched; current settings are backed up.",[&]() {
            try {auto result=apply(settings,choice);message("your setup is ready",std::to_string(result.bindings)+" keybinds and "+std::to_string(result.camera)+" camera settings copied.\n"+(result.wall?"wall texture copied.\n":"")+"saved to this profile. camera changes fully take effect next round.\nbackup: "+result.backup);menu.Exit();}
            catch(const std::exception& e){message("could not import",e.what());}
        });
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
void browse(){try {auto root=chooseFolder();if(!root.empty())preview(root);}catch(const std::exception& e){message("could not open folders",e.what());}}
void steam() {
    try {
        const auto games=legacyimport::steamGames();
        if(games.empty()){message("no steam copy found","choose 'find my game' and select your original game or profile folder.");return;}
        uMenu menu(tOutput("your steam copies"),false);menu.SetPlainBackground();
        uMenuItemExit back(&menu,tOutput("back"),tOutput("return to import settings."));
        std::vector<std::unique_ptr<Action>> entries;
        for(const auto& game:games)entries.emplace_back(new Action(menu,game.name,game.root,[game](){preview(game.root);}));
        menu.SetSelected(menu.NumItems()-1);menu.Enter();
    }catch(const std::exception& e){message("could not find steam",e.what());}
}
}
void sr_ClassicImportMenu() {
    uMenu menu(tOutput("import old settings"),false);menu.SetPlainBackground();menu.SetCenter(-.58f);
    uMenuItemExit back(&menu,tOutput("back"),tOutput("return to display settings."));
    Action custom(menu,"find my game","choose an original game or profile folder. preview camera, keybinds and wall texture before importing.",browse);
    Action automatic(menu,"steam","find installed retrocycles or armagetron copies and saved profiles.",steam);
    menu.SetSelected(automatic.GetID());menu.Enter();
}

#ifdef AA_TEST_DRIVER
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
    const bool ok=rise.str()=="9" && back.str()=="5" && keymap[276] && keymap[276]->act==uAction::Find("CYCLE_TURN_LEFT") && keymap[276]->CheckPlayer(1);
    std::ofstream("import-reload-checks.txt")<<(ok?"PASS":"FAIL")<<": camera values and keybinds persisted across an actual process restart.\n";
    if(!ok)std::exit(103);
}
void aaTestClassicImport() {
    try {
    const auto root=path(tDirectories::Var(),"import-fixture/root.txt");const auto folder=root.substr(0,root.find_last_of("/\\"));
    const auto old=path(tDirectories::Var(),"import-fixture/user.cfg"),exec=path(tDirectories::Var(),"import-fixture/autoexec.cfg");
    write(old,"CAMERA_CUSTOM_RISE 4\nCAMERA_CUSTOM_BACK 5\nKEYBOARD 276 PLAYER_BIND CYCLE_TURN_LEFT 1\n");
    write(exec,"CAMERA_CUSTOM_RISE 7\nSERVER_NAME do-not-import\n");
    const std::string wall=read(static_cast<const char*>(tDirectories::Data().GetReadPath("textures/dir_wall.png")));
    write(path(tDirectories::Var(),"import-fixture/textures/dir_wall.png"),wall);
    const std::string source=read(old),autoSource=read(exec);
    const auto parsed=legacyimport::inspect(folder);Choice choice;
    auto result=apply(parsed,choice);
    auto item=tConfItemBase::GetConfItemMap().find(tString("CAMERA_CUSTOM_RISE"));std::ostringstream current;item->second->WriteVal(current);
    bool ok=result.camera==2 && result.bindings==1 && current.str()=="7" && keymap[276] && keymap[276]->act==uAction::Find("CYCLE_TURN_LEFT") && keymap[276]->CheckPlayer(1);
    ok=ok && read(old)==source && read(exec)==autoSource && exists(path(tDirectories::Var(),result.backup+"/settings-before.cfg"));
    const auto saved=read(path(tDirectories::Var(),"autoexec.cfg"));ok=ok && saved.find("CAMERA_CUSTOM_RISE 7")!=std::string::npos && saved.find("do-not-import")==std::string::npos;
    ok=ok && result.wall && read(path(tDirectories::Data(),"textures/dir_wall.png"))==wall;
    legacyimport::Settings partial;partial.camera["CAMERA_CUSTOM_RISE"]="9";apply(partial,choice);
    const auto merged=read(path(tDirectories::Var(),"autoexec.cfg"));
    ok=ok && merged.find("CAMERA_CUSTOM_RISE 9")!=std::string::npos && merged.find("CAMERA_CUSTOM_BACK 5")!=std::string::npos && merged.find("KEYBOARD 276 PLAYER_BIND CYCLE_TURN_LEFT 1")!=std::string::npos;
    partial.sources.push_back(path(tDirectories::Var(),"user.cfg"));bool overlap=false;
    try {apply(partial,choice);}catch(...){overlap=true;}ok=ok && overlap;
    const auto first=path(tDirectories::Var(),"rollback-fixture/first.txt");write(first,"before");
    std::vector<Change> failed={{first,"after"},{first+"/unwritable-child","never"}};bool rejected=false;
    try {commit(failed,result.backup+"/rollback-test");}catch(...){rejected=true;}
    ok=ok && rejected && read(first)=="before";
    std::ofstream("import-checks.txt")<<(ok?"PASS":"FAIL")<<": discovery, camera override, live keybinds, wall texture, merged persistence, backup, rollback, source overlap rejection and preservation.\n";
    if(!ok)std::exit(101);
    } catch(const std::exception& e){std::ofstream("import-checks.txt")<<"FAIL: "<<e.what()<<"\n";std::exit(102);}
}
#endif
#endif
