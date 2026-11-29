/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_controller.h"
#include "ui_render.h"
#include "../ui_raster.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned tunes,stages,commits,discards,actions;
static uint8_t receiver;
static UiValue staged;
static UiResult commit_result=UI_OK,poll_result=UI_OK,stage_result=UI_OK,action_result=UI_OK;
static uint16_t list_count=4;
static uint8_t list_columns=1;
static UiResult describe_result=UI_OK;
static bool invalid_home;
static UiResult row_result=UI_OK;
static const char *info_body="Native information";
static UiResult describe(void *ctx,uint16_t route,uint16_t entity,UiPage *page)
{
    (void)ctx;(void)entity;
    if(describe_result!=UI_OK) return describe_result;
    if(route==0 || route==2) *page=(UiPage){.kind=UI_PAGE_LIST,.title=route?"Settings":"Radio",.count=list_count,.columns=list_columns};
    else if(route==1) *page=(UiPage){.kind=UI_PAGE_FIELD,.title="TX Power",.field={.kind=UI_CHOICE,.choices=3},.value={.number=1}};
    else *page=(UiPage){.kind=route==3?UI_PAGE_ACTION:UI_PAGE_INFO,.title="Native route",.body=info_body};
    if(route==0 && invalid_home) page->kind=UI_PAGE_FIELD;
    return UI_OK;
}
static UiResult row(void *ctx,uint16_t route,uint16_t entity,uint16_t index,UiRow *out)
{
    (void)ctx;(void)route;(void)entity;
    if(row_result!=UI_OK) return row_result;
    static const char *const names[]={"Local repeater","DMR calling","Zone","Apps"};
    static const char *const power[]={"Low power","Mid power","High power"};
    *out=(UiRow){.label=route==1?power[index]:names[index%4],.route=(uint16_t)(index+1),.entity=42};
    if(route==0 && index<2) {out->value=index?"438.50000":"145.62500";out->detail=index?"B / DMR / STANDBY":"A / FM / ACTIVE";}
    return UI_OK;
}
static UiResult stage(void *ctx,uint16_t route,uint16_t entity,const UiValue *value)
{
    (void)ctx;assert(route==1 && entity==42);stages++;staged=*value;return stage_result;
}
static UiResult commit(void *ctx) {(void)ctx;commits++;return commit_result;}
static UiResult discard(void *ctx) {(void)ctx;discards++;return UI_OK;}
static UiResult poll(void *ctx) {(void)ctx;return poll_result;}
static UiResult select_receiver(void *ctx,uint8_t value) {(void)ctx;receiver=value;return UI_OK;}
static UiResult tune(void *ctx,int delta) {(void)ctx;assert(delta==1);tunes++;return UI_OK;}
static UiResult activate(void *ctx,uint16_t route,uint16_t entity)
{
    (void)ctx;assert(route==3 && entity==42);actions++;return action_result;
}

static uint16_t frame_pixels[UI_LCD_HEIGHT][UI_LCD_WIDTH];
static unsigned written_rows;
static int failing_row=-1;
static const char *capture_directory;
static UiResult write_row(void *ctx,uint16_t y,const uint16_t *pixels,uint16_t width)
{
    (void)ctx;assert(width==UI_LCD_WIDTH && y==written_rows);
    if((int)y==failing_row) return UI_BACKEND_FAILED;
    memcpy(frame_pixels[y],pixels,width*sizeof *pixels);
    written_rows++;
    return UI_OK;
}
static UiResult render(UiController *ui)
{
    struct {uint16_t before,pixels[UI_LCD_WIDTH],after;} buffer={.before=0x1234,.after=0xabcd};
    written_rows=0;
    UiDisplay display={.write_row=write_row};
    UiResult result=ui_render(ui,&display,buffer.pixels);
    assert(buffer.before==0x1234 && buffer.after==0xabcd);
    if(failing_row<0) assert(written_rows==UI_LCD_HEIGHT);
    return result;
}
static uint32_t fingerprint(void)
{
    uint32_t hash=2166136261u;
    for(unsigned y=0;y<UI_LCD_HEIGHT;y++) for(unsigned x=0;x<UI_LCD_WIDTH;x++)
        hash=(hash^frame_pixels[y][x])*16777619u;
    return hash;
}
static void capture(const char *name)
{
    if(!capture_directory) return;
    char path[512];
    int length=snprintf(path,sizeof path,"%s/%s.ppm",capture_directory,name);
    assert(length>0 && (size_t)length<sizeof path);
    FILE *out=fopen(path,"wb");assert(out);
    assert(fprintf(out,"P6\n240 320\n255\n")>0);
    for(unsigned y=0;y<UI_LCD_HEIGHT;y++) for(unsigned x=0;x<UI_LCD_WIDTH;x++) {
        uint16_t p=frame_pixels[y][x];
        unsigned char rgb[]={(unsigned char)((p>>11)*255/31),
            (unsigned char)(((p>>5)&63)*255/63),(unsigned char)((p&31)*255/31)};
        assert(fwrite(rgb,1,3,out)==3);
    }
    assert(fclose(out)==0);
}

int main(int argc,char **argv)
{
    if(argc>1) capture_directory=argv[1];
    UiBinding bindings[UI_ROUTE_COUNT];
    for(unsigned i=0;i<UI_ROUTE_COUNT;i++) bindings[i]=(UiBinding){ui_routes[i].id,activate};
    UiServices services={.bindings=bindings,.binding_count=UI_ROUTE_COUNT,.describe=describe,.row=row,
        .stage=stage,.commit=commit,.discard=discard,.poll=poll,.select_receiver=select_receiver,.tune=tune};
    UiController ui;
    assert(ui_controller_begin(&ui,&services)==UI_OK);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    assert(ui_navigation_frame(&ui.navigation)->focus==1 && tunes==0);
    assert(ui_controller_key(&ui,UI_RIGHT,0)==UI_CHANGED && receiver==1);
    assert(ui_navigation_frame(&ui.navigation)->focus==0);
    assert(ui_controller_encoder(&ui,1)==UI_CHANGED && tunes==1);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && ui.mode==UI_EDIT);
    assert(ui_controller_key(&ui,UI_RIGHT,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && stages==1 && staged.number==2);
    assert(ui.navigation.dirty && ui.navigation.depth==1);
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    commit_result=UI_PENDING;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_PENDING && ui.mode==UI_WAIT);
    poll_result=UI_BACKEND_FAILED;
    assert(ui_controller_tick(&ui,0)==UI_BACKEND_FAILED && ui.mode==UI_CONFIRM && ui.navigation.dirty);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && discards==1 && !ui.navigation.dirty);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && ui.mode==UI_EDIT);
    assert(ui_controller_key(&ui,UI_BACK_KEY,0)==UI_CHANGED && stages==1 && !ui.navigation.dirty);
    assert(ui_controller_key(&ui,UI_DIGIT_3,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && ui.page.kind==UI_PAGE_ACTION && actions==0);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && actions==1);
    action_result=UI_PENDING;poll_result=UI_PENDING;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_PENDING && actions==2);
    assert(ui_controller_home(&ui)==UI_PENDING);
    assert(ui_controller_tick(&ui,0)==UI_PENDING);
    poll_result=UI_OK;
    assert(ui_controller_tick(&ui,0)==UI_CHANGED && ui.page.kind==UI_PAGE_ACTION && actions==2);
    assert(ui_controller_home(&ui)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_DIGIT_1,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_RIGHT,0)==UI_CHANGED);
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(ui_controller_key(&ui,UI_BACK_KEY,0)==UI_CHANGED && ui.mode==UI_EDIT && ui.editor.choice==2);
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    stage_result=UI_PENDING;poll_result=UI_BACKEND_FAILED;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_PENDING);
    assert(ui_controller_tick(&ui,0)==UI_BACKEND_FAILED && ui.mode==UI_CONFIRM && ui.editor.choice==2);
    poll_result=UI_OK;commit_result=UI_PENDING;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_PENDING);
    assert(ui_controller_tick(&ui,0)==UI_PENDING && ui.navigation.dirty);
    poll_result=UI_BACKEND_FAILED;
    assert(ui_controller_tick(&ui,0)==UI_BACKEND_FAILED && ui.mode==UI_CONFIRM);
    assert(ui_controller_key(&ui,UI_BACK_KEY,0)==UI_CHANGED && ui.mode==UI_EDIT && ui.editor.choice==2);
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    stage_result=UI_OK;commit_result=UI_OK;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED && !ui.navigation.dirty && ui.navigation.depth==1);
    list_columns=2;
    assert(ui_controller_home(&ui)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED && ui_navigation_frame(&ui.navigation)->focus==2);
    list_count=0;
    assert(ui_controller_home(&ui)==UI_CHANGED && ui_navigation_frame(&ui.navigation)->focus==0);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_OK && !ui.navigation.dirty);
    assert(ui_controller_key(&ui,UI_UP,0)==UI_OK);
    list_count=4;
    invalid_home=true;
    assert(ui_controller_begin(&ui,&services)==UI_INVALID && !ui.ready);
    invalid_home=false;describe_result=UI_PENDING;
    assert(ui_controller_begin(&ui,&services)==UI_BACKEND_FAILED && !ui.ready);
    describe_result=UI_CHANGED;
    assert(ui_controller_begin(&ui,&services)==UI_BACKEND_FAILED && !ui.ready);
    describe_result=UI_OK;list_columns=1;
    assert(ui_controller_begin(&ui,&services)==UI_OK);
    assert(render(&ui)==UI_OK);capture("home");
    uint32_t home_frame=fingerprint();
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    assert(render(&ui)==UI_OK && fingerprint()!=home_frame);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED);
    list_count=9;list_columns=2;
    assert(ui_controller_encoder(&ui,1)==UI_CHANGED);
    assert(ui_controller_home(&ui)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_DIGIT_2,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED);
    assert(render(&ui)==UI_OK);capture("grid");
    assert(ui_controller_key(&ui,UI_DIGIT_9,0)==UI_CHANGED);
    assert(render(&ui)==UI_OK && ui_navigation_frame(&ui.navigation)->top==4);
    list_count=4;list_columns=1;
    assert(ui_controller_home(&ui)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_DIGIT_1,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED);
    assert(render(&ui)==UI_OK);
    assert(frame_pixels[138][24]==UI_RGB(99,235,201));
    unsigned previous_tunes=tunes;
    assert(ui_controller_encoder(&ui,1)==UI_CHANGED && ui.editor.choice==2 && tunes==previous_tunes);
    assert(ui_controller_encoder(&ui,-1)==UI_CHANGED && ui.editor.choice==1);
    uint32_t choice_frame=fingerprint();
    assert(ui_controller_key(&ui,UI_RIGHT,0)==UI_CHANGED);
    assert(render(&ui)==UI_OK && fingerprint()!=choice_frame);capture("choice");
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(render(&ui)==UI_OK);capture("unsaved");
    assert(ui_controller_encoder(&ui,1)==UI_CHANGED && ui.confirmation_focus==1);
    assert(ui_controller_encoder(&ui,-1)==UI_CHANGED && ui.confirmation_focus==0);
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    stage_result=UI_PENDING;
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_PENDING);
    assert(render(&ui)==UI_OK);capture("pending");
    poll_result=UI_BACKEND_FAILED;
    assert(ui_controller_tick(&ui,0)==UI_BACKEND_FAILED);
    assert(render(&ui)==UI_OK);capture("save-failed");
    assert(ui_controller_key(&ui,UI_BACK_KEY,0)==UI_CHANGED && ui.editor.choice==2);
    row_result=UI_BACKEND_FAILED;
    assert(render(&ui)==UI_BACKEND_FAILED && ui.editor.choice==2);capture("service-error");
    row_result=UI_OK;
    assert(ui_controller_home(&ui)==UI_NEEDS_CONFIRMATION);
    assert(ui_controller_key(&ui,UI_UP,0)==UI_CHANGED);
    assert(ui_controller_key(&ui,UI_OK_KEY,0)==UI_CHANGED);
    assert(ui_navigation_push(&ui.navigation,5,42)==UI_CHANGED);
    UiField message={.kind=UI_TEXT,.text_maximum=UI_TEXT_MAX};
    UiValue message_value={.text="Hello from the native editor"};
    ui.page.kind=UI_PAGE_FIELD;ui.page.field=message;ui.page.title="Compose message";ui.mode=UI_EDIT;
    assert(ui_editor_begin(&ui.editor,&message,&message_value)==UI_OK);
    assert(ui_controller_encoder(&ui,-1000)==UI_CHANGED && ui.editor.cursor==0);
    assert(ui_controller_encoder(&ui,1000)==UI_CHANGED && ui.editor.cursor==ui.editor.length);
    assert(render(&ui)==UI_OK);capture("text");
    memset(message_value.text,'x',UI_TEXT_MAX);message_value.text[UI_TEXT_MAX]=0;
    assert(ui_editor_begin(&ui.editor,&message,&message_value)==UI_OK);
    assert(render(&ui)==UI_OK && ui.editor.length==UI_TEXT_MAX);
    ui.page.kind=UI_PAGE_INFO;ui.mode=UI_BROWSE;ui.page.title="Information";
    ui.page.body="01\n02\n03\n04\n05\n06\n07\n08\n09\n10\n11\n12\n13";
    ui.navigation.frames[ui.navigation.depth-1].top=0;
    assert(render(&ui)==UI_OK);
    uint32_t information_frame=fingerprint();
    assert(ui_controller_key(&ui,UI_DOWN,0)==UI_CHANGED);
    assert(render(&ui)==UI_OK && fingerprint()!=information_frame);
    assert(ui_controller_encoder(&ui,100)==UI_CHANGED && ui_navigation_frame(&ui.navigation)->top==2);
    ui.page.kind=UI_PAGE_ACTION;ui.page.title="Send message";ui.page.body="OK queues this message.\nBack leaves without sending.";
    assert(render(&ui)==UI_OK);capture("action");
    list_count=0;
    assert(ui_controller_home(&ui)==UI_CHANGED);
    assert(render(&ui)==UI_OK);capture("empty");
    failing_row=125;
    assert(render(&ui)==UI_BACKEND_FAILED && written_rows==125);
    failing_row=-1;
    bindings[167].activate=NULL;
    assert(ui_controller_begin(&ui,&services)==UI_BACKEND_FAILED && !ui.ready);
    puts("PASS: native controller navigation, receiver/tuning separation, field staging, guards, async failure and action confirmation");
    puts("PASS: RGB565 Home/grid/choices/text/modal/empty/error rendering, scroll, 143-character editor and LCD write failure");
    return 0;
}
