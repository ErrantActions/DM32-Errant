/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include <stdint.h>
#include <stdbool.h>
#include "vendor/radiofoundry/font.h"

#define RGB(r,g,b) ((uint16_t)((((r)>>3)<<11)|(((g)>>2)<<5)|((b)>>3)))
#define BG RGB(12,23,30)
#define CARD RGB(23,42,49)
#define FG RGB(234,244,245)
#define MUTED RGB(151,178,187)
#define ACCENT RGB(99,235,201)
#define BORDER RGB(52,81,89)
#define MODE (*(volatile uint8_t *)0x000320af)
#define SETTINGS ((volatile uint8_t *)0x0003e9b0)
#define PEND ((void (*)(void *,unsigned))0x0300c500)
#define POST ((void (*)(void *))0x0300c53c)
#define SNAPSHOT ((void *(*)(void *,unsigned))0x030305e8)
#define WINDOW ((void (*)(unsigned,unsigned,unsigned,unsigned))0x03016fd8)
#define PIXEL ((void (*)(unsigned))0x0002c1e4)
#define COMMAND ((void (*)(unsigned))0x0002c1cc)
#define SCAN ((unsigned (*)(void))0x03012c58)
#define SEM ((void *)0x00039344)
#define MAGIC 0x45525531u

enum { HOME, APPS, CHANNEL_SETTINGS, TOOLS };
enum { NONE=0, UP=2, OK=3, DOWN=5, BACK=6, P1=9, P2=12 };
typedef struct {
    uint32_t magic;
    uint8_t ready, page, focus, last;
    uint8_t samples, forward, macro_length, macro_index, macro_ticks;
    uint8_t macro[32], notice, dirty, rendered_active, switch_pending, switch_target, switch_ticks;
    uint8_t legacy, wait_release, home_focus;
    uint8_t record[2][51];
    char name[2][17], frequency[2][12], zone[17], value[8][20];
    uint16_t row[240];
} UiState;
_Static_assert(offsetof(UiState,focus)==6 && offsetof(UiState,macro_length)==10 &&
               offsetof(UiState,rendered_active)==47 && offsetof(UiState,switch_pending)==48,
               "Update the native viewer protocol when changing state layout");
UiState native_ui_state;
volatile uint32_t native_ui_frames;
volatile uint32_t native_ui_home_calls;
static const char *const app_names[] = {"Channel setup","Contacts","Messages","Scan","Tools","Settings"};
static const char *const tool_names[] = {"Call log","Roaming","GNSS","APRS"};
static const char *const field_names[] = {"Receive frequency","Transmit frequency","Power","Mode","Time slot / bandwidth","Color code / tones","Channel name","All stock settings"};

static void init(void)
{
    if (native_ui_state.magic != MAGIC) {
        volatile uint8_t *p = (volatile uint8_t *)&native_ui_state;
        for (unsigned i=0;i<sizeof native_ui_state;i++) p[i]=0;
        native_ui_state.magic=MAGIC;
    }
}

static unsigned active(void) { return (SETTINGS[0x2d]>>7)&1u; }
static uint32_t word(const uint8_t *p) { return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
static void copy_name(char *out,const uint8_t *in,unsigned n)
{
    unsigned i;
    for(i=0;i<n && in[i] && in[i]!=255;i++) {
        if(in[i]<32 || in[i]>126) {
            const char *unsupported="Unsupported name";
            for(unsigned j=0;j<=16;j++) out[j]=unsupported[j];
            return;
        }
        out[i]=(char)in[i];
    }
    out[i]=0;
}
static void decimal(char *out,unsigned number,unsigned digits)
{
    for(unsigned i=digits;i;i--) { out[i-1]=(char)('0'+number%10);number/=10; }
    out[digits]=0;
}
static void frequency(char *out,uint32_t value)
{
    if(!value || value>99999999u) {
        const char *invalid="---.-----";
        for(unsigned i=0;i<10;i++) out[i]=invalid[i];
        return;
    }
    decimal(out,value/100000u,3);
    out[3]='.';
    decimal(out+4,value%100000u,5);
}

static void rect(int y,int x,int top,int width,int height,uint16_t color,int radius)
{
    if(y<top || y>=top+height) return;
    int inset=0;
    int dy=y-top<radius ? radius-(y-top)-1 : y>=top+height-radius ? y-(top+height-radius) : 0;
    if(dy) while(inset<radius && (radius-inset-1)*(radius-inset-1)+dy*dy>radius*radius) inset++;
    int start=x+inset,end=x+width-inset;
    if(start<0) start=0;
    if(end>240) end=240;
    for(int i=start;i<end;i++) native_ui_state.row[i]=color;
}
static void box(int y,int x,int top,int width,int height,bool selected)
{
    rect(y,x,top,width,height,selected?ACCENT:BORDER,8);
    rect(y,x+2,top+2,width-4,height-4,CARD,6);
}
static uint16_t blend(uint16_t foreground,uint16_t background,unsigned alpha)
{
    unsigned r=(((foreground>>11)*alpha)+((background>>11)*(3-alpha)))/3;
    unsigned g=((((foreground>>5)&63)*alpha)+(((background>>5)&63)*(3-alpha)))/3;
    unsigned b=(((foreground&31)*alpha)+((background&31)*(3-alpha)))/3;
    return (uint16_t)((r<<11)|(g<<5)|b);
}
static void text(int y,int x,int top,const char *s,const font_t *font,uint16_t color)
{
    if(y<top || y>=top+font->h) return;
    for(;*s && x<238;s++,x+=font->w) {
        int first,rows;
        const uint8_t *glyph=font_glyph(font,(uint8_t)*s,&first,&rows);
        if(!glyph || y-top<first || y-top>=first+rows) continue;
        unsigned bytes=(font->w*font->bpp+7)/8;
        const uint8_t *bits=glyph+(unsigned)(y-top-first)*bytes;
        for(unsigned col=0;col<font->w;col++) {
            int px=x+(int)col;
            if(px<0 || px>=240) continue;
            unsigned alpha=font->bpp==2 ? (bits[col>>2]>>(6-2*(col&3)))&3u : (bits[col>>3]&(128u>>(col&7)))?3u:0u;
            if(alpha) native_ui_state.row[px]=blend(color,native_ui_state.row[px],alpha);
        }
    }
}
static void line(int row,int x0,int y0,int x1,int y1,uint16_t color)
{
    int dx=x1>x0?x1-x0:x0-x1,dy=y1>y0?y0-y1:y1-y0;
    int sx=x0<x1?1:-1,sy=y0<y1?1:-1,error=dx+dy;
    for(;;) {
        rect(row,x0,y0,2,2,color,0);
        if(x0==x1 && y0==y1) break;
        int e=2*error;
        if(e>=dy) {error+=dy;x0+=sx;}
        if(e<=dx) {error+=dx;y0+=sy;}
    }
}
static void icon(int y,int x,int top,unsigned kind,uint16_t color)
{
    if(y<top || y>top+24) return;
    if(kind==0 || kind==5) {
        for(int i=0;i<3;i++) {
            line(y,x,top+4+i*7,x+20,top+4+i*7,color);
            rect(y,x+3+(i*5)%12,top+1+i*7,3,6,color,1);
        }
    } else if(kind==1) {
        box(y,x+6,top+1,10,9,false);
        line(y,x+2,top+21,x+2,top+13,color);
        line(y,x+2,top+13,x+20,top+13,color);
        line(y,x+20,top+13,x+20,top+21,color);
    } else if(kind==2) {
        line(y,x,top+2,x+20,top+2,color);line(y,x+20,top+2,x+20,top+16,color);
        line(y,x+20,top+16,x+5,top+16,color);line(y,x+5,top+16,x,top+21,color);
        line(y,x,top+21,x,top+2,color);line(y,x+5,top+7,x+15,top+7,color);
    } else if(kind==3) {
        box(y,x,top,22,22,false);line(y,x+11,top+11,x+20,top+2,color);
        line(y,x+6,top+11,x+16,top+11,color);line(y,x+11,top+6,x+11,top+16,color);
    } else {
        line(y,x+2,top+21,x+18,top+5,color);
        line(y,x+13,top+2,x+13,top+8,color);line(y,x+13,top+8,x+20,top+8,color);
    }
}
static void launch_root(unsigned menu)
{
    UiState *u=&native_ui_state;
    unsigned n=0;
    u->macro[n++]=OK;
    for(unsigned i=0;i<menu;i++) u->macro[n++]=DOWN;
    u->macro[n++]=OK;
    u->macro_length=(uint8_t)n;u->macro_index=0;u->macro_ticks=0;
    u->notice=0;
}
static void launch(unsigned category,unsigned field)
{
    UiState *u=&native_ui_state;
    bool digital=(u->record[active()][8]&16u)!=0;
    unsigned menu=category==5?(digital?5:2):category==3?(digital?1:0):category;
    launch_root(menu);
    unsigned n=u->macro_length;
    if(category==5 && field<=7) {
        u->macro[n++]=DOWN;u->macro[n++]=OK;
        if(field<7) {
            static const uint8_t dmr[]={0,1,2,7,5,4,9};
            static const uint8_t fm[]={0,1,2,4,7,3,5};
            unsigned index=digital?dmr[field]:fm[field];
            for(unsigned i=0;i<index;i++) u->macro[n++]=DOWN;
            u->macro[n++]=OK;
        }
    }
    u->macro_length=(uint8_t)n;u->macro_index=0;u->macro_ticks=0;
    u->notice=0;
}

unsigned native_ui_scan(void)
{
    UiState *u=&native_ui_state;
    unsigned raw=SCAN();
    init();
    if(u->macro_length) {
        unsigned key=u->macro_ticks<10?u->macro[u->macro_index]:0;
        if(++u->macro_ticks>=20) {
            u->macro_ticks=0;
            if(++u->macro_index>=u->macro_length) {u->macro_length=0;u->last=0;u->samples=0;}
        }
        return key;
    }
    if(!u->ready) return raw;
    if(MODE!=0) {u->legacy=1;return raw;}
    if(u->legacy) {
        u->legacy=0;u->wait_release=1;u->last=0;u->samples=0;u->forward=0;u->dirty=1;
    }
    if(u->wait_release) {
        if(raw==0 || raw==0x65) u->wait_release=0;
        return 0;
    }
    if(raw==0x65) raw=0;
    if(raw!=u->last) {
        u->last=(uint8_t)raw;u->samples=1;u->forward=0;
        if(u->page==HOME && ((raw==P1 && active()!=0) || (raw==P2 && active()!=1) || (raw==OK && u->focus==1)))
            u->forward=BACK;
    }
    else if(u->samples<255) u->samples++;
    if(u->samples==2 && raw) {
        u->dirty=1;
        unsigned count=u->page==HOME?4:u->page==APPS?6:u->page==TOOLS?4:8;
        if(raw==UP || raw==DOWN) {
            int delta=raw==UP?-1:1;
            if(u->page==APPS) delta*=2;
            u->focus=(uint8_t)((u->focus+count+delta)%count);
        } else if(raw==P1 || raw==P2) {
            if(u->page==HOME) {
                unsigned desired=raw==P1?0:1;
                if(active()!=desired) {
                    u->forward=BACK;u->switch_pending=1;u->switch_target=(uint8_t)desired;u->switch_ticks=0;
                }
                u->focus=0;
            } else u->focus=(uint8_t)((u->focus+count+(raw==P1?-1:1))%count);
        } else if(raw==BACK) {
            if(u->page==TOOLS) {u->page=APPS;u->focus=4;}
            else if(u->page==APPS) {u->page=HOME;u->focus=u->home_focus;}
            else {u->page=HOME;u->focus=0;}
        }
        else if(raw==OK) {
            if(u->page==HOME) {
                if(u->focus==0) {
                    uint32_t rx=word(u->record[active()]);
                    if(rx && rx<=99999999u) {u->page=CHANNEL_SETTINGS;u->focus=0;}
                    else u->notice=4;
                }
                else if(u->focus==1) {
                    u->forward=BACK;u->switch_pending=1;u->switch_target=(uint8_t)(1-active());u->switch_ticks=0;u->focus=0;
                }
                else if(u->focus==2) launch((u->record[active()][8]&16u)?2:1,8);
                else {u->home_focus=u->focus;u->page=APPS;u->focus=0;}
            } else if(u->page==CHANNEL_SETTINGS) launch(5,u->focus);
            else if(u->page==TOOLS) {
                static const uint8_t indices[]={4,6,7,8};
                launch_root(indices[u->focus]);
            }
            else {
                unsigned choice=u->focus;
                bool digital=(u->record[active()][8]&16u)!=0;
                if(choice==0) launch(5,7);
                else if(choice==1 && digital) {launch(0,8);u->macro[u->macro_length++]=OK;}
                else if(choice==2 && digital) launch_root(3);
                else if(choice==3) launch(3,8);
                else if(choice==4 && digital) {u->page=TOOLS;u->focus=0;}
                else if(choice==5) launch(5,8);
                else u->notice=1;
            }
        } else if(raw>=16 && raw<=24) {
            unsigned digit=raw-15;
            if(digit<=count) u->focus=(uint8_t)(digit-1);
        }
        else u->forward=(uint8_t)raw;
    }
    return u->forward;
}

void native_ui_paint(void)
{
    UiState *u=&native_ui_state;
    if(!u->ready || MODE!=0 || u->macro_length || u->switch_pending) return;
    uint8_t records[2][51];
    for(unsigned i=0;i<2;i++) SNAPSHOT(records[i],i);
    PEND(SEM,0);
    if(MODE!=0 || u->macro_length || u->switch_pending) {POST(SEM);return;}
    for(unsigned i=0;i<2;i++) {
        for(unsigned j=0;j<51;j++) u->record[i][j]=records[i][j];
        copy_name(u->name[i],u->record[i]+32,16);
        frequency(u->frequency[i],word(u->record[i]));
    }
    copy_name(u->zone,(const uint8_t *)SETTINGS+1+active()*19,16);
    unsigned a=active(),b=1-a;
    frequency(u->value[0],word(u->record[a]));
    frequency(u->value[1],word(u->record[a]+4));
    static const char *const power[]={"Low","Mid","High","Unknown"};
    const char *mode=(u->record[a][8]&16u)?"DMR":"FM";
    decimal(u->value[4],(u->record[a][13]&16u)?2:1,1);
    decimal(u->value[5],u->record[a][13]&15u,2);
    for(int y=27;y<320;y++) {
        for(unsigned x=0;x<240;x++) u->row[x]=BG;
        rect(y,0,27,240,28,CARD,0);
        text(y,12,32,u->page==HOME?"Radio":u->page==APPS?"Your radio":u->page==TOOLS?"Tools":"Channel settings",&font_8x16,FG);
        text(y,220,34,a?"B":"A",&font_6x12,ACCENT);
        if(u->page==HOME) {
            box(y,10,64,220,94,u->focus==0);
            text(y,20,71,a?"RECEIVER B / ACTIVE":"RECEIVER A / ACTIVE",&font_6x12,MUTED);
            text(y,190,72,mode,&font_6x12,ACCENT);
            text(y,20,92,u->frequency[a],&font_16x32,FG);
            text(y,20,133,u->name[a][0]?u->name[a]:"No channel",&font_8x16,FG);
            box(y,10,169,220,48,u->focus==1);
            text(y,20,180,b?"B":"A",&font_8x16,MUTED);
            text(y,45,173,u->frequency[b],&font_8x16,MUTED);
            text(y,45,192,u->name[b],&font_6x12,MUTED);
            box(y,10,230,148,29,u->focus==2);
            text(y,18,238,u->zone,&font_6x12,FG);
            box(y,165,230,65,29,u->focus==3);
            text(y,177,238,"Apps",&font_6x12,FG);
            text(y,12,275,u->notice==2?"Receiver busy / unavailable":u->notice==4?"No active channel":"P1: A    P2: B",
                 &font_6x12,u->notice?ACCENT:MUTED);
        } else if(u->page==APPS) {
            for(unsigned i=0;i<6;i++) {
                int x=10+(int)(i%2)*114,top=64+(int)(i/2)*73;
                box(y,x,top,106,66,u->focus==i);
                icon(y,x+10,top+9,i,ACCENT);
                text(y,x+10,top+40,app_names[i],&font_6x12,FG);
            }
            if(u->notice) text(y,10,283,"DMR channel required",&font_6x12,ACCENT);
        } else if(u->page==TOOLS) {
            for(unsigned i=0;i<4;i++) {
                int top=64+(int)i*53;
                box(y,10,top,220,46,u->focus==i);
                text(y,20,top+7,tool_names[i],&font_8x16,FG);
                text(y,20,top+27,"Stock application",&font_6x12,MUTED);
            }
        } else {
            const char *values[]={u->value[0],u->value[1],power[(u->record[a][8]>>1)&3u],mode,
                (u->record[a][8]&16u)?u->value[4]:(u->record[a][9]&128u)?"Wide":"Narrow",
                (u->record[a][8]&16u)?u->value[5]:"CTCSS / DCS",u->name[a],"Stock editor"};
            unsigned start=u->focus<4?0:u->focus-3;
            for(unsigned i=start;i<start+4 && i<8;i++) {
                int top=63+(int)(i-start)*53;
                box(y,10,top,220,48,u->focus==i);
                text(y,18,top+5,field_names[i],&font_6x12,MUTED);
                text(y,18,top+22,values[i],&font_8x16,FG);
            }
            text(y,12,283,"OK opens stock editor",&font_6x12,MUTED);
        }
        rect(y,0,300,240,20,CARD,0);
        text(y,10,303,u->page==HOME&&u->focus==0?"OK Edit channel":"OK Select",&font_6x12,ACCENT);
        text(y,195,303,"Back",&font_6x12,MUTED);
        WINDOW(0,(unsigned)y,239,(unsigned)y);
        COMMAND(0x2c);
        for(unsigned x=0;x<240;x++) PIXEL(u->row[x]);
    }
    u->dirty=0;
    u->rendered_active=(uint8_t)a;
    native_ui_frames++;
    POST(SEM);
}

void native_ui_key_complete(void *sem)
{
    POST(sem);
    UiState *u=&native_ui_state;
    if(!u->ready || MODE!=0 || u->macro_length) return;
    if(u->switch_pending) {
        if(active()==u->switch_target) u->switch_pending=0;
        else if(++u->switch_ticks<100) return;
        else {u->switch_pending=0;u->notice=2;u->dirty=1;}
    }
    if(active()!=u->rendered_active) u->dirty=1;
    const volatile uint8_t *records[]={ (const volatile uint8_t *)0x0003e354,(const volatile uint8_t *)0x0003e218 };
    for(unsigned i=0;i<2;i++) {
        for(unsigned j=0;j<48;j++) {
            if((j<10 || j==13 || j>=32) && records[i][j]!=u->record[i][j]) u->dirty=1;
        }
    }
    if(u->dirty) native_ui_paint();
}

void native_ui_home_ready(void)
{
    PEND(SEM,0);
    init();
    native_ui_home_calls++;
    if(MODE==0) native_ui_state.ready=1;
    POST(SEM);
    native_ui_paint();
}
