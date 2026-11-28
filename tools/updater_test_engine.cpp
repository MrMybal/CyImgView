// Synthetic process-protocol fixture, never distributed.
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

static std::string Utf8(const std::wstring& text) {
    int length=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);
    std::string result(size_t(length),'\0');
    WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),result.data(),length,nullptr,nullptr);
    return result;
}
int wmain(int argc,wchar_t** argv) {
    wchar_t executable[32768];GetModuleFileNameW(nullptr,executable,ARRAYSIZE(executable));
    auto directory=std::filesystem::path(executable).parent_path();
    std::ofstream args(directory/L"arguments.txt",std::ios::binary);
    for(int i=1;i<argc;++i)args<<Utf8(argv[i])<<'\n';
    args.close();
    std::ofstream(directory/L"process-id.txt")<<GetCurrentProcessId();
    if(argc>1 && std::wstring(argv[1])!=L"--json") {
        for(int i=0;i<500 && !std::filesystem::exists(directory/L"exit-ui");++i)Sleep(10);
        return 0;
    }
    std::string mode;std::ifstream(directory/L"scenario.txt")>>mode;
    if(mode=="hang"){Sleep(30000);return 0;}
    if(mode=="large"){for(int i=0;i<6000;++i)std::cout<<std::string(1024,'x')<<'\n';return 0;}
    if(mode=="malformed"){std::cout<<"not a result\n";return 0;}
    if(mode=="mismatch"){std::cout<<R"({"v":1,"type":"result","code":0})"<<'\n';return 5;}
    if(mode=="protocol"){std::cout<<R"({"v":2,"type":"result","code":0})"<<'\n';return 0;}
    if(mode=="unicode"){std::cout<<R"({"v":1,"type":"result","code":5,"message":"caf\u00e9 \u65e5\u672c \ud83d\ude00"})"<<'\n';return 5;}
    if(mode=="error"){std::cout<<R"({"v":1,"type":"result","code":5,"message":"network unavailable"})"<<'\n';return 5;}
    if(mode=="rollback"){std::cout<<R"({"v":1,"type":"result","code":103,"status":"rollback_suggested"})"<<'\n';return 103;}
    if(mode=="available"){std::cout<<R"({"v":1,"type":"step","step":"resolve"})"<<'\n'<<R"({"v":1,"type":"result","code":100,"latest_version":"1.12.1","status":"update_available"})"<<'\n';return 100;}
    if(mode=="ready"){std::cout<<R"({"v":1,"type":"result","code":102,"latest_version":"1.12.1"})"<<'\n';return 102;}
    if(mode=="offline"){std::cout<<R"({"v":1,"type":"result","code":0,"offline":true,"cached":true})"<<'\n';return 0;}
    std::cout<<R"({"v":1,"type":"result","code":0,"status":"ok","value":false})"<<'\n';return 0;
}
