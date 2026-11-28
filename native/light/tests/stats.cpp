#include "../../../src/tron/gLightStats.h"
#include <cassert>
#include <iostream>
using namespace lightstats;
int main() {
 Ledger l;auto a=l.begin(100,1);
 assert(l.death(a));assert(!l.death(a));assert(l.credit(a,2,false));assert(!l.credit(a,2,false));
 assert(l.get(1).deaths==1 && l.get(2).kills==1);
 l.retire(100);auto b=l.begin(100,1);assert(a!=b && l.find(100)==b);
 assert(l.death(b));assert(!l.credit(b,1,false));assert(l.get(1).kills==0);
 auto c=l.begin(200,3);l.death(c);assert(!l.credit(c,2,true));assert(l.get(2).kills==1);
 assert(l.get(1).deaths==2 && l.get(3).deaths==1);l.forget(1);assert(l.get(1).deaths==0);
 std::vector<Name> names={{1,"one rider"},{2,"two"},{3,"three"}};
 auto n=parse("two core dumped one rider for 30 points.",names);assert(n.killer==2 && n.victim==1 && n.points==30);
 assert(parse("two core dumped one rider for 7 points.",names).points==7);
 assert(!parse("two core dumped one rider for 999999999999999999999 points.",names).victim);
 assert(parse("two core dumped one rider.",names).victim==1);
 assert(parse("one rider committed suicide and lost 1 points.",names).killer==1);
 assert(parse("two core dumped teammate one rider! Boo! No points for that!",names).teamkill);
 assert(!parse("three: two core dumped one rider.",names).victim);
 assert(!parse("two got 30 points for conquering one rider's base.",names).victim);
 assert(!parse("two core dumped one rider for thirty points.",names).victim);
 assert(!parse("two core dumped one rider for 3 points. hello",names).victim);
 names.push_back({4,"one rider"});assert(!parse("two core dumped one rider.",names).victim);
 assert(!l.death(0) && !l.credit(999,2,false));
 NoticeQueue q;Notice frag;frag.killer=2;frag.victim=1;
 assert(!q.announced(frag,20,0,100,10,false).life); // notice before sync does not fabricate death
 assert(q.died(20,10.2).killer==2);assert(!q.died(20,10.3).killer);
 assert(q.announced(frag,21,21,.1,11,true).life==21); // sync before notice
 assert(!q.announced(frag,22,21,.5,11.5,false).life); // ambiguous rapid respawn
 assert(!q.died(22,11.6).killer);
 assert(q.announced(frag,0,21,.8,11.8,true).life==21); // removed object, recent death
 assert(!q.announced(frag,0,21,3,14,true).life); // stale death
 q.announced(frag,30,0,100,20,false);assert(!q.died(30,23).killer); // stale notice
 q.announced(frag,31,0,100,25,false);q.retire(31);assert(!q.died(31,25.2).killer);
 q.announced(frag,32,0,100,26,false);q.forget(2);assert(!q.died(32,26.2).killer);
 q.announced(frag,33,0,100,27,false);q.forget(1);assert(!q.died(33,27.2).killer);
 auto live=l.begin(777,3);auto oldPending=l.begin(778,1);l.death(oldPending);l.resetMatch();
 assert(l.get(2).kills==0 && l.get(3).deaths==0);
 assert(!l.credit(c,2,false) && !l.credit(oldPending,2,false));assert(l.death(live) && l.credit(live,2,false));
 assert(l.get(2).kills==1 && l.get(3).deaths==1);
 assert(!q.announced(frag,42,41,.1,35,false).life); // delayed old-match notice after respawn
 assert(!q.died(42,35.1).killer);
 assert(matchResetNotice("Resetting scores...") && matchResetNotice("Remise a zero des scores..."));
 assert(matchResetNotice("Setzte Punktzahlen zur\374ck...") && matchResetNotice("Kasowanie wynik\303\263w..."));
 assert(!matchResetNotice("player: Resetting scores..."));
 // Local names can retain whitespace which the authoritative server strips.
 std::vector<Name> padded={{1,"detach "},{2," target "},{3,"other rider"}};
 auto trimFrag=parse("detach core dumped target for 30 points.",padded);
 if(trimFrag.killer!=1 || trimFrag.victim!=2 || trimFrag.points!=30) {
  std::cerr<<"FAIL: server-trimmed detach kill did not match saved trailing-space name\n";return 1;
 }
 assert(parse("detach  core dumped  target  for 7 points.",padded).points==7);
 padded[0].text=" \tdetach \t";
 assert(parse("detach core dumped target for 125 points.",padded).killer==1);
 assert(parse("other  rider core dumped target.",padded).killer==3);
 assert(parse("target committed suicide.",padded).killer==2);
 assert(parse("detach core dumped teammate target! Boo! No points for that!",padded).teamkill);
 assert(!parse("other rider: detach core dumped target for 30 points.",padded).victim);
 assert(!parse("detach was awarded 30 points for conquering target's base.",padded).victim);
 assert(!parse("Detach core dumped target for 30 points.",padded).victim);
 padded.push_back({4,"detach"});assert(!parse("detach core dumped target for 30 points.",padded).victim);
 padded.pop_back();padded.push_back({4,"target"});assert(!parse("detach core dumped target for 30 points.",padded).victim);
 padded={{1," \t"},{2,"target"}};assert(!parse(" core dumped target for 30 points.",padded).victim);
 std::cout<<"stats: whitespace-safe unique names, dedup, attribution ordering, cross-match delayed notices, match totals reset, surviving lives and multilingual reset notices passed\n";
}
