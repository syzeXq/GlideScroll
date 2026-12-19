#define WIDTH 808
#define HEIGHT 548
typedef COLORREF Color;
typedef struct {RECT rect;int id;} Hit;
static Hit hits[64];
static int hitCount,hover,pressed,focused,dark;
static HFONT tiny,normal,bold,heading,brand;
static Color bg,panel,ink,muted,edge,track,tint,primary,secondary;
static const Color white=RGB(255,255,255);
static const Color colors[]={RGB(0,119,107),RGB(62,88,210),RGB(124,66,198),RGB(187,58,96),RGB(171,79,12)};
static const Color bright[]={RGB(74,222,194),RGB(143,172,255),RGB(195,157,255),RGB(255,149,179),RGB(255,179,101)};
static const WCHAR *tabs[]={L"Прокрутка",L"Исключения",L"Оформление",L"Совместимость",L"Обновления"};
static double offset,started,received,lastPaint;
static unsigned frames;
static HDC dc;
static void setPalette(void){
    DWORD light=1,size=sizeof light;
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme",RRF_RT_REG_DWORD,NULL,&light,&size);
    dark=theme==2 || (!theme && !light);
    bg=dark?RGB(19,22,29):RGB(244,246,249);
    panel=dark?RGB(30,34,43):white;
    ink=dark?RGB(243,245,250):RGB(24,32,45);
    muted=dark?RGB(171,182,200):RGB(85,99,119);
    edge=dark?RGB(51,58,70):RGB(222,228,235);
    track=dark?RGB(42,48,61):RGB(236,240,245);
    primary=colors[accent]; secondary=dark?bright[accent]:primary;
    int w=dark?4:9;
    tint=RGB((GetRValue(panel)*w+GetRValue(secondary))/(w+1),
             (GetGValue(panel)*w+GetGValue(secondary))/(w+1),
             (GetBValue(panel)*w+GetBValue(secondary))/(w+1));
    if(wnd)DwmSetWindowAttribute(wnd,20,&dark,sizeof dark);
}
static void box(int x,int y,int w,int h,int r,Color c){
    SetDCBrushColor(dc,c);
    if(r)RoundRect(dc,x,y,x+w+1,y+h+1,r*2,r*2);
    else PatBlt(dc,x,y,w,h,PATCOPY);
}
static void line(int x,int y,int u,int v,int width,Color c){
    HPEN p=CreatePen(PS_SOLID,width,c);HGDIOBJ old=SelectObject(dc,p);
    MoveToEx(dc,x,y,NULL);LineTo(dc,u,v);SelectObject(dc,old);DeleteObject(p);
}
static void txt(int x,int y,int w,int h,HFONT f,Color c,LPCWSTR str,int center){
    RECT r={x,y,x+w,y+h};
    SelectObject(dc,f);SetTextColor(dc,c);
    DrawTextW(dc,str,-1,&r,DT_NOPREFIX|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|(center?DT_CENTER:0));
}
static void hit(int id,int x,int y,int w,int h){
    hits[hitCount++]=(Hit){{x,y,x+w,y+h},id};
}
static int atPoint(int x,int y){
    POINT p={x,y};
    for(int i=0;i<hitCount;i++)if(PtInRect(&hits[i].rect,p))return hits[i].id;
    return 0;
}
static void card(int y,int h){
    box(228,y,552,h,15,edge);box(229,y+1,550,h-2,14,panel);
}
static void button(int id,int x,int y,int w,int h,LPCWSTR s,int strong){
    hit(id,x,y,w,h);
    box(x,y,w,h,9,strong?primary:(hover==id?tint:track));
    txt(x,y+(pressed==id),w,h,bold,strong?white:(hover==id?secondary:ink),s,1);
    if(hover==id && strong)line(x+13,y+h-5,x+w-13,y+h-5,1,white);
}
static void toggle(int id,int x,int y,int on,int enabled){
    Color c=on?primary:(dark?RGB(105,115,138):RGB(157,169,185));
    box(x,y,42,24,12,enabled?c:edge);
    box(x+(on?21:3),y+3,18,18,9,white);
}
static void switchRow(int id,int y,LPCWSTR label,LPCWSTR hint,int on,int enabled){
    if(enabled)hit(id,235,y,538,64);
    if(enabled && hover==id)box(236,y+3,536,58,9,tint);
    txt(248,y+8,445,24,bold,enabled?ink:muted,label,0);
    txt(248,y+32,465,21,tiny,muted,hint,0);
    toggle(id,716,y+20,on,enabled);
}
static void iconAt(int i,int x,int y,Color c){
    if(i==0){
        box(x+2,y,14,20,7,c);box(x+4,y+2,10,16,5,tabIndex==i?tint:hover==100+i?track:panel);
        box(x+8,y+4,2,6,1,c);
    }else if(i==1){
        for(int j=0;j<4;j++)box(x+(j%2)*10,y+1+(j/2)*10,7,7,2,c);
    }else if(i==2){
        box(x,y+1,18,18,9,c);
        SaveDC(dc);IntersectClipRect(dc,x+9,y,x+19,y+20);
        box(x+2,y+3,14,14,7,tabIndex==i?tint:hover==100+i?track:panel);RestoreDC(dc,-1);
    }else if(i==4){
        line(x+9,y+1,x+9,y+13,2,c);
        line(x+3,y+7,x+9,y+13,2,c);line(x+9,y+13,x+15,y+7,2,c);
        line(x,y+18,x+18,y+18,2,c);
    }else for(int j=0;j<3;j++){
        line(x,y+4+j*6,x+18,y+4+j*6,2,c);box(x+2+(j==1?8:0),y+1+j*6,6,6,3,c);
    }
}
static void side(void){
    box(0,0,200,HEIGHT,0,panel);box(199,0,1,HEIGHT,0,edge);
    box(20,24,36,36,11,primary);
    for(int j=0;j<2;j++){
        line(29,35+j*7,38,41+j*7,3,white);line(38,41+j*7,47,35+j*7,3,white);
    }
    txt(67,23,126,36,brand,ink,L"Glide Scroll",0);
    for(int i=0;i<5;i++){
        int id=100+i,y=98+47*i;
        hit(id,12,y,175,41);
        Color c=tabIndex==i?secondary:ink;
        if(tabIndex==i || hover==id)box(12,y,175,41,10,tabIndex==i?tint:track);
        iconAt(i,25,y+10,c);txt(55,y,129,41,tabIndex==i?bold:normal,c,tabs[i],0);
    }
    box(18,434,162,1,0,edge);
    hit(1,12,446,175,44);
    if(hover==1)box(12,446,175,44,9,track);
    txt(22,446,110,44,bold,paused?muted:ink,paused?L"На паузе":L"Включено",0);
    toggle(1,132,456,!paused,1);
    txt(22,498,80,31,tiny,muted,L"Версия " VERSION_W,0);
    hit(3,108,495,77,37);
    txt(108,495,77,37,normal,hover==3?secondary:muted,L"Выход",1);
}
static void segment(int id,int y,int n,int selected,LPCWSTR label,LPCWSTR *labels){
    txt(248,y,165,40,bold,ink,label,0);
    box(410,y,348,40,10,track);
    for(int i=0;i<n;i++){
        int x=410+i*(348/n),w=348/n;
        hit(id+i,x,y,w,40);
        if(selected==i || hover==id+i)box(x+3,y+3,w-6,34,8,selected==i?primary:tint);
        txt(x,y,w,40,bold,selected==i?white:hover==id+i?secondary:muted,labels[i],1);
    }
}
static void scrolling(void){
    LPCWSTR steps[]={L"2",L"3",L"4",L"6"},modes[]={L"170 мс",L"420 мс",L"720 мс"};
    wchar_t s[96];
    card(77,190);
    segment(10,95,4,speed,L"Шаг в строках",steps);
    segment(20,153,3,duration,L"Длительность",modes);
    txt(248,211,160,40,bold,ink,L"Частота",0);
    swprintf(s,96,rateMode?L"%d Гц":L"Авто  ·  %d Гц",rate);
    button(35,410,211,348,40,s,0);
    line(733,229,738,234,2,muted);line(738,234,743,229,2,muted);
    card(280,132);
    switchRow(30,282,L"Ускорение",L"При быстром вращении страница проходит дальше",accel,1);
    box(248,346,510,1,0,edge);
    switchRow(31,347,L"Дробные шаги",L"Сглаживать мелкие движения высокоточного колеса",precise,1);
    card(425,102);
    txt(248,437,210,27,bold,ink,L"Проверка колеса",0);
    if(!lines||lines==WHEEL_PAGESCROLL)lstrcpyW(s,L"Включите строки в Windows");
    else if(frames)swprintf(s,96,L"Событий %u   ·   %.0f мс",frames,received-started);
    else lstrcpyW(s,L"Покрутите колесо здесь");
    txt(248,467,219,29,tiny,muted,s,0);
    box(480,439,279,74,10,tint);
    SaveDC(dc);IntersectClipRect(dc,490,443,750,509);
    int base=(int)floor(offset/20);
    for(int j=0;j<5;j++){
        int n=base+j,y=447+(int)round(n*20-offset);
        box(500,y,7,7,3,secondary);box(521,y,74+((n*47%142+142)%142),7,3,secondary);
    }
    RestoreDC(dc,-1);
}
static void applications(void){
    int count=choosing?availableCount:excludedCount;
    wchar_t text[128];
    txt(229,68,550,24,normal,muted,choosing?L"Выберите программу, в которой нужна обычная прокрутка.":L"В этих программах Glide не меняет события колеса.",0);
    button(110,228,108,213,40,choosing?L"Назад к исключениям":L"+  Из открытых окон",!choosing);
    button(111,451,108,169,40,L"Выбрать .exe",0);
    if(choosing)button(112,630,108,150,40,L"Обновить",0);
    card(165,300);
    if(!count){
        box(480,243,48,48,14,tint);line(493,267,515,267,2,secondary);line(504,256,504,278,2,secondary);
        txt(238,306,530,30,brand,ink,choosing?L"Нет доступных окон":L"Исключений пока нет",1);
        txt(238,345,530,25,normal,muted,choosing?L"Откройте программу и нажмите «Обновить».":L"Добавьте открытое приложение или выберите файл.",1);
    }
    for(int j=0;j<PER_PAGE;j++){
        int i=pageIndex*PER_PAGE+j;
        if(i>=count)break;
        int y=165+50*j;
        if(j)box(246,y,514,1,0,edge);
        LPCWSTR name=choosing?available[i]:excluded[i];
        box(247,y+10,30,30,8,tint);
        WCHAR initial[]={name[0],0};CharUpperBuffW(initial,1);
        txt(247,y+10,30,30,bold,secondary,initial,1);
        txt(290,y,339,50,normal,ink,name,0);
        button(120+j,643,y+9,118,32,choosing?L"Добавить":L"Убрать",0);
    }
    int pages=(count+PER_PAGE-1)/PER_PAGE;
    if(pages>1){
        swprintf(text,128,L"Страница %d из %d",pageIndex+1,pages);
        txt(230,482,220,36,normal,muted,text,0);
        if(pageIndex)button(113,565,482,100,36,L"Назад",0);
        if(pageIndex+1<pages)button(114,675,482,105,36,L"Далее",0);
    }else txt(230,481,550,38,tiny,muted,L"Правило действует для всех файлов с таким именем.",0);
}
static void appearance(void){
    LPCWSTR themes[]={L"Системная",L"Светлая",L"Тёмная"};
    LPCWSTR names[]={L"Мята",L"Индиго",L"Ирис",L"Роза",L"Янтарь"};
    card(77,202);txt(248,91,425,28,bold,ink,L"Тема окна",0);
    for(int i=0;i<3;i++){
        int x=248+i*174;
        hit(130+i,x,130,162,129);
        box(x,130,162,129,12,theme==i?secondary:hover==130+i?muted:edge);
        box(x+2,132,158,125,10,theme==i?tint:panel);
        for(int j=0;j<2;j++){
            if(i && i!=j+1)continue;
            SaveDC(dc);
            if(!i)IntersectClipRect(dc,x+81*j,130,x+81*j+81,230);
            Color canvas=j?RGB(27,32,42):RGB(236,239,245),surface=j?RGB(51,58,75):white;
            box(x+11,141,140,74,7,canvas);box(x+17,147,31,62,5,surface);
            box(x+21,155,23,7,3,primary);box(x+55,147,89,26,5,surface);
            box(x+55,179,89,30,5,surface);box(x+62,158,42,5,2,canvas);
            box(x+116,156,20,9,4,primary);box(x+62,189,74,9,4,canvas);
            RestoreDC(dc,-1);
        }
        txt(x,219,162,34,bold,theme==i?secondary:ink,themes[i],1);
    }
    card(294,140);
    txt(248,308,470,27,bold,ink,L"Акцентный цвет",0);
    for(int i=0;i<5;i++){
        int x=243+105*i;
        hit(140+i,x,341,100,84);
        if(hover==140+i)box(x,341,100,84,10,track);
        if(accent==i)box(x+28,345,44,44,22,secondary);
        box(x+30,347,40,40,20,panel);
        box(x+33,350,34,34,17,colors[i]);
        if(accent==i){
            line(x+42,367,x+48,373,3,white);line(x+48,373,x+58,361,3,white);
        }
        txt(x,391,100,28,normal,accent==i?secondary:muted,names[i],1);
    }
    txt(230,450,550,39,normal,muted,L"Изменения применяются сразу и сохраняются автоматически.",0);
}
static void compatibility(void){
    card(77,160);
    switchRow(32,88,L"Одна строка в Windows",L"До паузы или выхода. Влияет и на исключённые программы.",lines==1,!paused && (original||lines!=1));
    box(248,157,510,1,0,edge);
    switchRow(33,163,L"Только целые шаги",L"Для старых программ. Требуется одна строка в Windows.",whole,!paused && lines==1);
    card(253,158);
    txt(248,269,492,28,bold,ink,L"Расширение Glide-Web",0);
    txt(248,304,515,23,normal,muted,L"Если установлено расширение, добавьте браузер в исключения,",0);
    txt(248,328,515,23,normal,muted,L"чтобы избежать двойного сглаживания.",0);
    button(101,248,361,218,36,L"Открыть исключения",0);
}
static void updatePanel(void){
    int busy=activeJob!=NULL, ready=checkStatus==READY;
    WCHAR s[100];
    card(77,181);
    if(ready)swprintf(s,100,L"Glide Scroll %ls   →   %ls",VERSION_W,pendingVersion);
    else swprintf(s,100,L"Glide Scroll %ls   ·   Windows x64",VERSION_W);
    txt(248,90,512,28,brand,ink,s,0);
    txt(248,121,510,24,normal,checkStatus>READY?muted:secondary,messages[checkStatus],0);
    if(ready)button(157,248,152,225,34,L"Перезапустить Glide",1);
    else if(connected && !busy && !editingToken && checkStatus!=RECOVERY)
        button(151,248,152,249,34,L"Проверить и установить",1);
    else txt(248,150,510,34,tiny,muted,L"Обновляется только Glide.exe. Настройки сохраняются.",0);
    box(248,193,510,1,0,edge);
    switchRow(150,194,L"Автообновление",L"При запуске и каждые 12 часов. Применится после перезапуска.",
              autoUpdate,connected && !busy && !editingToken && !ready && checkStatus!=RECOVERY);
    card(273,252);
    txt(248,288,338,29,brand,ink,L"Доступ к GitHub",0);
    txt(565,288,196,29,bold,connected?secondary:muted,connected?L"Подключён":L"Не подключён",1);
    if(editingToken){
        txt(248,322,510,34,normal,ink,L"Вставьте fine-grained токен для syzeXq/GlideScroll",0);
        txt(248,404,510,23,tiny,muted,L"Токен сохранится в диспетчере учётных данных Windows.",0);
        txt(248,426,510,23,tiny,muted,L"Подключение включит автоматическую установку обновлений.",0);
        button(153,248,464,200,39,L"Подключить",1);
        button(155,460,464,120,39,L"Отмена",0);
    }else{
        txt(248,327,511,23,normal,ink,L"Приватный репозиторий  ·  syzeXq/GlideScroll",0);
        txt(248,358,510,22,tiny,muted,L"Создайте fine-grained токен только для GlideScroll.",0);
        txt(248,381,510,22,tiny,muted,L"В разделе Permissions выберите Contents → Read-only.",0);
        txt(248,404,510,22,tiny,muted,L"Токен хранится в диспетчере учётных данных Windows.",0);
        if(!busy){
            button(154,248,459,153,39,L"Создать токен",0);
            if(!ready && checkStatus!=RECOVERY)
                button(152,411,459,176,39,connected?L"Сменить токен":L"Ввести токен",1);
            if(connected)button(156,597,459,161,39,L"Отключить",0);
        }
    }
}
static void paint(HWND h){
    PAINTSTRUCT ps;
    HDC out=BeginPaint(h,&ps);
    dc=CreateCompatibleDC(out);
    HBITMAP bmp=CreateCompatibleBitmap(out,WIDTH,HEIGHT);
    HGDIOBJ old=SelectObject(dc,bmp);
    SelectObject(dc,GetStockObject(NULL_PEN));SelectObject(dc,GetStockObject(DC_BRUSH));
    SetBkMode(dc,TRANSPARENT);
    hitCount=0;
    box(0,0,WIDTH,HEIGHT,0,bg);
    side();
    txt(228,17,545,47,heading,ink,tabIndex==1 && choosing?L"Открытые приложения":tabs[tabIndex],0);
    if(tabIndex==0)scrolling();
    if(tabIndex==1)applications();
    if(tabIndex==2)appearance();
    if(tabIndex==3)compatibility();
    if(tabIndex==4)updatePanel();
    for(int j=0;j<hitCount;j++)if(focused==hits[j].id){
        RECT r=hits[j].rect;InflateRect(&r,1,1);
        HBRUSH b=CreateSolidBrush(secondary);FrameRect(dc,&r,b);DeleteObject(b);
    }
    BitBlt(out,0,0,WIDTH,HEIGHT,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);EndPaint(h,&ps);
}
static void chooseRate(void){
    HMENU m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,40,L"Авто по монитору");
    for(int j=1;j<(int)ARRAYSIZE(rates);j++){
        wchar_t hz[24];swprintf(hz,24,L"%d Гц",rates[j]);AppendMenuW(m,MF_STRING,40+j,hz);
    }
    CheckMenuRadioItem(m,40,39+ARRAYSIZE(rates),40+rateMode,MF_BYCOMMAND);
    POINT p={410,252};ClientToScreen(wnd,&p);
    int id=TrackPopupMenu(m,TPM_RETURNCMD,p.x,p.y,0,wnd,NULL);
    DestroyMenu(m);
    if(id>=40 && id<40+(int)ARRAYSIZE(rates)){
        rateMode=id-40;
        RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Rate21",REG_DWORD,&rateMode,sizeof rateMode);
        rate=rateAt(p);
    }
}
static void action(int id){
    if(!id || menuOpen)return;
    if(id==157 && checkStatus==READY){restartRequested=1;DestroyWindow(wnd);return;}
    if(id==3){DestroyWindow(wnd);return;}
    if(id==1){pauseGlide();return;}
    stop();menuOpen=1;
    if(id>=150 && id<=156)updateAction(id);
    if(id>=100 && id<=104){closeTokenBox();tabIndex=id-100;choosing=pageIndex=0;}
    if(id==110){if(choosing)choosing=pageIndex=0;else listWindows();}
    if(id==111)browseFile();
    if(id==112)listWindows();
    if(id==113 && pageIndex)pageIndex--;
    if(id==114)pageIndex++;
    if(id>=120 && id<120+PER_PAGE){
        int i=pageIndex*PER_PAGE+id-120;
        if(choosing){if(i<availableCount)addApp(available[i]);}
        else removeApp(i);
    }
    if(id>=130 && id<133)theme=id-130;
    if(id>=140 && id<145)accent=id-140;
    if(id>=130 && id<145){
        DWORD pref=theme+4*accent;
        RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Style23",REG_DWORD,&pref,sizeof pref);
        setPalette();
    }
    if(id==35)chooseRate();
    if(id>=10 && id<=13)speed=id-10;
    if(id>=20 && id<=22)duration=id-20;
    if(id==30)accel=!accel;
    if(id==31)precise=!precise;
    if(id==32 && !oneLine(!original))MessageBoxW(wnd,L"Проверьте параметры колеса в Windows.",title,MB_OK);
    if(id==33 && lines==1)whole=!whole;
    if(id>=10 && id<=31){
        DWORD value=speed+4*duration+16*accel+32*precise;
        RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Profile2",REG_DWORD,&value,sizeof value);
    }
    menuOpen=0;hover=0;
    InvalidateRect(wnd,NULL,FALSE);UpdateWindow(wnd);
}
static void menu(void){
    if(menuOpen)return;
    stop();menuOpen=1;
    HMENU m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,100,L"Прокрутка");
    AppendMenuW(m,MF_STRING,101,L"Исключения");
    AppendMenuW(m,MF_STRING,102,L"Оформление");
    AppendMenuW(m,MF_STRING,104,L"Обновления");
    AppendMenuW(m,MF_SEPARATOR,0,NULL);
    AppendMenuW(m,MF_STRING,1,paused?L"Включить":L"Пауза");
    AppendMenuW(m,MF_STRING,3,L"Выход");
    POINT p;GetCursorPos(&p);SetForegroundWindow(wnd);
    int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,wnd,NULL);
    DestroyMenu(m);menuOpen=0;
    PostMessageW(wnd,WM_NULL,0,0);
    action(id);if(id>=100)show();
}
