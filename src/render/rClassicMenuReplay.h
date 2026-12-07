// Menu-only playback of the league site's recorded match. GPL-2.0-or-later.
#ifndef R_CLASSIC_MENU_REPLAY_H
#define R_CLASSIC_MENU_REPLAY_H
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace rclReplay {
struct Point {double time,x,y;bool breakBefore;};
struct Rider {int team;double death;const Point* points;std::size_t count;};
struct Sample {Point head;std::size_t index;bool alive;};

// Upper-bound semantics also preserve corrections with equal timestamps.
inline bool SampleAt(const Rider& rider,double time,double stay,Sample& result) {
    if(!std::isfinite(time) || !rider.count || time<rider.points[0].time ||
       (rider.death>=0 && time>=rider.death+stay)) return false;
    const double headTime=rider.death<0?time:std::min(time,rider.death);
    const auto after=std::upper_bound(rider.points,rider.points+rider.count,headTime,
        [](double t,const Point& point){return t<point.time;});
    if(after==rider.points)return false;
    result.index=std::size_t(after-rider.points-1);
    result.head=rider.points[result.index];
    if(after!=rider.points+rider.count && !after->breakBefore && after->time>result.head.time) {
        const double f=(headTime-result.head.time)/(after->time-result.head.time);
        result.head={headTime,result.head.x+(after->x-result.head.x)*f,
            result.head.y+(after->y-result.head.y)*f,false};
    }
    result.alive=rider.death<0 || time<rider.death;
    return true;
}

// Walk only the already-created trail, clipping its oldest end by world length.
// A break skips the incoming gap but retains older disconnected history.
template<class Draw> inline void Trail(const Rider& rider,const Sample& sample,double length,Draw draw) {
    Point newer=sample.head;
    for(std::size_t next=sample.index+1;next>0 && length>0;) {
        const Point older=rider.points[--next];
        if(newer.breakBefore) {newer=older;continue;}
        const double distance=std::abs(newer.x-older.x)+std::abs(newer.y-older.y);
        if(distance>length) {
            const double f=length/distance;
            draw(newer,Point{older.time,newer.x+(older.x-newer.x)*f,
                newer.y+(older.y-newer.y)*f,false});
            break;
        }
        if(distance>0)draw(newer,older);
        length-=distance;
        newer=older;
    }
}
}
#include "../../native/classic-ui/replay/data.inc"

namespace rclReplay {
inline double GeometryTime(double clock) {return std::min(clock,duration);}
inline double Opacity(double clock) {
    return std::max(0.,std::min(1.,std::min(clock/1.2,(duration+3-clock)/1.5)));
}
inline double Radius(double time) {return std::max(0.,zoneRadius-time*zoneShrink);}

struct Segment {Point a,b;int team;};
struct Head {Point point;int team;};
struct Frame {
    Segment segments[pointCount+riderCount];
    Head heads[riderCount];
    std::size_t segmentCount=0,headCount=0;
    double radius=zoneRadius,alpha=1;
    void Build(double clock) {
        segmentCount=headCount=0;
        const double time=GeometryTime(clock);
        radius=Radius(time);alpha=Opacity(clock);
        for(const Rider& rider:riders) {
            Sample sample;
            if(!SampleAt(rider,time,wallsStayUp,sample))continue;
            Trail(rider,sample,wallsLength,[&](const Point& a,const Point& b) {
                segments[segmentCount++]={a,b,rider.team};
            });
            if(sample.alive)heads[headCount++]={sample.head,rider.team};
        }
    }
};
}
#endif
