// RCL personal-menu protocol. GPL-2.0-or-later.
#ifndef RCL_PERSONAL_PROTOCOL_H
#define RCL_PERSONAL_PROTOCOL_H
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace rclPersonal {
using Row=std::vector<std::string>;
inline int hex(char c) {return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
inline std::string decode(const std::string& value) {
    std::string out;
    for(size_t i=0;i<value.size();++i) {
        unsigned char c=value[i];
        if(c=='%') {
            if(i+2>=value.size() || hex(value[i+1])<0 || hex(value[i+2])<0)throw std::runtime_error("invalid encoding");
            c=hex(value[i+1])*16+hex(value[i+2]);i+=2;
        }
        if(c<32 || c==127 || out.size()>=2048)throw std::runtime_error("invalid field");
        out+=char(c);
    }
    return out;
}
inline std::string encode(const std::string& value) {
    const char* digits="0123456789ABCDEF";std::string out;
    for(unsigned char c:value) {
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~')out+=char(c);
        else {out+='%';out+=digits[c>>4];out+=digits[c&15];}
    }
    return out;
}
inline bool hexValue(const std::string& value,size_t size) {
    return value.size()==size && std::all_of(value.begin(),value.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
inline bool mode(const std::string& value) {return value=="tst"||value=="sumobar"||value=="fortress";}
inline double number(const std::string& value) {
    if(value.empty())throw std::runtime_error("missing number");
    char* end=nullptr;double result=std::strtod(value.c_str(),&end);
    if(end!=value.c_str()+value.size()||!std::isfinite(result)||std::abs(result)>1e12)throw std::runtime_error("invalid number");
    return result;
}
inline std::vector<Row> parse(const std::string& body) {
    if(body.size()>131072 || body.compare(0,8,"RCLHUB1\n")!=0)throw std::runtime_error("unsupported response");
    std::vector<Row> rows;std::istringstream input(body.substr(8));std::string line;
    while(std::getline(input,line)) {
        if(line.empty())continue;
        if(rows.size()>=256 || line.size()>16384)throw std::runtime_error("response too large");
        Row row;size_t from=0;
        do {size_t end=line.find('\t',from);row.push_back(decode(line.substr(from,end==std::string::npos?end:end-from)));
            if(row.size()>12)throw std::runtime_error("too many fields");
            if(end==std::string::npos)break;
            from=end+1;
        } while(true);
        rows.push_back(row);
    }
    return rows;
}
struct Stats {
    std::string tier,flag,kd,winRate,wins,losses,net,last,peak,career;
    std::vector<double> form,places;
};
inline std::vector<double> series(const std::string& value,bool nonnegative=false) {
    std::vector<double> result;if(value.empty())return result;
    std::istringstream input(value);std::string item;
    while(std::getline(input,item,',')) {
        const double v=number(item);
        if(result.size()>=12 || (nonnegative && (v<0||v!=std::floor(v))))throw std::runtime_error("invalid series");
        result.push_back(v);
    }
    if(value.back()==',')throw std::runtime_error("invalid series");
    return result;
}
inline bool statsRow(const Row& row,Stats& stats) {
    if(row[0]=="stats" && row.size()==10) {
        for(int i:{4,5,6,7,8})if(!row[i].empty())number(row[i]);
        if(!row[3].empty() && (row[3].size()>8 || !std::all_of(row[3].begin(),row[3].end(),[](char c){return (c>='A'&&c<='Z')||c=='-';})))throw std::runtime_error("invalid flag");
        stats.tier=row[2];stats.flag=row[3];stats.kd=row[4];stats.winRate=row[5];stats.wins=row[6];stats.losses=row[7];stats.net=row[8];stats.last=row[9];return true;
    }
    if(row[0]=="form" && row.size()==3) {stats.form=series(row[2]);return true;}
    if(row[0]=="places" && row.size()==3) {stats.places=series(row[2],true);return true;}
    if(row[0]=="extra" && row.size()==4) {stats.peak=row[2];stats.career=row[3];if(!row[3].empty())number(row[3]);return true;}
    return false;
}
struct Honour {std::string title,date,team,series;};
struct Rating {std::string state="unavailable",label,rating,unit,position,matches,tier;};
struct Match {std::string mode,id,date,place,score,delta,server,rank;};
struct Snapshot {std::string name,slug,flag,honoursState;int year=0,honourCount=0;std::vector<Honour> honours;std::map<std::string,Stats> stats;std::map<std::string,Rating> ratings;std::map<std::string,std::string> history;std::vector<Match> matches;};
struct Player {std::string position,name,slug,rank,rating,matches;Stats stats;};
struct Board {std::string mode;int page=0,total=0,year=0;std::vector<Player> players;};
inline void optionalNumber(const std::string& value) {if(!value.empty())number(value);}
inline Snapshot snapshot(const std::vector<Row>& rows) {
    Snapshot data;bool identity=false;
    for(const auto& row:rows) {
        if(row[0]=="identity" && row.size()==3 && !identity && !row[1].empty() && !row[2].empty()) {data.name=row[1];data.slug=row[2];identity=true;}
        else if(row[0]=="rating" && row.size()>=3 && mode(row[1]) && !data.ratings.count(row[1])) {
            Rating rating;rating.state=row[2];
            if(row[2]=="ready" && row.size()==9) {
                rating.label=row[3];rating.rating=row[4];rating.unit=row[5];rating.position=row[6];rating.matches=row[7];
                rating.tier=row[8];
                for(int i:{4,6,7})optionalNumber(row[i]);
            } else if(row[2]!="unavailable" || row.size()!=3)throw std::runtime_error("invalid rank");
            data.ratings[row[1]]=rating;
        } else if(row[0]=="history" && row.size()==3 && mode(row[1]) && !data.history.count(row[1]) &&
                  (row[2]=="ready"||row[2]=="unavailable"||row[2]=="unsupported"))data.history[row[1]]=row[2];
        else if(row[0]=="match" && row.size()==9 && mode(row[1]) && data.matches.size()<36) {
            for(int i:{4,5,6})optionalNumber(row[i]);
            data.matches.push_back({row[1],row[2],row[3],row[4],row[5],row[6],row[7],row[8]});
        } else if(row.size()>=2 && mode(row[1]) && statsRow(row,data.stats[row[1]])) {}
        else if(row[0]=="identity_extra" && row.size()==3 && data.year==0) {
            const double year=number(row[2]);if(year<2000||year>2200||year!=std::floor(year))throw std::runtime_error("invalid year");
            data.flag=row[1];data.year=int(year);
        } else if(row[0]=="honours" && row.size()==3 && data.honoursState.empty() && (row[1]=="ready"||row[1]=="unavailable")) {
            data.honoursState=row[1];const double count=row[2].empty()?0:number(row[2]);
            if(count<0||count>100000||count!=std::floor(count))throw std::runtime_error("invalid honours count");
            data.honourCount=int(count);
        } else if(row[0]=="honour" && (row.size()==4||row.size()==5) && data.honours.size()<60) data.honours.push_back({row[1],row[2],row[3],row.size()==5?row[4]:"custom"});
        else throw std::runtime_error("invalid profile response");
    }
    if(!identity || data.ratings.size()!=3 || data.history.size()!=3)throw std::runtime_error("incomplete profile");
    return data;
}
inline Board board(const std::vector<Row>& rows) {
    if(rows.empty()||rows[0].size()!=5||rows[0][0]!="board"||!mode(rows[0][1]))throw std::runtime_error("invalid board");
    Board data;data.mode=rows[0][1];
    const double page=number(rows[0][2]),total=number(rows[0][3]),year=number(rows[0][4]);
    if(page<0||page>500||total<0||total>100000||year<2000||year>2200||page!=std::floor(page)||total!=std::floor(total)||year!=std::floor(year))throw std::runtime_error("invalid board bounds");
    data.page=int(page);data.total=int(total);data.year=int(year);
    for(size_t i=1;i<rows.size();++i) {
        const auto& row=rows[i];
        if(row.size()>=2 && row[0]!="player") {
            auto player=std::find_if(data.players.rbegin(),data.players.rend(),[&](const Player& p){return p.slug==row[1];});
            if(player!=data.players.rend() && statsRow(row,player->stats))continue;
            throw std::runtime_error("invalid player detail");
        }
        if(row.size()!=7||row[0]!="player"||data.players.size()>=10)throw std::runtime_error("invalid player");
        for(int n:{1,5,6})optionalNumber(row[n]);
        data.players.push_back({row[1],row[2],row[3],row[4],row[5],row[6],Stats()});
    }
    return data;
}
}
#endif
