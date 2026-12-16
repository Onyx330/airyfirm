#include "core/airy_canopy_projection.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void near(float actual,float expected) {
    if(fabsf(actual-expected)>=1.2f) fprintf(stderr,"%.3f != %.3f\n",actual,expected);
    assert(fabsf(actual-expected)<1.2f);
}
int main(void) {
    airy_canopy_point_t lt=airy_canopy_project_design(1280,720,true,0,456,1.f);
    airy_canopy_point_t li=airy_canopy_project_design(1280,720,true,252,456,1.f);
    airy_canopy_point_t lb=airy_canopy_project_design(1280,720,true,0,596,1.f);
    airy_canopy_point_t rt=airy_canopy_project_design(1280,720,false,0,456,1.f);
    airy_canopy_point_t ri=airy_canopy_project_design(1280,720,false,252,456,1.f);
    near(lt.x,1.9f); near(lt.y,541.9f);
    near(li.x,289.3f); near(li.y,513.7f);
    near(lb.x,13.f); near(lb.y,703.3f);
    near(rt.x,1280.f-lt.x); near(rt.y,lt.y);
    near(ri.x,1280.f-li.x); near(ri.y,li.y);
    float gl=airy_canopy_project_gain_design(1280,720,true,14,525,1.f);
    float gr=airy_canopy_project_gain_design(1280,720,false,14,525,1.f);
    near(gl,gr); assert(gl>0.5f && gl<1.5f);
    airy_canopy_quad_t q=airy_canopy_text_quad(1280,720,true,14,512,600,.1f,false,1.f);
    assert(q.p[1].x>q.p[0].x && q.p[2].y>q.p[1].y);
    float world_per_px=2.f*tanf(.785f/2.f)*3.2f/720.f;
    const float text_h=36.f,text_w=120.f;
    airy_canopy_quad_t glyph=airy_canopy_text_quad(1280,720,true,14,512,
                       text_w*64.f/text_h,text_h*world_per_px,false,1.f);
    airy_canopy_point_t tl=airy_canopy_text_pixel(1280,720,true,14,512,0,0,text_w,text_h,1.f);
    airy_canopy_point_t br=airy_canopy_text_pixel(1280,720,true,14,512,text_w,text_h,text_w,text_h,1.f);
    near(tl.x,glyph.p[0].x);near(tl.y,glyph.p[0].y);
    near(br.x,glyph.p[2].x);near(br.y,glyph.p[2].y);
    puts("Canopy projection fixtures PASS");
    return 0;
}
