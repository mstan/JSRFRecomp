/* Trusted title registry. Raster/AA/filtering implementations live in XboxLLR;
 * data-only packages select them without changing original code or descriptors.
 */
#include "title_mod.h"
#include "visual_mod_plan.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "revision.h"
static const struct PilotTitleModHost *api;
static FILE *trace;
static const char *trace_trigger;
static unsigned trace_armed,trace_generation,transform_count,draw_count;
static unsigned numerator=4,denominator=3,adaptive,wide,frame_mode;
static unsigned frame_aspect[2]={4,3},projection_seen,scope_dirty=1,scene,scope;
static unsigned score_overlay,character_view,roboy_view,files_view,loading_view;
static float loading_scale;
static unsigned scene_manager,scene_camera;
/* Keep the scene canvas through fade-only frames and camera teardown.
 * Title/attract uses the same camera builder; actors/pointers themselves
 * are still revalidated independently on every use. */
static unsigned world_presentation,title_mission;
static float prior_scale=1,prior_offset;
static void fail(const char *reason)
{fprintf(stderr,"[TITLE MOD STOP] %s\n",reason);fflush(stderr);exit(2);}

static int read_u32(unsigned address,unsigned *value)
{return api->read(address,value,4);}
#include "seamless.inc"
#include "challenge_unlock.inc"
#include "cutscene_skip.inc"
#include "boost.inc"
#include "startup_skip.inc"
/* The manager's current draw remains the camera for all its children.
 * Track the original DrawListDefault calls for CDirectionArrow (102460),
 * CStaminaGauge (106080) and CCanCounter (10DC30) across nested draws.
 * These widgets can outlive ordinary gameplay during an area transition. */
enum { HUD_ARROW=13, HUD_HEALTH=14, HUD_CANS=15 };
static unsigned hud_draw;
static int visual_function(struct PilotTitleModCall *call)
{
    if(call->id!=HUD_ARROW && call->id!=HUD_HEALTH && call->id!=HUD_CANS)return title_function(call);
    if(!call->phase) {
        call->scratch=hud_draw;
        hud_draw=call->id;
        if(hud_draw==HUD_ARROW) {
            /* Mode 0 is the exit. Mode 1 points to a mission flag. */
            unsigned actor=call->entry[1],vtable,mode;
            if(!read_u32(actor,&vtable) || vtable!=JSRF_VA(0x1d1d90) ||
               !read_u32(actor+0x58,&mode) || mode!=0)hud_draw=0;
        }
    } else hud_draw=(unsigned)call->scratch;
    return 0;
}
static void write_float(unsigned address,float value)
{if(!api->write_data(address,&value,4))fail("JSRF visual mod data is not writable");}
static void update_scope(void)
{
    if(!scope_dirty)return;
    scope_dirty=0;scene=scope=scene_manager=scene_camera=title_mission=0;
    unsigned manager,mission,camera,vtable,state,id,flags[4];
    /* Original CActMan::getAct(9), not a heap scan or a cached actor lifetime.
     * Camera 0 is actor4C. Slot owners and CMission state are checked before
     * using this scope; missing actors during loading mean original output. */
    if(!read_u32(JSRF_VA(0x22fca0),&manager) || !manager ||
       !read_u32(manager+0x98+9*4,&mission) || !mission ||
       !read_u32(mission,&vtable) || vtable!=JSRF_VA(0x1caa70) ||
       !read_u32(mission+0x58,&id) || !read_u32(mission+0x5c,&state) || state>=119)return;
    /* Original Title/attract mission. The same 640-wide projection builder
     * runs, but camera actor 4C is absent, so the gameplay camera check
     * cannot be required. Gameplay HUD scope stays off without that camera. */
    title_mission=id==90;
    if(!read_u32(manager+0x98+0x4c*4,&camera) || !camera ||
       !read_u32(camera,&vtable) || vtable!=JSRF_VA(0x1cd4d8)) {
        if(title_mission){scene=1;scene_manager=manager;}
        return;
    }
    scene=1;scene_manager=manager;scene_camera=camera;
    /* Covered pause, event, frozen camera, uncovered pause. Only ordinary
     * gameplay enables synthetic presentation; a scope cut clears history. */
    if(state==15 && api->read(manager+0x40,flags,sizeof(flags)) &&
       !flags[0] && !flags[1] && !flags[2] && !flags[3])scope=id+1;
}
static void aspect(unsigned *n,unsigned *d)
{
    *n=numerator;*d=denominator;
    unsigned size[2];
    if(adaptive && api->client_size(size) && size[1]) {
        if((unsigned long long)size[0]*3<(unsigned long long)size[1]*4){*n=4;*d=3;}
        else if((unsigned long long)size[0]*9>(unsigned long long)size[1]*32){*n=32;*d=9;}
        else {*n=size[0];*d=size[1];}
    }
}
static void camera_transform(unsigned state,unsigned address,unsigned caller)
{
    if(!wide || state!=1 || address!=JSRF_VA(0x22e678) || caller!=JSRF_VA(0x153fa9))return;
    scope_dirty=1;update_scope();
    float matrix[16];
    if(!api->read(address,matrix,sizeof(matrix)))fail("JSRF projection is unavailable");
    unsigned viewport[2];
    if(!api->read(JSRF_VA(0x264e98),viewport,sizeof(viewport)))fail("JSRF logical viewport is unavailable");
    if(!isfinite(matrix[0]) || (fabsf(matrix[0]-1)>.00001f && fabsf(matrix[0]-prior_scale)>.00001f) ||
       !isfinite(matrix[8]) || (fabsf(matrix[8])>.000001f && fabsf(matrix[8]-prior_offset)>.000001f))
        fail("unexpected retained JSRF projection elements");
    /* Actor 12AE composites square portrait textures into the skater
     * page. The confirmation shot then renders a real street scene
     * before the gameplay camera exists. Keep the original offscreen
     * viewport and widen the onscreen camera and its overlay passes. */
    roboy_view=0;
    if(!scene || title_mission || fabsf(matrix[11]-.0260835867f)<.000001f) {
        unsigned manager,actor,vtable;
        if(read_u32(JSRF_VA(0x22fca0),&manager) && manager &&
           read_u32(manager+0x87ec,&actor) && actor && read_u32(actor,&vtable)) {
            if(vtable==JSRF_VA(0x1cabd8) || vtable==JSRF_VA(0x1cac20))character_view=1;
            roboy_view=vtable==JSRF_VA(0x1ccc98);
            if(vtable==JSRF_VA(0x1cb0b8))files_view=1;
            /* Now Loading can run with the title mission already live.
             * Its own canvas must stay at unit projection because we
             * place its lettering independently from its full-width bars. */
            if(!loading_view && vtable==JSRF_VA(0x1cb068)) {
                unsigned n,d;aspect(&n,&d);
                loading_view=1;loading_scale=4.f*d/(3.f*n);
            }
        }
        if(character_view || files_view)scene=1;
        if(loading_view)scene=0;
    }
    /* The same original builder also renders square offscreen views during
     * Load Game (512x512, m5=1). They are not the gameplay viewport. The
     * builder retains m0/m8, so remove only our previous changes before
     * leaving these producers otherwise untouched, including their m5. */
    if(!scene || viewport[0]!=640 || !viewport[1] || viewport[1]>480) {
        if(matrix[0]!=1){write_float(address,1);write_float(JSRF_VA(0x264eb8),1);}
        if(matrix[8]!=0){write_float(address+32,0);write_float(JSRF_VA(0x264eb8)+32,0);}
        prior_scale=1;prior_offset=0;
        if(title_mission)world_presentation=0;
        return;
    }
    world_presentation=1;
    /* The original builder also owns cinematic vertical framing. Preserve its
     * finite positive vertical scale instead of requiring the gameplay value. */
    if(!isfinite(matrix[5]) || matrix[5]<=0 || matrix[5]>32 ||
       !isfinite(matrix[11]) || matrix[11]<=0 || matrix[11]>32)
    {
        fprintf(stderr,"[JSRF PROJECTION] scene=%u scope=%u prior=%.9g/%.9g matrix=",
            scene,scope,prior_scale,prior_offset);
        for(unsigned i=0;i<16;++i)fprintf(stderr,"%.9g%c",matrix[i],i==15?'\n':',');
        fail("unexpected original JSRF perspective data");
    }
    unsigned n=4,d=3;if(scene)aspect(&n,&d);
    float scale=4.0f*d/(3.0f*n),tangent=matrix[11]/scale;
    /* 153E90 builds m0=1, m5=4/3 and m11=tan(horizontalFov/2), and copies
     * that matrix to264EB8 before SetTransform. Update both copies. The
     * original builder retains m0, so assign from its source invariant each
     * time instead of repeatedly multiplying an already modified matrix. */
    write_float(address,scale);write_float(JSRF_VA(0x264eb8),scale);prior_scale=scale;
    /* The camera uses the original0x222-angle miniature projection for both
     * centered interaction prompts and depth-biased HUD passes. The original
     * can at 10DE97 and exit arrow at 10249C both select bias -24.9.
     * Keep the exit arrow centered with its caption through the transition.
     * Changing m8 adds a constant clip-X offset without stretching the model.
     * Original builders retain m8: restore it for every other producer. */
    unsigned owner=0;
    float offset=0;
    if((scope || (hud_draw==HUD_CANS && scene_camera && !title_mission)) &&
       hud_draw!=HUD_ARROW && fabsf(matrix[11]-.0260835867f)<.000001f &&
       fabsf(matrix[14]+matrix[10]+24.9f)<.001f &&
       read_u32(scene_manager+0x87ec,&owner) && owner==scene_camera)
        offset=(1-scale)*matrix[11];
    write_float(address+32,offset);write_float(JSRF_VA(0x264eb8)+32,offset);prior_offset=offset;
    /* 153A60 builds the two CPU horizontal clipping planes from this same
     * tangent: (+/-1,0,tan) and the sphere-radius factor sec(halfFov).
     * Keep original vertical/near/far planes. This preserves geometry/entity
     * admission in the added camera margins instead of widening only GPU X. */
    if(scale<1) {
        float secant=sqrtf(1+tangent*tangent);
        write_float(JSRF_VA(0x264e40),secant);write_float(JSRF_VA(0x264e44),-tangent);
        write_float(JSRF_VA(0x264e48),secant);write_float(JSRF_VA(0x264e4c),tangent);
    }
    /* 154100 projects view points with the original pixel focal264EA8.
     * These remain authored640x480 canvas coordinates, just like font quads;
     * the raster callback maps that canvas into the wide presentation.
     * Replacing this with an inverse focal corrupts projected UI positions;
     * scaling it here as well would apply widescreen twice to those points. */
    frame_aspect[0]=n;frame_aspect[1]=d;projection_seen=scene;
}

/* Title overlays are programmable XYZ quads. Local bounds identify the
 * attract prompt, the attract badge, and the logo-page side bars. */
static int title_local_bounds(const struct PilotTitleModDraw *draw,float lo[3],float hi[3])
{
    if(!draw->positions || draw->count!=4 || draw->stride<12)return 0;
    lo[0]=lo[1]=lo[2]=1e20f;hi[0]=hi[1]=hi[2]=-1e20f;
    for(unsigned i=0;i<4;++i) {
        float xyz[3];memcpy(xyz,draw->positions+i*draw->stride,12);
        for(unsigned j=0;j<3;++j) {
            if(!isfinite(xyz[j]))return 0;
            if(xyz[j]<lo[j])lo[j]=xyz[j];
            if(xyz[j]>hi[j])hi[j]=xyz[j];
        }
    }
    return 1;
}
/* These menu meshes mix a solid perimeter with the holes for the
 * skater views and Roboy's buttons. Only move the perimeter. */
static void menu_place(struct PilotTitleModDraw *draw)
{
    if(!draw->default_target || draw->position_type!=0x32)return;
    if(loading_view && draw->caller==JSRF_VA(0x155ff1) && (draw->shader&1)) {
        /* Now Loading has a full-width background and horizontal bands.
         * The lettering and short animated ticks retain their proportions. */
        float lo[3],hi[3];
        if(title_local_bounds(draw,lo,hi) && lo[0]<.1f && hi[0]>63.9f)return;
        draw->x_scale=loading_scale;draw->x_anchor=320;
        return;
    }
    if(!projection_seen || prior_scale>=1 || draw->caller!=JSRF_VA(0x155f51))return;
    if((roboy_view && draw->shader==0x12) || (files_view && draw->shader==0x1116)) {
        /* The scrolling orange stripes cross the old frame boundary.
         * Only the panel, backing sheet, file rails and long sweep
         * span both sides in model space, independent of animation. */
        if(draw->count==8) {
            /* The unit box at the artwork origin peeks out at the old
             * upper left. Keep the entire box beyond the new edge. */
            draw->travel_x=1.05f/prior_scale;draw->pivot_x=.5f;
            return;
        } else if(draw->count==4) {
            float lo[3],hi[3];
            if(!title_local_bounds(draw,lo,hi))return;
            /* The nine moving strips share the top of the sheet. Expand
             * only the trajectory, including the game's animated transform. */
            if(fabsf(hi[1])<.1f && fabsf(lo[1]+(files_view?7.45f:11.45f))<.1f &&
               hi[0]-lo[0]<6.f) {
                draw->travel_x=1.f/prior_scale;draw->pivot_x=(lo[0]+hi[0])*.5f;
                return;
            }
            if(lo[0]>.1f || hi[0]<63.9f)return;
        } else if(draw->count!=18 && !(files_view && draw->count==20))return;
    } else {
        /* The skater page and the street behind it share FVF 112.
         * Moving street vertices past the old edge tears the fence
         * as the camera pans. Only actor 1163 owns the three full
         * 64 by 48 sheets around the portraits. Check its live draw,
         * since the camera belongs to a different actor. */
        if(!character_view || draw->shader!=0x112 ||
           (draw->count!=167 && draw->count!=137 && draw->count!=12))return;
        unsigned manager,actor,vtable;
        if(!read_u32(JSRF_VA(0x22fca0),&manager) || !manager ||
           !read_u32(manager+0x87ec,&actor) || !actor ||
           !read_u32(actor,&vtable) || vtable!=JSRF_VA(0x1d1bf0))return;
    }
    draw->extend_x=prior_scale*.99f;
}
static void title_place(struct PilotTitleModDraw *draw)
{
    float scale,lo[3],hi[3];
    /* A programmable shader handle is allocated at runtime. Identify the
     * title overlays by their original producers and local quad geometry
     * across allocator layouts, revisions and graphics backends. */
    if(!wide || !projection_seen || !draw->default_target || !(draw->shader&1) ||
       draw->position_type!=0x32 ||
       (draw->caller!=JSRF_VA(0x155f51) && draw->caller!=JSRF_VA(0x155ff1)))return;
    scale=4.0f*frame_aspect[1]/(3.0f*frame_aspect[0]);
    if(!(scale>0 && scale<1) || !title_local_bounds(draw,lo,hi))return;
    update_scope();
    if(!title_mission)return;
    /* These tall bars sit outside the original 4:3 logo-page view. The wide
     * projection pulls them on screen. Park them past the viewport. */
    if(draw->caller==JSRF_VA(0x155f51) && lo[1]<-53.f && hi[1]>5.8f &&
       lo[2]>5.79f && hi[2]<5.81f) {
        draw->x_scale=0.5f;draw->x_anchor=100000.f;
        return;
    }
    if(draw->caller!=JSRF_VA(0x155ff1))return;
    /* Attract "Please Press Start" stays on the left edge; the JSRF badge
     * stays on the right edge. The centered logo-page mark is a different draw. */
    if(lo[0]>5.5f && hi[0]<26.5f && lo[1]>-7.8f && hi[1]<-4.2f &&
       lo[2]>-10.8f && hi[2]<-10.6f) {
        draw->x_scale=scale;draw->x_anchor=0;
    } else if(lo[0]>49.8f && hi[0]<58.2f && lo[1]>-43.4f && hi[1]<-36.6f &&
              lo[2]>-.05f && hi[2]<.05f) {
        draw->x_scale=scale;draw->x_anchor=640;
    }
}
/* Bounded, explicitly enabled diagnostics for deriving the title camera/HUD
 * contract. No rendering or guest data changes, and no per-draw work by default.
 * Arm after loading gameplay so startup/menu draws cannot consume the budget. */
static void transform(unsigned state,unsigned address,unsigned caller)
{
    camera_transform(state,address,caller);
    if(!trace_armed || transform_count>=128 || (state!=1 && transform_count>=16))return;
    float matrix[16];
    if(!api->read(address,matrix,sizeof(matrix)))return;
    unsigned manager=0,actor=0,id=0,vtable=0;
    if(read_u32(JSRF_VA(0x22fca0),&manager) && manager) {
        read_u32(manager+0x87ec,&actor);read_u32(manager+0x87f0,&id);
        if(actor)read_u32(actor,&vtable);
    }
    fprintf(trace,"transform %u state=%u address=%08x caller=%08x owner=%x/%08x matrix=",transform_count++,state,address,caller,id,vtable);
    for(unsigned i=0;i<16;++i)fprintf(trace,"%.9g%c",matrix[i],i==15?'\n':',');
    fflush(trace);
}
static void draw(struct PilotTitleModDraw *draw)
{
    if(draw->default_target)boost_composite();
    /* FVF XYZRHW draws carry authored screen pixels. Keep their shape while
     * moving ordinary gameplay HUD to its nearest original edge. 3D draws,
     * full-screen passes and offscreen producers keep their own transforms. */
    if(wide && projection_seen && draw->default_target && draw->position_type==0x42 && draw->positions &&
       draw->count<=4096 && draw->stride>=16) {
        float lo[2]={1e20f,1e20f},hi[2]={-1e20f,-1e20f};int valid=1;
        for(unsigned i=0;i<draw->count;++i) {
            float xy[2];memcpy(xy,draw->positions+i*draw->stride,8);
            for(unsigned j=0;j<2;++j) {
                if(!isfinite(xy[j]))valid=0;
                if(xy[j]<lo[j])lo[j]=xy[j];if(xy[j]>hi[j])hi[j]=xy[j];
            }
        }
        /* Full-width bands include cinematic top/bottom bars and fade wipes.
         * Their width follows the output; only bounded widgets use HUD scale. */
        if(valid && !(lo[0]<=1 && hi[0]>=639)) {
            draw->x_scale=4.0f*frame_aspect[1]/(3.0f*frame_aspect[0]);draw->x_anchor=320;
            update_scope();
            unsigned owner=0;
            /* The health batch and can digits share the 3D can's edge even
             * when interpolation stops for an exit. Leave other draws alone. */
            unsigned right_hud=(hud_draw==HUD_HEALTH || hud_draw==HUD_CANS) && scene_camera && !title_mission;
            if((scope || right_hud) && read_u32(scene_manager+0x87ec,&owner) && owner==scene_camera) {
                /* Camera-owned widgets are edge HUD; dialogue/radio actors
                 * retain one centered canvas for every glyph and its frame.
                 * Never infer an actor's anchor from a changing text bound. */
                draw->x_anchor=0;
                if(right_hud || (lo[1]>=35 && hi[1]<=110 && lo[0]>=390) ||
                   (lo[1]>=400 && hi[1]<=440 && lo[0]>=430))
                    draw->x_anchor=640;
                if(!right_hud && lo[1]>=106 && hi[1]<=182)score_overlay=1;
            } else if(scope && score_overlay && owner) {
                unsigned vtable=0,mode=0;
                /* Original score digits are drawn by the camera, while its
                 * trick name and multiplication glyph are queued through the
                 * shared text actor. Join those exact score rows to the same
                 * left anchor; NPC/radio dialogue keeps its centered canvas. */
                if(read_u32(owner,&vtable) && vtable==JSRF_VA(0x1c4540) &&
                   read_u32(scene_camera+0x208,&mode) && (mode==3 || mode==5 || mode==13 || mode==14) &&
                   ((lo[1]>=77 && hi[1]<=105) || (lo[1]>=133 && hi[1]<=154)))
                    draw->x_anchor=0;
            }
        }
    }
    if(character_view || roboy_view || files_view || loading_view)menu_place(draw);
    title_place(draw);
    if(!trace_armed || draw_count>=512 || !draw->positions || draw->count>4096 || draw->stride<8)return;
    if(draw->position_type!=0x42 && draw->shader!=0x102)return;
    float lo[2]={1e20f,1e20f},hi[2]={-1e20f,-1e20f};
    for(unsigned i=0;i<draw->count;++i) {
        float xy[2];memcpy(xy,draw->positions+i*draw->stride,8);
        for(unsigned j=0;j<2;++j) {
            if(!isfinite(xy[j]))return;
            if(xy[j]<lo[j])lo[j]=xy[j];if(xy[j]>hi[j])hi[j]=xy[j];
        }
    }
    unsigned manager=0,actor=0,id=0,vtable=0;
    if(read_u32(JSRF_VA(0x22fca0),&manager) && manager) {
        read_u32(manager+0x87ec,&actor);read_u32(manager+0x87f0,&id);
        if(actor)read_u32(actor,&vtable);
    }
    fprintf(trace,"draw %u caller=%08x shader=%08x type=%u count=%u xy=%.9g,%.9g,%.9g,%.9g depth=%u/%u target=%u owner=%x/%08x\n",
        draw_count++,draw->caller,draw->shader,draw->position_type,draw->count,
        lo[0],lo[1],hi[0],hi[1],draw->depth_test,draw->depth_write,draw->default_target,id,vtable);
    fflush(trace);
}
static void present(void)
{
    startup_refresh();
    boost_composite();
    challenge_refresh();
    scope_dirty=1;update_scope();
    if(frame_mode)api->frame_scope(scope);
    if(wide) {
        unsigned n=4,d=3;
        if(world_presentation) {
            float live_m0=prior_scale;
            /* Title 2D screens and Now Loading restore the original horizontal
             * scale and have no gameplay camera. Fade frames keep the last
             * widescreen scale, so they stay on the wide canvas. */
            if(!scene_camera && api->read(JSRF_VA(0x22e678),&live_m0,4) &&
               isfinite(live_m0) && fabsf(live_m0-1.f)<.00001f)
                world_presentation=0;
            if(world_presentation)aspect(&n,&d);
        }
        if(loading_view)aspect(&n,&d);
        if(!api->frame_shape(n,d))fail("unsupported JSRF frame shape");
    }
    projection_seen=0;scope_dirty=1;score_overlay=0;
    character_view=roboy_view=files_view=loading_view=0;
    if(trace) {
        FILE *trigger=fopen(trace_trigger,"rb");
        if(trigger) {
            unsigned generation=1;
            (void)fscanf(trigger,"%u",&generation);fclose(trigger);
            if(!trace_armed || generation!=trace_generation) {
                trace_armed=1;trace_generation=generation;transform_count=draw_count=0;
                fprintf(trace,"phase=%u\n",generation);fflush(trace);
            }
        }
    }
}

const struct PilotTitleMod *pilot_title_mod_open(const struct PilotTitleModHost *host)
{
    const char *path=getenv("XLLE_PILOT_MOD_PLAN");
    if(!host || host->abi!=PILOT_TITLE_MOD_ABI || strcmp(host->xbe_sha256,JSRF_SHA))
        fail("JSRF visual mod identity mismatch");
    api=host;
    seamless_configure();
    challenge_configure();
    startup_configure();
    cutscene_configure();
    static struct PilotTitleMod result;
    if(!path || !*path) {
        result=(struct PilotTitleMod){PILOT_TITLE_MOD_ABI,NULL,host->visual_mods?draw:NULL,host->visual_mods?present:NULL,title_function};
        return &result;
    }
    FILE *file=fopen(path,"rb");
    if(!file)fail("resolved visual mod plan is unavailable");
    struct PilotVisualPlan plan;
    int valid=pilot_visual_plan_read(file,&plan);fclose(file);
    if(!valid || strcmp(plan.identity,JSRF_SHA))fail("invalid JSRF visual mod plan");
    wide=(plan.operations&PILOT_MOD_ASPECT)!=0;
    if(wide && strcmp(plan.aspect_plugin,"jsrf.widescreen"))fail("JSRF aspect plugin identity mismatch");
    frame_mode=plan.options.frame_mode;
    if(frame_mode && (!host->frame_scope || frame_mode!=PILOT_FRAMES_INTERPOLATED))
        fail("JSRF actual faster simulation is not qualified");
    if(plan.operations && (!host->visual_mods || !host->visual_mods(&plan.options)))
        fail("visual options are unsupported by this build");
    numerator=plan.options.aspect_numerator;denominator=plan.options.aspect_denominator;adaptive=plan.adaptive;
    if(wide && !host->presentation(numerator,denominator,720))fail("unsupported JSRF initial presentation");
    fprintf(stderr,"[MOD] visual-plan=2 operations=%u height=%u ssaa=%u aa=%u aniso=%u aspect=%u:%u adaptive=%u frames=%u/%u original-image=unchanged\n",
        plan.operations,plan.options.internal_height,plan.options.supersample,
        plan.options.antialiasing,plan.options.anisotropy,numerator,denominator,adaptive,frame_mode,plan.options.frame_rate);
    const char *path_trace=getenv("JSRF_MOD_TRACE");
    if(path_trace && *path_trace) {
        trace_trigger=getenv("JSRF_MOD_TRACE_TRIGGER");
        if(!trace_trigger || !*trace_trigger)fail("JSRF mod trace requires an explicit arm file");
        trace=fopen(path_trace,"wb");if(!trace)fail("JSRF mod trace cannot be opened");
    }
    result=(struct PilotTitleMod){PILOT_TITLE_MOD_ABI,(wide||trace)?transform:NULL,
        host->visual_mods?draw:NULL,host->visual_mods?present:NULL,wide?visual_function:title_function};
    return &result;
}
