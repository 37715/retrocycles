#include "uLightMath.h"
#include <cassert>
#include <limits>
int main() {
    const float rows[] = {.4f,.2f,0.f};
    assert(aaLightHit(-.4f,.4f,-.4f,rows,3,.08f,-.6f,.7f)==0);
    assert(aaLightHit(-.4f,.2f,-.4f,rows,3,.08f,-.6f,.7f)==1);
    assert(aaLightHit(.8f,.4f,-.4f,rows,3,.08f,-.6f,.7f)==-1);
    assert(aaLightHit(-.4f,.3f,-.4f,rows,3,.08f,-.6f,.7f)==-1);
    assert(aaLightHit(-.4f,.4f,-.4f,rows,0,.08f,-.6f,.7f)==-1);
    assert(aaLightHit(-.4f,.4f,-.4f,rows,3,.08f,-.6f,.3f)==-1);
    assert(aaLightHit(-.4f,std::numeric_limits<float>::quiet_NaN(),-.4f,rows,3,.08f,-.6f,.7f)==-1);
    assert(aaLightFraction(-.1f)==0.f);
    assert(aaLightFraction(1.1f)==1.f);
    assert(aaLightFraction(.5f)==.5f);
}
