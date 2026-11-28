// Presentation-only observations. No scores, physics or packets are changed.
#ifndef AA_LIGHT_STATS_H
#define AA_LIGHT_STATS_H
#include "gClassicKillPatterns.h"
#include <map>
#include <vector>
#include <string>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <cerrno>
namespace lightstats {
using Id=std::uintptr_t;
struct Totals {int kills=0,deaths=0;};
inline bool matchResetNotice(const std::string& line) {
    // Stock servers translate before broadcasting. Accept each shipped stock
    // translation, even when the client uses a different language/encoding.
    std::string normalized=line;
    for(char& c:normalized) if(c>='A' && c<='Z') c+=('a'-'A');
    const char* messages[]={"resetting scores...","remise a zero des scores...",
        "inicializando puntuaciones...","kasowanie wynikow...",
        "kasowanie wynik\363w...","setzte punktzahlen zur\374ck...",
        "kasowanie wynik\303\263w...","setzte punktzahlen zur\303\274ck..."};
    for(const char* message:messages) if(normalized==message) return true;
    return false;
}
struct Life {Id victim=0;bool died=false,credited=false;};
class Ledger {
    unsigned long next=0;
    std::map<Id,unsigned long> cycles;
    std::map<unsigned long,Life> lives;
    std::map<Id,Totals> totals;
public:
    unsigned long begin(Id cycle,Id player) {
        unsigned long id=++next;cycles[cycle]=id;lives[id].victim=player;
        while(lives.size()>4096) lives.erase(lives.begin());
        return id;
    }
    unsigned long find(Id cycle) const {auto i=cycles.find(cycle);return i==cycles.end()?0:i->second;}
    void retire(Id cycle) {cycles.erase(cycle);}
    bool dead(unsigned long id) const {auto i=lives.find(id);return i!=lives.end() && i->second.died;}
    bool death(unsigned long id) {
        auto i=lives.find(id);if(i==lives.end() || !i->second.victim || i->second.died) return false;
        i->second.died=true;++totals[i->second.victim].deaths;return true;
    }
    bool credit(unsigned long id,Id killer,bool teamkill) {
        auto i=lives.find(id);if(i==lives.end() || !i->second.died || i->second.credited || !killer) return false;
        i->second.credited=true;
        if(killer==i->second.victim || teamkill) return false;
        ++totals[killer].kills;return true;
    }
    Totals get(Id player) const {auto i=totals.find(player);return i==totals.end()?Totals():i->second;}
    void resetMatch() {
        totals.clear();
        // Keep live identities and tombstones so delayed old notices cannot
        // credit the previous match again, while surviving lives still work.
        for(auto& entry:lives) if(entry.second.died) entry.second.credited=true;
    }
    void forget(Id player) {totals.erase(player);}
};
struct Name {Id id;std::string text;};
struct Notice {Id killer=0,victim=0;bool teamkill=false;int points=0;};
struct Attribution {unsigned long life=0;Notice notice;};
class NoticeQueue {
    struct Pending {double when;Notice notice;};
    std::map<unsigned long,Pending> pending;
public:
    Attribution announced(Notice notice,unsigned long current,unsigned long recent,double age,double now,bool dead) {
        // The legacy packet has no life ID. During rapid respawns an old notice
        // cannot safely be distinguished from a new elimination: leave it uncredited.
        if(current && recent && current!=recent && age<2.) return {};
        unsigned long life=current?current:age<2.?recent:0;
        if(!life) return {};
        if(dead) return {life,notice};
        if(pending.find(life)==pending.end()) pending[life]={now,notice};
        while(pending.size()>512) pending.erase(pending.begin());
        return {};
    }
    Notice died(unsigned long life,double now) {
        auto i=pending.find(life);if(i==pending.end()) return {};
        Notice notice=now-i->second.when<=2.?i->second.notice:Notice();
        pending.erase(i);return notice;
    }
    void retire(unsigned long life) {pending.erase(life);}
    void forget(Id player) {
        for(auto it=pending.begin();it!=pending.end();) {
            if(it->second.notice.killer==player || it->second.notice.victim==player) it=pending.erase(it);
            else ++it;
        }
    }
};
// Servers can strip leading/trailing spaces and collapse repeated blanks in
// names. The local player may still retain the original preference. Normalize
// horizontal whitespace on both sides of the comparison, keeping case,
// punctuation, IDs and the complete stock notice grammar intact.
inline std::string noticeWhitespace(const std::string& raw) {
    std::string result;bool blank=false;
    for(char c:raw) {
        if(c==' ' || c=='\t') {blank=!result.empty();continue;}
        if(blank) result+=' ';
        result+=c;blank=false;
    }
    return result;
}

namespace detail {
inline bool matchEnding(const std::string& line, std::size_t offset,
                        const NoticePattern& pattern, int& award) {
    award = 0;
    if (pattern.beforePoints) {
        const std::size_t length = std::strlen(pattern.beforePoints);
        if (line.compare(offset, length, pattern.beforePoints) != 0) return false;
        offset += length;
        const char* start = line.c_str() + offset;
        if ((*start < '0' || *start > '9') && *start != '+' && *start != '-') return false;
        char* end = nullptr;
        errno = 0;
        const long value = std::strtol(start, &end, 10);
        if (end == start || errno == ERANGE || value < INT_MIN || value > INT_MAX) return false;
        offset = static_cast<std::size_t>(end - line.c_str());
        award = static_cast<int>(value);
    }
    return line.compare(offset, std::string::npos, pattern.ending) == 0;
}
}

// Exact stock server notices only, modulo horizontal whitespace. Never derive
// a kill from score increases, chat or predicted collisions. Distinct players
// whose names normalize identically remain ambiguous and are rejected.
inline Notice parse(const std::string& raw, const std::vector<Name>& originalNames) {
    if (raw.find_first_of("\r\n\0", 0, 3) != std::string::npos) return {};
    const std::string line = noticeWhitespace(raw);
    std::vector<Name> names;
    names.reserve(originalNames.size());
    for (const auto& name : originalNames) {
        auto normalized = noticeWhitespace(name.text);
        if (!normalized.empty()) names.push_back({name.id, normalized});
    }
    Notice result;
    bool matched = false;
    for (const auto& killer : names) {
        const std::size_t afterKiller = killer.text.size();
        if (line.compare(0, afterKiller, killer.text) != 0) continue;
        for (const auto& pattern : detail::noticePatterns()) {
            int award = 0;
            if (pattern.kind == detail::NoticeKind::Suicide) {
                if (!detail::matchEnding(line, afterKiller, pattern, award)) continue;
                if (matched) return {};
                result = {killer.id, killer.id, false, 0};
                matched = true;
                continue;
            }
            const std::size_t length = std::strlen(pattern.betweenNames);
            if (line.compare(afterKiller, length, pattern.betweenNames) != 0) continue;
            const std::size_t victimStart = afterKiller + length;
            for (const auto& victim : names) {
                if (victim.id == killer.id || line.compare(victimStart, victim.text.size(), victim.text) != 0) continue;
                if (!detail::matchEnding(line, victimStart + victim.text.size(), pattern, award)) continue;
                if (matched) return {};
                result = {killer.id, victim.id, pattern.kind == detail::NoticeKind::Teamkill, award};
                matched = true;
            }
        }
    }
    return result;
}
}
#endif
