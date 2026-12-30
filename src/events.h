#include "vise.h"
#include "padbus.h"
static PadBus padEvents;
static std::atomic<const vise_host_api_v1*> hostUI{nullptr};
static vise_handle_t eventHandle{};
static void VISE_CALL onPad(void*,vise_str_view_t,vise_str_view_t msg){
    padEvents.put(msg.data,msg.len,GetTickCount64());
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info){
    if(!host||!info||host->abi_major!=1||host->abi_minor<3||
       host->size<offsetof(vise_host_api_v1,unsubscribe_event)+sizeof(host->unsubscribe_event)||
       !host->subscribe_event)return VISE_ERR_ABI_MISMATCH;
    *info={sizeof(*info),1,3,{"QuickRadio",10},{"0.9.4",5},{"QuickRadio",10}};
    constexpr char name[]="quickradio.pad.v4";
    auto status=host->subscribe_event(host->ctx,{name,sizeof(name)-1},onPad,nullptr,&eventHandle);
    if(status==VISE_OK)hostUI.store(host);
    return status;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host){
    hostUI.store(nullptr);
    if(vise_handle_valid(eventHandle)&&host->unsubscribe_event)host->unsubscribe_event(host->ctx,eventHandle);
    eventHandle={};
}













