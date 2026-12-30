//畫面:把整個畫面的圖片和文字準備好,再用show一次畫出來,才不會閃爍
const int VIEW=22;     //地圖不管多大,畫面都固定顯示22*22格
const int HUD=45;      //右邊的資訊從第幾個字開始
int view_y,view_x;     //畫面左上角是地圖的哪一格
const int PLAYER_ID=MONSTERS,SHOT_ID=MONSTERS+1; //Art的who:第幾隻怪物、角色、第幾個丟出來的東西(加上SHOT_ID)

//UTF-8的一個字有幾個byte:英文和數字是1,中文是3
int char_size(char c){
	int n=(unsigned char)c;
	return n<128?1:n<224?2:n<240?3:4;
}

//中文字在畫面上佔2格。超過width格就換行,最多寫rows列。回傳寫到第幾列
int put_text(int y,int x,string text,int color,int width=SCREEN_COLS,int rows=1){
	int now=color;
	const int left=x;
	const int right=min(x+width,SCREEN_COLS);
	const int bottom=min(y+rows,SCREEN_ROWS);
	for(size_t i=0,size;i<text.size();i+=size){
		if(text[i]=='\1'){ //顏色記號
			now=text[i+1]==0?color:(unsigned char)text[i+1];
			size=2;
			continue;
		}
		size=char_size(text[i]);
		int wide=min((int)size,2);
		int word=wide; //連在一起的數字不拆成兩行
		bool starts=i==0 || text[i-1]==' ' || (unsigned char)text[i-1]>127;
		while(size==1 && starts && word<width && i+word<text.size() && text[i+word]>' ')word++;
		static const string marks=",!?:)。、」』"; //標點跟前一個字留在同一行
		for(size_t p=i+size;size>1 && p<text.size();p+=char_size(text[p])){
			if(marks.find(text.substr(p,char_size(text[p])))==string::npos)break;
			word+=min((int)char_size(text[p]),2);
		}
		if(x+wide>right || (x+word>right && x>left)){
			y++;
			x=left;
			if(text[i]==' ')continue; //新的一列不用空格開頭
		}
		if(y<0 || y>=bottom || x<0 || i+size>text.size())return y;
		wchar_t c=text[i];
		if(size>1)MultiByteToWideChar(CP_UTF8,0,&text[i],size,&c,1);
		for(int n=0;n<wide;n++){
			screen[y][x].Char.UnicodeChar=c;
			screen[y][x++].Attributes=now|(wide==1?0:n==0?0x100:0x200); //中文字的前半和後半
		}
	}
	return y;
}

void clear_screen(){
	for(int y=0;y<SCREEN_ROWS;y++)put_text(y,0,string(SCREEN_COLS,' '),7);
	drawings.clear();
	field_size=0;
	big_texts.clear();
	buttons.clear();
	tips.clear();
}

//補空格到固定寬度,太長就截掉(不會切壞中文字)
string fill_line(string text,int width){
	size_t end=0;
	while(end<text.size()){
		int size=char_size(text[end]);
		if(text[end]=='\1')size=2; //顏色記號不佔寬度
		else if(width<min(size,2))break;
		else width-=min(size,2);
		end+=size;
	}
	return text.substr(0,end)+string(width,' ');
}

//畫出來有多寬,顏色記號不算
int text_width(string text){
	int width=0;
	for(size_t i=0,size;i<text.size();i+=size){
		size=text[i]=='\1'?2:char_size(text[i]);
		if(text[i]!='\1')width+=min((int)size,2);
	}
	return width;
}

//一塊有邊框的底色,位置和大小用文字的格子算
void panel(int y,int x,int h,int w,unsigned inside=0x1b1f38){
	add_fill(x*8,y*16,w*8,h*16,0x4a5280);
	add_fill(x*8+1,y*16+1,w*8-2,h*16-2,inside);
}

//血條和資源條
void put_bar(int y,int x,int now,int full,int width,int color){
	const int w=width*8-2;
	add_fill(x*8,y*16+3,width*8,10,0x0a0b14);
	add_fill(x*8+1,y*16+4,w,8,0x343956);
	int size=full<=0?0:min(max(now,0)*w/full,w);
	if(now>0)size=max(size,1);
	add_fill(x*8+1,y*16+4,size,8,text_color[color]);
	add_fill(x*8+1,y*16+4,size,2,0xffffff,35);
}

//按鍵說明,寫在最下面一列。用逗號或空格分開的每一段都可以用滑鼠點
void put_keys(string text){
	add_fill(0,(SCREEN_ROWS-1)*16,ART_W,16,0x2a3158);
	put_text(SCREEN_ROWS-1,0,string(SCREEN_COLS,' '),7); //蓋掉原本的字
	put_text(SCREEN_ROWS-1,1,text,11);
	string part;
	int x=1;
	for(size_t i=0;i<=text.size();i++){
		if(i<text.size() && text[i]!=',' && text[i]!=' '){
			part+=text[i];
			continue;
		}
		int key=part.find("Esc")!=string::npos?KEY_ESC:part.find("空白鍵")!=string::npos?' ':part.find("左右鍵")!=string::npos?KEY_RIGHT:0;
		for(size_t n=0;n<part.size() && key==0;n++)if(part[n]>='A' && part[n]<='Z')key=part[n]-'A'+'a';
		if(key!=0)add_button(SCREEN_ROWS-1,x,1,text_width(part),key);
		x+=text_width(part)+1;
		part="";
	}
}

//每一頁最上面的標題,右上角的Ｘ可以點
void put_title(string text,string more=""){
	add_fill(0,0,ART_W,16,0x2a3158);
	put_text(0,1,text,14);
	put_text(0,1+text_width(text)+3,more,7);
	put_text(0,97,"Ｘ",12);
	add_button(0,95,1,5,KEY_ESC);
}

//上面的分頁
void put_tabs(const char** names,int count,int now,int x,int width){
	for(int i=0;i<count;i++){
		if(i==now)add_fill((x+i*width)*8,0,(width-1)*8,16,0x4a5cb0);
		put_text(0,x+i*width+(width-1-text_width(names[i]))/2,names[i],i==now?15:7);
		add_button(0,x+i*width,1,width-1,KEY_TAB+i);
	}
}

//======== 招式、怪物和看得到的範圍 ========
//王有沒有被水晶、蛇頭或核心保護
bool is_shielded(int k){
	for(int i=SUMMON;i<MONSTERS;i++)if(monsters[i].hp>0 && monsters[i].owner==k && monster_type[monsters[i].type].trait==SHIELD)return true;
	return false;
}

//雙王的另一隻是哪一種,-1是沒有
int friend_of(int type){
	if(partner_of(type)!=-1)return partner_of(type);
	return type>BOSSES && partner_of(type-1)==type?type-1:-1;
}

//雙王的同伴還活著
bool with_friend(Monster& a){
	int type=friend_of(a.type);
	for(int i=0;i<SUMMON && type!=-1;i++)if(monsters[i].hp>0 && monsters[i].type==type)return true;
	return false;
}

//大王、導師和終極王的第一階段剩一半血,或是雙王少了同伴就會狂暴。第二輪開始,王一出現就狂暴
bool is_angry(Monster& a){
	Monster_type& t=monster_type[a.type];
	if(t.rank<BIG || t.rank==FINAL || (t.rank==ULTIMATE && t.home[0]==0) || with_friend(a))return false;
	return a.hp*2<=a.max_hp || friend_of(a.type)!=-1 || (round_no>0 && t.rank!=MENTOR);
}

//狂暴的王、第二階段的終極王、終焉王、後兩階的導師和表格寫WILD的王會用全力:常常丟東西,還會把兩招接在一起
bool is_wild(Monster& a){
	Monster_type& t=monster_type[a.type];
	return is_angry(a) || t.rank==FINAL || (t.rank==ULTIMATE && t.home[0]==0) || ((t.rank==MENTOR?mentor_tricks(duel):t.trick)&WILD);
}

//狂暴的王、第二階段以後的王不會再畫出範圍,第一回合只看得到牠頭上的記號。還沒看過的招式一定會畫
bool is_secret(Monster& a){
	Monster_type& t=monster_type[a.type];
	return seen_skill[a.skill] && (is_angry(a) || (t.rank>=ULTIMATE && t.home[0]==0) || (t.rank==MENTOR && mentor_stage[duel]>0));
}

//紅色的格子只有剛出招的那一回合和最後一回合看得到,中間要自己記住。回傳0看不到 1只看得到中心 2全部
int shown(Monster& a){
	if(a.hp<=0 || a.skill==-1)return 0;
	if(a.time<=1)return 2;
	return a.time!=boss_skills[a.skill].wait?0:is_secret(a)?1:2;
}
int shown(Blast& b){
	return b.skill!=-1 && (b.time<=1 || b.time==b.first)?2:0;
}

//看得到的危險:最快的還有幾回合(-1是沒有),發動的時候要畫哪個字
struct Danger{
	int time;
	const char* icon;
};
Danger danger_here(int y,int x){
	Danger best={-1,""};
	for(int k=0;k<MONSTERS;k++){
		Monster& a=monsters[k];
		if(danger[k][y][x]<=0 || danger[k][y][x]+shown(a)<3 || (best.time!=-1 && a.time>=best.time))continue;
		best.time=a.time;
		best.icon=boss_skills[a.skill].icon;
	}
	for(int i=0;i<BLASTS;i++){
		Blast& b=blasts[i];
		if(b.skill==-1 || b.area[y][x]==0 || shown(b)==0 || (best.time!=-1 && b.time>=best.time))continue;
		best.time=b.time;
		best.icon=boss_skills[b.skill].icon;
	}
	return best;
}
int danger_at(int y,int x){
	return danger_here(y,x).time;
}

bool is_safe_circle(int y,int x){
	for(int k=0;k<MONSTERS;k++)if(danger[k][y][x]<0 && shown(monsters[k])>0)return true;
	return false;
}

bool is_dark(){
	return status[BLIND]>0 || (terrain[maps[cur_map].type].dark && !is_arena(cur_map));
}

//看不看得到這一格,黑暗中只看得到附近和紅色的格子
bool in_sight(int y,int x){
	if(!is_dark() || danger_at(y,x)!=-1)return true;
	int sight=wearing(LAMP)?81:24;
	return (y-py)*(y-py)+(x-px)*(x-px)<=sight;
}

//======== 地圖的圖片 ========
//地形的地板和牆壁用哪一套圖,順序跟地形的編號一樣
const char* land_name[15]={"森林","小鎮","沼澤","洞穴","山路","火山","高原","神殿","天空","墓園","沙漠","遺跡","迷宮","城堡","沉沒的村莊"};

//地圖上的東西是哪一張圖。有些東西在不同的地形長得不一樣
string tile_picture(int tile){
	int t=maps[cur_map].type;
	if(tile==WALL || tile==CRACK)return t==TEMPLE?"白牆":t==RUIN?"沙岩牆":t==MAZE?"迷宮牆":t==CASTLE?"黑牆":"石牆";
	if(tile==TREE)return t==SWAMP || t==SUNKEN?"沼澤樹":t==GRAVE || t==CAVE?"枯樹":"樹";
	if(tile==STONE)return t==VOLCANO?"火山岩":t==ROAD || t==HIGHLAND?"山岩":"岩石";
	if(tile==PILLAR)return t==CASTLE?"黑柱子":t==RUIN?"沙岩柱":"柱子";
	if(tile==POND)return t==SWAMP || t==SUNKEN?"沼澤的水":"水";
	return tiles[tile].picture;
}

//招式的特效:用哪一張圖、什麼聲音、怎麼動,還有哪些字用它
struct Effect_kind{
	const char* picture;
	const char* sound;
	bool forward;       //往攻擊的方向動,不然是往上
	int away,to_away;   //從幾點的地方移到幾點的地方
	double zoom,to_zoom;
	double spin;        //一開始轉歪幾格(一格45度),最後會轉正
	int time;           //千分之幾秒
	int sparks,fall;    //噴出幾個碎片,掉下去幾點
	const char* chars;
};
Effect_kind effect_kinds[]={
	{"斬擊",    "斬擊",    1,-7, 5,  0.7,1.4,-1.3,190,2,4,  "斬砍割切劍掃旋刀刃殺雙一輪剪鐮帚棒轉回倒斷處兵鋒我劈"},
	{"爪痕",    "爪痕",    1,-8, 4,  1.5,1.1,0,   200,3,6,  "爪齒咬牙夾鉗鴉撲"},
	{"突刺",    "突刺",    1,-13,6,  1.0,1.3,0,   170,2,2,  "刺槍衝鑽穿針矛棘角里追"},
	{"重擊",    "重擊",    0,16, 0,  1.7,1.2,0,   230,5,10, "砸鎚猛靠踏壓尾斧破軍撞拍砲鋤錨鏟鍋杖塔塌車船載架碎棺殼居羊鐵"},
	{"箭矢",    "弓",      1,-9, 9,  1.1,1.1,0,   36, 0,0,  "箭射"},
	{"爆炸",    "爆炸",    0,0,  0,  0.3,1.6,0.6, 280,6,8,  "爆隕滅彈末核炸終元無轟"},
	{"拳頭",    "拳",      1,-11,6,  0.8,1.4,0,   170,3,4,  "拳勁掌腿腳躍手擋截伏"},
	{"火焰",    "火",      0,-5, 7,  0.5,1.3,0,   330,3,-14,"火炎龍怒燒灰燕鳳線熱"},
	{"寒冰",    "寒冰",    0,-9, 0,  0.3,1.2,0,   330,3,10, "冰霜晶凍寒"},
	{"水花",    "水",      0,-7, 3,  0.5,1.3,0,   300,4,14, "水浪渦流潛海潮波泉泡淚沉魚漪汐"},
	{"閃電",    "雷",      0,26, 0,  1.3,1.2,0,   220,4,6,  "雷電磁球"},
	{"岩刺",    "土",      0,-12,1,  0.4,1.3,0,   320,4,14, "土地石崩震裂根藤種山開泥沙洞沉層漠"},
	{"聖光",    "光",      0,18, 0,  1.4,1.1,0,   330,3,-12,"光聖神福罰天審羽裁日翼恩降命君主仙祖"},
	{"黑暗",    "暗",      0,0,  0,  1.8,0.9,2.5, 320,3,-6, "暗影死魂環鎖儀夜惑混視幻骨虛怕咒謎敵惡首"},
	{"旋風",    "旋風",    0,0,  0,  0.6,1.4,9,   330,2,-4, "風氣塵葉雲捲舞滾甩盪暴乘"},
	{"毒霧",    "毒霧",    0,-2, 7,  0.5,1.6,0,   420,2,-8, "毒粉孢菌菇腐黏蟲蛹蜂"},
	{"鮮血",    "鮮血",    0,5,  -3, 0.5,1.4,0,   280,5,14, "血吸吞漫酒杯"},
	{"治療",    "治療",    0,-5, 11, 0.7,1.2,0,   420,3,-14,"癒生息禱藥蜜瓶稻豐果秋"},
	{"護盾",    "防禦",    0,0,  0,  2.0,1.2,0,   340,0,0,  "盾鐘心鏡甲抱眠"},
	{"強化",    "強化",    0,-7, 11, 0.7,1.3,0,   380,3,-14,"吼虎戰獵蛋狼嗥卵操國域名騎變軀鼓"},
	{"煙霧",    "煙霧",    0,-1, 8,  0.5,1.8,0.4, 450,0,0,  "煙隱霧吐罐替"},
	{"時間停止","時間停止",0,0,  0,  2.4,1.1,-8,  420,2,0,  "停換時"},
	{"捕獸網",  "捕獸網",  0,15, 0,  0.4,1.5,0,   300,0,0,  "網絲索帶縫牢鞭"},
	{"蝙蝠群",  "蝙蝠群",  1,-10,12, 0.6,1.4,0,   340,1,0,  "蝠賊"},
	{"腳步",    "位移",    0,-1, 5,  0.8,1.1,0,   240,2,4,  "步閃退跳瞬"},
	{"血月",    "血月",    0,20, 0,  1.8,1.2,1.5, 360,3,-8, "月"},
	{"採集",    "採集",    1,-5, 4,  1.2,1.3,-1.6,220,4,12, "採挖釣"},
	{"花瓣",    "花瓣",    0,9,  -4, 0.6,1.3,5,   400,2,6,  "花瓣苞玫季"},
	{"音符",    "音符",    0,-5, 13, 0.7,1.3,0.5, 420,1,-10,"音唱叫偶"},
	{"星光",    "星光",    0,0,  0,  0.2,1.4,3,   340,4,-4, "星夢彩虹萬陣三九亂界幕"},
};
const int EFFECTS=sizeof(effect_kinds)/sizeof(effect_kinds[0]);
//這個字是第幾種特效,-1是沒有
int effect_kind(string icon){
	for(int i=0;i<EFFECTS;i++)if(strstr(effect_kinds[i].chars,icon.c_str())!=NULL)return i;
	return -1;
}
string effect_picture(string icon){
	int n=effect_kind(icon);
	return n==-1?"":effect_kinds[n].picture;
}
string effect_sound(string icon){
	int n=effect_kind(icon);
	return n==-1?"無":effect_kinds[n].sound;
}

//地圖的一格在畫布的哪裡
int cell_x(int x){
	return (x-view_x)*16;
}
int cell_y(int y){
	return (y-view_y)*16+16;
}

bool on_screen(int y,int x){
	return y>=view_y && y<view_y+VIEW && x>=view_x && x<view_x+VIEW;
}

//把圖片放在地圖的一格,底邊對齊。沒有這張圖就寫icon那個字。回傳的圖還可以再改設定
Art& put_cell(int y,int x,string name,string icon,int color){
	static Art nothing;
	int n=find_picture(name);
	if(pictures[n].w>0)return add_picture(n,cell_x(x)+8-pictures[n].w/2,cell_y(y)+16-pictures[n].h);
	put_text(y-view_y+1,(x-view_x)*2,icon,color);
	return nothing;
}

//小小的數字,(x,y)是上面中間的位置
void put_digits(int n,int x,int y,int zoom=1){
	string text=number(n);
	x-=text.size()*3*zoom;
	for(size_t i=0;i<text.size();i++,x+=6*zoom)add_picture(find_picture(string("數字")+text[i]),x-zoom,y-zoom).zoom=zoom;
}

//瞄準的格子、腳印、落點:先記在marks,下次drew_map會畫在地上
struct Mark{
	int y,x;
	const char* name;
	int color; //沒有圖片的時候用的底色
};
vector<Mark> marks;
void add_mark(int y,int x,const char* name,int color){
	Mark m={y,x,name,color};
	marks.push_back(m);
}

//山洞裡和魔王城的水是黑的
void blacken(Art& a,int percent){
	a.color=0x0b0b18;
	a.mix=percent;
}

//把擺設i畫在(y,x),占好幾格的是左下角那一格
void put_prop(int i,int y,int x){
	const Scenery& s=sceneries[i];
	string name=s.picture;
	int turn=0;
	if(name=="鐵軌"){ //四面哪幾邊有路,鐵軌就接到哪幾邊
		bool open[4];
		int ways=0;
		for(int d=0;d<4;d++){
			const int ny=y+move_y[d],nx=x+move_x[d];
			open[d]=!inside(ny,nx) || (is_ground(ny,nx) && !(at_border(y,x) && at_border(ny,nx))); //出口的鐵軌直直往外面走
			ways+=open[d];
		}
		const bool straight=ways<2 || (ways==2 && open[0]==open[2]);
		name+=ways==4?"叉":ways==3?"岔":straight?"直":"彎";
		for(int d=0;d<4;d++)if(ways==3?!open[d]:ways==2 && !straight && open[d] && open[(d+1)%4])turn=d*2;
		if(straight && (open[0] || open[2]))turn=2;
	}
	const bool like_you=name=="很像你的岩石";
	const int n=find_picture(like_you?jobs[job].name:name);
	if(pictures[n].w==0)return;
	int X=cell_x(x)+(max(s.w,1)*16-pictures[n].w)/2,Y=max(cell_y(y)+16-pictures[n].h,cell_y(0)); //靠北邊的往下移一點,才不會被標題蓋住
	if(!is_alone(s) && s.every!=ROUND && (s.tile==FLOOR || s.tile==POND) && pictures[n].w<16 && pictures[n].h<16){ //小東西不要排得整整齊齊
		X+=(y*5+x*3)%(17-pictures[n].w)-(16-pictures[n].w)/2;
		Y-=(y*3+x*7)%(17-pictures[n].h);
	}
	Art& a=add_picture(n,X,Y);
	a.move=s.move;
	a.turn=turn;
	if(like_you){
		a.color=0x8f5a32;
		a.mix=62;
	}
	if(i+1==SCENERIES || sceneries[i+1].tile!=ON_TOP)return;
	const int top=find_picture(sceneries[i+1].picture);
	add_picture(top,X+(pictures[n].w-pictures[top].w)/2,Y).move=sceneries[i+1].move;
}

//只放一個的擺設都是在最右下角那一格畫,才不會被旁邊的牆或樹蓋住
void put_prop_at(int i,int y,int x){
	const Scenery& s=sceneries[i];
	if(!is_alone(s))put_prop(i,y,x);
	else if(y==spots[i].y+max(s.h,1)-1 && x==spots[i].x+max(s.w,1)-1)put_prop(i,y,spots[i].x);
}

//地上和水上的擺設,還有地板原本的花紋。人走過去的時候,小東西會先藏起來
void draw_props(int y,int x){
	const int t=maps[cur_map].type,tile=map[y][x];
	const int n=(y*37+x*71+y*x*13)%17; //固定的花紋,不會每次都變
	bool plain=tile==0 && n<3;
	if(tile==POND || tile==LAVA){
		const int i=prop_at(y,x);
		if(i!=-1)put_prop_at(i,y,x);
		return;
	}
	for(size_t k=0;k<props.size();k++){
		const Scenery& s=sceneries[props[k]];
		if(s.tile!=FLOOR || !has_prop(props[k],y,x))continue;
		plain=false;
		if(is_alone(s) || s.every==1 || tile==0)put_prop_at(props[k],y,x);
		if(s.every!=1)break; //一格只放一樣,整片的地板不算
	}
	if(!plain)return;
	Art& pattern=put_cell(y,x,string("地板_")+land_name[t]+(n%2==0?"_花紋1":"_花紋2"),"",0);
	if(t==SUNKEN && maps[cur_map].region==REGIONS-1)blacken(pattern,55);
}

//地板和水,畫在最底下
void draw_floor(int y,int x){
	int t=maps[cur_map].type;
	int tile=map[y][x];
	int X=cell_x(x),Y=cell_y(y);
	string land=string("地板_")+land_name[t];
	int n=(y*37+x*71+y*x*13)%17; //沒有圖片的時候用的花紋
	const bool moat=t==SUNKEN && maps[cur_map].region==REGIONS-1; //護城河整片都是黑色的水
	Art& floor=put_cell(y,x,land,tile==0 && n<3?string(terrain[t].floor+n%2*2,2):"  ",terrain[t].floor_color);
	floor.flip=(y*7+x*3)%4;
	if(moat)blacken(floor,55);
	if(tile==POND || tile==LAVA){
		Art& water=put_cell(y,x,tile_picture(tile),tiles[tile].icon,tiles[tile].color);
		const bool black=tile==POND && (terrain[t].dark || maps[cur_map].region==REGIONS-1);
		if(black)blacken(water,75);
		unsigned rim=black?0x05050c:tile==LAVA?0x561329:t==SWAMP || t==SUNKEN?0x0f434b:0x274b8f; //岸邊
		unsigned foam=black?0x4a5170:tile==LAVA?0xffe772:t==SWAMP || t==SUNKEN?0x87ead0:0xc0ecff;
		for(int d=0;d<4 && pictures_ready;d++){
			int ny=y+move_y[d],nx=x+move_x[d];
			if(!inside(ny,nx) || map[ny][nx]==tile)continue;
			bool wide=d%2==0;
			for(int i=0;i<2;i++){
				int edge=d==0 || d==3?i*2:14-i*2+(i==0?0:1);
				add_fill(wide?X:X+edge,wide?Y+edge:Y,wide?16:2-i,wide?2-i:16,i==0?rim:foam,i==0?100:70);
			}
		}
	}
}

//紅色的格子和瞄準的記號,畫在地板的上面
void draw_ground(int y,int x){
	int tile=map[y][x];
	int time=danger_at(y,x);
	int X=cell_x(x),Y=cell_y(y);
	int icon=y-view_y+1;
	int back=0;
	if(time!=-1){
		back=time<=1?192:64;
		if(time>0)put_cell(y,x,back==192?"快發動的危險格":"危險格","  ",back|15);
	}
	else if(is_safe_circle(y,x) && tile<MONSTER_TILE)put_cell(y,x,"安全圈","()",10);
	else if(pool[y][x]>0 && tile<MONSTER_TILE)put_cell(y,x,"地上的毒液","~~",13);
	if(time>0 && tile==0){
		if(pictures_ready)put_digits(time,X+8,Y+5);
		else put_text(icon,(x-view_x)*2,number(time),back|15);
	}
	for(size_t i=0;i<marks.size();i++)if(marks[i].y==y && marks[i].x==x)put_cell(y,x,marks[i].name,"  ",marks[i].color);
}

//房子是3*2格,左下角那一格才畫,其他格留空。回傳true是不用再畫東西
bool draw_house(int y,int x){
	if(map[y][x]!=HOUSE || maps[cur_map].type==SUNKEN || !has_picture("房子"))return false;
	int top=y,left=x;
	while(map[top-1][x]==HOUSE)top--;
	while(map[y][left-1]==HOUSE)left--;
	if((y-top)%2==1 && (x-left)%3==1)put_cell(y,x,"房子","",0);
	return true;
}

//圈圈、名字和血條的顏色:小王綠色,大王紅色......菁英怪是黃色
int monster_color(int type){
	return is_elite(type)?14:rank_color[monster_type[type].rank];
}

//站在地上的東西:牆、樹、人、怪物
void draw_thing(int y,int x){
	int tile=map[y][x];
	int X=cell_x(x),Y=cell_y(y);
	int time=danger_at(y,x);
	int back=pictures_ready || time==-1?0:time<=1?192:64;
	if(tile==0 || tile==POND || tile==LAVA)return;
	const int prop=pictures_ready?prop_at(y,x):-1;
	if(prop!=-1 && tile!=WALL){ //換成這張地圖才有的東西
		put_prop_at(prop,y,x);
		return;
	}
	if(draw_house(y,x))return;
	if(tile==WALL || tile==CRACK){
		bool top=tile==WALL && (y==rows-1 || map[y+1][x]==WALL || map[y+1][x]==CRACK);
		put_cell(y,x,tile_picture(tile)+(top?"上面":""),tiles[tile].icon,tiles[tile].color);
		if(tile==CRACK)put_cell(y,x,"牆的裂痕",tiles[tile].icon,tiles[tile].color);
		if(prop!=-1)put_prop_at(prop,y,x);
		return;
	}
	if(tile==PLAYER){
		put_cell(y,x,"影子","",0);
		if(string(maps[cur_map].name)=="倒影迴廊"){ //倒影不會跟著慢慢滑,所以每次都比你先到
			Art& mirror=put_cell(y+1,x,jobs[job].name,"",0);
			mirror.flip=2;
			mirror.alpha=38;
			mirror.who=-1;
		}
		Art& a=put_cell(y,x,jobs[job].name,"我",14|back);
		a.move=hp>0;
		a.alpha=hidden>0?50:100;
		a.body=true;
		if(hp<=0)a.turn=2; //倒下了
		if(guard>0)put_cell(y,x,"護盾","",0);
		return;
	}
	if(tile>=PERSON_TILE && tile<MENTOR_TILE && moved_on(tile-PERSON_TILE)){
		put_cell(y,x,"信","信",14);
		return;
	}
	if(tile>=PERSON_TILE && tile<MONSTER_TILE){
		put_cell(y,x,"影子","",0);
		if(tile>=MENTOR_TILE)put_cell(y,x,monster_type[MENTORS+tile-MENTOR_TILE].name,"師",11).move=1;
		else put_cell(y,x,persons[tile-PERSON_TILE].name,"人",9).move=1;
		return;
	}
	if(tile<MONSTER_TILE){
		put_cell(y,x,tile_picture(tile),tiles[tile].icon,tiles[tile].color).move=tile==CRYSTAL;
		return;
	}
	int k=tile-MONSTER_TILE;
	const bool fake=monster_type[monsters[k].type].trait==FAKE;
	if(fake)k=monsters[k].owner; //分身照著王畫,血條和頭上的記號也一樣,只有顏色不一樣
	Monster& a=monsters[k];
	Monster_type& t=monster_type[a.type];
	put_cell(y,x,"影子","",0);
	if(a.skill!=-1 && boss_skills[a.skill].after==DIVE)return;
	if(t.rank>0){
		Art& ring=put_cell(y,x,"光圈","",0);
		ring.color=text_color[monster_color(a.type)];
		ring.mix=100;
		ring.y+=3;
	}
	Art& p=put_cell(y,x,t.name,t.icon,(fake?11:t.rank>0?monster_color(a.type):a.frozen>0?11:15)|back);
	p.move=a.frozen>0 || !a.awake?0:1;
	p.body=true;
	if(fake || a.frozen>0 || a.burn>0){
		p.color=fake?0xc040e0:a.frozen>0?0x96d7ff:0xff7a30;
		p.mix=fake || a.frozen>0?55:35;
	}
	int top=p.y;
	if(!pictures_ready)top=Y;
	if(is_shielded(k))put_cell(y,x,"護盾","",0);
	if(!a.awake)add_picture(find_picture("睡覺"),X+9,top-3).move=1;
	if(a.fuse>0)put_digits(a.fuse,X+8,Y-3);
	if(t.rank>0 && a.time>0 && shown(a)>0){ //剛出招和快發動的時候,頭上有招式的記號和倒數
		int n=find_picture(effect_picture(boss_skills[a.skill].icon));
		if(pictures[n].w>0 && Y>=26)add_picture(n,X-4,top-20).move=1;
		put_digits(a.time,X+14,max(top-14,2));
	}
	if(a.hp<a.max_hp){
		add_fill(X,top-4,16,3,0x0a0b14);
		add_fill(X+1,top-3,max(14*a.hp/a.max_hp,1),1,text_color[t.rank>0?monster_color(a.type):12]);
	}
}

//陷阱這回合看得到嗎
bool mine_shown(Shot& s){
	return s.time==0 || s.time%(MINE_HIDE+1)==1 || wearing(TRAP_EYE);
}

//丟出來的東西。丟到定點的只畫落點的Ｘ,東西在天上飛
const char* ball_name[7]={"無彈","火彈","水彈","土彈","雷彈","光彈","暗彈"}; //順序跟屬性一樣
//丟到定點的現在飛到地圖的哪一點
void fly_place(Shot& s,int& x,int& y){
	const int gone=3-min(s.time,3);
	const int up[4]={10,22,14,0}; //中間飛得比較高
	x=(s.from_x*(3-gone)+s.x*gone)*16/3;
	y=(s.from_y*(3-gone)+s.y*gone)*16/3-up[gone];
}

void draw_shot(Shot& s){
	Boss_skill& b=boss_skills[s.skill];
	if(b.area==MINE){
		if(mine_shown(s) && on_screen(s.y,s.x))put_cell(s.y,s.x,"陷阱",b.icon,element_color[s.element]);
		return;
	}
	if(b.area!=LOB){
		if(!on_screen(s.y,s.x))return;
		if(b.area==WAVE && has_picture(b.name)){ //這一招有自己的圖片,不畫成球
			put_cell(s.y,s.x,b.name,b.icon,12);
			return;
		}
		Art& a=put_cell(s.y,s.x,ball_name[s.element],b.icon,element_color[s.element]);
		for(int d=0;d<4;d++)if(s.dy==move_y[d] && s.dx==move_x[d])a.turn=d*2;
		if(s.dy!=0 && s.dx!=0)a.turn=s.dy<0?(s.dx>0?1:7):(s.dx>0?3:5);
		return;
	}
	if(on_screen(s.y,s.x)){
		Art& a=put_cell(s.y,s.x,"落點記號","Ｘ",12);
		a.move=2;
		a.who=-1;
	}
	int n=find_picture(ball_name[s.element]);
	int x,y;
	fly_place(s,x,y);
	x-=view_x*16;
	y-=view_y*16-16;
	if(pictures[n].w>0 && y>=16 && y<VIEW*16 && x>=0 && x<VIEW*16-16)add_picture(n,x,y).move=1;
}

//畫面跟著角色移動,走到地圖邊緣就停住,比22小的地圖放在中間
void set_view(){
	view_y=rows<=VIEW?(rows-VIEW)/2:min(max(py-VIEW/2,0),rows-VIEW);
	view_x=cols<=VIEW?(cols-VIEW)/2:min(max(px-VIEW/2,0),cols-VIEW);
}

//看得到的部分:地板、擺設、東西、飛行物、招式,最後是黑暗
void draw_field(){
	vector<Cell> cells;
	const int more=pictures_ready?2:0; //旁邊多畫兩格,鏡頭移動的時候才不會是空的
	for(int y=max(view_y-more,0);y<min(view_y+VIEW+more,rows);y++){
		for(int x=max(view_x-more,0);x<min(view_x+VIEW+more,cols);x++){
			Cell c={y,x,0};
			if(in_sight(y,x))cells.push_back(c);
		}
	}
	for(size_t i=0;i<cells.size();i++)draw_floor(cells[i].y,cells[i].x);
	for(size_t i=0;i<cells.size() && pictures_ready;i++)draw_props(cells[i].y,cells[i].x);
	for(size_t i=0;i<cells.size();i++)draw_ground(cells[i].y,cells[i].x);
	for(size_t i=0;i<cells.size();i++){
		int tile=map[cells[i].y][cells[i].x];
		drawing_who=tile==PLAYER?PLAYER_ID:tile>=MONSTER_TILE?tile-MONSTER_TILE:-1;
		draw_thing(cells[i].y,cells[i].x);
	}
	drawing_who=-1;
	for(size_t k=0;k<props.size() && pictures_ready;k++){ //天上的東西
		for(size_t i=0;i<cells.size() && sceneries[props[k]].tile==ANY;i++)if(has_prop(props[k],cells[i].y,cells[i].x))put_prop_at(props[k],cells[i].y,cells[i].x);
	}
	for(int i=0;i<SHOTS;i++){
		drawing_who=SHOT_ID+i;
		if(shots[i].skill!=-1)draw_shot(shots[i]);
	}
	drawing_who=-1;
	for(size_t i=0;i<cells.size() && !pictures_ready;i++){ //正在發動的招式,有圖片的時候是用paint放特效
		Danger d=danger_here(cells[i].y,cells[i].x);
		int tile=map[cells[i].y][cells[i].x];
		if(d.time==0 && (tile==0 || tile==PLAYER || tile>=MONSTER_TILE))put_cell(cells[i].y,cells[i].x,effect_picture(d.icon),d.icon,204);
	}
	for(size_t i=0;i<cells.size() && is_dark();i++){
		double far_away=sqrt((cells[i].y-py)*(cells[i].y-py)+(cells[i].x-px)*(cells[i].x-px));
		int dark=(int)(100*min(max(far_away*0.13-0.25,0.0),0.6));
		if(dark>0 && danger_at(cells[i].y,cells[i].x)==-1)add_fill(cell_x(cells[i].x),cell_y(cells[i].y),16,16,0x0c0c14,dark);
	}
	marks.clear();
}

//======== 右邊和下面的資訊 ========
//下一個目標,只說大概在哪裡
string goal_text(){
	if(world_saved())return "世界和平了!到處走走,還有很多東西沒找到";
	for(int r=0;r<REGIONS;r++){
		Region& a=regions[r];
		int last=-1;  //這一區還沒打倒的王:先找大王,再找終極王
		for(int m=0;m<MAPS;m++){
			int b=boss_at(m);
			if(b==-1 || maps[m].region!=r || beaten[b] || monster_type[b].rank==SMALL)continue;
			if(last==-1 || monster_type[b].rank<monster_type[boss_at(last)].rank || door_left(m)<door_left(last))last=m;
		}
		if(last==-1)continue;
		if(orbs()<a.need)return "再打碎"+number(a.need-orbs())+"顆寶珠,才能進入"+region_name(r);
		int b=boss_at(last);
		bool end=monster_type[b].rank!=BIG;
		string advice=round_no>0?"":" 建議"+number(boss_level[r][end])+"級 HP"+number(boss_hp[r][end]);
		if(door_left(last)>0)return "在"+region_name(r)+"再打倒"+number(door_left(last))+"隻小王,打開大王的門";
		return string("到")+monster_type[b].place+"打倒"+rank_name[monster_type[b].rank]+in_color(monster_type[b].name,rank_color[monster_type[b].rank])+in_color(advice,level<boss_level[r][end] || max_hp<boss_hp[r][end]?12:8);
	}
	return "";
}
string grow_text(int r);

string quest_text(){
	if(quest_kind==0)return "";
	if(quest_left==0)return "完成了!回去找村長領獎";
	if(quest_kind==1)return string("打倒")+monster_type[quest_type].name+",還要"+number(quest_left)+"隻";
	if(quest_kind==2)return string("打倒小王")+in_color(monster_type[quest_type].name,10);
	if(quest_kind==3)return string("帶")+number(quest_left)+"個"+(quest_type==0?"礦石":"食物")+"給村長";
	return string("去看看")+in_color(maps[quest_type].name,14);
}

//======== 狀態的圖標 ========
//畫面上只有圖標和還剩幾回合,效果用滑鼠指到才看得到
struct State{
	string name,picture;
	bool good;  //強化是藍框,壞狀態是紅框
	int time;   //還剩幾回合,0是沒有回合數
	string info;
};
void add_state(vector<State>& list,string name,bool good,int time,string info,string picture=""){
	State a={name,picture==""?"狀態_"+name:picture,good,time,info};
	list.push_back(a);
}
//裝備的能力正在發動,more是現在傷害多百分之幾
void add_own(vector<State>& list,int trait,string name,bool on,int time,int more){
	if(wearing(trait) && on)add_state(list,name,true,time,"現在傷害+"+number(more)+"%。"+traits[trait].info);
}

//自己身上的狀態,強化排在前面
vector<State> player_states(){
	vector<State> a;
	if(guard>0)add_state(a,"格擋",true,guard,"擋下所有攻擊");
	if(wearing(BARRIER) && barrier==0)add_state(a,"自動格擋",true,0,"會擋下下一次攻擊。"+string(traits[BARRIER].info));
	if(wearing(MIRACLE) && miracle==0)add_state(a,"奇蹟",true,0,traits[MIRACLE].info);
	if((wearing(OVERHEAL) || wearing(WARD)) && shell>0)add_state(a,"護盾",true,0,"還可以擋下"+number(shell)+"點傷害");
	if(boost>0)add_state(a,"傷害提升",true,boost,"傷害+50%");
	if(hidden>0)add_state(a,"隱身",true,hidden,"怪物看不到你(對王無效)");
	if(regrow>0)add_state(a,"恢復",true,regrow,"每回合恢復4%HP");
	if(enchant_time>0)add_state(a,string(element_name[enchant])+"附魔",true,enchant_time,string("無屬性的攻擊變成")+element_name[enchant]+"屬性,還有:"+traits[enchant_trait[enchant]].info,ball_name[enchant]);
	const char* name[SWIFT]={"","猛攻","減傷","暴擊提升"};
	for(int i=1;i<SWIFT;i++)if(buff_time[i]>0)add_state(a,name[i],true,buff_time[i],buff_text[i]+number(buff_power[i])+"%");
	add_own(a,WINDUP,"蓄力",charge>0,0,min(charge*10,50));
	add_own(a,FLAWLESS,"連勝",streak>0,0,min(streak*3,30));
	add_own(a,RUSH,"衝勁",walked>0,0,min(walked*10,60));
	add_own(a,RIPOSTE,"反擊",riposte>0,0,60);
	add_own(a,BLITZ,"搶攻",fight_time<20,20-fight_time,20);
	add_own(a,ENDURANCE,"持久",fight_time>=10,0,min(fight_time/10*3,18));
	add_own(a,REVENGE,"復仇",revenge>0,revenge,25);
	add_own(a,KILL_RUSH,"氣勢",rush>0,rush,30);
	add_own(a,DRUNK,"吃飽",drunk>0,drunk,30);
	add_own(a,FOLLOW,"追擊",follow>0,0,80);
	add_own(a,SINGLE,"專心",same>0,0,min(same*5,25));
	if(wearing(STACK_CRIT) && unlucky>0)add_state(a,"暴擊累積",true,0,"現在暴擊率+"+number(min(unlucky*10,100))+"%。"+traits[STACK_CRIT].info);
	if(wearing(RHYTHM) && beats%5==4)add_state(a,"節奏",true,0,string("下一次攻擊一定會暴擊。")+traits[RHYTHM].info);
	if(wearing(SUNMOON))add_state(a,is_day()?"白天":"黑夜",true,8-turns%8,traits[SUNMOON].info);
	for(int i=1;i<STATUSES;i++)if(status[i]>0)add_state(a,status_name[i],false,status[i],status_info[i]);
	int time=0;
	for(int left=owed;left>0;left-=(left+2)/3)time++; //跟end_turn一樣慢慢扣
	if(owed>0)add_state(a,"內傷",false,time,"還會慢慢扣掉"+number(owed)+"點HP,但是不會把你打倒");
	if(scar>0)add_state(a,"易傷",false,scar_time,"受到的傷害+"+number(scar*SCAR)+"%。再被大王以上打中會更多,一直沒被打中才會消失");
	return a;
}

//第k隻怪物身上的狀態
vector<State> monster_states(int k){
	Monster& m=monsters[k];
	vector<State> a;
	if(is_shielded(k))add_state(a,"護盾",true,0,"被保護著,現在打不動");
	if(m.awake && is_angry(m))add_state(a,"狂暴",true,0,"會把招式接在一起,更常丟東西,看過的招式不會再畫出範圍");
	if(m.immune>0)add_state(a,"免疫控制",true,m.frozen+m.immune,"不會再被停住"); //能動了才開始減少
	if(!m.awake)add_state(a,"睡覺",false,0,"靠近或攻擊牠才會醒");
	else if(monster_type[m.type].rank>0 && m.skill==-1 && m.rest>=2)add_state(a,"破綻",false,m.frozen+m.rest-1,"不會動也不會打人");
	if(m.frozen>0)add_state(a,"不能動",false,m.frozen,"不會動也不會打人,招式的倒數也會停住");
	if(m.burn>0)add_state(a,"燃燒",false,m.burn,"燃燒或中毒,每回合受到"+number(burn_damage())+"點傷害");
	for(int i=1;i<CURSES;i++)if(m.curse[i]>0)add_state(a,curse_name[i],false,m.curse[i],curse_text(i,m.curse_power[i]));
	return a;
}

//一個圖標和旁邊的數字有多寬,沒有圖片就寫名稱
int state_width(State& a){
	return (has_picture(a.picture)?2:text_width(a.name))+(a.time>0?3:1);
}
int states_width(vector<State>& list){
	int width=0;
	for(size_t i=0;i<list.size();i++)width+=state_width(list[i]);
	return width;
}
//從第x個字開始排成一列,超過room個字寬就排緊一點
void put_states(int y,int x,vector<State> list,int room){
	const int full=max(states_width(list),room);
	int before=0;
	for(size_t i=0;i<list.size();i++){
		State& a=list[i];
		const int left=x+before*room/full,color=a.good?9:12,n=find_picture(a.picture);
		string text=a.time>0?number(a.time):"";
		if(pictures[n].w>0){
			add_fill(left*8,y*16+1,15,15,text_color[color]);
			add_fill(left*8+1,y*16+2,13,13,a.good?0x1c2a55:0x3a1a2e);
			add_picture(n,left*8+(15-pictures[n].w)/2,y*16+1+(15-pictures[n].h)/2);
			put_text(y,left+2,text,15);
		}
		else put_text(y,left,a.name+text,color);
		add_tip(y,left,state_width(a)-1,a.name+(a.time>0?"  還有"+text+"回合":""),a.info,color);
		before+=state_width(a);
	}
}

//技能欄的一格:圖示、名稱、效果、消耗。不能用的時候變暗,圖示上寫還要等幾回合
void draw_skill_slot(int y,int x,string key,int s){
	put_text(y,x,key,s==-1?8:14);
	add_button(y,x,2,26,key[0]);
	add_fill(x*8+14,y*16,32,32,0x0a0b14);
	add_fill(x*8+15,y*16+1,30,30,0x2c3258);
	if(s==-1){
		put_text(y,x+7,"--",8);
		return;
	}
	Skill& a=skills[s];
	bool ready=cannot_use(s)=="";
	int n=find_picture(effect_picture(a.icon));
	if(pictures[n].w>0){
		Art& icon=add_picture(n,x*8+14,y*16);
		icon.zoom=2;
		icon.alpha=ready?100:35;
	}
	else put_text(y,x+3,a.icon,ready?15:8);
	if(waiting[s]>0){
		Big_text t={number(waiting[s]),x*8+30,y*16+17,20,14};
		big_texts.push_back(t);
	}
	put_text(y,x+7,skill_name(s),ready?15:8);
	string cost=s<WEAPONS?"":(jobs[job].full==0?"HP":jobs[job].energy)+number(skill_cost(s));
	put_text(y+1,x+7,in_color(fill_line(skill_effect(s),9),ready?skills[s].damage>0?14:10:8)+in_color(cost,ready?jobs[job].color:8),7,20);
}

void drew_hud(){
	int w=weapon();
	Job& a=jobs[job];
	const int x=HUD+1;
	panel(1,HUD,8,SCREEN_COLS-HUD);
	add_fill(x*8,1*16+4,64,60,0x2c3258);
	put_picture(1,x,a.name,4);
	put_text(1,x+9,string(a.name)+" "+number(level)+"級",15);
	put_text(1,x+27,"金幣 "+number(gold),14);
	put_text(2,x+9,"HP",12);
	put_bar(2,x+14,hp,max_hp,25,12);
	put_text(2,x+40,number(max(hp,0))+"/"+number(max_hp),15);
	if(a.full==0)put_text(3,x+9,"技能會消耗HP",12);
	else{
		put_text(3,x+9,a.energy,a.color);
		put_bar(3,x+14,energy,energy_max(),25,a.color);
		put_text(3,x+40,number(energy)+"/"+number(energy_max()),15);
	}
	put_text(4,x+9,"經驗",11);
	put_bar(4,x+14,level==LEVELS?1:experience,level==LEVELS?1:level_need(),25,11);
	put_text(4,x+40,level==LEVELS?"最高級":number(experience)+"/"+number(level_need()),7);
	int i=equip[0];
	int e=wearing(SEASONS)?season():items[i].element;
	put_picture(5,x,items[i].name);
	put_text(5,x+3,item_name(i)+in_color(string("(")+element_name[e]+")",element_color[e])+" "+(arm_hits[i]>=arm_need(i)?"練滿了":number(arm_hits[i])+"/"+number(arm_need(i)))
		+"  "+weapon_name[w]+"熟練"+number(mastery(w))+"級"+(free_points(w)>0?in_color(" 可加點",14):""),7);
	put_text(6,x,"攻擊"+number(attack_power)+"  防禦"+number(defense)+"  暴擊"+number(crit)+"%"+(skill_points()>0?in_color("  技能點"+number(skill_points()),14):""),7);
	const char* bag[5]={"藥水","魔力水","食物","礦石","復活羽毛"};
	int have[5]={potion,ether,food,ore,feather};
	for(int n=0;n<5;n++){
		put_picture(7,x+n*10,bag[n]);
		put_text(7,x+n*10+(has_picture(bag[n])?3:0),(has_picture(bag[n])?"x":bag[n])+number(have[n]),have[n]>0?7:8);
		add_button(7,x+n*10,1,9,'b');
	}
	put_states(8,x,player_states(),SCREEN_COLS-x-1);
	panel(9,HUD,11,SCREEN_COLS-HUD);
	string effect=skill_effect(w);
	put_text(9,x,in_color("J",14)+" "+skills[w].name+" "+in_color(effect,14)+(waiting[w]>0?in_color("   還要等"+number(waiting[w])+"回合",12):in_color("   按一次瞄準,再按一次才發動",8)),15);
	add_button(9,x,1,50,'j');
	for(int n=0;n<10;n++)draw_skill_slot(10+n%5*2,x+n/5*27,number((n+1)%10),slots[w][n]);
	panel(20,HUD,3,SCREEN_COLS-HUD);
	string goal="目標:"+goal_text();
	int y=put_text(20,x,goal,7,SCREEN_COLS-x-1,2)+1;
	if(quest_kind>0 && y<22)put_text(y,x,"懸賞:"+quest_text(),7,SCREEN_COLS-x-1);
	put_text(22,x,"寶珠",7);
	for(int r=0;r<REGIONS-1;r++){
		bool broken=count_bosses(r,ULTIMATE)>0; //打碎的會變暗,還有裂痕
		string orb=string(element_name[regions[r].element])+"寶珠";
		if(has_picture(orb)){
			put_picture(22,x+5+r*3,orb);
			if(broken){
				drawings.back().color=0x1b1f38;
				drawings.back().mix=70;
				put_picture(22,x+5+r*3,"寶珠裂痕");
			}
		}
		else put_text(22,x+5+r*3,broken?"碎":element_name[regions[r].element],broken?8:element_color[regions[r].element]);
	}
	if(quest_kind>0 && y==22)put_text(22,x+27,"懸賞:"+fill_line(quest_text(),20),7);
}

//王的名字後面寫第幾個階段
string phase_text(int type){
	int total=1,now=1;
	for(int i=next_form(type);i!=-1;i=next_form(i))total++;
	for(int i=BOSSES;i<MENTORS;i++)if(next_form(i)==type){
		now++;
		for(int n=BOSSES;n<MENTORS;n++)if(next_form(n)==i)now++;
	}
	total+=now-1;
	return total==1?"":number(now)+"/"+number(total)+"階段";
}

//下面兩行顯示怪物的血量,王在最前面,再來是近的。preview有內容時改成顯示預測的傷害
void drew_monsters(string preview){
	panel(23,0,SCREEN_ROWS-24,SCREEN_COLS,0x161930);
	put_text(23,1,preview,14,SCREEN_COLS-2,2);
	if(preview!="")return;
	int x=1,y=23;
	for(int distance=0;distance<=16;distance++){
		for(int k=0;k<MONSTERS;k++){
			Monster& a=monsters[k];
			if(a.hp<=0 || !in_sight(a.y,a.x))continue;
			Monster_type& t=monster_type[a.type];
			bool boss=t.rank>0 && a.awake;
			if((boss?0:max(max(abs(a.y-py),abs(a.x-px)),1))!=distance)continue;
			string name=in_color(string(is_elite(a.type)?"菁英":"")+t.name,monster_color(a.type))+in_color(string("(")+element_name[a.element]+")",element_color[a.element]);
			vector<State> states=monster_states(k);
			string blood=number(a.hp)+"/"+number(a.max_hp)+(boss?" "+phase_text(a.type):"");
			int bar_width=boss?16:0;
			const int before=text_width(name)+bar_width+boss+text_width(blood)+1; //圖標從這裡開始
			int width=before+states_width(states)+1;
			if(x>1 && x+width>SCREEN_COLS){
				x=1;
				if(++y>24)return;
			}
			put_text(y,x,name,7);
			if(boss)put_bar(y,x+text_width(name),a.hp,a.max_hp,bar_width,monster_color(a.type));
			put_text(y,x+text_width(name)+bar_width+boss,blood,7);
			put_states(y,x+before,states,SCREEN_COLS-x-before);
			x+=width;
		}
	}
}

//鄰居地圖走不走得過去,現在就能走的才算
bool can_go(int m,int d){
	int n=neighbor(m,d);
	if(n==-1 || (is_locked(m,d) && !can_unlock(m,d) && !wearing(LOCKSMITH)))return false;
	return (maps[n].region==maps[m].region || orbs()>=regions[maps[n].region].need) && door_left(n)==0;
}

//指南針:往哪個方向走幾張地圖會到最近的、還沒去過的地方
string compass_text(){
	const char* text[4]={"上","右","下","左"};
	int from[MAPS],first[MAPS];
	memset(from,-1,sizeof(from));
	from[cur_map]=0;
	vector<int> list(1,cur_map);
	for(size_t i=0;i<list.size();i++){
		int m=list[i];
		if(!visited[m])return string("指南針:往")+text[first[m]]+number(from[m])+"張";
		for(int d=0;d<4;d++){
			int n=neighbor(m,d);
			if(!can_go(m,d) || from[n]!=-1)continue;
			from[n]=from[m]+1;
			first[n]=m==cur_map?d:first[m];
			list.push_back(n);
		}
	}
	return "指南針:沒有新地方";
}

//還沒打開的寶箱有幾個:這張地圖(region是-1)或是整個區域
int chests_left(int region){
	int n=0;
	for(int c=0;c<CHESTS;c++)if(!opened[c] && (region==-1?chest_map(c)==cur_map:maps[chest_map(c)].region==region))n++;
	return n;
}

//正在倒數的招式怎麼應付。跟紅色的格子一樣只有第一回合和最後一回合才說,王在蓄力(沒有範圍)的時候會一直說
string cast_text(){
	string text;
	for(int time=1;time<=14;time++){
		for(int k=0;k<MONSTERS;k++){
			Monster& a=monsters[k];
			if(a.time!=time || a.hp<=0 || a.skill==-1 || monster_type[a.type].rank==0)continue;
			Boss_skill& b=boss_skills[a.skill];
			if(shown(a)==0 && b.area!=STANCE)continue;
			text+=string(monster_type[a.type].name)+"的"+b.name+(shown(a)>0?" "+number(time)+"回合後":"")+(b.after==BREAK?"(還要"+number(a.left)+"傷害)":"")+"  ";
		}
		for(int kind=1;kind<=MARKS;kind++){
			for(int i=0;i<BLASTS;i++){
				if(blasts[i].time!=time || blasts[i].kind!=kind || shown(blasts[i])==0)continue;
				text+=in_color(trick_name[kind],13)+" "+number(time)+"回合後  ";
				break;
			}
		}
	}
	return text;
}

void draw_stage(); //記憶水晶的舞台,在memory.h
void drew_map(string preview=""){
	clear_screen();
	if(acting){
		draw_stage();
		return;
	}
	set_view();
	draw_field();
	field_size=drawings.size();
	add_fill(0,0,ART_W,16,0x2a3158); //圖片可能比一格大,標題和資訊要蓋在上面
	Region& a=regions[maps[cur_map].region];
	put_text(0,1,in_color(a.name,element_color[a.element])+"  "+maps[cur_map].name+(wearing(COMPASS) && duel==-1?"  "+in_color(compass_text(),11):""),15);
	string more=string("難度:")+hard_name[hard]+(harder()>0?"+"+number(harder())+"%":"")+(round_no>0?"  第"+number(round_no+1)+"輪":"");
	if(duel!=-1){
		Trial& t=trial_now();
		more=in_color(string("比試:")+limit_text[t.limit]+(t.limit==MAX_HITS?number(t.value)+"次(現在"+number(duel_hits)+"次)":"")+(t.turns>0?"  還剩"+number(t.turns-duel_turns)+"回合":""),14);
	}
	else if(wearing(CHEST_FINDER)){
		int cracks=0; //打得破的牆後面是密室
		for(int y=0;y<rows;y++)cracks+=count(map[y],map[y]+cols,(int)CRACK);
		more+="  "+in_color("寶箱:這裡"+number(chests_left(-1))+" 全區"+number(chests_left(maps[cur_map].region))+(cracks>0?" 有密室":""),14);
	}
	put_text(0,HUD+1,more,7);
	add_fill(VIEW*16,16,ART_W-VIEW*16,ART_H-16,0x14162a);
	add_button(1,0,VIEW,VIEW*2,KEY_MAP);
	drew_hud();
	drew_monsters(preview);
	bool fight=duel!=-1; //打王的時候下面要留給招式
	for(int k=0;k<MONSTERS;k++)if(monsters[k].hp>0 && monsters[k].awake && monster_type[monsters[k].type].rank>0 && !is_elite(monsters[k].type))fight=true;
	string cast=hp>0?cast_text():"";
	int y=25;
	if(cast!="")y=put_text(25,1,cast,12,SCREEN_COLS-2,2)+1;
	y=put_text(y,1,message+hurt,15,SCREEN_COLS-2,28-y);
	if(y<27 && (!fight || hp<=0))put_text(27,1,grow_text(maps[cur_map].region),7,SCREEN_COLS-2);
	put_keys("M地圖 B背包 C技能 V裝備 T圖鑑 G自動走 Q換武器 F採集 空白鍵等待 S存檔 L讀檔 Esc選單");
	show();
}

//滑鼠點到地圖的哪一格
Cell clicked_cell(int key){
	Cell c={(key-KEY_MAP)/SCREEN_COLS-1+view_y,(key-KEY_MAP)%SCREEN_COLS/2+view_x,0};
	return c;
}

//方向鍵是哪個方向,點地圖就是往那一格的方向。其他的鍵回傳-1
int key_direction(int key){
	if(key>=KEY_MAP){
		int dy=clicked_cell(key).y-py;
		int dx=clicked_cell(key).x-px;
		return dy==0 && dx==0?-1:abs(dy)>abs(dx)?(dy<0?0:2):(dx>0?1:3);
	}
	if(key==KEY_UP)return 0;
	if(key==KEY_RIGHT)return 1;
	if(key==KEY_DOWN)return 2;
	if(key==KEY_LEFT)return 3;
	return -1;
}

//按J或Enter是確定
bool is_ok(int key){
	return key=='j' || key==13;
}

//太長的一列從空格切斷再寫..,不會只剩半個詞
string shorten(string text,int width){
	text.erase(text.find_last_not_of(' ')+1);
	if(text_width(text)<=width)return text;
	size_t end=text.size()-1;
	while(end>0 && (text[end]!=' ' || text_width(text.substr(0,end))>width-2))end--;
	return text.substr(0,end)+"..";
}

//捲動的清單,顯示height列、width個字寬。active是false就不顯示游標,icons是每一列前面的圖片
void draw_list(vector<string>& lines,int cursor,int y,int x,int height,int width,bool active=true,vector<string>* icons=NULL){
	int count=lines.size();
	int top=min(max(cursor-height/2,0),max(count-height,0));
	for(int i=top;i<count && i<top+height;i++){
		bool here=active && i==cursor;
		if(here)add_fill(x*8,(y+i-top)*16,width*8,16,0x3a4580);
		if(active)add_button(y+i-top,x,1,width,KEY_ROW+i);
		int left=x+1;
		if(icons!=NULL && pictures_ready){
			put_picture(y+i-top,left,(*icons)[i]);
			left+=3;
		}
		put_text(y+i-top,left,shorten(lines[i],x+width-left),here?15:7,x+width-left);
	}
	if(count<=height)return;
	add_fill((x+width)*8,y*16,4,height*16,0x2c3258); //捲到哪裡了
	add_fill((x+width)*8,y*16+top*height*16/count,4,max(height*height*16/count,8),0x8a94c8);
}

//上下鍵、滾輪或用滑鼠點來移動游標,其他鍵就回傳false。再點一次已經選到的那一列等於按Enter,once是點一次就好
bool move_cursor(int& key,int& cursor,int count,bool once=false){
	if(key>=KEY_ROW && key<KEY_ROW+count && (once || key==KEY_ROW+cursor)){
		cursor=key-KEY_ROW;
		key=13;
	}
	bool up=key==KEY_UP || key==KEY_WHEEL_UP;
	bool down=key==KEY_DOWN || key==KEY_WHEEL_DOWN;
	if(count==0)return false;
	if(key>=KEY_ROW && key<KEY_ROW+count)cursor=key-KEY_ROW;
	else if(up || down)cursor=(cursor+(up?count-1:1))%count;
	else return false;
	play_sound("游標");
	return true;
}

//左右鍵或用滑鼠點來換分頁,其他鍵就回傳false
bool move_tab(int key,int& tab,int count){
	if(key>=KEY_TAB && key<KEY_TAB+count)tab=key-KEY_TAB;
	else if(key==KEY_LEFT)tab=(tab+count-1)%count;
	else if(key==KEY_RIGHT)tab=(tab+1)%count;
	else return false;
	play_sound("游標");
	return true;
}

//畫面中間的小框,寫兩列字。後面的東西都不能點了
void put_box(int x,int width,string question,string answer){
	panel(12,x,4,width,0x2a3158);
	for(int y=12;y<16;y++)put_text(y,x,string(width,' '),7);
	put_text(13,x+3,question,15);
	put_text(14,x+3,answer,11);
	buttons.clear();
}

//問一個問題,按J或Enter是好,其他鍵是不要
bool confirm(string question){
	int width=max(text_width(question),30)+6;
	int x=(SCREEN_COLS-width)/2;
	put_box(x,width,question,"J:好    其他鍵:不要");
	add_button(14,x,2,10,13);
	add_button(14,x+10,2,width-10,KEY_ESC);
	show();
	return is_ok(read_key());
}
