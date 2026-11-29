/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#ifndef ERRANT_UI_RASTER_H
#define ERRANT_UI_RASTER_H
#include "vendor/radiofoundry/font.h"

#define UI_RGB(r,g,b) ((uint16_t)((((r)>>3)<<11)|(((g)>>2)<<5)|((b)>>3)))
typedef struct { uint16_t *pixels; int y; } UiRaster;

static inline bool ui_raster_span(int y,int x,int top,int width,int height,int radius,int *start,int *end)
{
    if(y<top || y>=top+height) return false;
    int inset=0;
    int dy=y-top<radius?radius-(y-top)-1:y>=top+height-radius?y-(top+height-radius):0;
    if(dy) while(inset<radius && (radius-inset-1)*(radius-inset-1)+dy*dy>radius*radius) inset++;
    *start=x+inset;*end=x+width-inset;
    if(*start<0) *start=0;
    if(*end>240) *end=240;
    return true;
}
static inline void ui_raster_rect(UiRaster r,int x,int top,int width,int height,uint16_t color,int radius)
{
    int start,end;
    if(!ui_raster_span(r.y,x,top,width,height,radius,&start,&end)) return;
    for(int i=start;i<end;i++) r.pixels[i]=color;
}
static inline uint16_t ui_raster_mix(uint16_t a,uint16_t b,unsigned weight)
{
    unsigned inverse=256-weight;
    unsigned red=((a>>11)*inverse+(b>>11)*weight)>>8;
    unsigned green=(((a>>5)&63)*inverse+((b>>5)&63)*weight)>>8;
    unsigned blue=((a&31)*inverse+(b&31)*weight)>>8;
    return (uint16_t)((red<<11)|(green<<5)|blue);
}
static inline void ui_raster_gradient(UiRaster r,int x,int top,int width,int height,uint16_t light,uint16_t dark,int radius)
{
    int start,end;
    if(!ui_raster_span(r.y,x,top,width,height,radius,&start,&end)) return;
    unsigned weight=height>1?(unsigned)(r.y-top)*256u/(unsigned)(height-1):0,inverse=256-weight;
    unsigned red=(light>>11)*inverse+(dark>>11)*weight;
    unsigned green=((light>>5)&63)*inverse+((dark>>5)&63)*weight;
    unsigned blue=(light&31)*inverse+(dark&31)*weight;
    static const uint8_t bayer[]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    for(int i=start;i<end;i++) {
        /* Ordered dithering avoids hard bands on the RGB565 panel. */
        unsigned threshold=bayer[((unsigned)r.y&3)*4+((unsigned)i&3)]*16u+8;
        unsigned rr=(red>>8)+((red&255)>threshold),gg=(green>>8)+((green&255)>threshold),bb=(blue>>8)+((blue&255)>threshold);
        r.pixels[i]=(uint16_t)((rr<<11)|(gg<<5)|bb);
    }
}
static inline void ui_raster_panel(UiRaster r,int x,int top,int width,int height,bool selected,uint16_t light,uint16_t dark)
{
    ui_raster_rect(r,x-1,top+4,width+2,height,UI_RGB(4,9,15),10);
    ui_raster_rect(r,x,top+2,width,height,UI_RGB(8,16,23),9);
    if(selected) ui_raster_rect(r,x-1,top-1,width+2,height+2,UI_RGB(32,91,82),9);
    ui_raster_gradient(r,x,top,width,height,UI_RGB(67,104,119),UI_RGB(31,51,65),8);
    if(selected) ui_raster_rect(r,x,top,width,height,UI_RGB(99,235,201),8);
    ui_raster_gradient(r,x+2,top+2,width-4,height-4,light,dark,6);
    ui_raster_rect(r,x+9,top+2,width-18,1,ui_raster_mix(light,UI_RGB(234,244,245),38),0);
}
static inline void ui_raster_box(UiRaster r,int x,int top,int width,int height,bool selected)
{
    ui_raster_panel(r,x,top,width,height,selected,UI_RGB(31,53,69),UI_RGB(17,32,44));
}
static inline void ui_raster_badge(UiRaster r,int x,int top,int width,int height,uint16_t color)
{
    ui_raster_rect(r,x,top+2,width,height,UI_RGB(8,16,24),7);
    ui_raster_gradient(r,x,top,width,height,ui_raster_mix(color,UI_RGB(234,244,245),24),
                       ui_raster_mix(color,UI_RGB(12,23,30),140),6);
    ui_raster_rect(r,x+5,top+1,width-10,1,ui_raster_mix(color,UI_RGB(234,244,245),80),0);
}
static inline uint16_t ui_raster_blend(uint16_t foreground,uint16_t background,unsigned alpha)
{
    unsigned red=(((foreground>>11)*alpha)+((background>>11)*(3-alpha)))/3;
    unsigned green=((((foreground>>5)&63)*alpha)+(((background>>5)&63)*(3-alpha)))/3;
    unsigned blue=(((foreground&31)*alpha)+((background&31)*(3-alpha)))/3;
    return (uint16_t)((red<<11)|(green<<5)|blue);
}
static inline void ui_raster_text(UiRaster r,int x,int top,const char *s,const font_t *font,uint16_t color,int right)
{
    if(r.y<top || r.y>=top+font->h) return;
    for(;*s && x<right-2;s++,x+=font->w) {
        int first,rows;
        const uint8_t *glyph=font_glyph(font,(uint8_t)*s,&first,&rows);
        if(!glyph || r.y-top<first || r.y-top>=first+rows) continue;
        unsigned bytes=(font->w*font->bpp+7)/8;
        const uint8_t *bits=glyph+(unsigned)(r.y-top-first)*bytes;
        for(unsigned col=0;col<font->w;col++) {
            int px=x+(int)col;
            if(px<0 || px>=right || px>=240) continue;
            unsigned alpha=font->bpp==2?(bits[col>>2]>>(6-2*(col&3)))&3u:(bits[col>>3]&(128u>>(col&7)))?3u:0u;
            if(alpha) r.pixels[px]=ui_raster_blend(color,r.pixels[px],alpha);
        }
    }
}
#endif
