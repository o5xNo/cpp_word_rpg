//角色的能力:職業、等級、裝備、熟練度、技能和資源

string number(int n){
	ostringstream text;
	text<<n;
	return text.str();
}

//由update_stats算出來的,不用存檔
int attack_power,defense,max_hp,extra_energy,crit;
bool has_trait[TRAITS]; //裝備和被動的特殊能力

//現在用哪一種武器的招式,武僧不管拿什麼都是用拳頭
int weapon(){
	return job==MONK?FIST:items[equip[0]].weapon;
}

//附魔的時候,每種屬性會多一種特殊能力
const int enchant_trait[7]={0,BURNING,ICY,VENOM,LIGHTNING,SPRING,LEECH};
int need_now(int i,int need);
bool wearing(int trait){
	for(int k=GROW;k<TRAITS;k++){ //會成長的飾品現在有的能力
		Growing& g=growings[k-GROW];
		for(int i=0;i<4 && has_trait[k];i++)if(g.trait[i]==trait && need_now(0,g.need)>=g.amount[i])return true;
	}
	return has_trait[trait] || (enchant_time>0 && enchant_trait[enchant]==trait);
}

//正在比試的導師有沒有這個限制
Trial& trial_now(){
	return trials[duel*STAGES+min(mentor_stage[duel],STAGES-1)];
}
bool limited(int limit){
	return duel!=-1 && trial_now().limit==limit;
}

//第i位導師在這個階段會用哪些絕招
int mentor_tricks(int i){
	int stage=min(mentor_stage[i],STAGES-1);
	return stage==0?0:monster_type[MENTORS+i].trick|mentor_trick[stage];
}

//裝備i是哪一套的,-1是沒有
int suit_of(int i){
	static int list[ITEMS];
	static bool ready=false;
	for(int k=0;k<ITEMS && !ready;k++){
		list[k]=-1;
		for(int n=0;n<SUITS;n++)if((string(" ")+suits[n].pieces+" ").find(string(" ")+items[k].name+" ")!=string::npos)list[k]=n;
	}
	ready=true;
	return list[i];
}
//第n套有幾件、現在穿著幾件
int suit_size(int n){
	string pieces=suits[n].pieces;
	return count(pieces.begin(),pieces.end(),' ')+1;
}
int suit_worn(int n){
	int have=0;
	for(int k=0;k<WORN;k++)have+=equip[k]!=-1 && suit_of(equip[k])==n;
	return have;
}
bool is_worn(int i){
	return find(equip,equip+WORN,i)!=equip+WORN;
}

//武器和防具可以強化,飾品不行
bool can_upgrade(int i){
	return items[i].kind<5;
}
//強化到+n的數值:base是沒有強化的時候,full是每一區的上限。套裝和有特殊能力的上限低一點,用效果補回來
double grown(int i,int n,int base,const int* full){
	int over=max(n-OWN_LEVELS,0),r=items[i].tier;
	double top=(full[min(r+over/2,REGIONS)]+full[min(r+(over+1)/2,REGIONS)])*slot_part[items[i].kind]/200.0*(suit_of(i)==-1 && items[i].trait==0?1:SPECIAL_PART);
	return base+max(top-base,0.0)*min(n,OWN_LEVELS)/OWN_LEVELS;
}
double grown_attack(int i,int n){return items[i].kind==0?grown(i,n,items[i].attack,full_attack):items[i].attack;}
double grown_defense(int i,int n){return items[i].kind>0 && can_upgrade(i)?grown(i,n,items[i].defense,full_defense):items[i].defense;}
double grown_life(int i,int n){return items[i].kind>0 && can_upgrade(i)?grown(i,n,items[i].life,full_life):items[i].life;}
int item_attack(int i){return (int)floor(grown_attack(i,upgrade[i])+0.5);}
int item_defense(int i){return (int)floor(grown_defense(i,upgrade[i])+0.5);}
int item_life(int i){return (int)floor(grown_life(i,upgrade[i])+0.5);}

//現在最多可以強化到+幾,寶珠越多越高
int upgrade_limit(int i){
	if(!can_upgrade(i))return 0;
	int r=round_no>0?REGIONS:min(orbs(),REGIONS-1);
	int n=OWN_LEVELS+2*(r-items[i].tier);
	if(n>=OWN_LEVELS)return n;
	//從後面區域先拿到的好東西,強化到跟現在的上限一樣強就停
	const double top=items[i].kind==0?full_attack[r]:(full_life[r]+3*full_defense[r])*slot_part[items[i].kind]/100.0;
	for(n=0;n<OWN_LEVELS && (items[i].kind==0?grown_attack(i,n+1):grown_life(i,n+1)+3*grown_defense(i,n+1))<=top;)n++;
	return n;
}
string item_name(int i){
	ostringstream text;
	text<<items[i].name;
	if(upgrade[i]>0)text<<"+"<<upgrade[i];
	return text.str();
}

//======== 熟練度 ========
//熟練度等級,最高10級,武器大師可以到15級
int mastery(int w){
	int n=0;
	while(n<(job==EXPERT?MASTERY_MAX:MASTER) && hits[w]>=master_need[n])n++;
	return n;
}

//武器w已經加了幾點專屬屬性點,還有幾點沒用
int used_points(int w){
	return points[w][0]+points[w][1]+points[w][2]+points[w][3];
}
int free_points(int w){
	return mastery(w)/2*2-used_points(w);
}

//武器w的熟練度第n級會學到哪個技能,-1是沒有。每個職業學到的都不一樣:
//武器大師和武僧(只有拳)學會全部的專屬招式,其他職業把其中三個換成自己的招式
int mastery_skill(int w,int n){
	int own=WEAPONS+w*OWN;
	int art=ART_SKILLS+(job*FIST+w)*ARTS;
	if(n%2==0 || (w==FIST)!=(job==MONK))return -1;
	if(n>MASTER)return art+(n-MASTER)/2;
	if(job==EXPERT || job==MONK)return own+n/2;
	int skill[5]={own,art,own+2,art+1,art+2};
	return skill[n/2];
}

//======== 每把武器自己的熟練度 ========
//第n把武器是哪一件裝備
int arm_item(int n){
	static int list[ARMS+NEW_ARMS];
	static bool ready=false;
	for(int i=0,k=0;i<ITEMS && !ready;i++)if(items[i].kind==0)list[k++]=i;
	ready=true;
	return list[n];
}

//武器i練滿會學到的技能
int arm_skill(int i){
	int n=0;
	while(arm_item(n)!=i)n++;
	return n<ARMS?EXTRA_SKILLS+n:new_arm_skill(n-ARMS);
}

//要打中幾次才會練滿,越強的武器要越多次
int arm_need(int i){
	return 20+items[i].attack;
}

//======== 技能和被動 ========
//第s個技能是哪種武器的招式,-1是拿什麼武器都能用
int skill_weapon(int s){
	if(s>=MASTER_SKILLS && s<ART_SKILLS)return max((s-MASTER_SKILLS)/STAGES-JOBS,-1); //前面是職業導師的
	return s<WEAPONS?s:s<JOB_SKILLS?(s-WEAPONS)/OWN:s<ART_SKILLS || s>=SUIT_SKILLS?-1:(s-ART_SKILLS)/ARTS%FIST;
}

//導師這一階送的裝備是items[]的第幾件,-1是教招式
int find_item(string name);
int present_of(int s){
	static int list[(JOBS+FIST)*STAGES];
	static bool ready=false;
	for(int i=0;i<(JOBS+FIST)*STAGES && !ready;i++)list[i]=find_item(skills[MASTER_SKILLS+i].name);
	ready=true;
	return s>=MASTER_SKILLS && s<ART_SKILLS?list[s-MASTER_SKILLS]:-1;
}

bool has_skill(int s){
	if(s<WEAPONS)return true;
	const int suit=suit_number(s);
	if(suit!=-1)return !limited(NO_ARMOR) && suit_worn(suit)==suit_size(suit); //穿齊套裝才有
	if(s>=JOB_SKILLS && s<EXTRA_SKILLS){ //職業的技能
		int n=(s-JOB_SKILLS)%LEARNS;
		bool have=n<2;
		for(int i=2;i<=level;i++)if(level_gift[i].kind==LEARN && level_gift[i].value==n)have=true;
		return have && (s-JOB_SKILLS)/LEARNS==job;
	}
	if(s>=MASTER_SKILLS && s<ART_SKILLS){ //通過導師的考驗才會
		int n=(s-MASTER_SKILLS)/STAGES;
		return (n>=JOBS || n==job) && mentor_stage[n]>(s-MASTER_SKILLS)%STAGES && present_of(s)==-1;
	}
	if((s>=EXTRA_SKILLS && s<MASTER_SKILLS) || s>=SUIT_SKILLS){ //那把武器練滿就會,不用拿在手上
		int i=arm_item(s<MASTER_SKILLS?s-EXTRA_SKILLS:new_arm_number(s)+ARMS);
		return arm_hits[i]>=arm_need(i);
	}
	int w=skill_weapon(s);
	for(int n=1;n<=mastery(w);n++)if(mastery_skill(w,n)==s)return true;
	return false;
}

//拿著武器w時能不能用。武器大師精通的武器,招式可以拿別的武器用;武器導師教的,武僧也能拿著那種武器用
bool skill_fits(int s,int w){
	int own=skill_weapon(s);
	return own==-1 || own==w || (job==EXPERT && mastery(own)>=MASTER) || (s>=MASTER_SKILLS && s<ART_SKILLS && own==items[equip[0]].weapon);
}

//這個被動現在有沒有效
bool passive_on(int s){
	return skills[s].passive==1?has_skill(s):skills[s].passive==2 && count(passive_slot,passive_slot+PASSIVES,s)>0;
}

//加百分之幾,至少會差1
int add_percent(int n,int percent){
	int more=n*percent/100;
	return max(n+(more!=0?more:percent>0?1:percent<0?-1:0),0);
}

//資源的上限,吸血鬼沒有資源所以是0
int energy_max(){
	return jobs[job].full*(100+extra_energy)/100;
}
void add_energy(int n){
	energy=min(max(energy+n,0),energy_max());
}

//戰士和武僧的資源上限每多25%,打中怪物和被攻擊時就多增加1點,不然後期的招式放不出來
int more_rage(){
	return jobs[job].turn<0 || job==MONK?extra_energy/25:0;
}

//等級、裝備、被動或祝福改變時重新計算
void update_stats(){
	int w=weapon();
	int attack_more=0,defense_more=0,life_more=points[w][2]*4;
	attack_power=bless[0];
	defense=0;
	max_hp=8+bless[1];
	extra_energy=0;
	crit=5+points[w][1]*3;
	memset(has_trait,0,sizeof(has_trait));
	for(int i=2;i<=level;i++){
		Gift& g=level_gift[i];
		if(g.kind==LIFE)max_hp+=g.value;
		if(g.kind==ATTACK)attack_power+=g.value;
		if(g.kind==DEFENSE)defense+=g.value;
		if(g.kind==ENERGY)extra_energy+=g.value;
		if(g.kind==CRIT)crit+=g.value;
	}
	for(int i=0;i<WORN;i++){
		if(equip[i]==-1 || (i>0 && limited(NO_ARMOR)))continue;
		attack_power+=item_attack(equip[i]);
		defense+=item_defense(equip[i]);
		max_hp+=item_life(equip[i]);
		extra_energy+=items[equip[i]].energy;
		crit+=items[equip[i]].crit;
		has_trait[items[equip[i]].trait]=true;
	}
	for(int s=0;s<SKILLS;s++){
		if(!passive_on(s))continue;
		attack_more+=skills[s].attack;
		defense_more+=skills[s].defense;
		life_more+=skills[s].life;
		extra_energy+=skills[s].energy;
		crit+=skills[s].crit;
		has_trait[skills[s].trait]=true;
	}
	attack_power=add_percent(attack_power,attack_more);
	defense=add_percent(defense,defense_more);
	max_hp=max(add_percent(max_hp,life_more),1);
	if(wearing(TOWER))attack_power+=defense*3/10;
	if(wearing(VITALITY))attack_power+=max_hp*3/100;
	hp=min(hp,max_hp);
	energy=min(energy,energy_max());
}

//======== 強化技能 ========
//每升1級得到1點,強化到+n要花n點。每一級消耗+10%,換來:
//傷害和治療每級+10%,+2和+4少等1回合(沒有傷害和治療的+1也會),+3和+5多出新的效果
const int SKILL_MAX=5;
int skill_points(){
	int left=level-1;
	for(int s=0;s<SKILLS;s++)left-=skill_level[s]*(skill_level[s]+1)/2;
	return left;
}

string skill_name(int s){
	return skills[s].name+(skill_level[s]>0?"+"+number(skill_level[s]):"");
}

int skill_cost(int s){
	int cost=skills[s].cost*(100-points[weapon()][3]*4)*(100+skill_level[s]*10)/10000;
	if(wearing(SAVER))cost=cost*3/4;
	if(wearing(OVERLOAD))cost=cost*23/20;
	if(wearing(NIMBLE) && skills[s].step!=0)cost/=2;
	if(jobs[job].full==0 && cost>0)cost=max(1,max_hp*cost/400);
	return cost;
}

int skill_wait(int s){
	int faster=(skill_level[s]>=2)+(skill_level[s]>=4)+(skill_level[s]>=1 && skills[s].damage==0 && skills[s].heal==0);
	return max(skills[s].wait-bless[2]-wearing(FOCUS)-wearing(HASTE)-(wearing(LIGHTFOOT) && skills[s].step!=0)-faster,1)+wearing(HEAVY)+(wearing(TOWER) && skills[s].step!=0?2:0)+(wearing(SHIELDING) && skills[s].guard>0?3:0);
}

//光和暗的攻擊技能強化到+3,打中會恢復HP
int skill_heal(int s){
	Skill& a=skills[s];
	int more=skill_level[s]>=3 && a.damage>0 && (a.element==LIGHT || a.element==DARK)?5:0;
	return a.heal*(100+skill_level[s]*10)/100+more;
}

//位移的技能強化到+5會多走2格
int skill_step(int s){
	if(s<WEAPONS)return status[ROOT]>0 || limited(NO_DASH)?0:wearing(LUNGE)?2:wearing(HOP)?-1:0; //普通攻擊也會動
	int step=skills[s].step;
	int more=wearing(LIGHTFOOT)+(skills[s].damage==0 && skill_level[s]==SKILL_MAX?2:0);
	return step==0?0:step+(step>0?more:-more);
}

//強化到+n會多什麼
string upgrade_text(int s,int n){
	Skill& a=skills[s];
	const char* hit[7]={"暴擊率+25%","打中會讓怪物燃燒","打中會讓怪物結冰1回合","打中會讓怪物中毒","打中會讓怪物麻痺1回合","打中恢復5%HP","打中恢復5%HP"};
	string text;
	if(a.damage>0)text+="傷害+10% ";
	if(a.heal>0)text+="恢復量+10% ";
	if(n==2 || n==4 || (n==1 && text==""))text+="少等1回合 ";
	if(n==3)text+=a.damage>0?hit[a.element]:a.step!=0?"這回合擋下所有攻擊":"解除所有壞狀態";
	if(n==5)text+=a.damage>0?"再追加一擊(25%傷害)":a.step!=0?"多移動2格":"效果多1回合,再恢復10%HP";
	return text;
}

//======== 招式的特別規則 ========
//第s個技能的規則。職業在每種武器上的招式,規則只寫前兩個字
Rule& rule_of(int s){
	static int list[SKILLS];
	static bool ready=false;
	for(int i=0;i<SKILLS && !ready;i++){
		string name=skills[i].name;
		if(i>=ART_SKILLS && i<SUIT_SKILLS)name=name.substr(0,6); //一個中文字是3個byte
		while(list[i]<RULES-1 && name!=rules[list[i]].skill)list[i]++;
	}
	ready=true;
	return rules[list[s]];
}

//把普通攻擊整個換掉的能力:攻擊範圍、威力
struct Normal{
	int trait;
	const char* shape;
	int damage;
};
const Normal normals[]={{WHIRL,AROUND1,110},{FLYING,"1/1/1/1/1/P",85},{FOUR_WAYS,"00100/00100/11P11/00100/00100",105},{SWEEP,"11111/00P00",110},{LOBBED,FAR3,75},{PIERCE,LINE6,75},{BACKHAND,"111/0P0/111",110}};
const int NORMALS=sizeof(normals)/sizeof(normals[0]);
int new_normal(){
	for(int n=0;n<NORMALS;n++)if(wearing(normals[n].trait))return n;
	return -1;
}

//有些武器會改變普通攻擊的範圍和威力
string shape_of(int s){
	string shape=skills[s].shape;
	if(s<WEAPONS && new_normal()!=-1)return normals[new_normal()].shape;
	return s<WEAPONS && wearing(REACH)?shape.substr(0,shape.find('/')+1)+shape:shape; //最遠的那一排再多一排
}
int power_of(int s){
	return s<WEAPONS && new_normal()!=-1?normals[new_normal()].damage:skills[s].damage;
}

//四季的武器現在是什麼屬性:火、水、土、雷輪流,每種5回合
int season(){
	return FIRE+turns/5%4;
}

int buff(int kind){
	return buff_time[kind]>0?buff_power[kind]:0;
}

int paid=-1; //放技能之前資源有百分之幾,消耗之後才算傷害。-1是沒有在放技能
int energy_percent(){
	return paid!=-1?paid:jobs[job].full==0?hp*100/max_hp:energy*100/max(energy_max(),1);
}

//導師的條件或會成長的飾品看的那個數字,現在是多少。i是第幾位導師,只有熟練度會用到
int need_now(int i,int need){
	int w=i<JOBS?(i==MONK?FIST:weapon()):i-JOBS;
	int n=0;
	if(need==NEED_MASTERY)return mastery(w);
	if(need==NEED_KILLS)return kills;
	if(need==NEED_BIG)return all_bosses(BIG)+(round_no>0?28:0);
	if(need==NEED_ULTIMATE)return orbs()+(round_no>0?7:0);
	if(need==NEED_WEAK)return weak_hits;
	if(need==NEED_CHESTS)return count(opened,opened+CHESTS,true)+(round_no>0?CHESTS:0);
	if(need==NEED_QUESTS)return quests;
	if(need==NEED_MAPS)return count(visited,visited+MAPS,true);
	if(need==NEED_SHOTS)return shots_hit;
	if(need==NEED_ELITE)return elites;
	if(need==NEED_TASKS){ //交換不算
		for(int t=0;t<TASKS;t++)n+=tasks[t].kind!=SWAP && task_state[t]==3;
		return n;
	}
	if(need==NEED_SMALL)return all_bosses(SMALL)+(round_no>0?30:0);
	if(need>=NEED_BLOCKS)return deeds[need-NEED_BLOCKS];
	if(need==NEED_GOLD)return gold;
	if(need==NEED_ENERGY)return energy_percent();
	if(need==NEED_WOUND)return 100-hp*100/max_hp;
	if(need==NEED_DEFENSE)return defense;
	if(need==NEED_ARMS)for(int k=0;k<ITEMS;k++)n+=items[k].kind==0 && arm_hits[k]>=arm_need(k);
	if(need==NEED_WEAPONS)for(int k=0;k<WEAPONS;k++)n+=mastery(k)>=5;
	return n;
}

//======== 委託 ========
int* stuff_of(string name){
	return name=="藥水"?&potion:name=="魔力水"?&ether:name=="食物"?&food:name=="復活羽毛"?&feather:name=="礦石"?&ore:&gold;
}
//第t個委託做到多少了
int task_now(int t){
	Task& a=tasks[t];
	if(a.kind==BRING)return *stuff_of(a.what);
	if(a.kind==COUNT)return need_now(0,a.need)-task_count[t];
	if(a.kind==BEAT)return beaten[find_type(a.what)];
	if(a.kind==VISIT)return visited[find_map(a.what)];
	if(a.kind==SHOW)return count(equip,equip+WORN,find_item(a.what))>0;
	return task_count[t];
}
bool task_ready(int t){
	return task_now(t)>=tasks[t].amount;
}

//恢復的HP是平常的百分之幾
int heal_rate(){
	return 100+wearing(MERCY)*30-wearing(BERSERK)*20;
}
//HP增加n點,超過上限的部分可能變成護盾
void add_hp(int n){
	if(wearing(OVERHEAL))shell=min(shell+max(hp+n-max_hp,0),max(max_hp*15/100,1));
	hp=min(hp+n,max_hp);
}
//恢復n點HP,至少1點
void cure(int n){
	add_hp(max(1,n*heal_rate()/100));
}

//做了一件配方會數的事
void did(int need){
	deeds[need-NEED_BLOCKS]++;
}

//鐵匠的配方i:條件達成了沒有、條件和現在做到多少
bool recipe_ready(int i){
	return need_now(0,items[i].need)>=items[i].amount;
}
string recipe_text(int i){
	Item& a=items[i];
	return string(need_text[a.need][0])+number(min(need_now(0,a.need),a.amount))+"/"+number(a.amount)+need_text[a.need][1];
}

//燃燒或中毒的怪物每回合受到多少傷害
int burn_damage(){
	return max(1,attack_power/(wearing(TOXIC)?2:3));
}

//目標有沒有異常狀態
bool is_sick(Monster& a){
	return a.burn>0 || a.frozen>0 || count(a.curse,a.curse+CURSES,0)<CURSES;
}

//分級效果現在多百分之幾傷害。a是目標,NULL就只看自己的條件
int tier_more(int s,Monster* a){
	int more=0;
	for(int i=0;i<2;i++){
		Tier& t=rule_of(s).tier[i];
		bool ok=t.when==LOW_LIFE?hp*100<=max_hp*t.limit:t.when==HIGH_ENERGY && energy_percent()>=t.limit;
		if(a!=NULL && t.when==WEAK_TARGET)ok=a->hp*100<=a->max_hp*t.limit;
		if(a!=NULL && t.when==FRESH_TARGET)ok=a->hp*100>=a->max_hp*t.limit;
		if(a!=NULL && t.when==SICK_TARGET)ok=is_sick(*a);
		if(ok)more=max(more,t.more);
	}
	return more;
}

string curse_text(int curse,int power){
	string more=number(power)+"%";
	if(curse==DISARM)return "下一次打中你的傷害-"+more;
	return string("下一次被")+(curse==WOUND?"":element_name[curse-MARK])+"打中傷害+"+more;
}

const char* buff_text[SWIFT]={"","傷害+","受到的傷害-","暴擊率+"}; //打中以後給自己的強化,後面接百分之幾
//規則的說明,沒有特別規則就是空的
string rule_text(int s){
	Rule& r=rule_of(s);
	string text;
	for(int i=0;i<2;i++){
		Tier& t=r.tier[i];
		string limit=number(t.limit)+"%";
		if(t.when==0)continue;
		text+=t.when==LOW_LIFE?"HP低於"+limit:t.when==HIGH_ENERGY?string(jobs[job].full==0?"HP":jobs[job].energy)+"高於"+limit
			:t.when==WEAK_TARGET?"目標HP低於"+limit:t.when==FRESH_TARGET?"目標HP高於"+limit:"目標有異常狀態";
		text+=":傷害+"+number(t.more)+"% ";
	}
	if(skills[s].freeze>0 || skills[s].special==STOP)text+="終極王不能動的時間減半,王之後會免疫"+number(IMMUNE)+"倍的回合 ";
	if(r.curse!=0)text+=string(curse_name[r.curse])+number(r.curse_time)+"回合:目標"+curse_text(r.curse,r.curse_power)+" ";
	if(r.buff>0 && r.buff<SWIFT)text+="之後"+number(r.buff_time)+"回合自己"+buff_text[r.buff]+number(r.buff_power)+"% ";
	if(r.buff==SWIFT)text+="打中時所有技能少等1回合 ";
	if(r.buff==MEND)text+="打中後"+number(r.buff_time)+"回合每回合恢復4%HP ";
	return text;
}

//威力是哪個數值的百分之幾
string power_text(int s){
	const char* name[3]={"攻擊力","生命上限","防禦"};
	return string(name[rule_of(s).base])+"的"+number(power_of(s))+"%";
}

//白天和黑夜每8回合輪流
bool is_day(){
	return turns/8%2==0;
}

//角色附近5格有幾隻怪物
int crowd(){
	int n=0;
	for(int k=0;k<MONSTERS;k++)n+=monsters[k].hp>0 && max(abs(monsters[k].y-py),abs(monsters[k].x-px))<=5;
	return n;
}

//旁邊有沒有障礙物
bool near_wall(){
	for(int y=py-1;y<=py+1;y++)for(int x=px-1;x<=px+1;x++)if((y!=py || x!=px) && (!inside(y,x) || is_solid(map[y][x])))return true;
	return false;
}
//普通攻擊要用掉多少資源,0是不用或不夠
int charge_cost(int s){
	const bool blood=jobs[job].full==0;
	const int cost=blood?max(1,max_hp*8/400):8;
	return s<WEAPONS && wearing(CHARGED) && (blood?hp:energy)>cost?cost:0;
}
//攻擊技能要丟出多少金幣
int spend_coins(int s){
	return s>=WEAPONS && wearing(SPENDER) && gold>level/5?1+level/5:0;
}

//改變打法的裝備讓傷害多(或少)百分之幾。a是目標,NULL就不算跟目標有關的
int style_more(int s,Monster* a){
	const int cost=skills[s].cost;
	int more=wearing(GLASS)*30-wearing(MERCY)*10;
	if(wearing(WINDUP))more+=min(charge*10,50);
	if(wearing(FLAWLESS))more+=min(streak*3,30);
	if(wearing(RUSH))more+=walked>0?min(walked*10,60):-10;
	if(wearing(BRAWL))more+=s<WEAPONS?80:-20;
	if(wearing(BERSERK))more+=(100-hp*100/max_hp)/10*6;
	if(wearing(RIPOSTE) && riposte)more+=60;
	if(wearing(OVERLOAD) && s>=WEAPONS)more+=30;
	if(wearing(SUNMOON) && is_day())more+=15;
	if(wearing(GIANT) && s<WEAPONS)more+=90;
	if(wearing(BLOOD))more+=25;
	if(wearing(MIXED) && last_kind==(s<WEAPONS?2:1))more+=20;
	if(wearing(LONER) && crowd()==1)more+=12;
	if(wearing(CROWD))more+=min(crowd()*5,25);
	if(wearing(BIG_CAST))more+=cost>=40?30:-10;
	if(wearing(SMALL_CAST))more+=s>=WEAPONS && cost<=25?25:-10;
	if(wearing(SURGE))more+=energy_percent()/5;
	if(wearing(RENEW))more-=15;
	if(wearing(REVENGE) && revenge>0)more+=25;
	if(wearing(BLITZ) && fight_time<20)more+=20;
	if(wearing(ENDURANCE))more+=min(fight_time/10*3,18);
	if(charge_cost(s)>0)more+=60;
	if(spend_coins(s)>0)more+=20;
	if(wearing(FOLLOW) && s<WEAPONS && follow)more+=80;
	if(wearing(FULL_LIFE) && hp*10>=max_hp*9)more+=25;
	if(wearing(KILL_RUSH) && rush>0)more+=30;
	if(wearing(ROTATION) && recent[0]!=s+1 && recent[1]!=s+1)more+=20;
	if(wearing(SINGLE) && recent[0]==s+1)more+=min(same*5,25);
	if(wearing(FEVER) && (status[POISON]>0 || status[BURN]>0))more+=40;
	if(wearing(LOW_ENERGY) && energy_percent()<30)more+=25;
	if(wearing(OPEN_FIELD) && !near_wall())more+=15;
	if(wearing(DRUNK) && drunk>0)more+=30;
	if(wearing(HELPFUL))more+=min(need_now(0,NEED_TASKS),20);
	if(a==NULL)return more;
	const int far_away=max(abs(a->y-py),abs(a->x-px));
	if(wearing(SNIPER))more+=far_away>=3?20:far_away==1?-20:0;
	if(wearing(ADVANTAGE) && a->frozen>0)more+=40;
	if(wearing(KINDLE) && a->burn>0)more+=20;
	if(wearing(OPENER) && a->hp*10>=a->max_hp*8)more+=30;
	if(wearing(BOUNTY) && monster_type[a->type].rank==SMALL)more+=30;
	return more;
}

//打普通的目標會有多少傷害,不管弱點。所有「多百分之幾」加在一起才乘
double base_damage(int s,Monster* a=NULL){
	int base=rule_of(s).base;
	double damage=(base==BY_LIFE?max_hp:base==BY_DEFENSE?defense:attack_power)*power_of(s)/100.0*(1+points[weapon()][0]*0.04)*(1+skill_level[s]*0.1);
	int more=(boost>0?50:0)+buff(FIERCE)+tier_more(s,a)+style_more(s,a);
	if(a!=NULL && a->curse[WOUND]>0)more+=a->curse_power[WOUND];
	damage*=(100+more)/100.0;
	if(wearing(COURAGE) && hp*3<=max_hp)damage*=1.5;
	if(wearing(ARCANE) && s>=WEAPONS)damage*=1.2;
	if(wearing(RUIN_POWER))damage*=1.3;
	return damage;
}

//技能欄上寫的效果:傷害、治療、擋幾回合、提升幾回合
string skill_effect(int s){
	Skill& a=skills[s];
	if(a.damage>0)return "傷害"+number(max(1,(int)(base_damage(s)*(skill_level[s]==SKILL_MAX?1.25:1)+0.5)));
	if(a.step!=0)return "移動"+number(abs(skill_step(s)))+"格";
	if(a.guard>0)return "擋"+number(a.guard+(skill_level[s]==SKILL_MAX))+"回合";
	if(a.heal>0)return "恢復"+number(max(1,max_hp*skill_heal(s)/100*heal_rate()/100));
	if(rule_of(s).curse!=0)return string(curse_name[rule_of(s).curse])+number(rule_of(s).curse_time+(skill_level[s]==SKILL_MAX))+"回合";
	if(a.boost>0)return "強化"+number(a.boost+(skill_level[s]==SKILL_MAX))+"回合";
	return a.special==HIDE?"隱身":a.special==REGROW?"持續恢復":a.special==ENCHANT?"附魔":a.special==STOP?"時間停止":"輔助";
}

//現在不能用的原因,可以用就回傳空字串
string cannot_use(int s){
	Skill& a=skills[s];
	bool enough=jobs[job].full==0?hp>skill_cost(s):energy>=skill_cost(s);
	ostringstream text;
	if(!skill_fits(s,weapon()))text<<a.name<<"要拿著"<<weapon_name[skill_weapon(s)]<<"才能用";
	else if(suit_number(s)!=-1 && !has_skill(s))text<<a.name<<"要穿齊"<<suits[suit_number(s)].name<<"套裝才能用";
	else if(limited(s<WEAPONS?NO_ATTACK:NO_SKILL))text<<"這場比試"<<limit_text[trial_now().limit];
	else if((a.guard>0 && limited(NO_GUARD)) || (a.step!=0 && limited(NO_DASH)))text<<"這場比試"<<limit_text[trial_now().limit];
	else if(waiting[s]>0)text<<a.name<<"還要等"<<waiting[s]<<"回合";
	else if(s>=WEAPONS && status[SILENCE]>0)text<<"你發不出聲音,暫時不能用技能";
	else if(a.step!=0 && status[ROOT]>0)text<<"你的腳動不了,不能用"<<a.name;
	else if(!enough)text<<jobs[job].energy<<"不夠,"<<a.name<<"要"<<skill_cost(s);
	else if(a.heal>0 && string(a.shape)=="" && a.boost==0 && a.guard==0 && hp==max_hp)text<<"HP已經滿了";
	return text.str();
}

//技能的種類,清單上顯示用
const char* skill_kind(Skill& a){
	return a.passive>0?"被動":a.step!=0?"移動":a.damage==0?"輔助":"攻擊";
}

//特殊能力的說明。會成長的飾品把每個門檻都寫出來,只有第一個寫全部的字,黃字是現在有效的
string trait_text(int trait){
	if(trait<GROW)return traits[trait].info;
	Growing& g=growings[trait-GROW];
	string text;
	for(int i=0;i<4;i++)text+=in_color((i==0?need_text[g.need][0]:"")+number(g.amount[i])+(i==0?need_text[g.need][1]:"")+":"+traits[g.trait[i]].info+" ",need_now(0,g.need)>=g.amount[i]?14:8);
	return text;
}

//技能的說明,被動的說明由數值產生
string skill_info(Skill& a){
	if(a.passive==0)return a.info;
	const char* name[5]={"攻擊","防禦","生命","資源上限","暴擊"};
	int value[5]={a.attack,a.defense,a.life,a.energy,a.crit};
	ostringstream text;
	for(int i=0;i<5;i++)if(value[i]!=0)text<<name[i]<<(value[i]>0?"+":"")<<value[i]<<"% ";
	text<<traits[a.trait].info;
	return text.str();
}

//現在可以裝備幾個被動
int passive_slots(){
	return PASSIVES-slot_limit[0]+extra_slot[0];
}

//藥水、魔力水和食物各最多帶幾個
int carry_max(){
	return CARRY_MAX+(wearing(BAG)?3:0);
}

//戰鬥中吃東西要等幾回合才能再吃
int eat_time(){
	return wearing(QUICK_EAT)?EAT_WAIT/2:EAT_WAIT;
}

//身上的第n格打開了沒有
bool slot_open(int n){
	return n<10 || extra_slot[slot_kind[n]==6?1:slot_kind[n]==5?2:3]>(n==11);
}

//把技能放進空的格子,滿了就要玩家自己換
void put_skill(int s){
	if(skills[s].passive==2){
		int* end=passive_slot+passive_slots();
		int* empty=find(passive_slot,end,-1);
		if(empty!=end)*empty=s;
	}
	for(int w=0;w<WEAPONS && skills[s].passive==0;w++){
		int* empty=find(slots[w],slots[w]+10,-1);
		if((skill_weapon(s)==-1 || skill_weapon(s)==w) && empty!=slots[w]+10 && count(slots[w],empty,s)==0)*empty=s;
	}
}

void learn(int s){
	message+=string(skills[s].passive>0?"學會被動「":"學會「")+skills[s].name+"」! ";
	int learned=0;
	for(int i=WEAPONS;i<SKILLS;i++)if(has_skill(i))learned++;
	if(learned>=25)unlock(24);
	put_skill(s);
	update_stats();
}

//換職業,一開始選職業也是用這個。等級、裝備和熟練度不變,會的技能和屬性點重新來
void change_job(int j){
	job=j;
	memset(points,0,sizeof(points));
	memset(slots,-1,sizeof(slots));
	memset(passive_slot,-1,sizeof(passive_slot));
	memset(waiting,0,sizeof(waiting));
	memset(skill_level,0,sizeof(skill_level)); //強化的點數全部還給你
	for(int s=WEAPONS;s<SKILLS;s++)if(has_skill(s))put_skill(s);
	update_stats();
	energy=energy_max()*jobs[j].start/100;
}

//======== 等級 ========
//等級i的禮物,職業技能會寫名稱和種類
string gift_text(int i){
	Gift& g=level_gift[i];
	ostringstream text;
	if(g.kind==LEARN)text<<skill_kind(skills[JOB_SKILLS+job*LEARNS+g.value])<<" "<<skills[JOB_SKILLS+job*LEARNS+g.value].name;
	else text<<gift_name[g.kind]<<"+"<<g.value<<(g.kind==CRIT?"%":"");
	return text.str();
}

int level_need(){
	return level*level*110/(level+5)+3;
}

void gain_exp(int amount){
	experience+=amount*(10+wearing(SCHOLAR)*3+wearing(RECKLESS)*5)/10;
	while(level<LEVELS && experience>=level_need()){
		experience-=level_need();
		level++;
		message+="升級了! ";
		play_sound("升級");
		if(level_gift[level].kind==LEARN)learn(JOB_SKILLS+job*LEARNS+level_gift[level].value);
		else message+=gift_text(level)+" ";
		update_stats();
		hp=max_hp;
	}
	if(level>=30)unlock(31);
}

//打中怪物就會增加武器w的熟練度
void train(int w){
	int before=mastery(w);
	hits[w]+=wearing(TRAINER)?2:1;
	int now=mastery(w);
	if(now==before)return;
	message+=string(weapon_name[w])+"的熟練度提升了! ";
	play_sound("熟練");
	if(now==MASTER){
		message+="精通了! ";
		unlock(22);
	}
	if(mastery_skill(w,now)!=-1)learn(mastery_skill(w,now));
	if(now%2==0 && w==weapon())message+="得到2點專屬屬性點,按C分配! ";
}

//打中怪物也會增加手上這把武器自己的熟練度,練滿就學會它的招式
void train_arm(int i){
	bool full=arm_hits[i]>=arm_need(i);
	arm_hits[i]+=wearing(TRAINER)?2:1;
	if(full || arm_hits[i]<arm_need(i))return;
	message+=in_color(string(items[i].name)+"練滿了! ",14);
	play_sound("熟練");
	learn(arm_skill(i));
}
