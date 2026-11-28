// Standalone Win32 test of the read-only profile importer.
#define NOMINMAX
#include <windows.h>
#include "../../../src/ui/uLegacyImport.h"
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <utility>

namespace {
void check(bool value,const char* description) {
    if(!value) throw std::runtime_error(description);
}
std::string utf8(const std::wstring& path) {
    int n=WideCharToMultiByte(CP_UTF8,0,path.data(),int(path.size()),nullptr,0,nullptr,nullptr);
    std::string value(n,0);
    WideCharToMultiByte(CP_UTF8,0,path.data(),int(path.size()),&value[0],n,nullptr,nullptr);
    return value;
}
struct Fixture {
    std::wstring root;
    std::vector<std::pair<std::wstring,bool>> created;
    Fixture() {
        wchar_t temp[MAX_PATH];
        check(GetTempPathW(MAX_PATH,temp)!=0,"get test temp directory");
        root=std::wstring(temp)+L"import settings \u00e9 "+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount());
        mkdir(L"");
    }
    std::wstring path(const std::wstring& rel) const {return rel.empty()?root:root+L"\\"+rel;}
    void mkdir(const std::wstring& rel) {
        auto dst=path(rel);
        check(CreateDirectoryW(dst.c_str(),nullptr)!=FALSE,"create test directory");
        created.emplace_back(dst,true);
    }
    void write(const std::wstring& rel,const std::string& text) {
        auto dst=path(rel);
        HANDLE f=CreateFileW(dst.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        check(f!=INVALID_HANDLE_VALUE,"create test input");
        created.emplace_back(dst,false);
        DWORD n=0;
        bool ok=WriteFile(f,text.data(),DWORD(text.size()),&n,nullptr)!=FALSE && n==text.size();
        CloseHandle(f);
        check(ok,"write test input");
    }
    ~Fixture() {
        for(auto it=created.rbegin();it!=created.rend();++it) {
            if(it->second) RemoveDirectoryW(it->first.c_str());
            else DeleteFileW(it->first.c_str());
        }
    }
};
void run() {
    Fixture f;
    for(const auto& p:{L"installed game",L"installed game\\config",L"installed game\\var",
        L"installed game\\textures",L"installed game\\profile",L"installed game\\profile\\var",
        L"installed game\\profile\\config",L"installed game\\profile\\textures",
        L"installed game\\backups",L"installed game\\other player"}) f.mkdir(p);
    f.write(L"outside.cfg","CAMERA_CUSTOM_ZOOM 111\n");
    f.write(L"installed game\\config\\default.cfg","CAMERA_CUSTOM_ZOOM 999\n");
    f.write(L"installed game\\user.cfg","START_FOV_1 70\nCAMERA_CUSTOM_BACK 1\nKEYBOARD 44 PLAYER_BIND CYCLE_BRAKE 1\n");
    f.write(L"installed game\\var\\user.cfg","START_FOV_1 80\nSTART_CAM_4 2\n");
    f.write(L"installed game\\profile\\var\\user.cfg","START_FOV_1 90\nCAMERA_CUSTOM_BACK 2\n");
    f.write(L"installed game\\config\\autoexec.cfg","START_FOV_1 95\n");
    f.write(L"installed game\\profile\\config\\autoexec.cfg",
        "INCLUDE \"my camera.cfg\"\nSTART_FOV_1 102 # after the include\n"
        "INCLUDE ../../../outside.cfg\nINCLUDE C:\\outside.cfg\n"
        "CAMERA_SERVER_CUSTOM_BACK 42\nCAMERA_FORBID_FREE 1\nCAMERA_OVERRIDE_CUSTOM_GLANCE 1\n"
        "CAMERA_NEW_UNKNOWN 12\nALLOW_CAM_2_6 1\nALLOW_CAM_5_0 0\n"
        "START_FOV_1 180\r\nSTART_FOV_1 1e2\r\nSTART_FOV_1 0\r\nSTART_CAM_4 1.5\r\n"
        "ALLOW_CAM_2_6 2\r\nCAMWOBBLE_1 -1\r\nCAMCENTER_1 1.5\r\nAUTO_INCAM_1 1e0\r\n"
        "CAMERA_CUSTOM_RISE NaN\nCAMERA_CUSTOM_RISE 1; OTHER\n"
        "KEYBOARD 44 PLAYER_BIND GLANCE_LEFT 2\nKEYBOARD SDL_SCANCODE_R PLAYER_BIND CYCLE_BRAKE 1\n"
        "KEYBOARD 337 PLAYER_BIND CHAT 1\nKEYBOARD 336 PLAYER_BIND MOVE_RIGHT 4\n"
        "KEYBOARD 333 PLAYER_BIND CHAT 5\nKEYBOARD -2 PLAYER_BIND CHAT 1\n"
        "KEYBOARD 44 PLAYER_BIND INVALID! 2\nKEYBOARD 44 PLAYER_BIND CHAT 2 junk\n"
        "PLAYER_1 Night\\ Rider#2\nPASSWORD secret\n"
        "PREDICT_OBJECTS 1\nAXES_INDICATOR 1\nFLOOR_DETAIL 3\nFLOOR_GREEN 0.35\nTEXTURE_MODE_1 9987\n"
        "COLOR_R_1 9\nARMAGETRON_SCREENMODE 999\nSOUND_BUFFER_SHIFT 99\n"
        "INSTANT_CHAT_STRING_1_1 Hello\\ teammate\nINSTANT_CHAT_STRING_1_2 no\\nSERVER_NAME injected\n"
        "CYCLE_SPEED 77\nSERVER_NAME hidden\nCONSOLE_LOG 1\n");
    f.write(L"installed game\\profile\\config\\my camera.cfg",
        "START_FOV_1 97\r\nCAMERA_CUSTOM_BACK -1.25\r\nINCLUDE autoexec.cfg\r\n");
    f.write(L"installed game\\backups\\autoexec.cfg","CAMERA_CUSTOM_ZOOM 77\n");
    f.write(L"installed game\\other player\\user.cfg","CAMERA_CUSTOM_ZOOM 888\n");
    f.write(L"installed game\\textures\\dir_wall.png","stock");
    f.write(L"installed game\\profile\\textures\\dir_wall.png","user");
    f.write(L"installed game\\textures\\floor_a.png","stock floor");
    f.write(L"installed game\\profile\\textures\\floor_a.png","user floor");
    f.write(L"installed game\\other player\\floor_b.png","other");
    auto found=legacyimport::inspect(utf8(f.path(L"installed game")));
    check(found.camera.size()==4,"only four supported, numeric camera values");
    check(found.camera.at("START_FOV_1")=="102","profile autoexec and include order");
    check(found.camera.at("START_CAM_4")=="2" && found.camera.at("ALLOW_CAM_2_6")=="1","per-player cameras");
    check(found.camera.at("CAMERA_CUSTOM_BACK")=="-1.25","quoted relative include");
    check(found.bindings.size()==2 && found.bindings[0].key==44 && found.bindings[0].player==2 &&
          found.bindings[0].action=="GLANCE_LEFT" && found.bindings[1].key==336,"binding dedup and limits");
    check(found.sources.size()==6,"only selected profiles and requested include files");
    check(found.notes.size()==1 && found.notes[0].find("scancode")!=std::string::npos,"modern binding explanation");
    check(found.wallPath==utf8(f.path(L"installed game\\profile\\textures\\dir_wall.png")),"prefer user wall");
    check(found.preferences.size()==8 && found.preferences.at("PLAYER_1")=="Night\\ Rider#2" &&
        found.preferences.at("AXES_INDICATOR")=="1" && found.preferences.at("PREDICT_OBJECTS")=="1" &&
        found.preferences.at("FLOOR_GREEN")=="0.35" && found.preferences.at("TEXTURE_MODE_1")=="9987" &&
        found.preferences.at("INSTANT_CHAT_STRING_1_1")=="Hello\\ teammate",
        "local preferences, text escaping and bounds; foreign and executable settings excluded");
    check(found.skipped>0 && found.textures.size()==1 && found.textures.at("textures/floor_a.png")==
        utf8(f.path(L"installed game\\profile\\textures\\floor_a.png")),"user floor texture and skipped entry count");

    f.mkdir(L"profiles");f.mkdir(L"profiles\\first");f.mkdir(L"profiles\\second");
    f.write(L"profiles\\first\\user.cfg","START_FOV_1 55\n");
    f.write(L"profiles\\second\\user.cfg","START_FOV_1 115\n");
    auto ambiguous=legacyimport::inspect(utf8(f.path(L"profiles")));
    check(ambiguous.camera.empty() && !ambiguous.notes.empty(),"do not merge separate profiles");
    auto first=legacyimport::inspect(utf8(f.path(L"profiles\\first")));
    check(first.camera.at("START_FOV_1")=="55","explicitly selected profile");

    // Use this process's Program Files fallback so registry keys and the user's Steam files stay untouched.
    for(const auto& p:{L"Steam",L"Steam\\steamapps",L"Steam\\steamapps\\common",L"Steam\\steamapps\\common\\Old Game",
        L"library",L"library\\steamapps",L"library\\steamapps\\common",L"library\\steamapps\\common\\Riders",
        L"library\\steamapps\\common\\Other",L"roaming",L"roaming\\Armagetron",L"roaming\\Retrocycles",
        L"local",L"local\\Retrocycles",L"library\\steamapps\\common\\Riders\\textures"}) f.mkdir(p);
    auto library=utf8(f.path(L"library"));
    std::string escaped;
    for(char c:library) {if(c=='\\') escaped+='\\';escaped+=c;}
    f.write(L"Steam\\steamapps\\libraryfolders.vdf","\"libraryfolders\" { \"1\" { \"path\" \""+escaped+"\" } \"2\" \""+escaped+"\" }");
    f.write(L"Steam\\steamapps\\appmanifest_1.acf","\"AppState\" { \"name\" \"Armagetron Advanced\" \"installdir\" \"Old Game\" }");
    f.write(L"library\\steamapps\\appmanifest_2.acf","\"AppState\" { \"name\" \"Retrocycles\" \"installdir\" \"Riders\" }");
    f.write(L"library\\steamapps\\appmanifest_3.acf","\"AppState\" { \"name\" \"Other\" \"installdir\" \"Other\" }");
    f.write(L"library\\steamapps\\common\\Riders\\user.cfg","START_FOV_1 60\nCAMERA_CUSTOM_RISE 3\nKEYBOARD 44 PLAYER_BIND CHAT 1\nKEYBOARD 61 PLAYER_BIND CHAT 1\n");
    f.write(L"library\\steamapps\\common\\Riders\\textures\\dir_wall.png","wall texture");
    f.write(L"roaming\\Armagetron\\user.cfg","START_FOV_1 72\nCAMERA_CUSTOM_PITCH -.9\n");
    f.write(L"roaming\\Retrocycles\\user.cfg","START_FOV_1 108\nKEYBOARD 44 PLAYER_BIND CYCLE_BRAKE 1\n");
    f.write(L"local\\Retrocycles\\user.cfg","START_FOV_1 88\nCAMERA_CUSTOM_ZOOM 4\n");
    check(SetEnvironmentVariableW(L"ProgramFiles(x86)",f.root.c_str())!=FALSE,"set test Steam fallback");
    check(SetEnvironmentVariableW(L"APPDATA",f.path(L"roaming").c_str())!=FALSE,"set test profile location");
    check(SetEnvironmentVariableW(L"LOCALAPPDATA",f.path(L"local").c_str())!=FALSE,"set alternate profile location");
    auto discovered=legacyimport::steamGames();
    const auto countPath=[&](const std::wstring& expected) {
        auto s=utf8(f.path(expected));
        return std::count_if(discovered.begin(),discovered.end(),[&](const legacyimport::Candidate& c) {
            return _stricmp(c.root.c_str(),s.c_str())==0;
        });
    };
    check(countPath(L"Steam\\steamapps\\common\\Old Game")==1,"Steam root and matching manifest");
    check(countPath(L"library\\steamapps\\common\\Riders")==1,"extra Steam library deduplicated");
    check(countPath(L"library\\steamapps\\common\\Other")==0,"unrelated Steam games ignored");
    check(countPath(L"roaming\\Armagetron")==0 && countPath(L"roaming\\Retrocycles")==0 && countPath(L"local\\Retrocycles")==0,
          "only actual Steam installations are selectable");
    const auto riderPath=utf8(f.path(L"library\\steamapps\\common\\Riders"));
    auto rider=std::find_if(discovered.begin(),discovered.end(),[&](const legacyimport::Candidate& c){return _stricmp(c.root.c_str(),riderPath.c_str())==0;});
    check(rider!=discovered.end() && rider->name=="Retrocycles" && rider->profile==utf8(f.path(L"roaming\\Retrocycles")),
          "associate the matching saved profile with its game");
    auto combined=legacyimport::inspect(*rider);
    check(combined.camera.size()==2 && combined.camera.at("START_FOV_1")=="108" && combined.camera.at("CAMERA_CUSTOM_RISE")=="3",
          "saved FOV overrides installation values without mixing profiles");
    check(combined.bindings.size()==2 && combined.bindings.front().action=="CYCLE_BRAKE" && combined.bindings.back().key==61,
          "saved keys override only corresponding installation bindings");
    check(combined.sources.size()==2 && !combined.wallPath.empty(),"keep source attribution and installation wall fallback");
}
}
int main() {
    try {run();std::puts("PASS: profile import and Steam discovery; one choice per installation, matching saved preferences override FOV and bindings, unrelated profiles stay isolated.");}
    catch(const std::exception& error) {std::fprintf(stderr,"FAIL: %s\n",error.what());return 1;}
}
