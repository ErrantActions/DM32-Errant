/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_render.h"
#include "../ui_raster.h"
#include <string.h>

#define FG UI_RGB(234,244,245)
#define MUTED UI_RGB(151,178,187)
#define ACCENT UI_RGB(99,235,201)
#define AMBER UI_RGB(255,196,112)
#define SKY UI_RGB(104,181,255)
#define BORDER UI_RGB(52,81,89)

static const char *error_text(UiResult result)
{
    switch(result) {
    case UI_INVALID:return "Invalid value or screen";
    case UI_FULL:return "Field is full";
    case UI_STACK_FULL:return "Navigation limit reached";
    case UI_BACKEND_FAILED:return "Service failed; draft retained";
    case UI_CONFLICT:return "Record changed; reload required";
    case UI_COMMIT_UNCERTAIN:return "Save unconfirmed; retry Save";
    default:return "Unexpected service result";
    }
}
static bool supported(const char *s)
{
    if(!s) return true;
    for(;*s;s++) if(((unsigned char)*s<32 && *s!='\n') || (unsigned char)*s>126) return false;
    return true;
}
static void text(UiRaster r,int x,int top,const char *s,const font_t *font,uint16_t color,int right)
{
    if(s) ui_raster_text(r,x,top,s,font,color,right);
}
static void label(UiRaster r,int x,int top,const char *s,const font_t *font,uint16_t color,int right)
{
    if(!s || r.y<top || r.y>=top+font->h) return;
    unsigned cells=(unsigned)(right-x)/font->w;
    char fitted[40];
    if(cells>=sizeof fitted) cells=sizeof fitted-1;
    unsigned n=0;
    while(n<cells && s[n] && s[n]!='\n') {fitted[n]=s[n];n++;}
    if(s[n] && n>=3) fitted[n-3]=fitted[n-2]=fitted[n-1]='.';
    fitted[n]=0;
    text(r,x,top,fitted,font,color,right);
}
static void body(UiRaster r,const char *s,int top,int bottom,unsigned start)
{
    if(!s || r.y<top || r.y>=bottom) return;
    unsigned wanted=(unsigned)(r.y-top)/16+start;
    for(unsigned line=0;*s;line++) {
        char part[UI_BODY_COLUMNS+1];unsigned length=0;
        while(*s && *s!='\n' && length<UI_BODY_COLUMNS) part[length++]=*s++;
        if(*s=='\n') s++;
        if(line==wanted) {
            part[length]=0;
            text(r,15,top+(int)(line-start)*16,part,&font_6x12,FG,225);
            return;
        }
    }
}
static void field(UiRaster r,const UiEditor *editor)
{
    ui_raster_box(r,10,68,220,177,true);
    unsigned columns=26;
    const font_t *font=&font_8x16;
    if(editor->field.kind!=UI_TEXT && editor->length<=16) {columns=17;font=&font_12x24;}
    unsigned line=(unsigned)(r.y>=82?r.y-82:0)/26;
    unsigned first=line*columns;
    if(r.y>=82 && r.y<238 && first<=editor->length) {
        char part[27];unsigned n=0;
        while(n<columns && first+n<editor->length) {part[n]=editor->text[first+n];n++;}
        part[n]=0;
        text(r,16,82+(int)line*26,part,font,FG,226);
    }
    unsigned cursor_line=editor->cursor/columns,cursor_col=editor->cursor%columns;
    ui_raster_rect(r,16+(int)cursor_col*font->w,82+(int)cursor_line*26+font->h,
                   font->w,2,ACCENT,0);
    const char *mode=editor->input_mode==0?"abc":editor->input_mode==1?"ABC":"123";
    text(r,14,257,mode,&font_8x16,ACCENT,58);
    text(r,54,260,"# Case   * Delete",&font_6x12,MUTED,226);
}
static void home(UiRaster r,const UiRow *rows,unsigned focus)
{
    ui_raster_panel(r,10,63,220,95,focus==0,UI_RGB(31,78,72),UI_RGB(20,39,51));
    ui_raster_badge(r,20,73,24,24,ACCENT);
    text(r,26,78,"A/B",&font_5x8,UI_RGB(9,32,38),42);
    label(r,51,76,rows[0].detail,&font_6x12,MUTED,220);
    label(r,20,101,rows[0].value,&font_16x32,FG,220);
    label(r,20,136,rows[0].label,&font_8x16,FG,220);
    ui_raster_box(r,10,169,220,48,focus==1);
    label(r,20,176,rows[1].value,&font_12x24,FG,220);
    label(r,20,200,rows[1].label,&font_6x12,MUTED,220);
    ui_raster_box(r,10,231,148,32,focus==2);
    label(r,20,241,rows[2].value?rows[2].value:rows[2].label,&font_6x12,FG,150);
    ui_raster_box(r,165,231,65,32,focus==3);
    label(r,174,241,rows[3].label,&font_6x12,ACCENT,225);
    text(r,12,276,"P1: A    P2: B",&font_6x12,MUTED,230);
}
static void rows(UiRaster r,const UiRow *items,unsigned count,unsigned start,unsigned focus,
                 unsigned columns,bool choices,unsigned original)
{
    static const uint16_t colors[]={ACCENT,SKY,UI_RGB(183,155,255),UI_RGB(87,219,235),AMBER,UI_RGB(156,193,216)};
    for(unsigned i=0;i<count;i++) {
        int x=10+(int)(i%columns)*114,top=64+(int)(i/columns)*(columns==2?73:53);
        unsigned index=start+i;
        ui_raster_panel(r,x,top,columns==2?106:220,columns==2?66:46,index==focus,
                        ui_raster_mix(UI_RGB(31,50,66),colors[index%6],22),UI_RGB(17,32,44));
        if(columns==2) {
            ui_raster_badge(r,x+10,top+8,28,28,colors[index%6]);
            char number[2]={(char)('1'+index%9),0};
            text(r,x+20,top+14,number,&font_8x16,FG,x+38);
            label(r,x+8,top+45,items[i].label,&font_6x12,FG,x+100);
        } else {
            if(choices) {
                ui_raster_rect(r,20,top+17,10,10,MUTED,4);
                ui_raster_rect(r,22,top+19,6,6,index==original?ACCENT:UI_RGB(17,32,44),2);
            } else if(index==focus) ui_raster_rect(r,15,top+10,3,26,ACCENT,1);
            int left=choices?40:24;
            label(r,left,top+7,items[i].label,&font_8x16,FG,220);
            label(r,left,top+27,choices?(index==original?"Current setting":"OK stages choice"):items[i].value,
                  &font_6x12,MUTED,220);
        }
    }
}
static void modal(UiRaster r,const UiController *ui)
{
    for(unsigned x=0;x<UI_LCD_WIDTH;x++) r.pixels[x]=ui_raster_mix(r.pixels[x],UI_RGB(3,9,15),170);
    ui_raster_box(r,10,86,220,178,true);
    text(r,24,99,ui->mode==UI_WAIT?"Working...":"Unsaved changes",&font_8x16,FG,220);
    if(ui->mode==UI_WAIT) {
        text(r,24,141,"Waiting for the service",&font_6x12,MUTED,220);
        text(r,24,167,"Your draft is retained",&font_6x12,ACCENT,220);
    } else {
        static const char *const options[]={"Keep editing","Save changes","Discard changes"};
        for(unsigned i=0;i<3;i++) {
            int top=128+(int)i*40;
            ui_raster_box(r,20,top,200,33,ui->confirmation_focus==i);
            text(r,32,top+9,options[i],&font_6x12,i==2?AMBER:FG,210);
        }
    }
}

UiResult ui_render(UiController *ui,const UiDisplay *display,uint16_t pixels[UI_LCD_WIDTH])
{
    if(!ui || !display || !display->write_row || !pixels) return UI_INVALID;
    UiRow items[6]={0};
    unsigned start=0,count=0,columns=1,focus=0,total=0;
    unsigned body_start=0;
    bool choices=ui->ready && ui->page.kind==UI_PAGE_FIELD && ui->editor.field.kind==UI_CHOICE;
    bool home_page=false;
    UiResult status=ui->ready?UI_OK:UI_BACKEND_FAILED;
    if(ui->ready) {
        UiFrame *frame=&ui->navigation.frames[ui->navigation.depth-1];
        body_start=frame->top;
        if(!supported(ui->page.title) || !supported(ui->page.body)) status=UI_INVALID;
        if(ui->page.kind==UI_PAGE_LIST || choices) {
            total=choices?ui->editor.field.choices:ui->page.count;
            focus=choices?ui->editor.choice:frame->focus;
            columns=choices?1:ui->page.columns==0?1:ui->page.columns;
            if(columns>2) status=UI_INVALID;
            home_page=frame->screen==0 && total==4 && columns==1;
            unsigned visible=home_page?4:columns==2?6:4;
            start=frame->top;
            if(home_page) start=0;
            else {
                if(start>focus) start=focus;
                if(focus>=start+visible) start=focus-visible+columns;
                start-=start%columns;
            }
            count=total>start?total-start:0;
            if(count>visible) count=visible;
            for(unsigned i=0;i<count && status==UI_OK;i++) {
                UiResult result=ui_controller_row(ui,(uint16_t)(start+i),&items[i]);
                if(result!=UI_OK) status=result>=UI_INVALID && result!=UI_PENDING?result:UI_BACKEND_FAILED;
                else if(!items[i].label || !supported(items[i].label) ||
                        !supported(items[i].value) || !supported(items[i].detail)) status=UI_INVALID;
            }
            if(status==UI_OK) frame->top=(uint16_t)start;
        }
    }
    if(status!=UI_OK) ui->error=status;
    for(int y=0;y<UI_LCD_HEIGHT;y++) {
        UiRaster r={pixels,y};
        ui_raster_gradient(r,0,0,240,320,UI_RGB(20,36,48),UI_RGB(8,17,26),0);
        ui_raster_gradient(r,0,0,240,55,UI_RGB(32,54,66),UI_RGB(18,33,44),0);
        label(r,14,11,status==UI_OK?ui->page.title:"ERRANT / UI ERROR",&font_8x16,FG,226);
        text(r,14,34,"NATIVE",&font_5x8,ACCENT,226);
        ui_raster_rect(r,0,54,240,1,BORDER,0);
        if(status!=UI_OK) {
            ui_raster_box(r,10,83,220,139,false);
            text(r,20,101,"Unable to draw this screen",&font_6x12,AMBER,220);
            text(r,20,135,error_text(status),&font_6x12,FG,220);
            text(r,20,170,"No stock UI fallback",&font_6x12,MUTED,220);
        } else {
            if(home_page) home(r,items,focus);
            else if(ui->page.kind==UI_PAGE_LIST || choices) {
                if(!total) {
                    text(r,20,103,"No items",&font_12x24,FG,220);
                    body(r,ui->page.body,146,258,0);
                } else rows(r,items,count,start,focus,columns,choices,ui->editor.original.number);
            } else if(ui->page.kind==UI_PAGE_FIELD) field(r,&ui->editor);
            else {
                body(r,ui->page.body,76,76+UI_BODY_ROWS*16,ui->page.kind==UI_PAGE_INFO?body_start:0);
                if(ui->page.kind==UI_PAGE_ACTION) {
                    ui_raster_box(r,10,250,220,34,true);
                    text(r,24,261,"OK confirms this action",&font_6x12,ACCENT,220);
                }
            }
            if(ui->mode==UI_CONFIRM || ui->mode==UI_WAIT) modal(r,ui);
            if(ui->error>=UI_INVALID && ui->error!=UI_PENDING) {
                ui_raster_rect(r,0,276,240,24,UI_RGB(50,29,24),0);
                text(r,12,281,error_text(ui->error),&font_6x12,AMBER,228);
            }
        }
        ui_raster_gradient(r,0,300,240,20,UI_RGB(29,49,61),UI_RGB(17,30,41),0);
        ui_raster_rect(r,0,300,240,1,BORDER,0);
        const char *hint=ui->mode==UI_WAIT?"Please wait":ui->mode==UI_CONFIRM?"OK Choose":
                         ui->mode==UI_EDIT?"OK Stage / Back Cancel":ui->page.kind==UI_PAGE_ACTION?"OK Run":"OK Select / Back";
        text(r,10,303,hint,&font_6x12,ACCENT,230);
        UiResult result=display->write_row(display->context,(uint16_t)y,pixels,UI_LCD_WIDTH);
        if(result!=UI_OK) {
            ui->error=result>=UI_INVALID && result!=UI_PENDING?result:UI_BACKEND_FAILED;
            return ui->error;
        }
    }
    return status;
}
