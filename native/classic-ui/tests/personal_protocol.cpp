#include "../personal/protocol.h"
#include <cassert>
#include <functional>
#include <iostream>
using namespace rclPersonal;
void rejects(std::function<void()> action) {bool failed=false;try{action();}catch(const std::exception&){failed=true;}assert(failed);}
int main() {
    assert(decode(encode("name@forums / 100%"))=="name@forums / 100%");
    assert(decode("Ren%C3%A9")=="Ren\xc3\xa9");
    assert(parse("RCLHUB1\nx\t\n")[0].size()==2);
    rejects([]{parse("<html>offline</html>");});
    rejects([]{parse("RCLHUB1\nx\t%00\n");});
    rejects([]{parse("RCLHUB1\nx\t%0Ainjected\n");});
    rejects([]{parse("RCLHUB1\nx\t%qz\n");});
    rejects([]{parse(std::string(131073,'x'));});
    rejects([]{number("nan");});rejects([]{number("1extra");});
    const auto body=std::string("RCLHUB1\nidentity\tPlayer\tplayer%40forums\n")+
        "rating\ttst\tready\tGold%20II\t1200\trp\t42\t15\tgold\n"+
        "rating\tsumobar\tready\tunranked\t\trp\t\t\t\n"+
        "rating\tfortress\tunavailable\n"+
        "history\ttst\tready\nhistory\tsumobar\tready\nhistory\tfortress\tunsupported\n"+
        "match\ttst\tm1\t2026-12-07\t1\t200\t0\tFrankfurt\tGold%20II\n";
    auto profile=snapshot(parse(body));
    assert(profile.slug=="player@forums");assert(profile.matches.size()==1);
    assert(profile.matches[0].delta=="0"&&profile.matches[0].server=="Frankfurt");
    assert(profile.ratings["sumobar"].rating.empty()&&profile.ratings["fortress"].state=="unavailable");
    rejects([]{snapshot(parse("RCLHUB1\nidentity\tPlayer\tplayer\n"));});
    rejects([&]{snapshot(parse(body+"identity\tOther\tother\n"));});
    auto ranking=board(parse("RCLHUB1\nboard\ttst\t0\t1\t2026\nplayer\t1\tPlayer\tplayer\tGold\t1200\t15\n"));
    assert(ranking.total==1&&ranking.players[0].rating=="1200");
    rejects([]{board(parse("RCLHUB1\nboard\ttst\t-1\t1\t2026\n"));});
    rejects([]{board(parse("RCLHUB1\nboard\ttst\t0.5\t1\t2026\n"));});
    std::cout<<"PASS: bounded profile/leaderboard protocol, missing vs zero stats, encoding and malformed input rejection\n";
}
