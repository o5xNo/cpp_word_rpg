//檢查遊戲的內容和規則,不會開視窗也不會有聲音:
//g++ test_map.cpp -static -o test_map.exe
//然後執行test_map.exe,大約一分鐘。改過data.h以後跑一次,全部正確最後會顯示OK
//測試用的存檔放在test_save資料夾,最後會刪掉,不會動到你的存檔
#define NO_WINDOW
#include <set>
bool open_window(){
	return true;
}
#define main game_main
#include "cpp_word_rpg.cpp"
#undef main

int failed=0;
void expect(bool ok,string what,int n=0){
	if(ok)return;
	failed++;
	if(failed<=30)cout<<"錯誤:"<<what<<" "<<n<<"  ("<<maps[cur_map].name<<")"<<endl;
}

//======== 假的玩家 ========
vector<int> typed;  //接下來會按的鍵,用完以後輪流按Enter和Esc
int pressed=0;
bool monkey=false;  //亂按的玩家
int monkey_key();
int shows=0;
bool watching=false;                //記下畫面上看得到的字
set<string> rows_seen,panels_seen;  //清單的每一列、右邊的詳細資料
string on_screen(int y,int x,int width){ //空格不算
	string text;
	for(int i=x;i<x+width;i++){
		wchar_t c=screen[y][i].Char.UnicodeChar;
		char letter[8]="";
		if((screen[y][i].Attributes&0x200) || c==' ')continue; //中文字的後半
		WideCharToMultiByte(CP_UTF8,0,&c,1,letter,8,NULL,NULL);
		text+=letter;
	}
	return text;
}
void check_stage();
int stages=0;                       //記憶水晶的舞台畫了幾次
int stop_after=-1,stop_talk=-1;     //記憶水晶演到第幾格、第幾句話的時候按Esc
void show(){
	if(pictures_ready && ++shows%(acting?100:10)==0)compose(); //每一格都畫太慢了
	if(acting){
		check_stage();
		stages++;
	}
	if(!watching)return;
	string panel;
	for(int y=2;y<27;y++){
		rows_seen.insert(on_screen(y,1,59));
		panel+=on_screen(y,62,37);
	}
	panels_seen.insert(panel);
}
void wait_time(int){}
bool key_waiting(){
	if(acting){ //看水晶的時候不能用掉亂數,有沒有動畫才會一樣
		if(stop_after>0)stop_after--;
		return stop_after==0;
	}
	return monkey && rand()%6==0;
}
int read_key(){
	if(acting && typed.empty()){
		if(stop_after!=0 && --stop_talk!=0)return 13;
		stop_after=stop_talk=-1;
		return KEY_ESC;
	}
	if(monkey && !acting)return monkey_key();
	if(!typed.empty()){
		int key=typed[0];
		typed.erase(typed.begin());
		return key;
	}
	if(++pressed>300000){
		cout<<"錯誤:有一頁離不開 "<<message<<endl;
		exit(1);
	}
	return pressed%3==0?KEY_ESC:13;
}

//隨便一張地圖,試煉場不算
int any_map(){
	const int m=rand()%(MAPS-1);
	return m+(m>=DOJO);
}

//======== 表格 ========
void check_tables(){
	set<string> skill_names,item_names,monster_names;
	for(int s=0;s<SKILLS;s++){
		expect(skill_names.insert(skills[s].name).second,string("兩個技能都叫")+skills[s].name);
		string shape=skills[s].shape; //每一列要一樣長,剛好有一個P
		size_t width=shape.find('/');
		expect(shape=="" || (width!=string::npos && count(shape.begin(),shape.end(),'P')==1 && (shape.size()+1)%(width+1)==0),string("攻擊範圍的圖形")+skills[s].name);
	}
	for(int n=2;n<LEARNS;n++){
		int times=0;
		for(int i=2;i<=LEVELS;i++)times+=level_gift[i].kind==LEARN && level_gift[i].value==n;
		expect(times==1,"職業的每個技能都要在一個等級學到",n);
	}
	for(int i=0;i<ITEMS;i++){
		expect(item_names.insert(items[i].name).second,string("兩件裝備都叫")+items[i].name);
		expect(item_from(i)!="???",string("找不到這件裝備:")+items[i].name);
	}
	for(int c=0;c<CHESTS;c++)expect(find_map(chests[c].map)!=-1,string("寶箱的地圖打錯了:")+chests[c].map);
	for(int i=0;i<PERSONS;i++)expect(find_map(persons[i].map)!=-1,string("人物的地圖打錯了:")+persons[i].map);
	for(int i=0;i<MONSTER_TYPES;i++){
		Monster_type& a=monster_type[i];
		expect(monster_names.insert(a.name).second,string("兩隻怪物都叫")+a.name);
		expect(a.rank==0 || a.rank==MENTOR || a.home[0]==0 || find_map(a.home)!=-1,string("王的地圖打錯了:")+a.name);
		istringstream text(a.skills);
		string name;
		while(text>>name){
			bool found=false;
			for(int s=0;s<BOSS_SKILLS;s++)found=found || name==boss_skills[s].name;
			expect(found,string(a.name)+"的招式打錯了:"+name);
		}
	}
}

//一個中文字是3個byte,在畫面上佔2格
void check_text(){
	string name=maps[0].name,half=name.substr(0,3);
	expect(text_width(name)==(int)name.size()/3*2 && text_width(in_color(name,200)+"ab")==text_width(name)+2,"文字的寬度");
	expect(fill_line(name,3)==half+" " && fill_line(half,5)==half+"   " && fill_line(in_color(name,200),2)=="\1\xC8"+half,"文字不能從中間切斷");
	expect(shorten("abc de fg  ",9)=="abc de fg" && shorten("abc de fg",8)=="abc de.." && shorten("abc de fg",7)=="abc..","清單上太長的字要從空格切斷");
	expect(in_color("a"+in_color("b",9)+"c",8)==in_color("a",8).substr(0,3)+in_color("b",9).substr(0,3)+in_color("c",8),"顏色裡面還有顏色");
	clear_screen();
	put_text(0,SCREEN_COLS-3,name,7);
	expect((screen[0][SCREEN_COLS-3].Attributes&0x100) && (screen[0][SCREEN_COLS-2].Attributes&0x200) && screen[0][SCREEN_COLS-1].Char.UnicodeChar==' ',"畫面邊緣不能只有半個字");
}

//======== 地圖 ========
//state 0是剛開始,1是王都倒了、人都見過了,2是捷徑也全開了
void check_maps(){
	for(int state=0;state<3;state++){
		new_game(1,state);
		if(state>0){
			memset(met,1,sizeof(met));
			for(int i=BOSSES;i<MENTORS;i++)beaten[i]=true;
		}
		if(state>1)memset(unlocked,1,sizeof(unlocked));
		for(int m=0;m<MAPS;m++){
			cur_map=m;
			load_map();
			expect(all_connected(),"有走不到的地方");
			const string name=maps[m].name;
			const int must[5][2]={{CASTLE,LAVA},{SUNKEN,HOUSE},{TEMPLE,PILLAR},{FOREST,TREE},{GRAVE,TOMB}}; //走進來時的訊息提到的東西
			for(int i=0;i<5;i++)if(maps[m].type==must[i][0]){
				bool seen=false;
				for(int k=0;k<rows*cols;k++)if(map[k/cols][k%cols]==must[i][1])seen=true;
				expect(seen,"訊息提到的東西要看得到:"+string(maps[m].name),must[i][1]);
			}
			const char* wet[9]={"湖","河","塘","瀑布","水道","水脈","水底","水上","黑水"};
			int water=0;
			bool need=false;
			for(int i=0;i<rows*cols;i++)water+=map[i/cols][i%cols]==POND || map[i/cols][i%cols]==LAVA;
			for(int i=0;i<9;i++)if(name.find(wet[i])!=string::npos)need=true;
			expect(!need || water>7,"名字裡有水,地圖上也要看得到水:"+name,water);
			for(int d=0;d<4;d++){
				if(neighbor(m,d)==-1)continue;
				expect(neighbor(neighbor(m,d),(d+2)%4)==m,"出口要走得回來",d);
				Cell c=exit_cell(d);
				expect(map[c.y][c.x]==(is_locked(m,d)?DOOR:0),"出口的門",d);
			}
			int found=0,want=0;
			for(int i=0;i<rows*cols;i++)found+=map[i/cols][i%cols]==CHEST;
			for(int c=0;c<CHESTS;c++)want+=chest_map(c)==m;
			expect(found==want,"寶箱的數量",found);
		}
	}
}

//從起點走得到每一張地圖,捷徑只能從打得開的那一邊過去
void check_world(){
	new_game(1,0);
	vector<bool> seen(MAPS);
	vector<int> list(1,find_map("起始森林"));
	seen[list[0]]=seen[DOJO]=true;
	for(size_t i=0;i<list.size();i++)for(int d=0;d<4;d++){
		const int m=neighbor(list[i],d);
		if(m==-1 || seen[m] || (is_locked(list[i],d) && !can_unlock(list[i],d)))continue;
		seen[m]=true;
		list.push_back(m);
	}
	for(int m=0;m<MAPS;m++)expect(seen[m],string("大地圖上走不到:")+maps[m].name);
	for(int m=0;m<MAPS;m++)expect(text_width(maps[m].name)<=12,string("地圖的名稱太長:")+maps[m].name);
	//大地圖的每一頁都放得下
	for(int r=0;r<REGIONS;r++){
		cur_map=0;
		while(maps[cur_map].region!=r)cur_map++;
		typed.push_back('m');
		open_big_map();
	}
}

//======== 技能 ========
//一塊空地,角色面向右邊,前面distance格有一隻打不死的怪物
void arena(int type,int distance=1){
	enter_map(find_map("鹿神之森"),10,10);
	duel=monster_type[type].rank==MENTOR?type-MENTORS:-1; //導師的實力要看是第幾階
	for(int k=0;k<MONSTERS;k++)monsters[k].hp=0;
	for(int i=0;i<SHOTS;i++)shots[i].skill=-1;
	for(int i=0;i<BLASTS;i++)blasts[i].skill=-1;
	memset(danger,0,sizeof(danger));
	memset(waiting,0,sizeof(waiting));
	clear_effects();
	for(int y=1;y<rows-1;y++)for(int x=1;x<cols-1;x++)map[y][x]=0;
	py=rows/2;
	px=cols/2;
	map[py][px]=PLAYER;
	facing=1;
	spawn(0,type,py,px+distance);
	monsters[0].hp=monsters[0].max_hp=1000000;
	monsters[0].awake=true;
	monsters[0].rest=99;
	hp=max_hp=1000000;
	energy=energy_max();
	crit=0;
	message=hurt="";
}

//怪物行動一次,但是不放招式
void let_monster_act(){
	monsters[0].rest=99;
	monster_turn();
	hp=max_hp;
}

void check_control(){
	const char* name[5]={"野狼","狼王","巨熊","古樹王","終焉魔王"};
	const int want[5]={4,4,4,2,2}; //終極王以上只有一半
	for(int i=0;i<5;i++){
		arena(find_type(name[i]));
		control(0,4);
		int still=0,immune=0;
		for(;monsters[0].frozen>0 && still<50;still++)let_monster_act();
		expect(still==want[i],string(name[i])+"不能動的回合",still);
		for(;immune<60;immune++){
			control(0,4);
			if(monsters[0].frozen>0)break;
			let_monster_act();
		}
		expect(immune==(i==0?0:want[i]*IMMUNE),string(name[i])+"免疫的回合",immune);
	}
	//一直控制也只能讓王停住四分之一的時間
	for(int i=2;i<4;i++){
		arena(find_type(name[i]));
		int still=0;
		for(int t=0;t<400;t++){
			control(0,1+rand()%4);
			still+=monsters[0].frozen>0;
			let_monster_act();
		}
		expect(still<=104,string(name[i])+"在400回合裡不能動的回合",still);
	}
}

void check_skills(){
	new_game(1,0);
	while(level<40)gain_exp(level_need());
	check_control();
	int wolf=find_type("野狼"),bear=find_type("巨熊"),mist=-1,bolt=-1;
	for(int s=0;s<SKILLS;s++){
		Skill& a=skills[s];
		if(a.passive!=0 || a.shape[0]==0)continue;
		Rule& r=rule_of(s);
		//攻擊技能一定要打得到前面某個距離的怪物
		bool reached=a.damage==0;
		for(int away=1;away<9 && !reached;away++){
			arena(wolf,away);
			use_skill(s);
			reached=monsters[0].hp<monsters[0].max_hp;
		}
		expect(reached,string("永遠打不到怪物:")+a.name);
		//繳械、重傷要有效果
		if(r.curse!=0){
			arena(bear);
			Monster& m=monsters[0];
			double before=r.curse==DISARM?strike(m,100):damage_to(a,m);
			m.curse[r.curse]=3;
			m.curse_power[r.curse]=r.curse_power;
			if(r.curse==DISARM)expect(strike(m,100)<before,string("繳械沒有效果:")+a.name);
			if(r.curse==WOUND && a.damage>0)expect(damage_to(a,m)>before,string("重傷沒有效果:")+a.name);
		}
		//HP低或目標虛弱的時候要更痛
		for(int i=0;i<2;i++){
			int when=r.tier[i].when;
			if(when!=LOW_LIFE && when!=WEAK_TARGET)continue;
			arena(bear);
			double before=base_damage(s,&monsters[0]);
			(when==LOW_LIFE?hp:monsters[0].hp)=1;
			expect(base_damage(s,&monsters[0])>before,string("分級效果沒有用:")+a.name);
		}
		if(r.curse==MARK+THUNDER && a.damage==0)mist=s;
		if(bolt==-1 && s>=WEAPONS && a.element==THUNDER && a.damage>0 && r.curse==0 && r.tier[0].when==0)bolt=s;
	}
	expect(mist!=-1 && bolt!=-1,"水霧或雷屬性的技能不見了");
	if(mist==-1 || bolt==-1)return;
	arena(bear);
	int dry=damage_to(skills[bolt],monsters[0]);
	attack(mist);
	expect(damage_to(skills[bolt],monsters[0])>=dry*3/2,"潮濕的怪物被雷打要更痛",damage_to(skills[bolt],monsters[0]));
}

//======== 職業 ========
void check_jobs(){
	set<int> kinds;
	int wolf=find_type("野狼");
	for(int j=0;j<JOBS;j++){
		new_game(1,j);
		kinds.insert(items[equip[0]].weapon);
		expect(attack_power>0 && hp==max_hp && hp>=8 && energy==energy_max()*jobs[j].start/100,string(jobs[j].name)+"的開始");
		for(int k=0;k<MONSTERS;k++)expect(monsters[k].hp<=0 || monsters[k].type==find_type("史萊姆"),"第一張地圖只有史萊姆,別的怪物對新角色太強",k);
		int s=JOB_SKILLS+j*LEARNS;
		expect(skills[s].passive==1 && passive_on(s) && slots[weapon()][0]==s+1 && !has_skill(s+2),string(jobs[j].name)+"的第一個技能");
		//打中怪物、被攻擊、等待的時候恢復資源
		arena(wolf);
		energy=0;
		use_skill(weapon());
		expect(energy==(jobs[j].full==0?0:jobs[j].hit),string(jobs[j].name)+"打中怪物恢復的資源",energy);
		energy=0;
		hurt_player("",1,-1,NONE,0);
		expect(energy==(jobs[j].full==0?0:jobs[j].hurt),string(jobs[j].name)+"被攻擊恢復的資源",energy);
		//花掉資源,吸血鬼花HP
		arena(wolf,9);
		int cost=skill_cost(s+1);
		use_skill(s+1);
		expect(cost>0 && (jobs[j].full==0?max_hp-hp:energy_max()-energy)==cost,string(jobs[j].name)+"用技能花的資源",cost);
		//熟練度學到的技能:武僧只用拳,別人不用拳
		for(int w=0;w<WEAPONS;w++)for(int n=1;n<=MASTER;n++){
			int learned=mastery_skill(w,n);
			expect((learned==-1)==(n%2==0 || (w==FIST)!=(j==MONK)) && (learned==-1 || skill_weapon(learned)==w),"熟練度學到的技能",n);
		}
		//導師教的技能一定要付得起,最貴的就是全部的資源
		for(int k=MASTER_SKILLS;k<ART_SKILLS && jobs[j].full>0;k++){
			int n=(k-MASTER_SKILLS)/STAGES,stage=(k-MASTER_SKILLS)%STAGES;
			if(n<JOBS && n!=j)continue;
			new_game(1,j);
			while(level<mentor_level[stage])gain_exp(level_need());
			update_stats();
			expect(skill_cost(k)<=energy_max(),string(jobs[j].name)+"付不起"+skills[k].name,skill_cost(k));
		}
	}
	expect((int)kinds.size()==JOBS,"每個職業一開始的武器都不一樣",kinds.size());
	//戒指和神格的格子:一開始只有兩個戒指、一個神格
	new_game(1,0);
	int ring[3],n=0;
	for(int i=0;i<ITEMS && n<3;i++)if(items[i].kind==6)ring[n++]=i;
	for(int i=0;i<3;i++){
		owned[ring[i]]=true;
		wear(ring[i]);
	}
	expect(count(equip,equip+WORN,ring[0])+count(equip,equip+WORN,ring[1])+count(equip,equip+WORN,ring[2])==2,"一開始只能戴兩個戒指");
	//換職業以後,舊職業的技能不會留著
	change_job(1);
	for(int w=0;w<WEAPONS;w++)for(int i=0;i<10;i++)expect(slots[w][i]==-1 || has_skill(slots[w][i]),"換職業還留著舊的技能",w);
}

//======== 強化、套裝、配方和改變打法的裝備 ========
//前n區的終極王倒下了
void beat_regions(int n){
	for(int i=BOSSES;i<MENTORS;i++)if(monster_type[i].rank==ULTIMATE && monster_type[i].home[0]!=0)beaten[i]=maps[find_map(monster_type[i].home)].region<n;
}
//把裝備i強化到現在的上限要多少金幣,回傳有多強
double full_upgrade(int i,double& price){
	price=0;
	for(upgrade[i]=0;upgrade[i]<upgrade_limit(i);upgrade[i]++)price+=upgrade_gold(i);
	const int n=upgrade[i];
	upgrade[i]=0;
	return items[i].kind==0?grown_attack(i,n):grown_life(i,n)+3*grown_defense(i,n);
}
//前面區域的裝備強化到上限,跟這一區的差不到5%,但是要花1.7倍以上的金幣。從後面拿到的也不能超過
void check_upgrades(){
	new_game(1,0);
	for(int r=0;r<REGIONS;r++){
		beat_regions(r);
		for(int k=0;k<5;k++){
			double own=0,own_price=0;
			for(int i=0;i<ITEMS;i++){
				double price,now;
				if(items[i].kind!=k || items[i].tier!=r || (now=full_upgrade(i,price))<=own)continue;
				own=now;
				own_price=price;
			}
			for(int i=0;i<ITEMS && own>0;i++){
				if(items[i].kind!=k)continue;
				double price;
				const double now=full_upgrade(i,price),plain=items[i].attack+items[i].life+3*items[i].defense;
				expect(now<=max(own*1.051,plain) && (items[i].tier>r || now>own*0.949),string(items[i].name)+"強化到上限跟這一區的裝備差太多",r);
				expect(items[i].tier>=r || price>own_price*1.7,string(items[i].name)+"強化到上限太便宜",r);
			}
		}
	}
	for(int i=0;i<ITEMS;i++)for(int n=0;n<9 && can_upgrade(i);n++){ //越前面的裝備等級越多,打倒終極王只會變高
		beat_regions(n%7);
		const int before=upgrade_limit(i);
		beat_regions(n%7+1);
		expect(upgrade_limit(i)>=before,string(items[i].name)+"的強化上限變低了",n);
	}
}

//穿齊才有效,少一件或裝備不算的比試都沒有
void check_suits(){
	set<string> used;
	for(int n=0;n<SUITS;n++){
		const int s=suit_skill(n);
		expect(suit_number(s)==n && new_arm_number(s)==-1,"套裝的招式編號",n);
		vector<int> pieces;
		istringstream names(suits[n].pieces);
		string name;
		while(names>>name){
			const int i=find_item(name);
			expect(i!=-1 && suit_of(i)==n && used.insert(name).second,string(suits[n].name)+"套裝沒有這一件:"+name);
			if(i!=-1)pieces.push_back(i);
		}
		new_game(1,n%JOBS);
		expect(suit_size(n)==(int)pieces.size() && suit_size(n)>1,string(suits[n].name)+"套裝有幾件",pieces.size());
		for(size_t k=0;k<pieces.size();k++){
			expect(!has_skill(s) && !passive_on(s) && cannot_use(s)!="",string(suits[n].name)+"套裝還沒穿齊",k);
			wear(pieces[k]);
		}
		expect(has_skill(s) && suit_worn(n)==suit_size(n) && passive_on(s)==(skills[s].passive>0) && (skills[s].passive==0 || has_trait[skills[s].trait]),string(suits[n].name)+"套裝穿齊了要有效");
		put_skill(s);
		put_skill(s);
		expect(count(slots[weapon()],slots[weapon()]+10,s)==(skills[s].passive==0),string(suits[n].name)+"套裝的招式要放進技能欄",s);
		wear(pieces.back()); //武器不能空著,所以拿下最後一件
		expect(!has_skill(s),string(suits[n].name)+"套裝拿下一件就沒有了");
	}
}

//配方要先達成條件。條件和礦石都夠了,鐵匠就會做
void check_recipes(){
	int recipes=0;
	for(int i=0;i<ITEMS;i++){
		Item& a=items[i];
		if(a.shop<RECIPE)continue;
		recipes++;
		new_game(1,0);
		expect(a.shop-RECIPE<REGIONS && a.amount>0 && !recipe_ready(i) && a.price>0,string("鐵匠的配方:")+a.name);
		if(a.need==NEED_KILLS)kills=a.amount;
		if(a.need==NEED_GOLD)gold=a.amount;
		if(a.need==NEED_WEAK)weak_hits=a.amount;
		if(a.need==NEED_QUESTS)quests=a.amount;
		if(a.need==NEED_SHOTS)shots_hit=a.amount;
		if(a.need==NEED_ELITE)elites=a.amount;
		if(a.need==NEED_MAPS)fill(visited,visited+a.amount,true);
		if(a.need==NEED_ARMS)for(int n=0;n<a.amount;n++)arm_hits[arm_item(n)]=999;
		if(a.need==NEED_CHESTS)fill(opened,opened+a.amount,true);
		if(a.need==NEED_WEAPONS)fill(hits,hits+a.amount,9999);
		if(a.need>=NEED_BLOCKS)deeds[a.need-NEED_BLOCKS]=a.amount;
		for(int k=BOSSES,n=0;k<MENTORS && n<a.amount && (a.need==NEED_SMALL || a.need==NEED_ULTIMATE);k++){
			if(monster_type[k].rank==(a.need==NEED_SMALL?SMALL:ULTIMATE) && monster_type[k].home[0]!=0)beaten[k]=true,n++;
		}
		if(a.need==NEED_BIG)for(int k=BOSSES,n=0;k<MENTORS && n<a.amount*2;k++)if(monster_type[k].rank==BIG)beaten[k]=true,n++;
		expect(recipe_ready(i),string("這個條件達不到:")+a.name+recipe_text(i));
	}
	expect(recipes>5,"配方太少",recipes);
	const int scarf=find_item("商人圍巾");
	for(int n=0;n<2;n++){ //第一次條件還沒達成
		new_game(1,0);
		gold=9999;
		ore=99;
		quests=n;
		typed.push_back(KEY_RIGHT);
		typed.push_back(KEY_RIGHT);
		typed.push_back(13);
		typed.push_back(KEY_ESC);
		open_smith();
		expect(owned[scarf]==(n==1) && (gold==9999)==(n==0),"請鐵匠做配方",n);
		typed.clear();
	}
}

//改變打法的裝備,效果要跟說明寫的一樣
void next_turn();
void check_styles(){
	const int wolf=find_type("野狼"),strong=EXTRA_SKILLS-JOBS*LEARNS+1; //戰士的猛擊
	struct Style{
		int trait;
		int* value; //要記住的事,NULL是沒有
		int amount;
		int normal,skill; //普通攻擊和技能的傷害是平常的百分之幾
	};
	int* frozen=&monsters[0].frozen;
	int* burn=&monsters[0].burn;
	Style list[]={{GLASS,NULL,0,130,130},{MERCY,NULL,0,90,90},{BRAWL,NULL,0,180,80},{OVERLOAD,NULL,0,100,130},{WINDUP,&charge,2,120,120},{WINDUP,&charge,99,150,150},
		{FLAWLESS,&streak,4,112,112},{FLAWLESS,&streak,99,130,130},{RUSH,&walked,0,90,90},{RUSH,&walked,3,130,130},{RIPOSTE,&riposte,1,160,160},{BERSERK,&hp,50,130,130},
		{SUNMOON,&turns,7,115,115},{SUNMOON,&turns,8,100,100},{ADVANTAGE,frozen,1,140,140},{KINDLE,burn,1,120,120},{PRISM,&last_element,FIRE,120,120},{PRISM,&last_element,NONE,100,100},
		{GIANT,NULL,0,190,100},{BLOOD,NULL,0,125,125},{MIXED,&last_kind,1,100,120},{MIXED,&last_kind,2,120,100},{LONER,NULL,0,112,112},{CROWD,NULL,0,105,105},
		{BIG_CAST,NULL,0,90,90},{SMALL_CAST,NULL,0,90,125},{SURGE,NULL,0,120,120},{RENEW,NULL,0,85,85},{REVENGE,&revenge,1,125,125},{REVENGE,&revenge,0,100,100},
		{BLITZ,&fight_time,19,120,120},{BLITZ,&fight_time,20,100,100},{ENDURANCE,&fight_time,10,103,103},{ENDURANCE,&fight_time,99,118,118},
		{OPENER,NULL,0,130,130},{OPENER,&monsters[0].hp,700000,100,100},
		{CHARGED,NULL,0,160,100},{CHARGED,&energy,8,100,100},{SPENDER,&gold,1000,100,120},{SPENDER,&gold,0,100,100},{FOLLOW,&follow,1,180,100},{FULL_LIFE,&hp,90,125,125},{FULL_LIFE,&hp,89,100,100},
		{KILL_RUSH,&rush,1,130,130},{ROTATION,NULL,0,120,120},{ROTATION,&recent[1],strong+1,120,100},{FEVER,&status[BURN],1,140,140},{FEVER,NULL,0,100,100},{LOW_ENERGY,&energy,0,125,125},{LOW_ENERGY,NULL,0,100,100},
		{OPEN_FIELD,NULL,0,115,115},{DRUNK,&drunk,1,130,130},{HELPFUL,&task_state[0],3,101,101},{ELEMENTAL,NULL,0,90,90},{NEUTRAL,NULL,0,115,115}};
	new_game(1,0);
	for(int n=0;n<(int)(sizeof(list)/sizeof(list[0]));n++)for(int k=0;k<2;k++){
		const int s=k==0?weapon():strong;
		int damage[2];
		for(int with=0;with<2;with++){
			arena(wolf);
			clear_effects();
			turns=last_element=0;
			update_stats();
			attack_power=1000;
			hp=max_hp=100;
			if(with && list[n].value!=NULL)*list[n].value=list[n].amount;
			has_trait[list[n].trait]=with==1;
			damage[with]=damage_to(skills[s],monsters[0]);
		}
		expect(damage[1]==damage[0]*(k==0?list[n].normal:list[n].skill)/100,"改變打法的裝備的傷害",list[n].trait*1000+damage[1]*100/damage[0]);
	}
	const int far_away[2]={1,3};
	for(int n=0;n<2;n++){
		arena(wolf,far_away[n]);
		update_stats();
		attack_power=1000;
		const int before=damage_to(skills[weapon()],monsters[0]);
		has_trait[SNIPER]=true;
		expect(damage_to(skills[weapon()],monsters[0])==before*(n==0?80:120)/100,"遠的目標比較痛",n);
	}
	const int hurt_trait[4]={HEAVY,GLASS,LIGHTFOOT,RECKLESS},lost[4]={90,115,105,115};
	for(int n=0;n<4;n++){
		arena(wolf);
		clear_effects();
		memset(has_trait,0,sizeof(has_trait));
		has_trait[hurt_trait[n]]=true;
		defense=0;
		hp=max_hp=1000;
		hurt_player("",100,-1,NONE,0);
		expect(hp==1000-lost[n],"受到的傷害",hurt_trait[n]*1000+1000-hp);
	}
	const int heal_trait[3]={0,MERCY,BERSERK},healed[3]={100,130,80};
	for(int n=0;n<3;n++){
		update_stats();
		has_trait[heal_trait[n]]=true;
		max_hp=1000;
		hp=1;
		cure(100);
		expect(hp==1+healed[n],"恢復的HP",hp);
	}
	//蓄力、連續移動、打倒怪物、不會被控制
	arena(wolf,9);
	clear_effects();
	for(int n=0;n<3;n++){
		rest();
		next_turn();
	}
	expect(charge==3 && walked==0,"等待的時候會蓄力",charge);
	move_player(1);
	next_turn();
	move_player(1);
	expect(walked==2,"連續移動了幾格",walked);
	use_skill(weapon());
	next_turn();
	expect(charge==0 && walked==0,"攻擊以後重新算",charge);
	update_stats();
	has_trait[FIRM]=has_trait[HARVEST]=true;
	memset(status,0,sizeof(status));
	add_status(STUN);
	add_status(CONFUSE);
	add_status(BLIND);
	expect(status[STUN]==0 && status[CONFUSE]==0 && status[BLIND]>0,"定心護腿擋得住的狀態");
	arena(wolf);
	waiting[strong]=5;
	update_stats();
	has_trait[HARVEST]=true;
	kill_monster(0);
	expect(waiting[strong]==2,"打倒怪物,技能少等幾回合",waiting[strong]);
	has_trait[BARGAIN]=true;
	expect(deal(100)==85,"商人圍巾的價格",deal(100));
	clear_effects();
}

//只有這一種特殊能力,站在一隻打不死的怪物旁邊
void only(int trait,int distance=1,int type=-1){
	arena(type==-1?find_type("野狼"):type,distance);
	clear_effects();
	memset(has_trait,0,sizeof(has_trait));
	has_trait[trait]=true;
	attack_power=300;
	defense=0;
	scar=beats=shell=miracle=revenge=0;
	hp=max_hp=1000;
}
void check_more_styles(){
	new_game(1,0);
	const int w=weapon(),strong=EXTRA_SKILLS-JOBS*LEARNS+1;
	//每一種能力都有裝備或套裝在用
	for(int t=REACH;t<GROW;t++){
		bool used=false;
		for(int i=0;i<ITEMS;i++)used=used || items[i].trait==t;
		expect(used,"沒有裝備用這個特殊能力",t);
	}
	//每種武器都有9把新的,練滿會學到自己的招式
	int kinds[FIST]={};
	for(int n=0;n<ARMS+NEW_ARMS;n++){
		const int i=arm_item(n),s=arm_skill(i);
		if(n>=ARMS)kinds[items[i].weapon]++;
		expect(s==(n<ARMS?EXTRA_SKILLS+n:new_arm_skill(n-ARMS)) && !has_skill(s),string("還沒練滿:")+items[i].name);
		arm_hits[i]=arm_need(i);
		expect(has_skill(s) && skill_fits(s,weapon()),string("練滿了要學會:")+items[i].name);
		arm_hits[i]=0;
	}
	for(int k=0;k<FIST;k++)expect(kinds[k]==NEW_ARMS/FIST,"每種武器的新武器一樣多",k);
	//普通攻擊的範圍
	for(int k=0;k<WEAPONS;k++){
		only(0);
		const int before=find_cells(shape_of(k),NONE).size();
		has_trait[REACH]=true;
		expect((int)find_cells(shape_of(k),NONE).size()>before,"多打1格",k);
		has_trait[WHIRL]=true;
		expect(find_cells(shape_of(k),NONE).size()==8 && power_of(k)==110,"周圍8格",k);
		only(FLYING);
		expect(find_cells(shape_of(k),NONE).size()==5 && power_of(k)==85 && shape_of(strong)==skills[strong].shape && power_of(strong)==skills[strong].damage,"往前飛5格",k);
	}
	only(SEASONS);
	set<int> seen;
	for(turns=0;turns<20;turns++)seen.insert(weapon_element());
	expect(seen.size()==4 && seen.count(NONE)==0,"四季的武器有四種屬性",seen.size());
	//打中怪物的時候
	only(GIANT);
	use_skill(w);
	next_turn();
	expect(cannot_use(w)!="","打完要隔1回合");
	next_turn();
	expect(cannot_use(w)=="","隔1回合就能再打");
	only(BLOOD);
	use_skill(w);
	expect(hp==970,"每次攻擊扣3%HP",hp);
	hp=1;
	use_skill(w);
	expect(hp==1,"不會把自己打倒",hp);
	only(GREED);
	gold=0;
	for(int n=0;n<100;n++){
		has_trait[GREED]=true; //練熟武器的時候會重新算身上的裝備
		use_skill(w);
	}
	expect(gold>10 && gold<100*(1+region_power(0,false)/10),"偷到金幣",gold);
	only(TEMPO);
	waiting[strong]=5;
	use_skill(w);
	expect(waiting[strong]==4,"技能少等1回合",waiting[strong]);
	only(RHYTHM);
	const int crits=deeds[NEED_CRITS-NEED_BLOCKS];
	for(int n=0;n<10;n++)use_skill(w);
	expect(deeds[NEED_CRITS-NEED_BLOCKS]==crits+2,"每第5次攻擊一定會暴擊",deeds[NEED_CRITS-NEED_BLOCKS]-crits);
	only(CRIT_HEAL);
	crit=100;
	hp=500;
	use_skill(w);
	expect(hp==520,"暴擊的時候恢復HP",hp);
	only(SPLASH);
	spawn(1,find_type("野狼"),py+1,px+2);
	monsters[1].hp=monsters[1].max_hp=1000000;
	use_skill(w);
	expect(monsters[0].max_hp-monsters[0].hp>0 && (monsters[0].max_hp-monsters[0].hp)/2==monsters[1].max_hp-monsters[1].hp,"旁邊的怪物也會受傷",monsters[1].max_hp-monsters[1].hp);
	only(BOUNTY,1,find_type("狼王"));
	const int hunted=damage_to(skills[w],monsters[0]);
	has_trait[BOUNTY]=false;
	expect(hunted==damage_to(skills[w],monsters[0])*13/10,"對小王的傷害",hunted);
	//用技能
	int free=0,again=0;
	for(int n=0;n<1000;n++){
		only(n%2==0?FREE_CAST:RECAST,9);
		use_skill(strong);
		if(n%2==0)free+=energy==energy_max();
		else again+=waiting[strong]==0 && energy==energy_max();
	}
	expect(free>40 && free<115 && again>60 && again<145,"不用消耗和不用等的機率",free*1000+again);
	only(EXTEND);
	int shout=0;
	while(skills[shout].name!=string("戰意"))shout++;
	use_skill(shout);
	expect(boost==skills[shout].boost+3,"提升傷害多2回合",boost);
	//恢復和受傷
	only(RENEW,9);
	hp=500;
	monsters[0].hp=0;
	end_turn();
	expect(hp==520,"每回合恢復2%HP",hp);
	only(OVERHEAL);
	cure(1000);
	expect(shell==150 && hp==1000,"多的HP變成護盾",shell);
	hurt_player("",100,-1,NONE,0);
	expect(shell==50 && hp==1000,"護盾先扣",shell);
	only(PATIENCE);
	rest();
	hurt_player("",100,-1,NONE,0);
	expect(hp==950,"等待的回合受傷少一半",hp);
	next_turn();
	hp=1000;
	hurt_player("",100,-1,NONE,0);
	expect(hp==900,"沒有等待就不會",hp);
	for(int with=0;with<2;with++){
		only(with==1?CALM:0);
		for(int n=0;n<9;n++)hurt_player("",1,-1,NONE,0,1);
		expect(scar==(with==1?2:SCAR_MAX),"易傷的層數",scar);
	}
	only(MIRACLE);
	hurt_player("",9999,-1,NONE,0);
	expect(hp==1 && miracle==100,"奇蹟留下1點HP",hp);
	hurt_player("",9999,-1,NONE,0);
	expect(hp<=0,"奇蹟不能連續發生",hp);
	int blocks=0;
	for(int n=0;n<1000;n++){
		only(AFTERIMAGE);
		dashed=n%2==0;
		hurt_player("",100,-1,NONE,0);
		if(dashed)blocks+=hp==1000;
		else expect(hp==900,"沒有位移就閃不開",hp);
	}
	dashed=false;
	expect(blocks>250 && blocks<350,"位移的那一回合閃開攻擊",blocks);
	only(REVENGE,9);
	hurt_player("",100,-1,NONE,0);
	for(int n=0;n<4;n++){
		next_turn();
		expect((revenge>0)==(n<3),"復仇有3回合",n);
	}
	//燃燒、控制、精靈
	only(TOXIC,9);
	monsters[0].burn=1;
	next_turn();
	expect(monsters[0].max_hp-monsters[0].hp==attack_power/2,"燃燒的傷害多一半",monsters[0].max_hp-monsters[0].hp);
	only(BIND);
	control(0,2);
	expect(monsters[0].frozen==3,"不能動的時間多1回合",monsters[0].frozen);
	only(FAMILIAR,3);
	turns=0;
	monsters[0].frozen=9;
	for(int n=0;n<4;n++)next_turn();
	expect(monsters[0].max_hp-monsters[0].hp==attack_power*4/5,"精靈每4回合攻擊一次",monsters[0].max_hp-monsters[0].hp);
	//走路和背包
	only(PHASE,9);
	const int old_x=px;
	map[py][px+1]=STONE;
	dash(3,false,false);
	expect(px==old_x+3,"位移技能穿過障礙",px-old_x);
	only(WADE,9);
	pool[py][px]=5;
	monsters[0].hp=0;
	end_turn();
	expect(hp==1000,"不會被地上的液體傷到",hp);
	Shot mine={};
	int hidden_turns=0;
	for(mine.time=1;mine.time<9;mine.time++)hidden_turns+=!mine_shown(mine);
	expect(hidden_turns>0,"陷阱平常會隱形",hidden_turns);
	has_trait[TRAP_EYE]=true;
	for(mine.time=1;mine.time<9;mine.time++)expect(mine_shown(mine),"隱形的陷阱一直看得到",mine.time);
	only(0);
	expect(carry_max()==CARRY_MAX && eat_time()==EAT_WAIT,"平常的背包");
	has_trait[BAG]=has_trait[QUICK_EAT]=true;
	expect(carry_max()==CARRY_MAX+3 && eat_time()==EAT_WAIT/2,"背包多帶3個、吃東西少等一半");
	//防禦和HP加到攻擊力,扣數值的裝備
	new_game(1,0);
	while(level<40)gain_exp(level_need());
	const int plain=attack_power;
	wear(find_item("山羊護腿"));
	expect(attack_power==plain+max_hp*3/100,"HP上限加到攻擊力",attack_power-plain);
	wear(find_item("皮褲"));
	wear(find_item("熔岩重鎧"));
	expect(attack_power==plain+defense*3/10 && defense>6,"防禦加到攻擊力",attack_power-plain);
	const int full=max_hp;
	wear(find_item("詛咒項鍊"));
	expect(max_hp<full && item_text(find_item("詛咒項鍊")).find("生命-25")!=string::npos && item_text(find_item("詛咒項鍊")).find("防禦-2")!=string::npos,"詛咒項鍊會扣生命",full-max_hp);
	clear_effects();
}

//第二次加的能力
void check_new_styles(){
	new_game(1,0);
	while(level<20)gain_exp(level_need());
	const int w=weapon(),strong=EXTRA_SKILLS-JOBS*LEARNS+1,wolf=find_type("野狼");
	//普通攻擊的打法
	const int kinds[5]={FOUR_WAYS,SWEEP,LOBBED,PIERCE,BACKHAND},cells[5]={8,5,9,6,6},power[5]={105,110,75,75,110};
	for(int n=0;n<5;n++){
		only(kinds[n]);
		expect((int)find_cells(shape_of(w),NONE).size()==cells[n] && power_of(w)==power[n] && shape_of(strong)==skills[strong].shape,"普通攻擊的範圍",n);
	}
	only(LUNGE,3);
	int x=px;
	use_skill(w);
	expect(px==x+2 && monsters[0].hp<monsters[0].max_hp && !dashed,"先往前衝再打",px-x);
	only(LUNGE);
	x=px;
	use_skill(w);
	expect(px==x && monsters[0].hp<monsters[0].max_hp,"怪物在旁邊就不用衝",px-x);
	for(int n=0;n<2;n++){
		only(HOP);
		x=px;
		status[ROOT]=n;
		use_skill(w);
		expect(px==x-1+n && monsters[0].hp<monsters[0].max_hp,"打完往後跳,腳動不了就不跳",n);
	}
	int far_away=0;
	for(int n=0;n<1000;n++){
		only(PUSH);
		x=monsters[0].x;
		use_skill(w);
		far_away+=monsters[0].x==x+2;
	}
	expect(far_away>250 && far_away<350,"把怪物打退",far_away);
	only(HOOKING,2);
	use_skill(1); //長槍打得到第2格
	expect(monsters[0].x==px+1,"把怪物拉過來",monsters[0].x-px);
	//暴擊
	only(BLEED);
	crit=100;
	use_skill(w);
	expect(monsters[0].burn==4,"暴擊會流血",monsters[0].burn);
	only(STACK_CRIT);
	const int crits=deeds[NEED_CRITS-NEED_BLOCKS];
	for(int n=0;n<11;n++)use_skill(w);
	expect(deeds[NEED_CRITS-NEED_BLOCKS]>crits && unlucky<10,"越來越容易暴擊",unlucky);
	only(CRIT_QUICK);
	crit=100;
	waiting[strong]=5;
	use_skill(w);
	expect(waiting[strong]==4,"暴擊讓技能少等1回合",waiting[strong]);
	int got[2];
	for(int n=0;n<2;n++){
		only(n==0?0:CRIT_ENERGY);
		crit=100;
		energy=20;
		use_skill(w);
		got[n]=energy;
	}
	expect(got[1]==got[0]+10,"暴擊多得到資源",got[1]-got[0]);
	only(SPREAD);
	spawn(1,wolf,py+1,px+2);
	monsters[1].hp=monsters[1].max_hp=1000000;
	monsters[0].burn=2;
	use_skill(w);
	expect(monsters[1].burn==4,"傳給旁邊的怪物",monsters[1].burn);
	only(CATCHER,3);
	hp=500;
	Shot flying={};
	flying.y=py;
	flying.x=px+1;
	shots[0]=flying;
	use_skill(w);
	expect(hp>=539 && hp<=541,"打掉東西恢復HP",hp);
	//傷害
	for(int n=0;n<2;n++){
		only(n==0?0:CHARGED);
		energy=50;
		use_skill(w);
		got[n]=energy;
	}
	expect(got[1]==got[0]-8,"普通攻擊用掉資源",got[1]-got[0]);
	int twice=0;
	for(int n=0;n<1000;n++){
		only(ENCORE);
		use_skill(strong);
		const int first=monsters[0].max_hp-monsters[0].hp;
		twice+=first>=300*skills[strong].damage/100*7/5;
	}
	expect(twice>140 && twice<270,"再打一次的機率",twice);
	only(SPENDER);
	gold=100;
	use_skill(strong);
	expect(gold==100-1-level/5,"丟出金幣",gold);
	use_skill(w);
	expect(gold==100-1-level/5,"普通攻擊不用丟金幣",gold);
	only(FOLLOW);
	use_skill(strong);
	expect(follow==1,"用完技能可以追擊");
	use_skill(w);
	expect(follow==0,"只有第一次");
	only(SINGLE);
	const int base=damage_to(skills[w],monsters[0]);
	for(int n=0;n<8;n++){
		expect(abs(damage_to(skills[w],monsters[0])-base*(100+min(n*5,25))/100)<=1,"一直用同一招",n);
		has_trait[SINGLE]=true;
		attack_power=300;
		use_skill(w);
		has_trait[SINGLE]=true; //練熟武器的時候會重新算身上的裝備
		attack_power=300;
	}
	only(KILL_RUSH);
	kill_monster(0);
	for(int n=0;n<6;n++){
		next_turn();
		expect((rush>0)==(n<5),"氣勢有5回合",n);
	}
	only(BURST);
	spawn(1,wolf,py,px+2);
	monsters[1].hp=monsters[1].max_hp=1000000;
	kill_monster(0);
	expect(monsters[1].max_hp-monsters[1].hp==attack_power,"爆炸的傷害",monsters[1].max_hp-monsters[1].hp);
	//保護自己
	for(int n=0;n<2;n++){
		only(WALLED,9);
		if(n==1)map[py-1][px-1]=STONE;
		hurt_player("",100,-1,NONE,0);
		expect(hp==(n==0?900:920),"旁邊有障礙物",hp);
	}
	only(WARD,9);
	monsters[0].hp=0;
	for(int n=0;n<10;n++)end_turn();
	expect(shell==100,"10回合沒被打中",shell);
	hurt_player("",150,-1,NONE,0);
	expect(shell==0 && hp==950 && calm==0,"護盾先扣",hp);
	only(SLOW_PAIN,9);
	monsters[0].hp=0;
	hurt_player("",100,-1,NONE,0);
	expect(hp==920 && owed==20,"兩成慢慢扣",hp);
	end_turn();
	expect(hp==913 && owed==13,"每回合扣一點",hp);
	hp=2;
	for(int n=0;n<9;n++)end_turn();
	expect(hp==1 && owed==0,"慢慢扣的不會把你打倒",hp);
	int dodged=0;
	for(int n=0;n<2000;n++){
		only(MOVING_DODGE);
		moved=n%2==0;
		hurt_player("",100,-1,NONE,0);
		if(moved)dodged+=hp==1000;
		else expect(hp==900,"沒有移動就閃不開",hp);
	}
	moved=false;
	expect(dodged>150 && dodged<250,"移動的時候閃開",dodged);
	only(SPORES);
	hurt_player("",100,0,NONE,0);
	expect(monsters[0].burn==4,"打中你的怪物會中毒",monsters[0].burn);
	only(REFLECT);
	guard=1;
	hurt_player("",100,0,NONE,0);
	expect(hp==1000 && monsters[0].max_hp-monsters[0].hp==attack_power,"擋下來再打回去",monsters[0].max_hp-monsters[0].hp);
	only(CAST_GUARD,9);
	use_skill(strong);
	hurt_player("",100,-1,NONE,0);
	expect(hp==925,"用技能的回合受傷比較少",hp);
	next_turn();
	hurt_player("",100,-1,NONE,0);
	expect(hp==900,"下一回合就沒有了",hp);
	only(CLOCK);
	turns=19;
	end_turn();
	expect(monsters[0].frozen==1,"每20回合停一下",monsters[0].frozen);
	only(ALL_RESIST);
	memset(equip+1,-1,sizeof(int)*(WORN-1));
	expect(resist(FIRE)==10 && resist(DARK)==10 && resist(NONE)==0,"六種屬性都少一成",resist(FIRE));
	int block=0,jump=0;
	while(skills[block].guard!=1 || skills[block].step!=0)block++;
	while(skills[jump].step==0 || skills[jump].cost<10)jump++;
	only(0);
	const int cost=skill_cost(jump),turns_to_wait=skill_wait(block);
	only(SHIELDING);
	use_skill(block);
	expect(guard==2 && skill_wait(block)==turns_to_wait+3,"格擋多1回合",guard);
	only(NIMBLE);
	expect(skill_cost(jump)==cost/2 && skill_cost(strong)>0,"位移技能的消耗",skill_cost(jump));
	only(CAMPING,9);
	hp=500;
	end_turn();
	expect(hp>=529 && hp<=531,"附近沒有怪物就休息",hp);
	//其他
	only(RECKLESS);
	level=30;
	experience=0;
	gain_exp(100);
	expect(experience==150,"經驗多五成",experience);
	only(SCRAP);
	ore=0;
	for(int n=0;n<200;n++){
		spawn(1,wolf,py+1,px);
		has_trait[SCRAP]=true;
		kill_monster(1);
	}
	expect(ore>20 && ore<65,"掉出礦石",ore);
	for(int n=0;n<2;n++){
		only(n==0?0:INSURANCE);
		gold=1000;
		revive();
		expect(gold==(n==0?750:1000),"倒下的時候掉金幣",gold);
	}
	only(FISHER,9);
	for(int n=0;n<200;n++){
		has_trait[FISHER]=true;
		gather_left[cur_map]=3;
		map[py-1][px]=n%3==0?POND:n%3==1?TREE:STONE;
		facing=0;
		gather();
		expect(message.find("得到")!=string::npos,"採集一定有收穫:"+message,n);
	}
	for(int e=0;e<EVENTS;e++)for(int c=0;c<2;c++){
		if(events[e].choice[c].chance==0)continue;
		for(int n=0;n<5;n++){
			only(LUCKY_EVENT,9);
			potion=ether=food=ore=5;
			gold=9999;
			cur_event=e;
			typed.clear();
			typed.push_back('1'+c);
			run_event(py,px+1);
			expect(message.find(events[e].choice[c].good_text)==0,string("一定有好事:")+events[e].name,c);
		}
	}
	new_game(1,0);
	clear_effects();
}

//======== 委託和特殊的人 ========
void clear_monsters();
//跟某張地圖的某個人說話
void visit(int i,int keys,const int* key){
	typed.clear();
	for(int n=0;n<keys;n++)typed.push_back(key[n]);
	talk_person(i);
	expect(typed.empty(),string("說話時按的鍵不對:")+persons[i].name,typed.size());
	typed.clear();
}
void check_tasks(){
	const int skip[4]={KEY_ESC,KEY_ESC,KEY_ESC,KEY_ESC};
	int regions_have[REGIONS]={};
	for(int t=0;t<TASKS;t++){
		Task& a=tasks[t];
		new_game(1,0);
		int who=-1;
		for(int i=0;i<PERSONS;i++)if(task_of(i)==t && persons[i].orbs==0)who=i;
		const int gift=find_item(a.gift),m=find_map(a.map),what=a.kind==SHOW || a.kind==SWAP?find_item(a.what):-1;
		expect(who!=-1 && gift!=-1 && m!=-1 && a.amount>0 && item_from(gift).find(region_name(maps[m].region))==0,string("委託的表格:")+a.name,t);
		if(who==-1 || gift==-1 || m==-1)continue;
		enter_map(m,-1,0);
		ore=food=potion=ether=feather=0;
		if(a.kind==SWAP){
			expect(what!=-1 && (items[what].shop>=0 && items[what].shop!=LUCKY_BAG),string("換掉以後買不回來:")+a.what);
			const int yes[4]={KEY_ESC,KEY_ESC,13,13};
			visit(who,2,skip);
			expect(!owned[gift],"沒有東西就不能換",t);
			owned[what]=true;
			ore=a.amount;
			upgrade[what]=2;
			equip[items[what].kind]=what;
			visit(who,3,yes+1);
			expect(owned[gift] && !owned[what] && upgrade[what]==0 && equip[items[what].kind]==-1 && ore==0 && task_state[t]==3,string("交換:")+a.gift);
			visit(who,1,skip);
			continue;
		}
		regions_have[maps[m].region]++;
		visit(who,2,skip);
		expect(task_state[t]==1 && !owned[gift],string("接下委託:")+a.note,task_state[t]);
		if(!task_ready(t)){
			next_turn();
			expect(task_state[t]==1,string("還沒做到:")+a.note);
			visit(who,1,skip);
		}
		if(a.kind==BRING)*stuff_of(a.what)=a.amount;
		if(a.kind==COUNT && a.need!=NEED_TASKS)deeds[a.need-NEED_BLOCKS]+=a.amount;
		for(int n=0,k=0;k<TASKS && a.need==NEED_TASKS && n<a.amount;k++)if(tasks[k].kind!=SWAP && k!=t)task_state[k]=3,n++;
		if(a.kind==HUNT)for(int n=0;n<a.amount;n++){
			int y=py,x=px;
			nearest_free(y,x);
			clear_monsters();
			spawn(0,find_type(a.what),y,x);
			hit_monster(0,99999);
		}
		if(a.kind==BEAT)beaten[find_type(a.what)]=true;
		if(a.kind==VISIT)visited[find_map(a.what)]=true;
		if(a.kind==SHOW)equip[items[what].kind]=what;
		if(a.kind==TELL)for(int i=0;i<PERSONS;i++)if(string(persons[i].name)==a.what){
			const int keys[3]={KEY_ESC,13,KEY_ESC};
			visit(i,3,keys);
		}
		clear_monsters();
		if(food+ore+feather+potion+ether>0 && a.kind!=BRING)food=ore=feather=potion=ether=0;
		hp=max_hp;
		next_turn();
		expect(task_state[t]==2,string("做到了要說一聲:")+a.note,task_now(t));
		const int before=need_now(0,NEED_TASKS),pay[2]={13,KEY_ESC};
		visit(who,a.kind==BRING?2:1,a.kind==BRING?pay:skip);
		expect(task_state[t]==3 && owned[gift] && need_now(0,NEED_TASKS)==before+1,string("委託的謝禮:")+a.gift);
		if(a.kind==BRING)expect(*stuff_of(a.what)==0,"東西要交出去",t);
	}
	for(int r=0;r<REGIONS;r++)expect(regions_have[r]>=3,"每一區的委託",r);
	//流浪商人、福袋姊姊和舊貨爺爺每一區都有,說過話還是在原地。每一家都有東西賣,福袋每一區多一種
	new_game(1,0);
	memset(met,1,sizeof(met));
	const char* names[3]={"流浪商人","福袋姊姊","舊貨爺爺"};
	for(int n=0;n<3;n++)for(int r=0;r<REGIONS;r++){
		int here=0;
		for(int i=0;i<PERSONS;i++)here+=string(persons[i].name)==names[n] && maps[find_map(persons[i].map)].region==r && person_here(i);
		expect(here==1,string(names[n])+"每一區都要有一個",r);
	}
	for(int r=0;r<REGIONS;r++){
		int goods=0,lucky=0;
		for(int i=0;i<ITEMS;i++){
			goods+=items[i].shop==TRADER+r;
			lucky+=items[i].shop==LUCKY_BAG && items[i].tier==r;
		}
		expect(goods>=2 && lucky==1,"流浪商人的東西太少",r*100+goods*10+lucky);
		gold=99999;
		typed.clear();
		for(int n=0;n<goods;n++)typed.push_back(13); //全部買光,店就會自己關
		open_shop(TRADER+r);
		for(int i=0;i<ITEMS;i++)expect(items[i].shop!=TRADER+r || owned[i],string("流浪商人賣的東西買不到:")+items[i].name);
	}
	enter_map(find_map("倒影迴廊"),-1,0);
	for(int n=0;n<2;n++){
		gold=n==0?0:full_gold[7]/3;
		typed.clear();
		typed.push_back(13);
		const int before=gold;
		open_lucky_bag();
		expect(gold<=before && (n==0 || gold<before || message.find("金幣")!=string::npos),"買福袋",gold);
	}
	int bags=0,left=1;
	for(;bags<2000 && left>0;bags++){
		gold=99999;
		typed.clear();
		typed.push_back(13);
		open_lucky_bag();
		left=0;
		for(int i=0;i<ITEMS;i++)left+=items[i].shop==LUCKY_BAG && !owned[i];
	}
	expect(bags>10 && bags<120,"把福袋的裝備都拿到要買幾個",bags);
	typed.clear();
}

//在這一區的商店往下按down次,再按keys,最後離開
//還有幾回合,-1是沒有這個狀態
int turns_left(const vector<State>& list,string name){
	for(size_t i=0;i<list.size();i++)if(list[i].name==name)return list[i].time;
	return -1;
}
//每回合剛好少1,到0就消失
void one_less(const vector<State>& before,const vector<State>& after){
	for(size_t i=0;i<before.size();i++){
		const State& a=before[i];
		if(a.time>0)expect(turns_left(after,a.name)==(a.time==1?-1:a.time-1),"狀態的回合數沒有剛好少1:"+a.name,a.time);
	}
}
//每種狀態都有圖標和說明、回合數是對的,滑鼠指到圖標才會畫出說明
void check_states(){
	new_game(1,0);
	only(BARRIER,2,find_type("鹿神"));
	memset(has_trait,1,sizeof(has_trait));
	Monster& m=monsters[0];
	m.hp=m.max_hp/3;
	control(0,4);
	m.rest=3;
	m.burn=5;
	for(int i=1;i<CURSES;i++)m.curse[i]=m.curse_power[i]=i+2;
	guard=boost=hidden=regrow=enchant_time=revenge=rush=drunk=charge=streak=walked=riposte=follow=same=unlucky=shell=scar=3;
	for(int i=1;i<SWIFT;i++)buff_time[i]=buff_power[i]=i+3;
	for(int i=1;i<STATUSES;i++)status[i]=i+1;
	enchant=FIRE;
	owed=50;
	scar_time=9;
	barrier=miracle=turns=0;
	fight_time=12;
	beats=4;
	vector<State> mine=player_states(),theirs=monster_states(0),all=mine;
	expect(mine.size()==34 && theirs.size()==13,"狀態的數量",mine.size()*100+theirs.size());
	all.insert(all.end(),theirs.begin(),theirs.end());
	turns=4; //晚上
	mine=player_states();
	all.insert(all.end(),mine.begin(),mine.end());
	m.awake=false;
	theirs=monster_states(0);
	all.insert(all.end(),theirs.begin(),theirs.end());
	m.awake=true;
	for(size_t i=0;i<all.size();i++)expect(has_picture(all[i].picture) && all[i].info!="" && to_wide(all[i].info).size()<200,"狀態沒有圖標,或說明太長:"+all[i].name);
	status[BLIND]=0; //看不到就不會列出來
	resize_back(1000,700); //畫面放在視窗的中間
	drew_map();
	mouse.x=-1;
	draw_window();
	const vector<unsigned> clean(back_dots,back_dots+back_w*back_h);
	expect(tips.size()==player_states().size()+monster_states(0).size(),"每個圖標都要有說明",tips.size());
	for(size_t i=0;i<tips.size();i++){
		const Tip t=tips[i];
		mouse.x=(int)(draw_x+(t.x+0.5)*draw_w/SCREEN_COLS);
		mouse.y=(int)(draw_y+(t.y+0.5)*draw_h/SCREEN_ROWS);
		draw_window();
		int changed=0,below=0;
		for(int n=0;n<back_w*back_h;n++)if(back_dots[n]!=clean[n]){
			changed++;
			below+=n/back_w>=mouse.y;
		}
		expect(changed>2000 && below==0,"滑鼠指到圖標沒有出現說明,或擋住了圖標:"+t.name,below);
		expect(t.x>=1 && t.x+2<=SCREEN_COLS,"圖標跑到畫面外面:"+t.name,t.x);
	}
	mouse.x=-1;
	draw_window();
	expect(equal(clean.begin(),clean.end(),back_dots),"滑鼠移開以後說明還在");
	memset(has_trait,0,sizeof(has_trait));
	has_trait[BLITZ]=has_trait[REVENGE]=has_trait[KILL_RUSH]=has_trait[DRUNK]=has_trait[SUNMOON]=true;
	guard=25; //不然王打中你,易傷又會重新開始算
	for(int t=0;t<20;t++){
		mine=player_states();
		theirs=monster_states(0);
		hp=max_hp=1000000;
		end_turn();
		one_less(mine,player_states());
		one_less(theirs,monster_states(0));
	}
	clear_effects();
}
//======== 清單上的文字 ========
string plain(string text){ //拿掉顏色記號和空格
	string result;
	for(size_t i=0;i<text.size();i++){
		if(text[i]=='\1')i++;
		else if(text[i]!=' ')result+=text[i];
	}
	return result;
}
//把一頁從上看到下,再按右鍵看下一個分頁。down是0就看完每一種裝備
void look_down(int tabs,int down){
	typed.clear();
	for(int t=0;t<tabs;t++){
		int count=down;
		for(int i=0;i<ITEMS && down==0;i++)count+=items[i].kind==t;
		typed.insert(typed.end(),count,KEY_DOWN);
		typed.push_back(KEY_RIGHT);
	}
	typed.push_back(KEY_ESC);
	rows_seen.clear();
	panels_seen.clear();
}
//用name開頭的那一列(或那一塊)裡面,要找得到完整的a和b
void expect_text(set<string>& seen,string page,string name,string a,string b=""){
	const string first=plain(name),one=plain(a),two=plain(b);
	for(set<string>::iterator i=seen.begin();i!=seen.end();++i){
		const size_t at=i->find(first);
		if((at==0 || (at==1 && (*i)[0]=='E')) && i->find(one)!=string::npos && i->find(two)!=string::npos)return;
	}
	expect(false,page+"的說明被切掉了:"+first+" "+one+" "+two);
}
void expect_panel(string page,int i){
	const int suit=suit_of(i);
	expect_text(panels_seen,page+"右邊",item_name(i),item_text(i),suit==-1?"":"穿齊:"+suit_effect(suit));
	if(items[i].kind==0)expect_text(panels_seen,page+"右邊",item_name(i),string("「")+skills[arm_skill(i)].name+"」",skill_info(skills[arm_skill(i)]));
}
//全部都有而且強化到上限,或是只有手上的武器
void own_all(bool yes){
	for(int i=0;i<ITEMS;i++){
		owned[i]=yes || i==equip[0];
		upgrade[i]=yes && can_upgrade(i)?upgrade_limit(i):0;
	}
	update_stats();
}
//每一件裝備在每一個清單上,數值和特殊能力都要完整,右邊的詳細資料一個字都不能少。要先讀好圖片,有圖片的清單比較窄
void check_lists(){
	new_game(1,0);
	for(int i=BOSSES;i<MENTORS;i++)beaten[i]=true;
	round_no=1; //第二輪的強化上限最高
	codex=watching=true;
	own_all(true);
	look_down(KINDS,0);
	open_equip();
	for(int i=0;i<ITEMS;i++){
		expect_text(rows_seen,"裝備頁",item_name(i),item_numbers(i,true),traits[items[i].trait].brief);
		expect_panel("裝備頁",i);
	}
	look_down(KINDS,0);
	open_codex();
	for(int i=0;i<ITEMS;i++)expect_text(rows_seen,"圖鑑",items[i].name,item_numbers(i,true),traits[items[i].trait].brief);
	look_down(1,ITEMS);
	open_smith();
	for(int i=0;i<ITEMS;i++)if(can_upgrade(i))expect_text(rows_seen,"鐵匠",item_name(i),item_numbers(i,true));
	look_down(5,SUITS);
	open_skill();
	for(int n=0;n<SUITS;n++)expect_text(rows_seen,"技能頁",suits[n].name,suits[n].pieces);
	own_all(false);
	look_down(KINDS,0);
	open_codex();
	for(int i=0;i<ITEMS;i++)expect(owned[i] || rows_seen.count(plain("???"+item_from(i)))>0,"圖鑑的來源被切掉了:"+item_from(i));
	look_down(3,ITEMS/2);
	open_smith();
	for(int i=0;i<ITEMS;i++){
		const bool recipe=items[i].shop>=RECIPE;
		if(!recipe && (items[i].shop<FORGE || items[i].shop>=COLLECTOR))continue;
		expect_text(rows_seen,"鐵匠",items[i].name,items[i].trait!=0?traits[items[i].trait].brief:item_numbers(i,true));
		expect_panel("鐵匠",i);
		const string most=number(items[i].amount);
		expect(!recipe || text_width(need_text[items[i].need][0]+most+"/"+most+need_text[items[i].need][1])<22,string("鐵匠的條件太長:")+items[i].name);
	}
	for(int k=0;k<LUCKY_BAG;k++){ //每一家店
		if(k==REGIONS)k=COLLECTOR;
		look_down(1,40);
		open_shop(k);
		for(int i=0;i<ITEMS;i++){
			if(items[i].shop!=k || owned[i])continue;
			expect_text(rows_seen,"商店",items[i].name,item_numbers(i,true),traits[items[i].trait].brief);
			expect_panel("商店",i);
		}
	}
	watching=false;
	typed.clear();
}

void shop_keys(int down,const int* keys,int count){
	typed.assign(down,KEY_DOWN);
	typed.insert(typed.end(),keys,keys+count);
	typed.push_back(KEY_ESC);
	open_shop(maps[cur_map].region);
	expect(typed.empty(),"商店的按鍵沒有用完",typed.size());
}
//礦石可以選要賣幾個,洗點捲軸只還手上這種武器的點數,裝備頁每一直排都是同一種格子
void check_shop(){
	new_game(1,0);
	const int price=3+maps[cur_map].region*3;
	const int some[5]={13,KEY_RIGHT,KEY_UP,KEY_DOWN,13},none[4]={13,KEY_LEFT,KEY_UP,KEY_ESC},most[4]={13,KEY_RIGHT,KEY_RIGHT,13},all[4]={13,KEY_DOWN,13,13};
	gold=0;
	ore=40;
	shop_keys(7,some,5);
	expect(ore==29 && gold==11*price,"賣11個礦石",ore);
	shop_keys(7,none,4);
	expect(ore==29 && gold==11*price,"按Esc就不賣礦石",ore);
	ore=15;
	shop_keys(7,most,4);
	expect(ore==0 && gold==26*price,"最多只能賣掉有的礦石",ore);
	ore=33;
	shop_keys(7,all,4); //賣光以後再按就不會再問
	expect(ore==0 && gold==59*price,"從1個再往下是賣掉全部",ore);
	const int w=weapon(),other=(w+1)%FIST,buy_one[1]={13};
	hits[w]=hits[other]=master_need[5]; //6級,各有6點
	points[w][0]=4;
	points[w][2]=points[other][1]=1;
	for(int n=0;n<3;n++){ //金幣不夠、洗好了、沒有點數可以洗
		gold=n==0?149:300;
		shop_keys(6,buy_one,1);
		expect(gold==(n==0?149:n==1?150:300) && used_points(w)==(n==0?5:0) && free_points(w)==(n==0?1:6) && used_points(other)==1,"洗點捲軸",n);
	}
	typed.assign(1,KEY_ESC);
	open_equip();
	for(int x=1;x<80;x+=20)expect(screen[20][x].Char.UnicodeChar==screen[19][x].Char.UnicodeChar,"裝備頁的上下兩格不是同一種",x);
	typed.clear();
}

//導師送的裝備,還有會成長的飾品
void check_presents(){
	for(int s=MASTER_SKILLS;s<ART_SKILLS;s++){
		int i=present_of(s);
		int n=(s-MASTER_SKILLS)/STAGES;
		expect(skills[s].passive==0 || skill_info(skills[s])!="" || i!=-1,string("沒有這件裝備,導師不能送:")+skills[s].name);
		if(i==-1)continue;
		new_game(1,n<JOBS?n:0);
		duel=n;
		duel_home=cur_map;
		mentor_stage[n]=(s-MASTER_SKILLS)%STAGES;
		leave_duel("");
		expect(owned[i] && !has_skill(s) && item_from(i)!="???",string("通過考驗要拿到")+items[i].name);
	}
	for(int i=0;i<ITEMS;i++){
		if(items[i].trait<GROW)continue;
		new_game(1,2);
		memset(equip+1,-1,sizeof(equip)-sizeof(equip[0]));
		equip[5]=i;
		update_stats();
		Growing& g=growings[items[i].trait-GROW];
		for(int n=0;n<4;n++){
			expect(n==0 || g.amount[n]>g.amount[n-1],string(items[i].name)+"的門檻要越來越高",n);
			if(g.need!=NEED_GOLD)continue;
			gold=g.amount[n]-1;
			bool before=wearing(g.trait[n]);
			gold++;
			expect(!before && wearing(g.trait[n]),string(items[i].name)+"到了門檻才有效",gold);
		}
	}
}

//======== 王的招式 ========
int red_cells(){
	int n=0;
	for(int y=0;y<rows;y++)for(int x=0;x<cols;x++)n+=danger_at(y,x)!=-1;
	return n;
}
int blasts_now(int kind){
	int n=0;
	for(int i=0;i<BLASTS;i++)n+=blasts[i].skill!=-1 && blasts[i].kind==kind;
	return n;
}
void next_turn(){
	hp=max_hp;
	hurt="";
	end_turn();
}
int move_named(string name){
	for(int s=0;s<BOSS_SKILLS;s++)if(name==boss_skills[s].name)return s;
	expect(false,"沒有這一招:"+name);
	return 0;
}
//讓離角色size格以內的地方3回合後爆炸
int burn_around(int size){
	int i=add_blast(0,ECHO,100,3,3);
	for(int y=1;y<rows-1;y++)for(int x=1;x<cols-1;x++)blasts[i].area[y][x]=abs(y-py)+abs(x-px)<=size;
	return i;
}

//紅色的格子只有第一回合和最後一回合看得到
void check_red_cells(){
	int wolf=find_type("狼王"),giant=find_type("石巨人"),stomp=move_named("踏地");
	for(int s=0;s<BOSS_SKILLS;s++){
		Boss_skill& b=boss_skills[s];
		if(b.area>=STANCE || b.area==CALL || b.wait==0)continue;
		arena(wolf,2);
		seen_skill[s]=false;
		if(b.area==RING){ //貼身是安全的,站遠一點
			map[py][px]=0;
			px-=max(0,b.size-1);
			map[py][px]=PLAYER;
		}
		if(!start_cast(0,s,true))continue;
		expect(red_cells()>0,string("第一回合看不到:")+b.name);
		for(int time=b.wait-1;time>0;time--){
			next_turn();
			expect(monsters[0].time==time && (red_cells()>0)==(time==1),string(time==1?"最後一回合看不到:":"中間不應該看到:")+b.name,time);
		}
		next_turn();
		expect(seen_skill[s] && (monsters[0].skill==-1 || (b.next&THEN)),string("倒數完沒有結束:")+b.name);
	}
	//狂暴的大王用你看過的招式就不畫範圍了
	seen_skill[stomp]=true;
	for(int angry=0;angry<2;angry++){
		arena(giant,2);
		if(angry)monsters[0].hp=100;
		start_cast(0,stomp,true);
		expect((red_cells()==0)==(angry==1),"狂暴的王才會藏起範圍",angry);
	}
}

//餘震炸同樣的地方,逆轉炸其他的地方,記號跟著腳步
void check_tricks(){
	int stomp=move_named("踏地");
	for(int n=0;n<2;n++){
		arena(find_type(n==0?"巨龍":"審判天使"),2);
		start_cast(0,stomp,true);
		char before[MAX][MAX];
		memcpy(before,danger[0],sizeof(before));
		while(monsters[0].skill!=-1){
			for(int i=0;i<SHOTS;i++)shots[i].skill=-1;
			next_turn();
		}
		expect(blasts_now(n==0?ECHO:FLIP)==1 && red_cells()>0,"沒有第二波",n);
		int same=0,other=0;
		for(int y=1;y<rows-1;y++)for(int x=1;x<cols-1;x++)if(can_burn(y,x))((before[y][x]>0)==(blasts[0].area[y][x]>0)?same:other)++;
		expect((n==0?other:same)==0,"第二波的位置",n);
		next_turn();
		expect(red_cells()==0,"第二波中間不應該看到",n);
		next_turn();
		expect(red_cells()>0,"第二波爆炸前要看到",n);
		bool inside_area=blasts[0].area[py][px]>0;
		next_turn();
		expect((hurt.find(n==0?"的餘震":"的逆轉")!=string::npos)==inside_area && blasts_now(n==0?ECHO:FLIP)==0,"第二波爆炸",n);
	}
	arena(find_type("九頭蛇"),2);
	start_cast(0,stomp,true);
	int most=0;
	while(monsters[0].skill!=-1){
		next_turn();
		most=max(most,blasts_now(MARKS));
	}
	expect(most==boss_skills[stomp].wait-1,"倒數的每一回合都要留記號",most);
	for(int i=0;i<4;i++)next_turn();
	expect(blasts_now(MARKS)==0,"記號要爆炸");
}

//照順序爆炸的大招:每一格都會炸到一次,爆炸的順序就是亮起來的順序
void check_orders(){
	for(int s=0;s<BOSS_SKILLS;s++){
		Boss_skill& b=boss_skills[s];
		if(b.after!=ORDER)continue;
		arena(find_type("狼王"),2);
		expect(start_cast(0,s,true),b.name);
		for(int y=1;y<rows-1;y++)for(int x=1;x<cols-1;x++){
			int n=0;
			for(int i=0;i<4;i++)n+=blasts[i].area[y][x];
			expect(!can_burn(y,x) || n==1,string("沒有分成四塊:")+b.name,n);
		}
		vector<int> flash,boom;
		for(int t=0;t<b.wait;t++){
			for(int i=0;i<b.count;i++){
				if(blasts[i].skill!=-1 && blasts[i].time==blasts[i].first)flash.push_back(i);
				if(blasts[i].skill!=-1 && blasts[i].time==1)boom.push_back(i);
			}
			next_turn();
		}
		expect(flash==boom && (int)flash.size()==b.count && monsters[0].skill==-1 && blasts_now(0)==0,string("順序不對:")+b.name);
	}
}

//王多加的東西不能讓人無路可逃。終極王可以逼你用位移技能,可是6回合最多一次
void check_fair(){
	int stomp=move_named("踏地"),giant=find_type("石巨人");
	arena(giant,2);
	monsters[0].skill=stomp;
	monsters[0].time=50;
	expect(can_escape(),"什麼都沒有的時候");
	burn_around(3);
	expect(!can_escape(),"3回合走不出4格");
	add_extras();
	expect(blasts_now(ECHO)==0,"躲不掉的要拿掉");
	burn_around(2);
	expect(can_escape(),"3回合走得出3格");
	add_extras();
	expect(blasts_now(ECHO)==1,"躲得掉的要留著");
	status[ROOT]=2;
	expect(!can_escape(),"被纏住就走不了");
	new_game(1,MONK);
	while(level<5)gain_exp(level_need());
	for(int n=0;n<2;n++){
		arena(n==0?find_type("古樹王"):giant,2);
		turns=1000;
		monsters[0].skill=stomp;
		monsters[0].time=50;
		int i=burn_around(3);
		expect(!can_escape() && can_escape(dash_steps()),"要用位移技能才逃得掉");
		expect(!is_fair(),"還沒有準備好位移技能");
		had_dash=true;
		expect(is_fair()==(n==0),"終極王以上才可以逼人用位移技能",n);
		if(n==1)continue;
		is_fair();
		turns+=5;
		expect(!is_fair(),"6回合內不能逼第二次");
		turns++;
		expect(is_fair(),"過了6回合又可以了");
		turns+=6;
		for(int y=1;y<rows-1;y++)for(int x=1;x<cols-1;x++)blasts[i].area[y][x]=abs(y-py)+abs(x-px)<=6;
		expect(!is_fair(),"用了位移也逃不掉");
	}
}

//======== 故事 ========
//站到地圖上的一樣東西旁邊按J
void use_thing(int tile){
	for(int i=0;i<rows*cols;i++)for(int d=0;d<4 && map[i/cols][i%cols]==tile;d++){
		const int y=i/cols+move_y[d],x=i%cols+move_x[d];
		if(!inside(y,x) || (map[y][x]!=0 && map[y][x]!=PLAYER))continue;
		move_player_to(y,x);
		facing=(d+2)%4;
		interact();
		return;
	}
	expect(false,"走不到旁邊",tile);
}
int count_tiles(int tile){
	int n=0;
	for(int i=0;i<rows*cols;i++)n+=map[i/cols][i%cols]==tile;
	return n;
}
//把第r區的這種王都打倒,像真的打贏一樣
void win(int r,int rank){
	for(int i=BOSSES;i<MENTORS;i++){
		if(monster_type[i].rank!=rank || monster_type[i].home[0]==0 || beaten[i] || maps[find_map(monster_type[i].home)].region!=r)continue;
		cur_map=find_map(monster_type[i].home);
		beat_boss(0);
	}
}

//日記和書:每一本都撿得到,撿起來就收進手記,再走進去就沒有了
void check_books(){
	new_game(1,0);
	for(int b=0;b<BOOKS;b++){
		const int m=find_map(books[b].map);
		expect(m!=-1 && book_at(m)==b && text_width(books[b].name)<=23 && !has_thing(m,'M'),string("日記的表格:")+books[b].name,b); //一張地圖只能有一本
		if(m==-1)continue;
		expect(b==0 || maps[m].region>=maps[find_map(books[b-1].map)].region,"手記要照區域的順序",b);
		for(int n=0;n<3;n++){
			map_seed=n;
			enter_map(m,-1,0);
			expect(count_tiles(BOOK)==1,string("地圖上要有一本:")+books[b].name,count_tiles(BOOK));
		}
		expect(map_things(m).find("書")!=string::npos && text_width(plain(map_things(m)))<=12,"大地圖上要寫哪裡有書:"+map_things(m),b);
		clear_monsters();
		need_save=false;
		use_thing(BOOK);
		expect(found_book[b] && count_tiles(BOOK)==0 && need_save,string("撿不起來:")+books[b].name,b);
		enter_map(m,-1,0);
		expect(count_tiles(BOOK)==0 && map_things(m).find("書")==string::npos,string("撿過的還在:")+books[b].name,b);
	}
	need_save=false;
	//手記裡看得到每一本,還沒撿到的不能先看
	for(int all=0;all<2;all++){
		for(int b=0;b<BOOKS;b++)found_book[b]=all;
		typed.assign(2,KEY_RIGHT);
		for(int b=0;b<BOOKS;b++){
			typed.push_back(13);
			if(all)typed.push_back(KEY_ESC); //合上
			typed.push_back(KEY_DOWN);
		}
		typed.push_back(KEY_ESC);
		rows_seen.clear();
		watching=true;
		open_bag();
		watching=false;
		expect(typed.empty(),"背包的手記",typed.size());
		for(int b=0;b<BOOKS;b++){
			const string name=plain(books[b].name),where=plain(string(all?maps[find_map(books[b].map)].name:region_name(maps[find_map(books[b].map)].region)));
			bool found=false;
			for(set<string>::iterator i=rows_seen.begin();i!=rows_seen.end();++i)found=found || (i->find(all?name:"???")!=string::npos && i->find(where)!=string::npos);
			expect(found,string("手記的清單:")+books[b].name,all);
		}
	}
	new_round();
	expect(found_book[0],"新的一輪也留著手記");
	new_game(1,0);
	expect(!found_book[0],"新的遊戲手記是空的");
}

//======== 記憶水晶 ========
//每畫一次舞台就看大家站在哪裡:不能走出舞台、站在牆上、穿過家具,或是兩個人疊在一起
void check_stage(){
	const string where=stage_name+" "+stage_when+" ";
	expect((int)actors.size()<=MOVERS,"演員太多了:"+where,actors.size());
	for(size_t i=0;i<actors.size() && pictures_ready;i++){
		const Actor& a=actors[i];
		if(a.hidden || a.flat || a.ghost || movers[i].leaving)continue;
		const bool on_stage=a.y>=0 && a.y<STAGE_H && a.x>=0 && a.x<STAGE_W;
		expect(on_stage,"走出舞台:"+where+a.name,a.y*100+a.x);
		if(a.thing || !on_stage)continue;
		bool boat=a.name.find("蛇頭")==0; //水裡只有蛇頭,其他人要在船上
		for(size_t k=0;k<actors.size();k++){
			const Actor& b=actors[k];
			if(k==i || b.hidden || b.flat || b.ghost || b.y!=a.y || movers[k].leaving)continue;
			const bool same=abs(b.x-a.x)*16<max((int)(pictures[find_picture(b.picture)].w*b.zoom/2),1);
			if(b.name=="渡船")boat=boat || same;
			else if(b.name!="大門" && b.name!="門" && (b.x==a.x || (b.thing && same)) && (!b.thing || b.up==0))expect(false,"疊在一起:"+where+a.name+"和"+b.name,a.y*100+a.x);
		}
		const int tile=stage_map[a.y][a.x];
		expect(tile==0 || (tile==POND && boat),"站在牆上或水裡:"+where+a.name,a.y*100+a.x);
	}
}

//劇本裡的每一個名字、動作、圖片、聲音、音樂都要找得到
void check_script(int n){
	const Memory& a=memories[n];
	const string stage=a.stage,letters="#TSWLPHG.",where=stage_name+" "+a.when+" ",actions=" 跳 抖 被打 出現 消失 倒下 跪下 轉身 上船 落地 發光 東張西望 翻跟斗 ";
	set<char> used;
	expect(stage.size()==STAGE_H*STAGE_W && find_map(a.look)!=-1 && find_song(a.song)!=-1 && text_width(a.when)<=30,"水晶的一幕:"+where,stage.size());
	for(size_t i=0;i<stage.size();i++){
		if(islower(stage[i]))used.insert(stage[i]);
		expect(islower(stage[i])?i%STAGE_W!=0:letters.find(stage[i])!=string::npos,"舞台的字母:"+where+stage[i],i);
	}
	istringstream cast(a.cast);
	string word;
	set<char> acted;
	while(cast>>word)acted.insert(word[0]);
	expect(used==acted,"舞台和演員對不起來:"+where,used.size()*100+acted.size());
	for(size_t i=0;i<actors.size();i++)expect(has_picture(actors[i].picture),"沒有這張圖片:"+where+actors[i].picture);
	istringstream steps(a.script);
	string step,part;
	while(getline(steps,step,'/')){
		size_t p=step.find(':');
		if(p!=string::npos){
			const string name=step.substr(0,p);
			bool here=name=="旁白" || name=="其他的頭";
			for(size_t i=0;i<actors.size();i++)here=here || actors[i].name==name;
			expect(here && text_width(step.substr(p+1))<=76*3,"這句話:"+where+step,text_width(step));
			continue;
		}
		istringstream parts(step);
		while(getline(parts,part,'&')){
			p=part.find_first_of(">=*");
			expect(p!=string::npos && p>0 && part.size()>p+1,"看不懂:"+where+part);
			if(p==string::npos || part.size()<=p+1)continue;
			const string name=part.substr(0,p),what=part.substr(p+1);
			bool ok=false;
			if(name=="畫面")ok=what=="搖" || what=="閃";
			else if(name=="等")ok=atoi(what.c_str())>0;
			else if(name=="音樂")ok=what=="無" || find_song(what)!=-1;
			else if(name=="聲音")for(int i=0;i<BLIPS;i++)ok=ok || (what==blips[i].name && what.size()>=3);
			else if(!find_actors(name).empty()){
				if(part[p]=='*')ok=effect_kind(what)!=-1;
				else if(part[p]=='='){
					const char end=what[what.size()-1];
					ok=end=='!' || end=='?' || end=='.' || actions.find(" "+what+" ")!=string::npos || (what.compare(0,3,"撲")==0?!find_actors(what.substr(3)).empty():has_picture(what));
				}
				else{
					ok=true;
					for(size_t i=0;i<what.size();i+=3)ok=ok && string("上下左右").find(what.substr(i,3))!=string::npos || (i==0 && (what.substr(0,3)=="快" || what.substr(0,3)=="慢"));
				}
			}
			expect(ok,"劇本打錯了:"+where+part);
		}
	}
}

unsigned game_sum();
void check_crystals(){
	new_game(1,0);
	for(int c=0;c<CRYSTALS;c++){
		const int m=find_map(crystals[c].map);
		expect(m!=-1 && crystal_at(m)==c && book_at(m)==-1 && !is_arena(m) && !has_thing(m,'M') && text_width(crystals[c].name)<=22,string("水晶的表格:")+crystals[c].name,c);
		if(m==-1)continue;
		expect(c==0 || maps[m].region>=maps[find_map(crystals[c-1].map)].region,"水晶要照區域的順序",c);
		for(int n=0;n<4;n++){
			map_seed=n==3?2026:n;
			enter_map(m,-1,0);
			expect(count_tiles(CRYSTAL)==1,string("地圖上要有一顆:")+crystals[c].name,count_tiles(CRYSTAL));
		}
		expect(map_things(m).find("晶")!=string::npos && text_width(plain(map_things(m)))<=12,"大地圖上要寫哪裡有水晶:"+map_things(m),c);
		clear_monsters();
		//有沒有圖片都要從頭演到尾,演完什麼都沒變。什麼時候按Esc都馬上停
		int whole=0;
		for(int n=0;n<(c%3==0?18:4);n++){
			pictures_ready=n!=1;
			stop_after=n>1 && n%2==0?whole/15*(n-1)/18:-1;
			stop_talk=n>1 && n%2==1?n/2:-1;
			typed.clear();
			const string old_message=message;
			drew_map();
			srand(7);
			const unsigned before=game_sum();
			const size_t shapes=drawings.size();
			const int old_view=view_y*100+view_x;
			const vector<int> old_props=props;
			srand(7);
			const int start=now_time;
			play_memory(c);
			if(n==0)whole=now_time-start;
			expect(n<2?whole>8000:now_time-start<whole && stop_after==-1 && stop_talk==-1,string("按Esc要馬上停:")+crystals[c].name,n);
			const unsigned after=game_sum();
			expect(before==after && message==old_message && view_y*100+view_x==old_view && props==old_props && !acting,string("看水晶不能改到遊戲:")+crystals[c].name,n);
			expect(drawings.size()==shapes && effects.empty(),string("看完要回到原來的畫面:")+crystals[c].name,n);
		}
		pictures_ready=true;
		need_save=false;
		pressed=1; //一直按Enter
		use_thing(CRYSTAL);
		expect(found_crystal[c] && count_tiles(CRYSTAL)==0 && need_save,string("撿不起來:")+crystals[c].name,c);
		enter_map(m,-1,0);
		expect(count_tiles(CRYSTAL)==0 && map_things(m).find("晶")==string::npos,string("撿過的還在:")+crystals[c].name,c);
	}
	for(int n=0;n<MEMORIES;n++){
		bool known=false;
		for(int c=0;c<CRYSTALS;c++)known=known || strcmp(crystals[c].name,memories[n].crystal)==0;
		expect(known,string("這一幕不知道是哪一顆:")+memories[n].crystal,n);
		set_stage(n);
		check_script(n);
	}
	//背包裡看得到每一顆,還沒撿到的不能先看
	pictures_ready=false;
	for(int all=0;all<2;all++){
		fill(found_crystal,found_crystal+CRYSTALS,all==1);
		typed.assign(3,KEY_RIGHT);
		for(int c=0;c<CRYSTALS;c++){
			typed.push_back(13);
			if(all)typed.push_back(KEY_ESC); //不看了
			typed.push_back(KEY_DOWN);
		}
		typed.push_back(KEY_ESC);
		rows_seen.clear();
		stages=0;
		watching=true;
		open_bag();
		watching=false;
		expect(typed.empty() && (stages>0)==(all==1),"背包的水晶",stages);
		for(int c=0;c<CRYSTALS;c++){
			const int m=find_map(crystals[c].map);
			const string name=plain(crystals[c].name),where=plain(string(all?maps[m].name:region_name(maps[m].region)));
			bool found=false;
			for(set<string>::iterator i=rows_seen.begin();i!=rows_seen.end();++i)found=found || (i->find(all?name:"???")!=string::npos && i->find(where)!=string::npos);
			expect(found,string("水晶的清單:")+crystals[c].name,all);
		}
	}
	pictures_ready=true;
	save_game(3);
	fill(found_crystal,found_crystal+CRYSTALS,false);
	expect(load_game(3) && count(found_crystal,found_crystal+CRYSTALS,true)==CRYSTALS,"存檔裡的水晶");
	new_round();
	expect(found_crystal[0],"新的一輪也留著水晶");
	new_game(1,0);
	expect(!found_crystal[0],"新的遊戲沒有水晶");
	map_seed=2026;
}

//跟第i個人(-1是村長)說話,一直按Enter,回傳畫面上看得到的字
string heard(int i){
	typed.assign(40,13);
	rows_seen.clear();
	watching=true;
	if(i==-1)talk_elder();
	else talk_person(i);
	watching=false;
	typed.clear();
	string seen;
	for(set<string>::iterator k=rows_seen.begin();k!=rows_seen.end();++k)seen+=*k;
	return seen;
}

//小鈴去了霧之鎮,森林裡就畫一封信
void check_letter(){
	for(int gone=0;gone<2;gone++){
		new_game(1,0);
		beaten[find_type("古樹王")]=gone;
		const int m=find_map("林間小路");
		enter_map(m,-1,0);
		int at=0,letters=0,people=0;
		while(at<rows*cols-1 && map[at/cols][at%cols]!=PERSON_TILE)at++; //第0個人就是她
		enter_map(m,at/cols,at%cols); //站到旁邊,畫面才看得到
		clear_monsters();
		drew_map();
		for(size_t i=0;i<drawings.size();i++){
			letters+=drawings[i].picture==find_picture("信");
			people+=drawings[i].picture==find_picture("小鈴");
		}
		expect(has_picture("信") && letters==gone && people==1-gone,"地圖上要畫人還是信",letters*10+people);
	}
}

//地圖上的擺設:圖片都有,每一個都真的畫在自己的地圖上,文字說幾個就是幾個,而且只是畫上去,不會改到地圖
int count_props(string map_name,string picture){
	new_game(1,0);
	enter_map(find_map(map_name),-1,0);
	int n=0;
	for(size_t k=0;k<props.size();k++)for(int c=0;c<rows*cols;c++)n+=sceneries[props[k]].picture==picture && has_prop(props[k],c/cols,c%cols);
	return n;
}
//宴會廳裡有幾格看得到倒下的血肉王庭
int fallen_cells(){
	int n=0;
	for(size_t k=0;k<props.size();k++)for(int c=0;c<rows*cols;c++)n+=string(sceneries[props[k]].picture)=="倒下的血肉王庭" && has_prop(props[k],c/cols,c%cols);
	return n;
}
string picture_of(int i){
	const string name=sceneries[i].picture;
	return name=="鐵軌"?"鐵軌直":name=="很像你的岩石"?jobs[job].name:name;
}
void check_scenery(){
	new_game(1,0);
	for(int i=0;i<SCENERIES;i++){
		const Scenery& s=sceneries[i];
		const Picture& p=pictures[find_picture(picture_of(i))];
		expect(find_map(s.map)!=-1 && p.w>0 && (s.tile==ON_TOP || (p.w<=max(s.w,1)*16 && p.h<=max(s.h,1)*16+14)),string("擺設的地圖或圖片:")+s.map+" "+s.picture,i); //最多比格子高一點
		expect(max(s.w,1)*max(s.h,1)==1 || is_alone(s),string("只有放一個的才能占好幾格:")+s.picture,i);
		expect(s.tile!=ON_TOP || (i>0 && is_alone(sceneries[i-1]) && string(sceneries[i-1].map)==s.map),string("要疊在前一個上面:")+s.picture,i);
	}
	for(int m=0;m<MAPS;m++)for(int seed=0;seed<3;seed++){
		new_game(1,0);
		map_seed=seed==0?2026:seed;
		enter_map(m,-1,0);
		const string before((char*)map,sizeof(map));
		drew_map();
		expect(before==string((char*)map,sizeof(map)),"擺設不能改到地圖",m);
		clear_monsters();
		for(size_t k=0;k<props.size() && map_seed==2026;k++){ //玩家只會看到2026這一組地圖
			const int i=props[k];
			int c=0;
			while(c<rows*cols && !has_prop(i,c/cols,c%cols))c++;
			expect(c<rows*cols,string("地圖上放不下:")+maps[m].name+" "+sceneries[i].picture,i);
			if(c==rows*cols)continue;
			for(int q=0;q<rows*cols;q++){
				const int tile=map[q/cols][q%cols];
				expect(sceneries[i].tile!=FLOOR || !has_prop(i,q/cols,q%cols) || (tile!=WALL && tile!=TREE && tile!=STONE && tile!=POND && tile!=LAVA),string("地上的東西不能放在牆上或水裡:")+sceneries[i].picture,q);
			}
			if(is_alone(sceneries[i]) && sceneries[i].tile!=FLOOR){ //樹燒掉、岩石打碎了就不見了
				const int tile=map[c/cols][c%cols];
				map[c/cols][c%cols]=0;
				expect(!has_prop(i,c/cols,c%cols),string("打碎了還在:")+sceneries[i].picture,i);
				map[c/cols][c%cols]=tile;
			}
			for(int d=0;d<4;d++)if(inside(c/cols+move_y[d],c%cols+move_x[d]) && map[c/cols+move_y[d]][c%cols+move_x[d]]==0){
				move_player_to(c/cols+move_y[d],c%cols+move_x[d]); //走到旁邊,黑暗的地方也看得到
				break;
			}
			if(abs(py-c/cols)+abs(px-c%cols)>1 && is_dark())continue;
			if(abs(py-c/cols)+abs(px-c%cols)>1){
				int y=c/cols,x=c%cols;
				nearest_free(y,x);
				move_player_to(y,x);
			}
			drew_map();
			bool seen=false;
			for(size_t n=0;n<drawings.size();n++)seen=seen || (drawings[n].picture!=-1 && (drawings[n].picture==find_picture(picture_of(i)) || (string(sceneries[i].picture)=="鐵軌" && drawings[n].picture==find_picture("鐵軌彎"))));
			expect(seen,string("畫面上看不到:")+maps[m].name+" "+sceneries[i].picture,i);
		}
		vector<Cell> old(spots,spots+SCENERIES); //讀檔以後還是在一樣的地方
		const vector<int> old_props=props;
		if(props.empty() || seed>0)continue;
		save_game(3);
		enter_map(m==0?1:0,-1,0);
		for(int i=0;i<3;i++)typed.push_back(KEY_DOWN);
		typed.push_back(13);
		open_saves(false);
		bool same=props==old_props && cur_map==m;
		for(size_t k=0;k<props.size() && same;k++)same=spots[props[k]].y==old[props[k]].y && spots[props[k]].x==old[props[k]].x;
		expect(same,"讀檔以後擺設不能換位置",m);
	}
	map_seed=2026;
	expect(count_props("封印之間","斷掉的鎖鏈")==7 && count_props("兔子洞","紅蘿蔔")==1 && count_props("避雨岩洞","一包乾柴")==1 && count_props("風蝕岩谷","很像你的岩石")==1 && count_props("雲梯斷崖","繩梯")==3 && count_props("枯井密道","岩壁上的門")==1,"擺設的數量要跟文字一樣");
	const int ships=count_props("沉船灣","擱淺的船"),chairs=count_props("宴會廳","倒下的椅子")*2; //一張圖片裡有兩張椅子
	expect(ships>10 && ships<20,"十幾艘船",ships);
	expect(chairs>100 && chairs<200,"一百多張椅子",chairs);
	for(int k=1;k<=12;k++)expect(count_props("黑暗長廊","國王的畫像"+number(k))==1,"十二張國王的畫像",k);
	expect(count_props("黑暗長廊","空的畫框")==1,"第十三張是空的");
	new_game(1,0); //血肉王庭打倒以後躺在宴會廳,到結局才變成灰
	enter_map(find_map("宴會廳"),-1,0);
	const int before=fallen_cells();
	monsters[0].hp=0;
	map[monsters[0].y][monsters[0].x]=0;
	beat_boss(0);
	const int falling=fallen_cells(); //動畫還沒演完
	after_turn();
	const int after=fallen_cells();
	enter_map(cur_map,-1,0);
	const int back=fallen_cells();
	beaten[ENDING]=true;
	enter_map(cur_map,-1,0);
	expect(before==0 && falling==0 && after==9 && back==9 && fallen_cells()==0,"倒下的血肉王庭什麼時候看得到",after*10+back);
}

//說的話要跟著發生的事改:魔王醒了、王倒下、結局以後,還沒拜託就做到的委託,還有安靜下來的地方
void check_words(){
	for(int n=0;n<LATERS;n++){
		Later& a=later_words[n];
		const string last=string(a.after)=="寶珠"?"古樹王":a.after; //最後才發生的事
		expect(find_type(last)!=-1,"改口的表格:"+last,n);
		new_game(1,0);
		for(int i=BOSSES;i<MENTORS;i++)beaten[i]=monster_type[i].home[0]!=0 && maps[find_map(monster_type[i].home)].region<REGIONS-1 && monster_type[i].name!=last;
		for(int after=0;after<2;after++){
			int here=0;
			beaten[find_type(last)]=after;
			for(int i=0;i<PERSONS;i++){
				if(string(persons[i].name)!=a.name || !person_here(i) || moved_on(i))continue;
				here++;
				met[i]=false; //他有委託的話,第二次開始只說委託
				memset(task_state,0,sizeof(task_state));
				expect((string(words_of(i))==a.text)==(after==1),string("改口的時候不對:")+a.name,after);
				expect((heard(i).find(string(a.text).substr(0,30))!=string::npos)==(after==1),string("沒有說出來:")+a.name,after);
			}
			expect(here==1,string("改口的人不在:")+a.name,here);
		}
	}
	for(int m=0;m<MAPS;m++){
		if(m==DOJO)continue;
		Terrain& ground=terrain[maps[m].type];
		for(int after=0;after<2;after++){
			new_game(1,0);
			memset(beaten,after,sizeof(beaten));
			enter_map(m,-1,0);
			const char* text=maps[m].text!=NULL?maps[m].text:after==1 && ground.calm!=NULL?ground.calm:ground.text;
			expect((after==0 && is_arena(m)) || message.find(text)!=string::npos,string("地圖上的字:")+maps[m].name+message,after);
			if(!has_thing(m,'E'))continue;
			expect((heard(-1).find("終於安靜下來了")!=string::npos)==(after==1),string("村長:")+maps[m].name,after); //第一次見面也一樣
		}
	}
	for(int t=0;t<TASKS;t++){
		Task& a=tasks[t];
		if(a.kind!=BEAT && a.kind!=VISIT && a.kind!=SHOW && a.need!=NEED_TASKS)continue;
		new_game(1,0);
		if(a.kind==BEAT)beaten[find_type(a.what)]=true;
		if(a.kind==VISIT)visited[find_map(a.what)]=true;
		if(a.kind==SHOW)equip[items[find_item(a.what)].kind]=find_item(a.what);
		for(int k=0;k<TASKS && a.need==NEED_TASKS;k++)if(tasks[k].kind!=SWAP && k!=t)task_state[k]=3;
		for(int i=0;i<PERSONS;i++){
			if(task_of(i)!=t || persons[i].orbs!=0)continue;
			enter_map(find_map(a.map),-1,0);
			const string seen=heard(i),ask=a.ask;
			expect(task_state[t]==3 && owned[find_item(a.gift)] && seen.find(ask.substr(ask.rfind('/')+1,12))==string::npos && seen.find(ask.substr(0,12))!=string::npos
				&& (seen.find("你已經")!=string::npos)==(a.kind==BEAT || a.kind==VISIT),string("已經做到的委託:")+a.name,task_state[t]);
		}
	}
}

//寶珠:第二顆碎掉以後王城才派人出來,全部碎掉以後魔王才醒來
void check_story(){
	const char* known[]={"開始","2顆寶珠","7顆寶珠","結局","新的一輪"}; //其他的是王的名字,或是最後一區的地圖
	for(int i=0;i<SCENES;i++){
		const string name=scenes[i].name;
		const int m=find_map(name);
		expect(count(known,known+5,name)==1 || find_type(name)!=-1 || (m!=-1 && maps[m].region==REGIONS-1 && is_arena(m)),"沒有人會演這一段:"+name);
	}
	new_game(1,0);
	for(int r=0;r<REGIONS;r++){
		expect(orbs()==r && is_hunted()==(r>=2 && r<7),"士兵什麼時候出來",r);
		expect(region_name(REGIONS-1)==(r<7?"王城":"魔王城") && region_name(0)==regions[0].name,"王城的名字",r);
		int soldiers=0,generals=0;
		for(int m=0;m<MAPS;m++){
			if(m==DOJO)continue;
			enter_map(m,-1,0);
			for(int k=0;k<MONSTERS;k++){
				Monster& a=monsters[k];
				if(a.hp<=0 || a.type<SOLDIERS)continue;
				(a.type<GENERALS?soldiers:generals)++;
				expect(!is_arena(m) && !has_thing(m,'M') && a.hp<region_power(maps[m].region,false,a.type<GENERALS?0:SMALL)*3 && worth(a.type)>0,string("士兵的數值:")+monster_type[a.type].name,a.hp);
			}
			kills++;
		}
		expect((soldiers>40 && soldiers<250)==(r>=2 && r<7) && (generals>0)==(r>=2 && r<7),"士兵和將軍的數量",soldiers*1000+generals);
		//同一個人只會在一個地方。已經離開的地方留下一封信,看過就沒有了
		const char* friends[4]={"小鈴","洛伊","艾莉","墨菲"};
		for(int n=0;n<4;n++){
			int places=0;
			for(int i=0;i<PERSONS;i++)places+=string(persons[i].name)==friends[n] && person_here(i) && !moved_on(i);
			expect(places==1,string("同一個人只能在一個地方:")+friends[n],r*10+places);
		}
		for(int i=0;i<PERSONS;i++){
			const string name=persons[i].name;
			expect(moved_on(i)==(count(friends,friends+4,name)>0 && persons[i].orbs<r),"留下信:"+name,r*1000+i);
			if(name!="艾莉" || persons[i].orbs!=6 || r<6)continue;
			const string seen=heard(i);
			expect(seen.find("只剩最後一顆了")!=string::npos && (seen.find("你走得太快了")!=string::npos)==(r==7) && person_here(i)==(r==6),"艾莉在第七區說的話",r);
			met[i]=false;
		}
		for(int rank=SMALL;rank<=BIG;rank++)win(r,rank);
		next_scene="";
		win(r,ULTIMATE);
		if(r==REGIONS-1)continue;
		expect((next_scene.find("顆寶珠")!=string::npos)==(r==1 || r==6),"打碎寶珠以後的劇情:"+next_scene,r);
		if(r!=1)continue;
		typed.assign(30,13); //Esc會跳過整段
		rows_seen.clear();
		watching=true;
		after_turn();
		watching=false;
		typed.clear();
		string seen;
		for(set<string>::iterator i=rows_seen.begin();i!=rows_seen.end();++i)seen+=*i;
		expect(seen.find("沼澤的霧一下子")!=string::npos && seen.find("派將軍和士兵出去")!=string::npos && next_scene=="","兩段劇情都要演");
	}
	//最後一區:肉球大王倒了,魔王的門才打開
	new_game(1,0);
	const int throne=find_map("魔王的寶座"),party=find_map("宴會廳");
	for(int i=BOSSES;i<MENTORS;i++)if(monster_type[i].home[0]!=0 && maps[find_map(monster_type[i].home)].region<REGIONS-1)beaten[i]=true;
	expect(door_left(throne)==1 && door_left(party)==1 && goal_text().find(region_name(REGIONS-1))!=string::npos,"最後一區的門"+goal_text(),door_left(throne)*10+door_left(party));
	win(REGIONS-1,SMALL);
	expect(door_left(party)==0 && door_left(throne)==1 && goal_text().find("血肉王庭")!=string::npos,"宴會廳的門"+goal_text(),door_left(party));
	enter_map(party,-1,0);
	expect(next_scene=="宴會廳" && monsters[0].type==find_type("血肉王庭"),"走進宴會廳:"+next_scene);
	win(REGIONS-1,BIG);
	expect(door_left(throne)==0 && next_scene=="血肉王庭" && goal_text().find("終焉魔王")!=string::npos,"王座的門"+goal_text(),door_left(throne));
	enter_map(throne,-1,0);
	expect(next_scene=="魔王的寶座","走進王座:"+next_scene);
	next_scene="";
	//貪心的貴族:倒數完還在的會回到血肉王庭身上,讓牠回血。打倒牠們不算經驗
	arena(find_type("血肉王庭"),4);
	expect(start_cast(0,move_named("分家產"),true),"分家產");
	expect(count_called(0,NOBLE)==3,"叫出來的貴族",count_called(0,NOBLE));
	const int before=experience,old=level;
	for(int k=1;k<MONSTERS && count_called(0)>1;k++)if(monsters[k].hp>0 && monsters[k].type==NOBLE)hit_monster(k,9999999);
	expect(count_called(0)==1 && experience==before && level==old,"打倒貴族沒有經驗",experience-before);
	monsters[0].hp/=2;
	const int hurt_hp=monsters[0].hp;
	while(monsters[0].skill!=-1)next_turn();
	expect(count_called(0)==0 && monsters[0].hp>hurt_hp,"貴族回到王的身上",monsters[0].hp-hurt_hp);
	//倒在士兵或將軍面前,有人會把主角搶回來
	for(int n=0;n<3;n++){
		arena(n==0?find_type("史萊姆"):n==1?SOLDIERS:GENERALS,4);
		revive();
		expect((message.find("戴斗篷的人")!=string::npos)==(n>0) && message.find("金幣少了四分之一")!=string::npos && cur_map==home,"倒下以後:"+message,n);
	}
	//最後一區只有一隻大王,門後面是終焉王
	for(int n=0;n<2;n++){
		enter_map(find_map(n==0?"綠葉鎮":"魔王城門"),-1,0);
		typed.assign(1,KEY_ESC);
		rows_seen.clear();
		watching=true;
		open_big_map();
		watching=false;
		int many=0,one=0;
		for(set<string>::iterator i=rows_seen.begin();i!=rows_seen.end();++i){
			many+=i->find("四隻大王都倒下")!=string::npos;
			one+=i->find("大王倒下,終焉王")!=string::npos;
		}
		expect(many==1-n && one==n,"大地圖的說明",many*10+one);
	}
	clear_monsters();
}

//放完招的2回合破綻、走得過去的王、戰鬥中吃東西、復活羽毛
void check_fight_rules(){
	int stomp=move_named("踏地"),giant=find_type("石巨人");
	new_game(1,0);
	arena(giant);
	start_cast(0,stomp,true);
	while(monsters[0].skill!=-1)next_turn();
	for(int n=0;n<2;n++){
		for(int i=0;i<BLASTS;i++)blasts[i].skill=-1;
		int x=monsters[0].x;
		next_turn();
		expect(hp==max_hp && x==monsters[0].x,"破綻的時候不會動也不會打人",n);
	}
	arena(giant,4); //隔著一面牆,王要繞過來
	for(int y=py-3;y<=py+3;y++)map[y][px+3]=METEOR;
	int best=99;
	for(int i=0;i<200;i++){
		monsters[0].rest=5;
		monsters[0].turn=0;
		monster_act(0,true);
		best=min(best,abs(monsters[0].y-py)+abs(monsters[0].x-px));
	}
	expect(best==1,"王要會繞路",best);
	arena(giant,2);
	potion=5;
	for(int n=0;n<3;n++){ //第一次、還在等、等完了
		if(n==2)for(int i=0;i<EAT_WAIT;i++)next_turn();
		hp=10;
		typed.clear();
		typed.push_back('1');
		typed.push_back(KEY_ESC);
		bool ate=open_bag();
		expect(ate==(n!=1) && potion==(n==2?3:4),"戰鬥中喝藥水",n);
	}
	typed.clear();
	need_save=false;
	feather=2;
	for(int n=0;n<2;n++){
		hp=0;
		after_turn();
		expect((hp>0)==(n==0) && feather==1,"復活羽毛一張地圖只能用一次",n);
	}
	for(int j=0;j<JOBS;j++){ //戰士和武僧的上限越高,被攻擊時增加得越多
		new_game(1,j);
		arena(giant);
		for(int n=0;n<2;n++){
			extra_energy=n*100;
			energy=0;
			hurt_player("",1,-1,NONE,0);
			expect(energy==jobs[j].hurt+(j==0 || j==MONK?n*4:0),string("被攻擊時增加的資源:")+jobs[j].name,energy);
		}
	}
	arena(giant); //陷阱看得到1回合、隱形2回合,12回合後消失
	monsters[0].skill=move_named("蜂蜜陷阱");
	throw_shots(0);
	end_cast(0);
	string seen;
	for(move_shots();shots[0].skill!=-1 && seen.size()<99;move_shots())seen+=mine_shown(shots[0])?"1":"0";
	expect(seen=="100100100100","陷阱什麼時候看得到:"+seen);
}

//第k隻怪物畫成什麼樣子、什麼顏色、一共用了幾張圖。沒有圖片的時候是哪個字、什麼顏色
void look_at(int k,int& shape,int& color,int& parts){
	CHAR_INFO& c=screen[monsters[k].y-view_y+1][(monsters[k].x-view_x)*2];
	shape=c.Char.UnicodeChar;
	color=c.Attributes&15;
	parts=0;
	for(size_t i=0;i<drawings.size();i++){
		Art& a=drawings[i];
		if(a.who!=k)continue;
		parts++;
		if(!a.body)continue;
		shape=a.picture;
		color=a.mix>0?a.color:0;
	}
}
//王的分身跟王長得一樣(血條和頭上的記號也是),只有顏色不一樣
void check_copies(){
	new_game(1,0);
	arena(find_type("鏡之女王"),2);
	monsters[0].hp-=monsters[0].hp/4;
	start_cast(0,move_named("鏡像"),true);
	const int picture=find_picture("鏡之女王"),w=pictures[picture].w;
	for(int n=0;n<2;n++){ //0是有圖片,1是沒有圖片
		if(n==1)pictures[picture].w=0;
		drew_map();
		int shape,color,parts,copies=0;
		look_at(0,shape,color,parts);
		for(int k=SUMMON;k<MONSTERS;k++){
			if(monsters[k].hp<=0)continue;
			int s,c,p;
			look_at(k,s,c,p);
			expect(s==shape && p==parts && c!=color,"分身要跟王長得一樣,只有顏色不一樣",n);
			copies++;
		}
		expect(copies==3,"分身的數量",copies);
	}
	pictures[picture].w=w;
}

//王弄出來的石頭不能把王、角色或空地圍住,不管是誰弄的
void check_meteors(){
	int moves[2]={move_named("落石"),move_named("隕石雨")}; //丟過來的、砸下來的
	const char* around[4]={"王","角色","空地","沒有圍住"};
	for(int who=0;who<4;who++)for(int n=0;n<2;n++){
		arena(find_type("石巨人"),4);
		spawn(1,find_type("石像鬼"),3,3); //石頭是來幫忙的小王弄的
		int y=who==0?monsters[0].y:who==1?py:rows-4;
		int x=who==0?monsters[0].x:who==1?px:4;
		for(int d=0;d<3;d++)map[y+move_y[d]][x+move_x[d]]=who==3?0:METEOR; //只剩一面是空的
		y+=move_y[3];
		x+=move_x[3];
		if(n==0){
			Shot s={moves[0],monsters[1].type,1,NONE,y,x,0,0,3,3,0};
			burst(s);
		}
		else{
			monsters[1].skill=moves[1];
			danger[1][y][x]=2;
			finish_cast(1);
		}
		expect((map[y][x]==METEOR)==(who==3),string("石頭留不留:")+around[who]+" "+boss_skills[moves[n]].name);
	}
}

//終極王和終焉之心的HP每個職業不一樣,別的王都一樣
void check_class_life(){
	for(int j=0;j<JOBS;j++)for(int n=0;n<2;n++){
		new_game(1,j);
		round_no=n;
		for(int type=BOSSES;type<MENTORS;type++){
			Monster_type& t=monster_type[type];
			if(t.rank<BIG)continue;
			arena(type,4); //這裡的王HP是假的,要再放一隻
			spawn(1,type,3,3);
			double want=t.hp*power(false,t.rank)*(t.rank==FINAL?class_life[2][j]:t.rank==ULTIMATE?class_life[n][j]:1);
			expect(fabs(monsters[1].max_hp-want)<1,string("王的HP:")+jobs[j].name+" "+t.name,monsters[1].max_hp);
		}
	}
}

//======== 流程 ========
void check_state(string what){
	expect(hp>0 && hp<=max_hp && gold>=0 && potion>=0 && food>=0 && ore>=0 && energy>=0 && energy<=energy_max() && map[py][px]==PLAYER,"角色的狀態:"+what);
}
void clear_monsters(){
	for(int k=0;k<MONSTERS;k++){
		if(monsters[k].hp<=0)continue;
		map[monsters[k].y][monsters[k].x]=0;
		monsters[k].hp=0;
	}
	for(int i=0;i<SHOTS;i++)shots[i].skill=-1;
}

//打倒過的小王變成菁英怪。打通兩區以前沒有,越後面越多,只在普通的地圖出現
void check_elites(){
	const int regions_done[4]={1,2,4,7},more[4]={0,0,8,15}; //打通幾區、每張地圖出現的機率比難度再多百分之幾
	int met[4]={0};
	for(int d=0;d<4;d++){
		const int done=regions_done[d];
		new_game(1,0);
		for(int i=BOSSES;i<MENTORS;i++)if(monster_type[i].home[0]==0 || maps[find_map(monster_type[i].home)].region<done)beaten[i]=true;
		for(int m=0;m<MAPS;m++){
			if(m==DOJO)continue;
			enter_map(m,10,10);
			const int home_boss=boss_at(m),r=maps[m].region;
			const bool can=done>=ELITE_FROM && !is_arena(m) && !has_thing(m,'M') && (home_boss==-1 || beaten[home_boss]);
			vector<int> types;
			for(int k=0;k<MONSTERS;k++){
				Monster& a=monsters[k];
				if(a.hp<=0)continue;
				if(monster_type[a.type].rank==0)expect(r==0?a.rest>=2:a.rest<2,string("小怪什麼時候出招:")+monster_type[a.type].name,a.rest);
				if(!is_elite(a.type))continue;
				types.push_back(k*1000+a.type);
				expect(can && (a.type>=GENERALS?is_hunted():beaten[a.type]) && a.awake,string("不應該有菁英怪:")+monster_type[a.type].name,done);
				expect(a.damage<=power(true,SMALL)*region_power(min(r,REGIONS-2),true,SMALL),string("菁英怪不能比小王痛:")+monster_type[a.type].name,a.damage);
				expect(worth(a.type)>region_power(r,false)*2 && worth(a.type)<region_power(r,false)*6,string("菁英怪的經驗:")+monster_type[a.type].name,worth(a.type));
				expect(now_song()<SMALL_SONG,"菁英怪不會換歌",now_song());
			}
			met[d]+=types.size();
			const int left=max(monsters_left[m],1);
			int all=0;
			for(int i=0;can && i<100;i++,kills++){ //不管打倒過幾隻怪物
				int n=0;
				for(int k=1;k<=left;k++)n+=pick_elite(m,k)!=-1;
				expect(n<=2,"一張地圖最多2隻菁英怪",n);
				all+=n;
			}
			if(can){
				kills-=100;
				expect(all==(harder()+more[d])/left*left,"菁英怪出現的機率",all);
			}
			if(types.empty())continue;
			enter_map(m,10,10);
			for(size_t i=0;i<types.size();i++)expect(monsters[types[i]/1000].type==types[i]%1000,"沒打倒怪物,走出去再進來要一樣",i);
			kill_monster(types[0]/1000);
			enter_map(m,10,10);
			for(int k=0;k<MONSTERS;k++)expect(monsters[k].hp<=0 || !is_elite(monsters[k].type),"打倒以後要等怪物全部回來才會再有",k);
		}
	}
	expect(met[0]==0 && met[1]>0 && met[3]>met[1]*2,"菁英怪要越後面越多",met[3]);
	for(int type=BOSSES;type<MONSTER_TYPES;type++){ //每一隻離開自己的地盤也要會打
		if(monster_type[type].rank!=SMALL)continue;
		enter_map(find_map(boss_at(find_map("野花森林"))==type?"河邊森林":"野花森林"),10,10);
		clear_monsters();
		int y=py-2,x=px,moves=0;
		nearest_free(y,x);
		spawn(1,type,y,x);
		for(int turn=0;turn<80;turn++){
			hp=max_hp;
			const int before=monsters[1].turn;
			monsters[1].hp=monsters[1].max_hp; //戰士的反傷會讓牠一直扣血
			next_turn();
			moves+=monsters[1].turn!=before; //輪到下一招了
		}
		expect(monsters[1].hp>0 && moves>1,string("菁英怪沒有出招:")+monster_type[type].name,moves);
		clear_monsters();
	}
}

void check_events(){
	for(int e=0;e<EVENTS;e++)for(int c=0;c<2;c++)for(int rich=0;rich<2;rich++){
		new_game(1,(e+c)%JOBS);
		enter_map(find_map("林間小路"),10,10);
		potion=ether=food=ore=rich*5;
		gold=rich*1000;
		cur_event=e;
		int y=py,x=px;
		nearest_free(y,x);
		map[y][x]=EVENT;
		typed.clear();
		typed.push_back('1'+c);
		if(!rich)typed.push_back(KEY_ESC);
		run_event(y,x);
		bool done=rich || events[e].choice[c].cost[0]==0; //付不起的選項不能選
		expect((cur_event==-1)==done && (map[y][x]!=EVENT)==done,string("事件:")+events[e].name,c);
		check_state(events[e].name);
	}
	typed.clear();
	//馬車、流星、狐狸和走失的孩子只會在屋外遇到
	int found[2]={0,0};
	for(int n=0;n<8;n++)for(int m=0;m<MAPS;m++){
		if(m==DOJO)continue;
		new_game(1,0);
		visited[m]=true;
		enter_map(m,-1,0);
		if(cur_event==-1)continue;
		const int t=maps[m].type;
		const bool roof=t==TOWN || t==CAVE || t==TEMPLE || t==SKY || t==RUIN || t==MAZE || t==CASTLE || maps[m].region==REGIONS-1;
		expect(!roof || !events[cur_event].outside,string("這裡不會有")+events[cur_event].name+":"+maps[m].name,m);
		found[events[cur_event].outside]++;
	}
	expect(found[0]>20 && found[1]>5,"每一種地方都要有事件",found[0]*1000+found[1]);
	//剛打完馬上就聽得到的話,不能說是昨天的事
	for(int i=0;i<PERSONS;i++)expect(persons[i].orbs!=AFTER || string(persons[i].text).find("昨天")==string::npos,string("剛剛才發生的事:")+persons[i].name,i);
	for(int i=0;i<LATERS;i++)expect(string(later_words[i].text).find("昨天")==string::npos,string("剛剛才發生的事:")+later_words[i].name,i);
	//懸賞:打倒指定的怪物,回去找村長領獎
	new_game(1,0);
	while(level<30)gain_exp(level_need());
	for(int n=0;n<40;n++){
		enter_map(home,-1,0);
		while(quest_kind==0)talk_elder();
		int before=gold,done=quests;
		if(quest_kind==1){
			int type=quest_type,many=quest_left;
			for(int i=0;i<many;i++){
				clear_monsters();
				int y=py,x=px;
				nearest_free(y,x);
				spawn(0,type,y,x);
				hit_monster(0,99999);
			}
			expect(quest_left==0,"懸賞的怪物打夠了");
		}
		else if(quest_kind==3)ore=food=99;
		quest_left=0;
		talk_elder();
		expect(quest_kind==0 && quests==done+1 && gold>before,"懸賞的獎勵");
	}
}

//捷徑只能從一邊打開,打開以後兩邊都通
void check_doors(){
	new_game(1,0);
	for(int i=BOSSES;i<MENTORS;i++)if(monster_type[i].rank<FINAL)beaten[i]=true;
	for(int m=0;m<MAPS;m++)for(int d=0;d<4;d++){
		if(neighbor(m,d)==-1 || !is_locked(m,d))continue;
		int o=neighbor(m,d),back=(d+2)%4;
		bool right=can_unlock(m,d);
		expect(right!=can_unlock(o,back),"捷徑剛好有一邊可以開",d);
		enter_map(m,-1,0);
		clear_monsters();
		Cell e=exit_cell(d);
		bool reached=false;
		for(int k=-1;k<2 && !reached;k++){ //門有三格寬,走得到其中一格就可以
			int y=e.y+(d%2)*k,x=e.x+(1-d%2)*k;
			int tile=map[y-move_y[d]][x-move_x[d]];
			if(map[y][x]!=DOOR || (tile!=0 && tile!=PLAYER))continue;
			reached=true;
			move_player_to(y-move_y[d],x-move_x[d]);
		}
		expect(reached,"走不到捷徑的門",d);
		facing=d;
		interact();
		expect(unlocked[m][d]==right && unlocked[o][back]==right,"打開捷徑",d);
		unlocked[m][d]=unlocked[o][back]=false;
	}
}

//每一間王的房間外面都有傳送石,而且就在門口旁邊
void check_stones(){
	new_game(1,0);
	for(int room=0;room<MAPS;room++){
		if(!is_arena(room))continue;
		int stones=0;
		for(int d=0;d<4;d++){
			int m=neighbor(room,d);
			if(m==-1 || !boss_door(m,(d+2)%4) || is_arena(m) || !has_thing(m,'S'))continue;
			stones++;
			for(int n=0;n<5;n++){
				map_seed=n;
				enter_map(m,-1,0); //傳送過來會站在傳送石旁邊
				int best=99;
				for(int k=0;k<4;k++)if(boss_door(m,k)){
					Cell c=exit_cell(k);
					best=min(best,abs(py-c.y)+abs(px-c.x));
				}
				expect(best<=9,string("傳送石離王的門口太遠:")+maps[m].name,best);
			}
		}
		expect(stones==1,string("王的房間外面要有一顆傳送石:")+maps[room].name,stones);
	}
	//倒下後回到小鎮,清單一開始就停在王的門口那一顆
	int room=find_map("巨熊的洞穴"),outside=find_map("野狼洞穴");
	new_game(1,0);
	enter_map(find_map("樹根迷宮"),-1,0);
	turns+=10;
	enter_map(outside,-1,0);
	turns+=10;
	enter_map(room,-1,0);
	turns+=10;
	revive();
	expect(cur_map==home,"倒下後回到小鎮",cur_map);
	typed.clear();
	typed.push_back(13);
	open_portal();
	expect(cur_map==outside,"倒下後可以馬上傳送回王的門口",cur_map);
}

//目標和「還能變強」的提示:只說現在做得到的,而且畫面放得下
void check_hints(){
	new_game(1,0);
	string text=grow_text(0);
	expect(text.find("小王")!=string::npos && text.find("新地圖")!=string::npos && text.find("導師")==string::npos && text.find("鐵匠")==string::npos,"剛開始能變強的地方:"+text);
	gold=9999999;
	ore=999;
	while(level<60)gain_exp(level_need());
	for(int r=0;r<REGIONS;r++)for(int rank=0;rank<=BIG;rank++){ //一區一區、一種一種打倒
		for(int m=0;m<MAPS;m++){
			int b=boss_at(m);
			if(b!=-1 && maps[m].region==r && monster_type[b].rank<=rank)beaten[b]=true;
			if(b!=-1 && maps[m].region<r)beaten[b]=true;
		}
		for(int t=0;t<TASKS;t++)task_state[t]=2; //最長的時候
		for(int m=0;m<MAPS;m++)if(maps[m].region==r && has_thing(m,'T'))visited[m]=true;
		text=grow_text(r);
		expect(text_width(text)<=SCREEN_COLS-2 && text_width("目標:"+goal_text())<=104,"提示太長:"+text+goal_text(),r);
		expect((text.find("小王")!=string::npos)==(rank<SMALL),"打倒小王以後不用再提示",r);
	}
}

//照順序打倒所有的王:門會打開,每一個階段和搭檔都要倒下才算贏
void check_bosses(){
	new_game(1,2);
	while(level<60)gain_exp(level_need());
	for(int r=0;r<REGIONS;r++)for(int rank=SMALL;rank<=FINAL;rank++)for(int m=0;m<MAPS;m++){
		int b=boss_at(m);
		if(b==-1 || maps[m].region!=r || monster_type[b].rank!=rank || beaten[b])continue;
		expect(rank==SMALL || door_left(m)==0,string("門還沒打開:")+monster_type[b].name);
		enter_map(m,-1,0);
		int forms=0;
		for(int n=0;n<60 && !beaten[b];n++){
			for(int k=0;k<SUMMON;k++){
				if(monsters[k].hp<=0 || !is_boss(monsters[k].type))continue;
				int type=monsters[k].type;
				end_cast(k);
				remove_called(k);
				monsters[k].hp=1;
				hp=1;
				energy=7;
				hit_monster(k,5);
				if(rank==FINAL && monsters[k].hp>0)expect(hp==max_hp && energy==7,"終焉王換階段時HP補滿,資源不補",energy);
				forms+=monsters[k].hp<=0 || monsters[k].type!=type;
			}
			hp=max_hp;
		}
		expect(beaten[b],string("打不倒:")+monster_type[b].name);
		expect(forms>=(rank==FINAL?3:rank==ULTIMATE?2:1),string(monster_type[b].name)+"的階段",forms);
	}
	expect(orbs()==REGIONS-1 && won && harder()==HARDER_ULTIMATE*all_bosses(ULTIMATE,true)+HARDER_BIG*all_bosses(BIG,true),"全部打倒以後怪物變強多少",harder());
	//結局按N開始新的一輪:世界重新開始,角色留著
	int old_level=level,things=count(owned,owned+ITEMS,true);
	next_scene="";
	need_save=false;
	typed.push_back('n');
	bool title=after_turn();
	expect(!title && round_no==1 && orbs()==0 && level==old_level && (int)count(owned,owned+ITEMS,true)==things,"新的一輪");
	check_state("新的一輪");
	//第一輪的難度會留著,每一區的大王都比第一輪最後的強,而且一出現就狂暴
	double last=region_power(REGIONS-2,false,BIG)*(100+HARDER_ULTIMATE*all_bosses(ULTIMATE,true)+HARDER_BIG*all_bosses(BIG,true))/100.0;
	expect(harder()==HARDER_ULTIMATE*all_bosses(ULTIMATE,true)+HARDER_BIG*all_bosses(BIG,true),"第一輪的難度要帶到第二輪",harder());
	for(int m=0;m<MAPS;m++){
		int b=boss_at(m);
		if(b==-1 || monster_type[b].rank!=BIG || friend_of(b)!=-1)continue;
		enter_map(m,-1,0);
		expect(region_power(maps[m].region,false,BIG)*power(false,BIG)>last,string("第二輪要更強:")+monster_type[b].name);
		expect(is_angry(monsters[0]),string("第二輪一開始就要狂暴:")+monster_type[b].name);
		round_no=0;
		expect(!is_angry(monsters[0]),string("第一輪剩一半血才狂暴:")+monster_type[b].name);
		round_no=1;
	}
	const char* again[3]={"鹿神","古樹王","九頭蛇"};
	for(int i=0;i<3;i++)for(int m=0;m<MAPS;m++){
		if(boss_at(m)!=find_type(again[i]))continue;
		enter_map(m,-1,0);
		message="";
		beat_boss(0);
		expect(beaten[boss_at(m)] && harder()==HARDER_ULTIMATE*all_bosses(ULTIMATE,true)+HARDER_BIG*all_bosses(BIG,true),"第二輪打倒王以後不會再變難",harder());
		expect(message!="" && message.find("難度")==string::npos && message.find("小王們")==string::npos,"第二輪不能說難度上升:"+message);
	}
	double second=power(true,BIG);
	round_no=2;
	expect(power(true,BIG)>second && power(true,BIG)<second*1.2,"第三輪只能比第二輪難一點點");
	round_no=1;
	next_scene="";
	need_save=false;
}

//傳送石只能去走過的地方
void check_portal(){
	new_game(1,0);
	typed.clear();
	for(int m=0;m<MAPS;m++)visited[m]=true;
	enter_map(home,-1,0);
	typed.push_back(KEY_DOWN);
	typed.push_back(13);
	open_portal();
	expect(cur_map!=home && has_thing(cur_map,'S'),"傳送");
	check_state("傳送");
	typed.clear();
}

void check_saves(){
	for(int j=0;j<JOBS;j++){
		new_game(j%3,j);
		while(level<20+j)gain_exp(level_need());
		for(int i=0;i<40;i++)get_item(items[rand()%ITEMS].name);
		enter_map(any_map(),-1,0);
		vector<string> old;
		for(int i=0;i<PARTS;i++)old.push_back(string((char*)parts[i].data,parts[i].size));
		expect(save_game(3),"存檔");
		new_game(2,(j+3)%JOBS);
		expect(load_game(3),"讀檔");
		for(int i=0;i<PARTS;i++)expect(old[i]==string((char*)parts[i].data,parts[i].size),"讀回來的資料不一樣",i);
	}
	Save_head head;
	FILE* file=fopen(save_name(4).c_str(),"wb");
	fputs("broken",file);
	fclose(file);
	expect(!load_game(4) && !read_head(5,head),"壞掉的和不存在的存檔不能讀");
	file=fopen(save_name(3).c_str(),"r+b"); //太舊的存檔不能讀
	int version=OLD_VERSION-1;
	fwrite(&version,sizeof(version),1,file);
	fclose(file);
	expect(!load_game(3),"太舊的存檔不能讀");
	//舊的存檔讀得到,通過第3階的戰士要拿到戰功勳章
	const char* last[OLDER]={"終焉杖","檀木念珠","教練哨子","冒險日記","長生王冠"}; //那一版的最後一件裝備
	const int size[OLDER]={93627,93699,95256,98818,98884};                           //那一版的存檔有多大
	for(int v=0;v<OLDER;v++){
		const int old_maps=OLD_MAPS[v],old_chests=OLD_CHESTS[v],old_persons=OLD_PERSONS[v],types=OLD_TYPES[v],moves=OLD_BOSS_SKILLS[v];
		expect(parts_size(OLD_VERSION+v)==size[v],"舊的存檔大小不對",parts_size(OLD_VERSION+v));
		new_game(1,0);
		while(level<5)gain_exp(level_need());
		gold=777;
		turns=888;
		elites=9;
		task_state[0]=2;
		unlocked[old_maps-1][3]=opened[old_chests-1]=met[old_persons-1]=beaten[types-1]=seen_skill[moves-1]=true;
		fill(found_crystal,found_crystal+CRYSTALS,true);
		const int old_last=find_item(last[v]),medal=find_item("戰功勳章"),fire=EXTRA_SKILLS-1;
		expect(old_last==OLD_ITEMS[v]-1,"新的裝備要加在items[]的最後面",old_last);
		owned[old_last]=true;
		upgrade[0]=3;
		upgrade[1]=10; //比第一區的上限高
		skill_level[fire]=2;
		mentor_stage[0]=3;
		Save_head old_head={OLD_VERSION+v,parts_size(OLD_VERSION+v)};
		file=fopen(save_name(3).c_str(),"wb");
		fwrite(&old_head,sizeof(old_head),1,file);
		for(int i=0;i<PARTS;i++)fwrite(parts[i].data,part_size(i,OLD_VERSION+v),1,file);
		fclose(file);
		new_game(2,1);
		for(int i=0;i<3;i++)typed.push_back(KEY_DOWN);
		typed.push_back(13);
		expect(open_saves(false),"舊的存檔要讀得到",OLD_VERSION+v);
		expect(gold==777 && turns==888 && job==0 && upgrade[0]==3 && upgrade[1]==OWN_LEVELS && skill_level[fire]==2 && owned[old_last] && owned[medal] && elites==(v>=2?9:0),"舊的存檔讀回來的資料",OLD_VERSION+v);
		expect(unlocked[old_maps-1][3] && opened[old_chests-1] && (old_chests==CHESTS || !opened[old_chests]) && met[old_persons-1] && (old_persons==PERSONS || !met[old_persons]) && !visited[MAPS-1]
			&& beaten[types-1] && (types==MONSTER_TYPES || !beaten[types]) && seen_skill[moves-1] && (moves==BOSS_SKILLS || !seen_skill[moves]) && count(found_book,found_book+BOOKS,true)==0 && count(found_crystal,found_crystal+CRYSTALS,true)==0
			&& (old_maps==MAPS || (!unlocked[old_maps][0] && monsters_left[old_maps]==-1 && gather_left[MAPS-1]==3)) && monsters_left[MAPS-1]==-1 && task_state[0]==(v>=3?2:0),"舊的存檔沒有的地圖、寶箱和人物",OLD_VERSION+v);
		enter_map(MAPS-1,-1,0);
	}
}

//======== 音樂 ========
bool can_hear(vector<short> wave){
	int loud=wave.empty()?0:*max_element(wave.begin(),wave.end());
	return loud>1000 && loud<32700;
}
//同一區的小王共用一首歌,大王以上每個樣子都有自己的歌(雙王一起算),也沒有多出來的歌
//有說故事的歌:有安靜的段落,也有大聲的段落
bool tells_story(int n){
	bool quiet=false,loud=false;
	for(int i=0;i<PARTS_OF_MUSIC;i++){
		Music_part& p=parts_of_music[i];
		if(p.song==n)(p.soft[0]+p.soft[1]>5?quiet:loud)=true;
	}
	return quiet && loud;
}
//這一行譜在這一段總共響幾聲
int count_sounds(const char* score,int bars){
	if(score==NULL || score[0]==0)return 0;
	vector<Note> notes=read_score(score);
	int sounds=0;
	for(size_t i=0;i<notes.size();i++)sounds+=notes[i].name!="0";
	return sounds*bars/count_bars(score);
}
void check_songs(){
	expect(songs[SMALL_SONG].name==string("森林小王") && songs[SMALL_SONG+REGIONS].name==string("導師戰") && songs[END_SONG].name==string("結局") && SMALL_SONG+REGIONS==MENTOR_SONG,"歌的順序不對");
	new_game(1,0);
	int used=0,region=0;
	const int lead[REGIONS]={AIR,REED,TRUMPET,ELECTRIC,GRAND,PIPES,LUTE,CELLO}; //每一區的主樂器
	for(int type=BOSSES;type<SOLDIERS;type++){
		Monster_type& t=monster_type[type];
		const bool second=partner_of(type-1)==type;
		arena(type,4);
		if(t.home[0]!=0)region=maps[cur_map=find_map(t.home)].region; //第二個樣子沒有家,和前一隻同一區
		if(t.rank!=MENTOR)expect(songs[now_song()].voice[0]==lead[region],string("不是這一區的主樂器:")+t.name,region);
		if(t.rank==SMALL || t.rank==MENTOR)expect(now_song()==(t.rank==SMALL?SMALL_SONG+maps[cur_map].region:MENTOR_SONG),string("歌不對:")+t.name,now_song());
		else{
			expect(songs[now_song()].name==string(monster_type[type-second].name),string("歌不對:")+t.name,now_song());
			used+=!second;
		}
		monsters[0].awake=false;
		expect(now_song()<SMALL_SONG,string("還在睡就放戰鬥的歌:")+t.name,now_song());
	}
	expect(BOSS_SONG+used==SONGS,"有的歌沒有王在用",used);
	for(int n=SMALL_SONG;n<SONGS;n++)if(n!=END_SONG)expect(tells_story(n),string("戰鬥的歌沒有起伏:")+songs[n].name);
	for(int i=0;i<PARTS_OF_MUSIC;i++){ //大聲的段落要由主樂器帶頭,鼓只是幫忙
		Music_part& p=parts_of_music[i];
		if(p.song<SMALL_SONG || p.song==END_SONG || p.soft[0]+p.soft[1]>5)continue;
		const int bars=count_bars(p.chords);
		expect(count_sounds(p.drums,bars)<=count_sounds(p.score[0],bars),string("鼓打得比主旋律還多:")+songs[p.song].name,i);
	}
	for(int type=BOSSES;type<MONSTER_TYPES;type++){ //前後兩個樣子要聽得出是同一隻
		if(next_form(type)==-1)continue;
		arena(type,4);
		Song& a=songs[now_song()];
		kill_monster(0);
		Monster& m=monsters[0];
		expect(m.type==next_form(type) && m.hp>0 && map[m.y][m.x]==MONSTER_TILE,string("換階段以後王不見了:")+monster_type[type].name);
		Song& b=songs[now_song()];
		expect(a.tempo==b.tempo && a.beats==b.beats && a.voice[0]==b.voice[0],string("前後兩首歌接不起來:")+a.name+b.name);
	}
}
//這個樂器彈pitch會走音百分之幾:看第20次震動差了多久
double out_of_tune(int voice,int pitch){
	vector<int> mix(RATE*4,0);
	add_note(mix,0,1.6,pitch,pitch,voices[voice],1,0);
	const double right=20*RATE/(440*pow(2,(pitch-69)/12.0));
	double best=0;
	int found=0;
	for(int lag=(int)(right*0.98);lag<=right*1.02;lag++){
		double same=0;
		for(int i=RATE/10;i<RATE;i++)same+=(double)mix[i*2]*mix[(i+lag)*2];
		if(same>best){best=same; found=lag;}
	}
	return 100*fabs(found/right-1);
}
double power(const vector<int>& mix){
	double sum=0;
	for(size_t i=0;i<mix.size();i++)sum+=(double)mix[i]*mix[i];
	return sum;
}
void check_sounds(){
	fill_sine();
	expect(chord_notes("Bb/Am",53,48,false)==chord_notes("Bb",53,48,false) && chord_notes("Bb/Am",53,36,true)==chord_notes("Am",53,36,true),"和弦下面換了低音,音不對");
	vector<int> drum(RATE*4,0),harp(RATE*4,0),again(RATE*4,0);
	add_effect(drum,0,"d",1.4,0);
	add_note(harp,0,0.5,60,60,voices[GRAND],1,0);
	expect(power(drum)>power(harp),"大太鼓比豎琴還小聲,打起來沒有重量");
	for(int k=1;k<=KEEP+5;k++){ //留下來的音滿了以後要重算,不能拿到別的音
		vector<int> other(RATE*4,0);
		add_note(other,0,0.5,60+k*0.1,60,voices[GRAND],1,0);
		expect(other!=harp,"拿到別的音了",k);
	}
	add_note(again,0,0.5,60,60,voices[GRAND],1,0);
	expect(again==harp,"同一個音第二次算出來不一樣");
	int beats=0; //每一聲鼓換一次樣子,最後要停在新的樣子
	for(int i=0;i<BLIPS;i++)beats+=strcmp(blips[i].name,"變身")==0 && blips[i].voice==TAIKO;
	expect(beats%2==1 && abs((int)make_effect("變身").size()/2*1000/RATE-APPEAR)<30,"換階段的聲音和畫面對不起來",beats);
	for(int i=0;i<PARTS_OF_MUSIC;i++){
		Music_part& p=parts_of_music[i];
		for(int h=0;h<2;h++)expect(p.help[h][0]>=0 && p.help[h][0]<(int)(sizeof voices/sizeof voices[0]) && p.help[h][1]%12==0,"幫主旋律的樂器不對",i);
		for(int t=0;t<TRACKS+2;t++){
			const char* score=t<TRACKS?p.score[t]:t==TRACKS?p.drums:p.scene;
			expect(score==NULL || score[0]==0 || count_bars(p.chords)%count_bars(score)==0,"音樂的小節對不上",i);
			for(const char* c=score;t>=TRACKS && score!=NULL && *c!=0;c++){
				bool have=strchr("-0| ",*c)!=NULL;
				for(int b=0;b<BLIPS && !have;b++)have=blips[b].name==string(1,*c);
				expect(have,string("沒有這種鼓或場景的聲音:")+*c,i);
			}
		}
		for(int e=0;e<2;e++)expect(p.lead[e]>=0 && p.lead[e]<(int)(sizeof voices/sizeof voices[0]) && (p.speed[0]==0?p.speed[1]==0:p.speed[e]>=0.5 && p.speed[e]<=2),"換的樂器或速度不對",i);
	}
	Music_part faster={0,"C|C|C|C|C|C|C|C"};
	faster.speed[0]=1;
	faster.speed[1]=2;
	double time=0; //一小步一小步加起來也要一樣久
	for(int i=0;i<8000;i++)time+=0.001/(1+(i+0.5)/8000);
	expect(fabs(bar_time(faster,8)-time)<0.001 && bar_time(faster,4)>time/2,"越來越快的段落時間不對");
	expect(fabs(speed_at(faster,bar_time(faster,4))-1.5)<0.001,"段落中間的速度不對");
	vector<int> click(RATE*2,0),back(102,RATE/4*2); //只響一聲,回音要在四分之一秒以後從另一邊出來
	click[0]=10000;
	add_echo(click,back,30);
	expect(click[RATE/4*2+1]==3000 && click[RATE/2*2]==900,"回音沒有對上拍子");
	for(int n=0;n<SONGS;n++){
		vector<short> wave=make_song(n);
		expect(can_hear(wave),string("聽不到這首歌:")+songs[n].name);
		if(!tells_story(n))continue;
		double low=1e30,high=0; //最小聲和最大聲的3秒
		for(size_t at=0;at+RATE*6<=wave.size();at+=RATE*6){
			double sum=0;
			for(int i=0;i<RATE*6;i++)sum+=(double)wave[at+i]*wave[at+i];
			low=min(low,sum);
			high=max(high,sum);
		}
		expect(high>low*5,string("這首歌聽不出大小聲:")+songs[n].name);
	}
	for(int pitch=43;pitch<=88;pitch+=9)expect(out_of_tune(GRAND,pitch)<0.5 && out_of_tune(LUTE,pitch)<0.5 && out_of_tune(ELECTRIC,pitch)<0.5,"撥弦的樂器走音了",pitch);
	for(int voice=0;voice<(int)(sizeof voices/sizeof voices[0]);voice++)if(voices[voice].kind==CYCLE)expect(out_of_tune(voice,60)<0.5,"吹的或拉的樂器走音了",voice);
	for(int w=0;w<WEAPONS;w++)expect(can_hear(make_effect(weapon_name[w])),string("聽不到音效:")+weapon_name[w]);
	for(int e=0;e<7;e++)expect(can_hear(make_effect(element_name[e])),string("聽不到音效:")+element_name[e]);
	for(int i=0;i<EFFECTS;i++)expect(can_hear(make_effect(effect_kinds[i].sound)),string("聽不到音效:")+effect_kinds[i].sound);
	for(int w=0;w<WEAPONS;w++)expect(*hit_sound[w]==0 || can_hear(make_effect(hit_sound[w])),string("聽不到音效:")+hit_sound[w]);
}

//======== 亂按的玩家 ========
//到處亂按亂點,遊戲不能當掉,狀態也不能亂掉
struct Stop{};
int monkey_left;
void check_field(){
	bool ok=py>=0 && px>=0 && py<rows && px<cols && hp<=max_hp && energy>=0 && energy<=energy_max() && skill_points()>=0
		&& gold>=0 && potion>=0 && ether>=0 && food>=0 && ore>=0 && feather>=0 && equip[0]!=-1 && items[equip[0]].kind==0;
	int players=0;
	for(int y=0;y<rows && ok;y++)for(int x=0;x<cols;x++){
		int k=map[y][x]-MONSTER_TILE;
		players+=map[y][x]==PLAYER;
		if(k>=0 && (k>=MONSTERS || monsters[k].hp<=0 || monsters[k].y!=y || monsters[k].x!=x))ok=false;
	}
	for(int k=0;k<MONSTERS && ok;k++)ok=monsters[k].hp<=0 || map[monsters[k].y][monsters[k].x]==MONSTER_TILE+k;
	expect(ok && players==1,"亂按以後狀態亂掉了:"+message,cur_map);
	if(!ok || players!=1)throw Stop();
}
int monkey_key(){
	if(--monkey_left<0)throw Stop();
	if(in_game)check_field();
	const int arrow[4]={KEY_UP,KEY_RIGHT,KEY_DOWN,KEY_LEFT};
	int r=rand()%100;
	if(r<30)return arrow[rand()%4];
	if(r<45)return 'j';
	if(r<62)return '0'+rand()%10;
	if(r<80 && !buttons.empty()){
		int key=buttons[rand()%buttons.size()].key;
		return key==KEY_MAP?key+(1+rand()%VIEW)*SCREEN_COLS+rand()%(VIEW*2):key;
	}
	if(r<92)return "mbcvtgqf \rsl"[rand()%12];
	return r<96?KEY_ESC:"rn12"[rand()%4];
}
void monkey_game(int n,int keys){
	monkey=true;
	monkey_left=keys;
	new_game(n%3,n%JOBS);
	//跳到世界的任何一個地方,帶著亂七八糟的東西
	for(int i=rand()%50;i>0;i--)gain_exp(level_need());
	for(int i=rand()%30;i>0;i--)get_item(items[rand()%ITEMS].name);
	for(int i=0;i<JOBS+FIST;i++)mentor_stage[i]=rand()%(STAGES+1);
	for(int t=0;t<TASKS;t++)task_state[t]=tasks[t].kind==SWAP?0:rand()%4;
	gold=rand()%9999;
	ore=rand()%50;
	update_stats();
	if(n%4==0){
		const int i=rand()%(JOBS+FIST);
		mentor_stage[i]=min(mentor_stage[i],STAGES-1); //全部通過以後就不會再比試
		enter_duel(i);
	}
	else enter_map(any_map(),-1,0);
	next_scene="";
	in_game=true;
	try{
		play();
	}
	catch(Stop&){}
	in_game=false;
	monkey=false;
}
void check_monkey(){
	for(int n=0;n<60;n++)monkey_game(n,500);
}

//======== 動畫 ========
//整個遊戲現在的樣子,算成一個數字
unsigned game_sum(){
	unsigned sum=rand();
	for(int i=0;i<PARTS;i++)for(int n=0;n<(int)parts[i].size;n++)sum=sum*31+((unsigned char*)parts[i].data)[n];
	for(int k=0;k<MONSTERS;k++)if(monsters[k].hp>0)sum=sum*31+monsters[k].hp*1000+monsters[k].y*50+monsters[k].x;
	return sum;
}
void remove_saves(){
	for(int i=0;i<=SLOTS;i++)remove(save_name(i).c_str());
	remove(achieve_name().c_str());
	remove(setting_name().c_str());
}
//封面每一刻都畫得出來:圖片不能少,也沒有用不到的,而且不會用掉遊戲的亂數
//標題曲的聲音要對上封面:小鑼是換臉,吞是面具飛進嘴裡,咬是閉嘴
void check_title_song(){
	int bars=0,swallowed=0;
	expect(songs[TITLE_SONG].beats*60000/songs[TITLE_SONG].tempo==FACE_TIME,"標題曲的一小節不是一張臉");
	for(int i=0;i<PARTS_OF_MUSIC;i++){
		Music_part& p=parts_of_music[i];
		if(p.song!=TITLE_SONG)continue;
		const int length=count_bars(p.chords);
		for(int line=0;line<2;line++){
			const string score=line==0?p.scene:p.drums;
			vector<Note> notes=read_score(score);
			for(int again=0;again<length;again+=count_bars(score))for(size_t k=0;k<notes.size();k++){
				const string name=notes[k].name;
				const int t=((int)((bars+again+notes[k].start)*FACE_TIME+0.5)+COVER_TIME-FACE_TIME)%COVER_TIME-FACE_TIME*7; //開始吃以後多久
				const int late=t-BITE_WAIT-BITE_FLY;
				if(name=="/")expect(t<=0 && t%FACE_TIME==0,"小鑼沒有對上換臉",t);
				if(name=="?")expect(t==BITE_SHUT,"咬的聲音沒有對上閉嘴",t);
				if(name!="%")continue;
				expect(late>=0 && late%BITE_NEXT==0 && late<BITE_NEXT*7,"吞的聲音沒有對上面具",late);
				swallowed++;
			}
		}
		bars+=length;
	}
	expect(bars*FACE_TIME%COVER_TIME==0 && swallowed==bars*FACE_TIME/COVER_TIME*7,"標題曲和封面不一樣長,或是少吞了幾張臉",swallowed);
}
void check_cover(){
	if(!pictures_ready)return;
	srand(5);
	const int first=rand();
	srand(5);
	cover_start=now_time;
	on_cover=true;
	for(int t=0;t<COVER_TIME;t+=50,now_time+=50)compose();
	on_cover=false;
	expect(rand()==first,"封面用掉了遊戲的亂數");
	int used=0,files=0;
	for(size_t i=0;i<pictures.size();i++){
		if(pictures[i].name.compare(0,strlen("封面"),"封面")!=0)continue;
		expect(pictures[i].w>0,"沒有這張圖片:"+pictures[i].name);
		used++;
	}
	WIN32_FIND_DATAW file;
	HANDLE folder=FindFirstFileW(L"images/封面/*.png",&file);
	for(bool more=folder!=INVALID_HANDLE_VALUE;more;more=FindNextFileW(folder,&file))files++;
	FindClose(folder);
	expect(used==files,"封面的圖片和畫面用到的不一樣多",files-used);
}
//一樣的亂數和一樣的鍵玩兩次,有沒有動畫都要玩出一樣的結果。動畫放完以後大家都在自己的位置上
void check_animation(){
	const int GAMES=24;
	unsigned sum[GAMES];
	setup_pictures();
	check_copies();
	check_states();
	check_lists();
	check_letter();
	check_scenery();
	check_crystals();
	check_cover();
	for(int i=0;i<GAMES*2;i++){ //先玩有圖片的,沒讀到的圖片會被記成沒有
		const int n=i%GAMES;
		if(i==GAMES)pictures_ready=false;
		remove_saves();
		srand(n+1);
		monkey_game(n,150);
		if(i>=GAMES){
			expect(sum[n]==game_sum(),"動畫改變了遊戲的結果",n);
			continue;
		}
		sum[n]=game_sum();
		now_time+=3000;
		drew_map();
		if(!pictures_ready)continue;
		compose();
		bool still=effects.empty();
		for(int k=0;k<MOVERS;k++){
			double x,y;
			slide_place(movers[k],x,y);
			if(x!=0 || y!=0)still=false;
		}
		expect(still,"動畫放完了還有東西沒回到原位",n);
	}
	remove_saves();
}

int main(int argc,char** argv){
	int old_page=GetConsoleOutputCP();
	SetConsoleOutputCP(CP_UTF8); //不然中文會變成亂碼
	save_folder="test_save";
	music_volume=sound_volume=0;
	check_animation(); //要在第一個,這時候還沒有讀過圖片
	srand(argc>1?atoi(argv[1]):1); //可以在後面加一個數字,換一組亂數
	new_game(1,0);
	check_tables();
	check_text();
	check_maps();
	check_world();
	check_skills();
	check_jobs();
	check_upgrades();
	check_suits();
	check_recipes();
	check_styles();
	check_more_styles();
	check_new_styles();
	check_tasks();
	check_shop();
	check_presents();
	check_red_cells();
	check_tricks();
	check_orders();
	check_fair();
	check_fight_rules();
	check_meteors();
	check_class_life();
	check_elites();
	check_books();
	check_story();
	check_words();
	check_events();
	check_doors();
	check_stones();
	check_hints();
	check_bosses();
	check_portal();
	check_saves();
	check_songs();
	check_sounds();
	check_title_song();
	check_monkey();
	remove_saves();
	RemoveDirectoryA(save_folder);
	if(failed==0)cout<<"OK"<<endl;
	else cout<<"有"<<failed<<"個地方不對"<<endl;
	SetConsoleOutputCP(old_page);
	return failed>0;
}
