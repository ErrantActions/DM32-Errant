/* SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 */
#include "ui_controller.h"
#include <string.h>

static UiResult report(UiController *ui,UiResult result)
{
    if(result==UI_PENDING) result=UI_BACKEND_FAILED;
    if(result>=UI_INVALID) ui->error=result;
    return result;
}
static UiResult service_failure(UiController *ui,UiResult result)
{
    return report(ui,result>=UI_INVALID && result!=UI_PENDING?result:UI_BACKEND_FAILED);
}

static UiResult refresh(UiController *ui)
{
    const UiFrame *frame=ui_navigation_frame(&ui->navigation);
    UiPage page={0};
    UiResult result=ui->services.describe(ui->services.context,frame->screen,frame->entity,&page);
    if(result!=UI_OK) return service_failure(ui,result);
    if(!page.title || (unsigned)page.kind>UI_PAGE_ACTION ||
       (frame->screen==0 && page.kind!=UI_PAGE_LIST)) return report(ui,UI_INVALID);
    if(page.kind==UI_PAGE_FIELD) {
        result=ui_editor_begin(&ui->editor,&page.field,&page.value);
        if(result!=UI_OK) return report(ui,result);
    }
    ui->page=page;
    if(page.kind==UI_PAGE_LIST) {
        UiFrame *current=&ui->navigation.frames[ui->navigation.depth-1];
        if(current->focus>=page.count) current->focus=page.count?(uint16_t)(page.count-1):0;
        if(current->top>current->focus) current->top=current->focus;
    }
    ui->editing=page.kind==UI_PAGE_FIELD;
    ui->mode=ui->editing?UI_EDIT:UI_BROWSE;
    ui->error=UI_OK;
    return UI_CHANGED;
}

UiResult ui_controller_begin(UiController *ui,const UiServices *services)
{
    if(!ui || !services) return UI_INVALID;
    memset(ui,0,sizeof *ui);
    ui->error=UI_BACKEND_FAILED;
    if(ui_bindings_validate(services->bindings,services->binding_count)!=UI_OK ||
       !services->describe || !services->row || !services->stage || !services->commit ||
       !services->discard || !services->poll || !services->select_receiver || !services->tune) return UI_BACKEND_FAILED;
    ui->services=*services;
    ui_input_begin(&ui->input);
    ui_navigation_begin(&ui->navigation,0,(UiTransaction){
        .context=services->context,.commit=services->commit,.discard=services->discard
    });
    UiResult result=refresh(ui);
    if(result!=UI_CHANGED) return result;
    ui->ready=true;
    return UI_OK;
}

UiResult ui_controller_row(const UiController *ui,uint16_t index,UiRow *row)
{
    if(!ui || !ui->ready || !row) return UI_INVALID;
    uint16_t count;
    if(ui->page.kind==UI_PAGE_LIST) count=ui->page.count;
    else if(ui->page.kind==UI_PAGE_FIELD && ui->editor.field.kind==UI_CHOICE) count=ui->editor.field.choices;
    else return UI_INVALID;
    if(index>=count) return UI_INVALID;
    const UiFrame *frame=ui_navigation_frame(&ui->navigation);
    UiResult result=ui->services.row(ui->services.context,frame->screen,frame->entity,index,row);
    return result==UI_OK || (result>=UI_INVALID && result!=UI_PENDING)?result:UI_BACKEND_FAILED;
}

static UiResult open_row(UiController *ui)
{
    const UiFrame *frame=ui_navigation_frame(&ui->navigation);
    UiRow row={0};
    UiResult result=ui_controller_row(ui,frame->focus,&row);
    if(result!=UI_OK) return report(ui,result);
    if(!row.label || !row.route || row.route>UI_ROUTE_COUNT) return report(ui,UI_INVALID);
    result=ui_navigation_push(&ui->navigation,row.route,row.entity);
    if(result!=UI_CHANGED) return report(ui,result);
    result=refresh(ui);
    if(result!=UI_CHANGED) ui->navigation.depth--;
    return result;
}

static UiResult leave(UiController *ui,bool home)
{
    UiResult result=ui_navigation_leave(&ui->navigation,home);
    if(result==UI_NEEDS_CONFIRMATION) {
        ui->confirmation_focus=0;ui->mode=UI_CONFIRM;
        return result;
    }
    if(result!=UI_CHANGED) return report(ui,result);
    return refresh(ui);
}

static UiResult finish_field(UiController *ui)
{
    UiValue value;
    UiResult result=ui_editor_value(&ui->editor,&value);
    if(result!=UI_OK) return report(ui,result);
    const UiFrame *frame=ui_navigation_frame(&ui->navigation);
    result=ui->services.stage(ui->services.context,frame->screen,frame->entity,&value);
    if(result==UI_PENDING) {
        ui->pending_operation=1;ui->mode=UI_WAIT;
        return result;
    }
    if(result!=UI_OK) return service_failure(ui,result);
    ui->navigation.dirty=true;
    ui->navigation.depth--;
    return refresh(ui);
}

static UiResult confirm(UiController *ui)
{
    if(ui->confirmation_focus==UI_KEEP_EDITING) {
        ui->navigation.confirmation=false;
        ui->mode=ui->confirmation_field?UI_EDIT:UI_BROWSE;
        ui->confirmation_field=false;ui->confirmation_staged=false;ui->error=UI_OK;
        return UI_CHANGED;
    }
    if(ui->confirmation_field && !ui->confirmation_staged && ui->confirmation_focus==UI_SAVE_CHANGES) {
        UiValue value;
        UiResult result=ui_editor_value(&ui->editor,&value);
        if(result!=UI_OK) return report(ui,result);
        const UiFrame *frame=ui_navigation_frame(&ui->navigation);
        result=ui->services.stage(ui->services.context,frame->screen,frame->entity,&value);
        if(result==UI_PENDING) {ui->pending_operation=4;ui->mode=UI_WAIT;return result;}
        if(result!=UI_OK) return service_failure(ui,result);
        ui->navigation.dirty=true;
        ui->confirmation_staged=true;
    }
    UiResult result=ui_navigation_resolve(&ui->navigation,(UiLeaveChoice)ui->confirmation_focus);
    if(result==UI_PENDING) {
        ui->pending_operation=2;ui->mode=UI_WAIT;
        return result;
    }
    if(result!=UI_CHANGED) return report(ui,result);
    ui->confirmation_field=false;ui->confirmation_staged=false;
    return refresh(ui);
}

static UiResult scroll_body(UiController *ui,int delta)
{
    const char *body=ui->page.body;
    uint32_t rows=0;
    while(body && *body) {
        unsigned length=0;
        while(*body && *body!='\n' && length<UI_BODY_COLUMNS) {body++;length++;}
        if(*body=='\n') body++;
        rows++;
    }
    if(rows>UINT16_MAX) return report(ui,UI_FULL);
    uint32_t maximum=rows>UI_BODY_ROWS?rows-UI_BODY_ROWS:0;
    UiFrame *frame=&ui->navigation.frames[ui->navigation.depth-1];
    int64_t top=(int64_t)frame->top+delta;
    if(top<0) top=0;
    if(top>maximum) top=maximum;
    if(frame->top==(uint16_t)top) return UI_OK;
    frame->top=(uint16_t)top;
    return UI_CHANGED;
}

UiResult ui_controller_key(UiController *ui,UiKey key,uint32_t now)
{
    if(!ui || !ui->ready) return UI_BACKEND_FAILED;
    if(ui->mode==UI_WAIT) return UI_PENDING;
    if(ui->mode==UI_CONFIRM) {
        if(key==UI_BACK_KEY) {
            ui->confirmation_focus=UI_KEEP_EDITING;
            return confirm(ui);
        }
        if(key==UI_UP || key==UI_LEFT) ui->confirmation_focus=(uint8_t)((ui->confirmation_focus+2)%3);
        else if(key==UI_DOWN || key==UI_RIGHT) ui->confirmation_focus=(uint8_t)((ui->confirmation_focus+1)%3);
        else if(key==UI_OK_KEY) return confirm(ui);
        else return report(ui,UI_INVALID);
        return UI_CHANGED;
    }
    if(ui->mode==UI_EDIT) {
        UiResult result=ui_editor_key(&ui->editor,key,now);
        if(result==UI_ACCEPTED) return finish_field(ui);
        if(result==UI_CANCELLED) {
            ui->navigation.depth--;
            return refresh(ui);
        }
        return report(ui,result);
    }
    const UiFrame *frame=ui_navigation_frame(&ui->navigation);
    if(frame->screen==0 && (key==UI_LEFT || key==UI_RIGHT)) {
        UiResult result=ui->services.select_receiver(ui->services.context,key==UI_LEFT?0:1);
        if(result!=UI_OK) return service_failure(ui,result);
        ui->navigation.frames[0].focus=0;
        return refresh(ui);
    }
    if(key==UI_BACK_KEY) return leave(ui,false);
    if(ui->page.kind==UI_PAGE_INFO && (key==UI_UP || key==UI_DOWN))
        return scroll_body(ui,key==UI_UP?-1:1);
    if(ui->page.kind==UI_PAGE_ACTION && key==UI_OK_KEY) {
        if(!frame->screen || frame->screen>UI_ROUTE_COUNT) return report(ui,UI_INVALID);
        const UiBinding *binding=&ui->services.bindings[frame->screen-1];
        UiResult result=binding->activate(ui->services.context,frame->screen,frame->entity);
        if(result==UI_PENDING) {ui->pending_operation=3;ui->mode=UI_WAIT;return result;}
        if(result!=UI_OK) return service_failure(ui,result);
        return refresh(ui);
    }
    if(ui->page.kind==UI_PAGE_LIST) {
        if(!ui->page.count && (key==UI_UP || key==UI_DOWN || key==UI_LEFT || key==UI_RIGHT || key==UI_OK_KEY)) return UI_OK;
        if(key==UI_UP || key==UI_DOWN || key==UI_LEFT || key==UI_RIGHT) {
            int delta=(key==UI_UP || key==UI_LEFT)?-1:1;
            if(key==UI_UP || key==UI_DOWN) delta*=ui->page.columns?ui->page.columns:1;
            return report(ui,ui_navigation_focus(&ui->navigation,delta,ui->page.count));
        }
        if(key>=UI_DIGIT_1 && key<=UI_DIGIT_9) {
            unsigned index=(unsigned)(key-UI_DIGIT_1);
            if(index>=ui->page.count) return report(ui,UI_INVALID);
            ui->navigation.frames[ui->navigation.depth-1].focus=(uint16_t)index;
            return UI_CHANGED;
        }
        if(key==UI_OK_KEY) return open_row(ui);
    }
    return report(ui,UI_INVALID);
}

UiResult ui_controller_home(UiController *ui)
{
    if(!ui || !ui->ready) return UI_BACKEND_FAILED;
    if(ui->mode==UI_WAIT) return UI_PENDING;
    if(ui->mode==UI_CONFIRM) return UI_NEEDS_CONFIRMATION;
    if(ui->mode==UI_EDIT) {
        UiValue value;
        bool changed=ui_editor_value(&ui->editor,&value)!=UI_OK;
        if(!changed) changed=ui->editor.field.kind==UI_TEXT?
            strcmp(value.text,ui->editor.original.text)!=0:value.number!=ui->editor.original.number;
        if(changed || ui->navigation.dirty) {
            ui->navigation.confirmation=true;ui->navigation.leaving_home=true;
            ui->confirmation_focus=UI_KEEP_EDITING;ui->confirmation_field=true;ui->mode=UI_CONFIRM;
            ui->confirmation_staged=false;
            return UI_NEEDS_CONFIRMATION;
        }
    }
    return leave(ui,true);
}

UiResult ui_controller_encoder(UiController *ui,int delta)
{
    if(!ui || !ui->ready) return UI_BACKEND_FAILED;
    if(ui->mode==UI_WAIT) return UI_PENDING;
    if(ui->mode==UI_CONFIRM) {
        int64_t next=((int64_t)ui->confirmation_focus+delta)%3;
        if(next<0) next+=3;
        ui->confirmation_focus=(uint8_t)next;
        return UI_CHANGED;
    }
    if(ui->mode==UI_EDIT) {
        if(ui->editor.field.kind==UI_CHOICE) {
            int64_t next=((int64_t)ui->editor.choice+delta)%ui->editor.field.choices;
            if(next<0) next+=ui->editor.field.choices;
            ui->editor.choice=(uint16_t)next;
        } else {
            int64_t next=(int64_t)ui->editor.cursor+delta;
            if(next<0) next=0;
            if(next>ui->editor.length) next=ui->editor.length;
            ui->editor.cursor=(uint16_t)next;ui->editor.tap_pending=false;
        }
        return UI_CHANGED;
    }
    const UiFrame *frame=ui_navigation_frame(&ui->navigation);
    if(frame->screen==0) {
        UiResult result=ui->services.tune(ui->services.context,delta);
        if(result!=UI_OK) return service_failure(ui,result);
        return refresh(ui);
    }
    if(ui->page.kind==UI_PAGE_INFO) return scroll_body(ui,delta);
    if(ui->page.kind!=UI_PAGE_LIST || !ui->page.count) return UI_OK;
    return report(ui,ui_navigation_focus(&ui->navigation,delta,ui->page.count));
}

UiResult ui_controller_scan(UiController *ui,uint8_t raw,uint32_t now)
{
    if(!ui || !ui->ready) return UI_BACKEND_FAILED;
    UiInputEvent event;
    UiResult result=ui_input_scan(&ui->input,raw,now,&event);
    if(result!=UI_OK) return report(ui,result);
    if(event.kind==UI_INPUT_HOME) return ui_controller_home(ui);
    if(event.kind==UI_INPUT_KEY) return ui_controller_key(ui,event.key,now);
    return event.kind==UI_INPUT_NONE?UI_OK:report(ui,UI_INVALID);
}

UiResult ui_controller_tick(UiController *ui,uint32_t now)
{
    if(!ui || !ui->ready) return UI_BACKEND_FAILED;
    if(ui->mode==UI_EDIT) {ui_editor_tick(&ui->editor,now);return UI_OK;}
    if(ui->mode!=UI_WAIT) return UI_OK;
    UiResult result=ui->services.poll(ui->services.context);
    if(result==UI_PENDING) return result;
    if(result!=UI_OK) {
        ui->mode=ui->pending_operation==1?UI_EDIT:
            (ui->pending_operation==2 || ui->pending_operation==4)?UI_CONFIRM:UI_BROWSE;
        return service_failure(ui,result);
    }
    if(ui->pending_operation==4) {
        ui->navigation.dirty=true;ui->confirmation_staged=true;ui->mode=UI_CONFIRM;
        return confirm(ui);
    } else if(ui->pending_operation==1) {
        ui->navigation.dirty=true;ui->navigation.depth--;
    } else if(ui->pending_operation==2) {
        ui->navigation.dirty=false;ui->navigation.confirmation=false;
        if(ui->navigation.leaving_home) ui->navigation.depth=1;
        else if(ui->navigation.depth>1) ui->navigation.depth--;
        ui->confirmation_field=false;ui->confirmation_staged=false;
    }
    return refresh(ui);
}
