#ifndef RCL_PERSONAL_SERVICE_H
#define RCL_PERSONAL_SERVICE_H
#include "protocol.h"
#include <future>
#include <chrono>

namespace rclPersonal {
struct Reply {int status=0;std::string body;};
class Service {
    std::string token,requestId,requestSecret,revoke,job,requestedMode="tst",requestedSearch,requestedPlayer,jobPlayer,jobSearch;
    int requestedPage=0,generation=0,jobGeneration=0;
    bool wantPlayer=false,initialized=false,wantStart=false,wantBoard=false,sessionOnly=false,boardRetry=false;
    std::future<Reply> pending;
    std::chrono::steady_clock::time_point nextProfile{},nextPoll{},nextBoard{},deadline{};
    void launch(const std::string& kind,const std::string& method,const std::string& path,const std::string& body={},const std::string& credential={});
public:
    Snapshot profile,publicProfile;
    std::string playerError,publicSlug;
    bool playerLoading=false;
    Board leaderboard;
    std::string message,code,boardError;
    bool connected=false,connecting=false,profileLoading=false,boardLoading=false;
    void tick(); // Called only by the personal menu, never the driving loop.
    void signIn();
    void signOut();
    void cancel();
    void refresh();
    void requestBoard(const std::string& mode,int page,const std::string& search={});
    void requestPlayer(const std::string& slug);
};
Service& service();
bool openAccountWebsite(const std::string& id={});
bool openProfileWebsite(const std::string& slug);
}
#endif
