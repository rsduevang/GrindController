#include "device.h"
#include "ui.h"
#include "ui_model.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <driver/gpio.h>
#include <esp_app_desc.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/queue.h>
#include <nvs.h>

namespace grind {
namespace {
enum class Page : unsigned { brew, settings, recipe, firmware, wifi, web, display, language,
    ratio, lighter, stronger, strength, permission, font, resetWifi, logoutAll, water, beans,
    s3, c3, normalQr, setupQr, normalAccess, setupAccess, hotspot, versions, certificate, error, count };
Page page = Page::brew, errorReturn = Page::brew;
Page returnTo[static_cast<unsigned>(Page::count)]{};
unsigned selections[static_cast<unsigned>(Page::count)]{};
UiPreferences preferences;
int editValue = 0, strength = 0;
char errorText[80]{};
QueueHandle_t encoderEvents = nullptr, uiEvents = nullptr;
struct UiEvent { int8_t turn = 0; Push push = Push::none; };
struct EncoderEdge { uint32_t micros; uint8_t state; };
volatile uint8_t lastEncoderState = 3;
DebouncedQuadrature encoder;
DebouncedPush button;
struct EncoderTrace { uint32_t micros; uint8_t state; int8_t movement; };
QueueHandle_t encoderTrace = nullptr;
std::atomic<int64_t> traceUntil{0};
std::atomic<unsigned> traceDropped{0}, edgeDropped{0};
void recordEncoder(uint32_t micros, uint8_t state, int movement) {
    if (esp_timer_get_time() >= traceUntil.load()) return;
    const EncoderTrace record{micros,state,static_cast<int8_t>(movement)};
    if (xQueueSend(encoderTrace,&record,0)!=pdTRUE) ++traceDropped;
}
std::atomic<bool> uiBusy{false};
std::atomic<const char*> screenName{"brew"};
std::atomic<unsigned> currentSelection{0};
constexpr const char* fontKeys[] = {"profont","helvetica","fixed"};
constexpr const char* fontNames[] = {"ProFont","Helvetica","6x10"};
unsigned& selection() { return selections[static_cast<unsigned>(page)]; }
const char* tr(const char* english, const char* danish) { return preferences.language ? english : danish; }
bool editing() { return page == Page::ratio || page == Page::lighter || page == Page::stronger ||
    page == Page::permission || page == Page::font || page == Page::language || page == Page::resetWifi || page == Page::logoutAll; }
bool listPage() { return page == Page::brew || page == Page::settings || page == Page::recipe || page == Page::firmware ||
    page == Page::wifi || page == Page::web || page == Page::display || page == Page::strength; }
unsigned itemCount() {
    switch (page) {
    case Page::brew: return 4; case Page::settings: return 7; case Page::recipe: return 3;
    case Page::firmware: return 2; case Page::wifi: return 7; case Page::web: return 4;
    case Page::display: return 1; case Page::strength: return 3; default: return 0;
    }
}
Page parent() { return returnTo[static_cast<unsigned>(page)]; }
void error(const char* message) { errorReturn = page; std::snprintf(errorText,sizeof(errorText),"%s",message); page = Page::error; }
bool save(const UiPreferences& value) {
    if (!value.valid()) return false;
    nvs_handle_t store;
    if (nvs_open("grind_ui",NVS_READWRITE,&store) != ESP_OK) return false;
    const bool success = nvs_set_blob(store,"menu",&value,sizeof(value)) == ESP_OK && nvs_commit(store) == ESP_OK;
    nvs_close(store);
    if (success) preferences = value;
    return success;
}
void enter(Page next) {
    returnTo[static_cast<unsigned>(next)] = page;
    page = next;
    if (page == Page::ratio) editValue = preferences.ratioTenths;
    if (page == Page::lighter) editValue = preferences.lighter;
    if (page == Page::stronger) editValue = preferences.stronger;
    if (page == Page::permission) editValue = allowUpdate ? 1 : 0;
    if (page == Page::language) editValue = preferences.language;
    if (page == Page::resetWifi || page == Page::logoutAll) editValue = 0;
    if (page == Page::font) {
        editValue = 0;
        for (unsigned i=0;i<3;++i) if (!std::strcmp(displayFontName(),fontNames[i])) editValue = i;
    }
}
void back() {
    if (page == Page::brew) { enter(Page::settings); return; }
    if (page == Page::error) { page=errorReturn; return; }
    if (page == Page::font) cancelDisplayPreview();
    if (page == Page::water || page == Page::beans) strength = 0;
    page=parent();
}
void turn(int delta) {
    if (listPage()) {
        selection() = static_cast<unsigned>((static_cast<int>(selection()) + delta + itemCount()) % itemCount());
    } else if (editing()) {
        int minimum=0, maximum=1, step=1;
        if (page == Page::ratio) { minimum=100; maximum=2000; step=5; }
        if (page == Page::lighter || page == Page::stronger) maximum=50;
        if (page == Page::font) maximum=2;
        editValue = std::max(minimum,std::min(maximum,editValue + delta*step));
        if (page == Page::font) configureDisplay(fontKeys[editValue],true);
    }
}
void click() {
    if (page == Page::error) { back(); return; }
    if (editing()) {
        bool success=true;
        UiPreferences next=preferences;
        if (page == Page::ratio) { next.ratioTenths=editValue; success=save(next); }
        if (page == Page::lighter) { next.lighter=editValue; success=save(next); }
        if (page == Page::stronger) { next.stronger=editValue; success=save(next); }
        if (page == Page::language) { next.language=editValue; success=save(next); }
        if (page == Page::permission) success=setUpdatePermission(editValue != 0);
        if (page == Page::font) success=configureDisplay(fontKeys[editValue],false);
        if (page == Page::resetWifi && editValue) success=queueNetworkReset();
        if (page == Page::logoutAll && editValue) success=signOutAllBrowsers();
        if (success) page=parent(); else error(tr("Save failed / busy","Kan ikke gemme"));
        return;
    }
    const unsigned selected=selection();
    switch(page) {
    case Page::brew:
        if (selected<2 && updating) { error(tr("Update check running","Opdatering i gang")); break; }
        if (selected==0) enter(Page::water);
        if (selected==1) enter(Page::beans);
        if (selected==2) enter(Page::ratio);
        if (selected==3) enter(Page::strength);
        break;
    case Page::settings: {
        constexpr Page pages[]={Page::recipe,Page::firmware,Page::wifi,Page::web,Page::display,Page::language,Page::versions};
        enter(pages[selected]); break;
    }
    case Page::recipe: { constexpr Page pages[]={Page::ratio,Page::lighter,Page::stronger}; enter(pages[selected]); break; }
    case Page::firmware: enter(selected ? Page::versions : Page::permission); break;
    case Page::wifi:
        if (selected==0) enter(Page::s3);
        if (selected==1) enter(Page::c3);
        if (selected==2) { openSetupHotspot(); enter(Page::hotspot); }
        if (selected==3) enter(Page::hotspot);
        if (selected==4) enter(Page::setupQr);
        if (selected==5) enter(Page::setupAccess);
        if (selected==6) enter(Page::resetWifi);
        break;
    case Page::web:
        if (selected==0) { if (networkConnected()) enter(Page::normalQr); else error(tr("Connect Wi-Fi first","Tilslut Wi-Fi")); }
        if (selected==1) enter(Page::normalAccess);
        if (selected==2) enter(Page::certificate);
        if (selected==3) enter(Page::logoutAll);
        break;
    case Page::display: enter(Page::font); break;
    case Page::strength: strength=static_cast<int>(selected)-1; page=parent(); break;
    default: break;
    }
}
void encoderInterrupt(void*) {
    const EncoderEdge edge{static_cast<uint32_t>(esp_timer_get_time()),
        static_cast<uint8_t>((gpio_get_level(GPIO_NUM_10)<<1)|gpio_get_level(GPIO_NUM_11))};
    // Chattering contacts can trigger many interrupts with the same sampled AB
    // state. Do not let duplicates crowd genuine transitions out of the queue.
    if (edge.state==lastEncoderState) return;
    lastEncoderState=edge.state;
    BaseType_t wake=pdFALSE;
    if (xQueueSendFromISR(encoderEvents,&edge,&wake)!=pdTRUE) ++edgeDropped;
    if (wake) portYIELD_FROM_ISR();
}
void inputTask(void*) {
    while(true) {
        const bool enabled=!updateScreenActive();
        EncoderEdge edge;
        while(xQueueReceive(encoderEvents,&edge,0)==pdTRUE) {
            recordEncoder(edge.micros,edge.state,0);
            const int delta=encoder.sample(edge.state,edge.micros);
            if(delta)recordEncoder(edge.micros,4,delta);
            if(enabled && delta) { UiEvent event; event.turn=delta; xQueueSend(uiEvents,&event,0); }
        }
        const int delta=encoder.settle(static_cast<uint32_t>(esp_timer_get_time()));
        if(delta)recordEncoder(static_cast<uint32_t>(esp_timer_get_time()),4,delta);
        if(enabled && delta) { UiEvent event; event.turn=delta; xQueueSend(uiEvents,&event,0); }
        const Push push=button.sample(gpio_get_level(GPIO_NUM_12)==0,esp_timer_get_time()/1000,enabled);
        if(push!=Push::none) { UiEvent event; event.push=push; xQueueSend(uiEvents,&event,0); }
        vTaskDelay(std::max<TickType_t>(1,pdMS_TO_TICKS(5)));
    }
}
void line(UiFrame& frame,unsigned row,const char* value) { std::snprintf(frame.lines[row],sizeof(frame.lines[row]),"%s",value); }
void item(char* output,size_t capacity,unsigned index) {
    const char* value="";
    switch(page) {
    case Page::brew:
        if(index==0)value=tr("Water first","Vand først");
        if(index==1)value=tr("Beans first","Bønner først");
        if(index==2) { std::snprintf(output,capacity,"%s %u%c%u g/L",tr("Recipe","Opskrift"),preferences.ratioTenths/10,preferences.language?'.':',',preferences.ratioTenths%10); return; }
        if(index==3)value=strength<0?tr("Strength: Lighter","Styrke: Mildere"):strength>0?tr("Strength: Stronger","Styrke: Stærkere"):tr("Strength: Normal","Styrke: Normal");
        break;
    case Page::settings: { const char* labels[]={tr("Recipe","Opskrift"),tr("Firmware","Firmware"),"Wi-Fi",tr("Web access","Webadgang"),tr("Display","Skærm"),tr("Language","Sprog"),tr("Device info","Enhedsinfo")}; value=labels[index]; break; }
    case Page::recipe: { const char* labels[]={tr("Base ratio","Grundopskrift"),tr("Lighter percent","Mildere procent"),tr("Stronger percent","Stærkere procent")}; value=labels[index]; break; }
    case Page::firmware: value=index?tr("Versions / status","Versioner / status"):tr("Allow update","Tillad opdatering"); break;
    case Page::wifi: { const char* labels[]={"GC-S3 status","GC-C3 status",tr("Open setup hotspot","Åbn Wi-Fi-setup"),tr("Hotspot details","Hotspotdetaljer"),tr("Setup page QR","Setup-side QR"),tr("Setup User / Pass","Setup User / Pass"),tr("Reset paired Wi-Fi","Nulstil parrets Wi-Fi")}; value=labels[index]; break; }
    case Page::web: { const char* labels[]={tr("Login QR","Login QR"),"User / Pass",tr("Certificate trust","Certifikat"),tr("Sign out browsers","Log browsere ud")}; value=labels[index]; break; }
    case Page::display: value=tr("Font","Skrifttype"); break;
    case Page::strength:
        if(index==0) { std::snprintf(output,capacity,"%s -%u%%",tr("Lighter","Mildere"),preferences.lighter); return; }
        if(index==1)value=tr("Normal 0%","Normal 0%");
        if(index==2) { std::snprintf(output,capacity,"%s +%u%%",tr("Stronger","Stærkere"),preferences.stronger); return; }
        break;
    default: break;
    }
    std::snprintf(output,capacity,"%s",value);
}
} // namespace

void startMenu() {
    if (!controller) return;
    nvs_handle_t store;
    if (nvs_open("grind_ui",NVS_READONLY,&store)==ESP_OK) {
        UiPreferences loaded; size_t size=sizeof(loaded);
        if(nvs_get_blob(store,"menu",&loaded,&size)==ESP_OK && size==sizeof(loaded) && loaded.valid()) preferences=loaded;
        nvs_close(store);
    }
    gpio_config_t input{};
    input.pin_bit_mask=(1ULL<<10)|(1ULL<<11)|(1ULL<<12);
    input.mode=GPIO_MODE_INPUT; input.pull_up_en=GPIO_PULLUP_ENABLE;
    if(gpio_config(&input)!=ESP_OK)return;
    encoderEvents=xQueueCreate(64,sizeof(EncoderEdge));
    uiEvents=xQueueCreate(32,sizeof(UiEvent));
    encoderTrace=xQueueCreate(512,sizeof(EncoderTrace));
    if(!encoderEvents || !uiEvents || !encoderTrace)return;
    lastEncoderState=(gpio_get_level(GPIO_NUM_10)<<1)|gpio_get_level(GPIO_NUM_11);
    encoder.begin(lastEncoderState,
        static_cast<uint32_t>(esp_timer_get_time()));
    const esp_err_t installed=gpio_install_isr_service(0);
    if(installed==ESP_OK || installed==ESP_ERR_INVALID_STATE) {
        gpio_set_intr_type(GPIO_NUM_10,GPIO_INTR_ANYEDGE); gpio_set_intr_type(GPIO_NUM_11,GPIO_INTR_ANYEDGE);
        gpio_isr_handler_add(GPIO_NUM_10,encoderInterrupt,nullptr); gpio_isr_handler_add(GPIO_NUM_11,encoderInterrupt,nullptr);
    }
    xTaskCreate(inputTask,"encoder",3072,nullptr,4,nullptr);
}
void traceEncoder() {
    if (!controller || !encoderTrace) return;
    traceDropped=0; edgeDropped=0;
    traceUntil=esp_timer_get_time()+30000000;
    ESP_LOGI("encoder","TRACE_BEGIN duration=30s ab=%d push=%d",(gpio_get_level(GPIO_NUM_10)<<1)|gpio_get_level(GPIO_NUM_11),gpio_get_level(GPIO_NUM_12));
}
void serviceMenu() {
    if(!controller || !uiEvents)return;
    EncoderTrace record;
    for(unsigned count=0;count<64 && xQueueReceive(encoderTrace,&record,0)==pdTRUE;++count)
        ESP_LOGI("encoder","TRACE us=%lu ab=%u move=%d",static_cast<unsigned long>(record.micros),record.state,record.movement);
    if(traceUntil.load() && esp_timer_get_time()>=traceUntil.load()) {
        traceUntil=0;
        ESP_LOGI("encoder","TRACE_END dropped=%u edges_dropped=%u",traceDropped.load(),edgeDropped.load());
    }
    UiEvent event;
    while(xQueueReceive(uiEvents,&event,0)==pdTRUE) {
        if(updateScreenActive())continue;
        if(event.turn)turn(event.turn);
        if(event.push==Push::hold)back();
        if(event.push==Push::click)click();
    }
    uiBusy=editing() || page==Page::water || page==Page::beans;
    screenName=page==Page::brew?"brew":page==Page::settings?"settings":editing()?"editing":page==Page::water||page==Page::beans?"weighing":"details";
    currentSelection=selection();
}
bool uiAllowsUpdate() { return !controller || !uiBusy.load(); }
const char* menuScreenName() { return screenName; }
unsigned menuSelection() { return currentSelection; }

void menuFrame(UiFrame& frame) {
    frame=UiFrame{};
    if(listPage()) {
        const char* title=page==Page::brew?tr("Brew","Bryg"):page==Page::settings?tr("Settings","Indstillinger"):
            page==Page::recipe?tr("Recipe","Opskrift"):page==Page::firmware?"Firmware":page==Page::wifi?"Wi-Fi":
            page==Page::web?tr("Web access","Webadgang"):page==Page::display?tr("Display","Skærm"):tr("Strength","Styrke");
        std::snprintf(frame.lines[0],96,"%s %u/%u",title,selection()+1,itemCount());
        const unsigned first=selection()<3?0:selection()-2;
        for(unsigned row=1;row<=3 && first+row-1<itemCount();++row) {
            char label[80]; const unsigned index=first+row-1; item(label,sizeof(label),index);
            std::snprintf(frame.lines[row],96,"%c %s",index==selection()?'>':' ',label);
        }
        line(frame,4,page==Page::brew?tr("Hold 2s: Settings","Hold 2s: Indstil."):tr("Hold: Back","Hold: Tilbage")); return;
    }
    if(editing()) {
        const char* title=page==Page::ratio?tr("Base ratio","Grundopskrift"):page==Page::lighter?tr("Lighter","Mildere"):
            page==Page::stronger?tr("Stronger","Stærkere"):page==Page::permission?tr("Allow update","Tillad opdatering"):
            page==Page::font?tr("Font","Skrifttype"):page==Page::language?tr("Language","Sprog"):page==Page::logoutAll?tr("Sign out all?","Log alle ud?"):tr("Reset paired Wi-Fi?","Nulstil Wi-Fi?");
        line(frame,0,title);
        if(page==Page::ratio)std::snprintf(frame.lines[1],96,"%d%c%d g/L",editValue/10,preferences.language?'.':',',editValue%10);
        else if(page==Page::lighter || page==Page::stronger)std::snprintf(frame.lines[1],96,"%d%%",editValue);
        else line(frame,1,page==Page::font?fontNames[editValue]:page==Page::language?(editValue?"English":"Dansk"):
                  editValue?tr("Yes","Ja"):tr("No","Nej"));
        line(frame,2,tr("Turn to adjust","Drej for at ændre")); line(frame,3,tr("Press to save","Tryk for at gemme"));
        line(frame,4,tr("Hold: Cancel","Hold: Annuller")); return;
    }
    if(page==Page::water || page==Page::beans) {
        line(frame,0,page==Page::water?tr("Water first","Vand først"):tr("Beans first","Bønner først"));
        line(frame,1,tr("Water: -- g","Vand: -- g")); line(frame,2,tr("Coffee: -- g","Kaffe: -- g"));
        line(frame,3,tr("Scale not connected","Vægt ikke tilsluttet")); line(frame,4,tr("Hold: Back","Hold: Tilbage")); return;
    }
    if(page==Page::error) { line(frame,0,tr("Unable to continue","Kan ikke fortsætte")); line(frame,2,errorText); line(frame,4,tr("Hold: Back","Hold: Tilbage")); return; }
    if(page==Page::s3)frame.view=UiView::networkS3;
    if(page==Page::c3)frame.view=UiView::networkC3;
    if(page==Page::normalQr)frame.view=UiView::qrNormal;
    if(page==Page::setupQr)frame.view=UiView::qrSetup;
    if(page==Page::normalAccess)frame.view=UiView::accessNormal;
    if(page==Page::setupAccess)frame.view=UiView::accessSetup;
    if(page==Page::hotspot)frame.view=UiView::hotspot;
    if(page==Page::versions)frame.view=UiView::versions;
    if(page==Page::certificate)frame.view=UiView::certificate;
}
} // namespace grind
