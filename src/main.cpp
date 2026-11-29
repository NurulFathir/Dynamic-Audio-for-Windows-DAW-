#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#ifndef __IAudioMeterInformation_INTERFACE_DEFINED__
#define __IAudioMeterInformation_INTERFACE_DEFINED__
struct IAudioMeterInformation : public IUnknown {
 virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float*) = 0;
 virtual HRESULT STDMETHODCALLTYPE GetMeteringChannelCount(UINT*) = 0;
 virtual HRESULT STDMETHODCALLTYPE GetChannelsPeakValues(UINT32,float*) = 0;
 virtual HRESULT STDMETHODCALLTYPE QueryHardwareSupport(DWORD*) = 0;
};
#ifdef __MINGW32__
__CRT_UUID_DECL(IAudioMeterInformation,0xc02216f6,0x8c67,0x4b5b,0x9d,0x00,0xd0,0x08,0xe7,0x3e,0x00,0x64)
#endif
#endif
#include <wrl/client.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <thread>
#include <mutex>
#include <set>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <algorithm>
#include <cwctype>
#include <atomic>
using Microsoft::WRL::ComPtr;
using Clock=std::chrono::steady_clock;
std::atomic<bool> running{true};
BOOL WINAPI stop(DWORD type){ if(type==CTRL_C_EVENT || type==CTRL_BREAK_EVENT){running=false;return TRUE;} return FALSE; }
std::wstring lower(std::wstring s){for(auto& c:s)c=static_cast<wchar_t>(std::towlower(c));return s;}
std::wstring processName(DWORD pid){
 HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid); if(!h)return L"";
 wchar_t buf[32768]; DWORD n=32768; BOOL ok=QueryFullProcessImageNameW(h,0,buf,&n); CloseHandle(h);
 if(!ok)return L""; std::wstring s(buf,n); return lower(s.substr(s.find_last_of(L"\\/")+1));
}
struct Session { ComPtr<IAudioSessionControl2> ctl; ComPtr<IAudioMeterInformation> meter; ComPtr<ISimpleAudioVolume> volume; std::wstring name; int rank; bool owned=false; bool active=false; Clock::time_point last=Clock::time_point::min(); };
const GUID context={0x7c813e21,0x412a,0x4a88,{0x92,0x43,0x71,0x1a,0x8b,0x13,0x22,0x17}};
void restore(Session& s){if(s.owned && SUCCEEDED(s.volume->SetMute(FALSE,&context)))s.owned=false;}
std::mutex configMutex;
std::vector<std::wstring> config;
std::atomic<bool> enabled{true};
std::atomic<bool> engineFailed{false};
int run(){
 std::vector<std::wstring> priorities;
 ComPtr<IMMDeviceEnumerator> devices; HRESULT hr=CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&devices)); if(FAILED(hr))return 1;
 ComPtr<IMMDevice> device; ComPtr<IAudioSessionManager2> manager;
 std::wstring endpoint; std::map<std::wstring,Session> sessions; auto next=Clock::now(); int previous=-2;
 while(running){auto now=Clock::now();
  std::vector<std::wstring> snapshot; {std::lock_guard<std::mutex> lock(configMutex);snapshot=config;}
  if(!enabled || snapshot.size()<2) snapshot.clear();
  if(snapshot!=priorities){
   priorities=std::move(snapshot);next=now;previous=-2;
   // Restore all previously suppressed sessions before recalculating ranks.
   for(auto& p:sessions){restore(p.second);p.second.last=Clock::time_point::min();}
   for(auto it=sessions.begin();it!=sessions.end();){auto pos=std::find(priorities.begin(),priorities.end(),it->second.name);
    if(pos==priorities.end()){it=sessions.erase(it);}else{it->second.rank=static_cast<int>(pos-priorities.begin());++it;}}
  }
  if(priorities.empty()){Sleep(50);continue;}
  if(now>=next){next=now+std::chrono::milliseconds(500);
   ComPtr<IMMDevice> current; LPWSTR raw=nullptr;
   if(SUCCEEDED(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&current)) && SUCCEEDED(current->GetId(&raw))){
    std::wstring id(raw); CoTaskMemFree(raw);
    if(id!=endpoint || !manager){for(auto& p:sessions)restore(p.second);sessions.clear();manager.Reset();device=current;endpoint=id;device->Activate(__uuidof(IAudioSessionManager2),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(manager.GetAddressOf()));}
   }else{for(auto& p:sessions)restore(p.second);sessions.clear();manager.Reset();endpoint.clear();}
   ComPtr<IAudioSessionEnumerator> list; int count=0;
   if(manager && SUCCEEDED(manager->GetSessionEnumerator(&list)) && SUCCEEDED(list->GetCount(&count))){
    for(int i=0;i<count;++i){ComPtr<IAudioSessionControl> base; ComPtr<IAudioSessionControl2> ctl; if(FAILED(list->GetSession(i,&base)) || FAILED(base.As(&ctl)))continue;
     LPWSTR sid=nullptr; if(FAILED(ctl->GetSessionInstanceIdentifier(&sid)))continue; std::wstring key(sid);CoTaskMemFree(sid);if(sessions.count(key))continue;
     DWORD pid=0;if(FAILED(ctl->GetProcessId(&pid)))continue;auto name=processName(pid);auto it=std::find(priorities.begin(),priorities.end(),name);if(it==priorities.end())continue;
     Session s; s.ctl=ctl;s.name=name;s.rank=static_cast<int>(it-priorities.begin());if(FAILED(ctl.As(&s.meter)) || FAILED(ctl.As(&s.volume)))continue;sessions.emplace(key,std::move(s));std::wcout<<L"Detected: "<<name<<L"\n";
    }
   }
  }
  int winner=-1;
  for(auto it=sessions.begin();it!=sessions.end();){auto& s=it->second;AudioSessionState state;BOOL muted=FALSE;float peak=0,level=0;
   if(FAILED(s.ctl->GetState(&state)) || state==AudioSessionStateExpired || FAILED(s.volume->GetMute(&muted)) || FAILED(s.volume->GetMasterVolume(&level)) || FAILED(s.meter->GetPeakValue(&peak))){restore(s);it=sessions.erase(it);continue;}
   // A muted-by-engine stream may not expose a useful meter. Only audible
   // candidates compete; a suppressed lower rank is released when winner ends.
   if(!s.owned && !muted && level>0 && state==AudioSessionStateActive && peak>=0.001f)s.last=now;
   s.active=!s.owned && !muted && level>0 && s.last!=Clock::time_point::min() && now-s.last<std::chrono::milliseconds(800);
   if(s.active && (winner<0 || s.rank<winner))winner=s.rank;
   ++it;
  }
  // When no audible winner remains, release all engine-owned mutes. This can
  // cause a brief overlap until the next sample resolves the next winner.
  for(auto& p:sessions){auto& s=p.second; if(winner>=0 && s.rank>winner){BOOL muted=FALSE;if(SUCCEEDED(s.volume->GetMute(&muted)) && !muted && SUCCEEDED(s.volume->SetMute(TRUE,&context)))s.owned=true;} }
  for(auto& p:sessions){auto& s=p.second;if(winner<0 || s.rank<=winner)restore(s);}
  if(winner!=previous){std::wcout<<L"Winner: "<<(winner<0?L"none":priorities[winner])<<L"\n";previous=winner;}
  Sleep(50);
 }
 for(auto& p:sessions)restore(p.second);return 0;
}

// GUI and engine run on separate threads; only the engine touches COM audio sessions.
constexpr UINT TRAY_MSG=WM_APP+1;
constexpr UINT TRAY_ID=1;
constexpr int ID_AVAILABLE=101,ID_PRIORITY=102,ID_ADD=103,ID_REMOVE=104,ID_UP=105,ID_DOWN=106,ID_ENABLE=107,ID_REFRESH=108,ID_EXIT=109,ID_OPEN=110,ID_GLASS=111;
HICON logo=nullptr; HFONT normalFont=nullptr,titleFont=nullptr; HBRUSH darkBrush=nullptr; bool glass=false;
constexpr COLORREF bg=RGB(17,20,24),panel=RGB(28,33,39),fg=RGB(235,239,244),green=RGB(40,225,139),mutedText=RGB(163,174,185);
std::map<std::wstring,HICON> appIcons;
std::map<std::wstring,std::wstring> appPaths;
void rounded(HDC dc,RECT r,COLORREF fill,COLORREF edge,int radius=14){HBRUSH b=CreateSolidBrush(fill); HPEN p=CreatePen(PS_SOLID,1,edge); auto ob=SelectObject(dc,b);auto op=SelectObject(dc,p);RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(b);DeleteObject(p);}
void label(HDC dc,RECT r,const std::wstring& text,COLORREF color,HFONT font,UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE){auto old=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);DrawTextW(dc,text.c_str(),-1,&r,flags);SelectObject(dc,old);}
HICON getAppIcon(const std::wstring& name){auto it=appIcons.find(name);if(it!=appIcons.end())return it->second;auto path=appPaths.find(name);if(path==appPaths.end())return nullptr;HICON small=nullptr;ExtractIconExW(path->second.c_str(),0,nullptr,&small,1);if(small)appIcons[name]=small;return small;}
void applyTheme(HWND w){BOOL dark=TRUE;DwmSetWindowAttribute(w,20,&dark,sizeof(dark));int backdrop=glass?3:1;HRESULT hr=DwmSetWindowAttribute(w,38,&backdrop,sizeof(backdrop));if(glass&&FAILED(hr)){glass=false;backdrop=1;DwmSetWindowAttribute(w,38,&backdrop,sizeof(backdrop));MessageBoxW(w,L"System backdrop is unavailable on this Windows version. Standard Dark remains active.",L"Dynamic Audio",MB_OK|MB_ICONINFORMATION);}MARGINS margins={glass?-1:0,0,0,0};DwmExtendFrameIntoClientArea(w,&margins);InvalidateRect(w,nullptr,TRUE);}

HWND availableList,priorityList,enableButton,statusLabel;
HINSTANCE instance; NOTIFYICONDATAW tray{}; UINT taskbarCreated;
std::vector<std::wstring> uiPriority;
std::vector<std::wstring> available;
void saveConfig(){
 HKEY key; if(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\DynamicAudio",0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr)!=ERROR_SUCCESS)return;
 std::wstring data;for(auto& n:uiPriority){data+=n;data+=L'\n';}
 RegSetValueExW(key,L"Priority",0,REG_SZ,reinterpret_cast<const BYTE*>(data.c_str()),static_cast<DWORD>((data.size()+1)*sizeof(wchar_t)));DWORD theme=glass?1:0;RegSetValueExW(key,L"Glass",0,REG_DWORD,reinterpret_cast<const BYTE*>(&theme),sizeof(theme));RegCloseKey(key);
}
void loadConfig(){
 HKEY key; if(RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\DynamicAudio",0,KEY_QUERY_VALUE,&key)!=ERROR_SUCCESS)return;
 DWORD bytes=0,type=0;if(RegQueryValueExW(key,L"Priority",nullptr,&type,nullptr,&bytes)==ERROR_SUCCESS && type==REG_SZ && bytes<=65536){
 std::vector<wchar_t> buf(bytes/sizeof(wchar_t)+1,0);if(RegQueryValueExW(key,L"Priority",nullptr,&type,reinterpret_cast<BYTE*>(buf.data()),&bytes)==ERROR_SUCCESS){std::wstring data(buf.data());size_t start=0;while(start<data.size()){auto end=data.find(L'\n',start);auto n=data.substr(start,end-start);if(!n.empty()&&std::find(uiPriority.begin(),uiPriority.end(),n)==uiPriority.end())uiPriority.push_back(n);if(end==std::wstring::npos)break;start=end+1;}}}DWORD theme=0,sz=sizeof(theme);if(RegQueryValueExW(key,L"Glass",nullptr,nullptr,reinterpret_cast<BYTE*>(&theme),&sz)==ERROR_SUCCESS)glass=theme!=0;RegCloseKey(key);
}
void publish(){ {std::lock_guard<std::mutex> lock(configMutex);config=uiPriority;}saveConfig(); }
BOOL CALLBACK collectWindows(HWND w,LPARAM param){
 if(!IsWindowVisible(w)||GetWindow(w,GW_OWNER)||GetWindowTextLengthW(w)==0)return TRUE;
 DWORD pid=0;GetWindowThreadProcessId(w,&pid);if(!pid||pid==GetCurrentProcessId())return TRUE;
 auto n=processName(pid);if(!n.empty()){reinterpret_cast<std::set<std::wstring>*>(param)->insert(n);if(!appPaths.count(n)){HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(h){wchar_t path[32768];DWORD len=32768;if(QueryFullProcessImageNameW(h,0,path,&len))appPaths[n]=std::wstring(path,len);CloseHandle(h);}}}return TRUE;
}
int selection(HWND list){return static_cast<int>(SendMessageW(list,LB_GETCURSEL,0,0));}
void refreshAvailable(){
 std::set<std::wstring> names;EnumWindows(collectWindows,reinterpret_cast<LPARAM>(&names));
 std::vector<std::wstring> next;for(auto& n:names)if(std::find(uiPriority.begin(),uiPriority.end(),n)==uiPriority.end())next.push_back(n);
 if(next==available)return;
 int old=selection(availableList);std::wstring selected=old>=0&&old<static_cast<int>(available.size())?available[old]:L"";
 available=std::move(next);SendMessageW(availableList,LB_RESETCONTENT,0,0);for(auto& n:available)SendMessageW(availableList,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(n.c_str()));
 InvalidateRect(priorityList,nullptr,TRUE);auto it=std::find(available.begin(),available.end(),selected);if(it!=available.end())SendMessageW(availableList,LB_SETCURSEL,it-available.begin(),0);
}
void refreshPriority(int sel=-1){SendMessageW(priorityList,LB_RESETCONTENT,0,0);for(size_t i=0;i<uiPriority.size();++i){auto label=std::to_wstring(i+1)+L". "+uiPriority[i];SendMessageW(priorityList,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));}if(sel>=0)SendMessageW(priorityList,LB_SETCURSEL,sel,0);refreshAvailable();}
HWND control(HWND parent,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int width,int height,int id=0){
 HWND h=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,width,height,parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),instance,nullptr);SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(normalFont),TRUE);return h;
}
void showWindow(HWND w){SetTimer(w,1,1500,nullptr);refreshAvailable();ShowWindow(w,SW_SHOW);ShowWindow(w,SW_RESTORE);SetForegroundWindow(w);}
bool addTray(HWND w){tray={};tray.cbSize=sizeof(tray);tray.hWnd=w;tray.uID=TRAY_ID;tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=TRAY_MSG;tray.hIcon=logo?logo:LoadIconW(nullptr,IDI_APPLICATION);lstrcpynW(tray.szTip,L"Dynamic Audio for Windows",ARRAYSIZE(tray.szTip));return Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;}
void status(){SetWindowTextW(statusLabel,engineFailed?L"Audio engine failed to initialize.":!enabled?L"Engine disabled. Audio restored.":uiPriority.size()<2?L"Add at least two apps to control their audio.":L"Engine enabled. Changes apply automatically.");}
LRESULT CALLBACK windowProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 if(taskbarCreated && msg==taskbarCreated){if(!addTray(w)){tray.hWnd=nullptr;ShowWindow(w,SW_SHOW);}return 0;}
 switch(msg){
 case WM_CREATE:
  normalFont=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  titleFont=CreateFontW(-23,0,0,0,600,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  darkBrush=CreateSolidBrush(bg);
  enableButton=control(w,L"BUTTON",L"Enable audio control",BS_AUTOCHECKBOX|WS_TABSTOP,552,22,225,28,ID_ENABLE);SendMessageW(enableButton,BM_SETCHECK,BST_CHECKED,0);
  availableList=control(w,L"LISTBOX",L"",WS_VSCROLL|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|WS_TABSTOP|LBS_NOINTEGRALHEIGHT,32,146,334,238,ID_AVAILABLE);
  priorityList=control(w,L"LISTBOX",L"",WS_VSCROLL|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|WS_TABSTOP|LBS_NOINTEGRALHEIGHT,410,146,354,238,ID_PRIORITY);
  SendMessageW(availableList,LB_SETITEMHEIGHT,0,48);SendMessageW(priorityList,LB_SETITEMHEIGHT,0,48);
  control(w,L"BUTTON",L"+ Add to priority",BS_OWNERDRAW|WS_TABSTOP,32,394,334,38,ID_ADD);
  control(w,L"BUTTON",L"Move up",BS_OWNERDRAW|WS_TABSTOP,410,394,110,38,ID_UP);
  control(w,L"BUTTON",L"Move down",BS_OWNERDRAW|WS_TABSTOP,528,394,116,38,ID_DOWN);
  control(w,L"BUTTON",L"Remove",BS_OWNERDRAW|WS_TABSTOP,652,394,112,38,ID_REMOVE);
  control(w,L"BUTTON",L"Liquid Glass theme",BS_OWNERDRAW|WS_TABSTOP,32,475,225,38,ID_GLASS);
  statusLabel=control(w,L"STATIC",L"",0,32,564,730,24);
  loadConfig();publish();refreshPriority();status();SetTimer(w,1,1500,nullptr);return 0;
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT r;GetClientRect(w,&r);
  // Black margins let DWM compose its backdrop when supported; opaque panels stay readable.
  HBRUSH base=CreateSolidBrush(glass?RGB(0,0,0):bg);FillRect(dc,&r,base);DeleteObject(base);
  if(logo)DrawIconEx(dc,26,18,logo,44,44,0,nullptr,DI_NORMAL);
  label(dc,{82,12,530,43},L"Dynamic Audio",fg,titleFont);label(dc,{82,43,530,65},L"AUDIO PRIORITY UTILITY",mutedText,normalFont);
  rounded(dc,{16,82,382,451},panel,RGB(58,65,73),18);rounded(dc,{394,82,780,451},panel,RGB(58,65,73),18);
  label(dc,{32,92,366,120},L"Open applications",fg,titleFont);label(dc,{32,120,366,142},L"Aplikasi yang sedang dibuka",mutedText,normalFont);
  label(dc,{410,92,764,120},L"Priority order",fg,titleFont);label(dc,{410,120,764,142},L"Urutan tertinggi ke terendah",mutedText,normalFont);
  rounded(dc,{16,462,780,548},panel,RGB(58,65,73),18);
  label(dc,{275,470,765,500},L"Liquid Glass mungkin memakai lebih banyak sumber daya.",RGB(245,192,86),normalFont);
  label(dc,{32,518,764,541},L"Changes applied automatically  |  Close (X) hides to system tray",green,normalFont);
  EndPaint(w,&ps);return 0;}
 case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:case WM_CTLCOLORLISTBOX:{HDC dc=reinterpret_cast<HDC>(wp);SetTextColor(dc,fg);SetBkColor(dc,bg);return reinterpret_cast<LRESULT>(darkBrush);}
 case WM_DRAWITEM:{auto* d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);RECT r=d->rcItem;HDC dc=d->hDC;
  if(d->CtlType==ODT_LISTBOX){FillRect(dc,&r,darkBrush);if(d->itemID==static_cast<UINT>(-1))return TRUE;auto& items=d->CtlID==ID_PRIORITY?uiPriority:available;if(d->itemID>=items.size())return TRUE;auto name=items[d->itemID];InflateRect(&r,-3,-3);rounded(dc,r,(d->itemState&ODS_SELECTED)?RGB(35,65,55):panel,(d->itemState&ODS_SELECTED)?green:RGB(53,61,69));HICON ico=getAppIcon(name);if(ico)DrawIconEx(dc,r.left+9,r.top+8,ico,24,24,0,nullptr,DI_NORMAL);RECT t=r;t.left+=42;auto text=d->CtlID==ID_PRIORITY?std::to_wstring(d->itemID+1)+L". "+name:name;label(dc,t,text,fg,normalFont,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);if(d->itemState&ODS_FOCUS)DrawFocusRect(dc,&r);return TRUE;}
  if(d->CtlType==ODT_BUTTON){wchar_t text[128];GetWindowTextW(d->hwndItem,text,128);bool accent=d->CtlID==ID_ADD||(d->CtlID==ID_GLASS&&glass);rounded(dc,r,(d->itemState&ODS_SELECTED)?RGB(49,74,65):accent?RGB(20,64,45):RGB(36,43,50),accent?green:RGB(68,77,85));std::wstring caption=text;if(d->CtlID==ID_GLASS)caption+=glass?L"  ON":L"  OFF";label(dc,r,caption,fg,normalFont,DT_CENTER|DT_VCENTER|DT_SINGLELINE);if(d->itemState&ODS_FOCUS){InflateRect(&r,-4,-4);DrawFocusRect(dc,&r);}return TRUE;}
  break;}
 case WM_TIMER:if(IsWindowVisible(w)&&!IsIconic(w)){refreshAvailable();status();}return 0;
 case WM_COMMAND:{int id=LOWORD(wp);int i=selection(priorityList);bool changed=false;
  if(id==ID_ADD||(id==ID_AVAILABLE&&HIWORD(wp)==LBN_DBLCLK)){int a=selection(availableList);if(a>=0&&a<static_cast<int>(available.size())){uiPriority.push_back(available[a]);i=static_cast<int>(uiPriority.size())-1;changed=true;}}
  if(id==ID_REMOVE&&i>=0&&i<static_cast<int>(uiPriority.size())){uiPriority.erase(uiPriority.begin()+i);i=std::min(i,static_cast<int>(uiPriority.size())-1);changed=true;}
  if(id==ID_UP&&i>0){std::swap(uiPriority[i],uiPriority[i-1]);--i;changed=true;}
  if(id==ID_DOWN&&i>=0&&i+1<static_cast<int>(uiPriority.size())){std::swap(uiPriority[i],uiPriority[i+1]);++i;changed=true;}
  if(changed){publish();refreshPriority(i);status();}
  if(id==ID_ENABLE){enabled=SendMessageW(enableButton,BM_GETCHECK,0,0)==BST_CHECKED;status();}
  if(id==ID_GLASS){glass=!glass;applyTheme(w);saveConfig();InvalidateRect(GetDlgItem(w,ID_GLASS),nullptr,TRUE);}if(id==ID_REFRESH)refreshAvailable();if(id==ID_OPEN)showWindow(w);if(id==ID_EXIT)DestroyWindow(w);return 0;}
 case TRAY_MSG:if(lp==WM_LBUTTONDBLCLK||lp==WM_LBUTTONUP)showWindow(w);else if(lp==WM_RBUTTONUP){POINT pt;GetCursorPos(&pt);HMENU menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING,ID_OPEN,L"Open settings");AppendMenuW(menu,MF_STRING,ID_EXIT,L"Exit Dynamic Audio");SetForegroundWindow(w);TrackPopupMenu(menu,TPM_RIGHTBUTTON,pt.x,pt.y,0,w,nullptr);DestroyMenu(menu);PostMessageW(w,WM_NULL,0,0);}return 0;
 case WM_CLOSE:if(tray.hWnd){KillTimer(w,1);ShowWindow(w,SW_HIDE);}else DestroyWindow(w);return 0;
 case WM_DESTROY:KillTimer(w,1);Shell_NotifyIconW(NIM_DELETE,&tray);running=false;PostQuitMessage(0);return 0;
 }return DefWindowProcW(w,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int show){
 instance=h;HANDLE mutex=CreateMutexW(nullptr,TRUE,L"Local\\DynamicAudioMVP");if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){if(mutex)CloseHandle(mutex);MessageBoxW(nullptr,L"Dynamic Audio is already running.",L"Dynamic Audio",MB_OK);return 1;}
 taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");WNDCLASSW wc{};wc.lpfnWndProc=windowProc;wc.hInstance=h;wc.lpszClassName=L"DynamicAudioWindow";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);logo=LoadIconW(h,MAKEINTRESOURCEW(1));wc.hIcon=logo?logo:LoadIconW(nullptr,IDI_APPLICATION);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);if(!RegisterClassW(&wc)){CloseHandle(mutex);return 1;}
 HWND w=CreateWindowExW(0,wc.lpszClassName,L"Dynamic Audio for Windows",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,812,640,nullptr,nullptr,h,nullptr);if(!w){CloseHandle(mutex);return 1;}
 applyTheme(w);if(!addTray(w))tray.hWnd=nullptr;ShowWindow(w,show);UpdateWindow(w);
 std::thread engine([]{HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(hr)){engineFailed=true;return;}if(run()!=0)engineFailed=true;CoUninitialize();});
 MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}running=false;engine.join();for(auto& entry:appIcons)DestroyIcon(entry.second);if(normalFont)DeleteObject(normalFont);if(titleFont)DeleteObject(titleFont);if(darkBrush)DeleteObject(darkBrush);CloseHandle(mutex);return 0;
}
