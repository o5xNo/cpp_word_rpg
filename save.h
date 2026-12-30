//遊戲目前的狀態、存檔讀檔和成就
//要存檔的變數都放在這裡,新增變數時也要加進下面的parts

const int MAX=40;       //地圖最大是40*40
const int MONSTERS=20;  //每張地圖最多幾隻怪物
const int SUMMON=12;    //0到11是地圖原本的怪物(王在最前面),12以後留給王召喚
const int SHOTS=160;    //最多有幾個丟出來的東西
const int BLASTS=16;    //最多有幾個過幾回合會爆炸的範圍
struct Monster{
	int type,y,x,hp,max_hp,damage;
	int frozen; //幾回合不能動
	int immune; //王剛被控制過,還有幾回合不會再被控制
	int burn;   //還要燃燒或中毒幾回合
	int fuse;   //炸彈怪的倒數
	int owner;  //被第幾隻怪物召喚出來的,-1是沒有
	//招式,每隻怪物各自倒數
	int skill;  //正在放哪一招,-1是沒有
	int time;   //倒數,0是正在發動
	int rest;   //還要幾回合才會放下一招
	int turn;   //下一次輪到自己的第幾招
	int left;   //還要打多少傷害才能打斷
	int once;   //血量少的時候才用的招式用過幾個
	int element;//魔王會換屬性
	int curse[CURSES],curse_power[CURSES]; //繳械、重傷那些狀態還剩幾回合、百分之幾
	bool threw; //上一招是馬上丟出去的
	int combo;  //連招打到第幾招,0是打完了
	int extra;  //這回合結束時要多丟東西(1)或留記號(2)
	bool awake; //王醒了沒有。小王會睡在路上,靠近或打牠才會醒
};
//丟出來的東西:直直往前飛的、丟到定點的、陷阱
struct Shot{
	int skill;     //哪一招,-1是空的
	int type;      //哪一種怪物丟的
	int damage,element;
	int y,x;       //現在的位置,丟到定點的是落點
	int dy,dx;     //每一步往哪裡走
	int from_y,from_x; //從哪裡丟出來的,畫面上用
	int time;      //丟到定點的還要幾回合落地,其他的是已經出現幾回合
};

//過幾回合會爆炸的地方:王的絕招和照順序爆炸的大招
struct Blast{
	int skill;     //哪一招,-1是空的
	int kind;      //ECHO FLIP MARKS,0是照順序爆炸的
	int damage,least,element; //least是最少要扣掉最大HP的百分之幾
	int time;      //還有幾回合爆炸
	int first;     //剩幾回合的時候第一次讓玩家看到
	char area[MAX][MAX]; //1是會爆炸的格子
};

//角色
int hard;              //難度 0簡單 1普通 2困難
int job;               //職業
int hp,level,experience,gold;
int energy;            //資源目前有多少
int potion,ether,food,ore,feather; //藥水 魔力水 食物 礦石 復活羽毛
int bless[3];          //石碑的祝福和果實:攻擊、生命、技能少等幾回合
bool owned[ITEMS];
int upgrade[ITEMS];    //強化等級
int arm_hits[ITEMS];   //每把武器自己的熟練度
int equip[WORN];       //身上每一格的裝備,-1是沒有
int extra_slot[SLOT_ITEMS]; //找到幾個增加格子的特殊道具
int hits[WEAPONS];     //熟練度,每次打中加1
int points[WEAPONS][4];//專屬屬性點加在哪裡
int slots[WEAPONS][10];//每種武器各自記住1到0放了哪些技能,-1是空的
int passive_slot[PASSIVES]; //裝備中的被動,-1是空的
int waiting[SKILLS];   //技能還要等幾回合
int skill_level[SKILLS]; //技能強化到+幾
int guard,boost,hidden,regrow; //格擋、傷害提升、隱身、持續恢復還剩幾回合
int barrier;           //再幾回合才會自動擋下攻擊
int buff_time[SWIFT],buff_power[SWIFT]; //招式順便給自己的強化:傷害、減傷、暴擊,還剩幾回合、百分之幾
int enchant,enchant_time; //附魔的屬性、還剩幾回合
int last_weapon;       //上次打中怪物是用哪種武器
//改變打法的裝備要記住的事:幾回合沒有攻擊、連續打中幾次、連續移動幾格、剛擋下攻擊、上次攻擊的屬性
int charge,streak,walked,riposte,last_element;
//上次攻擊是普通攻擊(1)還是技能(2)、數第幾次攻擊、被打中以後的復仇還剩幾回合、多出來的HP變成的護盾、奇蹟還要等幾回合、這場戰鬥幾回合了
int last_kind,beats,revenge,shell,miracle,fight_time;
//打倒怪物以後的氣勢還剩幾回合、最近兩次攻擊的招式(0是沒有)、同一招連續用了幾次、連續幾次沒有暴擊、幾回合沒被打中、還要慢慢扣的HP、吃喝以後還有幾回合、剛用完攻擊技能
int rush,recent[2],same,unlucky,calm,owed,drunk,follow;
int status[STATUSES];  //中毒那些狀態還剩幾回合
//目前的地圖
int cur_map,rows,cols;
int py,px;             //角色的位置
int facing;            //上次移動或攻擊的方向,0上 1右 2下 3左
int map[MAX][MAX];
int pool[MAX][MAX];    //地上的液體還會留幾回合
int chest_y[CHESTS],chest_x[CHESTS];
Monster monsters[MONSTERS];
Shot shots[SHOTS];
Blast blasts[BLASTS];
bool fountain_used;
int cur_event;         //這張地圖的「？」是哪一件事,-1是沒有
bool unhurt;           //打這隻王還沒受過傷
int scar,scar_time; //易傷幾層、還剩幾回合
bool feather_used;     //在這張地圖用過復活羽毛了,離開之前不能再用
int eat_wait;          //戰鬥中還要幾回合才能再喝藥水或吃東西
bool seen_skill[BOSS_SKILLS]; //看過的招式,狂暴的王用的時候就不會再畫出範圍
char danger[MONSTERS][MAX][MAX]; //每隻怪物的招式範圍。1是紅色的格子,2是範圍的中心,-1是安全圈
//世界
int round_no;          //第幾輪,打倒終焉王之後可以從頭再來。0是第一輪
int home;              //倒下後回到哪一張地圖
bool visited[MAPS];
bool unlocked[MAPS][4];//打開過的捷徑,門的兩邊都會記
bool met[PERSONS];     //跟這個人說過這一列的話
bool codex;            //買了圖鑑
bool opened[CHESTS];
bool blessed[MAPS];    //石碑用過了
bool found_book[BOOKS]; //撿到的日記和書
bool found_crystal[CRYSTALS]; //看過的記憶水晶
int gather_left[MAPS]; //還能採集幾次
int monsters_left[MAPS]; //還有幾隻怪物,-1是還沒去過
int left_turn[MAPS];   //上次離開是第幾回合
bool beaten[MONSTER_TYPES]; //打倒過的王
bool elder_met[REGIONS],elder_done[REGIONS];
int mentor_stage[JOBS+FIST]; //通過了每位導師的幾個階段
int duel;              //正在跟第幾位導師比試,-1是沒有
int duel_home;         //比試完回到哪一張地圖
int duel_turns,duel_hits,duel_hp; //比試了幾回合、被打中幾次、上回合的HP
int quest_kind;        //懸賞:0沒有 1打倒怪物 2打倒小王 3帶東西來 4去看看某張地圖
int quest_type;        //哪一種怪物、哪一隻小王、0礦石1食物,或是哪一張地圖
int quest_left;        //還要幾隻或幾個
int task_state[TASKS]; //委託:0還沒接 1接了 2做到了 3拿過謝禮
int task_count[TASKS]; //打倒了幾隻、信送到了沒有,COUNT是接下來的時候已經做過幾次
//紀錄
int turns,kills,deaths,fishes,weak_hits,quests,shots_hit;
bool used_weapon[WEAPONS],used_element[7];
int elites;            //打倒幾隻菁英怪
int deeds[DEEDS];      //配方條件要數的事,順序跟NEED_BLOCKS後面一樣

string message; //角色做了什麼
string hurt;    //怪物做了什麼

//文字裡的顏色記號是字元1加上顏色,顏色0是原本的顏色。裡面已經有別的顏色的話,用完要換回外面的顏色
string in_color(string text,int color){
	for(size_t i=0;(i=text.find('\1',i))!=string::npos;i+=2)if(text[i+1]==0)text[i+1]=(char)color;
	return string("\1")+(char)color+text+"\1"+(char)0;
}

const char* save_folder="save";
const int SLOTS=50; //第0格是自動存檔,1到50是玩家自己的
//加減變數或改陣列大小時SAVE_VERSION要加1,舊存檔才不會讀錯
const int SAVE_VERSION=9,OLD_VERSION=4,OLDER=SAVE_VERSION-OLD_VERSION;
//第4到8版也讀得到,只是每一種東西比較少,也沒有parts最後面那幾個變數
const int OLD_ITEMS[OLDER]={214,222,335,475,476},OLD_SKILLS[OLDER]={SUIT_SKILLS,SUIT_SKILLS,SUIT_SKILLS+OLD_SUITS+OLD_ARMS,671,671},NEW_PARTS[OLDER]={25,25,12,2,1};
const int OLD_MAPS[OLDER]={153,153,153,209,210},OLD_CHESTS[OLDER]={196,196,196,253,253},OLD_PERSONS[OLDER]={65,65,65,98,100};
const int OLD_TYPES[OLDER]={198,198,198,198,205},OLD_BOSS_SKILLS[OLDER]={384,384,384,384,396};
struct Part{
	void* data;
	size_t size;
};
#define PART(x) {&x,sizeof(x)}
Part parts[]={
	PART(hard),PART(job),PART(hp),PART(level),PART(experience),PART(gold),PART(energy),
	PART(potion),PART(ether),PART(food),PART(ore),PART(feather),PART(bless),
	PART(owned),PART(upgrade),PART(arm_hits),PART(equip),PART(extra_slot),PART(hits),PART(points),PART(slots),PART(passive_slot),PART(waiting),PART(skill_level),
	PART(guard),PART(boost),PART(hidden),PART(regrow),PART(barrier),PART(buff_time),PART(buff_power),PART(enchant),PART(enchant_time),PART(last_weapon),PART(status),PART(scar),PART(scar_time),
	PART(cur_map),PART(rows),PART(cols),PART(py),PART(px),PART(facing),PART(map),PART(pool),
	PART(chest_y),PART(chest_x),PART(monsters),PART(shots),PART(blasts),PART(fountain_used),PART(cur_event),PART(unhurt),PART(feather_used),PART(eat_wait),PART(seen_skill),PART(danger),
	PART(round_no),PART(home),PART(visited),PART(unlocked),PART(met),PART(codex),
	PART(opened),PART(blessed),PART(gather_left),PART(monsters_left),PART(left_turn),
	PART(beaten),PART(elder_met),PART(elder_done),PART(mentor_stage),PART(duel),PART(duel_home),PART(duel_turns),PART(duel_hits),PART(duel_hp),
	PART(quest_kind),PART(quest_type),PART(quest_left),
	PART(turns),PART(kills),PART(deaths),PART(fishes),PART(weak_hits),PART(quests),PART(shots_hit),PART(used_weapon),PART(used_element),
	PART(charge),PART(streak),PART(walked),PART(riposte),PART(last_element),PART(elites),
	PART(last_kind),PART(beats),PART(revenge),PART(shell),PART(miracle),PART(fight_time),PART(deeds),
	PART(rush),PART(recent),PART(same),PART(unlucky),PART(calm),PART(owed),PART(drunk),PART(follow),PART(task_state),PART(task_count),PART(found_book),PART(found_crystal),
};
const int PARTS=sizeof(parts)/sizeof(parts[0]);

//寫在存檔最前面,讀檔清單只要看這裡
struct Save_head{
	int version,size;
	int job,level,map,orbs,turns,hard,round_no;
	char date[20];
};

//這一份資料在那個版本的存檔裡有多大,0是還沒有這個變數
int part_size(int i,int version){
	void* p=parts[i].data;
	int size=parts[i].size;
	if(version==SAVE_VERSION)return size;
	const int v=version-OLD_VERSION;
	if(i>=PARTS-NEW_PARTS[v])return 0;
	if(p==waiting || p==skill_level)return size/SKILLS*OLD_SKILLS[v];
	if(p==visited || p==unlocked || p==blessed || p==gather_left || p==monsters_left || p==left_turn)return size/MAPS*OLD_MAPS[v];
	if(p==opened || p==chest_y || p==chest_x)return size/CHESTS*OLD_CHESTS[v];
	if(p==met)return size/PERSONS*OLD_PERSONS[v];
	if(p==beaten)return OLD_TYPES[v];
	if(p==seen_skill)return OLD_BOSS_SKILLS[v];
	return p==owned || p==upgrade || p==arm_hits?size/ITEMS*OLD_ITEMS[v]:size;
}

int parts_size(int version=SAVE_VERSION){
	int size=0;
	for(int i=0;i<PARTS;i++)size+=part_size(i,version);
	return size;
}

//哪一隻王住在地圖m,-1是沒有。雙王是前面的那一隻
int boss_at(int m){
	static int home_of[MAPS];
	static bool ready=false;
	if(!ready){
		fill(home_of,home_of+MAPS,-1);
		for(int i=BOSSES;i<MENTORS;i++){
			for(int n=0;n<MAPS;n++)if(home_of[n]==-1 && strcmp(maps[n].name,monster_type[i].home)==0)home_of[n]=i;
		}
	}
	ready=true;
	return home_of[m];
}

//第r區打倒了幾隻這個階級的王,all是true就算全部有幾隻
int count_bosses(int r,int rank,bool all=false){
	int n=0;
	for(int m=0;m<MAPS;m++){
		int b=boss_at(m);
		if(b!=-1 && maps[m].region==r && monster_type[b].rank==rank && (all || beaten[b]))n++;
	}
	return n;
}

int all_bosses(int rank,bool all=false){
	int n=0;
	for(int r=0;r<REGIONS;r++)n+=count_bosses(r,rank,all);
	return n;
}

//還要再打倒幾隻,地圖m的門才會開。大王看小王(照表格的順序1到4隻),終極王和終焉王看大王
int door_left(int m){
	int b=boss_at(m);
	int rank=b==-1?0:monster_type[b].rank;
	int r=maps[m].region;
	if(rank<BIG)return 0;
	if(rank>=ULTIMATE)return count_bosses(r,BIG,true)-count_bosses(r,BIG);
	int need=0;
	for(int i=BOSSES;i<=b;i++){ //同一區排在前面的大王有幾隻,雙王算一隻
		if(monster_type[i].rank!=rank || monster_type[i].home[0]==0 || (i>0 && partner_of(i-1)==i))continue;
		for(int n=0;n<MAPS;n++)if(maps[n].region==r && strcmp(maps[n].name,monster_type[i].home)==0)need++;
	}
	return max(need-count_bosses(r,SMALL),0);
}

string door_text(int m){
	const char* text[5]={"","","小王","大王","大王"};
	char need[10];
	sprintf(need,"%d",door_left(m));
	return string("門鎖著。再打倒這一區的")+need+"隻"+text[monster_type[boss_at(m)].rank]+",門就會打開";
}

//打倒了幾隻終極王,也就是打碎了幾顆寶珠
int orbs(){
	return all_bosses(ULTIMATE);
}

//第r區叫什麼。寶珠全部打碎、魔王醒來以後,王城才變成魔王城
string region_name(int r){
	return r==REGIONS-1 && orbs()<regions[r].need?"王城":regions[r].name;
}

//打碎兩顆寶珠以後王城才發現,派士兵和將軍到處抓主角。寶珠全部打碎以後他們就不見了
bool is_hunted(){
	return orbs()>=ELITE_FROM && orbs()<regions[REGIONS-1].need;
}

//終焉王打倒了沒有,最後一個階段倒下才算
bool world_saved(){
	return beaten[ENDING];
}

//第r區的終極王(最後一區是終焉王)打倒了,這一區就安靜下來了
bool at_peace(int r){
	return r==REGIONS-1?world_saved():count_bosses(r,ULTIMATE)>0;
}

//打倒的王越多,怪物的血量和傷害多百分之幾。第二輪開始從頭到尾都一樣,打倒王不會再變難
int harder(){
	if(round_no>0)return HARDER_ULTIMATE*all_bosses(ULTIMATE,true)+HARDER_BIG*all_bosses(BIG,true);
	return HARDER_ULTIMATE*orbs()+HARDER_BIG*all_bosses(BIG);
}

string save_name(int slot){
	char name[20];
	sprintf(name,slot==0?"/auto.dat":"/%02d.dat",slot);
	return string(save_folder)+name;
}

bool save_game(int slot){
	CreateDirectoryA(save_folder,NULL);
	string temp=save_name(slot)+".tmp";
	FILE* file=fopen(temp.c_str(),"wb");
	if(file==NULL)return false;
	Save_head head={SAVE_VERSION,parts_size(),job,level,cur_map,orbs(),turns,hard,round_no,""};
	time_t now=time(0);
	strftime(head.date,sizeof(head.date),"%Y-%m-%d %H:%M",localtime(&now));
	bool ok=fwrite(&head,sizeof(head),1,file)==1;
	for(int i=0;i<PARTS;i++)ok=ok && fwrite(parts[i].data,parts[i].size,1,file)==1;
	ok=fclose(file)==0 && ok;
	//先寫到暫存檔,寫完整了才換掉舊的存檔,中途當掉也不會弄壞
	return ok && MoveFileExA(temp.c_str(),save_name(slot).c_str(),MOVEFILE_REPLACE_EXISTING);
}

//沒有存檔、版本不對或檔案不完整就回傳false
bool read_head(int slot,Save_head& head){
	FILE* file=fopen(save_name(slot).c_str(),"rb");
	if(file==NULL)return false;
	bool ok=fread(&head,sizeof(head),1,file)==1 && head.version>=OLD_VERSION && head.version<=SAVE_VERSION && head.size==parts_size(head.version);
	ok=ok && fseek(file,0,SEEK_END)==0 && ftell(file)==(long)sizeof(head)+head.size;
	fclose(file);
	return ok;
}

bool load_game(int slot){
	Save_head head;
	if(!read_head(slot,head))return false;
	FILE* file=fopen(save_name(slot).c_str(),"rb");
	if(file==NULL)return false;
	bool ok=fseek(file,sizeof(head),SEEK_SET)==0;
	for(int i=0;i<PARTS;i++){
		const int size=part_size(i,head.version);
		memset(parts[i].data,0,parts[i].size);
		ok=ok && (size==0 || fread(parts[i].data,size,1,file)==1);
	}
	fclose(file);
	if(head.version<SAVE_VERSION){ //舊存檔裡沒有的地圖還沒去過
		const int old=OLD_MAPS[head.version-OLD_VERSION];
		fill(monsters_left+old,monsters_left+MAPS,-1);
		fill(gather_left+old,gather_left+MAPS,3);
	}
	return ok;
}

//成就跟存檔分開記錄,重新開始也不會消失
bool achieved[ACHIEVEMENTS];

string achieve_name(){
	return string(save_folder)+"/achieve.dat";
}

void load_achievements(){
	memset(achieved,0,sizeof(achieved));
	FILE* file=fopen(achieve_name().c_str(),"rb");
	if(file==NULL)return;
	if(fread(achieved,1,sizeof(achieved),file)==0)memset(achieved,0,sizeof(achieved));
	fclose(file);
}

void unlock(int n){
	if(achieved[n])return;
	achieved[n]=true;
	message+=in_color(string("【成就】")+achievements[n].name,14)+" ";
	play_sound("成就");
	CreateDirectoryA(save_folder,NULL);
	FILE* file=fopen(achieve_name().c_str(),"wb");
	if(file==NULL)return;
	fwrite(achieved,1,sizeof(achieved),file);
	fclose(file);
}

//音量和視窗大小也跟存檔分開記錄
string setting_name(){
	return string(save_folder)+"/sound.dat";
}

void load_settings(){
	FILE* file=fopen(setting_name().c_str(),"r");
	if(file==NULL)return;
	int a,b,c=0;
	if(fscanf(file,"%d %d %d",&a,&b,&c)>=2){ //舊的檔案只有前兩個
		music_volume=min(max(a,0),10);
		sound_volume=min(max(b,0),10);
		window_size=min(max(c,0),WINDOW_SIZES-1);
	}
	fclose(file);
}

void save_settings(){
	CreateDirectoryA(save_folder,NULL);
	FILE* file=fopen(setting_name().c_str(),"w");
	if(file==NULL)return;
	fprintf(file,"%d %d %d",music_volume,sound_volume,window_size);
	fclose(file);
}
