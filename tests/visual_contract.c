/* Authored RAM and matrices only. No original executable or generated CPU. */
#include "title_mod.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mods/revision.h"
#define SHA JSRF_SHA
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line%d: %s\n",__LINE__,#x);return 1;}}while(0)
static unsigned char ram[0x4000000];
static unsigned reads,writes,client[2]={1680,720},shape[2],frame_scope;
static int read_data(unsigned a,void *p,unsigned n)
{if(a>=sizeof(ram) || n>sizeof(ram)-a)return 0;++reads;memcpy(p,ram+a,n);return 1;}
static int write_data(unsigned a,const void *p,unsigned n)
{if(a>=sizeof(ram) || n>sizeof(ram)-a)return 0;++writes;memcpy(ram+a,p,n);return 1;}
static void u32(unsigned a,unsigned n){memcpy(ram+a,&n,4);}
static void f32(unsigned a,float n){memcpy(ram+a,&n,4);}
static float getf(unsigned a){float n;memcpy(&n,ram+a,4);return n;}
static int presentation(unsigned n,unsigned d,unsigned h){return n && d && h==720;}
static int client_size(unsigned size[2]){memcpy(size,client,sizeof(client));return 1;}
static int frame_shape(unsigned n,unsigned d){shape[0]=n;shape[1]=d;return 1;}
static int visuals(const struct PilotVisualMods *p){return pilot_visual_mods_validate(p);}
static void set_scope(unsigned scope){frame_scope=scope;}
static unsigned calls;
static uint64_t clock100ns;
static uint64_t monotonic(void){clock100ns+=100;return clock100ns;}
static int invoke(unsigned id,unsigned object,const unsigned *args,unsigned count,unsigned *result)
{
    (void)args;if(count)return 0;++calls;*result=0;
    if(id==2 && object==0x350000){u32(object+0x44,0);return 1;}
    if(id==40 && object==0x330000){u32(object+0x5c,13);return 1;}
    if(id==12 && object==0x360000){u32(object+4,0x80005100);u32(0x300000+0x98+0x1ddd*4,0);return 1;}
    return 0;
}
static int resident(unsigned budget,const char *const *streams,unsigned count){return budget==1152 && count==1 && !strcmp(streams[0],".adx");}
static int ready(void){return 1;}
static void env(const char *key,const char *value)
{
#ifdef _WIN32
    _putenv_s(key,value);
#else
    if(*value)setenv(key,value,1);else unsetenv(key);
#endif
}
static void original_projection(void)
{
    f32(JSRF_VA(0x22e68c),4.0f/3);f32(JSRF_VA(0x22e6a4),.75f);u32(JSRF_VA(0x264e98),640);u32(JSRF_VA(0x264e9c),480);
    f32(JSRF_VA(0x264e40),1.25f);f32(JSRF_VA(0x264e44),-.75f);f32(JSRF_VA(0x264e48),1.25f);f32(JSRF_VA(0x264e4c),.75f);
    f32(JSRF_VA(0x264ea8),320.0f/.75f);
}
int main(int argc,char **argv)
{
    CHECK(argc==3);env("JSRF_MOD_TRACE","");env("XLLE_PILOT_MOD_PLAN","");
    env("XLLE_PILOT_TITLE_MOD_SEAMLESS_LOADING","0");
    struct PilotTitleModHost host={PILOT_TITLE_MOD_ABI,SHA,read_data,write_data,
        presentation,client_size,frame_shape,visuals,set_scope};
    if(!strcmp(argv[2],"memory-host")) {
        host.presentation=NULL;host.client_size=NULL;host.frame_shape=NULL;
        host.visual_mods=NULL;host.frame_scope=NULL;
        FILE *out=fopen(argv[1],"wb");CHECK(out);
        fprintf(out,"xlle-mod-plan 2\nidentity %s\nend\n",SHA);CHECK(!fclose(out));
        env("XLLE_PILOT_MOD_PLAN",argv[1]);
        const struct PilotTitleMod *mod=pilot_title_mod_open(&host);
        CHECK(mod && mod->function && !mod->transform && !mod->draw && !mod->present);
        struct PilotTitleModCall call={0};call.id=1;call.phase=1;
        call.caller=JSRF_VA(0xa299f);call.gpr[0]=1;
        CHECK(!mod->function(&call) && call.gpr[0]==1);
        CHECK(!reads && !writes);return 0;
    }
    if(!strcmp(argv[2],"cutscene") || !strcmp(argv[2],"cutscene-off")) {
        unsigned enabled=!strcmp(argv[2],"cutscene");
        env("XLLE_PILOT_TITLE_MOD_HOLD_SKIP_CUTSCENES",enabled?"1":"0");
        host.monotonic=monotonic;host.invoke=invoke;
        const struct PilotTitleMod *mod=pilot_title_mod_open(&host);
        u32(JSRF_VA(0x22fca0),0x300000);u32(0x300000+0x98+9*4,0x330000);
        u32(0x330000,JSRF_VA(0x1caa70));u32(0x33005c,19);
        u32(0x300000+0x98+0x1ddb*4,0x340000);u32(0x340000,JSRF_VA(0x1c4c90));
        u32(0x340024,0x330000);u32(0x340048,201);
        u32(0x300000+0x98+0x1ddd*4,0x360000);u32(0x360000,JSRF_VA(0x1c4b68));
        u32(0x360004,0x5100);u32(0x360024,0x340000);u32(0x360088,2);u32(0x36008c,201);u32(0x3600dc,0x370000);
        unsigned entry[8]={1,0x360000,3,4,0x3ffff00,6,7,8};
        struct PilotTitleModCall call={0};call.id=11;call.entry=entry;memcpy(call.gpr,entry,sizeof(entry));
        unsigned before_reads=reads;
        /* Carrying Start into the event never arms it. */
        u32(JSRF_VA(0x251da4),1);
        for(unsigned i=0;i<8;++i){clock100ns+=2000000;call.phase=0;call.scratch=0;CHECK(!mod->function(&call));call.phase=1;CHECK(!mod->function(&call));}
        CHECK(!calls && !writes);
        if(!enabled){CHECK(reads==before_reads);return 0;}
        /* Release, short hold, release: no early skip. */
        call.phase=0;u32(JSRF_VA(0x251da4),0);CHECK(!mod->function(&call));
        /* A has logical bit4; holding it is never this mod's skip request. */
        u32(JSRF_VA(0x251da4),4);
        for(unsigned i=0;i<8;++i){clock100ns+=2000000;call.scratch=0;CHECK(!mod->function(&call));CHECK(!call.scratch);}
        u32(JSRF_VA(0x251da4),1);
        for(unsigned i=0;i<4;++i){clock100ns+=2000000;call.scratch=0;CHECK(!mod->function(&call));CHECK(!call.scratch);}
        u32(JSRF_VA(0x251da4),0);CHECK(!mod->function(&call));CHECK(!calls && !writes);
        /* A suspended/stalled window discards elapsed hold time. */
        u32(JSRF_VA(0x251da4),1);CHECK(!mod->function(&call));clock100ns+=20000000;
        call.scratch=0;CHECK(!mod->function(&call));CHECK(!call.scratch && !calls);
        /* Gameplay or unready events cannot be skipped. */
        u32(0x33005c,15);clock100ns+=20000000;CHECK(!mod->function(&call));CHECK(!call.scratch && !calls);
        u32(0x33005c,19);u32(0x360088,1);CHECK(!mod->function(&call));CHECK(!call.scratch && !calls);
        u32(0x360088,2);u32(0x340048,202);CHECK(!mod->function(&call));CHECK(!call.scratch && !calls);
        u32(0x340048,201);u32(JSRF_VA(0x251da4),0);CHECK(!mod->function(&call));
        u32(JSRF_VA(0x251da4),1);CHECK(!mod->function(&call));
        for(unsigned i=0;i<5;++i){clock100ns+=2000000;call.scratch=0;CHECK(!mod->function(&call));}
        CHECK(call.scratch==1 && !calls && !writes);
        /* If the original update naturally ended this frame, no second cleanup. */
        u32(0x300000+0x98+0x1ddd*4,0);call.phase=1;CHECK(!mod->function(&call));CHECK(!calls && !writes);
        u32(0x300000+0x98+0x1ddd*4,0x360000);u32(JSRF_VA(0x251da4),0);call.phase=0;call.scratch=0;CHECK(!mod->function(&call));
        u32(JSRF_VA(0x251da4),1);CHECK(!mod->function(&call));
        for(unsigned i=0;i<5;++i){clock100ns+=2000000;call.scratch=0;CHECK(!mod->function(&call));}
        CHECK(call.scratch==1 && !calls && !writes);call.phase=1;CHECK(!mod->function(&call));CHECK(calls==1 && !writes);
        CHECK(!memcmp(call.gpr,entry,sizeof(entry))); /* No register, stack or input edits. */
        CHECK(!mod->function(&call));CHECK(calls==1);return 0;
    }
    if(!strcmp(argv[2],"reward") || !strcmp(argv[2],"reward-off")) {
        unsigned enabled=!strcmp(argv[2],"reward");
        env("XLLE_PILOT_TITLE_MOD_EARLY_TEST_RUNS",enabled?"1":"0");
        const struct PilotTitleMod *mod=pilot_title_mod_open(&host);
        u32(JSRF_VA(0x1eff74),3);unsigned entry[8]={0};entry[1]=JSRF_VA(0x1eff70);
        struct PilotTitleModCall call={0};call.id=10;call.phase=1;call.entry=entry;
        call.caller=JSRF_VA(0x11aac8);call.gpr[0]=3;call.gpr[1]=0x12345678;
        CHECK(!mod->function(&call));CHECK(call.gpr[0]==(enabled?9:3));CHECK(call.gpr[1]==0x12345678);
        CHECK(!writes);
        unsigned chapter=0;CHECK(read_data(JSRF_VA(0x1eff74),&chapter,4) && chapter==3);
        call.caller++;call.gpr[0]=3;CHECK(!mod->function(&call) && call.gpr[0]==3);
        call.caller--;entry[1]+=4;CHECK(!mod->function(&call) && call.gpr[0]==3);
        entry[1]-=4;call.phase=0;CHECK(!mod->function(&call) && call.gpr[0]==3);
        call.phase=1;call.gpr[0]=9;CHECK(!mod->function(&call) && call.gpr[0]==9);
        CHECK(!writes);return 0;
    }
    if(!strcmp(argv[2],"startup") || !strcmp(argv[2],"startup-off")) {
        unsigned enabled=!strcmp(argv[2],"startup");
        env("XLLE_PILOT_TITLE_MOD_SKIP_STARTUP",enabled?"1":"0");
        env("XLLE_PILOT_TITLE_MOD_EARLY_TEST_RUNS","0");
        const struct PilotTitleMod *mod=pilot_title_mod_open(&host);
        u32(JSRF_VA(0x22fca0),0x300000);
        u32(0x300000+0x98+0x1dda*4,0x340000);u32(0x340000,JSRF_VA(0x1ccf78));
        u32(0x340098,13);u32(0x34009c,5);u32(JSRF_VA(0x251da8),0);
        mod->present();
        unsigned timer=0,latch=0;read_data(0x34009c,&timer,4);CHECK(timer==5);
        u32(JSRF_VA(0x251da8),4);mod->present();
        read_data(0x34009c,&timer,4);read_data(0x3400a0,&latch,4);
        CHECK(timer==(enabled?421:5));CHECK(latch==enabled);
        u32(0x340000,0);u32(0x34009c,7);u32(0x3400a0,0);mod->present();
        read_data(0x34009c,&timer,4);CHECK(timer==7);
        return 0;
    }
    if(!strcmp(argv[2],"loading")) {
        env("XLLE_PILOT_TITLE_MOD_SEAMLESS_LOADING","1");env("XLLE_PILOT_TITLE_MOD_EARLY_TEST_RUNS","0");
        host.resident_media=resident;host.resident_ready=ready;host.invoke=invoke;host.monotonic=monotonic;
        const struct PilotTitleMod *mod=pilot_title_mod_open(&host);
        u32(JSRF_VA(0x22fca0),0x300000);u32(0x300000+0x98+9*4,0x330000);
        u32(0x330000,JSRF_VA(0x1caa70));u32(0x33005c,8);u32(0x330058,0x10001);
        u32(0x300000+0x98+7*4,0x350000);u32(0x350044,1);
        unsigned entry[8]={0};entry[1]=0x330000;
        struct PilotTitleModCall call={0};call.id=3;call.phase=1;call.entry=entry;
        mod->function(&call);CHECK(calls==2); /* Real loader then real resource phase. */
        unsigned state=0;CHECK(read_data(0x33005c,&state,4) && state==13);
        mod->function(&call);CHECK(calls==2); /* Bridge13 must wait for original owner. */
        for(unsigned phase=14;phase<=31;++phase){u32(0x33005c,phase);mod->function(&call);CHECK(calls==2);}
        mod->present();CHECK(calls==2); /* No special loading presentation path. */
        return 0;
    }
    if(!strcmp(argv[2],"disabled")) {
        env("XLLE_PILOT_TITLE_MOD_EARLY_TEST_RUNS","0");
        const struct PilotTitleMod *disabled=pilot_title_mod_open(&host);
        CHECK(disabled && !disabled->transform && disabled->draw && disabled->present && disabled->function);
        CHECK(!reads && !writes);return 0;
    }
    unsigned adaptive=!strcmp(argv[2],"adaptive");
    FILE *out=fopen(argv[1],"wb");CHECK(out);
    fprintf(out,"xlle-mod-plan 2\nidentity %s\noperation aspect 1 jsrf.widescreen 7 3 %u\noperation frame-rate 1 1 60\nend\n",SHA,adaptive);
    fclose(out);env("XLLE_PILOT_MOD_PLAN",argv[1]);
    u32(JSRF_VA(0x22fca0),0x300000);u32(0x300000+0x98+9*4,0x310000);
    u32(0x310000,JSRF_VA(0x1caa70));u32(0x310058,0x10001);u32(0x31005c,15);
    u32(0x300000+0x98+0x4c*4,0x320000);u32(0x320000,JSRF_VA(0x1cd4d8));
    f32(JSRF_VA(0x22e678),1);original_projection();
    const struct PilotTitleMod *mod=pilot_title_mod_open(&host);CHECK(mod && mod->transform && mod->draw && mod->present);
    /* Original Load Game creates a square offscreen projection before the
     * gameplay camera. It must neither trip the gameplay guard nor change. */
    u32(0x31005c,12);u32(JSRF_VA(0x264e98),512);u32(JSRF_VA(0x264e9c),512);f32(JSRF_VA(0x22e68c),1);
    unsigned before=writes;mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
    CHECK(writes==before && getf(JSRF_VA(0x22e68c))==1);mod->present();CHECK(shape[0]==4 && shape[1]==3);
    u32(0x31005c,15);original_projection();
    mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
    CHECK(fabsf(getf(JSRF_VA(0x22e678))-4.0f/7)<.000001f);
    CHECK(getf(JSRF_VA(0x22e678))==getf(JSRF_VA(0x264eb8)));
    CHECK(fabsf(getf(JSRF_VA(0x264e4c))-1.3125f)<.000001f);
    CHECK(fabsf(getf(JSRF_VA(0x264e40))-sqrtf(1+1.3125f*1.3125f))<.000001f);
    CHECK(getf(JSRF_VA(0x264e40))==getf(JSRF_VA(0x264e48)));CHECK(getf(JSRF_VA(0x264e44))==-getf(JSRF_VA(0x264e4c)));
    /* World-to-canvas points and authored glyphs use the same original pixel
     * focal. Raster compression, not a second CPU focal change, maps them to
     * the wide display. A point at the original right edge must still be640. */
    CHECK(fabsf(.75f*getf(JSRF_VA(0x264ea8))+320-640)<.0001f);
    /* The miniature 3D spray icon shares the right anchor with its 2D count;
     * a following ordinary camera restores zero off-axis translation. */
    u32(0x300000+0x87ec,0x320000);f32(JSRF_VA(0x22e6a4),.0260835867f);
    f32(JSRF_VA(0x22e6a0),.02609f);f32(JSRF_VA(0x22e6b0),-.02609f);
    /* The unbiased miniature pass owns the centered talk prompt. */
    mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));CHECK(getf(JSRF_VA(0x22e698))==0);
    f32(JSRF_VA(0x22e6b0),-24.92609f);
    mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
    CHECK(fabsf(getf(JSRF_VA(0x22e698))-(1-4.0f/7)*.0260835867f)<.000001f);
    CHECK(getf(JSRF_VA(0x22e698))==getf(JSRF_VA(0x264ed8)));
    /* Offscreen passes can also occur during gameplay. Undo retained mod
     * elements without imposing the gameplay aspect or miniature HUD bias. */
    u32(JSRF_VA(0x264e98),512);u32(JSRF_VA(0x264e9c),512);f32(JSRF_VA(0x22e68c),1);
    mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
    CHECK(getf(JSRF_VA(0x22e678))==1 && getf(JSRF_VA(0x264eb8))==1 && getf(JSRF_VA(0x22e698))==0 && getf(JSRF_VA(0x264ed8))==0);
    CHECK(getf(JSRF_VA(0x22e68c))==1);original_projection();f32(JSRF_VA(0x22e6a4),.0260835867f);
    /* A following unbiased prompt must not inherit the can's right anchor. */
    f32(JSRF_VA(0x22e6b0),-.02609f);mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));CHECK(getf(JSRF_VA(0x22e698))==0);
    f32(JSRF_VA(0x22e6b0),-24.02609f);mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));CHECK(getf(JSRF_VA(0x22e698))==0);
    f32(JSRF_VA(0x22e6b0),-25.02609f);mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));CHECK(getf(JSRF_VA(0x22e698))==0);
    original_projection();mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));CHECK(getf(JSRF_VA(0x22e698))==0);
    /* Repeated frames retain original m0; never compound the prior scale. */
    mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));CHECK(fabsf(getf(JSRF_VA(0x22e678))-4.0f/7)<.000001f);
    float quad[4][4]={{393,40,0,1},{588,40,0,1},{393,60,0,1},{588,60,0,1}};
    struct PilotTitleModDraw draw={0};draw.positions=(const unsigned char*)quad;
    draw.count=4;draw.stride=16;draw.position_type=0x42;draw.default_target=1;draw.x_scale=1;
    mod->draw(&draw);CHECK(draw.x_anchor==640 && fabsf(draw.x_scale-4.0f/7)<.000001f);
    /* One original dialogue actor owns all text pieces. Moving a glyph over
     * the old left/right heuristic boundaries cannot move it to another edge. */
    u32(0x300000+0x87ec,0x330000);u32(0x330000,JSRF_VA(0x1c4540));
    for(unsigned glyph=0;glyph<3;++glyph) {
        float x=110+glyph*170.0f;
        quad[0][0]=quad[2][0]=x;quad[1][0]=quad[3][0]=x+16;
        quad[0][1]=quad[1][1]=60;quad[2][1]=quad[3][1]=86;
        mod->draw(&draw);CHECK(draw.x_anchor==320);
        quad[0][1]=quad[1][1]=360;quad[2][1]=quad[3][1]=386;
        mod->draw(&draw);CHECK(draw.x_anchor==320);
    }
    u32(0x300000+0x87ec,0x320000);
    quad[0][0]=quad[2][0]=260;quad[1][0]=quad[3][0]=280;
    quad[0][1]=quad[1][1]=130;quad[2][1]=quad[3][1]=156;
    mod->draw(&draw);CHECK(draw.x_anchor==0);
    /* Score digits and the shared text actor's X/name use one left anchor. */
    u32(0x320208,5);u32(0x300000+0x87ec,0x330000);
    quad[0][1]=quad[1][1]=134;quad[2][1]=quad[3][1]=152;
    mod->draw(&draw);CHECK(draw.x_anchor==0);
    quad[0][1]=quad[1][1]=78;quad[2][1]=quad[3][1]=103.84f;
    mod->draw(&draw);CHECK(draw.x_anchor==0);
    u32(0x320208,9);mod->draw(&draw);CHECK(draw.x_anchor==320);
    mod->present();CHECK(frame_scope==0x10002 && shape[0]*3==shape[1]*7);
    /* Pause cuts interpolation history while retaining the wide world. */
    u32(0x300040,1);original_projection();mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));mod->present();CHECK(!frame_scope);
    u32(0x300040,0);
    if(adaptive) {
        client[0]=2560;client[1]=720;original_projection();mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
        CHECK(fabsf(getf(JSRF_VA(0x22e678))-.375f)<.000001f);mod->present();CHECK(shape[0]*9==shape[1]*32);
        client[0]=640;client[1]=480;original_projection();mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
        CHECK(getf(JSRF_VA(0x22e678))==1 && getf(JSRF_VA(0x264e40))==1.25f);mod->present();
    }
    /* Exit fades and dialogue retain the scene canvas. Cinematic letterbox
     * bands span that canvas; ordinary dialogue glyphs keep their size. */
    client[0]=1680;client[1]=720;
    u32(0x31005c,93);original_projection();mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));mod->present();
    CHECK(fabsf(getf(JSRF_VA(0x22e678))-4.0f/7)<.000001f && shape[0]*3==shape[1]*7 && !frame_scope);
    u32(0x31005c,31);original_projection();u32(JSRF_VA(0x264e9c),360);f32(JSRF_VA(0x22e68c),16.0f/9);
    mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
    CHECK(fabsf(getf(JSRF_VA(0x22e678))-4.0f/7)<.000001f && getf(JSRF_VA(0x22e68c))==16.0f/9);
    quad[0][0]=quad[2][0]=0;quad[1][0]=quad[3][0]=640;
    for(unsigned bottom=0;bottom<2;++bottom) {
        quad[0][1]=quad[1][1]=bottom?420.0f:0;quad[2][1]=quad[3][1]=bottom?480.0f:60;
        draw.x_scale=1;draw.x_anchor=320;mod->draw(&draw);CHECK(draw.x_scale==1);
    }
    quad[0][0]=quad[2][0]=200;quad[1][0]=quad[3][0]=216;
    mod->draw(&draw);CHECK(fabsf(draw.x_scale-4.0f/7)<.000001f && draw.x_anchor==320);
    mod->present();CHECK(shape[0]*3==shape[1]*7 && !frame_scope);
    /* A camera-free fade frame and a resize need no new projection call. */
    u32(0x300000+0x98+0x4c*4,0);u32(0x300000+0x98+9*4,0);mod->present();CHECK(shape[0]*3==shape[1]*7);
    if(adaptive){client[0]=1920;client[1]=1080;mod->present();CHECK(shape[0]*9==shape[1]*16);}
    /* Title/attract uses the same projection builder without camera actor 4C. */
    client[0]=1680;client[1]=720;
    u32(0x300000+0x98+9*4,0x310000);u32(0x310058,90);u32(0x31005c,15);
    u32(0x300000+0x98+0x4c*4,0);
    original_projection();f32(JSRF_VA(0x22e6a4),.007670055f);
    mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
    CHECK(fabsf(getf(JSRF_VA(0x22e678))-4.0f/7)<.000001f);
    /* Attract prompt and badge are programmable XYZ quads. The logo-page
     * bars use the same shader and stay off the wide frame. */
    {
        float prompt[4][4]={{5.76f,-7.6f,-10.734f,1},{26.24f,-7.6f,-10.734f,1},{5.76f,-4.4f,-10.734f,1},{26.24f,-4.4f,-10.734f,1}};
        float badge[4][4]={{50.05f,-43.2f,0,1},{57.95f,-43.2f,0,1},{50.05f,-36.8f,0,1},{57.95f,-36.8f,0,1}};
        float bar[4][4]={{-17.42f,-53.15f,5.798f,1},{-16.75f,-53.15f,5.798f,1},{-17.42f,5.85f,5.798f,1},{-16.75f,5.85f,5.798f,1}};
        float mark[4][4]={{24.63f,-31.61f,-7.709f,1},{38.51f,-31.61f,-7.709f,1},{24.63f,-30.36f,-7.709f,1},{38.51f,-30.36f,-7.709f,1}};
        struct PilotTitleModDraw title={0};
        title.count=4;title.stride=16;title.position_type=0x32;title.default_target=1;title.shader=0x010d0001;
        title.caller=JSRF_VA(0x155ff1);title.positions=(const unsigned char*)prompt;title.x_scale=1;
        mod->draw(&title);CHECK(title.x_anchor==0 && fabsf(title.x_scale-4.0f/7)<.000001f);
        title.positions=(const unsigned char*)badge;title.x_scale=1;title.x_anchor=0;
        mod->draw(&title);CHECK(title.x_anchor==640 && fabsf(title.x_scale-4.0f/7)<.000001f);
        title.caller=JSRF_VA(0x155f51);title.positions=(const unsigned char*)bar;title.x_scale=1;title.x_anchor=0;
        mod->draw(&title);CHECK(title.x_scale==0.5f && title.x_anchor==100000.f);
        title.positions=(const unsigned char*)mark;title.x_scale=1;title.x_anchor=0;
        mod->draw(&title);CHECK(title.x_scale==1 && title.x_anchor==0);
    }
    mod->present();CHECK(shape[0]*3==shape[1]*7 && !frame_scope);
    /* A title view that is not the 640-wide canvas returns to the original frame. */
    u32(JSRF_VA(0x264e98),512);u32(JSRF_VA(0x264e9c),512);f32(JSRF_VA(0x22e68c),1);
    mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
    mod->present();CHECK(shape[0]==4 && shape[1]==3);
    /* Title 2D screens restore m0=1 and drop the camera. They stay 4:3. */
    original_projection();f32(JSRF_VA(0x22e6a4),.007670055f);
    u32(0x300000+0x98+9*4,0x310000);u32(0x310058,90);u32(0x31005c,15);
    u32(0x300000+0x98+0x4c*4,0);
    mod->transform(1,JSRF_VA(0x22e678),JSRF_VA(0x153fa9));
    mod->present();CHECK(shape[0]*3==shape[1]*7);
    f32(JSRF_VA(0x22e678),1);f32(JSRF_VA(0x264eb8),1);
    u32(0x300000+0x98+9*4,0);
    mod->present();CHECK(shape[0]==4 && shape[1]==3);
    return 0;
}
