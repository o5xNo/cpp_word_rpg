//小鎮和路上:對話、劇情、商店、鐵匠、村長、導師、傳送石、石碑、事件、寶箱、採集

//======== 對話和劇情 ========
//人物的大圖,放在一個size*size的框裡。沒有圖片就不畫,回傳false
bool put_face(int x,int y,string name,int size){
	if(!has_picture(name))return false;
	int n=find_picture(name);
	int zoom=max(min((size-4)/max(pictures[n].w,pictures[n].h),8),1);
	add_fill(x,y,size,size,0x2c3258);
	add_picture(n,x+size/2-pictures[n].w*zoom/2,y+size/2-pictures[n].h*zoom/2).zoom=zoom;
	return true;
}

//一個人說一句話,等玩家按鍵。face是他的圖片,沒寫就跟名字一樣。按Esc回傳false,後面的就不說了
bool say(string name,string text,string face=""){
	drew_map();
	const int y=20;
	panel(y,0,8,SCREEN_COLS,0x10132a);
	for(int i=y;i<y+8;i++)put_text(i,0,string(SCREEN_COLS,' '),7);
	int x=put_face(5*8,y*16+12,face==""?name:face,104)?20:7;
	if(name!="旁白")put_text(y+1,x,name,14);
	put_text(y+(name=="旁白"?2:3),x,text,name=="旁白"?11:15,96-x,4);
	put_text(y+7,72,"J 繼續  Esc 跳過",8);
	buttons.clear(); //點哪裡都會繼續
	add_button(0,0,SCREEN_ROWS,SCREEN_COLS,13);
	add_button(y+7,80,1,15,KEY_ESC);
	show();
	int key;
	do key=read_key();
	while(!is_ok(key) && key!=' ' && key!=KEY_ESC);
	play_sound("游標");
	return key!=KEY_ESC;
}

//用/隔開的好幾頁。name是空的時候,每一頁自己寫「誰:說什麼」
void say_pages(string name,string text){
	istringstream pages(text);
	string page;
	while(getline(pages,page,'/')){
		size_t p=page.find(':');
		bool own=name=="" && p!=string::npos;
		if(!say(own?page.substr(0,p):name,own?page.substr(p+1):page))return;
	}
}

void show_scene(string name){
	for(int i=0;i<SCENES;i++)if(name==scenes[i].name)say_pages("",scenes[i].text);
}

//======== 商店和鐵匠 ========
//買東西的清單,有詳細資料。武器和防具寫編號,-1到-5是消耗品,-6是轉職捲軸,-7是賣礦石,-8是圖鑑,-9是洗點捲軸
const char* goods_name(int g){
	const char* names[9]={"藥水","魔力水","食物","復活羽毛","礦石","轉職捲軸","賣礦石","圖鑑","洗點捲軸"};
	return g<0?names[-1-g]:items[g].name;
}

//買一件東西。買不起或不能買就回傳原因,成功回傳空的
string buy(int g,int price){
	if(gold<price)return "金幣不夠";
	int* have[5]={&potion,&ether,&food,&feather,&ore};
	if(g<0 && g>=-5){
		if(g!=-5 && *have[-1-g]>=(g==-4?FEATHER_MAX:carry_max()))return "帶不下了";
		++*have[-1-g];
	}
	if(g==-6){
		int j=choose_job(job);
		if(j==-1 || j==job)return "想好了再來吧,金幣先還你";
		change_job(j);
		load_map(); //職業導師會換人
		map[py][px]=PLAYER;
	}
	if(g==-8)codex=true;
	if(g==-9){
		if(used_points(weapon())==0)return string(weapon_name[weapon()])+"還沒有加過點";
		memset(points[weapon()],0,sizeof(points[0]));
		update_stats();
	}
	if(g>=0)own_item(g);
	gold-=price;
	return "";
}

//戴著商人圍巾會便宜一點
int deal(int price){
	return wearing(BARGAIN)?price*85/100:price;
}

//選要賣幾個礦石,回傳0是不賣了
int choose_ore(int price){
	int left=ore-1; //留下幾個。一開始只賣1個
	const size_t shop=drawings.size();
	while(true){
		drawings.resize(shop); //拿掉上一次畫的小框
		put_box(25,50,"賣"+number(ore-left)+"個,得到"+number((ore-left)*price)+"金幣(有"+number(ore)+"個)","上下鍵1個  左右鍵10個  (1個再往下是全部)");
		put_keys("上下鍵和左右鍵選數量,按J或Enter賣掉,按Esc不賣了");
		show();
		int key=read_key();
		if(is_ok(key))return ore-left;
		if(key==KEY_ESC)return 0;
		if(move_cursor(key,left,ore) || (key!=KEY_LEFT && key!=KEY_RIGHT))continue;
		left=min(max(left+(key==KEY_LEFT?10:-10),0),ore-1);
		play_sound("游標");
	}
}

//kind是哪一種店,跟items[].shop寫的一樣:這一區的商人、收藏家或流浪商人
void open_shop(int kind){
	int cursor=0;
	int r=maps[cur_map].region;
	const bool collector=kind==COLLECTOR,trader=kind>COLLECTOR;
	string note=collector?"慢慢看!我的東西打架派不上用場,可是找寶物很方便":trader?"這些只有我這裡有,錯過了就要走好遠的路喔!":"歡迎光臨!";
	while(true){
		vector<int> goods,price;
		if(collector){
			if(!codex){
				goods.push_back(-8);
				price.push_back(deal(300));
			}
		}
		else if(!trader){
			int list[8]={-1,-2,-3,-4,-5,-6,-9,-7};
			int prices[8]={5+r*r*3,8+r*r*4,3+r*r*2,200+r*200,10+r*10,9999,30*used_points(weapon()),0};
			for(int n=0;n<8;n++){
				goods.push_back(list[n]);
				price.push_back(deal(prices[n]));
			}
		}
		for(int i=0;i<ITEMS;i++){
			if(items[i].shop!=kind || owned[i])continue;
			goods.push_back(i);
			price.push_back(deal(items[i].price));
		}
		int ore_price=3+r*3;
		vector<string> lines,icons;
		for(size_t n=0;n<goods.size();n++){
			int g=goods[n];
			string text=fill_line(goods_name(g),9);
			if(g==-7)text+=fill_line(number(ore_price)+"金",7)+"一個的價錢。有"+number(ore)+"個,按J選要賣幾個";
			else text+=fill_line(number(price[n])+"金",7)+(g>=0?string(kind_name[items[g].kind])+" "+item_brief(g):g>=-5?stuff_info(-1-g):
				g==-6?"換職業,點數重新分配,其他都不變":g==-9?string("拿回手上的")+weapon_name[weapon()]+"加過的"+number(used_points(weapon()))+"點,重新分配"
				:"按T看看還少哪些裝備,在哪裡找得到");
			lines.push_back(text);
			icons.push_back(g==-7?"礦石":goods_name(g));
		}
		if(goods.empty()){
			message="東西都被你買光了!";
			return;
		}
		cursor=min(cursor,(int)goods.size()-1);
		clear_screen();
		put_title(collector?"收藏家的店":trader?"流浪商人的店":string(maps[cur_map].name)+"的商店","金幣"+number(gold)+"  藥水"+number(potion)+"  魔力水"+number(ether)+"  食物"+number(food)+"  羽毛"+number(feather)+"  礦石"+number(ore));
		draw_list(lines,cursor,2,1,22,goods[cursor]>=0?59:97,true,&icons);
		if(goods[cursor]>=0)draw_item(goods[cursor],2,62,20,37);
		put_text(25,1,note,14);
		put_keys("上下鍵選擇,按J或Enter購買,按Esc離開");
		show();
		int key=read_key();
		if(key==KEY_ESC)return;
		note="";
		if(move_cursor(key,cursor,goods.size()) || !is_ok(key))continue;
		int g=goods[cursor];
		if(g==-7){
			const int n=ore>0?choose_ore(ore_price):0;
			if(ore==0)note=wrong("沒有礦石可以賣,在岩石旁邊按F可以挖");
			if(n==0)continue;
			ore-=n;
			gold+=n*ore_price;
			note="謝謝!這些礦石很漂亮。賣了"+number(n)+"個,得到"+number(n*ore_price)+"金幣";
			play_sound("金幣");
			continue;
		}
		note=buy(g,price[cursor]);
		if(note!=""){
			note=wrong(note);
			continue;
		}
		play_sound("金幣");
		note=g==-6?string("捲軸發出光芒,你現在是")+jobs[job].name+"了!":g==-9?string(weapon_name[weapon()])+"的屬性點都拿回來了,按C到「熟練度」重新分配!":g==-8?"按T就可以打開圖鑑,祝你早日集滿!":g>=0?"謝謝惠顧!按V可以穿上"+item_name(g):"謝謝惠顧!";
	}
}

//強化到下一級要的金幣和礦石,等級越高越貴。前面區域的裝備要跟上每一區,都比這一區的裝備貴三成
int upgrade_gold(int i){
	int over=upgrade[i]-OWN_LEVELS,r=items[i].tier;
	double price=over<0?full_gold[r]*(upgrade[i]+1)/15.0:full_gold[min(r+over/2+1,REGIONS)]*(over%2==0?0.6:0.7); //1+2+3+4+5=15
	return deal((int)(price*(items[i].kind==0?3:1)+0.5));
}
int upgrade_ore(int i){
	return upgrade[i]+1;
}

//打造要幾個礦石,越後面的區域越多
int forge_ore(int i){
	return 10+items[i].shop%10*5;
}

//左右鍵換成強化、打造或配方。打倒終極王以後,可以用牠留下的東西打造那一種武器。配方要達成條件才能做
void open_smith(){
	const char* tabs[3]={"強化","打造","配方"};
	int cursor=0;
	int tab=0;
	string note="把武器和防具拿來,我幫你強化!";
	while(true){
		vector<int> list;
		vector<string> lines,icons;
		for(int n=0;n<2*REGIONS && tab>0;n++)for(int i=0;i<ITEMS;i++){ //照區域的順序看兩遍:現在做得到的排前面,條件還沒達成的排後面
			const int r=n%REGIONS;
			if(items[i].shop!=(tab==1?FORGE:RECIPE)+r || owned[i] || (tab==1?count_bosses(r,r==REGIONS-1?FINAL:ULTIMATE)==0:orbs()<regions[r].need))continue;
			const bool ready=tab==1 || recipe_ready(i);
			if(ready!=(n<REGIONS))continue;
			list.push_back(i);
			lines.push_back(in_color(fill_line(items[i].name,11)+fill_line(items[i].kind==0?weapon_name[items[i].weapon]:kind_name[items[i].kind],5)
				+fill_line(ready?number(deal(items[i].price))+"金 礦石"+number(forge_ore(i)):recipe_text(i),22)+(items[i].trait!=0?traits[items[i].trait].brief:item_brief(i)),ready?15:8)); //配方最重要的是特殊能力
		}
		if(tab==0){
			for(int n=0;n<5;n++)if(equip[n]!=-1)list.push_back(equip[n]); //穿在身上的在前面
			for(int i=0;i<ITEMS;i++)if(owned[i] && can_upgrade(i) && !is_worn(i))list.push_back(i);
			for(size_t n=0;n<list.size();n++){
				int i=list[n];
				lines.push_back(in_color(is_worn(i)?"E ":"  ",14)+fill_line(item_name(i),14)+fill_line(upgrade[i]>=upgrade_limit(i)?"現在的上限":number(upgrade_gold(i))+"金 礦石"+number(upgrade_ore(i)),18)+item_numbers(i,true));
			}
		}
		for(size_t n=0;n<list.size();n++)icons.push_back(items[list[n]].name);
		cursor=max(min(cursor,(int)list.size()-1),0);
		clear_screen();
		put_title("鐵匠");
		put_tabs(tabs,3,tab,8,8);
		put_text(0,34,"金幣"+number(gold)+"  礦石"+number(ore)+"  打倒越多終極王,可以強化越多級",7);
		draw_list(lines,cursor,2,1,22,59,true,&icons);
		if(!list.empty())draw_item(list[cursor],2,62,20,37);
		else put_text(3,3,tab==1?"打倒終極王以後,我就能用牠留下的東西打造武器":"會做的都幫你做好了。到了新的區域,我會再想出新的配方",8);
		if(tab==2 && !list.empty())put_text(24,1,"條件:"+recipe_text(list[cursor])+(recipe_ready(list[cursor])?"(達成了)":""),recipe_ready(list[cursor])?10:12);
		put_text(25,1,note,14);
		put_keys(string("左右鍵換成強化、打造或配方,上下鍵選擇,按J或Enter")+(tab>0?"打造":"強化")+",按Esc離開");
		show();
		int key=read_key();
		if(key==KEY_ESC)return;
		note="";
		if(move_tab(key,tab,3)){
			cursor=0;
			continue;
		}
		if(move_cursor(key,cursor,list.size()) || !is_ok(key) || list.empty())continue;
		int i=list[cursor];
		int price=tab>0?deal(items[i].price):upgrade_gold(i);
		int need=tab>0?forge_ore(i):upgrade_ore(i);
		if(tab==0 && upgrade[i]>=upgrade_limit(i))note=wrong(round_no==0 && orbs()<REGIONS-1?"再打倒一隻終極王,我才有辦法強化得更高":"這件不能再強化了");
		else if(tab==2 && !recipe_ready(i))note=wrong("條件還沒達成,達成了再來找我");
		else if(gold<price)note=wrong("金幣不夠");
		else if(ore<need)note=wrong("礦石不夠,在岩石旁邊按F可以挖");
		else{
			gold-=price;
			ore-=need;
			if(tab>0){
				own_item(i);
				if(tab==1)unlock(35);
			}
			else{
				upgrade[i]++;
				if(upgrade[i]>=5)unlock(21);
				if(upgrade[i]>=10)unlock(36);
			}
			update_stats();
			note=item_name(i)+"完成了!"+(tab>0?"按V可以裝備":"");
			play_sound("打鐵");
		}
	}
}

//======== 村長的懸賞 ========
//隨機出一個這一區做得到的懸賞
void new_quest(){
	int r=maps[cur_map].region;
	vector<int> bosses,places;
	for(int m=0;m<MAPS;m++){
		int b=boss_at(m);
		if(maps[m].region!=r || m==DOJO)continue;
		if(b!=-1 && monster_type[b].rank==SMALL && !beaten[b])bosses.push_back(b);
		if(b==-1 && !visited[m])places.push_back(m);
	}
	quest_kind=1+rand()%4;
	if((quest_kind==2 && bosses.empty()) || (quest_kind==4 && places.empty()))quest_kind=1;
	quest_left=1;
	if(quest_kind==1){
		vector<int>& list=region_monsters(r);
		quest_type=list[rand()%list.size()];
		quest_left=4+rand()%3;
	}
	if(quest_kind==2)quest_type=bosses[rand()%bosses.size()];
	if(quest_kind==3){
		quest_type=rand()%2;
		quest_left=quest_type==0?6+r*2:3;
	}
	if(quest_kind==4)quest_type=places[rand()%places.size()];
}

void talk_elder(){
	int r=maps[cur_map].region;
	Region& a=regions[r];
	const string hint=at_peace(r)?"謝謝你!這一區終於安靜下來了,大家晚上都睡得著。只是剩下的魔力還在散,外面的小怪物反而變兇了,路上小心。":a.hint;
	play_sound("說話");
	if(!elder_met[r]){
		elder_met[r]=true;
		say("村長",string("歡迎來到")+maps[cur_map].name+"!這些藥水你拿去用。有空的時候再來找我,有些事想請你幫忙。");
		say("村長",hint);
		add_stuff("藥水",2);
		return;
	}
	if(quest_kind==3 && quest_left>0){ //東西帶夠了就交給村長
		int& have=quest_type==0?ore:food;
		if(have>=quest_left){
			have-=quest_left;
			quest_left=0;
		}
	}
	if(quest_kind>0 && quest_left==0){
		int reward=(40+r*r*45+r*40)*(quest_kind==2?2:1);
		say("村長","你真的做到了!謝謝你,這是大家湊出來的謝禮。");
		quest_kind=0;
		gold+=reward;
		message="得到"+number(reward)+"枚金幣 ";
		play_sound("金幣");
		if(++quests>=5)unlock(38);
		if(!elder_done[r]){
			elder_done[r]=true;
			get_item(a.elder_gift);
		}
		else add_stuff("魔力水",1);
		return;
	}
	if(quest_kind>0){
		say("村長","懸賞是:"+quest_text()+"。");
		if(!confirm("要換一個懸賞嗎?"))return;
	}
	else if(world_saved())say("村長","世界和平了!你想休息多久都可以......不過,還是有些小事想拜託你。");
	else say("村長",hint);
	new_quest();
	say("村長","新的懸賞:"+quest_text()+"。完成以後再來找我!");
}

//======== 還能變強的地方 ========
//買得起、而且比身上的好的武器或防具
bool good_buy(int i){
	int k=items[i].kind;
	if(owned[i] || gold<deal(items[i].price) || k>4 || (k==0 && items[i].weapon!=weapon()))return false;
	return equip[k]==-1 || items[i].attack+items[i].defense>items[equip[k]].attack+items[equip[k]].defense;
}

//第r區還有哪些地方可以變強,只說現在做得到的,要去哪裡讓玩家自己選
string grow_text(int r){
	int asleep=count_bosses(r,SMALL,true)-count_bosses(r,SMALL);
	int maps_left=0,tablets=0,mentors=0;
	for(int m=0;m<MAPS;m++){
		if(maps[m].region!=r || m==DOJO)continue;
		maps_left+=!visited[m];
		tablets+=visited[m] && has_thing(m,'T') && !blessed[m];
	}
	bool shop=false,smith=false,recipe=false;
	for(int i=0;i<ITEMS;i++){
		shop=shop || (items[i].shop==r && good_buy(i));
		recipe=recipe || (items[i].shop>=RECIPE && !owned[i] && orbs()>=regions[items[i].shop-RECIPE].need && recipe_ready(i) && gold>=deal(items[i].price) && ore>=forge_ore(i));
	}
	for(int n=0;n<5;n++)smith=smith || (equip[n]!=-1 && upgrade[equip[n]]<upgrade_limit(equip[n]) && gold>=upgrade_gold(equip[n]) && ore>=upgrade_ore(equip[n]));
	for(int i=0;i<JOBS+FIST;i++){
		int stage=mentor_stage[i];
		if((i<JOBS && i!=job) || stage==STAGES)continue;
		Trial& a=trials[i*STAGES+stage];
		mentors+=level>=mentor_level[stage] && need_now(i,a.need)>=a.amount;
	}
	string text;
	if(asleep>0)text+="小王"+number(asleep)+"隻 ";
	if(maps_left>0)text+="新地圖"+number(maps_left)+"張 ";
	if(tablets>0)text+="石碑"+number(tablets)+"座 ";
	if(regions[r].elder_gift[0]!=0 && !elder_done[r])text+="村長懸賞 ";
	if(shop)text+="商店新裝備 ";
	if(smith || recipe)text+=string("鐵匠")+(smith?"強化":"")+(recipe?"打造":"")+" ";
	if(mentors>0)text+="導師"+number(mentors)+"位 ";
	int thanks=0;
	for(int t=0;t<TASKS;t++)thanks+=task_state[t]==2 && maps[find_map(tasks[t].map)].region==r;
	if(thanks>0)text+="謝禮"+number(thanks)+"份 ";
	if(skill_points()>0)text+="技能點"+number(skill_points())+"(C)";
	return text==""?"":in_color("還能變強:",10)+text;
}

//======== 小鎮的人和導師 ========
//福袋:三成是只有福袋才有的裝備,不然是消耗品。價錢是這一區裝備的三分之一,平均起來差不多
void open_lucky_bag(){
	int r=maps[cur_map].region;
	int price=deal(full_gold[r]/3);
	if(!confirm("要花"+number(price)+"枚金幣買一個福袋嗎?(現在有"+number(gold)+"枚)"))return;
	if(gold<price){
		message=wrong("金幣不夠");
		return;
	}
	gold-=price;
	message="打開福袋......";
	vector<int> prizes;
	for(int i=0;i<ITEMS;i++)if(items[i].shop==LUCKY_BAG && items[i].tier<=r && !owned[i])prizes.push_back(i);
	const char* other[5]={"藥水","魔力水","食物","礦石","復活羽毛"};
	get_item(!prizes.empty() && rand()%100<30?items[prizes[rand()%prizes.size()]].name:other[rand()%5]);
}

//第i列的人有沒有委託,-1是沒有
int task_of(int i){
	for(int t=0;t<TASKS;t++)if(strcmp(tasks[t].name,persons[i].name)==0 && strcmp(tasks[t].map,persons[i].map)==0)return t;
	return -1;
}

//用舊裝備換新的。舊的在別的地方還買得到,所以不會永遠少一件
void swap_items(int t){
	Task& a=tasks[t];
	const int old=find_item(a.what);
	say_pages(a.name,a.ask);
	if(!owned[old] || ore<a.amount){
		message=wrong(string("要有「")+a.what+"」和"+number(a.amount)+"個礦石才能換");
		return;
	}
	if(!confirm("要用「"+item_name(old)+"」和"+number(a.amount)+"個礦石換「"+a.gift+"」嗎?"))return;
	ore-=a.amount;
	owned[old]=false;
	upgrade[old]=0;
	replace(equip,equip+WORN,old,-1);
	task_state[t]=3;
	say(a.name,"成交!舊東西到了新的人手上,又是一個新的故事。");
	get_item(a.gift);
	update_stats();
}

//委託:第一次說話就接下來,做到了再回來拿謝禮
void talk_task(int t){
	Task& a=tasks[t];
	if(a.kind==SWAP){
		swap_items(t);
		return;
	}
	if(task_state[t]==0){
		const bool done=(a.kind==BEAT || a.kind==VISIT || a.kind==SHOW || a.need==NEED_TASKS) && task_ready(t); //還沒拜託就做到了
		const string ask=a.ask;
		say_pages(a.name,done?ask.substr(0,ask.rfind('/')):ask); //最後一頁是拜託的話,已經做到就不用說
		task_state[t]=1;
		task_count[t]=a.kind==COUNT && a.need!=NEED_TASKS?need_now(0,a.need):0;
		if(!done){
			message+=string("接下了")+a.name+"的委託,在背包(B)可以看到";
			return;
		}
		if(a.kind==BEAT || a.kind==VISIT)say(a.name,a.kind==BEAT?"......什麼?你已經解決了?":"......什麼?你已經去過了?");
	}
	if(!task_ready(t)){
		say(a.name,string("還沒好嗎?沒關係,慢慢來。(")+a.note+(a.amount>1?" "+number(max(task_now(t),0))+"/"+number(a.amount):"")+")");
		return;
	}
	if(a.kind==BRING){
		if(!confirm("要把"+number(a.amount)+"個"+a.what+"交給"+a.name+"嗎?"))return;
		*stuff_of(a.what)-=a.amount;
	}
	say_pages(a.name,a.thanks);
	task_state[t]=3;
	message+=string(a.name)+"送你謝禮!";
	get_item(a.gift);
}

//這個人現在要說的話
const char* words_of(int i){
	const char* text=persons[i].text;
	for(int n=0;n<LATERS;n++){
		Later& a=later_words[n];
		if(strcmp(a.name,persons[i].name)==0 && (strcmp(a.after,"寶珠")==0?orbs()>=regions[REGIONS-1].need:beaten[find_type(a.after)]))text=a.text;
	}
	return text;
}

void talk_person(int i){
	Person& p=persons[i];
	const int t=task_of(i);
	string name=p.name;
	message="";
	play_sound("說話");
	if(moved_on(i))say_pages(name+"的信","你走得太快了,我先到前面去等你。本來想當面說的話,都寫在這裡。/"+string(p.text));
	else if(t==-1 || !met[i] || task_state[t]==3)say_pages(name,words_of(i)); //有委託的人,第二次開始直接說委託
	for(int n=0;n<TASKS;n++){ //別人託你送來的信
		if(tasks[n].kind!=TELL || task_state[n]!=1 || name!=tasks[n].what)continue;
		say(name,string("咦,")+tasks[n].name+"託你送信來?......謝謝你跑這麼遠!");
		task_count[n]=1;
	}
	if(!met[i] && p.gift[0]!=0){
		message=name+"送你禮物!";
		get_item(p.gift);
	}
	met[i]=true;
	if(t!=-1 && task_state[t]!=3)talk_task(t);
	if(name=="莫莉" || name=="莉莉" || name=="莎莎")open_shop(COLLECTOR);
	if(name=="流浪商人")open_shop(TRADER+maps[cur_map].region);
	if(name=="福袋姊姊")open_lucky_bag();
}

void enter_duel(int i){
	duel=i;
	duel_home=cur_map;
	duel_turns=duel_hits=0;
	clear_effects();
	memset(waiting,0,sizeof(waiting));
	enter_map(DOJO,maps[DOJO].rows-4,maps[DOJO].cols/2);
	update_stats();
	hp=limited(HALF_HP)?max_hp/2:max_hp;
	energy=energy_max()*jobs[job].start/100;
	duel_hp=hp;
	spawn(0,MENTORS+i,4,maps[DOJO].cols/2);
	message=string(monster_type[MENTORS+i].name)+":放馬過來!";
	play_music(now_song(),"強敵");
}

//比試結束,回到原本的小鎮。result是空的就是贏了
void leave_duel(string result){
	int i=duel;
	int stage=mentor_stage[i];
	duel=-1;
	clear_effects();
	memset(waiting,0,sizeof(waiting));
	enter_map(duel_home,-1,0);
	hurt="";
	update_stats();
	hp=max_hp;
	energy=energy_max()*jobs[job].start/100;
	play_music(now_song(),result==""?"大勝利":"倒下");
	string name=monster_type[MENTORS+i].name;
	if(result!=""){
		message=result+"。"+name+":還差一點,準備好了再來!";
		return;
	}
	mentor_stage[i]++;
	message=in_color("通過了"+name+"第"+number(stage+1)+"階的考驗! ",14);
	int s=MASTER_SKILLS+i*STAGES+stage;
	if(present_of(s)==-1)learn(s);
	else get_item(skills[s].name);
	need_save=true;
}

//每回合檢查比試有沒有結束
void check_duel(){
	if(duel==-1)return;
	Trial& t=trial_now();
	if(hp<=0)leave_duel("你倒下了");
	else if(monsters[0].hp<=0)leave_duel("");
	else if(t.turns>0 && duel_turns>=t.turns)leave_duel("時間到了");
	else if(t.limit==MAX_HITS && duel_hits>t.value)leave_duel("被打中太多次了");
}

//導師:先看條件和限制,確定了才開始比試
void talk_mentor(int i){
	Monster_type& t=monster_type[MENTORS+i];
	play_sound("說話");
	string kind=i<JOBS?string(jobs[i].name)+"的職業導師":string(weapon_name[i-JOBS])+"的武器導師";
	string note;
	while(true){
		int stage=mentor_stage[i];
		clear_screen();
		put_title(t.name,kind+"  已經通過"+number(stage)+"/"+number(STAGES)+"階");
		panel(2,1,12,98);
		put_face(3*8,3*16,t.name,128);
		const int x=22;
		put_text(3,x,i<JOBS?"「我把這一輩子的本事分成五份。每一份,都要用一場比試來換。」":"「用同一種武器的人,一動手我就知道他練了多久。拿著它來找我。」",15,74,2);
		bool ready=true;
		if(stage==STAGES)put_text(6,x,"「我沒有東西可以教你了。去吧,別丟我的臉!」",14);
		else{
			Trial& a=trials[i*STAGES+stage];
			int s=MASTER_SKILLS+i*STAGES+stage;
			int now=need_now(i,a.need);
			bool ok[3]={level>=mentor_level[stage],now>=a.amount,i<JOBS || items[equip[0]].weapon==i-JOBS};
			string text[3]={"等級到"+number(mentor_level[stage])+"級(現在"+number(level)+"級)",
				string(a.need==NEED_MASTERY?weapon_name[i<JOBS?(i==MONK?FIST:weapon()):i-JOBS]:"")+need_text[a.need][0]+number(a.amount)+need_text[a.need][1]+"(現在"+number(min(now,a.amount))+")",
				i<JOBS?"":"手上要拿著"+string(weapon_name[i-JOBS])};
			put_text(6,x,"第"+number(stage+1)+"階的條件",14);
			for(int n=0;n<3;n++){
				if(text[n]=="")continue;
				put_text(7+n,x+2,(ok[n]?"[達成] ":"[還沒] ")+text[n],ok[n]?10:12);
				ready=ready && ok[n];
			}
			put_text(6,x+42,"比試的限制",14);
			put_text(7,x+44,string(limit_text[a.limit])+(a.limit==MAX_HITS?number(a.value)+"次":""),12,34);
			put_text(8,x+44,a.turns>0?"要在"+number(a.turns)+"回合內打倒導師":"沒有回合限制",a.turns>0?12:7);
			string known;
			int trick=mentor_tricks(i);
			for(int n=1;n<=MARKS;n*=2)if(trick&n)known+=string(" ")+trick_name[n];
			put_text(9,x+44,"絕招:"+in_color(known==""?" 沒有":known,13),7,34);
			put_text(10,x+44,"一下最多打掉你"+number(DUEL_PAIN)+"%的HP",7);
			put_text(11,x,"通過就會得到"+in_color(string("「")+skills[s].name+"」",11)+reward_kind(s),15);
		}
		put_text(14,3,"五階的獎勵",14);
		for(int n=0;n<STAGES;n++){
			int s=MASTER_SKILLS+i*STAGES+n;
			put_text(15+n*2,3,number(n+1)+"階 "+fill_line(skills[s].name,12)+fill_line(reward_kind(s),6)+reward_text(s),n<stage?14:n==stage?15:8,94,2);
		}
		put_text(25,3,"比試開始時HP會補滿,你越強導師也越認真。輸了不會少金幣和復活羽毛,可以一直挑戰",8);
		put_text(26,3,note,14);
		put_keys(stage==STAGES?"按Esc離開":"按J或Enter開始比試,按Esc離開");
		show();
		int key=read_key();
		if(key==KEY_ESC)return;
		if(!is_ok(key) || stage==STAGES)continue;
		if(!ready){
			note=wrong("條件還沒有全部達成");
			continue;
		}
		enter_duel(i);
		return;
	}
}

//======== 石碑、傳送石、寶箱 ========
//選一個祝福後石碑就消失,選別的鍵可以之後再來
void read_tablet(int y,int x){
	int amount=2+maps[cur_map].region*2;
	string text[3]={"1 力量:攻擊+1","2 生命:HP上限+"+number(amount),"3 敏捷:技能少等1回合(最多2次)"};
	message="石碑發出光芒,選一個祝福";
	drew_map();
	panel(8,28,6,44,0x10132a);
	for(int i=0;i<6;i++)put_text(8+i,28,string(44,' '),7);
	put_text(8,30,"選一個祝福,其他鍵是之後再來",14);
	for(int i=0;i<3;i++){
		put_text(10+i,30,text[i],15);
		add_button(10+i,28,1,44,'1'+i);
	}
	show();
	int key=read_key();
	if(key=='1')bless[0]++;
	else if(key=='2'){
		bless[1]+=amount;
		hp+=amount;
	}
	else if(key=='3' && bless[2]<2)bless[2]++;
	else{
		message="石碑還在等你做決定";
		return;
	}
	blessed[cur_map]=true;
	map[y][x]=0;
	update_stats();
	message="祝福進入你的身體,石碑化成了光";
	play_sound("祝福");
}

//傳送石:去過的傳送石都可以選
void open_portal(){
	if(duel!=-1){
		if(confirm("要放棄這場比試嗎?"))leave_duel("你放棄了比試");
		return;
	}
	int cursor=-1;
	while(true){
		vector<int> list;
		vector<string> lines,icons;
		int last=0; //最近離開的那一個,倒下後馬上可以回到王的門口
		for(int r=0;r<REGIONS;r++){
			for(int m=0;m<MAPS && orbs()>=regions[r].need;m++){
				if(maps[m].region!=r || !visited[m] || !has_thing(m,'S') || m==cur_map || m==DOJO)continue;
				list.push_back(m);
				if(left_turn[m]>left_turn[list[last]])last=list.size()-1;
				string outside; //外面是哪一隻王的房間,進去過才知道名字
				for(int d=0;d<4;d++){
					if(!boss_door(m,d))continue;
					int room=neighbor(m,d),b=boss_at(room);
					outside+=in_color(string("  ")+rank_name[monster_type[b].rank]+(visited[room]?monster_type[b].name:"")+"的門口",beaten[b]?8:rank_color[monster_type[b].rank]);
				}
				lines.push_back(in_color(fill_line(region_name(r),12),element_color[regions[r].element])+fill_line(maps[m].name,14)+map_things(m)+outside);
				icons.push_back("傳送石");
			}
		}
		if(cursor==-1)cursor=last;
		clear_screen();
		put_title("傳送石","走到有傳送石的地圖就會解鎖");
		if(list.empty())put_text(3,2,"還沒有其他解鎖的傳送石,每個小鎮和王的房間外面都有一個",8);
		draw_list(lines,cursor,3,1,22,76,true,&icons);
		put_keys("上下鍵選擇,按J或Enter傳送,按Esc離開");
		show();
		int key=read_key();
		if(key==KEY_ESC)return;
		if(move_cursor(key,cursor,list.size()) || !is_ok(key) || list.empty())continue;
		enter_map(list[cursor],-1,0);
		message="傳送到"+string(maps[cur_map].name)+"了。"+message;
		play_music(now_song(),"傳送");
		return;
	}
}

void open_chest(int y,int x){
	for(int c=0;c<CHESTS;c++){
		if(chest_map(c)!=cur_map || chest_y[c]!=y || chest_x[c]!=x || opened[c])continue;
		opened[c]=true;
		map[y][x]=0;
		int total=count(opened,opened+CHESTS,true);
		if(total>=20)unlock(15);
		if(total==CHESTS)unlock(16);
		int k=chests[c].kind==1?free_monster():-1;
		play_sound(k!=-1?"寶箱怪":"開寶箱");
		if(k!=-1){
			spawn(k,MIMIC,y,x);
			paint(y,x,"煙");
			add_words(y,x,"!",12,24);
			message="寶箱張開嘴巴咬過來了!是寶箱怪! ";
			unlock(17);
			return;
		}
		if(chests[c].kind==2)unlock(18);
		message="打開寶箱,";
		get_item(chests[c].item);
		return;
	}
}

//======== 路上的事件 ========
//這張地圖的「？」,選一個做法。結果不一定是好的
void run_event(int y,int x){
	Event& e=events[cur_event];
	int r=maps[cur_map].region;
	int money=10+r*r*8;
	string note;
	while(true){
		drew_map();
		panel(4,8,17,80,0x10132a);
		for(int i=4;i<21;i++)put_text(i,8,string(80,' '),7);
		put_face(10*8,5*16+8,e.picture,104);
		put_text(6,26,e.name,14);
		put_text(8,26,e.text,15,60,3);
		for(int n=0;n<2;n++){
			Choice& c=e.choice[n];
			string cost=c.cost;
			add_button(13+n*2,26,1,60,'1'+n);
			put_text(13+n*2,26,in_color(number(n+1)+" ",14)+c.text+(cost==""?"":in_color("  (要用掉"+cost+(cost=="金幣"?number(money):"1個")+")",8)),15);
		}
		put_text(18,26,note,12);
		put_text(19,26,"按1或2選擇,按Esc離開",11);
		show();
		int key=read_key();
		if(key==KEY_ESC)return;
		if(key!='1' && key!='2')continue;
		Choice& c=e.choice[key-'1'];
		string cost=c.cost;
		int* have=cost=="藥水"?&potion:cost=="食物"?&food:cost=="礦石"?&ore:cost=="金幣"?&gold:NULL;
		int pay=cost=="金幣"?money:1;
		if(have!=NULL && *have<pay){
			note=wrong(cost+"不夠");
			continue;
		}
		if(have!=NULL)*have-=pay;
		map[y][x]=0;
		cur_event=-1;
		bool good=rand()%100<c.chance || (c.chance>0 && wearing(LUCKY_EVENT));
		string result=good?c.good:c.bad;
		message=string(good?c.good_text:c.bad_text)+" ";
		play_sound(good?"得到":"不行");
		if(result=="治療"){
			hp=max_hp;
			energy=energy_max();
		}
		else if(result=="經驗")gain_exp(level_need()/5+5);
		else if(result=="強化")boost=20;
		else if(result=="受傷")hp=max(hp-max_hp/5,1);
		else if(result=="中毒")add_status(POISON);
		else if(result=="混亂")add_status(CONFUSE);
		else if(result=="怪物"){
			for(int n=0;n<3;n++){
				int k=free_monster();
				int my=py,mx=px;
				nearest_free(my,mx);
				if(k==-1 || map[my][mx]!=0)break;
				vector<int>& list=region_monsters(r);
				spawn(k,list[rand()%list.size()],my,mx);
				monsters_left[cur_map]++;
			}
			play_sound("警告");
		}
		else if(result!="")get_item(result);
		return;
	}
}

//======== 互動和採集 ========
//跟旁邊的東西互動,面向的優先
bool interact(){
	for(int i=0;i<4;i++){
		int d=(facing+i)%4;
		int y=py+move_y[d];
		int x=px+move_x[d];
		if(!inside(y,x))continue;
		int tile=map[y][x];
		if(!can_use(tile))continue;
		facing=d;
		if(tile==SHOP || tile==SMITH || tile==PORTAL)play_sound("選單");
		if(tile==CHEST)open_chest(y,x);
		else if(tile==SHOP)open_shop(maps[cur_map].region);
		else if(tile==SMITH)open_smith();
		else if(tile==ELDER)talk_elder();
		else if(tile==TABLET)read_tablet(y,x);
		else if(tile==PORTAL)open_portal();
		else if(tile==EVENT)run_event(y,x);
		else if(tile>=MENTOR_TILE)talk_mentor(tile-MENTOR_TILE);
		else if(tile>=PERSON_TILE)talk_person(tile-PERSON_TILE);
		else if(tile==DOOR){
			for(int n=0;n<4;n++){ //門在哪一邊的出口
				Cell c=exit_cell(n);
				if(neighbor(cur_map,n)!=-1 && is_locked(cur_map,n) && max(abs(c.y-y),abs(c.x-x))<=1)return open_door(n);
			}
		}
		else if(tile==FOUNTAIN){
			if(fountain_used)message=wrong("泉水乾了,離開這張地圖再回來就會恢復");
			else{
				fountain_used=!has_thing(cur_map,'M'); //小鎮的泉水不會乾
				hp=max_hp;
				energy=energy_max();
				memset(status,0,sizeof(status));
				message="清涼的泉水讓你HP和資源全滿!";
				play_sound("泉水");
			}
		}
		else if(tile==SIGN){
			for(int n=0;n<SIGNS;n++)if(find_map(signs[n].map)==cur_map)say("告示牌",string(signs[n].text).substr(string("告示牌:").size()));
		}
		else if(tile==BOOK){
			const int b=book_at(cur_map);
			say_pages(books[b].name,books[b].text);
			found_book[b]=true;
			map[y][x]=0;
			need_save=true;
			message="把"+in_color(books[b].name,14)+"夾進手記了。按B打開背包,隨時可以再看";
		}
		else if(tile==CRYSTAL){
			const int c=crystal_at(cur_map);
			if(count(found_crystal,found_crystal+CRYSTALS,true)>0 || say("旁白","水晶裡面有光在動。你把它拿到眼前,四周的聲音一點一點不見了......"))play_memory(c);
			found_crystal[c]=true;
			map[y][x]=0;
			need_save=true;
			message="把記憶水晶"+in_color("「"+string(crystals[c].name)+"」",13)+"收好了。按B打開背包,隨時可以再看";
		}
		return true;
	}
	return false;
}

//在旁邊的水、樹、岩石採集,面向的優先,有採才回傳true
bool gather(){
	for(int i=0;i<4;i++){
		int d=(facing+i)%4;
		int y=py+move_y[d];
		int x=px+move_x[d];
		if(!inside(y,x) || (map[y][x]!=POND && map[y][x]!=TREE && map[y][x]!=STONE))continue;
		int tile=map[y][x];
		if(gather_left[cur_map]==0){
			message=wrong("這裡暫時採不到東西了,過一陣子再來");
			return false;
		}
		gather_left[cur_map]--;
		facing=d;
		paint(y,x,tile==POND?"釣":tile==TREE?"採":"挖");
		lunge(PLAYER_ID,move_x[d]*6,move_y[d]*6,200);
		play_sound("採集");
		hold_effect(150);
		int luck=rand()%(wearing(FISHER)?75:100);
		int r=maps[cur_map].region;
		int more=wearing(GATHERER)?2:1;
		message=tile==POND?"釣到一隻舊靴子......":"什麼都沒有";
		if(luck<(tile==POND?80:75)){
			play_sound("得到");
			message="";
			if(tile==POND && luck<65){
				add_stuff("食物",more);
				if(++fishes>=15)unlock(29);
			}
			else if(tile==POND)add_stuff("金幣",(5+r*15)*more);
			else if(tile==TREE)add_stuff(luck<55?"食物":"藥水",more);
			else add_stuff("礦石",(1+r/2)*more);
		}
		return true;
	}
	message=wrong("旁邊沒有水、樹或岩石可以採集");
	return false;
}
