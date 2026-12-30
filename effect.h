//動畫:角色和怪物怎麼動、招式的特效、飄起來的字。只影響畫面,不會改到遊戲的規則
//沒有圖片的時候不放動畫,特效只寫一個字

//======== 誰在動 ========
//大家在地圖上的位置一下子就換好了,畫的時候再慢慢移過去
struct Mover{
	int slide,slide_time;      //什麼時候開始移動,要多久
	double x,y,to_x,to_y;      //從差幾點的地方移到差幾點的地方
	double hop;                //移到一半的時候跳多高
	int lunge,lunge_time;      //撲出去再回來
	double lunge_x,lunge_y;
	int hit;                   //什麼時候被打中
	double push_x,push_y;
	unsigned hit_color;
	int shiver;                //發抖到什麼時候
	int fade;                  //記憶水晶的演員什麼時候開始慢慢出現或不見,0是沒有
	bool leaving;              //是不見
};
const int MOVERS=SHOT_ID+SHOTS; //編號:第幾隻怪物、角色(PLAYER_ID)、第幾個丟出來的東西(SHOT_ID開始)
Mover movers[MOVERS];
int still_at;                  //到什麼時候大家都動完了
int shake_start,shake_time;    //畫面震動
double shake_size;
const int HIT_TIME=220,FADE_TIME=350;

//從開始到現在過了多少,0到1
double progress(int start,int time){
	return time<=0?1:min(max((now_time-start)/(double)time,0.0),1.0);
}

void slide_place(Mover& m,double& x,double& y){
	double t=progress(m.slide,m.slide_time);
	x=m.x+(m.to_x-m.x)*t;
	y=m.y+(m.to_y-m.y)*t;
}

void move_until(int time){
	still_at=max(still_at,now_time+time);
	busy_until=max(busy_until,still_at);
}

//已經換到新的位置,原來在差x、y點的地方。to_x和to_y不是0就是還沒換位置,先衝過去給人看
void slide(int who,double x,double y,int time,double hop=0,double to_x=0,double to_y=0){
	if(!pictures_ready)return;
	Mover& m=movers[who];
	double old_x,old_y;
	slide_place(m,old_x,old_y);
	m.x=old_x+x; //還沒走完就接著走
	m.y=old_y+y;
	m.to_x=to_x;
	m.to_y=to_y;
	if(m.x==to_x && m.y==to_y)time=0; //根本沒有動
	m.slide=now_time;
	m.slide_time=time;
	m.hop=hop;
	move_until(time);
}

//往(x,y)的方向撲出去幾點再回來,撲到的時候剛好過了一半的時間
void lunge(int who,double x,double y,int time){
	Mover& m=movers[who];
	m.lunge=now_time;
	m.lunge_time=time;
	m.lunge_x=x;
	m.lunge_y=y;
	move_until(time);
}

//被打中:變色、發抖、往後退
void take_hit(int who,double push_x,double push_y,unsigned color){
	Mover& m=movers[who];
	m.hit=now_time;
	m.push_x=push_x;
	m.push_y=push_y;
	m.hit_color=color;
	busy_until=max(busy_until,now_time+HIT_TIME);
}

void shake(double size,int time){
	if(size<shake_size*(1-progress(shake_start,shake_time)))return; //比較大的還沒震完
	shake_start=now_time;
	shake_time=time;
	shake_size=size;
}

//走一格要多久,附近沒有怪物就走快一點
int step_time(){
	for(int k=0;k<MONSTERS;k++)if(monsters[k].hp>0 && abs(monsters[k].y-py)+abs(monsters[k].x-px)<=8)return 90;
	return 55;
}

//======== 特效 ========
//picture是第幾張圖,也可以是下面這幾種
const int SQUARE=-1,ARC=-2,CIRCLES=-3,WORDS=-4; //碎片、刀光、往外散開的圈圈、飄起來的字
struct Effect{
	int picture;
	int start,time;       //什麼時候開始,多久以後消失
	double x,y;           //從地圖的哪一點開始
	double way,to_way;    //往哪個方向離開那一點:0是上面,順時針一格是45度
	double away,to_away;  //離開幾點。刀光和圈圈是半徑
	double turn,to_turn;  //圖片轉到哪個方向
	double zoom,to_zoom;  //放大幾倍。碎片是幾點大,刀光和圈圈是幾點粗
	double fall;          //最後會掉下去幾點
	int alpha;
	double fade;          //過了多少才開始變透明
	bool steady;          //一直一樣快,不然是先快後慢
	bool melt;            //一點一點不見
	int mix;              //染色百分之幾
	unsigned color;
	string text;
};
vector<Effect> effects;

//特效用的亂數,0到1。不能用rand,不然放動畫會改變遊戲
double wobble(){
	static unsigned seed=7;
	seed=seed*1103515245+12345;
	return (seed>>16&1023)/1023.0;
}

//在地圖的(x,y)點放一個特效,回傳它可以再改其他設定。wait是多久以後才開始
Effect& put_effect(int picture,double x,double y,int time,int wait=0){
	static Effect nothing;
	const int row=(int)floor(y/16),col=(int)floor(x/16);
	if(!pictures_ready || effects.size()>2500 || (!acting && (!inside(row,col) || !in_sight(row,col))))return nothing; //黑暗中看不到的地方也看不到特效
	Effect e={picture,now_time+wait,time,x,y};
	e.zoom=e.to_zoom=1;
	e.alpha=100;
	e.fade=0.6;
	effects.push_back(e);
	busy_until=max(busy_until,e.start+time);
	return effects.back();
}

//往外噴的碎片,顏色從圖片裡面挑。room是噴多遠,fall是最後掉下去幾點
void add_sparks(int picture,double x,double y,int count,double room,double fall,int wait=0){
	for(int i=0;i<count && pictures_ready;i++){
		Picture& p=pictures[picture];
		Effect& e=put_effect(SQUARE,x,y,220+(int)(wobble()*220),wait);
		e.way=e.to_way=wobble()*8;
		e.away=2;
		e.to_away=room*(0.4+0.6*wobble());
		e.fall=fall;
		e.zoom=2+wobble()*1.5;
		e.color=0xffffff;
		for(int n=0;n<9 && !p.dots.empty();n++){
			unsigned dot=p.dots[(int)(wobble()*(p.dots.size()-1))];
			if(dot>>24<200 || (dot&0xff)+(dot>>8&0xff)+(dot>>16&0xff)<250)continue; //不要黑邊
			e.color=dot&0xffffff;
			break;
		}
	}
}

//圈圈,從from點散開到to點(或是縮進來)
void add_circle(double x,double y,double from,double to,unsigned color,int time,int wait=0){
	Effect& e=put_effect(CIRCLES,x,y,time,wait);
	e.away=from;
	e.to_away=to;
	e.zoom=4;
	e.color=color;
	e.alpha=80;
	e.fade=0.2;
}

//從地圖的一格飄起來的字,同一格的會往上疊
void add_words(int y,int x,string text,int color,int size=15){
	double up=0;
	if(map[y][x]>=MONSTER_TILE)up=max(pictures[find_picture(monster_type[monsters[map[y][x]-MONSTER_TILE].type].name)].h-16,0); //大隻的寫在頭上
	for(size_t i=0;i<effects.size();i++){
		Effect& e=effects[i];
		if(e.picture==WORDS && e.x==x*16+8 && fabs(e.y-y*16)<1 && now_time-e.start<250)up=max(up,e.away+e.zoom);
	}
	Effect& e=put_effect(WORDS,x*16+8,y*16,700);
	e.text=text;
	e.away=up;
	e.to_away=up+13;
	e.zoom=size;
	e.color=color;
}

const double FACING=99; //角色面對的方向
//在地圖的一格放出招式的特效。wait是多久以後才開始,way是攻擊的方向(0是上面,順時針一格是45度)
//沒有圖片的時候寫一個字,下次drew_map就會消失
void paint(int y,int x,string icon,int element=NONE,int wait=0,double way=FACING){
	if(!acting && !on_screen(y,x))return;
	if(!pictures_ready){
		put_text(y-view_y+1,(x-view_x)*2,icon,map[y][x]>=MONSTER_TILE || map[y][x]==PLAYER?207:element_color[element]);
		return;
	}
	const int n=effect_kind(icon);
	if(n==-1)return;
	const Effect_kind& s=effect_kinds[n];
	const int picture=find_picture(s.picture);
	if(way==FACING)way=facing*2;
	const double X=x*16+8,Y=y*16+8;
	Effect& e=put_effect(picture,X,Y,s.time,wait);
	e.way=e.to_way=s.forward?way:0;
	e.away=s.away;
	e.to_away=s.to_away;
	e.to_turn=s.forward?way:0;
	e.turn=e.to_turn+s.spin*(s.spin>4 || s.spin<-4 || (x+y)%2==0?1:-1); //隔壁的格子轉另一邊
	e.zoom=s.zoom;
	e.to_zoom=s.to_zoom;
	if(s.time<150){ //箭矢:每一格接著飛過去
		e.steady=true;
		e.fade=0.9;
	}
	if(element!=NONE && s.forward){ //刀光和爪痕染上屬性的顏色
		e.mix=45;
		e.color=text_color[element_color[element]];
	}
	if(!s.forward && y==py && x==px)e.alpha=75; //才看得到角色
	add_sparks(picture,X,Y,effects.size()>600?s.sparks/3:s.sparks,16,s.fall,wait+s.time/4);
}

//圖片在地圖的一格上站著的樣子,慢慢變淡:位移的殘影、倒下的怪物
Effect& add_ghost(int y,int x,string name,int time,unsigned color,int mix){
	const int n=find_picture(name);
	Effect& e=put_effect(n,x*16+8,y*16+16-pictures[n].h/2.0,time);
	e.color=color;
	e.mix=mix;
	return e;
}

//元素的顏色,無屬性是白色
unsigned element_light(int element){
	return element==NONE?0xf0f4ff:text_color[element_color[element]];
}

//恢復了HP。before是恢復前的HP
void show_heal(int before){
	paint(py,px,"癒");
	if(hp>before)add_words(py,px,"+"+number(hp-before),10);
}

//集中力量:圈圈縮進來,碎片被吸過去
void add_charge(int y,int x,int element,double size){
	const double X=x*16+8,Y=y*16+8;
	add_circle(X,Y,size,5,element_light(element),320);
	for(int i=0;i<8;i++){
		Effect& e=put_effect(SQUARE,X,Y,300,i*12);
		e.way=e.to_way=i+wobble();
		e.away=size;
		e.to_away=4;
		e.zoom=e.to_zoom=3;
		e.color=element_light(element);
	}
}

//======== 揮武器 ========
//手上的武器怎麼揮,角度0是正前方,一格是45度
struct Swing{
	double tilt;         //圖片本來朝哪個方向,大部分是右上
	double from,to;      //從哪個方向揮到哪個方向
	double away,to_away; //離角色幾點
	double zoom;
	int time;
	bool light;          //有沒有刀光
};
const int BLADES=5; //雙刀要揮兩次
Swing swings[WEAPONS]={ //順序和weapon_name一樣
	{1, -2.6,2.2, 12,13,1.2,170,true},   //劍
	{1, 0,0,      -8,24,1.5,180,false},  //長槍
	{1, -1,7,     13,13,1.4,230,true},   //戰斧
	{1, -3,0.2,   10,18,1.5,170,true},   //鐵鎚
	{-1,0,0,      11,8, 1.1,240,false},  //弓
	{0, -2.2,1.8, 11,12,1.1,130,true},   //雙刀
	{1, -3,3,     16,17,1.6,220,true},   //鐮刀
	{1, -1.6,0,   6,14, 1.3,220,false},  //法杖
	{0, 0,0,      0,0,  1.0,130,false},  //拳沒有武器,每一格的特效就是拳頭
};

int swing_side=1; //往右揮還是往左揮
const int READY=45; //先舉起來多久
//先往後舉再揮出去,far_away是打得到幾格遠
void swing_weapon(int far_away,int element){
	swing_side=-swing_side;
	const int w=weapon();
	const Swing& s=swings[w];
	const double x=px*16+8,y=py*16+7;
	const int picture=find_picture(items[equip[0]].name);
	lunge(PLAYER_ID,move_x[facing]*6,move_y[facing]*6,240);
	for(int n=0;n<(w==BLADES?2:w==FIST?0:1);n++){
		const int turn=n==0?swing_side:-swing_side,wait=n*55;
		for(int i=0;i<2;i++){ //0是舉起來,1是揮出去
			Effect& e=put_effect(picture,x,y,i==0?READY:s.time,wait+i*READY);
			e.way=facing*2+s.from*turn;
			e.to_way=i==0?e.way:facing*2+s.to*turn;
			e.away=s.away;
			e.to_away=i==0?s.away-3:s.to_away;
			e.turn=e.way-s.tilt;
			e.to_turn=e.to_way-s.tilt;
			e.zoom=e.to_zoom=s.zoom;
			e.fade=i==0?0.99:0.8;
		}
		if(!s.light)continue;
		Effect& e=put_effect(ARC,x,y,s.time,wait+READY);
		e.way=facing*2+s.from*turn;
		e.to_way=facing*2+s.to*turn;
		e.away=e.to_away=14+far_away*9;
		e.zoom=6;
		e.to_zoom=11;
		e.color=element_light(element);
		e.alpha=85;
	}
}

//武器揮多久才會揮到way這個方向
int swing_time(double way){
	const Swing& s=swings[weapon()];
	if(!s.light)return 35;
	double part=((way-facing*2)*swing_side-s.from)/(s.to-s.from);
	const double circle=8/(s.to-s.from);
	part-=floor(part/circle)*circle;
	return part>1?s.time/2:(int)((1-sqrt(1-part))*s.time);
}

//把東西丟過去,回傳多久以後到。element是哪一種球
int throw_ball(double from_y,double from_x,double y,double x,int element,int wait){
	const double dy=y-from_y,dx=x-from_x;
	const int time=40+(int)(sqrt(dy*dy+dx*dx)*22);
	Effect& e=put_effect(find_picture(ball_name[element]),from_x*16+8,from_y*16+8,time,wait);
	e.way=e.to_way=e.turn=e.to_turn=atan2(dx,-dy)*4/PI;
	e.to_away=sqrt(dy*dy+dx*dx)*16;
	e.zoom=0.6;
	e.to_zoom=1.3;
	e.steady=true;
	e.fade=0.99;
	return wait+time;
}

//怪物的普通攻擊像哪一個招式:右邊是地圖上的那個字。其他的怪物看屬性
const char* monster_hits[][2]={
	{"爪","狼鼠犬貓熊猴鷲鷹鴉鳥鼴猿屍食鬼獸龍帝幼鱷蟹蛇蜥蟲花芬九首伊"},
	{"斬","骨兵賊騎盜將甲螂船死黑劍沙聖奧土宗斧舞稻爵獅"},
	{"砸","盾肉像岩石豬羊角鹿龜眼礦晶機鋼殲匠秤墓車史大時"},
	{"刺","蜂蚊蠍槍掌械卒"},
	{"鞭","草苗蛛偶"},
	{"箭","弓獵射"},
	{"毒","菇蛙"},
	{"血","蛭薇"},
	{"風","颶風"},
	{"爆","砲"},
	{"拳","眉"},
	{"星","賢"},
	{"音","歌"},
};
string monster_icon(Monster& a){
	const char* icon[7]={"爪","火","水","土","雷","光","暗"};
	for(size_t i=0;i<sizeof(monster_hits)/sizeof(monster_hits[0]);i++)if(strstr(monster_hits[i][1],monster_type[a.type].icon)!=NULL)return monster_hits[i][0];
	return icon[a.element];
}

//======== 畫出來 ========
//撲出去的樣子:先往後縮,一半的時候撲到最遠,再慢慢回來
double reach(double t){
	if(t<0.3)return -t;
	if(t<0.5)return -0.3+(t-0.3)*6.5;
	return (1-t)*(1-t)*4;
}

//把屬於某個人的圖移到牠現在的位置
void pose(Art& a){
	Mover& m=movers[a.who];
	double x,y;
	slide_place(m,x,y);
	const double t=progress(m.slide,m.slide_time);
	if(a.body){
		const double up=m.hop*4*t*(1-t);
		y-=up;
	}
	const double way=reach(progress(m.lunge,m.lunge_time));
	if(m.lunge_time>0 && way!=0){
		x+=m.lunge_x*way;
		y+=m.lunge_y*way;
		if(a.body)a.tall=1+way*(way<0?0.6:0.12);
	}
	const double left=1-progress(m.hit,HIT_TIME);
	if(left>0){
		x+=m.push_x*left*left+((now_time-m.hit)/15%2*2-1)*2*left;
		y+=m.push_y*left*left;
		if(a.body){
			a.color=m.hit_color;
			a.mix=(int)(min(left*1.5,1.0)*85);
			a.tall*=1-0.2*left;
		}
	}
	if(now_time<m.shiver)x+=now_time/40%2*3-1.5;
	if(m.fade!=0){
		const double seen=progress(m.fade,FADE_TIME);
		a.alpha=(int)(a.alpha*(m.leaving?1-seen:seen));
	}
	a.x+=(int)floor(x+0.5);
	a.y+=(int)floor(y+0.5);
}

//t是放了多少,0到1。(left,top)是地圖的左上角在畫布的哪裡
void draw_effect(Effect& e,double t,double left,double top){
	const double p=e.steady?t:1-(1-t)*(1-t);
	const double away=e.away+(e.to_away-e.away)*p;
	const double zoom=e.zoom+(e.to_zoom-e.zoom)*p;
	const int alpha=(int)(e.alpha*min((1-t)/(1-e.fade),1.0));
	double x=left+e.x,y=top+e.y;
	if(e.picture==CIRCLES || e.picture==ARC){
		const double turn=e.to_way-e.way;
		if(e.picture==CIRCLES)draw_arc(x,y,away,zoom,0,8,e.color,alpha);
		else draw_arc(x,y,away,zoom,e.way+turn*max(p*1.7-0.7,0.0),e.way+turn*min(p*1.7+0.02,1.0),e.color,alpha);
		return;
	}
	const double way=(e.way+(e.to_way-e.way)*p)*PI/4;
	x+=sin(way)*away;
	y+=-cos(way)*away+e.fall*t*t;
	if(e.picture==WORDS){
		Big_text text={e.text,(int)x,(int)y,(int)e.zoom+(t<0.1?5:0),(int)e.color};
		if(acting){ //舞台會放大兩倍
			text.x*=2;
			text.y*=2;
		}
		if(acting || (x>8 && x<VIEW*16-8 && y>24 && y<VIEW*16+8))flying_texts.push_back(text);
		return;
	}
	if(e.picture==SQUARE){
		const int size=max((int)(zoom*(1.3-t)+0.5),1);
		draw_art(make_art(-1,(int)x-size/2,(int)y-size/2,size,size,e.color,alpha));
		return;
	}
	Picture& q=pictures[e.picture];
	Art a=make_art(e.picture,(int)floor(x-q.w*zoom/2+0.5),(int)floor(y-q.h*zoom/2+0.5),0,0,e.color,alpha);
	a.zoom=zoom;
	a.turn=e.turn+(e.to_turn-e.turn)*p;
	a.mix=e.mix;
	if(e.melt)a.gone=(int)(t*110)-10;
	draw_art(a);
}

//不再動了,特效也全部拿掉
void clear_moves(){
	effects.clear();
	for(int i=0;i<MOVERS;i++)movers[i]=Mover();
}

int fade_start,fade_time;      //記憶水晶的畫面慢慢變亮或變暗
int fade_from,fade_to;         //黑色百分之幾

void draw_night(); //記憶水晶的晚上,在memory.h

//地圖上的東西移到現在的位置,再畫特效。鏡頭跟著角色一起移動
void draw_moving(){
	static int last_map=-1;
	if(last_map!=cur_map){ //換地圖了,之前的都不要
		last_map=cur_map;
		clear_moves();
	}
	double x,y;
	slide_place(movers[PLAYER_ID],x,y);
	const int me_x=px*16+(int)floor(x+0.5),me_y=py*16+(int)floor(y+0.5);
	int left=-view_x*16,top=16-view_y*16; //地圖的左上角在畫布的哪裡
	if(cols>VIEW)left=-min(max(me_x-VIEW*8,0),(cols-VIEW)*16);
	if(rows>VIEW)top=16-min(max(me_y-VIEW*8,0),(rows-VIEW)*16);
	left=max(min(left,32-view_x*16),-32-view_x*16); //只多畫了兩格,鏡頭不能差太多
	top=max(min(top,48-view_y*16),-16-view_y*16);
	int shift_x=view_x*16,shift_y=view_y*16-16; //drawings記的是畫面左上角算過來的位置
	if(acting)left=top=shift_x=shift_y=0;
	const double quiet=1-progress(shake_start,shake_time);
	left+=(int)(shake_size*quiet*cos(now_time*0.41));
	top+=(int)(shake_size*quiet*sin(now_time*0.35));
	for(int i=0;i<field_size;i++){
		Art a=drawings[i];
		a.y-=bob(a);
		if(a.move==1)a.move=0;
		if(a.who!=-1)pose(a);
		a.x+=left+shift_x;
		a.y+=top+shift_y;
		draw_art(a);
	}
	if(acting)draw_night();
	size_t count=0;
	for(size_t i=0;i<effects.size();i++){
		if(now_time>=effects[i].start+effects[i].time)continue;
		if(count!=i)effects[count]=effects[i];
		Effect& e=effects[count++];
		if(now_time>=e.start)draw_effect(e,(now_time-e.start)/(double)e.time,left,top);
	}
	effects.resize(count);
	if(acting)draw_art(make_art(-1,0,0,ART_W,ART_H,0x0a0818,(int)(fade_from+(fade_to-fade_from)*progress(fade_start,fade_time))));
}

//======== 播放 ========
bool fought; //這回合放過攻擊的動畫,放完要把這段時間按的鍵丟掉

//放一段時間的動畫,時間是千分之一秒。這段時間角色不能動
void play_for(int time){
	const DWORD start=GetTickCount();
	const int from=now_time;
	for(int t=15;t<time && pictures_ready;t+=15){
		if(acting && key_waiting())return; //看記憶水晶的時候按鍵馬上有反應
		if((int)(GetTickCount()-start)>t+15)continue; //畫得太慢就少畫幾格
		wait_time(start+t-GetTickCount());
		now_time=from+t;
		show();
	}
	wait_time(start+time-GetTickCount());
	now_time=from+time;
}

//讓特效停一下,並丟掉這段時間按住的鍵,才不會放開後還一直動
void hold_effect(int time){
	show();
	play_for(time);
	keys.clear();
}

//等大家都移動完
void play_moves(){
	if(pictures_ready && now_time<still_at)play_for(still_at-now_time);
}

//下一個動作之前,先讓大家移動到現在的位置
void catch_up(){
	if(!pictures_ready)return;
	drew_map();
	play_moves();
}

//有人被打中了:換成新的血量,停一下讓人看清楚
void play_hit(int time){
	if(!pictures_ready)return;
	fought=true;
	drew_map();
	play_for(time);
}
