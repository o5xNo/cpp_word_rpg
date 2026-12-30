//視窗:遊戲自己開一個視窗,先把圖片畫在畫布上,放大以後再寫字。也負責讀按鍵
//文字一格在畫布上是8*16點,地圖的一格是16*16點。images資料夾不見的話,地圖會改用文字顯示
//測試程式會先定義NO_WINDOW,這樣就不會真的開視窗

const int SCREEN_ROWS=29,SCREEN_COLS=100;
const int ART_W=SCREEN_COLS*8,ART_H=SCREEN_ROWS*16;
CHAR_INFO screen[SCREEN_ROWS][SCREEN_COLS]; //文字
unsigned art[ART_W*ART_H];                  //畫布,每一點是0xRRGGBB

//文字的16種顏色
const unsigned text_color[16]={0x0c0c14,0x2d58c8,0x2e9e4f,0x3a96dd,0xd02c3c,0x9a40b0,0xc89a2c,0xc4c8d4,
	0x70748a,0x5b93ff,0x4fd860,0x6fe0e8,0xff5a64,0xe884f4,0xffe27a,0xffffff};

//gdi32、gdiplus和imm32在執行時才載入,編譯時就不用多加參數
typedef HDC (WINAPI *Make_dc)(HDC);
typedef HBITMAP (WINAPI *Make_dib)(HDC,const BITMAPINFO*,UINT,void**,HANDLE,DWORD);
typedef HGDIOBJ (WINAPI *Select_object)(HDC,HGDIOBJ);
typedef BOOL (WINAPI *Delete_object)(HGDIOBJ);
typedef int (WINAPI *Stretch_dib)(HDC,int,int,int,int,int,int,int,int,const void*,const BITMAPINFO*,UINT,DWORD);
typedef BOOL (WINAPI *Copy_bits)(HDC,int,int,int,int,HDC,int,int,DWORD);
typedef HFONT (WINAPI *Make_font)(int,int,int,int,int,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,LPCWSTR);
typedef BOOL (WINAPI *Text_out)(HDC,int,int,UINT,const RECT*,LPCWSTR,UINT,const INT*);
typedef COLORREF (WINAPI *Set_color)(HDC,COLORREF);
typedef int (WINAPI *Set_mode)(HDC,int);
Make_dc make_dc;
Make_dib make_dib;
Select_object select_object;
Delete_object delete_object;
Stretch_dib stretch_dib;
Copy_bits copy_bits;
Make_font make_font;
Text_out text_out;
Set_color set_text_color,set_back_color;
Set_mode set_back_mode;
typedef int (WINAPI *Gdip_start)(ULONG_PTR*,const void*,void*);
typedef int (WINAPI *Gdip_open)(const WCHAR*,void**);
typedef int (WINAPI *Gdip_size)(void*,UINT*);
typedef int (WINAPI *Gdip_pixel)(void*,int,int,unsigned*);
typedef int (WINAPI *Gdip_close)(void*);
Gdip_open gdip_open;
Gdip_size gdip_width,gdip_height;
Gdip_pixel gdip_pixel;
Gdip_close gdip_close;

HWND window;
HDC back_dc;           //背景的畫面,畫好了才一次貼到視窗上
HBITMAP back_bitmap;
unsigned* back_dots;
int back_w,back_h;     //視窗裡面有多大
int draw_x,draw_y,draw_w,draw_h; //遊戲畫在視窗的哪裡。視窗太寬或太高的時候旁邊會留黑邊
bool pictures_ready;   //找得到images資料夾
int now_time=9999;     //動畫的時鐘,千分之一秒
int busy_until;        //還有特效要放到什麼時候
bool closing;          //按了視窗的X
vector<int> keys;      //還沒處理的按鍵
const int KEY_HELD=100000; //按住不放的鍵多加這個數字
//方向鍵加上256才不會跟字母搞混
const int KEY_UP=256+72;
const int KEY_RIGHT=256+77;
const int KEY_DOWN=256+80;
const int KEY_LEFT=256+75;
const int KEY_ESC=27;
//用滑鼠點的時候多出來的:清單的第幾列、第幾個分頁、地圖(再加上點到第幾列第幾個字)、滾輪
const int KEY_ROW=1000,KEY_TAB=2000,KEY_MAP=10000;
const int KEY_WHEEL_UP=3000,KEY_WHEEL_DOWN=3001;

//======== 圖片 ========
struct Picture{
	string name;
	int w,h;
	vector<unsigned> dots; //透明度、紅、綠、藍各8位
};
vector<Picture> pictures;

wstring to_wide(string text){
	wchar_t buffer[MAX_PATH];
	int n=MultiByteToWideChar(CP_UTF8,0,text.c_str(),-1,buffer,MAX_PATH);
	return n>0?wstring(buffer):wstring();
}

//圖檔是放大8倍的,每8點取一點就會變回原本的大小。找不到就是0*0
void load_picture(Picture& p){
	const char* folders[11]={"地圖","怪物","王","角色","特效","武器","防具","飾品","道具","擺設","封面"};
	p.w=p.h=0;
	for(int i=0;i<11 && pictures_ready && p.w==0;i++){
		void* image=NULL;
		UINT w=0,h=0;
		if(gdip_open(to_wide(string("images/")+folders[i]+"/"+p.name+".png").c_str(),&image)!=0 || image==NULL)continue;
		gdip_width(image,&w);
		gdip_height(image,&h);
		p.w=w/8;
		p.h=h/8;
		p.dots.assign(p.w*p.h,0);
		for(int n=0;n<p.w*p.h;n++)gdip_pixel(image,n%p.w*8+4,n/p.w*8+4,&p.dots[n]);
		gdip_close(image);
	}
}

//名稱是name的圖片是第幾張,第一次用到才會讀檔案
int find_picture(string name){
	const int SIZE=4096;
	static int slot[SIZE]; //0是空的,不然是第幾張+1
	unsigned h=5381;
	for(size_t i=0;i<name.size();i++)h=h*33+(unsigned char)name[i];
	for(h%=SIZE;slot[h]!=0;h=(h+1)%SIZE)if(pictures[slot[h]-1].name==name)return slot[h]-1;
	Picture p;
	p.name=name;
	load_picture(p);
	pictures.push_back(p);
	slot[h]=pictures.size();
	return pictures.size()-1;
}

bool has_picture(string name){
	return pictures[find_picture(name)].w>0;
}

//======== 畫布 ========
//要畫的東西先記下來,等待按鍵的時候可以一直重畫,圖片才會動
struct Art{
	int picture;     //第幾張圖,-1是色塊
	int x,y,w,h;     //畫在畫布的哪裡。w和h只有色塊才用
	unsigned color;  //色塊的顏色,或是圖片要染成什麼顏色
	int mix;         //染色百分之幾
	int alpha;       //不透明百分之幾
	double zoom;     //放大幾倍
	double turn;     //順時針轉幾個45度
	int flip;        //1左右相反 2上下相反 3都相反
	int move;        //1是上下輕輕晃動,2是一閃一閃,3是一直轉,4是倒著轉
	int who;         //是誰的圖,會跟著牠一起動,-1是不會動的東西
	bool body;       //是牠的身體,不是影子或血條
	double tall;     //高度再乘幾倍,壓扁或拉長用
	int gone;        //少掉百分之幾的點,消失的時候用
};
vector<Art> drawings;
int drawing_who=-1; //正在畫誰,下面兩個函式會記到who
int field_size;     //drawings的前幾個是地圖上的東西,會動。其他的是標題和資訊
bool acting;        //正在看記憶水晶,地圖的地方改成畫舞台,在memory.h
void draw_moving(); //畫地圖上會動的東西和特效,在effect.h
bool on_cover;      //正在看封面
void draw_cover();  //畫會動的封面,在title.h
struct Big_text{
	string text;
	int x,y,size;    //中間的位置和字的大小,用畫布的點算
	int color;
};
vector<Big_text> big_texts;
vector<Big_text> flying_texts; //特效的字,每次重畫都會重放

Art make_art(int picture,int x,int y,int w=0,int h=0,unsigned color=0,int alpha=100){
	Art a={picture,x,y,w,h,color,0,alpha,1,0,0,0,drawing_who,false,1,0};
	return a;
}

//畫一張圖,回傳它可以再改其他設定
Art& add_picture(int picture,int x,int y){
	drawings.push_back(make_art(picture,x,y));
	return drawings.back();
}

Art& add_fill(int x,int y,int w,int h,unsigned color,int alpha=100){
	drawings.push_back(make_art(-1,x,y,w,h,color,alpha));
	return drawings.back();
}

//可以用滑鼠點的地方,用文字的格子算位置和大小。點下去就等於按了key這個鍵
struct Button{
	int y,x,h,w;
	int key;
};
vector<Button> buttons;
void add_button(int y,int x,int h,int w,int key){
	Button b={y,x,h,w,key};
	buttons.push_back(b);
}

//滑鼠指到會出現說明的地方,高度都是1列
struct Tip{
	int y,x,w;
	string name,text;
	int color;       //名稱和外框的顏色
};
vector<Tip> tips;
POINT mouse={-1,-1}; //滑鼠在視窗的哪一點,-1是不在視窗裡
void add_tip(int y,int x,int w,string name,string text,int color){
	Tip t={y,x,w,name,text,color};
	tips.push_back(t);
}

//視窗的這一點是哪個鍵,0是沒有東西可以點
int button_at(int mouse_x,int mouse_y){
	if(mouse_x<draw_x || mouse_y<draw_y || mouse_x>=draw_x+draw_w || mouse_y>=draw_y+draw_h)return 0;
	int x=(mouse_x-draw_x)*SCREEN_COLS/draw_w;
	int y=(mouse_y-draw_y)*SCREEN_ROWS/draw_h;
	for(int i=(int)buttons.size()-1;i>=0;i--){ //後面加的在上面
		Button& b=buttons[i];
		if(y>=b.y && y<b.y+b.h && x>=b.x && x<b.x+b.w)return b.key==KEY_MAP?b.key+y*SCREEN_COLS+x:b.key;
	}
	return 0;
}

//字和圖片混在一起的時候用:圖片佔2格文字,也就是地圖的一格
void put_picture(int y,int x,string name,int zoom=1){
	int n=find_picture(name);
	if(pictures[n].w>0)add_picture(n,x*8+(16-min(pictures[n].w,16))*zoom/2,y*16+(16-min(pictures[n].h,16))*zoom/2).zoom=zoom;
}

//畫圖要算很多點,這一段請編譯器最佳化
#pragma GCC push_options
#pragma GCC optimize("O2")

unsigned mix_color(unsigned a,unsigned b,int percent){ //b佔百分之幾
	int n=percent*256/100;
	unsigned rb=((a&0xff00ff)*(256-n)+(b&0xff00ff)*n)>>8&0xff00ff;
	unsigned g=((a&0xff00)*(256-n)+(b&0xff00)*n)>>8&0xff00;
	return rb|g;
}

int bob(const Art& a){ //上下晃動,每張圖的時間錯開
	return a.move==1?(now_time/390+a.x/16)%2:0;
}

void draw_art(const Art& a){
	const int y0=a.y-bob(a);
	int alpha=a.alpha;
	if(a.move==2)alpha=alpha*(70+30*(now_time/260%2))/100;
	if(a.picture==-1){
		for(int y=max(y0,0);y<min(y0+a.h,ART_H);y++){
			for(int x=max(a.x,0);x<min(a.x+a.w,ART_W);x++)art[y*ART_W+x]=alpha>=100?a.color:mix_color(art[y*ART_W+x],a.color,alpha);
		}
		return;
	}
	const Picture& p=pictures[a.picture];
	const double zoom_y=a.zoom*a.tall;
	if(p.w==0 || a.zoom<0.05 || zoom_y<0.05)return;
	const double w=p.w*a.zoom,h=p.h*zoom_y;
	const double middle_x=a.x+w/2,middle_y=y0+p.h*a.zoom-h/2; //壓扁的時候底邊不動
	const double spin=a.move==3 || a.move==4?now_time%4800/600.0:0; //轉一圈4.8秒
	const double turn=(a.turn+(a.move==3?spin:-spin))*PI/4;
	const double c=cos(turn),s=sin(turn);
	const double room_x=(fabs(c)*w+fabs(s)*h)/2,room_y=(fabs(s)*w+fabs(c)*h)/2; //轉了以後佔多大
	const int left=max((int)ceil(middle_x-room_x-0.5),0),right=min((int)floor(middle_x+room_x-0.5),ART_W-1);
	const int top=max((int)ceil(middle_y-room_y-0.5),0),bottom=min((int)floor(middle_y+room_y-0.5),ART_H-1);
	const int ONE=65536; //圖片上的位置用整數算比較快,65536是一點
	const int right_x=(int)(c/a.zoom*ONE),right_y=(int)(-s/zoom_y*ONE);
	for(int y=top;y<=bottom;y++){
		const double dx=left+0.5-middle_x,dy=y+0.5-middle_y;
		int from_x=(int)floor(((dx*c+dy*s)/a.zoom+p.w/2.0)*ONE);
		int from_y=(int)floor(((dy*c-dx*s)/zoom_y+p.h/2.0)*ONE);
		for(int x=left;x<=right;x++,from_x+=right_x,from_y+=right_y){
			int sx=from_x>>16,sy=from_y>>16;
			if(sx<0 || sy<0 || sx>=p.w || sy>=p.h)continue;
			if(a.gone>0 && (sx*37+sy*71+sx*sy*13)%100<a.gone)continue;
			if(a.flip&1)sx=p.w-1-sx;
			if(a.flip&2)sy=p.h-1-sy;
			unsigned dot=p.dots[sy*p.w+sx];
			int see=(dot>>24)*alpha/255;
			if(see==0)continue;
			unsigned color=dot&0xffffff;
			if(a.mix>0)color=mix_color(color,a.color,a.mix);
			unsigned& to=art[y*ART_W+x];
			to=see>=100?color:mix_color(to,color,see);
		}
	}
}

//以(x,y)為中心的圓弧,從tail到head(跟turn一樣一格是45度),越靠近尾巴越細越淡。差8格以上就是一整圈
void draw_arc(double x,double y,double size,double thick,double tail,double head,unsigned color,int alpha){
	const bool ring=fabs(head-tail)>=8;
	for(int i=max((int)(y-size),0);i<=min((int)(y+size),ART_H-1);i++){
		for(int j=max((int)(x-size),0);j<=min((int)(x+size),ART_W-1);j++){
			const double dx=j+0.5-x,dy=i+0.5-y;
			const double far_away=dx*dx+dy*dy;
			if(far_away>size*size || (size>thick && far_away<(size-thick)*(size-thick)))continue;
			double part=1; //離尾巴多遠,1是頭
			if(!ring){
				part=(atan2(dx,-dy)*4/PI-tail)/(head-tail);
				const double circle=8/fabs(head-tail);
				part-=floor(part/circle)*circle;
				if(part>1 || size-sqrt(far_away)>thick*part)continue;
			}
			unsigned& to=art[i*ART_W+j];
			to=mix_color(to,color,(int)(alpha*part));
		}
	}
}

//記憶水晶的舞台畫在畫布左上角的400*160點,放大成2倍。越靠近邊緣越紫,像從水晶外面往裡面看
void enlarge_stage(){
	for(int y=319;y>=0;y--){ //從後面開始放大,才不會蓋掉還沒用到的點
		const int dy=(y-160)*(y-160)*100/(160*160);
		for(int x=ART_W-1;x>=0;x--){
			const int far_away=dy+(x-ART_W/2)*(x-ART_W/2)/1600;
			art[y*ART_W+x]=mix_color(art[y/2*ART_W+x/2],0x2c1c60,min(max(far_away-70,0)*3/5,70));
		}
	}
}

//把記下來的東西照順序畫到畫布上
void compose(){
	for(int i=0;i<ART_W*ART_H;i++)art[i]=0x14162a;
	flying_texts.clear();
	if(field_size>0)draw_moving();
	if(acting)enlarge_stage();
	if(on_cover)draw_cover();
	for(size_t i=field_size;i<drawings.size();i++)draw_art(drawings[i]);
}
#pragma GCC pop_options

//======== 文字 ========
//大小是size的字型,chinese是0就用等寬的英文字型
HFONT text_font(int size,bool chinese){
	static vector<int> sizes;
	static vector<HFONT> fonts;
	int id=size*2+chinese;
	for(size_t i=0;i<sizes.size();i++)if(sizes[i]==id)return fonts[i];
	HFONT f=make_font(-size,0,0,0,chinese?FW_BOLD:FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,chinese?L"Microsoft JhengHei":L"Consolas");
	sizes.push_back(id);
	fonts.push_back(f);
	return f;
}

COLORREF text_rgb(int color){
	unsigned c=text_color[color&15];
	return RGB(c>>16,c>>8&255,c&255);
}

//大大的字,周圍有黑邊
void draw_big_text(Big_text& t){
	const double kx=draw_w/(double)SCREEN_COLS;
	const double ky=draw_h/(double)SCREEN_ROWS;
	wstring text=to_wide(t.text);
	int s=(int)(t.size*ky/16);
	int width=0;
	vector<INT> gaps;
	for(size_t i=0;i<text.size();i++){
		gaps.push_back(text[i]<128?s*3/5:s); //數字比較窄
		width+=gaps[i];
	}
	int left=draw_x+(int)(t.x*kx/8)-width/2;
	int top=draw_y+(int)(t.y*ky/16)-s*3/5;
	select_object(back_dc,text_font(s,true));
	for(int n=8;n>=0;n--){ //先畫周圍八個方向的黑邊
		int edge=max(s/24,1);
		set_text_color(back_dc,n==0?text_rgb(t.color):RGB(10,10,20));
		text_out(back_dc,left+(n==0?0:((n-1)%3-1)*edge*(n==5?0:1)),top+(n==0?0:((n-1)/3-1)*edge),0,NULL,text.c_str(),text.size(),&gaps[0]);
	}
}

//滑鼠指到的那一個說明,放在它的上面
void draw_tip(){
	const double kx=draw_w/(double)SCREEN_COLS;
	const double ky=draw_h/(double)SCREEN_ROWS;
	const int size=(int)(min(kx*2,ky)*0.84),edge=size/2;
	for(int i=(int)tips.size()-1;i>=0;i--){
		Tip& t=tips[i];
		RECT here={(LONG)(draw_x+t.x*kx),(LONG)(draw_y+t.y*ky),(LONG)(draw_x+(t.x+t.w)*kx),(LONG)(draw_y+(t.y+1)*ky)};
		if(!PtInRect(&here,mouse))continue;
		const wstring name=to_wide(t.name),text=to_wide("\n"+t.text);
		RECT box={0,0,size*20,0}; //一列最多20個中文字
		select_object(back_dc,text_font(size,true));
		DrawTextW(back_dc,(name+text).c_str(),-1,&box,DT_WORDBREAK|DT_CALCRECT); //先算要多大
		const int x=min((int)here.left,draw_x+draw_w-(int)box.right-edge*2); //太靠右邊就往左移
		OffsetRect(&box,x+edge,here.top-box.bottom-edge);
		for(int n=edge;n>edge-4;n-=2){ //外框和底色
			RECT area={box.left-n,box.top-n,box.right+n,box.bottom+n};
			set_back_color(back_dc,n==edge?text_rgb(t.color):RGB(18,20,38));
			text_out(back_dc,0,0,ETO_OPAQUE,&area,NULL,0,NULL);
		}
		set_text_color(back_dc,text_rgb(t.color));
		DrawTextW(back_dc,name.c_str(),-1,&box,DT_WORDBREAK);
		set_text_color(back_dc,text_rgb(15));
		DrawTextW(back_dc,text.c_str(),-1,&box,DT_WORDBREAK); //第一列是空的
		return;
	}
}

//把畫布放大到視窗的大小,再寫上文字
void draw_window(){
	BITMAPINFO from={{sizeof(BITMAPINFOHEADER),ART_W,-ART_H,1,32}};
	compose();
	stretch_dib(back_dc,draw_x,draw_y,draw_w,draw_h,0,0,ART_W,ART_H,art,&from,DIB_RGB_COLORS,SRCCOPY);
	const double kx=draw_w/(double)SCREEN_COLS;
	const double ky=draw_h/(double)SCREEN_ROWS;
	const int size=(int)(min(kx*2,ky)*0.84);
	for(int y=0;y<SCREEN_ROWS;y++){
		for(int x=0;x<SCREEN_COLS;){
			CHAR_INFO& c=screen[y][x];
			int start=x;
			int attribute=c.Attributes&~0x200;
			bool wide=(attribute&0x100)!=0;
			wchar_t text[SCREEN_COLS+1];
			INT gaps[SCREEN_COLS+1];
			int n=0;
			bool blank=true;
			while(x<SCREEN_COLS && (screen[y][x].Attributes&~0x200)==attribute){ //顏色和字型一樣的一起寫
				text[n]=screen[y][x].Char.UnicodeChar;
				if(text[n]!=' ')blank=false;
				int next=x+1+wide;
				gaps[n++]=(int)(next*kx)-(int)(x*kx);
				x=next;
			}
			int back=attribute>>4&15;
			RECT area={(LONG)(draw_x+start*kx),(LONG)(draw_y+y*ky),(LONG)(draw_x+x*kx),(LONG)(draw_y+(y+1)*ky)};
			if(back!=0){
				set_back_color(back_dc,text_rgb(back));
				text_out(back_dc,0,0,ETO_OPAQUE,&area,NULL,0,NULL);
			}
			if(blank)continue;
			select_object(back_dc,text_font(size,wide));
			set_text_color(back_dc,text_rgb(attribute));
			text_out(back_dc,area.left+(wide?(int)(kx*2-size)/2:0),area.top+(int)((ky-size*1.2)/2),0,NULL,text,n,gaps);
		}
	}
	for(size_t i=0;i<flying_texts.size();i++)draw_big_text(flying_texts[i]);
	for(size_t i=0;i<big_texts.size();i++)draw_big_text(big_texts[i]);
	draw_tip();
}

//背景的畫面要跟視窗一樣大
void resize_back(int w,int h){
	if(w<100 || h<60 || (w==back_w && h==back_h))return;
	back_w=w;
	back_h=h;
	draw_w=min(w,h*ART_W/ART_H);
	draw_h=min(h,w*ART_H/ART_W);
	draw_x=(w-draw_w)/2;
	draw_y=(h-draw_h)/2;
	BITMAPINFO info={{sizeof(BITMAPINFOHEADER),back_w,-back_h,1,32}};
	HBITMAP old=back_bitmap;
	back_bitmap=make_dib(back_dc,&info,DIB_RGB_COLORS,(void**)&back_dots,NULL,0);
	select_object(back_dc,back_bitmap);
	if(old!=NULL)delete_object(old);
	set_back_mode(back_dc,TRANSPARENT);
}

//視窗可以調的大小,0是放得進螢幕最大的那一種,最後一個是全螢幕
const int WINDOW_SIZES=6;
const char* size_name[WINDOW_SIZES]={"自動","最小","小","中","大","全螢幕"};
int window_size;

#ifndef NO_WINDOW
//======== 視窗、按鍵和滑鼠 ========
void resize_window(){
	RECT r;
	GetClientRect(window,&r);
	resize_back(r.right,r.bottom);
}

//畫面有改變就重新畫一次
DWORD shown_at; //上一次畫的時間
void show(){
	POINT p;
	if(GetCursorPos(&p) && WindowFromPoint(p)!=window)mouse.x=-1;
	shown_at=GetTickCount();
	draw_window();
	HDC dc=GetDC(window);
	copy_bits(dc,0,0,back_w,back_h,back_dc,0,0,SRCCOPY);
	ReleaseDC(window,dc);
}

LRESULT CALLBACK window_event(HWND w,UINT message_id,WPARAM a,LPARAM b){
	if(message_id==WM_KEYDOWN){
		int key=a==VK_UP?KEY_UP:a==VK_RIGHT?KEY_RIGHT:a==VK_DOWN?KEY_DOWN:a==VK_LEFT?KEY_LEFT:0;
		if(a>='A' && a<='Z')key=a-'A'+'a';
		if(a>='0' && a<='9')key=a;
		if(a>=VK_NUMPAD0 && a<=VK_NUMPAD9)key=a-VK_NUMPAD0+'0';
		if(a==VK_SPACE || a==VK_RETURN || a==VK_ESCAPE)key=a;
		if(b>>30&1)key=key!=0 && keys.empty()?key+KEY_HELD:0; //按住不放的最多留一個,放開後才不會一直動
		if(key!=0)keys.push_back(key);
		return 0;
	}
	if(message_id==WM_KEYUP && !keys.empty() && keys[0]>=KEY_HELD)keys.erase(keys.begin());
	if(message_id==WM_LBUTTONDOWN || message_id==WM_RBUTTONDOWN){ //右鍵是返回
		int key=message_id==WM_RBUTTONDOWN?KEY_ESC:button_at((short)LOWORD(b),(short)HIWORD(b));
		if(key!=0)keys.push_back(key);
		return 0;
	}
	if(message_id==WM_MOUSEMOVE){
		mouse.x=(short)LOWORD(b);
		mouse.y=(short)HIWORD(b);
		return 0;
	}
	if(message_id==WM_MOUSEWHEEL){
		keys.push_back((short)HIWORD(a)>0?KEY_WHEEL_UP:KEY_WHEEL_DOWN);
		return 0;
	}
	if(message_id==WM_SETCURSOR && LOWORD(b)==HTCLIENT){ //可以點的地方換成手指
		POINT p;
		GetCursorPos(&p);
		ScreenToClient(w,&p);
		int key=button_at(p.x,p.y);
		SetCursor(LoadCursor(NULL,key!=0 && key<KEY_MAP?IDC_HAND:IDC_ARROW));
		return 1;
	}
	if(message_id==WM_CLOSE){
		closing=true;
		return 0;
	}
	if(message_id==WM_ERASEBKGND)return 1;
	if(message_id==WM_SIZE && back_dc!=NULL){
		resize_window();
		show();
	}
	if(message_id==WM_PAINT && back_dc!=NULL){
		PAINTSTRUCT p;
		HDC dc=BeginPaint(w,&p);
		copy_bits(dc,0,0,back_w,back_h,back_dc,0,0,SRCCOPY);
		EndPaint(w,&p);
		return 0;
	}
	return DefWindowProcW(w,message_id,a,b);
}

//處理Windows送來的訊息,按鍵會放進keys
void read_events(){
	MSG m;
	while(PeekMessageW(&m,NULL,0,0,PM_REMOVE))DispatchMessageW(&m);
}

bool key_waiting(){
	read_events();
	return !keys.empty() || closing;
}

//等待的時候動畫會繼續動。平常每隔一小段時間畫一次就好,特效還沒放完就要一直畫
void next_frame(){
	const int passed=min((int)(GetTickCount()-shown_at),130);
	if(passed<(now_time<=busy_until?15:on_cover?50:130) || IsIconic(window))return;
	now_time+=passed;
	show();
}

void quit_game(); //關掉視窗之前要存檔

int read_key(){
	while(!key_waiting()){
		next_frame();
		MsgWaitForMultipleObjects(0,NULL,FALSE,now_time<=busy_until?5:30,QS_ALLINPUT);
	}
	if(closing)quit_game();
	int key=keys[0]%KEY_HELD;
	keys.erase(keys.begin());
	return key;
}

//停一下,時間是千分之一秒
void wait_time(int time){
	DWORD start=GetTickCount();
	read_events();
	while((int)(GetTickCount()-start)<time){
		Sleep(min(time,10));
		read_events();
	}
}

//把視窗調成設定的大小,放在螢幕中間。放不進螢幕就縮小
void set_window_size(){
	const int half[WINDOW_SIZES]={0,2,3,4,6,0}; //畫布的幾倍,用一半算:3就是1.5倍
	RECT area;
	SystemParametersInfoA(SPI_GETWORKAREA,0,&area,0);
	bool full=window_size==WINDOW_SIZES-1;
	DWORD style=(full?WS_POPUP:WS_OVERLAPPEDWINDOW)|WS_VISIBLE;
	RECT frame_size={0,0,0,0};
	AdjustWindowRect(&frame_size,style,FALSE);
	int room_w=area.right-area.left-(frame_size.right-frame_size.left);
	int room_h=area.bottom-area.top-(frame_size.bottom-frame_size.top);
	int n=half[window_size];
	if(n==0)for(n=6;n>2 && (ART_W*n/2>room_w || ART_H*n/2>room_h);n--);
	int w=min(ART_W*n/2,room_w)+frame_size.right-frame_size.left;
	int h=min(ART_H*n/2,room_h)+frame_size.bottom-frame_size.top;
	int x=area.left+(area.right-area.left-w)/2;
	int y=area.top+(area.bottom-area.top-h)/2;
	if(full){
		x=y=0;
		w=GetSystemMetrics(SM_CXSCREEN);
		h=GetSystemMetrics(SM_CYSCREEN);
	}
	if(IsZoomed(window))ShowWindow(window,SW_RESTORE);
	SetWindowLongW(window,GWL_STYLE,style);
	SetWindowPos(window,HWND_TOP,x,y,w,h,SWP_FRAMECHANGED|SWP_SHOWWINDOW);
	resize_window();
}

//打開視窗,失敗回傳false
bool open_window(){
	HMODULE user=GetModuleHandleA("user32.dll");
	typedef BOOL (WINAPI *Dpi)();
	Dpi dpi=(Dpi)GetProcAddress(user,"SetProcessDPIAware");
	if(dpi!=NULL)dpi(); //不要讓Windows把畫面放大變模糊
	WNDCLASSEXW c={sizeof(c)};
	c.lpfnWndProc=window_event;
	c.hInstance=GetModuleHandleA(NULL);
	c.lpszClassName=L"word_rpg";
	RegisterClassExW(&c);
	window=CreateWindowExW(0,c.lpszClassName,L"暴食的臉譜",WS_OVERLAPPEDWINDOW,0,0,ART_W,ART_H,NULL,NULL,c.hInstance,NULL);
	if(window==NULL)return false;
	typedef HIMC (WINAPI *Imm)(HWND,HIMC);
	Imm imm=(Imm)GetProcAddress(LoadLibraryA("imm32.dll"),"ImmAssociateContext");
	if(imm!=NULL)imm(window,0); //關掉這個視窗的輸入法,不然中文輸入時按字母沒有反應
	set_window_size();
	SetForegroundWindow(window);
	return true;
}
#else
//測試用:按鍵由測試程式決定,畫面只留在記憶體
void show();
bool key_waiting();
int read_key();
void wait_time(int time);
void set_window_size(){}
#endif

//載入需要的功能,回傳false是畫不出東西
bool setup_pictures(){
	HMODULE gdi=LoadLibraryA("gdi32.dll");
	make_dc=(Make_dc)GetProcAddress(gdi,"CreateCompatibleDC");
	make_dib=(Make_dib)GetProcAddress(gdi,"CreateDIBSection");
	select_object=(Select_object)GetProcAddress(gdi,"SelectObject");
	delete_object=(Delete_object)GetProcAddress(gdi,"DeleteObject");
	stretch_dib=(Stretch_dib)GetProcAddress(gdi,"StretchDIBits");
	copy_bits=(Copy_bits)GetProcAddress(gdi,"BitBlt");
	make_font=(Make_font)GetProcAddress(gdi,"CreateFontW");
	text_out=(Text_out)GetProcAddress(gdi,"ExtTextOutW");
	set_text_color=(Set_color)GetProcAddress(gdi,"SetTextColor");
	set_back_color=(Set_color)GetProcAddress(gdi,"SetBkColor");
	set_back_mode=(Set_mode)GetProcAddress(gdi,"SetBkMode");
	if(text_out==NULL || make_dib==NULL)return false;
	back_dc=make_dc(NULL);
	HMODULE plus=LoadLibraryA("gdiplus.dll");
	Gdip_start start=(Gdip_start)GetProcAddress(plus,"GdiplusStartup");
	gdip_open=(Gdip_open)GetProcAddress(plus,"GdipCreateBitmapFromFile");
	gdip_width=(Gdip_size)GetProcAddress(plus,"GdipGetImageWidth");
	gdip_height=(Gdip_size)GetProcAddress(plus,"GdipGetImageHeight");
	gdip_pixel=(Gdip_pixel)GetProcAddress(plus,"GdipBitmapGetPixel");
	gdip_close=(Gdip_close)GetProcAddress(plus,"GdipDisposeImage");
	struct{
		UINT version;
		void* debug;
		BOOL thread,codec;
	} input={1,NULL,FALSE,FALSE};
	ULONG_PTR token;
	pictures_ready=start!=NULL && gdip_pixel!=NULL && start(&token,&input,NULL)==0 && GetFileAttributesW(L"images")!=INVALID_FILE_ATTRIBUTES;
	return true;
}
