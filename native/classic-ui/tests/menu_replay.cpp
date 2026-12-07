// Standalone menu replay checks; no SDL, OpenGL, network or simulation required.
#include "../../../src/render/rClassicMenuReplay.h"
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <vector>

using namespace rclReplay;

static void Check(bool value,const char* why) {
    if(!value) {std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}
}
static bool Near(double a,double b) {return std::abs(a-b)<=1e-7;}
static double Distance(const Point& a,const Point& b) {return std::abs(a.x-b.x)+std::abs(a.y-b.y);}
struct TrailInfo {
    std::size_t count=0;
    double length=0;
    Point tail{};
};
static TrailInfo Inspect(const Rider& rider,const Sample& sample,double maxLength=wallsLength) {
    TrailInfo info;info.tail=sample.head;
    Trail(rider,sample,maxLength,[&](const Point& a,const Point& b) {
        Check(a.time<=sample.head.time && b.time<=sample.head.time,"a trail endpoint is in the future");
        Check(a.x==b.x || a.y==b.y,"a connected trail segment is diagonal");
        Check(Distance(a,b)>0,"a zero-length segment was emitted");
        ++info.count;info.length+=Distance(a,b);info.tail=b;
    });
    Check(info.length<=std::max(0.,maxLength)+1e-7,"trail exceeds its distance budget");
    return info;
}

static void SyntheticChecks() {
    const Point points[]={{0,0,0,true},{1,10,0,false},{2,100,100,true},{3,100,110,false}};
    const Rider rider={0,-1,points,4};Sample sample{};
    Check(SampleAt(rider,1.5,8,sample),"sample before disconnected restart");
    Check(Near(sample.head.x,10) && Near(sample.head.y,0),"must not interpolate across a break");
    Check(SampleAt(rider,2.5,8,sample),"sample after disconnected restart");
    Check(Near(sample.head.x,100) && Near(sample.head.y,105),"interpolation after a break");
    auto trail=Inspect(rider,sample);
    Check(trail.count==2 && Near(trail.length,15),"break skips incoming gap but retains older history");
    Check(Near(trail.tail.x,0) && Near(trail.tail.y,0),"disconnected old trail retained");
    trail=Inspect(rider,sample,12);
    Check(trail.count==2 && Near(trail.length,12) && Near(trail.tail.x,3),"distance clipping across disconnected history");
    Check(Inspect(rider,sample,0).count==0 && Inspect(rider,sample,-1).count==0,"nonpositive trail budget");
    Check(SampleAt(rider,2,8,sample),"exact break timestamp");
    trail=Inspect(rider,sample);
    Check(trail.count==1 && Near(trail.length,10),"exact break must not erase old history or connect gap");

    const Point duplicate[]={{0,0,0,true},{1,10,0,false},{1,10,.001,false},{2,10,10,false}};
    const Rider correction={1,-1,duplicate,4};
    Check(SampleAt(correction,1,8,sample) && sample.index==2 && Near(sample.head.y,.001),"equal timestamps select the last correction");
    Check(SampleAt(riders[1],20.5108,wallsStayUp,sample) && sample.index==277 && Near(sample.head.y,84.61),"actual equal timestamp from source remains intact");

    const Rider dying={2,2.5,points,4};
    Check(SampleAt(dying,2.499999,8,sample) && sample.alive,"bike alive immediately before death");
    Check(SampleAt(dying,2.5,8,sample) && !sample.alive && Near(sample.head.y,105),"death freezes head at its interpolated position");
    Check(SampleAt(dying,10.499999,8,sample) && !sample.alive && Near(sample.head.y,105),"dead wall retained until stay deadline");
    Check(!SampleAt(dying,10.5,8,sample),"dead wall removed exactly at stay deadline");
    const Rider empty={0,-1,nullptr,0};
    Check(!SampleAt(empty,0,8,sample),"empty rider");
    Check(!SampleAt(rider,-1,8,sample),"time before first point");
    Check(!SampleAt(rider,std::numeric_limits<double>::quiet_NaN(),8,sample),"NaN sample time");
    Check(!SampleAt(rider,std::numeric_limits<double>::infinity(),8,sample),"infinite sample time");
}

static void FrameChecks() {
    auto frame=std::make_unique<Frame>();
    Check(Near(zoneX,60) && Near(zoneY,60) && Near(Radius(0),50) && Near(Radius(36),32) && Near(Radius(100),0),"zone center and shrinking ring radius");
    Check(Near(Opacity(0),0) && Near(Opacity(.6),.5) && Near(Opacity(1.2),1),"loop fade in");
    Check(Near(Opacity(37.5),1) && Near(Opacity(38.25),.5) && Near(Opacity(39),0),"loop fade out");
    Check(Near(GeometryTime(38.25),36),"geometry held while loop fades out");
    frame->Build(0);Check(frame->segmentCount==0 && frame->headCount==0 && Near(frame->alpha,0),"zero-time start has no future walls");
    frame->Build(6);const auto saved=*frame;
    frame->Build(6);Check(frame->segmentCount==saved.segmentCount && frame->headCount==saved.headCount,"zero elapsed time must not advance or accumulate playback");
    for(std::size_t i=0;i<frame->segmentCount;++i) {
        const auto& a=frame->segments[i];const auto& b=saved.segments[i];
        Check(a.a.x==b.a.x && a.a.y==b.a.y && a.b.x==b.b.x && a.b.y==b.b.y && a.team==b.team,"same time yields identical geometry");
    }
    std::size_t maximum=0;
    const auto checkTime=[&](double clock) {
        frame->Build(clock);
        Check(frame->segmentCount<=pointCount+riderCount && frame->headCount<=riderCount,"bounded frame capacity");
        Check(frame->alpha>=0 && frame->alpha<=1 && frame->radius>=0,"finite frame range");
        maximum=std::max(maximum,frame->segmentCount);
        for(std::size_t i=0;i<frame->segmentCount;++i) {
            const auto& s=frame->segments[i];
            Check(s.team>=0 && s.team<=3,"recorded team bounds");
            Check(s.a.time<=GeometryTime(clock) && s.b.time<=GeometryTime(clock),"frame contains future geometry");
            Check(s.a.x==s.b.x || s.a.y==s.b.y,"frame orthogonality");
        }
        for(const Rider& rider:riders) {Sample sample;if(SampleAt(rider,GeometryTime(clock),wallsStayUp,sample))Inspect(rider,sample);}
    };
    for(int i=0;i<=1560;++i)checkTime(double(i)/40);
    for(const Rider& rider:riders)for(std::size_t i=0;i<rider.count;++i) {
        checkTime(std::max(0.,rider.points[i].time-1e-8));checkTime(rider.points[i].time);checkTime(rider.points[i].time+1e-8);
    }
    frame->Build(36);const std::size_t held=frame->segmentCount;
    frame->Build(38.25);Check(frame->segmentCount==held && Near(frame->alpha,.5),"end geometry held during fade");
    frame->Build(0);Check(frame->segmentCount==0 && frame->headCount==0,"loop restart clears prior frame");
    std::cout<<"CHECKS max_segments="<<maximum<<" capacity="<<pointCount+riderCount<<'\n';
}

static void Benchmark() {
    auto frame=std::make_unique<Frame>();std::vector<double> micros;micros.reserve(1000);
    volatile std::size_t checksum=0;
    for(int i=0;i<1000;++i) {
        const double clock=double((i*199)%39000)/1000;
        const auto start=std::chrono::steady_clock::now();frame->Build(clock);
        const auto stop=std::chrono::steady_clock::now();
        micros.push_back(std::chrono::duration<double,std::micro>(stop-start).count());
        checksum+=frame->segmentCount+frame->headCount;
    }
    std::sort(micros.begin(),micros.end());
    std::cout<<"PERF frames=1000 p50_us="<<micros[500]<<" p95_us="<<micros[950]<<" max_us="<<micros.back()<<" checksum="<<checksum<<'\n';
}

int main() {
    std::cout<<std::setprecision(17);
    SyntheticChecks();FrameChecks();Benchmark();
    double time;std::size_t index;
    while(std::cin>>time>>index) {
        Check(index<riderCount,"fixture rider bounds");
        Sample sample{};const bool visible=SampleAt(riders[index],time,wallsStayUp,sample);
        std::cout<<"S "<<time<<' '<<index<<' '<<visible;
        if(visible) {
            const auto trail=Inspect(riders[index],sample);
            std::cout<<' '<<sample.alive<<' '<<sample.head.time<<' '<<sample.head.x<<' '<<sample.head.y
                     <<' '<<trail.count<<' '<<trail.length<<' '<<trail.tail.x<<' '<<trail.tail.y;
        }
        std::cout<<'\n';
    }
    std::cout<<"PASS native replay contracts\n";
}
