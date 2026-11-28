#include "updater.h"
#include "json.hpp"
#include <shellapi.h>
#include <cstdio>
#include <fstream>
#include <stdexcept>

namespace fs=std::filesystem;
static int failures=0;
static void Check(bool condition,const char* text){std::printf("%s %s\n",condition?"PASS":"FAIL",text);if(!condition)++failures;}
static std::string Utf8(const std::wstring& text){int n=WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),nullptr,0,nullptr,nullptr);std::string out(size_t(n),'\0');WideCharToMultiByte(CP_UTF8,0,text.data(),int(text.size()),out.data(),n,nullptr,nullptr);return out;}
static void Text(const fs::path& path,const std::string& text){std::ofstream(path,std::ios::binary)<<text;}
static std::string Read(const fs::path& path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
static void Fixture(const fs::path& root){
    nlohmann::json receipt={{"schema_version",1},{"app_id",cyupdate::kAppId},{"install_dir",Utf8(root.wstring())},{"paths",{{"config",Utf8((root.parent_path()/L"configuration").wstring())}}}};
    Text(root/L"_cyinstall/app-install.json",receipt.dump());
    Text(root/L"_cyinstall/cyinstaller.json",nlohmann::json{{"app",{{"id",cyupdate::kAppId}}}}.dump());
}
static void Scenario(const fs::path& root,const char* mode){Text(root/L"_cyinstall/scenario.txt",mode);}
int wmain(){
    auto bin=cyupdate::ModuleDirectory();
    auto root=bin/(L"updater-fixtures-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()))/L"café & 日本";
    try {
        fs::create_directories(root);
        Check(cyupdate::Inspect(root).mode==cyupdate::Mode::Unmanaged,"portable copy requires setup; no fallback updater");
        Check(cyupdate::Inspect(root,true).mode==cyupdate::Mode::Development,"development updates explicitly disabled");
        fs::create_directories(root/L"_cyinstall");
        Check(cyupdate::Inspect(root).mode==cyupdate::Mode::NeedsRepair,"partial engine is repair-needed, not managed");
        auto mock=bin/L"testplugins/cyimg_update_mock.exe";
        fs::copy_file(mock,root/L"_cyinstall/cyinstall.exe");fs::copy_file(mock,root/L"_cyinstall/cyinstall-ui.exe");
        Fixture(root);
        fs::remove(root/L"_cyinstall/cyinstall.exe");
        auto broken=cyupdate::Inspect(root);
        Check(broken.mode==cyupdate::Mode::NeedsRepair&&broken.config==root.parent_path()/L"configuration","damaged engine retains validated configuration path");
        fs::copy_file(mock,root/L"_cyinstall/cyinstall.exe");
        auto installation=cyupdate::Inspect(root);
        Check(installation.mode==cyupdate::Mode::Managed,"explicit root and matching identity recognized");
        Text(root/L"_cyinstall/portable.json", R"({"portable_format":1,"app_id":"mrmybal.cyimgview"})");
        Text(root/L"_cyinstall/app-install.json", R"({"schema_version":1,"app_id":"mrmybal.cyimgview","portable":true,"install_dir":".","paths":{"config":"UserData/config"}})");
        auto portable = cyupdate::Inspect(root);
        Check(portable.mode==cyupdate::Mode::Managed && portable.config==root/L"UserData/config","portable config is relative to this copy");
        Text(root/L"_cyinstall/app-install.json", R"({"schema_version":1,"app_id":"mrmybal.cyimgview","portable":true,"install_dir":".","paths":{"config":"../foreign"}})");
        Check(cyupdate::Inspect(root).mode==cyupdate::Mode::NeedsRepair,"foreign portable config rejected");
        Text(root/L"_cyinstall/app-install.json",R"({"schema_version":1,"app_id":"other.app"})");
        Check(cyupdate::Inspect(root).mode==cyupdate::Mode::NeedsRepair,"foreign installation rejected");
        Text(root/L"_cyinstall/app-install.json","{");
        Check(cyupdate::Inspect(root).mode==cyupdate::Mode::NeedsRepair,"damaged record rejected");
        Fixture(root);
        auto arguments=cyupdate::ParseLaunchArguments({L"--cy-updated-from",L"1.11.1",L"D:\\photos\\image 日本.png"});
        Check(arguments.valid&&arguments.updatedFrom==L"1.11.1"&&arguments.image==L"D:\\photos\\image 日本.png","updated-from is parsed independently from image path");
        Check(!cyupdate::ParseLaunchArguments({L"--cy-updated-from"}).valid,"missing update argument rejected");
        Check(cyupdate::ParseLaunchArguments({L"first.png",L"second.png"}).image==L"first.png","Explorer first-file behavior retained");
        for(const auto& value:std::vector<std::wstring>{L"",L"café & 日本",L"ends in \\",L"a\\\"b",L"plain"}){
            std::wstring line=L"app.exe "+cyupdate::QuoteArgument(value);int count=0;auto parsed=CommandLineToArgvW(line.c_str(),&count);
            Check(parsed&&count==2&&parsed[1]==value,"Windows argument quoting round trip");if(parsed)LocalFree(parsed);
        }
        Check(!cyupdate::ParseResult("",0).Ok(),"empty successful process is not up-to-date");
        Check(!cyupdate::ParseResult(R"({"v":1,"type":"result","code":5})",0).valid,"process and JSON status must agree");
        Scenario(root,"available");auto r=cyupdate::Run(installation,{L"check",L"--auto"});
        Check(r.Available()&&r.version==L"1.12.1","availability delegated to actual child process result");
        Check(Read(root/L"_cyinstall/arguments.txt")=="--json\n--no-elevate\ncheck\n--auto\n","automatic check arguments and no-elevate contract");
        r=cyupdate::Run(installation,{L"check"});
        Check(Read(root/L"_cyinstall/arguments.txt")=="--json\n--no-elevate\ncheck\n","manual check bypasses automatic interval");
        for(const auto* mode:{"malformed","mismatch","protocol"}){Scenario(root,mode);Check(!cyupdate::Run(installation,{L"check"}).valid,"invalid protocol response rejected");}
        Scenario(root,"error");r=cyupdate::Run(installation,{L"check"});Check(r.valid&&!r.Ok()&&r.code==5&&!r.message.empty(),"network failure is retained as an error");
        Scenario(root,"unicode");r=cyupdate::Run(installation,{L"check"});Check(r.message==L"café 日本 😀","escaped Unicode and surrogate pairs decoded");
        auto skipped=cyupdate::ParseResult(R"({"v":1,"type":"result","code":0,"status":"skipped","latest_version":"1.12.1"})",0);
        Check(skipped.Ok()&&skipped.status=="skipped"&&!skipped.Available(),"skipped release remains distinct from up-to-date");
        Scenario(root,"offline");r=cyupdate::Run(installation,{L"check"});Check(r.Ok()&&r.offline&&r.cached,"offline and cached indicators retained");
        Scenario(root,"ready");Check(cyupdate::Run(installation,{L"check"}).code==102,"downloaded status retained");
        Scenario(root,"rollback");Check(cyupdate::Run(installation,{L"startup"}).code==103,"rollback suggestion retained");
        Scenario(root,"large");Check(!cyupdate::Run(installation,{L"check"}).valid,"output is bounded");
        Scenario(root,"hang");auto began=GetTickCount64();r=cyupdate::Run(installation,{L"check"},{},100);
        Check(r.code==6&&GetTickCount64()-began<20000,"hung query terminates within deadline");
        std::stop_source stop;stop.request_stop();r=cyupdate::Run(installation,{L"check"},stop.get_token());Check(r.code==6,"query cancellation supported");
        Scenario(root,"available");cyupdate::Client client(root,false);
        HWND sink=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
        constexpr UINT message=WM_APP+42;
        Check(client.Begin(cyupdate::Operation::CheckManual,sink,message),"asynchronous request starts");
        Check(!client.Begin(cyupdate::Operation::CheckManual,sink,message),"overlapping request refused");
        MSG event{};bool received=false;began=GetTickCount64();
        while(GetTickCount64()-began<5000){if(PeekMessageW(&event,sink,message,message,PM_REMOVE)){received=true;break;}Sleep(5);}
        Check(received,"worker posts completion without blocking UI");
        if(received){std::unique_ptr<cyupdate::Result> result(reinterpret_cast<cyupdate::Result*>(event.lParam));Check(result->Available(),"asynchronous availability result");}
        client.Finish();
        std::wstring error;
        Check(client.OpenWindow(false,L"D:\\photos\\café & 日本.png",error,L"fr"),"installed UI starts with explicit process id");
        Check(client.WindowRunning(),"opening update UI keeps caller running");
        began=GetTickCount64();while(GetTickCount64()-began<10000&&Read(root/L"_cyinstall/arguments.txt").find("--wait-pid")==std::string::npos)Sleep(5);
        auto sent=Read(root/L"_cyinstall/arguments.txt");
        Check(sent.find("--wait-pid\n"+std::to_string(GetCurrentProcessId()))!=std::string::npos&&sent.find("--relaunch-args")!=std::string::npos,"real caller PID and relaunch image passed to engine");
        Check(sent.find("--lang\nfr\n")!=std::string::npos,"French updater language passed explicitly");
        Text(root/L"_cyinstall/exit-ui","");began=GetTickCount64();while(client.WindowRunning()&&GetTickCount64()-began<2000)Sleep(5);
        client.Stop();DestroyWindow(sink);
        HICON icon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101));Check(icon!=nullptr,"native CyImg document icon remains embedded");
        auto fixture=fs::weakly_canonical(root.parent_path());
        if(fixture.parent_path()!=fs::weakly_canonical(bin)||fixture.filename().wstring().find(L"updater-fixtures-")!=0)
            throw std::runtime_error("unsafe fixture cleanup path");
        fs::remove_all(fixture);
    }catch(const std::exception& error){std::printf("FAIL %s\n",error.what());++failures;}
    std::printf("%d updater failure(s)\n",failures);return failures?1:0;
}
