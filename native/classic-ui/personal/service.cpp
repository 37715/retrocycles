// Browser-approved, read-only RCL account connection. GPL-2.0-or-later.
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#include <wincred.h>
#include <shellapi.h>
#endif
#include "service.h"
#include <thread>
#include <cctype>

namespace rclPersonal {
namespace {
using Clock=std::chrono::steady_clock;
#if defined(_WIN32) && !defined(AA_TEST_DRIVER)
const wchar_t* credentialName=L"Retrocycles/RCL/personal-profile-v1";
#endif
Reply request(const std::string& method,const std::string& path,const std::string& body,const std::string& token) {
#if defined(_WIN32) && !defined(AA_TEST_DRIVER)
    struct Handle {HINTERNET h;~Handle(){if(h)WinHttpCloseHandle(h);}operator HINTERNET()const{return h;}};
    Handle session{WinHttpOpen(L"retrocycles-personal/1",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.h || !WinHttpSetTimeouts(session,5000,5000,10000,10000))return {};
    Handle connection{WinHttpConnect(session,L"retrocyclesleague.com",INTERNET_DEFAULT_HTTPS_PORT,0)};
    if(!connection.h)return {};
    std::wstring verb(method.begin(),method.end()),route(path.begin(),path.end());
    Handle call{WinHttpOpenRequest(connection,verb.c_str(),route.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE)};
    if(!call.h)return {};
    DWORD disabled=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_AUTHENTICATION;
    if(!WinHttpSetOption(call,WINHTTP_OPTION_DISABLE_FEATURE,&disabled,sizeof(disabled)))return {};
    std::wstring headers=L"Accept: text/plain\r\nContent-Type: application/x-www-form-urlencoded\r\n";
    if(!token.empty())headers+=L"Authorization: Bearer "+std::wstring(token.begin(),token.end())+L"\r\n";
    if(!WinHttpSendRequest(call,headers.c_str(),DWORD(-1),body.empty()?WINHTTP_NO_REQUEST_DATA:const_cast<char*>(body.data()),DWORD(body.size()),DWORD(body.size()),0)||!WinHttpReceiveResponse(call,nullptr))return {};
    DWORD status=0,length=sizeof(status);
    if(!WinHttpQueryHeaders(call,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&length,WINHTTP_NO_HEADER_INDEX))return {};
    Reply reply;reply.status=int(status);const auto limit=Clock::now()+std::chrono::seconds(20);
    char buffer[4096];DWORD read=0;
    do {
        if(Clock::now()>limit || !WinHttpReadData(call,buffer,sizeof(buffer),&read)||reply.body.size()+read>131072)return {};
        reply.body.append(buffer,read);
    } while(read);
    return reply;
#else
    (void)method;(void)path;(void)body;(void)token;return {};
#endif
}
std::string loadCredential() {
#if defined(_WIN32) && !defined(AA_TEST_DRIVER)
    PCREDENTIALW saved=nullptr;
    if(CredReadW(credentialName,CRED_TYPE_GENERIC,0,&saved)) {
        std::string value(reinterpret_cast<char*>(saved->CredentialBlob),saved->CredentialBlobSize);
        SecureZeroMemory(saved->CredentialBlob,saved->CredentialBlobSize);CredFree(saved);
        return hexValue(value,64)?value:std::string();
    }
#endif
    return {};
}
bool saveCredential(const std::string& value) {
#if defined(_WIN32) && !defined(AA_TEST_DRIVER)
    CREDENTIALW saved={};saved.Type=CRED_TYPE_GENERIC;saved.TargetName=const_cast<wchar_t*>(credentialName);
    saved.UserName=const_cast<wchar_t*>(L"RCL personal profile");saved.Persist=CRED_PERSIST_LOCAL_MACHINE;
    saved.CredentialBlobSize=DWORD(value.size());saved.CredentialBlob=reinterpret_cast<LPBYTE>(const_cast<char*>(value.data()));
    return CredWriteW(&saved,0)!=FALSE;
#else
    (void)value;return false;
#endif
}
bool deleteCredential() {
#if defined(_WIN32) && !defined(AA_TEST_DRIVER)
    if(CredDeleteW(credentialName,CRED_TYPE_GENERIC,0)||GetLastError()==ERROR_NOT_FOUND)return true;
    // If deletion is refused but replacement is allowed, invalidate the saved
    // value so a later launch cannot restore it.
    return saveCredential("");
#else
    return true;
#endif
}
bool browser(const std::string& relative) {
#if defined(_WIN32) && !defined(AA_TEST_DRIVER)
    const std::string url="https://retrocyclesleague.com"+relative;
    return reinterpret_cast<INT_PTR>(ShellExecuteA(nullptr,"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32;
#else
    (void)relative;return false;
#endif
}
}
bool openAccountWebsite(const std::string& id) {
    if(!id.empty()&&!hexValue(id,32))return false;
    return browser("/client/connect"+(id.empty()?std::string():"?request="+id));
}
bool openProfileWebsite(const std::string& slug) {return !slug.empty() && slug.size()<=512 && browser("/player/"+encode(slug));}
Service& service() {static Service instance;return instance;}
void Service::launch(const std::string& kind,const std::string& method,const std::string& path,const std::string& body,const std::string& credential) {
    job=kind;jobGeneration=generation;
    // A task owns every request input. Its future does not block menu shutdown;
    // the bounded worker has no references to the menu or service object.
    std::packaged_task<Reply()> task([method,path,body,credential]{return request(method,path,body,credential);});
    pending=task.get_future();std::thread(std::move(task)).detach();
}
void Service::signIn() {if(connecting||connected)return;++generation;token.clear();deleteCredential();wantStart=true;connecting=true;profileLoading=false;message="opening your RCL sign-in...";code.clear();}
void Service::cancel() {++generation;wantStart=false;connecting=false;profileLoading=false;requestId.clear();requestSecret.clear();code.clear();message.clear();}
void Service::signOut() {
    revoke=token;token.clear();const bool cleared=deleteCredential();cancel();connected=false;profileLoading=false;profile=Snapshot();
    message=cleared?"signed out":"Windows could not clear saved sign-in; revoke connections on the website.";
}
void Service::refresh() {nextProfile={};message.clear();if(!leaderboard.mode.empty())requestBoard(leaderboard.mode,leaderboard.page,requestedSearch);}
void Service::requestPlayer(const std::string& slug) {
    if(slug.empty()||slug.size()>512)return;
    requestedPlayer=slug;wantPlayer=true;playerLoading=true;playerError.clear();
}
void Service::requestBoard(const std::string& selected,int page,const std::string& search) {
    if(!mode(selected)||page<0||page>500)return;
    requestedMode=selected;requestedPage=page;requestedSearch=search;wantBoard=true;boardRetry=false;boardLoading=true;boardError.clear();
}
void Service::tick() {
    if(!initialized) {initialized=true;token=loadCredential();}
    const auto now=Clock::now();
    if(pending.valid()) {
        if(pending.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        Reply reply;try {reply=pending.get();}catch(...){}
        if(jobGeneration==generation || job=="revoke" || job=="board" || job=="player") {
            try {
                if(job=="revoke") {if(reply.status!=200)message="signed out here; revoke other connections on the website.";}
                else if(job=="profile" && reply.status==401) {
                    token.clear();deleteCredential();connected=false;profileLoading=false;profile=Snapshot();message="sign in again to reconnect your profile.";
                } else {
                    if(reply.status!=200)throw std::runtime_error("request failed");
                    const auto rows=parse(reply.body);
                    if(job=="start") {
                        if(rows.size()!=1||rows[0].size()!=4||rows[0][0]!="connect"||!hexValue(rows[0][1],32)||!hexValue(rows[0][2],64))throw std::runtime_error("invalid connection");
                        requestId=rows[0][1];requestSecret=rows[0][2];code=requestId.substr(0,8);
                        std::transform(code.begin(),code.end(),code.begin(),[](unsigned char c){return char(std::toupper(c));});
                        if(code!=rows[0][3])throw std::runtime_error("invalid verification code");
                        deadline=now+std::chrono::minutes(10);nextPoll=now+std::chrono::seconds(3);
                        message=openAccountWebsite(requestId)?"confirm this code in your browser":"open retrocyclesleague.com/client/connect?request="+requestId;
                    } else if(job=="poll") {
                        if(rows.size()!=1||rows[0].size()!=2)throw std::runtime_error("invalid sign-in");
                        if(rows[0][0]=="session" && hexValue(rows[0][1],64)) {
                            token=rows[0][1];const bool saved=saveCredential(token);sessionOnly=!saved;connecting=false;requestId.clear();requestSecret.clear();code.clear();nextProfile={};
                            message=saved?"loading your profile...":"connected for this session; Windows could not save sign-in.";
                        } else if(rows[0][0]=="state" && rows[0][1]=="expired") {cancel();message="sign-in expired. please try again.";}
                        else if(rows[0][0]!="state"||rows[0][1]!="pending")throw std::runtime_error("invalid sign-in");
                    } else if(job=="profile") {profile=snapshot(rows);connected=true;profileLoading=false;message=sessionOnly?"connected for this session; Windows could not save sign-in.":"";}
                    else if(job=="player") {
                        auto loaded=snapshot(rows);
                        if(jobPlayer==requestedPlayer) {publicProfile=loaded;publicSlug=jobPlayer;playerLoading=false;playerError.clear();}
                    } else if(job=="board") {
                        auto loaded=board(rows);
                        if(loaded.mode==requestedMode && loaded.page==requestedPage && jobSearch==requestedSearch) {leaderboard=loaded;boardLoading=false;boardRetry=false;boardError.clear();}
                    }
                }
            } catch(...) {
                if(job=="player") {if(jobPlayer==requestedPlayer){playerLoading=false;playerError="player profile temporarily unavailable. choose refresh to retry.";}}
                else if(job=="board") {boardLoading=wantBoard;boardRetry=!wantBoard;nextBoard=now+std::chrono::seconds(15);boardError="leaderboard temporarily unavailable; retrying shortly.";}
                else if(job=="start") {cancel();message="could not connect to RCL. please try again.";}
                else if(job=="profile") {profileLoading=false;message=connected?"showing your last update; RCL is temporarily unavailable.":"profile temporarily unavailable. choose refresh to retry.";}
                else message="waiting for RCL; you can retry or cancel sign-in.";
            }
        }
    }
    if(connecting && !requestId.empty() && now>=deadline) {cancel();message="sign-in expired. please try again.";}
    if(!revoke.empty()) {const auto value=revoke;revoke.clear();launch("revoke","DELETE","/api/client/v1/account",{},value);}
    else if(wantStart) {wantStart=false;launch("start","POST","/api/client/v1/connect","action=start");}
    else if(connecting && !requestId.empty() && now>=nextPoll) {nextPoll=now+std::chrono::seconds(3);launch("poll","POST","/api/client/v1/connect","action=poll&id="+requestId+"&secret="+requestSecret);}
    else if(!token.empty() && now>=nextProfile) {nextProfile=now+std::chrono::seconds(60);profileLoading=true;launch("profile","GET","/api/client/v2/account",{},token);}
    else if(wantPlayer) {wantPlayer=false;jobPlayer=requestedPlayer;launch("player","GET","/api/client/v2/player?slug="+encode(jobPlayer));}
    else if(wantBoard || (boardRetry && now>=nextBoard)) {wantBoard=false;boardRetry=false;jobSearch=requestedSearch;launch("board","GET","/api/client/v2/leaderboard?mode="+requestedMode+"&page="+std::to_string(requestedPage)+"&q="+encode(jobSearch));}
}
}
#endif
