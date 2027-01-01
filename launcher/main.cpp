// LoM launcher: settings (LoM.ini), asset extraction, controller mapping, play
#include <SDL.h>
#include <SDL_opengl.h>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl2.h"
#include "imgui_stdlib.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#ifdef _WIN32
#include <windows.h>
#define EXE ".exe"
#define CODE "LoM_code.dll"
#else
#include <sys/wait.h>
#include <unistd.h>
#define EXE ""
#define CODE "LoM_code.so"
#endif
namespace fs = std::filesystem;
static fs::path root;
static std::vector<std::string> ini;
static std::string s8(const fs::path& p){ return p.u8string(); }

static std::string get(const std::string& k, const char* def){
  for(auto& l: ini) if(l.rfind(k+"=",0)==0) return l.substr(k.size()+1);
  return def; }
static void set(const std::string& k, const std::string& v){
  for(auto& l: ini) if(l.rfind(k+"=",0)==0){ l=k+"="+v; return; }
  ini.push_back(k+"="+v); }
static void load(){ std::ifstream f(root/"LoM.ini"); std::string l; while(std::getline(f,l)){ if(!l.empty()&&l.back()=='\r') l.pop_back(); ini.push_back(l); } }
static void save(){ std::ofstream f(root/"LoM.ini"); for(auto& l: ini) f<<l<<'\n'; }

static void check(const char* label,const char* k,const char* def){ bool b=get(k,def)!="0"; if(ImGui::Checkbox(label,&b)) set(k,b?"1":"0"); }
static void combo(const char* label,const char* k,const char* def,std::vector<const char*> names,std::vector<const char*> vals){
  std::string cur=get(k,def); const char* shown=cur.c_str();
  for(size_t i=0;i<vals.size();i++) if(cur==vals[i]) shown=names[i];
  if(ImGui::BeginCombo(label,shown)){ for(size_t i=0;i<vals.size();i++) if(ImGui::Selectable(names[i],cur==vals[i])) set(k,vals[i]); ImGui::EndCombo(); } }

static bool hasData(const fs::path& d){ std::error_code e; return fs::exists(d/"exefs"/"main",e)&&fs::exists(d/"exefs"/"main.npdm",e)&&fs::is_directory(d/"romfs",e); }

static int run(const std::vector<fs::path>& a){
#ifdef _WIN32
  std::wstring c; for(auto& x:a) c+=L"\""+x.wstring()+L"\" ";
  STARTUPINFOW si{}; si.cb=sizeof si; PROCESS_INFORMATION pi{};
  if(!CreateProcessW(a[0].c_str(),&c[0],0,0,FALSE,CREATE_NO_WINDOW,0,root.c_str(),&si,&pi)) return -1;
  DWORD r=1; WaitForSingleObject(pi.hProcess,INFINITE); GetExitCodeProcess(pi.hProcess,&r); CloseHandle(pi.hProcess); CloseHandle(pi.hThread); return (int)r;
#else
  std::vector<std::string> s; for(auto& x:a) s.push_back(x.string());
  std::vector<char*> v; for(auto& x:s) v.push_back(&x[0]); v.push_back(nullptr);
  pid_t p=fork(); if(p==0){ execv(v[0],v.data()); _exit(127); }
  int st=0; if(p<0||waitpid(p,&st,0)<0) return -1; return WIFEXITED(st)?WEXITSTATUS(st):-1;
#endif
}

static std::atomic<int> job{0};   // 0 idle, 1 running, 2 done, 3 failed
static std::mutex mx; static std::string logText,stepName="Idle"; static float progress=0;
static std::string quote(const std::string& s){
#ifdef _WIN32
  return "\""+s+"\"";
#else
  std::string q="'"; for(char c:s) q+=c=='\''?std::string("'\\''"):std::string(1,c); return q+"'";
#endif
}
static FILE* openCmd(std::string c){
  c+=" 2>&1";
#ifdef _WIN32
  return _wpopen(fs::u8path("\""+c+"\"").c_str(),L"r");
#else
  return popen(c.c_str(),"r");
#endif
}
static int closeCmd(FILE* f){
#ifdef _WIN32
  return _pclose(f);
#else
  return pclose(f);
#endif
}
static std::string findPython(){
  for(const char* p: {"python3","python","py -3"}){ FILE* f=openCmd(std::string(p)+" -c \"print(3//1)\""); if(!f) continue;
    char b[16]={0}; bool ok=fgets(b,sizeof b,f)&&b[0]=='3'; if(closeCmd(f)==0&&ok) return p; }
  return ""; }
static void pipeline(std::string args){
  std::string py=findPython(); int rc=-1;
  if(py.empty()){ std::lock_guard<std::mutex> l(mx); logText+="Python 3 not found. Install it and add it to PATH.\n"; }
  else if(FILE* f=openCmd(py+" -u "+quote(s8(root/"tools"/"pipeline.py"))+args)){
    char b[2048]; int i=0,n=1;
    while(fgets(b,sizeof b,f)){ std::lock_guard<std::mutex> l(mx); float p; int used=0;
      if(sscanf(b,"@STEP %d %d %n",&i,&n,&used)==2){ stepName=std::to_string(i+1)+"/"+std::to_string(n)+" "+(b+used); progress=(float)i/n; }
      else if(sscanf(b,"@PROGRESS %f",&p)==1) progress=(i+p)/n;
      else { logText+=b; if(logText.size()>20000) logText.erase(0,logText.size()-15000); } }
    rc=closeCmd(f); }
  if(rc==0){ std::lock_guard<std::mutex> l(mx); progress=1; }
  job=rc==0?2:3; }

static const char* BTN[]={"A","B","X","Y","L3","R3","L","R","+","-","D-Left","D-Up","D-Right","D-Down"};
static const char* PADDEF="1,0,3,2,7,8,9,10,6,4,13,11,14,12";

int main(int, char**){
  if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)) return 1;
  SDL_SetHint("SDL_GAMECONTROLLER_USE_BUTTON_LABELS","0");
  char* base=SDL_GetBasePath(); root=fs::u8path(base?base:"./"); SDL_free(base); load();
  SDL_Window* w=SDL_CreateWindow("Legend of Mana - Launcher",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,960,600,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE);
  SDL_GLContext gl=w?SDL_GL_CreateContext(w):nullptr;
  if(!gl){ SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"LoM Launcher",SDL_GetError(),nullptr); return 1; }
  SDL_GL_SetSwapInterval(1);
  ImGui::CreateContext(); ImGui::GetIO().IniFilename=nullptr;
  ImGui_ImplSDL2_InitForOpenGL(w,gl); ImGui_ImplOpenGL3_Init();
  GLuint bg=0; { std::ifstream f(root/"assets"/"launcher"/"background.png",std::ios::binary);
    std::string b((std::istreambuf_iterator<char>(f)),{}); int x,y,n; unsigned char* px=stbi_load_from_memory((const unsigned char*)b.data(),(int)b.size(),&x,&y,&n,4);
    if(px){ glGenTextures(1,&bg); glBindTexture(GL_TEXTURE_2D,bg); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR); glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,x,y,0,GL_RGBA,GL_UNSIGNED_BYTE,px); stbi_image_free(px); } }
  std::string nsp,keys=s8(root/"prod.keys"); bool recomp=false; std::thread worker; SDL_GameController* pad=nullptr;
  int binding=-1,forceTab=-1; bool quit=false,play=false,ready=hasData(root/"data");
  if(!ready) forceTab=0;
  std::vector<int> map; auto readMap=[&]{ map.clear(); std::string m=get("pad_map",PADDEF)+","; for(size_t p=0,q;(q=m.find(',',p))!=std::string::npos;p=q+1) map.push_back(atoi(m.substr(p,q-p).c_str())); map.resize(14,-1); }; readMap();
  auto writeMap=[&]{ std::string m; for(int i=0;i<14;i++) m+=(i?",":"")+std::to_string(map[i]); set("pad_map",m); };
  while(!quit){
    SDL_Event ev; while(SDL_PollEvent(&ev)){ ImGui_ImplSDL2_ProcessEvent(&ev);
      if(ev.type==SDL_QUIT && job!=1) quit=true;
      if(ev.type==SDL_DROPFILE){ std::string p=ev.drop.file; std::string x=fs::u8path(p).extension().string(); if(x==".nsp"||x==".NSP") nsp=p; else if(x==".keys") keys=p; SDL_free(ev.drop.file); }
      if(ev.type==SDL_CONTROLLERBUTTONDOWN && binding>=0){ map[binding]=ev.cbutton.button; writeMap(); binding=-1; } }
    if(!pad||!SDL_GameControllerGetAttached(pad)){ if(pad) SDL_GameControllerClose(pad); pad=nullptr; for(int i=0;i<SDL_NumJoysticks()&&!pad;i++) if(SDL_IsGameController(i)) pad=SDL_GameControllerOpen(i); }
    if(job>1){ worker.join(); { std::lock_guard<std::mutex> l(mx); stepName=job==2?"Finished":"Failed (see log)"; } if(job==2){ nsp.clear(); recomp=false; } job=0; ready=hasData(root/"data"); }
    ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplSDL2_NewFrame(); ImGui::NewFrame();
    ImVec2 sz=ImGui::GetIO().DisplaySize;
    if(bg) ImGui::GetBackgroundDrawList()->AddImage((ImTextureID)(intptr_t)bg,ImVec2(0,0),sz);
    ImGui::SetNextWindowPos(ImVec2(sz.x*.1f,sz.y*.1f)); ImGui::SetNextWindowSize(ImVec2(sz.x*.8f,sz.y*.8f)); ImGui::SetNextWindowBgAlpha(.85f);
    ImGui::Begin("##main",nullptr,ImGuiWindowFlags_NoDecoration);
    ImGui::BeginChild("body",ImVec2(0,-48));
    if(ImGui::BeginTabBar("tabs")){
      if(ImGui::BeginTabItem("Game",nullptr,forceTab==0?ImGuiTabItemFlags_SetSelected:0)){
        ImGui::TextColored(ready?ImVec4(0,1,0,1):ImVec4(1,.5f,0,1),ready?"Game data found in ./data":"./data is missing or incomplete: choose your NSP below and press BUILD GAME.");
        ImGui::TextWrapped("Type a path, or drag and drop the .nsp and prod.keys onto this window. Leave NSP empty to rebuild from ./data.");
        ImGui::BeginDisabled(job==1);
        ImGui::InputText("NSP file",&nsp); ImGui::InputText("prod.keys",&keys);
        ImGui::Checkbox("Recompile (replaces ./src)",&recomp);
        auto start=[&](bool checkOnly){ std::string a;
          if(!nsp.empty()) a+=" --nsp "+quote(nsp)+" --keys "+quote(keys);
          if(recomp) a+=" --recompile";
          if(checkOnly) a+=" --check";
          { std::lock_guard<std::mutex> l(mx); logText.clear(); stepName=checkOnly?"Checking":"Starting"; progress=0; }
          job=1; worker=std::thread(pipeline,a); };
        if(ImGui::Button("BUILD GAME")) start(false);
        ImGui::SameLine(); if(ImGui::Button("Check requirements")) start(true);
        ImGui::EndDisabled();
        { std::lock_guard<std::mutex> l(mx);
          ImGui::ProgressBar(progress,ImVec2(-1,0),stepName.c_str());
          ImGui::BeginChild("log",ImVec2(0,140),true); ImGui::TextUnformatted(logText.c_str()); if(job==1) ImGui::SetScrollHereY(1); ImGui::EndChild(); }
        ImGui::Separator();
        combo("Language","language","1",{"Japanese","English","French","German","Italian","Spanish","Chinese","Korean"},{"0","1","2","3","4","5","6","7"});
        std::string name=get("keyboard_text","Player"); if(ImGui::InputText("Default name",&name)) set("keyboard_text",name);
        ImGui::EndTabItem(); }
      if(ImGui::BeginTabItem("Graphics")){
        check("Docked (TV) mode","docked","0"); check("Fullscreen","fullscreen","1");
        combo("Resolution","resolution","1",{"0.5x","0.75x","1x","2x"},{"0.5","0.75","1","2"});
        check("Dynamic resolution","dynamic_resolution","0");
        combo("Dynamic minimum","dynamic_resolution_min","0.6",{"0.5","0.6","0.75"},{"0.5","0.6","0.75"});
        check("Game's own dynamic resolution","game_dynamic_resolution","0"); check("Shadows","shadows","1");
        ImGui::EndTabItem(); }
      if(ImGui::BeginTabItem("Performance")){
        combo("FPS limit","fps_limit","1",{"60","30","Unlimited"},{"1","30","0"});
        combo("FPS target","fps_target","60",{"60","30","20","120 (frame gen)"},{"60","30","20","120"});
        check("Force vsync","forced_vsync","0"); check("Shader thread","shader_thread","1"); check("Low priority shader compiler","low_priority_shader_compiler","1");
        combo("Game memory","memory_gb","6",{"Auto","4 GB","6 GB","8 GB"},{"0","4","6","8"});
        combo("Exclusive driver","driver_exclusive","auto",{"Auto","On","Off"},{"auto","1","0"});
        ImGui::EndTabItem(); }
      if(ImGui::BeginTabItem("Audio")){ check("Smooth slowdown when the PC can't keep up","audio_slowdown","1"); ImGui::EndTabItem(); }
      if(ImGui::BeginTabItem("Controls")){
        ImGui::Text("Controller: %s",pad?SDL_GameControllerName(pad):"none");
        ImGui::TextUnformatted("Click a button, then press the controller button to use for it.");
        for(int i=0;i<14;i++){ const char* cur=SDL_GameControllerGetStringForButton((SDL_GameControllerButton)map[i]);
          std::string t=std::string(BTN[i])+": "+(binding==i?"press...":cur?cur:"-")+"##"+std::to_string(i);
          if(ImGui::Button(t.c_str(),ImVec2(200,0))) binding=i; if(i%2==0) ImGui::SameLine(); }
        if(ImGui::Button("Reset mapping")){ set("pad_map",PADDEF); readMap(); binding=-1; }
        int dz=atoi(get("pad_deadzone","7000").c_str()); if(ImGui::SliderInt("Stick dead zone",&dz,0,20000)) set("pad_deadzone",std::to_string(dz));
        ImGui::EndTabItem(); }
      ImGui::EndTabBar(); }
    forceTab=-1; ImGui::EndChild();
    bool built=fs::exists(root/"LoM" EXE)&&fs::exists(root/CODE);
    if(!built) ImGui::TextUnformatted("Not built yet: press BUILD GAME on the Game tab.");
    else if(!ready){ if(ImGui::Button("Game data missing: go to Game tab")) forceTab=0; }
    ImGui::BeginDisabled(!ready||!built||job==1);
    if(ImGui::Button("PLAY",ImVec2(160,32))){ ready=hasData(root/"data"); if(ready){ play=true; quit=true; } else forceTab=0; }
    ImGui::EndDisabled(); ImGui::End(); ImGui::Render();
    glViewport(0,0,(int)sz.x,(int)sz.y); glClearColor(.05f,.08f,.07f,1); glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData()); SDL_GL_SwapWindow(w);
  }
  save(); SDL_DestroyWindow(w); SDL_Quit();
  if(play) return run({root/"LoM" EXE});
  return 0;
}
