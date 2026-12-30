//記憶水晶:用小小的舞台把以前的事演出來。劇本在data.h的memories
//只有畫舞台的那一下會借用地圖,畫完馬上換回來,所以中途關掉視窗存檔也不會存到舞台

struct Actor{
	string name,picture;
	int y,x;
	int up;        //離地幾點,坐在船上的時候用
	double zoom;
	int turn,flip;
	double tall;
	bool thing;    //東西:沒有影子也不會晃
	bool flat;     //貼在地上,大家都踩在它上面
	bool lit;      //晚上會發光
	bool ghost;    //半透明
	bool hidden;
};
vector<Actor> actors;
const int STAGE_H=10,STAGE_W=25;
int stage_map[MAX][MAX];   //舞台的地形
int stage_look;            //長得像哪一張地圖
bool stage_night,stage_card; //晚上、還在黑色的標題
string stage_name,stage_when; //水晶的名字、這一幕是什麼時候
int talking;               //誰在說話,-1是沒有
bool stopped,hurry;        //按了Esc不看了、按了J馬上演到下一句話

//舞台跟真的地圖交換,換兩次就換回來了
void swap_stage(){
	static int stage_rows=STAGE_H,stage_cols=STAGE_W,stage_y=1,stage_x=0;
	static vector<int> nothing;
	swap_ranges(map[0],map[0]+MAX*MAX,stage_map[0]);
	swap(rows,stage_rows);
	swap(cols,stage_cols);
	swap(view_y,stage_y);
	swap(view_x,stage_x);
	swap(cur_map,stage_look);
	props.swap(nothing);
}

//把圖片放在舞台上,(x,y)是腳下的那一點
Art& stand(string name,int x,int y,double zoom){
	const int n=find_picture(name);
	Art& a=add_picture(n,x-(int)(pictures[n].w*zoom/2),y-(int)(pictures[n].h*zoom));
	a.zoom=zoom;
	return a;
}

void draw_actor(int i){
	Actor& a=actors[i];
	if(a.hidden)return;
	const int x=a.x*16+8,y=a.y*16+16;
	drawing_who=i;
	if(!a.thing && a.up==0 && !a.ghost)stand("影子",x,y,a.zoom);
	Art& p=stand(a.picture,x,y-a.up,a.zoom);
	p.move=!a.thing && a.turn==0 && a.tall==1;
	p.turn=a.turn;
	p.flip=a.flip;
	p.tall=a.tall;
	p.body=a.tall==1;
	if(a.ghost)p.alpha=50;
	const int top=p.y;
	if(i==talking){ //說話的人頭上有小三角形
		for(int n=0;n<5;n++)add_fill(x-4+n-(n>0),top-8+n,8-(n-(n>0))*2,1,0x10132a);
		for(int n=0;n<3;n++)add_fill(x-3+n,top-7+n,6-n*2,1,0xffe27a);
	}
	drawing_who=-1;
}

//晚上離光越遠越暗。每一格畫面都重算,光才會跟著人一起走
void draw_night(){
	vector<double> light; //每個光的位置和大小
	for(size_t i=0;i<actors.size() && stage_night;i++){
		if(!actors[i].lit || actors[i].hidden)continue;
		double x,y;
		slide_place(movers[i],x,y);
		light.push_back(actors[i].x*16+8+x);
		light.push_back(actors[i].y*16+4+y);
		light.push_back(actors[i].zoom*56);
	}
	const int SIZE=4; //4*4點一起算
	for(int y=0;y<STAGE_H*16 && stage_night;y+=SIZE){
		for(int x=0;x<STAGE_W*16;x+=SIZE){
			double dark=1;
			for(size_t i=0;i<light.size();i+=3){
				const double dx=(x+2-light[i])/light[i+2],dy=(y+2-light[i+1])/light[i+2];
				dark=min(dark,dx*dx+dy*dy);
			}
			draw_art(make_art(-1,x,y,SIZE,SIZE,0x080c28,(int)(dark*46)));
		}
	}
}

//四周都是牆的地方,房間的外面
bool is_outside(int y,int x){
	for(int i=y-1;i<=y+1;i++)for(int j=x-1;j<=x+1;j++)if(inside(i,j) && map[i][j]!=WALL)return false;
	return true;
}

//地板、東西和演員照順序畫,越下面的越後面畫
void draw_stage(){
	if(pictures_ready){
		swap_stage();
		for(int i=0;i<STAGE_H*STAGE_W;i++)draw_floor(i/STAGE_W,i%STAGE_W);
		for(int i=0;i<STAGE_H*STAGE_W;i++)draw_props(i/STAGE_W,i%STAGE_W);
		if(!stage_night)add_fill(0,0,STAGE_W*16,STAGE_H*16,0x1c1838,20); //地上暗一點,才看得清楚人
		for(size_t i=0;i<actors.size();i++)if(actors[i].flat)draw_actor(i);
		for(int y=0;y<STAGE_H;y++){
			for(int x=0;x<STAGE_W;x++){
				if(is_outside(y,x))add_fill(x*16,y*16,16,16,0x0b0a18);
				else draw_thing(y,x);
			}
			for(size_t i=0;i<actors.size();i++)if(!actors[i].flat && actors[i].y==y)draw_actor(i);
		}
		swap_stage();
		field_size=drawings.size();
	}
	put_title("記憶水晶「"+stage_name+"」",stage_when);
	panel(20,0,8,SCREEN_COLS,0x10132a);
	put_text(27,54,"按J或Enter快轉到下一句話  Esc 跳過",8);
	add_button(1,0,SCREEN_ROWS-1,SCREEN_COLS,13);
	add_button(27,81,1,15,KEY_ESC);
	if(stage_card){
		Big_text name={stage_name,ART_W/2,130,34,14},when={stage_when,ART_W/2,196,24,15};
		big_texts.push_back(name);
		big_texts.push_back(when);
	}
	show();
}

//演一段時間。這段時間按J就馬上演完,按Esc就不看了,按住不放的不算
void play_part(int time){
	const int end=now_time+time;
	while(!stopped && now_time<end){
		if(hurry || !pictures_ready)now_time=end;
		else play_for(end-now_time);
		while(!stopped && key_waiting()){
			const bool held=!keys.empty() && keys[0]>=KEY_HELD;
			const int key=read_key();
			if(held)continue;
			if(key==KEY_ESC)stopped=true;
			if(is_ok(key) || key==' ')hurry=true;
		}
	}
}

void stage_sound(string name){
	if(!hurry)play_sound(name);
}

int find_song(string name){
	for(int i=0;i<SONGS;i++)if(name==songs[i].name)return i;
	return -1;
}

//名字用這幾個字開頭的演員,用+隔開可以寫好幾種
vector<int> find_actors(string names){
	vector<int> list;
	istringstream parts(names);
	string name;
	while(getline(parts,name,'+')){
		for(size_t i=0;i<actors.size();i++)if(actors[i].name.compare(0,name.size(),name)==0)list.push_back(i);
	}
	return list;
}

//把劇本的一幕變成舞台和演員
void set_stage(int n){
	Memory& a=memories[n];
	const char* letters="#TSWLPHG";
	const int tile[8]={WALL,TREE,STONE,POND,LAVA,PILLAR,HOUSE,TOMB};
	stage_name=a.crystal;
	stage_when=a.when;
	stage_look=find_map(a.look);
	stage_night=a.night;
	memset(stage_map,0,sizeof(stage_map));
	for(int i=0;i<STAGE_H*STAGE_W;i++){
		const char* p=strchr(letters,a.stage[i]);
		int& cell=stage_map[i/STAGE_W][i%STAGE_W];
		if(p!=NULL)cell=tile[p-letters];
		else if(a.stage[i]>='a')cell=stage_map[i/STAGE_W][i%STAGE_W-1]; //有人站的地方,地面跟左邊一樣
	}
	actors.clear();
	istringstream cast(a.cast);
	string one;
	while(cast>>one){
		const size_t end=one.find_first_of("=#_*-~^%",1),flags=one.find_first_of("#_*-~^%",1);
		Actor b={one.substr(1,end-1),"",0,0,0,1,0,0,1};
		b.picture=end==flags?b.name:one.substr(end+1,flags-end-1);
		for(size_t i=flags;i<one.size();i++){
			if(one[i]=='#')b.thing=true;
			if(one[i]=='_')b.thing=b.flat=true;
			if(one[i]=='*')b.lit=true;
			if(one[i]=='-')b.hidden=true;
			if(one[i]=='~')b.ghost=true;
			if(one[i]=='^')b.up=atoi(&one[i+1]);
			if(one[i]=='%')b.zoom=atoi(&one[i+1])/100.0;
		}
		for(int i=0;i<STAGE_H*STAGE_W;i++){
			if(a.stage[i]!=one[0])continue;
			b.y=i/STAGE_W;
			b.x=i%STAGE_W;
			actors.push_back(b);
		}
	}
}

struct Walk{
	int who,time,next; //走一格要多久、下一格什麼時候走
	string way;
};

//大家照自己的路線走,每個人可以不一樣快
void walk_all(vector<Walk>& walks){
	while(!stopped){
		int wait=0;
		for(size_t i=0;i<walks.size();i++){
			Walk& w=walks[i];
			if(w.way=="")continue;
			if(now_time>=w.next){
				Actor& a=actors[w.who];
				const string step=w.way.substr(0,3);
				const int dy=(step=="下")-(step=="上"),dx=(step=="右")-(step=="左");
				a.y+=dy;
				a.x+=dx;
				if(dx!=0)a.flip=dx>0; //圖片本來都是看左邊
				slide(w.who,-dx*16,-dy*16,w.time,a.thing || a.up>0?0:2);
				w.way.erase(0,3);
				w.next=now_time+w.time;
			}
			wait=wait==0?w.next-now_time:min(wait,w.next-now_time);
		}
		if(wait==0)break;
		drew_map();
		play_part(wait);
	}
	if(now_time<still_at)play_part(still_at-now_time);
}

//一個演員做一個動作,回傳要演多久。不認識的動作就是換一張圖片
int act(int i,string what){
	Actor& a=actors[i];
	const int x=a.x*16+8,y=a.y*16-a.up;
	const char end=what[what.size()-1];
	if(end=='!' || end=='?' || end=='.'){ //頭上冒出來的字
		Effect& e=put_effect(WORDS,x,y+8-pictures[find_picture(a.picture)].h*a.zoom,900);
		e.text=what;
		e.to_away=8;
		e.zoom=end=='.'?20:30;
		e.color=14;
		return 500;
	}
	if(what=="跳")lunge(i,0,-10,300);
	else if(what=="抖")movers[i].shiver=now_time+500;
	else if(what=="被打")take_hit(i,a.flip?-6:6,0,0xff4040);
	else if(what=="出現" || what=="消失"){
		if(what=="出現")a.hidden=false;
		movers[i].fade=now_time;
		movers[i].leaving=what=="消失";
		return FADE_TIME;
	}
	else if(what=="倒下")a.turn=2;
	else if(what=="跪下")a.tall=0.72;
	else if(what=="轉身")a.flip^=1;
	else if(what=="上船")a.up=5;
	else if(what=="落地")a.up=0;
	else if(what=="發光")a.lit=true;
	else if(what=="東張西望"){
		for(int n=0;n<4;n++){
			a.flip^=1;
			drew_map();
			play_part(280);
		}
	}
	else if(what=="翻跟斗"){
		lunge(i,0,-24,480);
		for(int n=1;n<=8;n++){
			a.turn=n%8;
			drew_map();
			play_part(60);
		}
	}
	else if(what.compare(0,3,"撲")==0){
		Actor& b=actors[find_actors(what.substr(3))[0]];
		a.flip=b.x>a.x;
		lunge(i,(b.x-a.x)*11,(b.y-a.y)*11,360);
		return 200; //撲到的時候接著演下一步
	}
	else{
		a.picture=what;
		return 300;
	}
	return what=="抖"?500:320;
}

//畫面、聲音、音樂和停一下,回傳要演多久
int stage_command(string name,string what){
	if(name=="聲音")stage_sound(what);
	else if(name=="音樂")play_music(find_song(what));
	else if(name=="等")return atoi(what.c_str());
	else if(what=="搖"){
		shake(4,400);
		return 400;
	}
	else{ //閃
		Effect& e=put_effect(SQUARE,STAGE_W*8,STAGE_H*8,500);
		e.zoom=e.to_zoom=STAGE_W*64;
		e.color=0xffffff;
		e.fade=0;
		return 300;
	}
	return 0;
}

//演劇本的一步:說一句話,或是幾件事同時發生
void play_step(string step){
	size_t p=step.find(':');
	if(p!=string::npos){
		string name=step.substr(0,p),face;
		hurry=false;
		for(size_t i=0;i<actors.size();i++){
			if(actors[i].name!=name)continue;
			face=actors[i].picture;
			if(actors[i].hidden)continue; //躺在床上的國王
			talking=i;
			if(actors[i].turn==0 && actors[i].tall==1)lunge(i,0,-4,240);
		}
		const string order="甲乙丙丁戊一二三四五六七八九"; //白袍人甲說話的時候只寫白袍人
		if(face!="" && name.size()>6 && order.find(name.substr(name.size()-3))!=string::npos)name.erase(name.size()-3);
		if(!say(name,step.substr(p+1),face))stopped=true;
		talking=-1;
		return;
	}
	if(!pictures_ready)return;
	istringstream parts(step);
	string part;
	vector<Walk> walks;
	vector<int> leaving;
	int time=0;
	while(getline(parts,part,'&') && !stopped){
		p=part.find_first_of(">=*");
		const string name=part.substr(0,p),what=part.substr(p+1);
		if(name=="畫面" || name=="聲音" || name=="音樂" || name=="等"){
			time=max(time,stage_command(name,what));
			continue;
		}
		const vector<int> who=find_actors(name);
		for(size_t n=0;n<who.size();n++){
			Actor& a=actors[who[n]];
			if(part[p]=='*'){
				paint(a.y-(a.zoom>1),a.x,what,NONE,0,a.flip?2:6);
				time=max(time,350);
			}
			else if(part[p]=='='){
				time=max(time,act(who[n],what));
				if(what=="消失")leaving.push_back(who[n]);
			}
			else{
				const string first=what.substr(0,3);
				const bool speed=first=="快" || first=="慢";
				Walk w={who[n],first=="快"?110:first=="慢"?420:210,now_time,what.substr(speed?3:0)};
				walks.push_back(w);
			}
		}
	}
	drew_map();
	walk_all(walks);
	play_part(time);
	for(size_t i=0;i<leaving.size();i++)actors[leaving[i]].hidden=true;
}

//畫面從黑色變亮,或是變成黑色
void fade_stage(bool dark){
	fade_from=dark?0:100;
	fade_to=dark?100:0;
	fade_start=now_time;
	fade_time=450;
	busy_until=max(busy_until,now_time+fade_time);
	play_part(fade_time);
}

//從頭到尾看一顆水晶
void play_memory(int c){
	stopped=false;
	for(int n=0;n<MEMORIES && !stopped;n++){
		if(strcmp(memories[n].crystal,crystals[c].name)!=0)continue;
		set_stage(n);
		hurry=false;
		talking=-1;
		acting=true;
		if(!pictures_ready && !say("旁白",string("(")+memories[n].when+")"))break;
		clear_moves();
		fade_from=fade_to=100;
		stage_card=true;
		drew_map();
		play_music(find_song(memories[n].song));
		play_part(1500);
		stage_card=false;
		drew_map();
		fade_stage(false);
		istringstream steps(memories[n].script);
		string step;
		while(!stopped && getline(steps,step,'/'))play_step(step);
		drew_map();
		fade_stage(true);
	}
	acting=false;
	clear_moves();
	keys.clear();
	play_music(now_song());
	drew_map();
}
