#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
using std::min; using std::max;
#include <gdiplus.h>
#include <string>
#include <cstdlib>
#include <cstdio>
#include <cmath>
using namespace Gdiplus;
struct mpv_handle;
static mpv_handle*(*m_create)(); static int(*m_init)(mpv_handle*);
static int(*m_opt)(mpv_handle*,const char*,const char*);
static int(*m_cmd)(mpv_handle*,const char**);
static int(*m_set)(mpv_handle*,const char*,const char*);
static char*(*m_get)(mpv_handle*,const char*);
static void(*m_free)(void*); static void*(*m_wait)(mpv_handle*,double);
static void(*m_destroy)(mpv_handle*);
static mpv_handle*mp; static HWND win,video;
static bool dark=true,full=false,loaded=false,barOn=true,paused=false,typing=false;
static std::wstring typed; static double spd=1,pos=0,dur=0; static int vol=80,hot=0,drag=0;
static float S=1; static WINDOWPLACEMENT wp={sizeof(wp)}; static POINT lastPt; static DWORD lastMove;
enum{NONE,OPEN,BACK,PLAY,FWD,S025,S05,S1,S2,S3,CUSTOM,MUTE,VOL,FULL,SEEK,NB};
static RectF R[NB]; static const double SPEEDS[5]={0.25,0.5,1,2,3};

static std::string utf8(const wchar_t*w){int n=WideCharToMultiByte(CP_UTF8,0,w,-1,0,0,0,0);std::string s(n,0);WideCharToMultiByte(CP_UTF8,0,w,-1,&s[0],n,0,0);s.resize(n-1);return s;}
static void cmd(const char*a,const char*b=0,const char*c=0){const char*v[]={a,b,c,0};m_cmd(mp,v);}
static double num(const char*n){char*p=m_get(mp,n);double v=p?atof(p):0;if(p)m_free(p);return v;}
static void redraw(){InvalidateRect(win,0,FALSE);}
static int barH(){return barOn?(int)(104*S):0;}
static void layout(){RECT r;GetClientRect(win,&r);float W=r.right,y=r.bottom-barH();
 MoveWindow(video,0,0,r.right,r.bottom-barH(),TRUE);ShowWindow(video,loaded?SW_SHOWNA:SW_HIDE);
 auto rc=[&](float x,float dy,float w,float h){return RectF(x*S,y+dy*S,w*S,h*S);};
 float w=W/S;R[SEEK]=rc(76,10,w-152,28);
 float x=14;R[OPEN]=rc(x,52,40,40);x+=52;R[BACK]=rc(x,52,40,40);x+=44;R[PLAY]=rc(x,50,44,44);x+=48;R[FWD]=rc(x,52,40,40);
 x=max(240.f,w/2-150);for(int i=S025;i<=S3;i++){R[i]=rc(x,56,46,32);x+=50;}R[CUSTOM]=rc(x,56,66,32);
 R[FULL]=rc(w-54,52,40,40);R[VOL]=rc(w-164,58,96,28);R[MUTE]=rc(w-206,52,40,40);redraw();}
static void theme(){DWORD light=0,n=4;RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,0,&light,&n);
 dark=!light;BOOL d=dark;DwmSetWindowAttribute(win,20,&d,4);int acrylic=3;DwmSetWindowAttribute(win,38,&acrylic,4);
 MARGINS m={-1,-1,-1,-1};DwmExtendFrameIntoClientArea(win,&m);redraw();}
static void setSpeed(double v){spd=v<0.1?0.1:v>16?16:v;char b[32];snprintf(b,32,"%.2f",spd);m_set(mp,"speed",b);redraw();}
static void setVol(int v){vol=v<0?0:v>100?100:v;m_set(mp,"volume",std::to_string(vol).c_str());m_set(mp,"mute","no");redraw();}
static void load(const wchar_t*f){std::string s=utf8(f);cmd("loadfile",s.c_str());m_set(mp,"pause","no");loaded=true;SetWindowTextW(win,f);layout();}
static void openDialog(){wchar_t f[2048]=L"";OPENFILENAMEW o={sizeof(o)};o.hwndOwner=win;o.lpstrFile=f;o.nMaxFile=2048;o.lpstrFilter=L"Tous les fichiers\0*.*\0";o.Flags=OFN_FILEMUSTEXIST;if(GetOpenFileNameW(&o))load(f);}
static void toggleFull(){full=!full;LONG st=GetWindowLong(win,GWL_STYLE);barOn=true;lastMove=GetTickCount();
 if(full){MONITORINFO mi={sizeof(mi)};GetWindowPlacement(win,&wp);GetMonitorInfo(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
  SetWindowLong(win,GWL_STYLE,st&~WS_OVERLAPPEDWINDOW);RECT&m=mi.rcMonitor;SetWindowPos(win,HWND_TOP,m.left,m.top,m.right-m.left,m.bottom-m.top,SWP_FRAMECHANGED);}
 else{SetWindowLong(win,GWL_STYLE,st|WS_OVERLAPPEDWINDOW);SetWindowPlacement(win,&wp);SetWindowPos(win,0,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);}
 layout();}

static void pill(Graphics&g,RectF r,Color c){GraphicsPath p;float d=min(14*S,r.Height);
 p.AddArc(r.X,r.Y,d,d,180,90);p.AddArc(r.GetRight()-d,r.Y,d,d,270,90);p.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0,90);p.AddArc(r.X,r.GetBottom()-d,d,d,90,90);p.CloseFigure();SolidBrush b(c);g.FillPath(&b,&p);}
static void text(Graphics&g,const std::wstring&t,RectF r,float size,Color c,const wchar_t*font=L"Segoe UI"){
 FontFamily ff(font);Font f(&ff,size*S,FontStyleRegular,UnitPixel);SolidBrush b(c);StringFormat sf;sf.SetAlignment(StringAlignmentCenter);sf.SetLineAlignment(StringAlignmentCenter);sf.SetFormatFlags(StringFormatFlagsNoWrap);g.DrawString(t.c_str(),-1,&f,r,&sf,&b);}
static void slider(Graphics&g,RectF r,double v,Color track,Color acc,Color knob){float y=r.Y+r.Height/2,x=r.X+r.Width*(float)v;
 pill(g,RectF(r.X,y-2*S,r.Width,4*S),track);if(x-r.X>1)pill(g,RectF(r.X,y-2*S,x-r.X,4*S),acc);
 SolidBrush k(knob),a(acc);g.FillEllipse(&k,x-9*S,y-9*S,18*S,18*S);g.FillEllipse(&a,x-5*S,y-5*S,10*S,10*S);}
static std::wstring clock_(double t){int s=(int)t;wchar_t b[32];if(s>=3600)swprintf(b,32,L"%d:%02d:%02d",s/3600,s/60%60,s%60);else swprintf(b,32,L"%02d:%02d",s/60,s%60);return b;}
static void paint(HDC dc){
 RECT r;GetClientRect(win,&r);HDC mem;BP_PAINTPARAMS pp={sizeof(pp)};pp.dwFlags=BPPF_ERASE;
 HPAINTBUFFER pb=BeginBufferedPaint(dc,&r,BPBF_TOPDOWNDIB,&pp,&mem);if(!pb)return;
 {Graphics g(mem);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
 DWORD a=0xff0078d4;BOOL op;DwmGetColorizationColor(&a,&op);Color acc(255,(a>>16)&255,(a>>8)&255,a&255);
 int v=dark?255:0;Color fg(255,dark?245:25,dark?245:25,dark?245:25),sub(170,v,v,v),track(70,v,v,v),card(dark?22:110,255,255,255),hover(40,v,v,v),knob(255,dark?70:255,dark?70:255,dark?70:255);
 if(!loaded){float cy=(r.bottom-barH())/2.f;text(g,L"\uE8B2",RectF(0,cy-90*S,r.right,70*S),56,acc,L"Segoe Fluent Icons");
  text(g,L"Glisse une vidéo ici",RectF(0,cy,r.right,30*S),20,fg);text(g,L"ou appuie sur O pour ouvrir",RectF(0,cy+34*S,r.right,24*S),13,sub);}
 if(barOn){pill(g,RectF(6*S,r.bottom-barH()+4*S,r.right-12*S,barH()-10*S),card);
  text(g,clock_(pos),RectF(10*S,R[SEEK].Y,62*S,R[SEEK].Height),12,sub);text(g,clock_(dur),RectF(r.right-72*S,R[SEEK].Y,62*S,R[SEEK].Height),12,sub);
  slider(g,R[SEEK],dur>0?min(1.0,pos/dur):0,track,acc,knob);
  const int ids[]={OPEN,BACK,PLAY,FWD,MUTE,FULL};const wchar_t*ic[]={L"\uE838",L"\uE892",paused||!loaded?L"\uE768":L"\uE769",L"\uE893",vol?L"\uE767":L"\uE74F",full?L"\uE73F":L"\uE740"};
  for(int i=0;i<6;i++){int id=ids[i];if(id==PLAY)pill(g,R[id],acc);else if(hot==id)pill(g,R[id],hover);
   text(g,ic[i],R[id],16,id==PLAY?Color(255,255,255,255):fg,L"Segoe Fluent Icons");}
  const wchar_t*sp[]={L"0.25x",L"0.5x",L"1x",L"2x",L"3x"};
  for(int i=0;i<5;i++){bool on=fabs(spd-SPEEDS[i])<0.001;pill(g,R[S025+i],on?acc:hot==S025+i?hover:card);text(g,sp[i],R[S025+i],12,on?Color(255,255,255,255):fg);}
  wchar_t b[32];swprintf(b,32,L"%.2fx",spd);pill(g,R[CUSTOM],typing?acc:hot==CUSTOM?hover:track);
  text(g,typing?typed+L"|":std::wstring(b),R[CUSTOM],12,typing?Color(255,255,255,255):fg);
  slider(g,R[VOL],vol/100.0,track,acc,knob);}
 }
 EndBufferedPaint(pb,TRUE);}
static void slide(float x){
 RectF&r=R[drag];double v=(x-r.X)/r.Width;v=v<0?0:v>1?1:v;
 if(drag==VOL)setVol((int)(v*100+.5));else if(loaded){pos=v*dur;char b[32];snprintf(b,32,"%.2f",v*100);m_set(mp,"percent-pos",b);redraw();}}
static int hit(float x,float y){if(barOn)for(int i=1;i<NB;i++)if(R[i].Contains(x,y))return i;return NONE;}
static void click(int id){
 if(id==OPEN)openDialog();else if(id==PLAY){if(!loaded)openDialog();else{char*e=m_get(mp,"eof-reached");bool end=e&&e[0]=='y';if(e)m_free(e);if(end){cmd("seek","0","absolute");m_set(mp,"pause","no");}else cmd("cycle","pause");}}else if(id==BACK)cmd("seek","-10");else if(id==FWD)cmd("seek","10");
 else if(id>=S025&&id<=S3)setSpeed(SPEEDS[id-S025]);else if(id==CUSTOM){typing=true;typed.clear();}else if(id==MUTE)cmd("cycle","mute");else if(id==FULL)toggleFull();redraw();}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 float x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
 switch(m){
 case WM_PAINT:{PAINTSTRUCT ps;HDC d=BeginPaint(h,&ps);paint(d);EndPaint(h,&ps);return 0;}
 case WM_ERASEBKGND:return 1;
 case WM_SIZE:if(video)layout();return 0;
 case WM_GETMINMAXINFO:{auto*i=(MINMAXINFO*)l;i->ptMinTrackSize={(LONG)(820*S),(LONG)(480*S)};return 0;}
 case WM_SETTINGCHANGE:case WM_THEMECHANGED:case WM_DWMCOLORIZATIONCOLORCHANGED:theme();return 0;
 case WM_LBUTTONDOWN:{int id=hit(x,y);if(id!=CUSTOM)typing=false;if(id==SEEK||id==VOL){drag=id;SetCapture(h);slide(x);}else click(id);redraw();return 0;}
 case WM_MOUSEMOVE:if(drag)slide(x);else{int id=hit(x,y);if(id!=hot){hot=id;redraw();}}return 0;
 case WM_LBUTTONUP:case WM_CAPTURECHANGED:if(drag){drag=0;if(m==WM_LBUTTONUP)ReleaseCapture();}return 0;
 case WM_LBUTTONDBLCLK:{int id=hit(x,y);if(!id)toggleFull();else if(id!=SEEK&&id!=VOL)click(id);return 0;}
 case WM_MOUSEWHEEL:{POINT p={(LONG)x,(LONG)y};ScreenToClient(h,&p);int d=GET_WHEEL_DELTA_WPARAM(w)>0?1:-1;if(hit(p.x,p.y)==CUSTOM)setSpeed(spd+d*0.05);else setVol(vol+d*5);return 0;}
 case WM_CHAR:if(typing){wchar_t c=w;if((c>='0'&&c<='9')||c=='.'||c==','){if(typed.size()<5)typed+=c==','?L'.':c;}else if(c==8&&!typed.empty())typed.pop_back();else if(c==13){double v=_wtof(typed.c_str());typing=false;if(v>0)setSpeed(v);}else if(c==27)typing=false;redraw();}
  else if(w=='f'||w=='F')toggleFull();else if(w=='o'||w=='O')openDialog();else if(w==' ')click(PLAY);else if(w==27&&full)toggleFull();return 0;
 case WM_KEYDOWN:if(!typing){if(w==VK_LEFT)cmd("seek","-5");if(w==VK_RIGHT)cmd("seek","5");if(w==VK_UP)setVol(vol+5);if(w==VK_DOWN)setVol(vol-5);}return 0;
 case WM_TIMER:{m_wait(mp,0);if(loaded){if(!drag)pos=num("time-pos");dur=num("duration");char*p=m_get(mp,"pause");paused=p&&p[0]=='y';if(p)m_free(p);
   p=m_get(mp,"mute");if(p){if(p[0]=='y')vol=0;else if(!vol)vol=(int)num("volume");m_free(p);}}
  if(full){POINT c;GetCursorPos(&c);if(c.x!=lastPt.x||c.y!=lastPt.y){lastPt=c;lastMove=GetTickCount();}
   bool show=typing||drag||GetTickCount()-lastMove<2500;if(show!=barOn){barOn=show;layout();}}
  if(barOn&&loaded)redraw();return 0;}
 case WM_DROPFILES:{wchar_t f[2048];if(DragQueryFileW((HDROP)w,0,f,2048))load(f);DragFinish((HDROP)w);return 0;}
 case WM_DESTROY:PostQuitMessage(0);return 0;}
 return DefWindowProcW(h,m,w,l);}
int WINAPI wWinMain(HINSTANCE hi,HINSTANCE,PWSTR,int show){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 HMODULE d=LoadLibraryW(L"libmpv-2.dll");
 if(!d){MessageBoxW(0,L"libmpv-2.dll doit être à côté du programme (extrais tout le zip).",L"AZzureVideo",MB_ICONERROR);return 1;}
 #define F(v,n) v=reinterpret_cast<decltype(v)>(GetProcAddress(d,n))
 F(m_create,"mpv_create");F(m_init,"mpv_initialize");F(m_opt,"mpv_set_option_string");F(m_cmd,"mpv_command");F(m_set,"mpv_set_property_string");F(m_get,"mpv_get_property_string");F(m_free,"mpv_free");F(m_wait,"mpv_wait_event");F(m_destroy,"mpv_terminate_destroy");
 GdiplusStartupInput gi;ULONG_PTR tok;GdiplusStartup(&tok,&gi,0);BufferedPaintInit();
 WNDCLASSW c={};c.style=CS_DBLCLKS|CS_HREDRAW|CS_VREDRAW;c.lpfnWndProc=proc;c.hInstance=hi;c.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1));c.lpszClassName=L"L";c.hCursor=LoadCursor(0,IDC_ARROW);c.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);RegisterClassW(&c);
 S=GetDpiForSystem()/96.f;
 win=CreateWindowW(L"L",L"AZzureVideo",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,(int)(980*S),(int)(640*S),0,0,hi,0);
 video=CreateWindowW(L"STATIC",0,WS_CHILD|SS_BLACKRECT,0,0,0,0,win,0,hi,0);
 mp=m_create();std::string wid=std::to_string((long long)(INT_PTR)video);
 const char*opts[][2]={{"wid",wid.c_str()},{"hwdec","auto-safe"},{"profile","fast"},{"keep-open","yes"},{"volume","80"},{"sid","no"},{"sub-auto","no"},{"input-default-bindings","no"},{"input-vo-keyboard","no"},{"input-cursor","no"}};
 for(auto&o:opts)m_opt(mp,o[0],o[1]);
 if(m_init(mp)<0){MessageBoxW(0,L"Impossible de démarrer libmpv.",L"AZzureVideo",MB_ICONERROR);return 1;}
 theme();layout();DragAcceptFiles(win,TRUE);SetTimer(win,1,250,0);ShowWindow(win,show);
 int n;LPWSTR*a=CommandLineToArgvW(GetCommandLineW(),&n);if(n>1)load(a[1]);LocalFree(a);
 MSG g;while(GetMessageW(&g,0,0,0)>0){TranslateMessage(&g);DispatchMessageW(&g);}
 m_destroy(mp);return 0;}
