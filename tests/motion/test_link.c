#include "motion_link.h"
#include "tilt.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    motion_link_t link;
    uint32_t t=UINT32_MAX-150;
    motion_begin(&link,t);
    assert(!link.online);
    for (int i=0;i<80;++i) {
        assert(!motion_expired(&link,t+=14,true,false));
        assert(!link.online);
    }
    assert(!motion_expired(&link,t+=14,true,true));
    assert(!motion_expired(&link,t+=14,false,false));
    for (int i=0;i<3;++i) {
        assert(!motion_expired(&link,t+=14,true,true));
        assert(link.online==(i==2));
    }
    tilt_t tilt={0};
    int16_t a[3]={0,0,-8192},w[3]={0};
    for (unsigned i=0;i<1600;++i) {
        t+=15;
        bool valid=(i%41)!=11;
        a[1]=i>500 && i<900 ? -2540 : i>1150 && i<1300 ? 2540:0;
        assert(!motion_expired(&link,t,valid,motion_gravity(a)));
        assert(link.online);
        if (valid) tilt_sample(&tilt,t,a,w);
        if (i>20) assert(tilt_ready(&tilt));
        if (i==550) assert(tilt.lane==1);
        if (i==910 || i==1350) assert(tilt.lane==0);
        if (i==1200) assert(tilt.lane==-1);
    }
    assert(!motion_expired(&link,t+=20,true,false) && link.online);
    assert(!motion_expired(&link,t+499,false,false) && link.online);
    assert(motion_expired(&link,t+500,false,false) && !link.online);
    motion_begin(&link,t+=3000);
    assert(!motion_expired(&link,t+=12,true,true) && !link.online);
    assert(!motion_expired(&link,t+=12,true,true) && !link.online);
    assert(!motion_expired(&link,t+=12,true,true) && link.online);
    puts("Motion link: startup, 24 s of steering, dropouts and recovery PASS");
}
