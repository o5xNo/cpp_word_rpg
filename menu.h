//各種選單:大地圖、背包、技能、職業、裝備、圖鑑

//======== 大地圖 ========
//剋制這種屬性的是哪一種,0是沒有
int weakness(int element){
	for(int e=1;e<7;e++)if(element_beats[e]==element)return e;
	return 0;
}

//第r區在大地圖上的左上角是第幾列第幾欄。每一區都是4*7張
void region_corner(int r,int& top,int& left){
	for(int y=WORLD_ROWS-1;y>=0;y--){
		for(int x=WORLD_COLS-1;x>=0;x--)if(world_map(y,x)!=-1 && maps[world_map(y,x)].region==r){
			top=y/4*4;
			left=x/7*7;
		}
	}
}

//這張地圖上有什麼,去過才知道
string map_things(int m){
	string text;
	if(has_thing(m,'S'))text+=in_color("傳",11);
	if(has_thing(m,'M'))text+=in_color("店",9);
	if(has_thing(m,'B'))text+=in_color("匠",9);
	if(has_thing(m,'F'))text+=in_color("泉",11);
	if(has_thing(m,'T') && !blessed[m])text+=in_color("碑",13);
	if(book_at(m)!=-1 && !found_book[book_at(m)])text+=in_color("書",14);
	if(crystal_at(m)!=-1 && !found_crystal[crystal_at(m)])text+=in_color("晶",13);
	int b=boss_at(m);
	if(b!=-1)text+=beaten[b]?in_color("打倒了",8):in_color(rank_name[monster_type[b].rank],rank_color[monster_type[b].rank]);
	return text;
}

//一次看一區,方向鍵看隔壁的區域。回傳true是用歸鄉鈴回小鎮了
bool open_big_map(){
	int look=maps[cur_map].region;
	const int W=12,GAP=2; //格子和路的寬度
	while(true){
		Region& a=regions[look];
		int top=0,left=0;
		region_corner(look,top,left);
		clear_screen();
		put_title("大地圖",in_color(region_name(look),element_color[a.element])+"  建議等級"+number(a.level)+(orbs()<a.need?in_color("  要打碎"+number(a.need)+"顆寶珠才能進去",12):""));
		for(int i=0;i<28;i++){
			int wy=top+i/7;
			int wx=left+i%7;
			int m=world_map(wy,wx);
			int y=2+i/7*4;
			int x=2+i%7*(W+GAP);
			if(m==-1)continue;
			bool here=m==cur_map;
			if(here)add_fill(x*8-2,y*16-2,W*8+4,3*16+4,0xffe27a);
			panel(y,x,3,W,here?0x4a4420:visited[m]?0x25305a:0x14172a);
			put_text(y,x+(W-text_width(visited[m]?maps[m].name:"???"))/2,visited[m]?maps[m].name:"???",here?14:visited[m]?15:8);
			if(visited[m]){
				string things=map_things(m);
				put_text(y+1,x+(W-text_width(things))/2,things,7);
			}
			if(here)put_text(y+2,x+(W-6)/2,"在這裡",14);
			else if(door_left(m)>0)put_text(y+2,x+(W-6)/2,"門鎖著",8);
			for(int d=0;d<4;d++){ //路。鎖著的捷徑是紅色,沒去過的地方不會知道
				int n=neighbor(m,d);
				if(n==-1 || (!visited[m] && !visited[n]))continue;
				bool shut=is_locked(m,d);
				unsigned color=shut?0xd02c3c:strchr("-|",way[m][d])==NULL?0x4fd860:0x8a94c8;
				if(d==1)add_fill((x+W)*8,y*16+22,(GAP-(i%7==6?1:0))*8,4,color);
				if(d==2)add_fill(x*8+W*4-2,(y+3)*16,4,16,color);
				if(d==3 && i%7==0)add_fill(x*8-16,y*16+22,16,4,color);
				if(d==0 && i<7)add_fill(x*8+W*4-2,y*16-8,4,8,color);
				if(shut && d==1)put_text(y+1,x+W,"鎖",12);
				if(shut && d==2)put_text(y+3,x+W/2+1,"鎖",12);
			}
		}
		put_text(19,2,"小王 "+number(count_bosses(look,SMALL))+"/"+number(count_bosses(look,SMALL,true))+"   大王 "+number(count_bosses(look,BIG))+"/"+number(count_bosses(look,BIG,true))
			+(look==REGIONS-1?"   終焉王 "+number(count_bosses(look,FINAL))+"/1":"   終極王 "+number(count_bosses(look,ULTIMATE))+"/1"),15);
		int seen=0,total=0;
		for(int m=0;m<MAPS;m++)if(maps[m].region==look && m!=DOJO){
			total++;
			seen+=visited[m];
		}
		put_text(20,2,"去過 "+number(seen)+"/"+number(total)+"張地圖"+(wearing(CHEST_FINDER)?"   還有"+number(chests_left(look))+"個寶箱":""),7);
		for(int m=0;m<MAPS;m++){ //終極王和牠的弱點,要能進去這一區才知道
			int b=boss_at(m);
			if(b==-1 || maps[m].region!=look || monster_type[b].rank<ULTIMATE)continue;
			bool know=orbs()>=a.need;
			int bad=weakness(monster_type[b].element);
			put_text(21,2,string(rank_name[monster_type[b].rank])+":"+(!know?"???":in_color(monster_type[b].name,13)+(bad==0?"  沒有弱點":"  怕"+in_color(string(element_name[bad])+"屬性",element_color[bad]))),7);
		}
		put_text(22,2,"目標:"+goal_text(),14,96);
		put_text(23,2,string("小王會睡在路上,打倒牠,大王的門才會開。")+(look==REGIONS-1?"大王倒下,終焉王的門就會打開":"四隻大王都倒下,終極王的門就會打開"),8);
		put_text(24,2,round_no>0?"第二輪開始難度從頭到尾都一樣,打倒王不會再變難,王的房間都有3隻小王幫忙":"每打倒一隻大王,怪物強2%;打倒終極王強10%。每打倒2隻終極王,王的房間多1隻小王",8);
		put_text(25,2,"屬性:水剋火 火剋土 土剋雷 雷剋水,光和暗互剋。弱點傷害1.5倍,同屬性只剩一半",8);
		put_text(26,2,grow_text(look),7,96);
		const char* block[3][3]={{"","",""},{"","",""},{"","",""}}; //區域的位置
		for(int r=0;r<REGIONS;r++){
			int y=0,x=0;
			region_corner(r,y,x);
			block[y/4][x/7]=regions[r].name;
			put_text(19+y/4,62+x/7*12,region_name(r),r==look?14:orbs()>=regions[r].need?7:8);
			add_button(19+y/4,62+x/7*12,1,11,KEY_TAB+r);
		}
		put_keys(string("方向鍵看別的區域,按M返回")+(wearing(HOME_BELL)?",按H搖歸鄉鈴回到最後經過的小鎮":""));
		show();
		int key=read_key();
		if(key=='m' || key==KEY_ESC)return false;
		if(key=='h' && wearing(HOME_BELL)){
			enter_map(home,-1,0);
			message="鈴聲響起,你回到"+string(maps[home].name)+"了";
			play_music(now_song(),"傳送");
			return true;
		}
		if(key>=KEY_TAB && key<KEY_TAB+REGIONS)look=key-KEY_TAB;
		int d=key_direction(key);
		if(d==-1)continue;
		int y=top/4+move_y[d];
		int x=left/7+move_x[d];
		for(int r=0;r<REGIONS;r++)if(y>=0 && y<3 && x>=0 && x<3 && block[y][x]==string(regions[r].name))look=r;
	}
}

//======== 背包 ========
//吸血鬼沒有資源,魔力水改成恢復HP
string ether_info(){
	return jobs[job].full==0?"恢復30%HP":string(jobs[job].energy)+"全滿";
}

//消耗品的說明,順序是藥水、魔力水、食物、復活羽毛、礦石
const char* stuff_name[5]={"藥水","魔力水","食物","復活羽毛","礦石"};
string stuff_info(int n){
	const char* text[5]={"恢復40%HP,解除中毒和燃燒","","恢復15%HP","倒下時自動恢復一半HP,每張地圖一次","給鐵匠打造和強化裝備,也可以賣給商人"};
	return n==1?ether_info():text[n];
}

//接下來的委託:做到了的在最上面,拿過謝禮的在最下面
void draw_tasks(){
	const char* text[4]={"","進行中","做到了","完成"};
	const int order[3]={2,1,3},color[4]={0,15,14,8};
	int y=3;
	for(int n=0;n<3;n++)for(int t=0;t<TASKS;t++){
		Task& a=tasks[t];
		const int state=order[n];
		if(task_state[t]!=state || a.kind==SWAP)continue;
		put_text(y++,2,fill_line(text[state],8)+fill_line(string(a.name)+"("+a.map+")",24)+a.note+(state!=3 && a.amount>1?"  "+number(min(max(task_now(t),0),a.amount))+"/"+number(a.amount):""),color[state],96);
	}
	if(y==3)put_text(y,2,"還沒有接委託。路上的人有些需要幫忙,多跟他們說說話",8);
}

void say_pages(string name,string text);
void play_memory(int c);

//手記和記憶水晶的清單。還沒撿到的只說在哪一區
string found_line(bool found,string name,int m){
	return found?fill_line(name,24)+in_color("在"+string(maps[m].name)+"撿到的",7):in_color(fill_line("???",24)+"掉在"+region_name(maps[m].region)+"的某個地方",8);
}

//附近有怪物的時候,用一個東西會花一回合,回傳true
bool open_bag(){
	bool fighting=nearest_monster()<=10;
	string note;
	const char* tabs[4]={"道具","委託","手記","水晶"};
	int tab=0,cursor=0;
	while(true){
		int have[5]={potion,ether,food,feather,ore};
		clear_screen();
		put_title("背包","HP "+number(hp)+"/"+number(max_hp)+"  金幣"+number(gold));
		put_tabs(tabs,4,tab,50,11);
		if(tab==1){
			draw_tasks();
			put_keys("左右鍵換頁,按B返回");
			show();
			int key=read_key();
			if(key=='b' || key==KEY_ESC)return false;
			move_tab(key,tab,4);
			cursor=0;
			continue;
		}
		if(tab>=2){
			const int size=tab==2?BOOKS:CRYSTALS;
			vector<string> lines;
			for(int i=0;i<size;i++)lines.push_back(tab==2?found_line(found_book[i],books[i].name,find_map(books[i].map)):found_line(found_crystal[i],crystals[i].name,find_map(crystals[i].map)));
			draw_list(lines,cursor,3,1,20,70);
			put_keys("上下鍵選擇,按J或Enter再看一次,左右鍵換頁,按B返回");
			show();
			int key=read_key();
			if(key=='b' || key==KEY_ESC)return false;
			if(move_cursor(key,cursor,size))continue;
			if(move_tab(key,tab,4))cursor=0;
			else if(is_ok(key) && tab==2 && found_book[cursor])say_pages(books[cursor].name,books[cursor].text);
			else if(is_ok(key) && tab==3 && found_crystal[cursor])play_memory(cursor);
			continue;
		}
		for(int n=0;n<5;n++){
			put_picture(2+n*2,4,stuff_name[n],2);
			put_text(2+n*2,10,(n<3?number(n+1)+" ":"  ")+fill_line(stuff_name[n],10)+"x"+fill_line(number(have[n]),6)+stuff_info(n),have[n]>0?15:8);
			if(n<3)add_button(2+n*2,2,2,96,'1'+n);
			if(n!=4)put_text(3+n*2,12,"最多帶"+number(n==3?FEATHER_MAX:carry_max())+"個,多的會換成金幣",8);
		}
		put_text(13,2,"特殊的道具",14);
		for(int k=0;k<SLOT_ITEMS;k++){
			bool found=extra_slot[k]>0;
			if(found)put_picture(14+k,3,slot_item[k]);
			put_text(14+k,6,fill_line(found?slot_item[k]:"???",12)+number(extra_slot[k])+"/"+number(slot_limit[k])+"  "+(found?slot_info[k]:"還沒找到"),found?7:8);
		}
		put_text(18,6,codex?"圖鑑        按T可以看收集了哪些裝備":"???         聽說收藏家有賣圖鑑",codex?7:8);
		if(codex)put_picture(18,3,"圖鑑");
		put_text(20,2,string("你的資源是")+in_color(jobs[job].energy,jobs[job].color)+":"+jobs[job].energy_info,7,96);
		put_text(21,2,"祝福和果實:攻擊+"+number(bless[0])+"  HP上限+"+number(bless[1])+"  技能少等"+number(bless[2])+"回合",7);
		put_text(24,2,note,14);
		put_keys(string("按1到3使用,左右鍵看委託、手記和水晶")+(fighting?"(附近有怪物,會花一回合,而且要等"+number(eat_time())+"回合才能再用)":"")+",按B返回");
		show();
		int key=read_key();
		note="";
		if(key=='b' || key==KEY_ESC)return false;
		if(move_tab(key,tab,4) || key<'1' || key>'3')continue;
		if(limited(NO_ITEM)){
			note=wrong(string("這場比試")+limit_text[NO_ITEM]);
			continue;
		}
		if(have[key-'1']==0){
			note=wrong(string("沒有")+stuff_name[key-'1']+"了");
			continue;
		}
		if(fighting && eat_wait>0){
			note=wrong("戰鬥中剛吃過東西,還要等"+number(eat_wait)+"回合");
			continue;
		}
		bool sick=status[POISON]>0 || status[BURN]>0;
		bool full=hp==max_hp && !(key=='1' && sick);
		if(key=='2')full=jobs[job].full==0?hp==max_hp:energy==energy_max();
		if(full){
			note=wrong((key=='2'?string(jobs[job].energy):"HP")+"已經滿了");
			continue;
		}
		const int before=hp;
		if(key=='1'){
			potion--;
			cure(max(2,max_hp*2/5)*(wearing(ALCHEMY)?13:10)/10);
			status[POISON]=status[BURN]=0;
		}
		if(key=='2'){
			ether--;
			if(jobs[job].full==0)cure(max_hp*3/10);
			energy=energy_max();
		}
		if(key=='3'){
			food--;
			cure(max_hp*3/20*(wearing(ALCHEMY)?13:10)/10);
		}
		show_heal(before);
		did(NEED_MEALS);
		drunk=9; //這回合結束會先減1
		note="用了"+string(stuff_name[key-'1']);
		play_sound("治療");
		if(!fighting)continue;
		eat_wait=eat_time();
		message=note+" ";
		hurt="";
		return true;
	}
}

//======== 技能 ========
//清單上寫在名稱後面的種類,要裝備的被動多一個格子,裝備中是E
string skill_mark(int s){
	return string(skill_kind(skills[s]))+(skills[s].passive==2?passive_on(s)?"[E]":"[ ]":"");
}

//攻擊範圍用小方塊畫出來,黃色是角色。(x,y)是畫布上的位置
void draw_shape(string shape,int x,int y,int size){
	int left=x;
	for(size_t i=0;i<shape.size();i++){
		if(shape[i]=='/'){
			y+=size;
			x=left;
			continue;
		}
		add_fill(x,y,size-1,size-1,shape[i]=='P'?0xffe27a:shape[i]=='1'?0xff5a64:0x2c3258);
		x+=size;
	}
}

const char* not_yet(int s){
	return suit_number(s)!=-1?"還沒穿齊":"還沒學會";
}

//技能的詳細資料寫在右邊
void draw_skill(int s){
	Skill& a=skills[s];
	const int x=62,width=37;
	string icon=effect_picture(a.icon);
	panel(2,x-1,17,width+2);
	add_fill(x*8,2*16+4,40,40,0x2c3258);
	if(a.passive==0 && has_picture(icon)){
		add_picture(find_picture(icon),x*8+4,2*16+8).zoom=2;
	}
	else put_text(3,x+1,a.passive>0?"被動":a.icon,14);
	put_text(2,x+7,in_color(skill_name(s),15)+(has_skill(s)?"":in_color(string("  ")+not_yet(s),8)),7);
	put_text(3,x+7,string(skill_kind(a))+(a.passive>0?"":"  "+in_color(string(element_name[a.element])+"屬性",element_color[a.element])),7);
	if(a.passive>0){
		put_text(4,x+7,suit_number(s)!=-1?"穿齊套裝就有效":a.passive==1?"學會就有效,不用裝備":"按J裝備才有效",7);
		put_text(6,x,skill_info(a),15,width,4);
		return;
	}
	put_text(4,x+7,s<WEAPONS?"不用消耗":string(jobs[job].energy)+number(skill_cost(s))+"  等"+number(skill_wait(s))+"回合",7);
	int y=put_text(6,x,skill_info(a),15,width,3)+1;
	y=put_text(y,x,a.damage>0?power_text(s)+",現在是"+in_color(skill_effect(s),14):in_color(skill_effect(s),10),7,width)+1;
	if(a.special==SCORCH)y=put_text(y,x,"4回合內每回合扣"+number(max(1,attack_power/3))+"點HP",11,width)+1;
	if(rule_text(s)!="")y=put_text(y,x,rule_text(s),11,width,4)+1;
	if(s>=WEAPONS && has_skill(s)){
		int n=skill_level[s]+1;
		if(n>SKILL_MAX)put_text(y,x,"已經強化到最高了",14);
		else{
			y=put_text(y,x,in_color("強化到+"+number(n)+":",14)+upgrade_text(s,n),7,width,3)+1;
			put_text(y,x,"按J花"+number(n)+"點(有"+number(skill_points())+"點),消耗多10%",skill_points()>=n?14:8,width);
			add_button(y,x,1,width,'j');
		}
	}
	string shape=shape_of(s);
	int rows=count(shape.begin(),shape.end(),'/')+1;
	int size=rows>8?7:9;
	if(shape!="")draw_shape(shape,(x+width-12)*8,19*16-6-rows*size,size);
}

//把技能放進一格,已經放在別格就換過來
void set_slot(int n,int s){
	int w=weapon();
	for(int i=0;i<10;i++)if(slots[w][i]==s)slots[w][i]=slots[w][n];
	slots[w][n]=s;
}

//裝備或拿下一個被動,滿了就換掉裝最久的
void wear_passive(int s){
	int* end=passive_slot+passive_slots();
	int* here=find(passive_slot,end,s);
	if(here!=end)*here=-1;
	else{
		here=find(passive_slot,end,-1);
		if(here==end){
			copy(passive_slot+1,end,passive_slot);
			here--;
		}
		*here=s;
	}
	update_stats();
}

//穿齊第n套會有什麼
string suit_effect(int n){
	Skill& a=skills[suit_skill(n)];
	return a.passive>0?skill_info(a):string("招式「")+a.name+"」"+a.info;
}
//一套有哪幾件:穿著的是黃色,有的是白色,還沒有的是灰色
string suit_pieces(int n){
	istringstream pieces(suits[n].pieces);
	string name,text;
	while(pieces>>name)text+=in_color(name,is_worn(find_item(name))?14:owned[find_item(name)]?15:8)+" ";
	return text;
}

//五頁:職業的技能、一種武器的招式和屬性點、每把武器自己的招式、導師教的招式、套裝
void draw_item(int i,int y,int x,int height,int width);
void open_skill(){
	const char* tabs[5]={"職業","熟練度","每把武器","導師","套裝"};
	int tab=0;
	int look=weapon();     //熟練度這一頁正在看哪種武器
	int cursor[5]={0,0,0,0,0};
	string note;
	while(true){
		int w=weapon();
		vector<string> lines;
		vector<int> skill;     //每一列是哪個技能,-1不是技能,-2到-5是屬性點
		string info;
		if(tab==0){
			info=string(jobs[job].name)+number(level)+"級。技能點還有"+number(skill_points())+"點,每升1級得到1點";
			for(int i=0;i<=LEVELS;i++){ //0和1是一開始就會的
				bool gift=i>1 && level_gift[i].kind!=LEARN;
				int s=JOB_SKILLS+job*LEARNS+(i>1?level_gift[i].value:i);
				lines.push_back(in_color(fill_line(number(max(i,1))+"級",6)+(gift?gift_text(i):fill_line(skill_name(s),14)+fill_line(skill_mark(s),9)+(skills[s].passive==0?skill_effect(s):"")),level>=i?15:8));
				skill.push_back(gift?-1:s);
			}
		}
		if(tab==1){
			info=string(weapon_name[look])+"的熟練度"+number(mastery(look))+"級,打中"+number(hits[look])+"次。單數級學會招式,雙數級得到屬性點。按Q看別種武器";
			lines.push_back(string("普通攻擊  ")+skills[look].name);
			skill.push_back(look);
			for(int i=1;i<=(job==EXPERT?MASTERY_MAX:MASTER);i++){
				int s=mastery_skill(look,i);
				bool have=mastery(look)>=i;
				string text=s==-1?"屬性點+2":fill_line(skill_name(s),14)+fill_line(skill_mark(s),9)+(skills[s].passive==0?skill_effect(s):"");
				lines.push_back(in_color(fill_line(number(i)+"級",6)+(have?text:fill_line(s==-1?"屬性點+2":skills[s].name,14)+"打中"+number(master_need[i-1])+"次"),have?15:8));
				skill.push_back(s);
			}
			for(int i=0;i<4;i++){
				lines.push_back(string("加點  ")+fill_line(point_name[i],14)+number(points[look][i])+"/"+number(POINT_MAX)+"   還有"+number(free_points(look))+"點");
				skill.push_back(-2-i);
			}
		}
		if(tab==2){
			int full=0;
			for(int n=0;n<ARMS+NEW_ARMS;n++){
				int i=arm_item(n);
				int s=arm_skill(i);
				if(!owned[i] && arm_hits[i]==0)continue;
				bool have=has_skill(s);
				full+=have;
				lines.push_back(in_color(fill_line(items[i].name,11)+(have?fill_line(skill_name(s),14)+fill_line(skill_mark(s),9)+(skills[s].passive==0?skill_effect(s):"")
					:fill_line(skills[s].name,14)+"打中"+number(arm_hits[i])+"/"+number(arm_need(i))+"次"),have?15:8));
				skill.push_back(s);
			}
			info="每一把武器練滿,都會學到它自己的招式,拿別把武器也能用。練滿"+number(full)+"/"+number(ARMS+NEW_ARMS)+"把";
		}
		if(tab==3){
			info="通過導師的挑戰才拿得到。職業導師在綠葉鎮,武器導師在各地的小鎮";
			for(int n=0;n<JOBS+FIST;n++){
				if(n<JOBS && n!=job)continue;
				for(int i=0;i<STAGES;i++){
					int s=MASTER_SKILLS+n*STAGES+i;
					int item=present_of(s);
					bool have=item==-1?has_skill(s):owned[item];
					lines.push_back(in_color(fill_line(n<JOBS?jobs[n].name:weapon_name[n-JOBS],9)+number(i+1)+"階 "+(!have?fill_line(skills[s].name,14)+monster_type[MENTORS+n].name
						:item!=-1?fill_line(skills[s].name,14)+"裝備":fill_line(skill_name(s),14)+fill_line(skill_mark(s),9)+(skills[s].passive==0?skill_effect(s):"")),have?15:8));
					skill.push_back(s);
				}
			}
		}
		if(tab==4){
			info="一套裝備全部穿在身上就有效,拿下一件就沒有了。黃色是穿著的,灰色是還沒有的";
			int hidden=0; //有其中一件才知道
			for(int n=0;n<SUITS;n++){
				int s=suit_skill(n);
				bool known=false;
				for(int i=0;i<ITEMS;i++)known=known || (owned[i] && suit_of(i)==n);
				hidden+=!known;
				if(!known)continue;
				lines.push_back(in_color(fill_line(suits[n].name,6)+number(suit_worn(n))+"/"+number(suit_size(n))+" "+fill_line(skills[s].name,11),has_skill(s)?14:15)+suit_pieces(n));
				skill.push_back(s);
			}
			if(hidden>0){
				lines.push_back(in_color("還有"+number(hidden)+"套沒有找到",8));
				skill.push_back(-1);
			}
		}
		int& c=cursor[tab];
		c=min(c,(int)lines.size()-1);
		int s=skill[c];
		clear_screen();
		put_title("技能");
		put_tabs(tabs,5,tab,9,11);
		put_text(1,1,info,11,98);
		draw_list(lines,c,2,1,17,59);
		if(present_of(s)!=-1)draw_item(present_of(s),2,61,17,38);
		else if(s>=0)draw_skill(s);
		else if(s<=-2)put_text(3,62,"按J加1點。只有用"+string(weapon_name[look])+"的時候有效",15,36,2);
		else put_text(3,62,tab==4?"拿到其中一件就會列出來":"升級得到的能力",7);
		put_text(19,1,string("技能欄(")+(job==MONK?"拳":weapon_name[w])+")  每種武器分開記",14);
		for(int n=0;n<10;n++){
			int t=slots[w][n];
			put_text(20+n/5,1+n%5*20,number((n+1)%10)+" "+(t==-1?"--":skill_name(t)),t==-1?8:skill_fits(t,w)?15:8);
			add_button(20+n/5,1+n%5*20,1,18,'0'+(n+1)%10);
		}
		put_text(22,1,"被動欄 "+number(passive_slots())+"/"+number(PASSIVES)+"格",14);
		for(int n=0;n<PASSIVES;n++){
			int t=passive_slot[n];
			bool open=n<passive_slots();
			put_text(22+n/3,20+n%3*26,t==-1?open?"[空的]":"(要找到領悟之書)":skills[t].name,t==-1?8:15);
		}
		put_text(25,1,note,14,98);
		put_text(26,1,"強化會讓傷害變高、少等幾回合,+3和+5還會多出新的效果,但是消耗也會增加",8);
		put_keys("左右鍵換頁,上下鍵選擇,1到0放進技能欄,J強化、裝備被動或加點,Q看別種武器,C返回");
		show();
		int key=read_key();
		note="";
		if(key=='c' || key==KEY_ESC)return;
		if(key==KEY_ROW+c)continue; //強化要按下面的J,才不會不小心點到
		if(move_cursor(key,c,lines.size()) || move_tab(key,tab,5))continue;
		if(key=='q'){
			do look=(look+1)%WEAPONS;
			while((look==FIST)!=(job==MONK)); //武僧只有拳
			tab=1;
			play_sound("游標");
		}
		else if(present_of(s)!=-1 && (is_ok(key) || (key>='0' && key<='9')))note="這是導師送的裝備,拿到以後按V在裝備頁戴上";
		else if(key>='0' && key<='9'){
			if(s<WEAPONS)note=wrong(s>=0?"普通攻擊固定是J":"把游標移到技能上再按數字");
			else if(!has_skill(s))note=wrong(not_yet(s));
			else if(skills[s].passive>0)note=wrong(skills[s].passive==1?"這個被動學會就有效,不用裝備":"被動不能放進技能欄,按J裝備");
			else if(!skill_fits(s,w))note=wrong(string("要拿著")+weapon_name[skill_weapon(s)]+"才能用");
			else{
				set_slot((key-'0'+9)%10,s);
				play_sound("裝備");
				note=string(skills[s].name)+"放進第"+string(1,(char)key)+"格了";
			}
		}
		else if(is_ok(key) && s>=WEAPONS){
			int n=skill_level[s]+1;
			if(!has_skill(s))note=wrong(not_yet(s));
			else if(skills[s].passive==1)note="這個被動學會就有效,不用裝備";
			else if(skills[s].passive==2){
				wear_passive(s);
				play_sound("裝備");
				note=string(passive_on(s)?"裝備了":"拿下了")+skills[s].name;
			}
			else if(n>SKILL_MAX)note=wrong("已經強化到最高了");
			else if(skill_points()<n)note=wrong("技能點不夠,要"+number(n)+"點。每升1級得到1點");
			else{
				skill_level[s]++;
				play_sound("強化");
				note=skill_name(s)+"!"+upgrade_text(s,n);
			}
		}
		else if(is_ok(key) && s<=-2){
			int i=-2-s;
			if(free_points(look)<=0)note=wrong("沒有屬性點了,熟練度每2級可以得到2點。想重新分配,商店有賣洗點捲軸");
			else if(points[look][i]==POINT_MAX)note=wrong("這一項已經加滿了");
			else{
				points[look][i]++;
				update_stats();
				play_sound("確定");
			}
		}
	}
}

//======== 職業 ========
//選一個職業,取消就回傳-1
int choose_job(int cursor){
	vector<string> lines,icons;
	for(int j=0;j<JOBS;j++){
		lines.push_back(jobs[j].name);
		icons.push_back(jobs[j].name);
	}
	while(true){
		Job& a=jobs[cursor];
		clear_screen();
		put_title("選擇職業");
		draw_list(lines,cursor,3,1,JOBS,18,true,&icons);
		panel(1,21,26,78);
		add_fill(23*8,2*16,96,96,0x2c3258);
		put_picture(2,23,a.name,6);
		put_text(2,37,a.name,14);
		put_text(3,37,a.info,15,60,2);
		put_text(5,37,in_color(a.energy,a.color)+":"+a.energy_info,7,60,2);
		put_text(7,37,string("一開始的武器:")+a.weapon+"("+weapon_name[items[find_item(a.weapon)].weapon]+")",7);
		put_text(8,23,"升級會學到的技能和被動(被動[ ]要在技能頁裝備)",11);
		for(int n=0;n<LEARNS;n++){
			int s=JOB_SKILLS+cursor*LEARNS+n;
			int i=LEVELS;
			while(i>1 && (level_gift[i].kind!=LEARN || level_gift[i].value!=n))i--;
			put_text(9+n,23,fill_line(number(i)+"級",5)+fill_line(skills[s].name,13)+fill_line(skill_kind(skills[s])+string(skills[s].passive==2?"[ ]":""),8)+skill_info(skills[s]),7,75);
		}
		put_text(27,2,"練熟武器也會學到招式,同一種武器每個職業學到的不一樣,每把武器練滿還有自己的招式",8);
		put_keys("上下鍵選擇,按J或Enter確定,按Esc返回");
		show();
		int key=read_key();
		if(key==KEY_ESC)return -1;
		if(move_cursor(key,cursor,JOBS) || !is_ok(key))continue;
		play_sound("確定");
		return cursor;
	}
}

//======== 裝備 ========
//穿上或拿下。戒指、項鍊和神格可能有好幾格,滿了就換掉戴最久的
void wear(int i){
	int kind=items[i].kind;
	vector<int> list; //這一種可以放在哪幾格
	for(int n=0;n<WORN;n++)if(slot_kind[n]==kind && slot_open(n))list.push_back(n);
	int* here=find(equip,equip+WORN,i);
	if(kind==0)equip[0]=i;
	else if(here!=equip+WORN)*here=-1;
	else{
		size_t n=0;
		while(n<list.size() && equip[list[n]]!=-1)n++;
		if(n==list.size()){
			for(n=0;n+1<list.size();n++)equip[list[n]]=equip[list[n+1]];
		}
		equip[list[n]]=i;
	}
	update_stats();
	bool all=true;
	for(int n=0;n<9;n++)if(equip[n]==-1)all=false;
	if(all)unlock(20);
}

//攻擊、防禦和生命,清單上寫短的
string item_numbers(int i,bool brief){
	const char* name[2][3]={{"攻擊","防禦","生命"},{"攻","防","HP"}};
	const int n[3]={item_attack(i),item_defense(i),item_life(i)};
	string text;
	for(int k=0;k<3;k++)if(n[k]!=0)text+=string(name[brief][k])+(n[k]>0?"+":"")+number(n[k])+" ";
	return text;
}

//裝備的效果,寫在右邊的詳細資料
string item_text(int i){
	Item& a=items[i];
	ostringstream text;
	text<<item_numbers(i,false);
	if(a.energy>0)text<<"資源上限+"<<a.energy<<"% ";
	if(a.crit>0)text<<"暴擊+"<<a.crit<<"% ";
	if(a.element!=NONE)text<<in_color(string(element_name[a.element])+(a.kind==0?"屬性 ":"屬性傷害少10% "),element_color[a.element]);
	if(a.trait!=0)text<<trait_text(a.trait);
	return text.str();
}

//清單上寫短的。真的放不下就從最後面省略,所以數值和特殊能力寫在前面
string item_brief(int i){
	Item& a=items[i];
	const string element=a.element==NONE?"":in_color(string(element_name[a.element])+(a.kind==0?"":"抗"),element_color[a.element])+" ";
	string text=item_numbers(i,true)+(a.kind==0?element:"");
	if(a.trait!=0)text+=string(traits[a.trait].brief)+" ";
	if(a.energy>0)text+="資源+"+number(a.energy)+"% ";
	if(a.crit>0)text+="暴擊+"+number(a.crit)+"% ";
	if(a.kind!=0)text+=element;
	return text.substr(0,text.find_last_not_of(' ')+1);
}

//這件東西在哪裡找得到,只說大概
string item_from(int i){
	string name=items[i].name;
	int shop=items[i].shop;
	for(int j=0;j<JOBS;j++)if(name==jobs[j].weapon)return string(jobs[j].name)+"一開始就有";
	if(shop>=RECIPE)return string("到")+region_name(shop-RECIPE)+"後鐵匠的配方,要"+need_text[items[i].need][0]+number(items[i].amount)+need_text[items[i].need][1];
	if(shop==LUCKY_BAG)return region_name(items[i].tier)+"的福袋";
	if(shop>=TRADER)return region_name(shop-TRADER)+"的流浪商人";
	if(shop==COLLECTOR)return "收藏家三姊妹的店";
	for(int t=0;t<TASKS;t++)if(name==tasks[t].gift)return region_name(maps[find_map(tasks[t].map)].region)+(tasks[t].kind==SWAP?string("的舊貨爺爺,用")+tasks[t].what+"換":"有人的委託");
	if(shop>=FORGE)return string("打倒")+region_name(shop-FORGE)+"的"+(shop-FORGE==REGIONS-1?"終焉王":"終極王")+"以後,請鐵匠打造";
	for(int k=BOSSES;k<MENTORS;k++)if(name==monster_type[k].gift && monster_type[k].home[0]!=0)
		return string("打倒")+rank_name[monster_type[k].rank]+(beaten[k]?monster_type[k].name:"???")+"("+region_name(maps[find_map(monster_type[k].home)].region)+")";
	for(int r=0;r<REGIONS;r++){
		if(name==regions[r].god)return string("打倒")+region_name(r)+"的"+(r==REGIONS-1?"終焉王":"終極王");
		if(name==regions[r].elder_gift)return string("完成")+region_name(r)+"村長的懸賞";
	}
	for(int c=0;c<CHESTS;c++){
		if(name!=chests[c].item)continue;
		const char* kind[3]={"的寶箱","的寶箱(小心會咬人)","藏在密室裡的寶箱"};
		return region_name(maps[chest_map(c)].region)+kind[chests[c].kind];
	}
	for(int s=MASTER_SKILLS;s<ART_SKILLS;s++)if(present_of(s)==i)return string(monster_type[MENTORS+(s-MASTER_SKILLS)/STAGES].name)+"第"+number((s-MASTER_SKILLS)%STAGES+1)+"階的獎勵";
	return shop>=0?region_name(shop)+"的商店":"???";
}

//導師的獎勵是什麼種類和它的說明,招式和裝備都可以
string reward_kind(int s){
	return present_of(s)==-1?skill_kind(skills[s]):kind_name[items[present_of(s)].kind];
}
string reward_text(int s){
	return present_of(s)==-1?skill_info(skills[s])+"  "+rule_text(s):item_text(present_of(s));
}

//強化到+n會有的數值
string upgrade_numbers(int i,int n){
	const int old=upgrade[i];
	upgrade[i]=n;
	string text=items[i].kind==0?"攻擊"+number(item_attack(i)):"防禦"+number(item_defense(i))+" 生命"+number(item_life(i));
	upgrade[i]=old;
	return text;
}

//一件裝備的詳細資料。武器會寫練滿學到什麼
void draw_item(int i,int y,int x,int height,int width){
	panel(y,x,height,width);
	add_fill(x*8+10,y*16+8,72,72,0x2c3258);
	put_picture(y,x+1,items[i].name,4);
	if(!drawings.empty() && has_picture(items[i].name)){
		drawings.back().x+=6;
		drawings.back().y+=12;
	}
	const int left=x+12;
	put_text(y+1,left,item_name(i),14,width-13);
	put_text(y+2,left,string(kind_name[items[i].kind])+(items[i].kind==0?string("(")+weapon_name[items[i].weapon]+")":""),7);
	int row=max(put_text(y+3,left,string("來源:")+item_from(i),8,width-13,3)+1,y+5);
	if(can_upgrade(i)){
		const int limit=upgrade_limit(i);
		put_text(row,x+2,"最多強化到+"+number(limit)+(upgrade[i]<limit?" 下一級"+upgrade_numbers(i,upgrade[i]+1):""),7,width-4);
	}
	row=put_text(row+1,x+2,item_text(i),15,width-4,items[i].kind==0?3:y+height-row-2)+1;
	const int suit=suit_of(i);
	if(suit!=-1){
		const bool on=has_skill(suit_skill(suit));
		row=put_text(row,x+2,string(suits[suit].name)+"套裝 "+number(suit_worn(suit))+"/"+number(suit_size(suit)),on?14:11)+1;
		row=put_text(row,x+2,suit_pieces(suit),8,width-4,2)+1;
		if(row<y+height)row=put_text(row,x+2,"穿齊:"+suit_effect(suit),on?14:7,width-4,min(4,y+height-row))+1;
	}
	if(items[i].kind!=0)return;
	int s=arm_skill(i);
	string progress=has_skill(s)?in_color("練滿了",14):number(arm_hits[i])+"/"+number(arm_need(i));
	row=put_text(row,x+2,"練滿會學到"+in_color(string("「")+skills[s].name+"」",11)+skill_kind(skills[s])+"("+progress+")",7,width-4,2)+1;
	if(row<y+height)put_text(row,x+2,skill_info(skills[s]),7,width-4,min(3,y+height-row));
}

//最上面選分類,左右鍵換分類,上下鍵選裝備
void open_equip(){
	int kind=0;
	int cursor=0;
	string note;
	while(true){
		vector<int> list;
		vector<string> lines,icons;
		for(int i=0;i<ITEMS;i++)if(owned[i] && items[i].kind==kind)list.push_back(i);
		for(size_t n=0;n<list.size();n++){
			int i=list[n];
			lines.push_back(in_color(is_worn(i)?"E ":"  ",14)+fill_line(item_name(i),14)+(kind==0?fill_line(weapon_name[items[i].weapon],5)+(arm_hits[i]>=arm_need(i)?in_color("滿 ",14):"   "):"")+item_brief(i));
			icons.push_back(items[i].name);
		}
		cursor=min(cursor,max((int)list.size()-1,0));
		clear_screen();
		put_title("裝備");
		put_tabs(kind_name,KINDS,kind,8,7);
		if(list.empty())put_text(3,3,kind==7?"還沒有神格,打倒終極王就會得到":kind==8?"還沒有這種飾品,收藏家的店有賣":"還沒有這種裝備,打開寶箱或去商店找找看",8);
		draw_list(lines,cursor,2,1,15,59,true,&icons);
		if(!list.empty())draw_item(list[cursor],2,62,15,37);
		put_text(17,1,"現在穿著",14);
		const int order[WORN]={0,1,2,3,4,5,6,7,8,9,12,10,11,13}; //多開的格子要在同一種的正下方
		for(int k=0;k<WORN;k++){
			int n=order[k];
			int y=18+k/5,x=1+k%5*20;
			int i=equip[n];
			put_text(y,x,kind_name[slot_kind[n]],8);
			if(i!=-1 && has_picture(items[i].name))put_picture(y,x+4,items[i].name);
			put_text(y,x+7,i!=-1?item_name(i):slot_open(n)?"--":"(鎖著)",i==-1?8:15,13);
		}
		put_text(22,1,"現在    攻擊"+number(attack_power)+"  防禦"+number(defense)+"  HP上限"+number(max_hp)+"  暴擊"+number(crit)+"%",7);
		if(!list.empty()){ //先試穿看看數值會變成多少
			int old[WORN];
			int old_hp=hp;
			int old_energy=energy;
			int old_attack=attack_power,old_defense=defense,old_max=max_hp,old_crit=crit;
			string old_message=message;
			memcpy(old,equip,sizeof(old));
			bool had=achieved[20];
			achieved[20]=true;
			wear(list[cursor]);
			int now[4]={attack_power,defense,max_hp,crit},before[4]={old_attack,old_defense,old_max,old_crit};
			const char* name[4]={"攻擊","  防禦","  HP上限","  暴擊"};
			string text="按J以後 ";
			for(int n=0;n<4;n++)text+=string(name[n])+in_color(number(now[n]),now[n]>before[n]?10:now[n]<before[n]?12:15)+(n==3?"%":"");
			put_text(23,1,text,15);
			achieved[20]=had;
			memcpy(equip,old,sizeof(old));
			update_stats();
			hp=old_hp;
			energy=old_energy;
			message=old_message;
		}
		string worn_suits;
		for(int n=0;n<SUITS;n++)if(suit_worn(n)>0)worn_suits+=in_color(string("  ")+suits[n].name+number(suit_worn(n))+"/"+number(suit_size(n)),has_skill(suit_skill(n))?14:8);
		if(worn_suits!="")put_text(24,1,"套裝"+worn_suits,7,98);
		put_text(25,1,note,14,98);
		put_keys("左右鍵換分類,上下鍵選擇,按J或Enter裝備(再按一次拿下來),按V返回");
		show();
		int key=read_key();
		note="";
		if(key=='v' || key==KEY_ESC)return;
		if(move_cursor(key,cursor,list.size()))continue;
		if(move_tab(key,kind,KINDS))cursor=0;
		else if(is_ok(key) && !list.empty()){
			if(kind==0 && duel>=JOBS)note=wrong("武器導師的比試不能換武器");
			else{
				wear(list[cursor]);
				play_sound("裝備");
				const int suit=suit_of(list[cursor]);
				if(kind==0)note=string("換成")+item_name(equip[0])+(job==MONK?"":",技能欄也跟著換了");
				else if(suit!=-1 && has_skill(suit_skill(suit))){
					put_skill(suit_skill(suit));
					note=string("穿齊")+suits[suit].name+"套裝了!"+suit_effect(suit);
				}
			}
		}
	}
}

//直接換成下一把武器
void next_weapon(){
	if(duel>=JOBS){
		message=wrong("武器導師的比試不能換武器");
		return;
	}
	int old=equip[0];
	int i=old;
	do i=(i+1)%ITEMS;
	while(!owned[i] || items[i].kind!=0);
	if(i==old){
		message=wrong("還沒有其他武器,打開寶箱找找看");
		return;
	}
	equip[0]=i;
	update_stats();
	play_sound("裝備");
	message="換成"+item_name(i)+"("+weapon_name[items[i].weapon]+")";
}

//======== 圖鑑 ========
//收藏家賣的圖鑑:看看還少哪些裝備,在哪裡找得到
void open_codex(){
	if(!codex){
		message=wrong("還沒有圖鑑。綠葉鎮的收藏家莫莉有賣");
		return;
	}
	int kind=0;
	int cursor=0;
	while(true){
		vector<int> list;
		vector<string> lines,icons;
		int have=0;
		for(int i=0;i<ITEMS;i++){
			if(items[i].kind!=kind)continue;
			list.push_back(i);
			have+=owned[i];
			lines.push_back(in_color(owned[i]?fill_line(items[i].name,11)+item_brief(i):fill_line("???",11)+item_from(i),owned[i]?15:8));
			icons.push_back(owned[i]?items[i].name:"");
		}
		clear_screen();
		put_title("圖鑑");
		put_tabs(kind_name,KINDS,kind,8,7);
		put_text(0,74,"全部 "+number(count(owned,owned+ITEMS,true))+"/"+number(ITEMS),14);
		put_text(1,1,string(kind_name[kind])+" "+number(have)+"/"+number(list.size()),11);
		draw_list(lines,cursor,2,1,25,59,true,&icons);
		if(owned[list[cursor]])draw_item(list[cursor],2,62,20,37);
		else{
			panel(2,62,20,37);
			put_text(4,64,"還沒找到",8);
			put_text(6,64,"來源:"+item_from(list[cursor]),7,33,4);
		}
		put_keys("左右鍵換分類,上下鍵選擇,按T返回");
		show();
		int key=read_key();
		if(key=='t' || key==KEY_ESC)return;
		if(!move_cursor(key,cursor,list.size()) && move_tab(key,kind,KINDS))cursor=0;
	}
}
