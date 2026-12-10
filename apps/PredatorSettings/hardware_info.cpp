#include <windows.h>
#include <commctrl.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <thread>
#include "hardware_info.hpp"
#include "hardware_info_data.hpp"
#include "dark_ui.hpp"
namespace hardware_info {namespace {
constexpr wchar_t cls[]=L"PredatorNative.HardwareInfo";
constexpr unsigned tab_id=100,copy_id=110,close_id=111;
constexpr std::array<const wchar_t*,5> names{L"Sistema",L"CPU",L"RAM",L"GPU",L"SSD"};
void icon(HDC dc,int x,int y,int n,unsigned i,COLORREF ink,COLORREF paper){
 dark_ui::IconCanvas c(dc,x,y,n,ink,paper);
 switch(i){
 case 0:c.rounded(2,3,22,17,3);c.line(12,17,12,21);c.line(7,21,17,21);break;
 case 1:c.rounded(5,5,19,19,3);c.rounded(9,9,15,15,1);for(int a:{8,12,16}){c.line(a,2,a,5);c.line(a,19,a,22);c.line(2,a,5,a);c.line(19,a,22,a);}break;
 case 2:c.rounded(2,6,22,17,2);for(int a:{5,11,17})c.rounded(a,9,a+3,13,1);for(int a:{5,8,11,14,17,20})c.line(a,17,a,20);break;
 case 3:c.rounded(3,3,21,21,3);c.circle(9,10,3);c.circle(16,16,2);c.path({{12,10},{17,10},{17,6}});c.path({{9,13},{9,17},{13,17}});c.line(6,6,8,6);break;
 default:c.rounded(3,3,21,21,4);c.circle(12,10,5);c.line(12,10,16,7);c.line(7,18,10,18);c.line(15,18,17,18);break;
 }
}
struct Window {
 HWND h{},owner{},list{},status{},copy{},close{};std::array<HWND,5> tabs{};HFONT font{};HANDLE done{};std::thread worker;
 std::array<Rows,5> pages;std::array<bool,5> loaded{};Rows result;unsigned selected=0,reading=0;bool closing=false,created=false,finished=false;int dpi=96;
 ~Window(){if(worker.joinable())worker.join();if(done)CloseHandle(done);if(font)DeleteObject(font);}
 int px(int n)const{return MulDiv(n,dpi,96);}
 HWND make(const wchar_t* kind,const wchar_t* caption,DWORD style,unsigned id=0,DWORD ex=0){auto c=CreateWindowExW(ex,kind,caption,WS_CHILD|WS_VISIBLE|style,0,0,1,1,h,reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);if(c&&font)SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(font),FALSE);return c;}
 bool create(){font=CreateFontW(-px(13),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&icc);
  for(unsigned i=0;i<tabs.size();++i)tabs[i]=make(L"BUTTON",names[i],BS_OWNERDRAW|WS_TABSTOP,tab_id+i);
  list=make(WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,0,WS_EX_CLIENTEDGE);
  status=make(L"STATIC",L"Consultando información…",SS_LEFT|SS_ENDELLIPSIS);copy=make(L"BUTTON",L"Copiar información",BS_PUSHBUTTON|WS_TABSTOP,copy_id);close=make(L"BUTTON",L"Cerrar",BS_PUSHBUTTON|WS_TABSTOP,close_id);
  if(!list||!status||!copy||!close||std::any_of(tabs.begin(),tabs.end(),[](HWND t){return !t;}))return false;
  ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);ListView_SetBkColor(list,dark_ui::bg);ListView_SetTextBkColor(list,dark_ui::bg);ListView_SetTextColor(list,dark_ui::fg);
  LVCOLUMNW col{};col.mask=LVCF_TEXT|LVCF_WIDTH;col.cx=px(230);col.pszText=const_cast<wchar_t*>(L"Propiedad");ListView_InsertColumn(list,0,&col);col.pszText=const_cast<wchar_t*>(L"Valor");ListView_InsertColumn(list,1,&col);
  created=true;layout();return true;
 }
 void columns(){if(!list)return;RECT r{};GetClientRect(list,&r);const int width=static_cast<int>(r.right-r.left);int left=(std::max)(px(180),width*45/100),value_width=px(100);HDC dc=GetDC(list);if(dc){auto old=font?SelectObject(dc,font):nullptr;for(auto& row:pages[selected]){SIZE s{};if(GetTextExtentPoint32W(dc,row.first.c_str(),static_cast<int>(row.first.size()),&s))left=(std::max)(left,static_cast<int>(s.cx)+px(20));if(GetTextExtentPoint32W(dc,row.second.c_str(),static_cast<int>(row.second.size()),&s))value_width=(std::max)(value_width,static_cast<int>(s.cx)+px(20));}if(old)SelectObject(dc,old);ReleaseDC(list,dc);}ListView_SetColumnWidth(list,0,left);ListView_SetColumnWidth(list,1,(std::max)(value_width,width-left-px(4)));}
 void layout(){if(!created)return;RECT r{};GetClientRect(h,&r);const int width=static_cast<int>(r.right),height=static_cast<int>(r.bottom),margin=px(14),gap=px(5),space=width-2*margin-4*gap,top=margin+px(61),bottom=height-margin-px(34);for(unsigned i=0;i<tabs.size();++i){const int a=space*static_cast<int>(i)/5,b=space*static_cast<int>(i+1)/5;MoveWindow(tabs[i],margin+a+gap*static_cast<int>(i),margin,(std::max)(1,b-a),px(54),TRUE);}MoveWindow(list,margin,top,(std::max)(1,width-2*margin),(std::max)(1,bottom-top-px(27)),TRUE);MoveWindow(status,margin,bottom-px(22),(std::max)(1,width-2*margin),px(20),TRUE);MoveWindow(copy,(std::max)(margin,width-margin-px(263)),bottom,px(168),px(30),TRUE);MoveWindow(close,(std::max)(margin,width-margin-px(89)),bottom,px(89),px(30),TRUE);columns();}
 void paint_page(){ListView_DeleteAllItems(list);if(loaded[selected]){int i=0;for(auto& row:pages[selected]){LVITEMW item{};item.mask=LVIF_TEXT;item.iItem=i;item.pszText=const_cast<wchar_t*>(row.first.c_str());int pos=ListView_InsertItem(list,&item);if(pos>=0)ListView_SetItemText(list,pos,1,const_cast<wchar_t*>(row.second.c_str()));++i;}}columns();EnableWindow(copy,loaded[selected]&&!closing);SetWindowTextW(status,closing?L"Finalizando consulta…":loaded[selected]?L"Lectura puntual · No es monitorización en vivo":worker.joinable()?L"Consultando información…":L"Información no disponible");for(auto t:tabs)InvalidateRect(t,nullptr,FALSE);}
 void start(){if(closing||loaded[selected]||worker.joinable())return;reading=selected;ResetEvent(done);try{worker=std::thread([this,i=reading]{try{result=collect(i);}catch(...){result.clear();}SetEvent(done);});}catch(...){pages[selected]={{L"Información",unavailable}};loaded[selected]=true;} }
 void select(unsigned i){if(i>=tabs.size()||closing)return;selected=i;start();paint_page();}
 void complete(){if(!worker.joinable())return;worker.join();ResetEvent(done);if(closing){DestroyWindow(h);return;}if(result.empty())result={{L"Información",unavailable}};pages[reading]=std::move(result);loaded[reading]=true;start();paint_page();}
 void request_close(){if(worker.joinable()){closing=true;for(auto t:tabs)EnableWindow(t,FALSE);EnableWindow(copy,FALSE);EnableWindow(close,FALSE);SetWindowTextW(status,L"Finalizando consulta…");}else DestroyWindow(h);}
 void copy_info(){if(!loaded[selected])return;std::wstring text=L"PredatorSense Native — "+std::wstring(names[selected])+L"\r\n"+copy_rows(pages[selected]);const auto bytes=(text.size()+1)*sizeof(wchar_t);HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,bytes);if(!mem)return;void* p=GlobalLock(mem);if(!p){GlobalFree(mem);return;}std::memcpy(p,text.c_str(),bytes);GlobalUnlock(mem);if(!OpenClipboard(h)){GlobalFree(mem);SetWindowTextW(status,L"No se pudo abrir el portapapeles.");return;}if(!EmptyClipboard()||!SetClipboardData(CF_UNICODETEXT,mem)){GlobalFree(mem);SetWindowTextW(status,L"No se pudo copiar.");}else SetWindowTextW(status,L"Categoría copiada al portapapeles.");CloseClipboard();}
 void draw(const DRAWITEMSTRUCT& d){const auto i=d.CtlID-tab_id;if(i>=tabs.size())return;auto r=d.rcItem;const bool active=i==selected;const auto paper=active?RGB(231,242,251):dark_ui::tab;dark_ui::fill(d.hDC,r,dark_ui::bg);dark_ui::rounded(d.hDC,r,px(9),paper,active?dark_ui::outline:dark_ui::line);icon(d.hDC,static_cast<int>((r.left+r.right)/2),r.top+px(17),px(24),i,active?dark_ui::blue:dark_ui::fg,paper);r.top+=px(31);dark_ui::label(d.hDC,d.hwndItem,names[i],r,DT_CENTER|DT_VCENTER|DT_SINGLELINE,active?dark_ui::blue:dark_ui::fg);if(d.itemState&ODS_FOCUS){InflateRect(&r,-px(3),-px(2));DrawFocusRect(d.hDC,&r);}}
};
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){auto s=reinterpret_cast<Window*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_NCCREATE){s=static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);s->h=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));}if(!s)return DefWindowProcW(h,m,w,l);try{switch(m){case WM_CREATE:return s->create()?0:-1;case WM_SIZE:s->layout();return 0;case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:return dark_ui::colors(m,w,l);case WM_DRAWITEM:if(l){s->draw(*reinterpret_cast<DRAWITEMSTRUCT*>(l));return TRUE;}break;case WM_COMMAND:if(HIWORD(w)==BN_CLICKED){const unsigned id=LOWORD(w);if(id>=tab_id&&id<tab_id+names.size())s->select(id-tab_id);else if(id==copy_id)s->copy_info();else if(id==close_id||id==IDCANCEL)s->request_close();return 0;}break;case WM_CLOSE:s->request_close();return 0;case WM_DESTROY:s->finished=true;return 0;case WM_NCDESTROY:SetWindowLongPtrW(h,GWLP_USERDATA,0);break;}}
 catch(...){if(m==WM_CREATE)return -1;if(s->status)SetWindowTextW(s->status,L"No se pudo completar la operación.");}return DefWindowProcW(h,m,w,l);}
}
void show(HWND owner){Window s;s.owner=owner;s.dpi=static_cast<int>(GetDpiForWindow(owner));if(!s.dpi)s.dpi=96;s.done=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!s.done)return;auto inst=GetModuleHandleW(nullptr);WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=proc;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(102));wc.hbrBackground=dark_ui::brush();wc.lpszClassName=cls;if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
 RECT parent{};GetWindowRect(owner,&parent);MONITORINFO mi{sizeof(mi)};if(!GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&mi))SystemParametersInfoW(SPI_GETWORKAREA,0,&mi.rcWork,0);auto work=mi.rcWork;
 constexpr DWORD style=WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;RECT rect{0,0,s.px(600),s.px(465)};AdjustWindowRectEx(&rect,style,FALSE,WS_EX_CONTROLPARENT);const int width=(std::min)(static_cast<int>(rect.right-rect.left),static_cast<int>(work.right-work.left)),height=(std::min)(static_cast<int>(rect.bottom-rect.top),static_cast<int>(work.bottom-work.top));const int x=(std::max)(static_cast<int>(work.left),(std::min)(static_cast<int>(work.right)-width,static_cast<int>((parent.left+parent.right-width)/2))),y=(std::max)(static_cast<int>(work.top),(std::min)(static_cast<int>(work.bottom)-height,static_cast<int>((parent.top+parent.bottom-height)/2)));
 HWND h=CreateWindowExW(WS_EX_CONTROLPARENT,cls,L"Información del equipo",style,x,y,width,height,owner,nullptr,inst,&s);if(!h)return;SendMessageW(h,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(LoadImageW(inst,MAKEINTRESOURCEW(102),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED)));const bool enabled=IsWindowEnabled(owner)!=FALSE;if(enabled)EnableWindow(owner,FALSE);ShowWindow(h,SW_SHOW);SetFocus(s.tabs[0]);s.select(0);
 // Wait on a single temporary worker's completion event and normal messages.
 // No polling, no queued pointer to a dead window, no thread after return.
 bool quit=false;int code=0;while(!s.finished){DWORD wait=MsgWaitForMultipleObjects(1,&s.done,FALSE,INFINITE,QS_ALLINPUT);if(wait==WAIT_OBJECT_0){s.complete();continue;}if(wait!=WAIT_OBJECT_0+1){s.request_close();if(s.worker.joinable()){s.worker.join();DestroyWindow(h);}break;}MSG msg{};while(!s.finished&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){quit=true;code=static_cast<int>(msg.wParam);s.request_close();break;}if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE&&(msg.hwnd==h||IsChild(h,msg.hwnd))){s.request_close();continue;}if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}}
 if(enabled&&IsWindow(owner)){EnableWindow(owner,TRUE);SetActiveWindow(owner);}if(quit)PostQuitMessage(code);
}
}
