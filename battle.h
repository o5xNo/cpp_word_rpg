//戰鬥:攻擊、怪物的行動、招式、丟出來的東西、換地圖
bool blocked;   //這回合有沒有擋下或閃開攻擊
bool moved;     //這回合有沒有移動
bool steady;    //上回合沒有移動
bool need_save; //這回合結束後要自動存檔
bool won;       //剛剛打倒終焉之心
string next_scene; //這回合結束後要演哪一段劇情,好幾段用空白隔開

//現在該放哪一首歌,看醒著的王裡最強的那隻。小王睡著的時候還是地圖的歌
int now_song(){
	int type=0; //0不是王
	for(int k=0;k<MONSTERS;k++){
		Monster& a=monsters[k];
		if(a.hp>0 && a.awake && !is_elite(a.type) && monster_type[a.type].rank>monster_type[type].rank)type=a.type;
	}
	const int rank=monster_type[type].rank,region=maps[cur_map].region;
	if(hp<=0)return -1;
	if(rank==0)return has_thing(cur_map,'E')?TOWN_SONG:REGION_SONG+region;
	if(rank==SMALL)return SMALL_SONG+region;
	if(rank==MENTOR)return MENTOR_SONG;
	if(partner_of(type-1)==type)type--; //雙王共用第一隻的歌
	int n=BOSS_SONG;
	while(n<SONGS-1 && strcmp(songs[n].name,monster_type[type].name)!=0)n++;
	return n;
}

//第r區會出現的普通怪物
vector<int>& region_monsters(int r){
	static vector<int> list[REGIONS];
	if(list[r].empty()){
		istringstream text(regions[r].monsters);
		string name;
		while(text>>name)list[r].push_back(find_type(name));
	}
	return list[r];
}

//======== 得到東西 ========
int find_item(string name){
	for(int i=0;i<ITEMS;i++)if(name==items[i].name)return i;
	return -1;
}

void own_item(int i){
	owned[i]=true;
	int n=count(owned,owned+ITEMS,true);
	if(n>=30)unlock(19);
	if(n>=100)unlock(34);
}

//得到n個消耗品,超過能帶的數量就換成金幣
void add_stuff(string name,int n){
	int r=maps[cur_map].region;
	int* have=stuff_of(name);
	bool limit=have!=&gold && have!=&ore;
	int more=limit?max(*have+n-(have==&feather?FEATHER_MAX:carry_max()),0):0;
	*have+=n-more;
	message+="得到"+name+number(n)+(have==&gold?"枚 ":"個 ");
	if(more>0){
		int money=more*(have==&feather?100+r*100:3+r*5);
		gold+=money;
		message+="帶不下了,換成"+number(money)+"金幣 ";
	}
	if(gold>=10000)unlock(30);
}

//得到一件裝備、果實或消耗品,越後面的區域數量越多
void get_item(string name){
	int r=maps[cur_map].region;
	int i=find_item(name);
	play_sound("得到");
	if(i!=-1 && owned[i])name="大把金幣"; //新的一輪會再拿到一次
	else if(i!=-1){
		own_item(i);
		message+="得到"+string(kind_name[items[i].kind])+in_color("「"+name+"」",14)+"! ";
		return;
	}
	for(int k=0;k<SLOT_ITEMS;k++){
		if(name!=slot_item[k])continue;
		if(extra_slot[k]==slot_limit[k])name="大把金幣";
		else{
			extra_slot[k]++;
			message+="得到"+in_color(string("「")+slot_item[k]+"」",14)+"!"+slot_info[k]+"了! ";
			return;
		}
	}
	if(name=="力量果實"){
		bless[0]++;
		message+=in_color("吃下力量果實,攻擊+1! ",14);
	}
	else if(name=="生命果實"){
		bless[1]+=2+r;
		hp+=2+r;
		message+=in_color("吃下生命果實,HP上限+"+number(2+r)+"! ",14);
	}
	else if(name=="金幣" || name=="大把金幣")add_stuff("金幣",(30+r*r*25)*(name=="金幣"?1:3));
	else if(name!="")add_stuff(name,name=="礦石"?4+r:name=="復活羽毛"?1:2);
	update_stats();
}

//======== 角色的攻擊 ========
//把攻擊圖形換成地圖上真正打得到的格子,前方遇到擋得住的東西就停。
//裂開的牆打得破,火可以燒掉樹,土可以打碎岩石,這些格子也算打得到
vector<Cell> find_cells(string shape,int element){
	vector<Cell> cells;
	if(shape=="")return cells;
	int width=shape.find('/')+1;
	int p=shape.find('P');
	int side=(facing+1)%4;
	for(int c=0;c<width-1;c++){
		for(int r=shape.size()/width;r>=0;r--){ //由近到遠
			if(shape[r*width+c]!='1')continue;
			int i=p/width-r;
			int j=c-p%width;
			int y=py+move_y[facing]*i+move_y[side]*j;
			int x=px+move_x[facing]*i+move_x[side]*j;
			if(!inside(y,x))continue;
			int tile=map[y][x];
			Cell cell={y,x,max(abs(i),abs(j))};
			if(is_solid(tile)){
				bool border=y==0 || y==rows-1 || x==0 || x==cols-1;
				if(!border && (tile==CRACK || (tile==TREE && element==FIRE) || (tile==STONE && element==EARTH)))cells.push_back(cell);
				if(i>0)break;
				continue;
			}
			cells.push_back(cell);
		}
	}
	return cells;
}

int weapon_element(){
	return enchant_time>0?enchant:wearing(SEASONS)?season():items[equip[0]].element;
}

//無屬性的攻擊會跟著武器的屬性
int skill_element(Skill& s){
	return s.element==NONE?weapon_element():s.element;
}

//元素爆發會變成目標的弱點
int element_to(Skill& s,Monster& a){
	for(int e=1;e<7 && s.special==WEAK;e++)if(element_beats[e]==a.element)return e;
	return skill_element(s);
}

//2是打中弱點,0是同屬性只剩一半,1是普通
int match(int element,Monster& a){
	if(element==NONE)return 1;
	return element_beats[element]==a.element?2:element==a.element?0:1;
}

bool near_water(int y,int x){
	for(int d=0;d<4;d++)if(inside(y+move_y[d],x+move_x[d]) && map[y+move_y[d]][x+move_x[d]]==POND)return true;
	return false;
}

int damage_to(Skill& s,Monster& a){
	int element=element_to(s,a);
	int m=match(element,a);
	double damage=base_damage(&s-skills,&a);
	if(element!=NONE && a.curse[MARK+element]>0)damage*=(100+a.curse_power[MARK+element])/100.0;
	damage*=m==2?(wearing(HUNTER)?1.8:1.5):m==0 && !wearing(SEASONS)?0.5:1;
	if(wearing(FINISHER) && a.hp*10<a.max_hp*3)damage*=1.5;
	if(wearing(AMBUSH) && hidden>0)damage*=2;
	if(wearing(SLAYER) && is_boss(a.type))damage*=1.2;
	if(wearing(STEADY) && steady)damage*=1.25;
	if(wearing(PRISM) && element!=last_element)damage*=1.2;
	if(wearing(ELEMENTAL))damage*=element!=NONE?1.12:0.9;
	if(wearing(NEUTRAL) && element==NONE)damage*=1.15;
	if(element==THUNDER && near_water(a.y,a.x))damage*=1.3;
	return max(1,(int)(damage+0.5));
}

//可以按J互動的東西
bool can_use(int tile){
	return tile==CHEST || tile==SHOP || tile==SMITH || tile==ELDER || tile==TABLET || tile==PORTAL || tile==FOUNTAIN || tile==SIGN || tile==DOOR || tile==EVENT || tile==BOOK || tile==CRYSTAL
		|| (tile>=PERSON_TILE && tile<MONSTER_TILE);
}

//在(y,x)的飛行物或陷阱是第幾個,-1是沒有。丟到定點的在天上,打不到
int shot_at(int y,int x){
	for(int i=0;i<SHOTS;i++)if(shots[i].skill!=-1 && shots[i].y==y && shots[i].x==x && boss_skills[shots[i].skill].area!=LOB)return i;
	return -1;
}

//普通攻擊往任何一個方向打得到怪物或飛過來的東西嗎。正對著寶箱或人的時候,3格外的不算
bool can_hit(){
	int old=facing;
	int fy=py+move_y[facing];
	int fx=px+move_x[facing];
	int limit=inside(fy,fx) && can_use(map[fy][fx])?3:MAX;
	bool found=false;
	for(facing=0;facing<4;facing++){
		vector<Cell> cells=find_cells(shape_of(weapon()),NONE);
		for(size_t i=0;i<cells.size();i++){
			int s=shot_at(cells[i].y,cells[i].x);
			if(cells[i].distance<=limit && (map[cells[i].y][cells[i].x]>=MONSTER_TILE || (s!=-1 && boss_skills[shots[s].skill].area!=MINE)))found=true;
		}
	}
	facing=old;
	return found;
}

//攻擊鍵是哪個技能:J是普通攻擊,1到9和0是十格技能,-1是沒有
int key_skill(int key){
	if(key=='j')return weapon();
	return slots[weapon()][(key-'0'+9)%10];
}

void move_player_to(int y,int x){
	moved=true;
	walked+=abs(y-py)+abs(x-px);
	map[py][px]=0;
	py=y;
	px=x;
	map[py][px]=PLAYER;
}

//位移:一格一格移動,碰到東西就停。可以穿過障礙的會停在最遠的空地。slow是false就不畫出來
void dash(int step,bool pass,bool slow=true){
	int d=step>0?facing:(facing+2)%4;
	pass=pass || wearing(PHASE);
	int y=py;
	int x=px;
	if(slow && step!=0 && inside(py+move_y[d],px+move_x[d]) && (pass || map[py+move_y[d]][px+move_x[d]]==0))play_sound("位移");
	for(int i=0;i<abs(step);i++){
		y+=move_y[d];
		x+=move_x[d];
		if(y<1 || y>rows-2 || x<1 || x>cols-2)break;
		if(map[y][x]!=0){
			if(pass)continue;
			break;
		}
		int old_y=py,old_x=px;
		move_player_to(y,x);
		if(!slow)continue;
		int cells=abs(y-old_y)+abs(x-old_x); //穿過東西的時候一次好幾格
		add_ghost(old_y,old_x,jobs[job].name,260,0x9fd8ff,60).alpha=50;
		slide(PLAYER_ID,(old_x-x)*16,(old_y-y)*16,30*cells);
		drew_map();
		play_for(30*cells);
	}
}

//瞄準:方向鍵換方向,再按一次同樣的鍵才發動,按別的攻擊鍵就換成那一招,其他鍵取消。回傳要用的技能,-1是不攻擊
int aim(int key){
	while(true){
		int s=key_skill(key);
		message=s==-1?"這一格還沒有放技能,按C設定":cannot_use(s);
		if(message!=""){
			play_sound("不行");
			return -1;
		}
		Skill& a=skills[s];
		const int step=skill_step(s);
		int y=py,x=px,old_walked=walked;
		bool old=moved;
		vector<Cell> cells=find_cells(shape_of(s),skill_element(a));
		dash(step,a.special==PASS,false);
		Cell stop={py,px,0};
		const int new_walked=step>0?walked:old_walked;
		if(step>0)cells=find_cells(shape_of(s),skill_element(a)); //先往前再攻擊的,範圍從停下來的地方算
		move_player_to(y,x);
		moved=old;
		walked=new_walked; //預測的傷害要算這次的移動,也從停下來的地方算
		string preview;
		for(size_t i=0;i<cells.size();i++){
			int tile=map[cells[i].y][cells[i].x];
			if(tile<MONSTER_TILE || a.damage==0 || !in_sight(cells[i].y,cells[i].x))continue;
			Monster& b=monsters[tile-MONSTER_TILE];
			int m=match(element_to(a,b),b);
			if(step>0)py=stop.y,px=stop.x;
			const int damage=damage_to(a,b);
			py=y,px=x;
			preview+=string(monster_type[b.type].name)+" "+number(b.hp)+"-"+number(damage)+(m==2?"弱點!":m==0?"沒什麼效":"")+"  ";
		}
		walked=old_walked;
		message=string(a.name)+":"+(string(a.shape)=="" && a.step==0?a.info:"方向鍵選方向")+",再按一次"+(key=='j'?"J":string(1,(char)key))+"發動,其他鍵取消";
		if(a.step!=0)message+=stop.y==y && stop.x==x?",前面擋住了,走不過去":in_color(",藍色的腳印是會停下來的地方",11);
		for(size_t i=0;i<cells.size();i++)add_mark(cells[i].y,cells[i].x,"瞄準格",112);
		if(a.step!=0 || stop.y!=y || stop.x!=x){ //位移技能:畫出經過的格子和落點
			for(int i=y,j=x;i!=stop.y || j!=stop.x;i+=(stop.y>i)-(stop.y<i),j+=(stop.x>j)-(stop.x<j))add_mark(i,j,"腳印",48);
			add_mark(stop.y,stop.x,"落點",176);
		}
		else if(cells.empty())add_mark(y,x,"瞄準格",112);
		drew_map(preview);
		play_sound("瞄準");
		int next=read_key();
		int d=key_direction(next);
		message="";
		if(next==key || (next>=KEY_MAP && (d==facing || d==-1)))return s; //用滑鼠點已經瞄準的方向也會發動
		else if(d!=-1)facing=d;
		else if(next=='j' || (next>='0' && next<='9'))key=next;
		else return -1;
	}
}

void hurt_player(string name,int damage,int k,int element,int trait,int least=0);
int least_pain(int type,int percent);
int strike(Monster& a,int percent);
void hit_monster(int k,int damage,int power=0);
void show_strike(int k,string icon);

//======== 怪物出現和消失 ========
void end_cast(int k){
	monsters[k].skill=-1;
	monsters[k].time=0;
	memset(danger[k],0,sizeof(danger[k]));
}

//第k隻怪物召喚出來的東西還剩幾個,type是-1就全部都算
int count_called(int k,int type=-1){
	int n=0;
	for(int i=SUMMON;i<MONSTERS;i++)if(monsters[i].hp>0 && monsters[i].owner==k && (type==-1 || monsters[i].type==type))n++;
	return n;
}

//把第k隻怪物召喚的東西拿掉,不會有任何效果
void remove_called(int k){
	for(int i=SUMMON;i<MONSTERS;i++){
		if(monsters[i].hp<=0 || monsters[i].owner!=k)continue;
		monsters[i].hp=0;
		end_cast(i);
		map[monsters[i].y][monsters[i].x]=0;
	}
}

//第r區普通怪物(rank是0)或某一種王的平均血量或傷害,新的一輪用它把每一區都變得跟最後面一樣強
int region_power(int r,bool damage,int rank=0){
	int total=0;
	vector<int> list;
	if(rank==0)list=region_monsters(r);
	else for(int i=BOSSES;i<MENTORS;i++)if(monster_type[i].rank==rank && monster_type[i].home[0]!=0 && maps[find_map(monster_type[i].home)].region==r)list.push_back(i);
	for(size_t i=0;i<list.size();i++)total+=damage?monster_type[list[i]].damage:monster_type[list[i]].hp;
	return max(total/max((int)list.size(),1),1);
}

//普通怪物和王的強度是表格的幾倍:難度、打倒的王、第幾輪
const double more_power[2][3]={{0.76,0.95,1.14},{0.665,0.95,1.14}}; //簡單、普通、困難的HP和傷害
const double round_power[2]={1.8,0.8}; //第二輪再強幾倍:普通怪物和前面幾區的王、魔王城的王
//第一輪的終極王、之後的終極王、終焉王對每個職業的HP是幾倍,順序和jobs一樣,讓每個職業都差不多難。容錯率低的職業不能加太多
const double class_life[3][JOBS]={{1,1.2,0.75,1.2,1.15,1,1,0.9},{1,1.2,1,1,1,1,1,0.85},{0.85,0.95,1.05,1.1,1.3,0.88,1.2,0.75}};
const double MORE_ROUND=0.1; //第三輪開始每一輪只再多0.1倍,因為角色不會再升級了
//裝備、能力和地圖變多以後角色比較強,大王、終極王、終焉王、導師的HP和傷害要再乘幾倍
const double tougher[2][4]={{1.12,1.14,1.09,1.06},{1.11,1.06,1.03,1.06}};
double power(bool damage,int rank){
	double n=more_power[damage][hard]*(100+harder())/100;
	if(rank>=BIG)n*=tougher[damage][rank-BIG];
	int r=maps[cur_map].region;
	bool castle=r==REGIONS-1 && rank>0; //魔王城的王跟別區不一樣,前面幾區的王跟倒數第二區比
	int last=rank==0 || castle?REGIONS-1:REGIONS-2;
	int than=min(rank,BIG); //終極王也跟大王比,才會跟第一輪一樣比那一區的大王強
	if(round_no>0)n*=region_power(last,damage,than)*(1+round_power[castle]+(round_no-1)*MORE_ROUND)/region_power(r,damage,than);
	return n;
}

void spawn(int k,int type,int y,int x,int owner=-1){
	Monster_type& t=monster_type[type];
	Monster a={type,y,x};
	double max_hp=t.hp;
	double damage=t.damage;
	if(type==MIMIC){ //寶箱怪比那一區的怪物強一點
		max_hp=region_power(maps[cur_map].region,false)*1.5;
		damage=region_power(maps[cur_map].region,true);
	}
	if(type>=SOLDIERS && t.rank==0){
		max_hp*=region_power(maps[cur_map].region,false)/100.0;
		damage*=region_power(maps[cur_map].region,true)/100.0;
	}
	if(owner!=-1 && is_called(type)){ //召喚出來的是王的百分之幾
		max_hp=monsters[owner].max_hp*t.hp/100.0;
		damage=monsters[owner].damage*t.damage/100.0;
	}
	else if(t.rank==MENTOR){ //導師會看你的實力出手,什麼時候來都不會太輕鬆
		int stage=mentor_stage[type-MENTORS];
		double pain=::max_hp*mentor_pain[stage]/100.0,strong=trial_now().strong/100.0;
		max_hp=max(mentor_hp[stage],attack_power*mentor_life[job][stage])*more_power[0][hard]*tougher[0][MENTOR-BIG]*strong;
		damage=max(1.0*mentor_damage[stage],(pain+sqrt(pain*pain+4*pain*defense))/2)*more_power[1][hard]*tougher[1][MENTOR-BIG]*strong;
	}
	else{
		if(is_elite(type)){ //跟這一區的小王比。傷害都用平均的,第一區的數字太小,放大以後會差很多
			const int to=min(maps[cur_map].region,REGIONS-2);
			max_hp*=ELITE_POWER/100.0*region_power(to,false,SMALL)/(type>=GENERALS?100:region_power(maps[find_map(t.home)].region,false,SMALL));
			damage=ELITE_POWER/100.0*region_power(to,true,SMALL);
		}
		max_hp*=power(false,t.rank);
		damage*=power(true,t.rank);
		if(t.rank==SMALL && is_arena(cur_map))max_hp/=3; //來幫忙的小王
		if(t.rank==FINAL || t.rank==ULTIMATE)max_hp*=class_life[t.rank==FINAL?2:round_no>0][job];
	}
	a.hp=a.max_hp=max((int)(max_hp+0.5),1);
	a.damage=damage>0?max((int)(damage+0.5),1):0;
	a.owner=owner;
	a.skill=-1;
	a.rest=t.rank>0?2:owner==-1 && maps[cur_map].region>0?rand()%2:2+rand()%4; //小怪一看到你就出招,不然還沒出招就倒下了。第一區的比較慢
	a.element=t.element;
	a.awake=t.rank!=SMALL || is_elite(type);
	monsters[k]=a;
	movers[k]=Mover();
	memset(danger[k],0,sizeof(danger[k]));
	map[y][x]=MONSTER_TILE+k;
}

//怪物走得過去的空格,出口的邊界不行
bool is_free(int y,int x){
	return y>0 && y<rows-1 && x>0 && x<cols-1 && map[y][x]==0;
}

//離(y,x)最近的空格,放東西用
void nearest_free(int& y,int& x){
	int best=9999;
	int ty=y,tx=x;
	for(int i=1;i<rows-1;i++){
		for(int j=1;j<cols-1;j++){
			if(map[i][j]!=0 || abs(i-ty)+abs(j-tx)>=best)continue;
			best=abs(i-ty)+abs(j-tx);
			y=i;
			x=j;
		}
	}
}

//普通怪物的空位,沒有就回傳-1
int free_monster(){
	for(int k=1;k<SUMMON;k++)if(monsters[k].hp<=0)return k;
	return -1;
}

void move_monster(int k,int y,int x){
	Monster& a=monsters[k];
	slide(k,(a.x-x)*16,(a.y-y)*16,step_time(),2);
	map[a.y][a.x]=0;
	a.y=y;
	a.x=x;
	map[y][x]=MONSTER_TILE+k;
}

//恢復最大HP的百分之幾,不到1點的部分變成機率
void heal(int percent){
	add_hp((max_hp*percent*heal_rate()/100+rand()%100)/100);
}

//小王被吵醒了
void wake(int k){
	Monster& a=monsters[k];
	if(a.awake)return;
	a.awake=true;
	a.rest=1;
	unhurt=true;
	hurt+=string(rank_name[monster_type[a.type].rank])+in_color(monster_type[a.type].name,rank_color[monster_type[a.type].rank])+"醒了! ";
	add_words(a.y,a.x,"!",12,24);
	play_music(now_song(),"強敵");
}

void mark_blasts(int k);

//打倒第一次見到的王:開門、寶珠、禮物。第k隻是最後倒下的那一隻
void beat_boss(int k){
	int type=boss_at(cur_map);
	Monster_type& t=monster_type[type];
	int r=maps[cur_map].region;
	for(int i=type;i!=-1;i=max(partner_of(i),next_form(i)))beaten[i]=true;
	need_save=true;
	if(t.rank==SMALL){
		if(all_bosses(SMALL)>=30)unlock(11);
		get_item(t.gift);
		for(int m=0;m<MAPS;m++){ //剛好是這一隻讓門打開的
			int b=boss_at(m);
			if(b==-1 || maps[m].region!=r || monster_type[b].rank>=ULTIMATE || door_left(m)>0)continue;
			beaten[type]=false;
			bool shut=door_left(m)>0;
			beaten[type]=true;
			if(shut)message+=in_color("有一扇門打開了!就在"+string(monster_type[b].place)+" ",12);
		}
		return;
	}
	for(int i=0;i<SUMMON;i++){ //來幫忙的小王會逃走
		if(monsters[i].hp<=0 || i==k)continue;
		monsters[i].hp=0;
		end_cast(i);
		map[monsters[i].y][monsters[i].x]=0;
		message+=string(monster_type[monsters[i].type].name)+"逃走了 ";
	}
	for(int i=0;i<rows*cols;i++)if(map[i/cols][i%cols]==METEOR)map[i/cols][i%cols]=0; //隕石可能擋住出口
	if(unhurt)unlock(12);
	get_item(t.gift);
	if(t.rank==BIG){
		if(all_bosses(BIG)==all_bosses(BIG,true))unlock(32);
		if(round_no==0)message+=in_color("難度上升了"+number(HARDER_BIG)+"%! ",12);
		if(r==REGIONS-1){
			message+=in_color("最後一扇門打開了,終焉王就在裡面! ",13);
			next_scene=t.name;
			set_scenery(); //倒下以後還留在地上
		}
		else if(count_bosses(r,BIG)==count_bosses(r,BIG,true))message+=in_color("四隻大王都倒下了,終極王的門打開了! ",13);
		return;
	}
	unlock(3+r);
	get_item(regions[r].god);
	next_scene=t.rank==FINAL?"結局":t.name;
	if(t.rank==FINAL){
		won=true;
		if(deaths==0)unlock(13);
		if(hard==2)unlock(14);
		return;
	}
	message+=in_color(string(element_name[t.element])+"之寶珠碎了! ",14);
	if(orbs()==ELITE_FROM || orbs()==regions[REGIONS-1].need)next_scene+=" "+number(orbs())+"顆寶珠"; //王城發現了、魔王醒了
	if(round_no>0)return; //第二輪開始難度是固定的
	message+=in_color("難度上升了"+number(HARDER_ULTIMATE)+"%! ",12);
	if(orbs()%HELPERS==0)message+=in_color("小王們開始去幫忙其他的王了! ",12);
	if(orbs()==ELITE_FROM)message+=in_color("路上會有王城的士兵和將軍,打倒過的小王也變成菁英怪回來了! ",14);
	if(orbs()==regions[REGIONS-1].need)message+=in_color("結界全部消失了,路上的士兵和將軍也不見了! ",14);
}

//打倒牠的經驗值,金幣也跟著它算。普通怪物是牠血量的五分之四,王是那一區普通怪物平均血量的幾倍
int worth(int type){
	const int times[6]={1,6,12,20,25,0};
	int r=maps[cur_map].region;
	int home_power=region_power(r,false);
	int n=type==MIMIC?home_power*3:is_elite(type)?home_power*ELITE_WORTH:monster_type[type].rank==0?max(monster_type[type].hp*(type>=SOLDIERS?home_power:100)/125,1):home_power*times[monster_type[type].rank];
	return round_no>0?n*region_power(REGIONS-1,false)/home_power:n;
}

//控制技能:讓怪物幾回合不能動。終極王以上只有一半時間,王被控制完會免疫3倍的回合,不會一直被控制
void control(int k,int time){
	Monster& a=monsters[k];
	int rank=monster_type[a.type].rank;
	time+=wearing(BIND);
	if(a.immune==0)did(NEED_STUNS);
	if(rank>=ULTIMATE)time=(time+1)/2;
	if(a.immune>0)message+=string(monster_type[a.type].name)+"免疫控制 ";
	else if(rank==0)a.frozen=max(a.frozen,time);
	else if(a.frozen==0){
		a.frozen=time;
		a.immune=time*IMMUNE; //能動了才開始減少
	}
}

//王暈倒了,可以趁機攻擊
void faint(int k,int time){
	monsters[k].frozen=time;
	add_words(monsters[k].y,monsters[k].x,"暈倒了",14,13);
}

//王換階段的轉場:光被吸進去,音效"變身"每打一聲鼓,舊的和新的樣子就換一次,越換越快。放完的那一刻炸開,新的歌剛好開始
const int APPEAR=1700; //千分之幾秒後炸開,要和"變身"一樣長
void change_form(int k,string old){
	const Monster now=monsters[k];
	const string name=monster_type[now.type].name;
	const int song=now_song();
	monsters[k].hp=0; //炸開以前先藏起來
	map[now.y][now.x]=0;
	drew_map();
	for(int y=23;y<SCREEN_ROWS-1;y++)put_text(y,0,string(SCREEN_COLS,' '),7);
	put_text(25,1,old+"還沒有倒下......",14);
	const vector<Art> field=drawings;
	const bool seen=on_screen(now.y,now.x);
	const int ball=find_picture(ball_name[now.element]),big=find_picture(name);
	DWORD start=0;
	bool appeared=false;
	const int from=now_time;
	for(int time=0;time<APPEAR+600;time+=30){
		if(time>0 && (int)(GetTickCount()-start)>time+30)continue; //畫得太慢就少畫幾格,才跟得上聲音
		now_time=from+time;
		const int after=time-APPEAR;
		int change=0; //換過幾次樣子
		for(int i=0;i<BLIPS;i++)change+=strcmp(blips[i].name,"變身")==0 && blips[i].voice==TAIKO && blips[i].start*1000<=time;
		drawings=field;
		if(after<360)add_fill(0,16,VIEW*16,VIEW*16,after<0?0x05060c:0xffffff,after<0?min(time/8,60):90-after/4);
		if(seen){
			const int x=cell_x(now.x)+8,y=cell_y(now.y)+4; //王的中間
			for(int i=0;i<16;i++){
				const double way=i*PI/8+i%3*0.1;
				const double distance=after<0?110-(time/5+i*41)%110:15+after*0.35;
				const int ball_x=x-8+(int)(cos(way)*distance),ball_y=y-8+(int)(sin(way)*distance);
				if(ball_x<0 || ball_x>VIEW*16-16 || ball_y<16 || ball_y>VIEW*16)continue;
				add_picture(ball,ball_x,ball_y).alpha=after<0?100-(int)distance*3/4:max(100-after/6,0);
			}
			for(int zoom=5;zoom>1 && after>=0;zoom--){ //炸開的時候影子往外散
				const int alpha=45-abs(after-(zoom-2)*90)/3;
				if(alpha<=0)continue;
				Art& ghost=add_picture(big,x-pictures[big].w*zoom/2,y-pictures[big].h*zoom/2);
				ghost.zoom=zoom;
				ghost.alpha=alpha;
				ghost.mix=100;
				ghost.color=text_color[element_color[now.element]];
			}
			Art& body=put_cell(now.y,now.x,after<0 && change%2==0?old:name,monster_type[now.type].icon,15);
			body.color=0xffffff;
			body.mix=after<0?90:max(90-after/4,0);
			if(after<0)body.x+=time/30%2*2-1; //一直發抖
		}
		if(after>=0 && !appeared){
			appeared=true;
			play_sound("現身");
			put_text(25,1,fill_line(name+"出現了!",40),12);
		}
		show();
		if(time==0){
			start=GetTickCount();
			play_music(song,"變身"); //算歌的時候畫面停一下,剛好像打中要害
		}
		else wait_time(start+time-GetTickCount());
	}
	monsters[k]=now;
	map[now.y][now.x]=MONSTER_TILE+k;
	drew_map();
	keys.clear(); //這段時間按的鍵不算
}

//怪物倒下
void kill_monster(int k){
	Monster a=monsters[k];
	Monster_type& t=monster_type[a.type];
	end_cast(k);
	monsters[k].hp=0;
	map[a.y][a.x]=0;
	play_sound("打倒");
	if(t.trait==FAKE)paint(a.y,a.x,"煙");
	else if(next_form(a.type)==-1 && pictures_ready){ //閃一下白光,一點一點消失
		const double x=a.x*16+8,y=a.y*16+4;
		Effect& e=add_ghost(a.y,a.x,t.name,t.rank>0?900:420,0xffffff,70);
		e.melt=true;
		e.to_zoom=t.rank>0?1.4:1.15;
		add_sparks(find_picture(t.name),x,y,t.rank>0?40:12,t.rank>0?60:24,8);
		if(t.rank>0){
			for(int i=0;i<3;i++)add_circle(x,y,8,50+i*22,element_light(a.element),420,i*130);
			shake(4,500);
		}
	}
	if(t.trait==FAKE)message+="打中分身了,它消失了 ";
	else message+=string("打倒")+t.name+" ";
	if(is_called(a.type)){ //王召喚出來的東西沒有經驗和金幣
		Monster& o=monsters[a.owner];
		if(o.hp<=0)return;
		int s=o.skill;
		if(t.trait==BALL){
			message+="雷球飛回去打中牠! ";
			unlock(27);
			hit_monster(a.owner,max(1,o.max_hp/25));
		}
		if(o.hp<=0 || o.skill!=s || s==-1 || t.name!=string(boss_skills[s].call))return;
		mark_blasts(a.owner);
		if(count_called(a.owner,a.type)>0)return;
		message+=string("阻止了")+boss_skills[s].name+"! ";
		play_sound("打斷");
		if(t.trait==SHIELD){
			faint(a.owner,5);
			message+=string(monster_type[o.type].name)+"暈倒了,快攻擊! ";
		}
		end_cast(a.owner);
		return;
	}
	if(t.rank==MENTOR){ //這回合結束後才會離開試煉場
		remove_called(k);
		return;
	}
	kills++;
	elites+=is_elite(a.type);
	for(int i=0;i<SKILLS && wearing(HARVEST);i++)waiting[i]=max(waiting[i]-3,0);
	rush=6; //這回合結束會先減1
	if(wearing(BURST)){
		paint(a.y,a.x,"爆",FIRE);
		for(int i=0;i<MONSTERS;i++)if(monsters[i].hp>0 && max(abs(monsters[i].y-a.y),abs(monsters[i].x-a.x))==1)hit_monster(i,max(1,attack_power));
	}
	unlock(0);
	if(kills>=100)unlock(1);
	if(kills>=400)unlock(2);
	int value=worth(a.type);
	gold+=(1+value/5+rand()%(value/5+1))*(wearing(LUCKY)?2:1);
	if(wearing(DRAIN))cure(max_hp/20);
	if(((quest_kind==1 && a.type==quest_type) || (quest_kind==2 && t.rank==SMALL && a.type==quest_type)) && quest_left>0)quest_left--;
	for(int i=0;i<TASKS;i++)task_count[i]+=tasks[i].kind==HUNT && task_state[i]==1 && string(tasks[i].what)==t.name;
	const bool common=t.rank==0 || is_elite(a.type); //地圖上會自己回來的
	if(common && rand()%100<(wearing(FINDER)?30:12))add_stuff(rand()%3==0?"魔力水":"藥水",1);
	if(common && wearing(SCRAP) && rand()%5==0)add_stuff("礦石",1+maps[cur_map].region/2);
	if(a.type==MIMIC){
		for(int c=0;c<CHESTS;c++)if(chest_map(c)==cur_map && chests[c].kind==1 && opened[c])get_item(chests[c].item);
	}
	else if(common && monsters_left[cur_map]>0)monsters_left[cur_map]--;
	if(t.trait==SPLIT){
		for(int d=0,n=0;d<4 && n<2;d++){
			int y=a.y+move_y[d];
			int x=a.x+move_x[d];
			int free=free_monster();
			if(free==-1 || !is_free(y,x))continue;
			spawn(free,find_type("史萊姆"),y,x);
			slide(free,(a.x-x)*16,(a.y-y)*16,200,14);
			monsters_left[cur_map]++;
			n++;
		}
		message+="分裂了! ";
	}
	if(t.rank>0){
		remove_called(k);
		for(int i=0;i<SHOTS;i++)if(shots[i].skill!=-1 && shots[i].type==a.type)shots[i].skill=-1;
		for(int i=0;i<BLASTS;i++)blasts[i].skill=-1;
		gain_exp(value);
		int form=next_form(a.type);
		if(form!=-1){ //下一個階段
			spawn(k,form,a.y,a.x);
			change_form(k,t.name);
			message+=in_color(string(monster_type[form].name)+"出現了!還沒有結束! ",12);
			next_scene=monster_type[form].name;
			if(t.rank==FINAL){ //身體裡寶珠的光只會治好傷,用掉的資源不會回來
				hp=max_hp;
				memset(status,0,sizeof(status));
			}
			return;
		}
		bool friends=false; //雙王的另一隻還在
		for(int i=0;i<SUMMON;i++){
			if(monsters[i].hp<=0 || (partner_of(monsters[i].type)!=a.type && partner_of(a.type)!=monsters[i].type))continue;
			friends=true;
			hurt+=string(monster_type[monsters[i].type].name)+"看到同伴倒下,生氣了! ";
		}
		play_music(t.rank==FINAL?END_SONG:now_song(),t.rank>=ULTIMATE?"大勝利":"勝利");
		int home_boss=boss_at(cur_map);
		if(friends || home_boss==-1 || beaten[home_boss])return;
		for(int i=home_boss;i!=-1;i=max(partner_of(i),next_form(i)))if(i==a.type){ //來幫忙的小王不算
			beat_boss(k);
			return;
		}
		return;
	}
	gain_exp(value);
}

//打中第k隻怪物,王在放某些招式時會有不同的反應。power是畫面上打得多重:0是燃燒那些 1是攻擊 2是暴擊
void hit_monster(int k,int damage,int power){
	Monster& a=monsters[k];
	string name=monster_type[a.type].name;
	if(monster_type[a.type].trait==FAKE){
		kill_monster(k);
		return;
	}
	wake(k);
	int after=a.skill==-1?0:boss_skills[a.skill].after;
	if(is_shielded(k)){
		add_words(a.y,a.x,"打不動",8,12);
		message+=name+"被保護著,打不動! ";
		play_sound("打不動");
		return;
	}
	if(after==DIVE){
		add_words(a.y,a.x,"打不到",8,12);
		message+="現在打不到"+name+"! ";
		play_sound("打不動");
		return;
	}
	if(after==COUNTER){
		add_words(a.y,a.x,"反擊!",12,14);
		show_strike(k,monster_icon(a));
		hurt_player(name+"的反擊",strike(a,boss_skills[a.skill].damage),-1,a.element,0,least_pain(a.type,boss_skills[a.skill].damage));
		return;
	}
	if(a.skill!=-1 && string(boss_skills[a.skill].call)=="分身"){
		remove_called(k);
		end_cast(k);
		faint(k,5);
		message+="這個才是真的!"+name+"暈倒了,快攻擊! ";
		play_sound("打斷");
	}
	if(after==BREAK && (a.left-=damage)<=0){
		message+=string("打斷了")+boss_skills[a.skill].name+"!"+name+"暈倒了! ";
		play_sound("打斷");
		end_cast(k);
		faint(k,5);
	}
	bool angry=is_angry(a);
	a.hp-=damage;
	const double far_away=max(sqrt((double)(a.y-py)*(a.y-py)+(a.x-px)*(a.x-px)),1.0);
	take_hit(k,(a.x-px)*power*4/far_away,(a.y-py)*power*4/far_away,power==0?0xff8a3a:0xffffff);
	add_words(a.y,a.x,number(damage),power==2?14:power==1?15:6,power==2?21:15);
	if(power>0)add_sparks(find_picture(name),a.x*16+8,a.y*16+6,power*5,24,8);
	if(power==2)shake(3,200);
	if(a.hp<=0){
		kill_monster(k);
		return;
	}
	message+=name+"-"+number(damage)+" ";
	if(!angry && is_angry(a)){
		message+=in_color(name+"狂暴了! ",12);
		add_words(a.y,a.x,"狂暴!",12,15);
		add_circle(a.x*16+8,a.y*16+8,6,60,0xff4040,420);
		shake(3,350);
	}
	play_sound("打中");
}

//攻擊的動畫:揮武器,打得到遠方的先丟東西過去,然後一格一格放出特效。放完剛好打中
void show_attack(int s,vector<Cell>& cells,int element){
	int nearest=99,farthest=0;
	double y=0,x=0;
	for(size_t i=0;i<cells.size();i++){
		nearest=min(nearest,cells[i].distance);
		farthest=max(farthest,cells[i].distance);
		y+=cells[i].y/(double)cells.size();
		x+=cells[i].x/(double)cells.size();
	}
	int start=READY,last=0;
	swing_weapon(min(farthest,4),element);
	if(s>=WEAPONS)add_circle(px*16+8,py*16+8,4,26,element_light(element),260);
	const bool thrown=nearest>1 && !cells.empty();
	if(thrown)start=throw_ball(py,px,y,x,element,READY+35);
	else y=py,x=px;
	for(size_t i=0;i<cells.size();i++){ //從角色或是東西掉下來的地方往外散開
		const double dy=cells[i].y-y,dx=cells[i].x-x;
		const double way=max(fabs(dy),fabs(dx))<0.5?facing*2:atan2(dx,-dy)*4/PI;
		int wait=(int)min(max(fabs(dy),fabs(dx))*25,200.0);
		if(!thrown)wait+=weapon()==FIST?i%3*45:swing_time(way)-25;
		paint(cells[i].y,cells[i].x,skills[s].icon,element,start+wait,way);
		last=max(last,wait);
	}
	hold_effect(pictures_ready?start+last+60:130);
}

const char* hit_sound[WEAPONS]={"砍中","刺中","砍中","重擊","刺中","砍中","砍中","","重擊"}; //每種武器打中的聲音,法杖是屬性的聲音
//攻擊範圍內的東西,有打中怪物才回傳true。飛過來的東西和陷阱也可以打掉。傷害是平常的百分之percent
bool attack(int s,int percent=100){
	Skill& a=skills[s];
	Rule& r=rule_of(s);
	bool more=skill_level[s]>=3; //強化到+3會多一種效果
	int element=skill_element(a);
	vector<Cell> cells=find_cells(shape_of(s),element);
	play_sound(s<WEAPONS?weapon_name[s]:effect_sound(a.icon));
	if(s>=WEAPONS && element!=NONE)play_sound(element_name[element]);
	show_attack(s,cells,element);
	int times=s<WEAPONS && wearing(TWICE) && rand()%4==0?2:1;
	const int normal=wearing(DEADLY)?90:100,critical=wearing(DEADLY)?250:200; //沒有暴擊和暴擊的傷害
	int new_element=last_element;
	const bool sure=a.damage>0 && wearing(RHYTHM) && ++beats%5==0; //每第5次一定暴擊
	bool critical_hit=false;
	if(wearing(GAMBLE))percent=percent*(60+rand()%91)/100;
	if(times==2){
		message+="連擊! ";
		add_words(py,px,"連擊!",14,13);
	}
	vector<int> targets;
	int broken=0;
	for(size_t i=0;i<cells.size();i++){
		int& tile=map[cells[i].y][cells[i].x];
		for(int n=shot_at(cells[i].y,cells[i].x);n!=-1;n=shot_at(cells[i].y,cells[i].x)){
			shots[n].skill=-1;
			broken++;
		}
		if(tile==CRACK)message+="牆被打破了! ";
		if(tile<MONSTER_TILE && is_solid(tile)){ //碎片跟原來的東西一樣顏色
			add_sparks(find_picture(tile_picture(tile)),cells[i].x*16+8,cells[i].y*16+8,14,28,14);
			shake(2,160);
		}
		if(tile>=MONSTER_TILE)targets.push_back(tile-MONSTER_TILE);
		else if(is_solid(tile)){ //find_cells只會給打得破的東西
			tile=0;
			play_sound("打破");
		}
	}
	if(broken>0){
		message+="打掉了"+number(broken)+"個飛過來的東西! ";
		play_sound("打破");
		if((shots_hit+=broken)>=10)unlock(37);
		if(wearing(CATCHER))heal(4);
	}
	if(s<WEAPONS && !targets.empty())play_sound(*hit_sound[s]==0?element_name[element]:hit_sound[s]);
	for(size_t i=0;i<targets.size();i++){
		int k=targets[i];
		Monster& b=monsters[k];
		if(b.hp<=0)continue; //同一招裡已經消失了
		int type=b.type;
		int e=element_to(a,b);
		bool lucky=false;
		if(a.damage>0){
			used_element[e]=true;
			if(match(e,b)==2 && ++weak_hits>=50)unlock(26);
			lucky=sure || rand()%100<crit+buff(SHARP)+(more && a.element==NONE?25:0)+(wearing(STACK_CRIT)?unlucky*10:0);
			if(lucky){
				critical_hit=true;
				did(NEED_CRITS);
				message+="暴擊! ";
				play_sound("暴擊");
			}
			int before=b.hp;
			int damage=max(1,damage_to(a,b)*(lucky?critical:normal)/100*times*percent/100);
			new_element=e;
			b.curse[WOUND]=0; //重傷和屬性的印記用過一次就消失
			if(e!=NONE)b.curse[MARK+e]=0;
			const int m=match(e,b),y=b.y,x=b.x;
			hit_monster(k,damage,lucky?2:1);
			if(m!=1)add_words(y,x,m==2?"弱點!":"抵抗",m==2?14:8,12);
			if(lucky)add_words(y,x,"暴擊!",12,14);
			if(wearing(LIGHTNING) && b.hp>0 && b.type==type && b.hp<before && rand()%4==0){
				message+="落雷! ";
				play_sound(element_name[THUNDER]);
				paint(b.y,b.x,"雷",NONE,80);
				hit_monster(k,max(1,attack_power*3/5));
			}
			for(int n=0;n<MONSTERS && wearing(SPLASH);n++){ //旁邊的也會被波及
				if(monsters[n].hp<=0 || max(abs(monsters[n].y-y),abs(monsters[n].x-x))!=1 || count(targets.begin(),targets.end(),n)>0)continue;
				paint(monsters[n].y,monsters[n].x,"爆",NONE,60);
				hit_monster(n,max(1,damage/2));
			}
		}
		if(b.hp<=0 || b.type!=type)continue; //倒下或變成下一個階段了
		bool boss=is_boss(b.type);
		int freeze=max(a.freeze+(more && (a.element==WATER || a.element==THUNDER)),s<WEAPONS && wearing(ICY) && rand()%10<3?2:0);
		if(freeze>0)control(k,freeze);
		if(r.curse!=0){
			b.curse[r.curse]=r.curse_time+(skill_level[s]==SKILL_MAX && a.damage==0)+1; //怪物行動時會先減1
			b.curse_power[r.curse]=r.curse_power;
			message+=string(monster_type[b.type].name)+curse_name[r.curse]+"了 ";
		}
		if(a.special==SCORCH || wearing(BURNING) || (s<WEAPONS && wearing(VENOM)) || (more && (a.element==FIRE || a.element==EARTH)) || (wearing(KINDLE) && rand()%10<3) || (wearing(SPREAD) && rand()%10<3) || (lucky && wearing(BLEED)))b.burn=4;
		for(int n=0;n<MONSTERS && b.burn>0 && wearing(SPREAD);n++)if(monsters[n].hp>0 && max(abs(monsters[n].y-b.y),abs(monsters[n].x-b.x))==1)monsters[n].burn=4;
		if((a.special==HOOK || (s<WEAPONS && wearing(HOOKING))) && !boss){
			while(map[b.y-move_y[facing]][b.x-move_x[facing]]==0)move_monster(k,b.y-move_y[facing],b.x-move_x[facing]);
		}
		const int push=a.special==KNOCK?3:s<WEAPONS && wearing(PUSH) && rand()%10<3?2:0;
		for(int n=0;n<push && !boss;n++){
			if(is_free(b.y+move_y[facing],b.x+move_x[facing]))move_monster(k,b.y+move_y[facing],b.x+move_x[facing]);
			else control(k,push==3?2:1);
		}
	}
	last_element=new_element;
	if(!targets.empty() || broken>0)play_hit(130);
	if(targets.empty())return false;
	int held=items[equip[0]].weapon;
	used_weapon[held]=true;
	if(count(used_weapon,used_weapon+FIST,true)==FIST)unlock(23);
	if(count(used_element,used_element+7,true)==7)unlock(25);
	add_energy(jobs[job].hit+more_rage()+(wearing(SPIRIT)?5:0)+(job==EXPERT && held!=last_weapon?10:0));
	last_weapon=held;
	if(wearing(AMBUSH))hidden=0;
	if(wearing(LEECH))heal(2);
	if(wearing(CRIT_HEAL) && critical_hit)heal(2);
	if(wearing(CRIT_ENERGY) && critical_hit)add_energy(10);
	if(a.damage>0)unlucky=critical_hit?0:unlucky+1;
	for(int i=0;i<SKILLS && critical_hit && wearing(CRIT_QUICK);i++)if(waiting[i]>0)waiting[i]--;
	if(wearing(GREED) && rand()%10<3){
		const int coins=1+region_power(maps[cur_map].region,false)/10;
		gold+=coins;
		message+="偷到"+number(coins)+"枚金幣 ";
	}
	if(s<WEAPONS && wearing(TEMPO)){
		add_energy(5);
		for(int i=0;i<SKILLS;i++)if(waiting[i]>0)waiting[i]--;
	}
	train(held);
	train_arm(equip[0]);
	if(job==MONK)train(FIST);
	return true;
}

//打中之後順便得到的小強化
void get_buff(Rule& r){
	if(r.buff>0 && r.buff<SWIFT){
		buff_time[r.buff]=r.buff_time+1; //這回合結束會先減1
		buff_power[r.buff]=r.buff_power;
	}
	for(int i=0;i<SKILLS && r.buff==SWIFT;i++)if(waiting[i]>0)waiting[i]--;
	if(r.buff==MEND)regrow=max(regrow,r.buff_time+1);
}

bool dashed=false,waited=false,casted=false; //這回合有沒有用位移技能、是不是在原地等待、有沒有用技能
void add_status(int trait);

void use_skill(int s){
	Skill& a=skills[s];
	paid=energy_percent();
	const bool lucky=s>=WEAPONS && wearing(RECAST) && rand()%5==0; //這次不用消耗也不用等
	const bool is_free=skill_cost(s)>0 && (lucky || (wearing(FREE_CAST) && rand()%20<3));
	if(!is_free)(jobs[job].full==0?hp:energy)-=skill_cost(s);
	message=s<WEAPONS?"":string(a.name)+"! ";
	if(is_free)message+="這次不用消耗! ";
	if(s>=WEAPONS)did(NEED_CASTS);
	casted=s>=WEAPONS;
	if(a.step!=0){
		did(NEED_DASHES);
		dashed=true;
	}
	catch_up(); //瞄準的框先消失
	bool retreat=skill_step(s)<0 && string(a.shape)!=""; //往後跳的要先攻擊再跳,不然短的武器打不到
	if(!retreat)dash(skill_step(s),a.special==PASS);
	bool hit=true;
	if(string(a.shape)!=""){
		const int spent=charge_cost(s),coins=a.damage>0?spend_coins(s):0;
		hit=attack(s);
		if(hit && a.damage>0 && skill_level[s]==SKILL_MAX)attack(s,25); //追加一擊
		if(hit && a.damage>0 && s>=WEAPONS && wearing(ENCORE) && rand()%5==0){
			add_words(py,px,"安可!",14,14);
			attack(s,50);
		}
		(jobs[job].full==0?hp:energy)-=min(spent,max((jobs[job].full==0?hp:energy)-1,0));
		gold-=coins;
		if(coins>0)add_words(py,px,"-"+number(coins)+"金",14,14);
		if(a.damage>0){
			charge=-1; //這回合結束會加1
			walked=riposte=0;
			streak+=hit;
			last_kind=s<WEAPONS?1:2;
			follow=s>=WEAPONS;
			same=recent[0]==s+1?same+1:1;
			recent[1]=recent[0];
			recent[0]=s+1;
			if(wearing(FEVER) && rand()%100<15)add_status(BURN);
			const int blood=wearing(BLOOD)?min(max(max_hp*3/100,1),hp-1):0; //用自己的血換傷害,但是不會把自己打倒
			hp-=blood;
			if(blood>0)add_words(py,px,"-"+number(blood),13,14);
		}
		if(hit)get_buff(rule_of(s));
		if(!hit && message.find("打掉了")==string::npos)message+="沒打中怪物 ";
	}
	else if(a.step==0){
		play_sound(a.guard>0?"防禦":a.heal>0 || a.special==REGROW?"治療":effect_sound(a.icon));
		lunge(PLAYER_ID,0,-5,260); //跳一下
		add_circle(px*16+8,py*16+8,30,6,element_light(a.element),160);
		add_circle(px*16+8,py*16+8,6,34,element_light(a.element),340,130);
		paint(py,px,a.icon,a.element,100);
		hold_effect(pictures_ready?360:200);
		message+=a.info;
	}
	paid=-1;
	int before=hp;
	if(retreat)dash(skill_step(s),a.special==PASS);
	bool help=a.damage==0 && a.step==0;
	int more=skill_level[s]==SKILL_MAX && help?1:0; //強化到最高的輔助技能多1回合
	if(more>0)cure(max_hp/10);
	if(help && skill_level[s]>=3)memset(status,0,sizeof(status));
	if(a.guard>0)guard=a.guard+more+wearing(SHIELDING);
	else if(!help && a.damage==0 && skill_level[s]>=3)guard=max(guard,1);
	const int longer=wearing(EXTEND)?2:0;
	if(a.boost>0)boost=a.boost+more+longer+1; //這回合結束會先減1
	if(hit && a.heal>0)cure(max_hp*skill_heal(s)/100);
	if(hp>before)add_words(py,px,"+"+number(hp-before),10);
	if(a.special==HIDE)hidden=6+more+longer;
	if(a.special==REGROW)regrow=8+more*2;
	if(a.special==ENCHANT){
		enchant=a.element;
		enchant_time=11+more*2+longer;
	}
	if(a.special==STOP){
		for(int k=0;k<MONSTERS;k++)if(monsters[k].hp>0)control(k,4+more);
	}
	if(a.wait>0 && lucky)message+="馬上可以再用! ";
	else if(a.wait>0)waiting[s]=skill_wait(s)+1;
	else if(s<WEAPONS && wearing(GIANT))waiting[s]=2;
}

//原地等待一回合,有些職業可以趁機恢復
void rest(){
	add_energy(jobs[job].wait);
	waited=true;
	if(wearing(MEDITATE))heal(3);
}

//======== 怪物的攻擊 ========
//怪物這一下的傷害是平常的百分之percent。被繳械的會比較低,用過一次就恢復
int strike(Monster& a,int percent){
	int n=a.damage*percent/100;
	if(a.curse[DISARM]>0)n=max(n*(100-a.curse_power[DISARM])/100,1);
	a.curse[DISARM]=0;
	return n;
}

//同屬性的防具可以減少傷害,最多四成
int resist(int element){
	int n=0;
	for(int i=1;i<WORN;i++)if(element!=NONE && equip[i]!=-1 && items[equip[i]].element==element)n+=10;
	if(element!=NONE && wearing(ALL_RESIST))n+=10;
	return min(n,40);
}

void add_status(int trait){
	if(trait<=0 || trait>=STATUSES || ((trait==POISON || trait==BURN) && wearing(CLEAN)) || (trait>=ROOT && trait!=BLIND && wearing(FIRM)))return;
	status[trait]=status_time[trait];
	hurt+=string("你")+status_name[trait]+"了 ";
}

//防具再好也擋不住大王以上的攻擊:傷害是percent%的招式,最少會扣掉最大HP的百分之幾
int least_pain(int type,int percent){
	const int part[3]={14,9,7}; //簡單、普通、困難
	return monster_type[type].rank>=BIG?percent/part[hard]:0;
}

//怪物的動作,放到打中的那一刻:旁邊的撲過來,遠的丟東西過來
void show_strike(int k,string icon){
	Monster& a=monsters[k];
	const int dy=py-a.y,dx=px-a.x;
	const double far_away=max(sqrt((double)dy*dy+dx*dx),1.0);
	catch_up();
	if(!pictures_ready)return;
	fought=true;
	lunge(k,dx*10/far_away,dy*10/far_away,190);
	play_sound(effect_sound(icon));
	int time=95;
	if(far_away>1.5)time=throw_ball(a.y,a.x,py,px,a.element,60);
	paint(py,px,icon,NONE,time-35,atan2((double)dx,(double)-dy)*4/PI);
	play_for(time);
}

//k是第幾隻怪物,-1是招式。least是最少要扣掉最大HP的百分之幾
void hurt_player(string name,int damage,int k,int element,int trait,int least){
	bool shield=guard==0 && wearing(BARRIER) && barrier==0;
	const int from_y=k==-1?py:monsters[k].y,from_x=k==-1?px:monsters[k].x;
	const int push_y=(py>from_y)-(py<from_y),push_x=(px>from_x)-(px<from_x); //往反方向退
	if(shield)barrier=40;
	if(guard>0 || shield || (wearing(DODGE) && rand()%100<15) || (dashed && wearing(AFTERIMAGE) && rand()%10<6) || (moved && wearing(MOVING_DODGE) && rand()%5==0)){
		did(NEED_BLOCKS);
		blocked=true;
		riposte=1;
		hurt+=(guard>0 || shield?"擋下":"閃開")+name+" ";
		play_sound(guard>0 || shield?"擋下":"閃開");
		add_words(py,px,guard>0 || shield?"擋下":"閃開",11);
		if(guard>0 || shield){
			paint(py,px,"盾");
			add_circle(px*16+8,py*16+8,8,22,0x9fe8ff,240);
		}
		else lunge(PLAYER_ID,push_x==0?12:0,push_x!=0?12:0,260); //往旁邊閃
		if(k!=-1 && (guard>0 || shield) && wearing(REFLECT))hit_monster(k,max(1,attack_power));
	}
	else{
		double lost=damage*damage/(double)(damage+defense)*(100-resist(element))/100;
		if(wearing(ARMOR))lost*=0.75;
		if(wearing(HEAVY))lost*=0.9;
		lost=max(lost,max_hp*least/100.0)*(100+scar*SCAR)/100;
		lost*=(100+wearing(GLASS)*15+wearing(LIGHTFOOT)*5+wearing(RECKLESS)*15)/100.0;
		if(casted && wearing(CAST_GUARD))lost*=0.75;
		if(wearing(WALLED) && near_wall())lost*=0.8;
		if(waited && wearing(PATIENCE))lost/=2;
		if(least>0){ //被大王以上打中
			scar=min(scar+1,wearing(CALM)?2:SCAR_MAX);
			scar_time=SCAR_TIME;
		}
		lost*=(100-buff(TOUGH))/100.0;
		if(wearing(LAST_STAND) && hp*3<=max_hp)lost/=2;
		if(duel!=-1)lost=min(lost,max_hp*DUEL_PAIN/100.0); //導師會手下留情,不會一招就把你打倒
		int n=max(1,(int)(lost+0.5));
		int saved=wearing(MANA_SHIELD)?min(n*3/10,energy):0;
		energy-=saved;
		n-=saved;
		const int held=wearing(OVERHEAL) || wearing(WARD)?min(n,shell):0; //護盾先扣
		shell-=held;
		n-=held;
		if(held>0)hurt+="護盾擋掉"+number(held)+" ";
		const int later=wearing(SLOW_PAIN)?n/5:0; //慢慢扣
		owed+=later;
		n-=later;
		calm=0;
		if(n>=hp && miracle==0 && wearing(MIRACLE)){
			n=hp-1;
			miracle=100;
			hurt+=in_color("奇蹟發生了! ",14);
			add_words(py,px,"奇蹟",14,14);
			paint(py,px,"光");
		}
		hp-=n;
		revenge=4; //這回合結束會先減1
		take_hit(PLAYER_ID,push_x*5,push_y*5,0xff3038);
		add_words(py,px,"-"+number(n),12,n*5>max_hp?21:16);
		add_sparks(find_picture("鮮血"),px*16+8,py*16+8,6,24,10);
		shake(1+min(n*14/max_hp,4),200);
		if(n*5>max_hp)play_sound("重擊");
		unhurt=false;
		streak=0;
		duel_hits++;
		hurt+=name+in_color(" HP-"+number(n)+" ",12);
		play_sound("受傷");
		add_status(trait);
	}
	add_energy(jobs[job].hurt+more_rage());
	if(k!=-1 && wearing(THORN))hit_monster(k,max(1,attack_power/3));
	if(k!=-1 && wearing(SPORES) && monsters[k].hp>0)monsters[k].burn=4;
	play_hit(80);
}

//怪物打得到角色嗎:同一直線、距離夠近、中間沒有東西擋住(水不會擋)
bool monster_reach(Monster& a){
	int dy=py-a.y;
	int dx=px-a.x;
	int distance=abs(dy)+abs(dx);
	if((dy!=0 && dx!=0) || distance>monster_type[a.type].range)return false;
	for(int i=1;i<distance;i++){
		int tile=map[a.y+dy/distance*i][a.x+dx/distance*i];
		if(tile!=0 && tile!=POND && tile!=LAVA && tile!=CLOUD)return false;
	}
	return true;
}

//======== 招式的範圍 ========
//角色走到每一格要幾步,走不到是-1,怪物站的格子算得到但不能穿過去
int steps[MAX][MAX];
void count_steps(){
	vector<Cell> cells;
	Cell start={py,px,0};
	cells.push_back(start);
	memset(steps,-1,sizeof(steps));
	steps[py][px]=0;
	for(size_t i=0;i<cells.size();i++){
		Cell c=cells[i];
		if(i>0 && map[c.y][c.x]!=0)continue;
		for(int d=0;d<4;d++){
			Cell next={c.y+move_y[d],c.x+move_x[d],c.distance+1};
			if(!inside(next.y,next.x) || steps[next.y][next.x]!=-1 || pool[next.y][next.x]>0)continue;
			int tile=map[next.y][next.x];
			if(tile!=0 && tile<MONSTER_TILE)continue;
			steps[next.y][next.x]=next.distance;
			cells.push_back(next);
		}
	}
}

//角色走least到most步到得了的隨機空地
bool find_near(int& y,int& x,int least=2,int most=7){
	vector<Cell> cells;
	for(int i=1;i<rows-1;i++){
		for(int j=1;j<cols-1;j++){
			if(map[i][j]!=0 || steps[i][j]<least || steps[i][j]>most)continue;
			Cell c={i,j,0};
			cells.push_back(c);
		}
	}
	if(cells.empty())return false;
	Cell c=cells[rand()%cells.size()];
	y=c.y;
	x=c.x;
	return true;
}

//怪物到(y,x)的直線上有沒有東西擋住
bool can_see(Monster& a,int y,int x){
	int n=max(abs(y-a.y),abs(x-a.x));
	for(int i=1;i<n;i++){
		if(is_solid(map[(int)(a.y+0.5+(y-a.y)*i/(double)n)][(int)(a.x+0.5+(x-a.x)*i/(double)n)]))return false;
	}
	return true;
}

//站得了人的格子才會變紅
bool can_burn(int y,int x){
	return inside(y,x) && (map[y][x]==0 || map[y][x]==PLAYER || map[y][x]>=MONSTER_TILE);
}
void mark(int k,int y,int x,int value){
	if(can_burn(y,x))danger[k][y][x]=max((int)danger[k][y][x],value);
}

void mark_square(int k,int y,int x,int size){
	for(int i=-size;i<=size;i++){
		for(int j=-size;j<=size;j++)mark(k,y+i,x+j,i==0 && j==0?2:1);
	}
}

//會爆炸的東西周圍變紅,打掉一個就少一塊
void mark_blasts(int k){
	Boss_skill& b=boss_skills[monsters[k].skill];
	if(b.area!=CALL || b.damage==0)return;
	memset(danger[k],0,sizeof(danger[k]));
	for(int i=SUMMON;i<MONSTERS;i++)if(monsters[i].hp>0 && monsters[i].owner==k)mark_square(k,monsters[i].y,monsters[i].x,b.size);
}

//怪物往角色的方向
int toward(Monster& a){
	int dy=py-a.y;
	int dx=px-a.x;
	return abs(dy)>abs(dx)?(dy<0?0:2):(dx>0?1:3);
}

//這一格在不在招式的範圍內。d是怪物往角色的方向
bool in_area(Boss_skill& b,Monster& a,int d,int y,int x){
	int dy=y-a.y;
	int dx=x-a.x;
	int distance=max(abs(dy),abs(dx));
	int front=dy*move_y[d]+dx*move_x[d];             //往前幾格
	int side=abs(dy*move_x[d])+abs(dx*move_y[d]);    //往旁邊幾格
	if(b.area==AROUND)return distance<=b.size;
	if(b.area==RING)return distance>b.size && distance<=b.size+b.count;
	if(b.area==CROSS)return abs(y-py)<=b.size || abs(x-px)<=b.size;
	if(b.area==SLASH)return abs(abs(y-py)-abs(x-px))<=b.size;
	if(b.area==SIGHT)return distance<=b.size && can_see(a,y,x);
	if(b.area==CONE)return front>0 && front<=b.size && side<=1+front/3 && can_see(a,y,x);
	if(b.area==STRIPE)return (b.count==0?y/b.size-py/b.size:x/b.size-px/b.size)%2==0;
	if(b.area==CHECK)return (y/b.size+x/b.size-py/b.size-px/b.size)%2==0;
	if(b.area==HALF)return front>=0;
	if(b.area==SAFE)return true;
	if(b.area==BEAM)return dy*move_y[b.count]+dx*move_x[b.count]>0 && abs(dy*move_x[b.count])+abs(dx*move_y[b.count])<=b.size;
	return false;
}

//瞄準角色現在的位置,把第k隻怪物的招式範圍畫在地上
void aim_cast(int k){
	Monster& a=monsters[k];
	Boss_skill& b=boss_skills[a.skill];
	int d=toward(a);
	int side=(d+1)%4;
	memset(danger[k],0,sizeof(danger[k]));
	count_steps();
	for(int y=0;y<rows;y++){
		for(int x=0;x<cols;x++)if(in_area(b,a,d,y,x))mark(k,y,x,1);
	}
	if(b.area==CHARGE){
		for(int y=a.y+move_y[d],x=a.x+move_x[d];y>0 && y<rows-1 && x>0 && x<cols-1;y+=move_y[d],x+=move_x[d]){
			if(map[y][x]!=0 && map[y][x]!=PLAYER)break;
			for(int j=-b.size;j<=b.size;j++)mark(k,y+move_y[side]*j,x+move_x[side]*j,j==0?2:1);
		}
	}
	if(b.area==CIRCLE || b.area==CHASE){
		int y=py;
		int x=px;
		for(int n=0;n<b.count;n++){
			mark_square(k,y,x,b.size);
			if(!find_near(y,x))break;
		}
	}
	if(b.area==SAFE){
		for(int n=0;n<b.count;n++){
			int y,x;
			if(!find_near(y,x,2,n==0?4:7))break; //第一個圈圈一定在附近
			for(int i=-b.size;i<=b.size;i++){
				for(int j=-b.size;j<=b.size;j++)if(inside(y+i,x+j) && danger[k][y+i][x+j]>0)danger[k][y+i][x+j]=-1;
			}
		}
	}
	mark_blasts(k);
}

//======== 丟出來的東西 ========
//八個方向,從上面開始順時針
int throw_y[8]={-1,-1,0,1,1,1,0,-1};
int throw_x[8]={0,1,1,1,0,-1,-1,-1};

void add_shot(int k,int damage,int y,int x,int dy,int dx,int time){
	Monster& a=monsters[k];
	for(int i=0;i<SHOTS;i++){
		if(shots[i].skill!=-1)continue;
		Shot s={a.skill,a.type,damage,a.element,y,x,dy,dx,a.y,a.x,time};
		shots[i]=s;
		movers[SHOT_ID+i]=Mover();
		if(boss_skills[a.skill].area==BOLT)slide(SHOT_ID+i,(a.x-x)*16,(a.y-y)*16,90);
		if(boss_skills[a.skill].area==MINE)slide(SHOT_ID+i,(a.x-x)*16,(a.y-y)*16,240,40);
		return;
	}
}

//最接近角色的方向是八個方向的第幾個
int throw_direction(Monster& a){
	double best=-9;
	int found=0;
	for(int i=0;i<8;i++){
		double n=((py-a.y)*throw_y[i]+(px-a.x)*throw_x[i])/(i%2==0?1:1.4142);
		if(n>best+0.001){
			best=n;
			found=i;
		}
	}
	return found;
}

//把東西丟出去。這一回合只會出現,下一回合才開始動
void throw_shots(int k){
	Monster& a=monsters[k];
	Boss_skill& b=boss_skills[a.skill];
	int damage=strike(a,b.damage);
	count_steps();
	if(b.area==BOLT){
		int best=throw_direction(a);
		for(int i=0;i<8;i++){
			int turn=(i-best+8)%8;
			bool go=b.count==8 || (b.count==4 && i%2==0) || (b.count==5 && i%2==1) || (b.count<4 && turn==0) || (b.count==3 && (turn==1 || turn==7));
			int y=a.y+throw_y[i];
			int x=a.x+throw_x[i];
			if(go && inside(y,x) && !is_solid(map[y][x]))add_shot(k,damage,y,x,throw_y[i],throw_x[i],0);
		}
	}
	if(b.area==WAVE){ //從王的那一邊、離角色7格的地方推過來。第一個缺口在角色附近,但不會在正前方
		int d=toward(a);
		int side=(d+1)%4;
		bool gap[MAX]={};
		int here=side%2==0?py:px;
		int width=side%2==0?rows:cols;
		for(int n=0;n<b.count;n++){
			int c=n==0?here+(rand()%2?1:-1)*(3+rand()%3):2+rand()%(width-4);
			if(c<2 || c>width-3)c=here+(here>c?1:-1)*(3+rand()%3);
			gap[max(c,1)]=gap[min(max(c,1)+1,width-2)]=true;
		}
		int line=d%2==0?py-move_y[d]*7:px-move_x[d]*7;
		line=min(max(line,1),(d%2==0?rows:cols)-2);
		for(int c=1;c<width-1;c++){
			int y=d%2==0?line:c;
			int x=d%2==0?c:line;
			if(!gap[c] && !is_solid(map[y][x]))add_shot(k,damage,y,x,move_y[d],move_x[d],0);
		}
	}
	if(b.area==LOB){
		int y=py;
		int x=px;
		for(int n=0;n<b.count;n++){
			add_shot(k,damage,y,x,0,0,4); //馬上會減1,所以還有3回合
			if(!find_near(y,x,2,6))break;
		}
	}
	for(int n=0;n<b.count && b.area==MINE;n++){
		int y,x;
		if(find_near(y,x))add_shot(k,damage,y,x,0,0,0);
	}
}

//這回合已經打中角色的招式,同一招有很多個的時候不會連續打中
vector<int> hit_by;
void shot_hit(Shot s){
	if(count(hit_by.begin(),hit_by.end(),s.skill)>0)return;
	hit_by.push_back(s.skill);
	Boss_skill& b=boss_skills[s.skill];
	hurt_player(b.name,s.damage,-1,s.element,b.status,least_pain(s.type,b.damage));
}

//王弄出來的石頭:會把角色、怪物或空地圍住的就不留
void put_meteor(int y,int x){
	int before[MAX][MAX];
	memcpy(before,map,sizeof(map));
	for(int i=0;i<rows*cols;i++){
		int& tile=map[i/cols][i%cols];
		if(tile==PLAYER || tile>=MONSTER_TILE)tile=0; //有人站的格子也要走得到
	}
	int size=flood(py,px);
	map[y][x]=METEOR;
	bool ok=flood(py,px)==size-1; //只能少掉石頭自己那一格
	memcpy(map,before,sizeof(map));
	if(ok)map[y][x]=METEOR;
}

//落地或踩到陷阱:周圍size格爆炸
void burst(Shot s){
	Boss_skill& b=boss_skills[s.skill];
	for(int i=-b.size;i<=b.size;i++){
		for(int j=-b.size;j<=b.size;j++){
			int y=s.y+i;
			int x=s.x+j;
			if(!inside(y,x) || is_solid(map[y][x]))continue;
			paint(y,x,b.icon,s.element,max(abs(i),abs(j))*30);
			if(b.after==POOL && (map[y][x]==0 || map[y][x]==PLAYER))pool[y][x]=10;
		}
	}
	add_circle(s.x*16+8,s.y*16+8,6,12+b.size*20,element_light(s.element),300);
	shake(2,200);
	if(max(abs(py-s.y),abs(px-s.x))<=b.size){
		play_hit(90);
		shot_hit(s);
	}
	if(b.after==ROCK && map[s.y][s.x]==0 && exit_distance(s.y,s.x)>1)put_meteor(s.y,s.x);
}

//丟出來的東西在怪物行動之後往前移動,一格一格動才不會穿過角色
void move_shots(){
	hit_by.clear();
	bool started[SHOTS];
	for(int i=0;i<SHOTS;i++){
		Shot& s=shots[i];
		started[i]=s.skill!=-1 && s.time>0; //剛出現的這一回合先不動
		if(s.skill==-1)continue;
		bool flying=boss_skills[s.skill].area==LOB;
		int old_y,old_x,y,x;
		if(flying)fly_place(s,old_x,old_y);
		s.time+=flying?-1:1;
		if(!flying)continue;
		fly_place(s,x,y);
		slide(SHOT_ID+i,old_x-x,old_y-y,120);
	}
	for(int n=0;n<=3;n++){
		bool any=false;
		for(int i=0;i<SHOTS;i++){
			Shot& s=shots[i];
			started[i]=started[i] && s.skill!=-1 && (boss_skills[s.skill].area==BOLT || boss_skills[s.skill].area==WAVE) && n<=boss_skills[s.skill].size;
			if(started[i] && n>0)slide(SHOT_ID+i,0,0,45,0,s.dx*16,s.dy*16); //有一個打中的時候,其他的也要飛到
		}
		for(int i=0;i<SHOTS && hp>0;i++){
			Shot& s=shots[i];
			if(!started[i])continue;
			if(n>0){ //n是0的時候先看角色是不是自己走進去的
				s.y+=s.dy;
				s.x+=s.dx;
				slide(SHOT_ID+i,-s.dx*16,-s.dy*16,45);
				any=true;
			}
			if(s.y<1 || s.y>rows-2 || s.x<1 || s.x>cols-2 || is_solid(map[s.y][s.x]))s.skill=-1;
			else if(s.y==py && s.x==px){
				catch_up();
				Shot hit=s;
				s.skill=-1;
				paint(py,px,boss_skills[hit.skill].icon,hit.element,0,atan2((double)hit.dx,(double)-hit.dy)*4/PI);
				play_hit(45);
				shot_hit(hit);
			}
		}
		if(any){
			drew_map();
			play_for(pictures_ready?45:20);
		}
	}
	bool boom=false;
	for(int i=0;i<SHOTS && hp>0;i++){
		Shot& s=shots[i];
		if(s.skill==-1)continue;
		Boss_skill& b=boss_skills[s.skill];
		bool step_on=b.area==MINE && s.time>1 && max(abs(py-s.y),abs(px-s.x))<=b.size;
		if(b.area==MINE && s.time>MINE_TIME)s.skill=-1;
		else if((b.area==LOB && s.time<=0) || step_on){
			if(!boom){
				catch_up(); //飛到了才爆炸
				play_sound("爆炸");
			}
			boom=true;
			Shot bomb=s;
			s.skill=-1;
			burst(bomb);
		}
	}
	if(boom)hold_effect(150);
}

//======== 絕招和照順序爆炸的大招 ========
//王現在會用的絕招。雙王的同伴還在就不會用,導師看是第幾階
int tricks(Monster& a){
	Monster_type& t=monster_type[a.type];
	if(with_friend(a))return 0;
	return t.rank==MENTOR?mentor_tricks(duel):t.trick;
}

//放一個過time回合會爆炸的範圍,剩first回合的時候玩家才看得到。回傳是第幾個(格子要自己填),放不下就回傳-1
int add_blast(int k,int kind,int damage,int time,int first){
	Monster& a=monsters[k];
	for(int i=0;i<BLASTS;i++){
		if(blasts[i].skill!=-1)continue;
		Blast b={a.skill,kind,max(a.damage*damage/100,1),least_pain(a.type,damage),a.element,time,first};
		blasts[i]=b;
		return i;
	}
	return -1;
}

//招式炸完以後的下一波:餘震是同一個地方,逆轉是其他地方。兩種都會的王輪流用,同一招永遠是同一種
void add_wave(int k){
	Monster& a=monsters[k];
	Boss_skill& b=boss_skills[a.skill];
	int trick=tricks(a)&(ECHO|FLIP);
	if(trick==0 || b.area>=STANCE || b.area==CALL || b.after==FAINT)return;
	if(trick==(ECHO|FLIP))trick=a.turn/2%2==0?ECHO:FLIP;
	int i=add_blast(k,trick,b.damage*7/10,3,3);
	for(int y=1;y<rows-1 && i!=-1;y++){
		for(int x=1;x<cols-1;x++)blasts[i].area[y][x]=can_burn(y,x) && (danger[k][y][x]>0)==(trick==ECHO);
	}
}

//倒數的時候在角色腳下留一個記號
int add_mark_blast(int k){
	int i=add_blast(k,MARKS,140,3,3);
	for(int n=0;n<9 && i!=-1;n++)blasts[i].area[py-1+n/3][px-1+n%3]=can_burn(py-1+n/3,px-1+n%3);
	return i;
}

//ORDER把地圖分成四塊,這一格是第幾塊
int part_of(Monster& a,int way,int y,int x){
	int dy=y-a.y;
	int dx=x-a.x;
	if(way==1)return max(abs(dy),abs(dx))/2%4;
	if(way==2)return x/2%4;
	if(way==3)return y/2%4;
	return dy<0 && dx>=0?0:dx>0?1:dy>0?2:3;
}

//一回合亮一塊,全部亮完再照一樣的順序爆炸
void start_order(int k){
	Monster& a=monsters[k];
	Boss_skill& b=boss_skills[a.skill];
	int order[4]={0,1,2,3};
	for(int i=1;i<4;i++)swap(order[i],order[rand()%(i+1)]); //洗牌,新的C++已經沒有random_shuffle
	int first=b.wait-b.count+1;
	for(int n=0;n<b.count;n++){
		int i=add_blast(k,0,b.damage,first+n,first);
		for(int y=1;y<rows-1 && i!=-1;y++){
			for(int x=1;x<cols-1;x++)blasts[i].area[y][x]=can_burn(y,x) && part_of(a,b.size,y,x)==order[n%4];
		}
	}
}

//"強化"往上的箭頭看起來不像攻擊,會痛的招式換成旋風
string danger_icon(string icon){
	return effect_picture(icon)=="強化"?"風":icon;
}

//倒數完的格子從(from_y,from_x)開始一圈一圈放出特效,start是多久以後開始。回傳要放多久。沒有圖片的時候drew_map會畫
int paint_danger(int from_y,int from_x,int start){
	int last=0;
	for(int y=0;y<rows && pictures_ready;y++){
		for(int x=0;x<cols;x++){
			Danger d=danger_here(y,x);
			if(d.time!=0 || !in_sight(y,x) || !(map[y][x]==0 || map[y][x]==PLAYER || map[y][x]>=MONSTER_TILE))continue;
			const int wait=start+min(max(abs(y-from_y),abs(x-from_x))*20,220);
			paint(y,x,danger_icon(d.icon),NONE,wait,atan2((double)(x-from_x),(double)(from_y-y))*4/PI);
			last=max(last,wait);
		}
	}
	return last+100;
}

//時間到的範圍爆炸
void move_blasts(){
	bool boom=false;
	for(int i=0;i<BLASTS;i++){
		if(blasts[i].skill==-1)continue;
		blasts[i].time--;
		if(blasts[i].time==1)play_sound("快倒數");
		if(blasts[i].time<=0)boom=true;
	}
	if(!boom)return;
	drew_map();
	play_moves();
	play_sound("爆炸");
	int time=paint_danger(py,px,0);
	shake(3,300);
	hold_effect(max(time,180));
	for(int i=0;i<BLASTS;i++){
		Blast& b=blasts[i];
		if(b.skill==-1 || b.time>0)continue;
		if(b.area[py][px] && hp>0)hurt_player(string(boss_skills[b.skill].name)+(b.kind==0?"":string("的")+trick_name[b.kind]),b.damage,-1,b.element,0,b.least);
		b.skill=-1;
	}
}

//======== 出招 ========
//這種怪物會的招式是boss_skills的第幾列
vector<int>& skill_list(int type){
	static vector<int> list[MONSTER_TYPES];
	static bool ready=false;
	for(int i=0;i<MONSTER_TYPES && !ready;i++){
		istringstream text(monster_type[i].skills);
		string name;
		while(text>>name){
			for(int s=0;s<BOSS_SKILLS;s++)if(name==boss_skills[s].name)list[i].push_back(s);
		}
	}
	ready=true;
	return list[type];
}

//召喚的位置在角色走得到的地方,沒有空位就回傳false
bool call_things(int k){
	Monster& a=monsters[k];
	Boss_skill& b=boss_skills[a.skill];
	int type=find_type(b.call);
	bool fake=monster_type[type].trait==FAKE;
	if(fake){ //王和分身都冒煙,也都不能在發抖,不然看得出哪個是真的
		movers[k]=Mover();
		paint(a.y,a.x,"煙");
	}
	count_steps();
	int n=0;
	for(int i=SUMMON;i<MONSTERS && n<b.count;i++){
		int y,x;
		if(monsters[i].hp>0 || !find_near(y,x))continue;
		spawn(i,type,y,x,k);
		paint(y,x,"煙",NONE,n*25);
		n++;
		if(!fake)continue;
		monsters[i].hp=a.hp; //看血量分不出真假
		monsters[i].max_hp=a.max_hp;
		if(rand()%(b.count+1)==0){ //王跟分身換位置
			swap(a.y,monsters[i].y);
			swap(a.x,monsters[i].x);
			map[a.y][a.x]=MONSTER_TILE+k;
			map[monsters[i].y][monsters[i].x]=MONSTER_TILE+i;
		}
	}
	return n>0;
}

//地上有沒有液體,正要掉下來的也算
bool is_dry(){
	for(int i=0;i<rows*cols;i++)if(pool[i/cols][i%cols]>0)return false;
	for(int i=0;i<SHOTS;i++)if(shots[i].skill!=-1 && boss_skills[shots[i].skill].after==POOL)return false;
	return true;
}

//開始放第s招。打不到角色就不放,回傳false。chained是連招的下一段,打不到也會放
bool start_cast(int k,int s,bool chained=false){
	Monster& a=monsters[k];
	Boss_skill& b=boss_skills[s];
	Monster_type& t=monster_type[a.type];
	int distance=max(abs(py-a.y),abs(px-a.x));
	bool lined=py==a.y || px==a.x || abs(py-a.y)==abs(px-a.x);
	bool ok=distance<=(t.rank>0?12:7);
	if(b.area==STANCE)ok=b.after==BREAK?a.hp*10<a.max_hp*8:b.after==DARKEN?status[BLIND]==0:b.after==COUNTER?distance<=3:b.after==ORDER?distance<=8:true;
	if(b.area==CALL)ok=ok && count_called(k)==0;
	if(b.area==BOLT && b.count==1)ok=ok && lined && can_see(a,py,px);
	if(b.after==PULL)ok=ok && distance<=b.size+2;
	if(b.after==POOL && b.area>=BOLT && t.rank>0)ok=ok && is_dry();
	if(!ok && !chained)return false;
	a.skill=s;
	a.time=b.wait;
	a.left=max(1,a.max_hp*b.count/100);
	memset(danger[k],0,sizeof(danger[k]));
	if(b.area==CALL && !call_things(k)){
		end_cast(k);
		return false;
	}
	if(b.after==ORDER)start_order(k);
	if(b.area<STANCE){ //打得到才放
		aim_cast(k);
		bool useful=danger[k][py][px]>0 || b.area==CALL || b.area==SAFE || b.area==BEAM || b.after==PULL;
		if(!useful && !chained){
			end_cast(k);
			return false;
		}
	}
	if(b.area!=CALL)add_charge(a.y,a.x,a.element,t.rank>0?34:18); //召喚分身的時候不能讓人看出哪個是真的
	if(b.wait==0)hurt+=string(t.name)+(chained?"又":"")+"使出"+b.name+"! ";
	else if(!chained)hurt+=string(t.name)+"準備使出"+b.name+"! "+(t.rank>0?number(b.wait)+"回合後發動 ":"");
	if(t.rank>0 && !chained)play_sound("警告");
	else if(b.wait>0)play_sound("蓄力");
	return true;
}

//把角色往怪物的方向拉1格
void pull_player(int k){
	int d=(toward(monsters[k])+2)%4;
	if(map[py+move_y[d]][px+move_x[d]]!=0)return;
	bool old=moved;
	move_player_to(py+move_y[d],px+move_x[d]);
	moved=old;
	slide(PLAYER_ID,-move_x[d]*16,-move_y[d]*16,step_time());
	hurt+="你被拉過去了 ";
}

//大王以上倒數的時候會同時丟東西過來,讓角色不能只看一種招式。雙王都在的時候不會。地上還有液體就不再丟會留下液體的,不然沒有地方可以站
void throw_more(int k){
	Monster& a=monsters[k];
	if(monster_type[a.type].rank<BIG || with_friend(a))return;
	vector<int>& list=skill_list(a.type);
	int old=a.skill;
	for(size_t i=0;i<list.size();i++){
		int s=list[(a.turn+i)%list.size()];
		Boss_skill& b=boss_skills[s];
		if(b.area<BOLT || b.wait>0 || b.next!=0 || (b.after==POOL && !is_dry()))continue;
		a.skill=s;
		throw_shots(k);
		a.skill=old;
		hurt+=string(monster_type[a.type].name)+"同時使出"+b.name+"! ";
		return;
	}
}

//招式結束,休息幾回合再放下一招。丟完東西的王不休息,下一回合就會出別的招,但是不會一直丟
void finish_rest(int k,bool threw){
	Monster& a=monsters[k];
	int rank=monster_type[a.type].rank;
	a.rest=rank==0?5+rand()%3:3; //王放完招都會休息3回合,前2回合是破綻
	a.threw=threw && rank>0 && !a.threw;
	if(a.threw)a.rest=0;
	if(rank==SMALL && is_arena(cur_map))a.rest+=3; //來幫忙的小王
	end_cast(k);
}

//招式從哪裡開始:跳過去或掉下來的王是落地的地方,其他的是牠現在的位置
Cell strike_center(int k){
	Monster& a=monsters[k];
	const int after=boss_skills[a.skill].after;
	Cell c={a.y,a.x,0};
	for(int i=0;i<rows*cols && (after==LEAP || after==DIVE);i++)if(danger[k][i/cols][i%cols]==2){
		c.y=i/cols;
		c.x=i%cols;
	}
	return c;
}

//王衝過去、跳過去或掉下來的樣子,真的換位置要等招式打完。回傳要多久
int show_rush(int k){
	Monster& a=monsters[k];
	const int after=boss_skills[a.skill].after;
	int y=strike_center(k).y,x=strike_center(k).x;
	for(int d=0;d<4 && after==RUN;d++){
		if(danger[k][a.y+move_y[d]][a.x+move_x[d]]!=2)continue;
		for(y=a.y+move_y[d],x=a.x+move_x[d];is_free(y,x);y+=move_y[d],x+=move_x[d]);
		y-=move_y[d];
		x-=move_x[d];
		break;
	}
	if(after==DIVE && pictures_ready){ //本人還躲著,先用殘影
		Effect& e=add_ghost(y,x,monster_type[a.type].name,150,0,0);
		e.away=110;
		e.steady=true;
		e.fade=0.99;
		Effect& stay=add_ghost(y,x,monster_type[a.type].name,340,0,0);
		stay.start+=150;
		stay.fade=0.9;
		slide(k,0,0,0,0,(x-a.x)*16,(y-a.y)*16);
		return 150;
	}
	const int distance=max(abs(y-a.y),abs(x-a.x));
	if(distance==0 || !pictures_ready)return 0;
	const int time=after==LEAP?200:60+distance*22;
	for(int i=0;i<4 && after==RUN;i++){ //後面的殘影
		Effect& e=add_ghost(a.y,a.x,monster_type[a.type].name,time,element_light(a.element),50);
		e.start+=i*25;
		e.way=e.to_way=atan2((double)(x-a.x),(double)(a.y-y))*4/PI;
		e.to_away=distance*16;
		e.steady=true;
		e.alpha=45-i*10;
		e.fade=0.5;
	}
	slide(k,0,0,time,after==LEAP?50:0,(x-a.x)*16,(y-a.y)*16);
	return time;
}

//倒數結束,招式發動
void finish_cast(int k){
	Monster& a=monsters[k];
	int s=a.skill;
	Boss_skill& b=boss_skills[s];
	Monster_type& t=monster_type[a.type];
	string name=t.name;
	a.time=0;
	bool threw=b.area>=BOLT;
	if(threw){
		throw_shots(k);
		lunge(k,move_x[toward(a)]*6,move_y[toward(a)]*6,200);
		play_sound(effect_sound(b.icon));
	}
	else{
		bool hits=b.damage>0 && b.after!=COUNTER;
		if(b.area==CALL)mark_blasts(k);
		drew_map(); //倒數是0,紅色的格子會換成招式的樣子
		play_moves();
		const Cell center=strike_center(k);
		int time=show_rush(k);
		if(time>0){
			play_sound("位移");
			play_for(b.after==RUN?time/2:time);
		}
		else if(b.area!=CALL)lunge(k,0,-9,200); //跳起來再用力落下
		play_sound(!hits?"強化":effect_sound(danger_icon(b.icon)));
		if(hits && t.rank>0){
			play_sound("大招");
			shake(t.rank>=BIG?4:2,350);
			add_circle(center.x*16+8,center.y*16+8,8,80,element_light(a.element),320,time>0?0:90);
		}
		time=paint_danger(center.y,center.x,time>0?0:90);
		hold_effect(max(time,t.rank>0?220:120));
		if(hits && danger[k][py][px]>0)hurt_player(b.name,strike(a,b.damage),-1,a.element,b.status,least_pain(a.type,b.damage));
	}
	if(b.after==RUN && !threw){
		for(int d=0;d<4;d++){
			int y=a.y+move_y[d];
			int x=a.x+move_x[d];
			if(danger[k][y][x]!=2)continue;
			while(is_free(y,x)){
				move_monster(k,y,x);
				y+=move_y[d];
				x+=move_x[d];
			}
			if(inside(y,x) && is_solid(map[y][x])){
				faint(k,4);
				shake(4,250);
				play_sound("重擊");
				hurt+=name+"撞暈了,快攻擊! ";
			}
			break;
		}
	}
	for(int y=1;y<rows-1 && !threw;y++){
		for(int x=1;x<cols-1;x++){
			int& tile=map[y][x];
			if(b.after==SHATTER && tile==METEOR)tile=0;
			if(b.after==POOL && danger[k][y][x]>0 && (tile==0 || tile==PLAYER))pool[y][x]=10;
			if(danger[k][y][x]!=2 || tile!=0)continue;
			if(b.after==LEAP || b.after==DIVE)move_monster(k,y,x);
			if(b.after==ROCK)put_meteor(y,x);
		}
	}
	if(b.after==LEAP || b.after==DIVE || b.after==RUN)slide(k,0,0,130); //沒有換位置的走回來
	for(int i=SUMMON;i<MONSTERS && b.area==CALL;i++){
		Monster& c=monsters[i];
		if(c.hp<=0 || c.owner!=k || c.type!=find_type(b.call))continue;
		if(b.after==HATCH){
			spawn(i,c.type+1,c.y,c.x,k);
			paint(c.y,c.x,"煙");
			hurt+=string(monster_type[c.type].name)+"出現了! ";
		}
		else{
			c.hp=0;
			map[c.y][c.x]=0;
			if(b.after==HEAL)a.hp=min(a.hp+a.max_hp*8/100,a.max_hp);
		}
	}
	if(b.after==HEAL || b.after==BREAK){
		paint(a.y,a.x,"癒");
		add_circle(a.x*16+8,a.y*16+8,4,36,0x60ff80,400);
	}
	if(b.after==HEAL)hurt+=name+"恢復了HP ";
	if(b.after==BREAK){
		a.hp=min(a.hp+a.max_hp*b.size/100,a.max_hp);
		hurt+=name+"恢復了很多HP ";
	}
	if(b.after==DARKEN){
		add_circle(a.x*16+8,a.y*16+8,8,180,element_light(DARK),500);
		status[BLIND]=status_time[BLIND]+5;
		hurt+="四周暗下來了 ";
	}
	if(b.after==SHIFT){
		int e;
		do e=1+rand()%6;
		while(e==a.element);
		a.element=e;
		take_hit(k,0,0,element_light(e));
		add_circle(a.x*16+8,a.y*16+8,8,70,element_light(e),400);
		hurt+=name+"變成"+in_color(string(element_name[e])+"屬性",element_color[e])+"了! ";
	}
	if(b.after==FAINT){
		faint(k,4);
		hurt+=name+"累倒了,快攻擊! ";
	}
	seen_skill[s]=true;
	bool next=(b.next&THEN) && hp>0 && a.hp>0;
	if(next){
		end_cast(k);
		start_cast(k,s+1,true);
	}
	else{
		bool chain=(b.next&COMBO)!=0; //連招:不休息,馬上接下一招
		if(!threw && is_wild(a)){
			a.combo=(a.combo+1)%(t.rank==FINAL || (t.rank==MENTOR && mentor_stage[duel]==STAGES-1)?3:2); //終焉王和最後一階的導師三招一組,其他的兩招一組
			chain=chain || a.combo!=0;
		}
		if(!chain)add_wave(k);
		finish_rest(k,threw);
		if(chain)a.rest=0;
	}
}

//第k隻怪物這回合要不要出招。正在倒數或剛開始出招就回傳true,不會做別的事
bool cast_turn(int k){
	Monster& a=monsters[k];
	Monster_type& t=monster_type[a.type];
	if(a.skill!=-1){
		Boss_skill& b=boss_skills[a.skill];
		if(b.after==PULL && a.time%2==0)pull_player(k);
		a.time--;
		if(b.area==CHASE && a.time>=2)aim_cast(k);
		bool marks=(tricks(a)&MARKS) && b.area<STANCE && b.area!=CALL;
		bool more=is_wild(a)?a.time%2==0:a.time==2 && !marks; //用全力的王每2回合就丟一次,其他的倒數到2才丟
		if(more && b.after!=COUNTER && b.after!=ORDER)a.extra=1;
		else if(marks && a.time>0)a.extra=2;
		if(a.time<=0)finish_cast(k);
		else if(t.rank>0 && a.time==1)play_sound("快倒數");
		return true;
	}
	if(a.rest>0){
		a.rest--;
		return t.rank>0 && a.rest>0; //破綻:不會動也不會打人
	}
	vector<int>& list=skill_list(a.type);
	int size=t.rank==MENTOR?min((int)list.size(),mentor_skills[mentor_stage[duel]]):list.size();
	int once=0;
	for(int i=0;i<size;i++){ //血量少的時候才用的,第一個是一半,第二個是四分之一
		if(!(boss_skills[list[i]].next&ONCE) || once++!=a.once || a.hp*(a.once==0?2:4)>a.max_hp || !start_cast(k,list[i]))continue;
		a.once++;
		return true;
	}
	for(int i=0;i<size;i++){ //照順序找下一個打得到的
		int n=(a.turn+i)%size;
		if((boss_skills[list[n]].next&ONCE) || !start_cast(k,list[n]))continue;
		a.turn=(n+1)%size;
		if(a.time==0)finish_cast(k); //沒有前搖,馬上丟出去
		return true;
	}
	return false;
}

//======== 怪物的回合 ========
//炸彈怪爆炸
void explode(int k){
	Monster& a=monsters[k];
	catch_up();
	for(int i=0;i<9;i++)if(!is_solid(map[a.y-1+i/3][a.x-1+i%3]))paint(a.y-1+i/3,a.x-1+i%3,"爆",FIRE,i==4?0:40);
	add_circle(a.x*16+8,a.y*16+8,6,36,0xffc060,300);
	shake(4,300);
	play_sound("爆炸");
	hold_effect(120);
	a.hp=0;
	map[a.y][a.x]=0;
	if(monsters_left[cur_map]>0)monsters_left[cur_map]--;
	if(max(abs(py-a.y),abs(px-a.x))<=1)hurt_player("爆炸",a.damage,-1,FIRE,BURN);
	else hurt+=string(monster_type[a.type].name)+"自己爆炸了 ";
}

//普通的行動:打得到就攻擊,在附近就靠近,不然隨便走
void monster_act(int k,bool sees){
	Monster& a=monsters[k];
	Monster_type& t=monster_type[a.type];
	int dy=py-a.y;
	int dx=px-a.x;
	int distance=abs(dy)+abs(dx);
	if(rand()%100>=t.act || (t.trait==STILL && distance>3))return;
	if(t.trait==BOMB && sees && distance<=2){
		a.fuse=3;
		hurt+=string(t.name)+"要爆炸了! ";
		play_sound("倒數");
		return;
	}
	if(t.trait==HEALER){
		int target=-1;
		for(int i=0;i<SUMMON;i++){
			Monster& b=monsters[i];
			if(i!=k && b.hp>0 && b.hp<b.max_hp && abs(b.y-a.y)+abs(b.x-a.x)<=6)target=i;
		}
		if(target!=-1 && rand()%2){
			Monster& b=monsters[target];
			b.hp=min(b.hp+b.max_hp/4,b.max_hp);
			paint(b.y,b.x,"癒");
			hurt+=string(t.name)+"治療了"+monster_type[b.type].name+" ";
			play_sound("治療");
			return;
		}
	}
	if(sees && a.damage>0 && monster_reach(a)){
		if(t.trait==STEAL && gold>0 && guard==0 && rand()%2){
			int lost=min(gold,5+gold/50);
			show_strike(k,"手");
			add_words(py,px,"-"+number(lost)+"金幣",14,13);
			gold-=lost;
			hurt+=string(t.name)+"偷走"+number(lost)+"金幣 ";
			play_sound("偷錢");
			return;
		}
		show_strike(k,monster_icon(a));
		//麻痺和沉默不會每次都發生
		hurt_player(t.name,strike(a,100),k,a.element,(t.trait==STUN || t.trait==SILENCE) && rand()%3!=0?0:t.trait,least_pain(a.type,100));
		return;
	}
	if(t.trait==ROOTED)return;
	if(t.trait==BLINK && sees && distance>2 && rand()%3==0){
		int d=rand()%4;
		if(is_free(py+move_y[d],px+move_x[d])){
			paint(a.y,a.x,"煙");
			move_monster(k,py+move_y[d],px+move_x[d]);
			movers[k]=Mover();
			paint(a.y,a.x,"煙");
			hurt+=string(t.name)+"突然出現在你旁邊 ";
			play_sound("位移");
			return;
		}
	}
	int d=rand()%4;
	if(sees && !(t.trait==FLY && rand()%2)){
		int d1=dy<0?0:2;
		int d2=dx>0?1:3;
		if(abs(dy)<=abs(dx))swap(d1,d2);
		d=d1;
		if(dy!=0 && dx!=0 && map[a.y+move_y[d1]][a.x+move_x[d1]]!=0)d=d2;
		if(is_boss(a.type)){ //王會繞過障礙物,躲在石頭後面沒有用
			count_steps();
			int next=steps[a.y][a.x]-1;
			for(int i=0;i<4 && steps[a.y+move_y[d]][a.x+move_x[d]]!=next;i++)if(steps[a.y+move_y[i]][a.x+move_x[i]]==next)d=i;
		}
	}
	if(is_free(a.y+move_y[d],a.x+move_x[d]))move_monster(k,a.y+move_y[d],a.x+move_x[d]);
}

void monster_turn(){
	for(int k=0;k<MONSTERS && hp>0;k++){
		Monster& a=monsters[k];
		if(a.hp<=0)continue;
		int type=a.type;
		int distance=abs(py-a.y)+abs(px-a.x);
		for(int i=0;i<CURSES;i++)if(a.curse[i]>0)a.curse[i]--;
		if(monster_type[type].rank==SMALL && boss_at(cur_map)==type){ //睡在路上的小王
			if(!a.awake && max(abs(py-a.y),abs(px-a.x))<=5)wake(k);
			else if(!a.awake)continue;
			else if(distance>14){
				a.awake=false;
				a.hp=a.max_hp;
				end_cast(k);
				remove_called(k);
				hurt+=string(monster_type[type].name)+"看不到你,又回去睡覺了 ";
				play_music(now_song());
				continue;
			}
		}
		if(a.burn>0){
			a.burn--;
			int after=a.skill==-1?0:boss_skills[a.skill].after;
			if(after!=DIVE && after!=COUNTER && !is_shielded(k)){
				did(NEED_BURNS);
				hit_monster(k,burn_damage());
			}
			if(a.hp<=0 || a.type!=type)continue;
		}
		if(a.frozen>0){ //倒數也會停住
			a.frozen--;
			continue;
		}
		if(a.immune>0)a.immune--;
		if(a.fuse>0){
			if(--a.fuse==0)explode(k);
			else play_sound("倒數");
			continue;
		}
		bool sees=(is_boss(type) && !is_elite(type)) || (hidden==0 && distance<=(wearing(QUIET)?3:7));
		if((!sees && a.skill==-1) || !cast_turn(k))monster_act(k,sees);
	}
}

//======== 公平:王多丟的東西一定躲得掉 ========
//大王的用走的就躲得掉。終極王以上要留著位移技能,用掉了或資源不夠就會被打中
bool is_open(int y,int x){
	return inside(y,x) && (map[y][x]==0 || map[y][x]==PLAYER);
}

bool had_dash=false; //這場戰鬥有沒有過足夠的資源用位移。從來沒有過就不是沒留,不會被逼

//會的位移技能可以走幾格,一個位元是一種距離。要等很久的不算,now是只算現在就能用的
int dash_steps(bool now=false){
	int steps=0;
	if(limited(NO_DASH) || limited(NO_SKILL))return 0;
	for(int s=WEAPONS;s<SKILLS;s++){
		if(skills[s].step!=0 && skills[s].wait<=5 && has_skill(s) && skill_fits(s,weapon()) && (!now || cannot_use(s)==""))steps|=1<<abs(skill_step(s));
	}
	return steps;
}

//現在所有的攻擊,接下來8回合逃不逃得過。steps是0就只能用走的,不是0還可以用一次位移
bool can_escape(int steps=0){
	const int LOOK=8;
	static bool hit[LOOK+1][MAX][MAX],here[LOOK+1][2][MAX][MAX]; //here的第二格:位移用過了沒有
	memset(hit,0,sizeof(hit));
	memset(here,0,sizeof(here));
	for(int k=0;k<MONSTERS;k++){
		Monster& a=monsters[k];
		int time=max(a.time+a.frozen,1);
		if(a.hp<=0 || a.skill==-1 || time>LOOK || boss_skills[a.skill].damage==0 || (boss_skills[a.skill].area==CHASE && a.time>2))continue;
		for(int i=0;i<rows*cols;i++)if(danger[k][i/cols][i%cols]>0)hit[time][i/cols][i%cols]=true;
	}
	for(int i=0;i<BLASTS;i++){
		if(blasts[i].skill==-1 || blasts[i].time>LOOK)continue;
		for(int n=0;n<rows*cols;n++)if(blasts[i].area[n/cols][n%cols])hit[blasts[i].time][n/cols][n%cols]=true;
	}
	for(int i=0;i<SHOTS;i++){
		Shot s=shots[i];
		if(s.skill==-1)continue;
		Boss_skill& b=boss_skills[s.skill];
		for(int time=1;time<=LOOK && s.skill!=-1;time++){
			if(b.area==LOB || b.area==MINE){
				for(int y=max(s.y-b.size,0);y<=min(s.y+b.size,rows-1) && (b.area==MINE || time==s.time);y++){
					for(int x=max(s.x-b.size,0);x<=min(s.x+b.size,cols-1);x++)hit[time][y][x]=true;
				}
				continue;
			}
			hit[time][s.y][s.x]=true;
			for(int n=0;n<b.size && s.skill!=-1;n++){
				s.y+=s.dy;
				s.x+=s.dx;
				if(s.y<1 || s.y>rows-2 || s.x<1 || s.x>cols-2 || is_solid(map[s.y][s.x]))s.skill=-1;
				else hit[time][s.y][s.x]=true;
			}
		}
	}
	//一回合一回合往外走,只留下不會被打中的格子
	here[0][0][py][px]=true;
	for(int time=1;time<=LOOK;time++){
		bool any=false;
		bool walks=time>max(status[ROOT],status[STUN]);
		bool jumps=walks && time>status[SILENCE];
		for(int i=0;i<2*rows*cols;i++){
			int used=i/(rows*cols);
			int from_y=i%(rows*cols)/cols;
			int from_x=i%(rows*cols)%cols;
			if(!here[time-1][used][from_y][from_x])continue;
			if(!hit[time][from_y][from_x])here[time][used][from_y][from_x]=any=true;
			for(int d=0;d<4 && walks;d++){
				int y=from_y;
				int x=from_x;
				for(int n=1;n<=(steps==0?1:9) && is_open(y+move_y[d],x+move_x[d]);n++){
					y+=move_y[d];
					x+=move_x[d];
					if(hit[time][y][x])continue;
					if(n==1)here[time][used][y][x]=any=true;
					bool end=!is_open(y+move_y[d],x+move_x[d]); //前面有東西擋住,位移就停在這裡
					if(used==0 && jumps && ((steps>>n)%2==1 || (end && (steps>>n)>0)))here[time][1][y][x]=any=true;
				}
			}
		}
		if(!any)return false;
	}
	return true;
}

//3步內走不到8格就是自己躲進死路,不會幫忙拿掉丟過來的東西
bool in_dead_end(){
	bool found[7][7]={{false}};
	int total=0;
	found[3][3]=true; //角色在正中間
	for(int step=0;step<3;step++){
		bool old[7][7];
		memcpy(old,found,sizeof(old));
		for(int i=0;i<49*4;i++){
			int y=i/4/7+move_y[i%4];
			int x=i/4%7+move_x[i%4];
			if(!old[i/4/7][i/4%7] || !is_open(py+y-3,px+x-3) || found[y][x])continue;
			found[y][x]=true;
			total++;
		}
	}
	return total<8;
}

//王多丟的東西可不可以留著。終極王以上可以逼玩家用位移,但是最快6回合逼一次
bool is_fair(){
	static int last=0; //上一次逼玩家用位移是第幾回合
	if(can_escape() || in_dead_end())return true;
	int steps=0;
	for(int k=0;k<SUMMON;k++)if(monsters[k].hp>0 && monster_type[monsters[k].type].rank>=ULTIMATE)steps=dash_steps();
	if(steps==0 || !had_dash || (turns!=last && abs(turns-last)<6) || !can_escape(steps))return false;
	last=turns;
	return true;
}

//這回合剛丟出來的東西,躲不掉就一個一個拿掉,直到留出一條路。回傳還剩幾個
int thin_out(){
	int left=0;
	for(int i=SHOTS-1;i>=0;i--){
		Shot& s=shots[i];
		if(s.skill==-1 || s.time!=(boss_skills[s.skill].area==LOB?3:1))continue;
		if(is_fair())left++;
		else s.skill=-1;
	}
	return left;
}

//一回合的最後才加上王多丟的東西、記號和絕招的第二波,躲不掉的不加
void add_extras(){
	if(!had_dash)had_dash=dash_steps(true)!=0;
	for(int i=0;i<BLASTS;i++){
		Blast& b=blasts[i];
		if(b.skill!=-1 && (b.kind==ECHO || b.kind==FLIP) && b.time==b.first && !is_fair())b.skill=-1;
	}
	thin_out();
	for(int k=0;k<SUMMON;k++){
		Monster& a=monsters[k];
		int extra=a.extra;
		a.extra=0;
		if(a.hp<=0 || extra==0)continue;
		if(extra==2){
			int i=add_mark_blast(k);
			if(i!=-1 && !is_fair())blasts[i].skill=-1;
			continue;
		}
		string old_hurt=hurt;
		throw_more(k);
		for(int i=0;i<SHOTS;i++){ //跟照順序丟的一樣,這回合就開始算
			Shot& s=shots[i];
			if(s.skill!=-1 && s.time==(boss_skills[s.skill].area==LOB?4:0))s.time=boss_skills[s.skill].area==LOB?3:1;
		}
		if(thin_out()==0)hurt=old_hurt;
	}
}

void lose_hp(string name,int percent){
	int n=max(1,max_hp*percent/100);
	hp-=n;
	hurt+=name+in_color(" HP-"+number(n)+" ",12);
	play_sound("受傷");
	take_hit(PLAYER_ID,0,0,0xc060ff);
	add_words(py,px,"-"+number(n),13,14);
	paint(py,px,name=="燃燒"?"火":"毒");
}

//精靈燈每4回合自己攻擊最近的怪物
void familiar_turn(){
	int best=-1,nearest=6;
	for(int k=0;k<MONSTERS;k++){
		Monster& a=monsters[k];
		const int away=max(abs(a.y-py),abs(a.x-px)),after=a.skill==-1?0:boss_skills[a.skill].after;
		if(a.hp<=0 || !a.awake || away>=nearest || after==DIVE || after==COUNTER || is_shielded(k))continue;
		nearest=away;
		best=k;
	}
	if(best==-1)return;
	play_sound(element_name[LIGHT]);
	paint(monsters[best].y,monsters[best].x,"光",LIGHT);
	hit_monster(best,max(1,attack_power*4/5));
}

//角色做完一件事,換其他東西行動
void end_turn(){
	turns++;
	int before=hp;
	if(status[POISON]%3==1)lose_hp("毒發作",5);
	if(status[BURN]>0)lose_hp("燃燒",4);
	if(owed>0 && hp>0){ //慢慢扣的傷害,不會把你打倒
		const int n=(owed+2)/3;
		owed-=n;
		hp=max(hp-n,1);
		add_words(py,px,"-"+number(n),13,14);
	}
	for(int i=0;i<STATUSES;i++)if(status[i]>0)status[i]--; //要在怪物行動之前,剛中的狀態才不會馬上少一回合
	move_blasts();
	if(wearing(FAMILIAR) && turns%4==0 && hp>0)familiar_turn();
	monster_turn();
	if(hp>0)move_shots();
	if(hp>0)add_extras();
	if(pool[py][px]>0 && !wearing(WADE))lose_hp("踩到地上的液體",8);
	if(regrow>0 && hp>0){
		const int old=hp;
		cure(max_hp*4/100);
		if(hp>old)show_heal(old);
	}
	if(wearing(ANGEL) && turns%5==0 && hp>0)cure(max_hp/50);
	if(wearing(SPRING) && hp>0)heal(1);
	if(wearing(RENEW) && hp>0)heal(2);
	if(wearing(SUNMOON) && !is_day() && hp>0)heal(2);
	if(wearing(CLOCK) && turns%20==0 && hp>0){
		for(int k=0;k<MONSTERS;k++)if(monsters[k].hp>0 && max(abs(monsters[k].y-py),abs(monsters[k].x-px))<=6){
			paint(monsters[k].y,monsters[k].x,"停");
			control(k,1);
		}
	}
	if(++calm>=10 && wearing(WARD) && shell<max_hp/10){
		shell=max_hp/10;
		calm=0;
		paint(py,px,"盾");
	}
	charge++; //攻擊的時候變成-1,所以剛攻擊完是0
	if(!moved)walked=0;
	steady=!moved;
	moved=dashed=waited=casted=false;
	int* timers[10]={&guard,&boost,&hidden,&regrow,&barrier,&enchant_time,&revenge,&miracle,&rush,&drunk};
	for(int i=0;i<10;i++)if(*timers[i]>0)--*timers[i];
	for(int i=1;i<SWIFT;i++)if(buff_time[i]>0)buff_time[i]--;
	for(int i=0;i<SKILLS;i++)if(waiting[i]>0)waiting[i]--;
	if(eat_wait>0)eat_wait--;
	if(scar_time>0 && --scar_time==0)scar=0;
	for(int i=0;i<rows*cols;i++)if(pool[i/cols][i%cols]>0)pool[i/cols][i%cols]--;
	bool fighting=hp<before;
	for(int k=0;k<MONSTERS;k++)if(monsters[k].hp>0 && abs(monsters[k].y-py)+abs(monsters[k].x-px)<=6)fighting=true;
	if(!fighting && wearing(CAMPING))heal(3);
	bool long_fight=fighting; //王醒著就算還在打,離遠一點也一樣
	for(int k=0;k<MONSTERS;k++)if(monsters[k].hp>0 && monsters[k].awake && is_boss(monsters[k].type) && !is_elite(monsters[k].type))long_fight=true;
	fight_time=long_fight?fight_time+1:0;
	int gain=jobs[job].turn;
	if(gain>0)gain+=extra_energy/40;
	if(gain>0 || !fighting)add_energy(gain);
	for(int t=0;t<TASKS;t++){ //委託做到了就說一聲
		if(task_state[t]!=1 || tasks[t].kind==SWAP || !task_ready(t))continue;
		task_state[t]=2;
		message+=in_color(string(tasks[t].name)+"的委託做到了,可以回去拿謝禮! ",14);
	}
	if(duel!=-1){
		duel_turns++;
		if(limited(NO_HEAL))hp=min(hp,duel_hp);
		duel_hp=hp;
	}
	hp=max(hp,0);
}

//======== 換地圖 ========
//把第k隻怪物放在中央附近離角色夠遠的空地
void spawn_boss(int k,int type){
	for(int distance=k*2;distance<MAX;distance++){
		for(int y=1;y<rows-1;y++){
			for(int x=1;x<cols-1;x++){
				if(map[y][x]!=0 || max(abs(y-rows/2),abs(x-cols/2))!=distance || abs(y-py)+abs(x-px)<6)continue;
				spawn(k,type,y,x);
				monsters[k].awake=true;
				return;
			}
		}
	}
}

//地圖m的第k隻怪物會不會換成菁英怪,回傳是哪一隻小王或將軍,不會就是-1。沒打倒怪物就走出去再進來,結果都一樣,不能一直重來等牠出現
//乘37可以把每一隻分得很開,一張地圖最多2隻
int pick_elite(int m,int k){
	int home_boss=boss_at(m);
	int chance=(harder()+(orbs()<4?0:8+(orbs()-4)*7/3))*(wearing(LURE)?3:2)/2; //一張地圖平均有百分之幾隻:難度上升多少就是多少,打通四區以後再多8到15
	if(orbs()<ELITE_FROM || (home_boss!=-1 && !beaten[home_boss]) || (m*13+kills*11+k*37)%100>=chance/monsters_left[m])return -1;
	if(is_hunted() && (kills+k)%2==0)return GENERALS+(m*7+kills+k)/2%(NOBLE-GENERALS); //有一半是王城派來的將軍
	vector<int> list;
	for(int i=BOSSES;i<MENTORS;i++)if(monster_type[i].rank==SMALL && beaten[i] && i!=home_boss)list.push_back(i);
	return list.empty()?-1:list[(m*7+kills+k)%list.size()];
}

//這張地圖的王,還有在角色附近幾格以外隨機放怪物
void add_monsters(){
	memset(monsters,0,sizeof(monsters));
	memset(danger,0,sizeof(danger));
	int m=cur_map;
	int r=maps[m].region;
	int type=boss_at(m);
	if(m==DOJO)return;
	if(type!=-1 && !beaten[type] && !is_arena(m)){
		nearest_free(den_y,den_x);
		spawn(0,type,den_y,den_x);
	}
	if(type!=-1 && !beaten[type] && is_arena(m)){
		int k=0;
		spawn_boss(k++,type);
		if(partner_of(type)!=-1)spawn_boss(k++,partner_of(type));
		vector<int> friends; //打倒的終極王越多,來幫忙的小王越多
		for(int i=BOSSES;i<MENTORS;i++)if(monster_type[i].rank==SMALL && maps[find_map(monster_type[i].home)].region==min(r,REGIONS-2))friends.push_back(i);
		for(int i=0;i<(round_no>0?7:orbs())/HELPERS;i++)spawn_boss(k++,friends[(m+i)%friends.size()]); //第二輪一開始就全部都來
	}
	int full=has_thing(m,'M') || is_arena(m)?0:min(max(rows*cols/95,3),SUMMON-1);
	if(full>0 && (type!=-1 || m>DOJO))full=max(full/2,2); //小王的地盤和旁邊的小路怪物比較少
	//離開超過150回合,怪物就會全部回來
	if(monsters_left[m]==-1 || turns-left_turn[m]>150)monsters_left[m]=full;
	vector<int> list=region_monsters(r);
	for(int i=0,k=1;i<500 && k<=monsters_left[m] && k<SUMMON;i++){
		int y=1+rand()%(rows-2);
		int x=1+rand()%(cols-2);
		if(map[y][x]!=0 || abs(y-py)+abs(x-px)<7 || exit_distance(y,x)<3)continue;
		int elite=monsters_left[m]==full?pick_elite(m,k):-1; //打倒過任何一隻,就要等牠們全部回來才會再有
		int common=list[rand()%(m==find_map("起始森林")?1:list.size())]; //第一張地圖只有最弱的史萊姆
		if(is_hunted() && rand()%4==0)common=SOLDIERS+rand()%(GENERALS-SOLDIERS);
		spawn(k,elite!=-1?elite:common,y,x);
		k++;
	}
}

//走進地圖m的(y,x),y是-1就出現在傳送石旁邊。怪物重新出現,王的血補滿,系統會自動存檔
void enter_map(int m,int y,int x){
	left_turn[cur_map]=turns;
	cur_map=m;
	load_map();
	for(int i=0;i<rows*cols && y==-1;i++){
		if(map[i/cols][i%cols]!=PORTAL)continue;
		y=i/cols;
		x=i%cols;
	}
	if(!inside(y,x) || map[y][x]!=0)nearest_free(y,x); //指定的位置不能站就找最近的空地
	py=y;
	px=x;
	map[py][px]=PLAYER;
	unhurt=true;
	feather_used=had_dash=false;
	add_monsters();
	fountain_used=false;
	if(turns-left_turn[m]>100)gather_left[m]=wearing(GATHERER)?6:3;
	Terrain& ground=terrain[maps[m].type];
	message=maps[m].text!=NULL?maps[m].text:ground.calm!=NULL && at_peace(maps[m].region)?ground.calm:ground.text;
	cur_event=-1;
	if(m==DOJO)return;
	int type=boss_at(m);
	const bool roof=ground.border==WALL || ground.border==CLOUD || ground.dark || maps[m].region==REGIONS-1; //房子裡、雲上、山洞裡
	if(type==-1 && !has_thing(m,'M') && visited[m] && rand()%3==0 && place(EVENT,3,y,x)){ //走過的路有時候會發生事情
		do cur_event=rand()%EVENTS;
		while(roof && events[cur_event].outside);
	}
	if(!visited[m] && has_thing(m,'S'))message=in_color("解鎖了這裡的傳送石!靠近按J可以傳送。",11)+message;
	visited[m]=true;
	if(count(visited,visited+MAPS,true)==MAPS-1)unlock(28); //試煉場不算
	if(type!=-1 && monsters[0].hp>0){
		if(!is_arena(m))message="附近傳來打呼聲......有王在睡覺。"+message;
		else{
			message="你感覺到強大的氣息......是";
			for(int k=0;k<SUMMON;k++){
				if(monsters[k].hp<=0)continue;
				Monster_type& t=monster_type[monsters[k].type];
				message+=(k==0?"":"和")+string(rank_name[t.rank])+in_color(t.name,rank_color[t.rank]);
			}
			message+="!";
			play_music(now_song(),"強敵");
			if(maps[m].region==REGIONS-1)next_scene=maps[m].name;
		}
	}
	if(has_thing(m,'M'))home=m;
	need_save=true;
}

//所有的狀態和強化都消失
void clear_effects(){
	guard=boost=hidden=regrow=enchant_time=scar=scar_time=charge=streak=walked=riposte=0;
	rush=same=unlucky=calm=owed=drunk=follow=recent[0]=recent[1]=0;
	memset(buff_time,0,sizeof(buff_time));
	memset(status,0,sizeof(status));
}

//倒下後回到最後經過的小鎮,金幣少四分之一
void revive(){
	deaths++;
	const bool safe=wearing(INSURANCE);
	bool caught=false; //士兵或將軍在場,會把主角抬走。艾莉來搶人
	for(int i=0;i<SUMMON;i++)if(monsters[i].hp>0 && monsters[i].type>=SOLDIERS && monsters[i].type<NOBLE)caught=true;
	if(!safe)gold-=gold/4;
	clear_effects();
	hurt="";
	enter_map(home,-1,0);
	hp=max_hp;
	message=string(caught?"一個戴斗篷的人從士兵手上把你搶了回來":"你在安全的地方醒來")+(safe?",金幣一枚都沒有少":",金幣少了四分之一");
	play_music(now_song(),"復活");
}

//打開捷徑的門,門的兩邊都會記下來
bool open_door(int d){
	int m=neighbor(cur_map,d);
	if(!can_unlock(cur_map,d) && !wearing(LOCKSMITH)){
		message=wrong(string("門從另一邊鎖住了。從")+maps[m].name+"那邊才打得開");
		return false;
	}
	unlocked[cur_map][d]=unlocked[m][(d+2)%4]=true;
	Cell c=exit_cell(d);
	for(int k=-1;k<2;k++)map[c.y+(d%2)*k][c.x+(1-d%2)*k]=0;
	message=in_color("打開捷徑了! ",11)+"以後從這裡就能走到"+maps[m].name;
	play_sound("開寶箱");
	int n=0;
	for(int i=0;i<MAPS;i++)n+=count(unlocked[i],unlocked[i]+4,true);
	if(n>=20)unlock(33); //一條捷徑會記兩邊
	need_save=true;
	return true;
}

//離最近的怪物幾步,沒有就是99
int nearest_monster(){
	int best=99;
	for(int k=0;k<MONSTERS;k++)if(monsters[k].hp>0)best=min(best,abs(monsters[k].y-py)+abs(monsters[k].x-px));
	return best;
}

//有移動才回傳true
bool move_player(int d){
	if(status[ROOT]>0){
		message=wrong("你的腳被纏住了,還要"+number(status[ROOT])+"回合才能移動(空白鍵等待)");
		return false;
	}
	if(status[CONFUSE]>0)d=(d+2)%4;
	facing=d;
	int y=py+move_y[d];
	int x=px+move_x[d];
	if(inside(y,x)){
		if(map[y][x]==DOOR)message=can_unlock(cur_map,d) || wearing(LOCKSMITH)?"一扇上了鎖的門,按J可以從這邊打開":wrong("門從另一邊鎖住了");
		if(map[y][x]!=0)return false;
		int old_y=py,old_x=px;
		move_player_to(y,x);
		if(wearing(QUICK) && nearest_monster()>9 && inside(y+move_y[d],x+move_x[d]) && map[y+move_y[d]][x+move_x[d]]==0)move_player_to(y+move_y[d],x+move_x[d]);
		slide(PLAYER_ID,(old_x-px)*16,(old_y-py)*16,step_time(),2);
		return true;
	}
	//走出邊界就換到相鄰地圖的另一側
	int m=neighbor(cur_map,d);
	if(m==-1)return false;
	int r=maps[m].region;
	if(maps[cur_map].region!=r && orbs()<regions[r].need){
		message=wrong("結界擋住了往"+region_name(r)+"的路,要打碎"+number(regions[r].need)+"顆寶珠才會消失(已經打碎"+number(orbs())+"顆)");
		return false;
	}
	if(door_left(m)>0){
		message=wrong(door_text(m));
		return false;
	}
	int offset=d%2==0?px-cols/2:py-rows/2;
	Map_info& next=maps[m];
	enter_map(m,d==0?next.rows-1:d==2?0:next.rows/2+offset,d==1?0:d==3?next.cols-1:next.cols/2+offset);
	return true;
}

//自動走到(ty,tx),那一格站不上去就走到旁邊。有怪物靠近、受傷、有事情發生或按了別的鍵就停下來
void walk_to(int ty,int tx){
	int stop=map[ty][tx]==0?0:1; //離目標幾步就算到了
	for(int n=0;n==0 || !key_waiting();n++){
		int y=py,x=px;
		map[y][x]=0;
		flood(ty,tx);
		map[y][x]=PLAYER;
		int best=-1;
		for(int i=0;i<4;i++){
			int ny=y+move_y[i];
			int nx=x+move_x[i];
			if(!inside(ny,nx) || walk[ny][nx]==-1 || pool[ny][nx]>0 || danger_at(ny,nx)!=-1)continue;
			if(best==-1 || walk[ny][nx]<walk[y+move_y[best]][x+move_x[best]])best=i;
		}
		if(best==-1 && n==0)message=wrong("走不到那裡");
		if(best==-1 || walk[y][x]<=stop)return;
		if(n>0 && nearest_monster()<=5){ //怪物在附近的時候一次只走一步
			if(n>1)message="附近有怪物,停下來了";
			return;
		}
		int old_hp=hp;
		if(!move_player(best))return;
		end_turn();
		drew_map();
		if(pictures_ready)play_moves();
		else wait_time(15);
		if(hp<old_hp || message!="" || hurt!="" || status[STUN]>0)return;
	}
}

//自動走到d方向的出口
void auto_walk(int d){
	Cell goal=exit_cell(d);
	if(neighbor(cur_map,d)==-1 || map[goal.y][goal.x]==DOOR)message=wrong("那個方向沒有路");
	else walk_to(goal.y,goal.x);
}
