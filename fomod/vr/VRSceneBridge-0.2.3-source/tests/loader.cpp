#include <Windows.h>
#include <cstdint>
#include <iostream>
#include <string_view>
struct Interface {
    std::uint32_t skseVersion=0x020000C0;
    std::uint32_t runtimeVersion=0;
    std::uint32_t editorVersion=0;
    std::uint32_t isEditor=0;
    void* queryInterface=nullptr;
    void* getPluginHandle=nullptr;
    void* getReleaseIndex=nullptr;
    void* getPluginInfo=nullptr;
};
struct Info {std::uint32_t infoVersion=0;const char* name=nullptr;std::uint32_t version=0;};
using Query=bool(*)(const Interface*,Info*);
int main(int argc,char** argv) {
    if(argc!=3)return 1;
    auto dll=LoadLibraryA(argv[1]);
    if(!dll){std::cerr<<"LoadLibrary failed: "<<GetLastError()<<'\n';return 2;}
    auto query=reinterpret_cast<Query>(GetProcAddress(dll,"SKSEPlugin_Query"));
    if(!query)return 3;
    const bool ng=std::string_view(argv[2])=="ng";
    struct Case {std::uint32_t version;bool editor;bool accepted;};
    const Case cases[]={
        {0x010400F1,false,true}, // actual user's SKSEVR runtime, not PE file-version .0
        {0x010400F0,false,true},
        {0x010400F2,false,false},
        {0x010400E1,false,false},
        {0x010400F1,true,false},
        {0x01050610,false,ng}, // SE 1.5.97
        {0x01064920,false,ng}, // AE 1.6.1170
        {0x01064920,true,false},
        {0x01070680,false,false} // 1.7.104 explicitly unsupported
    };
    for(auto c:cases) {
        Interface host;host.runtimeVersion=c.version;host.isEditor=c.editor;
        Info info;const bool accepted=query(&host,&info);
        std::cout<<"runtime="<<std::hex<<c.version<<" editor="<<c.editor<<" accepted="<<accepted<<'\n';
        if(accepted!=c.accepted || info.infoVersion!=1 || !info.name || !info.version)return 4;
    }
    FreeLibrary(dll);
}
