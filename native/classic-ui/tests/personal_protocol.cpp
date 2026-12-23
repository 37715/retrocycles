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
    const auto detail=body+"identity_extra\tGB\t2026\nstats\ttst\tgold\tGB\t1.25\t0\t0\t10\t0\t2026-12-01\nform\ttst\t0,-8,14\nplaces\ttst\t0,2,4,4\nextra\ttst\tGold%20I\t100\nhonours\tready\t1\nhonour\tTST%2040\t2026-11-01\tTeam\ttst\n";
    auto detailed=snapshot(parse(detail));
    assert(detailed.stats["tst"].wins=="0"&&detailed.stats["tst"].form[1]==-8);
    assert(detailed.honours[0].series=="tst"&&detailed.year==2026);
    auto rich=board(parse("RCLHUB1\nboard\ttst\t0\t1\t2026\nplayer\t1\tPlayer\tp\tGold\t50\t10\nstats\tp\tgold\tGB\t\t0\t0\t10\t0\t\nform\tp\t0,-8,14\n"));
    assert(rich.players[0].stats.kd.empty()&&rich.players[0].stats.winRate=="0");
    rejects([&]{snapshot(parse(body+"form\ttst\t0,nan\n"));});
    rejects([&]{snapshot(parse(body+"places\ttst\t-1,2\n"));});
    rejects([&]{snapshot(parse(body+"form\ttst\t0,\n"));});
    rejects([]{board(parse("RCLHUB1\nboard\ttst\t0\t1\t2026\nform\tunknown\t1\n"));});
    auto shared=board(parse("RCLHUB1\nboard\ttst\t0\t2\t2026\nplayer\t1\tPlayer\tp\tGold\t50\t10\nform\tp\t1\nplayer\t2\tPlayer\tp\tGold\t40\t20\nform\tp\t2\n"));
    assert(shared.players[0].stats.form[0]==1&&shared.players[1].stats.form[0]==2);
    std::cout<<"PASS: bounded profile/leaderboard protocol, missing vs zero stats, encoding and malformed input rejection\n";
}
