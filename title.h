//存檔讀檔、成就、說明、聲音、新遊戲、標題、結局

//======== 存檔和讀檔 ========
string slot_text(int slot){
	Save_head head;
	string name=slot==0?"AUTO  ":fill_line(number(slot),4)+"  ";
	if(!read_head(slot,head)){
		FILE* file=fopen(save_name(slot).c_str(),"rb");
		if(file==NULL)return name+in_color("空的",8);
		fclose(file);
		return name+in_color("讀不到(別的版本或檔案壞了)",8);
	}
	return name+fill_line(jobs[head.job].name,9)+fill_line(number(head.level)+"級",6)+fill_line(maps[head.map].name,14)+"寶珠"+number(head.orbs)+"/7  "+hard_name[head.hard]
		+fill_line(head.round_no>0?" 第"+number(head.round_no+1)+"輪":"",9)+"第"+fill_line(number(head.turns)+"回合",12)+head.date;
}

//存檔和讀檔的清單,最上面是自動存檔。讀檔讀到了就回傳true
bool open_saves(bool saving){
	int cursor=saving?1:0;
	string note;
	vector<string> lines;
	for(int i=0;i<=SLOTS;i++)lines.push_back(slot_text(i));
	while(true){
		clear_screen();
		put_title(saving?"存檔":"讀檔",saving?"最上面的AUTO是自動存檔,時機由系統決定,不能自己存":"最上面的AUTO是系統幫你存的自動存檔");
		draw_list(lines,cursor,2,1,22,97);
		put_text(25,2,note,14);
		put_keys(string("上下鍵選擇,左右鍵跳10格,按J或Enter")+(saving?"存檔":"讀檔")+",按Esc返回");
		show();
		int key=read_key();
		note="";
		if(key==KEY_ESC || (saving && key=='s') || (!saving && key=='l'))return false;
		if(move_cursor(key,cursor,SLOTS+1))continue;
		if(key==KEY_LEFT)cursor=max(cursor-10,0);
		if(key==KEY_RIGHT)cursor=min(cursor+10,SLOTS);
		if(key==KEY_LEFT || key==KEY_RIGHT)play_sound("游標");
		if(!is_ok(key))continue;
		Save_head head;
		FILE* file=fopen(save_name(cursor).c_str(),"rb");
		bool exists=file!=NULL;
		if(exists)fclose(file);
		if(saving){
			if(cursor==0)note=wrong("自動存檔只有系統能存,請選下面的格子");
			else if(duel!=-1)note=wrong("比試的時候不能存檔");
			else if(!exists || confirm("第"+number(cursor)+"格已經有存檔,要取代嗎?")){
				bool ok=save_game(cursor);
				note=ok?"存好了!":"存檔失敗";
				play_sound(ok?"存檔":"不行");
				lines[cursor]=slot_text(cursor);
			}
		}
		else if(!exists)note=wrong("這一格是空的");
		else if(!read_head(cursor,head) || !load_game(cursor))note=wrong("讀不到這個存檔");
		else{
			for(int s=MASTER_SKILLS;s<ART_SKILLS;s++){ //導師的這一階改成送裝備以前就通過的人,也要拿到裝備
				int i=present_of(s);
				if(i==-1 || mentor_stage[(s-MASTER_SKILLS)/STAGES]<=(s-MASTER_SKILLS)%STAGES)continue;
				owned[i]=true;
				replace(slots[0],slots[0]+WEAPONS*10,s,-1);
			}
			for(int i=0;i<ITEMS;i++)upgrade[i]=min(upgrade[i],upgrade_limit(i)); //以前的版本每一區都可以強化到+10
			update_stats();
			set_scenery();
			message="讀檔完成,歡迎回來!";
			play_sound("確定");
			hurt="";
			return true;
		}
	}
}

//======== 成就和說明 ========
void open_achievements(){
	int cursor=0;
	while(true){
		vector<string> lines;
		for(int i=0;i<ACHIEVEMENTS;i++){
			lines.push_back(in_color(string(achieved[i]?"[達成] ":"[    ] ")+fill_line(achievements[i].name,16)+achievements[i].info,achieved[i]?14:8));
		}
		clear_screen();
		put_title("成就","達成 "+number(count(achieved,achieved+ACHIEVEMENTS,true))+"/"+number(ACHIEVEMENTS));
		draw_list(lines,cursor,2,1,25,97);
		put_keys("上下鍵捲動,按Esc返回");
		show();
		int key=read_key();
		if(!move_cursor(key,cursor,ACHIEVEMENTS))return;
	}
}

//操作說明有兩頁
void open_help(){
	const char* tabs[2]={"操作和戰鬥","王和成長"};
	const char* text[2][24]={{
		"方向鍵          移動。走到地圖邊緣的缺口會到相鄰的地圖",
		"J               旁邊有寶箱、人或傳送石時互動,不然就是普通攻擊",
		"1到9和0         使用技能欄的十個技能",
		"                攻擊和技能都是先按一次瞄準,用方向鍵選方向,再按一次同樣的鍵才發動",
		"                例如 J 上 J、1 下 1、2 上 下 2,方向不用換就 5 5",
		"                位移的技能會用藍色的腳印畫出會停在哪裡",
		"空白鍵          原地等待一回合",
		"G再按方向鍵     自動走到那一邊的出口,有怪物靠近就會停下來",
		"Q               換成下一把武器         F  採集旁邊的水、樹、岩石",
		"M B C V T       大地圖、背包、技能、裝備、圖鑑(圖鑑要先跟收藏家買)",
		"S L             存檔、讀檔。換地圖和打倒王的時候系統也會自動存檔",
		"路上的日記和書  按J撿起來,會收進背包的「手記」,隨時可以再看。大地圖上會寫哪裡還有書",
		"會發光的水晶    按J拿起來,會看到以前發生的事。看完收進背包的「水晶」,大地圖上寫「晶」",
		"滑鼠            點地圖會走過去或互動,點怪物瞄準、再點一次攻擊,點技能欄和按鈕也可以,右鍵是返回",
		"                指著狀態的圖標會說明效果。藍框是強化,紅框是壞狀態,旁邊的數字是還有幾回合","",
		"王的招式範圍只會出現兩次:剛出招的時候(數字是幾回合後發動)和最後一回合,中間要自己記住",
		"王剩一半血會狂暴,之後看過的招式不會再畫範圍,第一回合只看得到牠頭上的記號和數字",
		"大王以上都有自己的絕招,有些招式沒有前搖,有些會接成連招。怎麼躲沒有人會教你,要自己學",
		"王放完招會有破綻,2回合不會動也不會打人,是攻擊的好機會",
		"被大王以上打中會留下易傷:12回合內再受到的傷害多20%,可以疊5層",
		"水剋火、火剋土、土剋雷、雷剋水,光和暗互剋。瞄準時下面會顯示預測的傷害",
		"水邊的怪物被雷打會更痛,火可以燒掉樹,土可以打碎岩石",
		"讓怪物不能動的招式也會停住王的倒數。終極王只有一半時間,而且王被控制完會免疫3倍的回合",
	},{
		"每一區有8到9隻小王(綠圈)、4隻大王(紅圈)和1隻終極王(紫圈)。最後一區有1隻大王和終焉王",
		"小王睡在路上,打倒1、2、3、4隻會打開四隻大王的門。四隻大王都倒下,終極王的門就會打開",
		"終極王有兩個階段,終焉王有三個。有些大王是兩隻一起,先倒下一隻,另一隻會生氣",
		"每打倒一隻大王,怪物強2%;終極王是10%。每打倒2隻終極王,王的房間會多1隻小王幫忙",
		"打倒2隻終極王以後,路上會有菁英怪(黃圈):打倒過的小王和王城的將軍。難度越高越多,經驗是小怪的5倍",
		"打倒終焉王以後可以開始新的一輪:難度從頭到尾都一樣高,王一出現就狂暴,房間都有3隻小王幫忙","",
		"升級會得到技能、被動和技能點。技能點可以在技能頁強化技能:傷害變高、少等幾回合、",
		"+3和+5會多出新的效果,可是消耗也會增加。被動寫著[ ]的要裝備才有效,一開始有3格",
		"同一種武器用久了熟練度會提升,學到那種武器的招式。每一把武器自己練滿,還會學到它專屬的招式,",
		"拿別的武器也能用。小鎮的職業導師和武器導師各有五階挑戰,通過就會得到特殊的招式或裝備","",
		"食物、藥水、魔力水最多帶5個,復活羽毛最多3根。戰鬥中吃喝要花一回合,而且12回合後才能再用",
		"復活羽毛每張地圖只會發動一次。金幣和礦石可以請鐵匠強化裝備、打造武器",
		"每個小鎮和王的房間外面都有傳送石,去過就能互相傳送。倒下後會回到小鎮,可以馬上傳送回王的門口",
		"有些路是捷徑,門要從另一邊才打得開。地圖上的「？」會發生事情,裂開的牆打得破",
		"收藏家三姊妹(綠葉鎮、風車鎮、綠洲鎮)賣圖鑑和探索用的飾品:尋寶器、指南針、疾行戒指......",
		"路上的人會拜託你做事,做到了有謝禮。流浪商人、舊貨爺爺和福袋姊姊在小鎮外面,每一區都有",
		"招式的傷害有的看攻擊力,有的看生命或防禦。有些在HP低、資源多、目標虛弱的時候更強,",
		"有些會讓目標繳械、重傷、潮濕(下一次被雷打更痛)......接著用對的招式打,就是連招","",
		"每件武器和防具最多能強化幾級都不一樣,每打倒一隻終極王就會提高。越早拿到的可以強化越多級,",
		"最後跟新的一樣強,只是要花更多金幣和礦石。套裝全部穿在身上會多出被動或招式,有些裝備會改變打法,",
		"有得也有失。鐵匠的「配方」要先達成條件才能做。音樂、音效和視窗的大小在選單(Esc)的「設定」裡調",
	}};
	int page=0;
	while(true){
		clear_screen();
		put_title("操作說明");
		put_tabs(tabs,2,page,14,14);
		for(int i=0;i<24 && text[page][i]!=NULL;i++)put_text(2+i,2,text[page][i],15);
		put_keys("左右鍵換頁,按Esc返回");
		show();
		if(!move_tab(read_key(),page,2))return;
	}
}

//======== 設定 ========
//調音量和視窗大小,還可以試聽每一首歌和每一個音效
void open_settings(){
	const int WIDTH=9; //一列有幾個
	vector<string> names;
	for(int i=0;i<SONGS;i++)names.push_back(songs[i].name);
	while(names.size()%WIDTH!=0)names.push_back("");
	const int first=names.size(); //從這裡開始是音效
	for(int i=0;i<BLIPS;i++){
		string name=blips[i].name;
		if(name.size()==1 || find(names.begin()+first,names.end(),name)!=names.end())continue; //一個字母的是鼓
		names.push_back(name);
	}
	while(names.size()%WIDTH!=0)names.push_back("");
	const int size=names.size();
	int cursor=0;
	while(true){
		clear_screen();
		put_title("設定",sound_ready?"":in_color("找不到喇叭或耳機,所以沒有聲音",12));
		for(int n=0;n<2;n++){
			int volume=n==0?music_volume:sound_volume;
			put_text(2+n,2,n==0?"音樂":"音效",7);
			put_bar(2+n,7,volume,10,20,n==0?11:14);
			put_text(2+n,28,fill_line(number(volume),4)+(n==0?"1小聲   2大聲":"3小聲   4大聲"),7);
			add_button(2+n,32,1,6,'1'+n*2);
			add_button(2+n,40,1,6,'2'+n*2);
		}
		put_text(4,2,"視窗  按5換大小,也可以直接拉視窗的邊",7);
		for(int i=0;i<WINDOW_SIZES;i++){
			if(i==window_size)add_fill((44+i*9)*8,4*16,8*8,16,0x4a5cb0);
			put_text(4,44+i*9+(8-text_width(size_name[i]))/2,size_name[i],i==window_size?15:7);
			add_button(4,44+i*9,1,8,KEY_TAB+i);
		}
		put_text(6,2,"試聽音樂",14);
		put_text(first/WIDTH+8,2,"試聽音效",14);
		for(int i=0;i<size;i++){
			int y=i/WIDTH+(i<first?7:9);
			int x=2+i%WIDTH*11;
			if(i==cursor)add_fill(x*8-4,y*16,84,16,0x3a4580);
			put_text(y,x,names[i],i==now_playing?14:i==cursor?15:7);
			if(names[i]!="")add_button(y,x,1,10,KEY_ROW+i);
		}
		put_keys("方向鍵選擇,按J或Enter試聽,按Esc返回");
		show();
		int key=read_key();
		if(key==KEY_ESC)return;
		if(key>=KEY_ROW && key<KEY_ROW+size){ //點一下就試聽
			cursor=key-KEY_ROW;
			key=13;
		}
		int d=key_direction(key);
		if(key=='5' || (key>=KEY_TAB && key<KEY_TAB+WINDOW_SIZES)){
			window_size=key=='5'?(window_size+1)%WINDOW_SIZES:key-KEY_TAB;
			set_window_size();
			save_settings();
		}
		else if(d!=-1)cursor=(cursor+move_y[d]*WIDTH+move_x[d]+size)%size;
		else if(key>='1' && key<='4'){
			change_volume(key<'3'?music_volume:sound_volume,key%2==0?1:-1);
			save_settings();
			if(key>='3')play_sound("打中");
		}
		else if(is_ok(key)){
			if(cursor>=first)play_sound(names[cursor]);
			else if(cursor<SONGS)play_music(cursor);
		}
	}
}

//======== 新遊戲和新的一輪 ========
//把世界變回一開始的樣子
void reset_world(){
	memset(beaten,0,sizeof(beaten));
	memset(opened,0,sizeof(opened));
	memset(blessed,0,sizeof(blessed));
	memset(unlocked,0,sizeof(unlocked));
	memset(met,0,sizeof(met));
	memset(elder_met,0,sizeof(elder_met));
	memset(elder_done,0,sizeof(elder_done));
	memset(left_turn,0,sizeof(left_turn));
	fill(monsters_left,monsters_left+MAPS,-1);
	fill(gather_left,gather_left+MAPS,3);
	memset(task_state,0,sizeof(task_state));
	quest_kind=0;
	duel=-1;
	won=false;
	int m=find_map("起始森林");
	home=find_map("綠葉鎮");
	enter_map(m,maps[m].rows/2,maps[m].cols/2);
	hp=max_hp;
	hurt="";
	message="沿著路走就是綠葉鎮。先看看附近的告示牌,按M可以看大地圖";
}

void new_game(int difficulty,int j){
	for(int i=0;i<PARTS;i++)memset(parts[i].data,0,parts[i].size);
	hard=difficulty;
	level=1;
	memset(equip,-1,sizeof(equip));
	equip[0]=find_item(jobs[j].weapon);
	owned[equip[0]]=true;
	duel=-1;
	potion=2;
	change_job(j);
	reset_world();
}

//等級、裝備、技能和金幣都留著,怪物變得更強
void new_round(){
	round_no++;
	clear_effects();
	memset(waiting,0,sizeof(waiting));
	reset_world();
	energy=energy_max()*jobs[job].start/100;
	unlock(39);
	show_scene("新的一輪");
}

//開新遊戲:先選難度再選職業。取消就回傳false
bool choose_new_game(){
	const char* names[3]={"簡單  怪物比較弱,想輕鬆看故事","普通  建議第一次玩","困難  怪物的血量和傷害多兩成"};
	vector<string> lines(names,names+3);
	int cursor=1;
	while(true){
		clear_screen();
		put_title("開始新遊戲");
		put_text(4,10,"卡爾蘭王國的國王代代長壽,七隻守護獸看著七顆寶珠,兩千年來都很平靜。",7);
		put_text(5,10,"可是最近幾年,守護獸一隻一隻發狂,人們開始叫牠們「終極王」。",7);
		put_text(6,10,"王城說一切都很好。有一個戴斗篷的人不相信,到處在找能打碎寶珠的人......",7);
		put_text(11,10,"選擇難度",14);
		draw_list(lines,cursor,13,10,3,50);
		put_keys("上下鍵選擇,按J或Enter開始,按Esc返回");
		show();
		int key=read_key();
		if(key==KEY_ESC)return false;
		if(move_cursor(key,cursor,3,true) || !is_ok(key))continue;
		play_sound("確定");
		int j=choose_job(0);
		if(j==-1)continue;
		new_game(cursor,j);
		show_scene("開始");
		return true;
	}
}

//======== 標題和選單 ========
//標題的背景:夜晚的草地上,八種職業面對著王
void draw_title_back(){
	for(int i=0;i<29*50;i++){
		int y=i/50,x=i%50;
		add_picture(find_picture(y<24?"地板_森林":"地板_城堡"),x*16,y*16).flip=(y*7+x*3)%4;
	}
	add_fill(0,0,ART_W,ART_H,0x0c0c24,62);
	for(int x=0;x<50;x++){
		if((x*7+3)%5<3)add_picture(find_picture("樹"),x*16,0);
		if((x*5+1)%7<4)add_picture(find_picture("樹"),x*16+5,14);
	}
	for(int j=0;j<JOBS;j++){
		Art& a=add_picture(find_picture(jobs[j].name),30+j%2*44+(j/2)%2*20,160+j/2*52);
		a.zoom=2;
		a.move=1;
	}
	const char* bosses[6]={"古樹王","九頭蛇","巨龍","雷神鳥","審判天使","吸血鬼王"};
	for(int i=0;i<6;i++){
		Art& a=add_picture(find_picture(bosses[i]),620+i%2*76+(i/2)%2*16,160+i/2*66);
		a.zoom=2;
		a.move=1;
	}
	Art& a=add_picture(find_picture("終焉魔王"),500,190);
	a.zoom=4;
	a.move=1;
}

//登入畫面,回傳true是開始遊戲,false是離開
bool title_screen(){
	int cursor=0;
	const char* names[6]={"開始新遊戲","讀檔","操作說明","成就預覽","設定","離開"};
	vector<string> lines(names,names+6);
	while(true){
		clear_screen();
		if(pictures_ready)draw_title_back();
		Big_text title={"文字勇者",ART_W/2-40,100,52,14};
		Big_text small_title={"終焉王與七顆寶珠",ART_W/2-40,148,18,15};
		big_texts.push_back(title);
		big_texts.push_back(small_title);
		panel(13,34,8,24,0x10132a);
		draw_list(lines,cursor,14,37,6,18);
		put_text(22,36,"成就 "+number(count(achieved,achieved+ACHIEVEMENTS,true))+"/"+number(ACHIEVEMENTS),7);
		if(!pictures_ready)put_text(26,24,"找不到images資料夾,地圖會用文字顯示",12);
		put_keys("上下鍵選擇,按J或Enter確定");
		show();
		play_music(TITLE_SONG);
		int key=read_key();
		if(move_cursor(key,cursor,6,true) || !is_ok(key))continue;
		play_sound("確定");
		if(cursor==0 && choose_new_game())return true;
		if(cursor==1 && open_saves(false))return true;
		if(cursor==2)open_help();
		if(cursor==3)open_achievements();
		if(cursor==4)open_settings();
		if(cursor==5)return false;
	}
}

//遊戲中的選單,回傳true是回到標題
bool open_system(){
	int cursor=0;
	while(true){
		vector<string> lines;
		lines.push_back("繼續遊戲");
		lines.push_back("操作說明");
		lines.push_back("成就預覽");
		lines.push_back("設定");
		lines.push_back("回到標題畫面");
		if(world_saved())lines.push_back("開始第"+number(round_no+2)+"輪(怪物更強,等級和裝備都留著)");
		clear_screen();
		put_title("選單");
		draw_list(lines,cursor,3,3,lines.size(),60);
		put_text(12,3,"存檔按S,讀檔按L。換地圖和打倒王時系統會自動存檔",7);
		put_text(14,3,"打倒怪物 "+number(kills)+"隻    倒下 "+number(deaths)+"次    回合數 "+number(turns)+"    懸賞 "+number(quests)+"次",7);
		put_text(15,3,"寶箱 "+number(count(opened,opened+CHESTS,true))+"/"+number(CHESTS)+"    地圖 "+number(count(visited,visited+MAPS,true))+"/"+number(MAPS-1)
			+"    裝備 "+number(count(owned,owned+ITEMS,true))+"/"+number(ITEMS)+"    小王 "+number(all_bosses(SMALL))+"    大王 "+number(all_bosses(BIG)),7);
		put_keys("上下鍵選擇,按J或Enter確定,按Esc返回");
		show();
		int key=read_key();
		if(key==KEY_ESC)return false;
		if(move_cursor(key,cursor,lines.size(),true) || !is_ok(key))continue;
		play_sound("確定");
		if(cursor==0)return false;
		if(cursor==1)open_help();
		if(cursor==2)open_achievements();
		if(cursor==3)open_settings();
		if(cursor==4 && confirm("沒有存檔的進度會不見,要回到標題嗎?"))return true;
		if(cursor==5 && confirm("世界會重新開始,確定嗎?")){
			new_round();
			return false;
		}
	}
}

//打倒終焉之心。回傳按了哪個鍵:J繼續冒險、N新的一輪、Esc回標題
int show_ending(){
	int best=0;
	for(int w=1;w<WEAPONS;w++)if(hits[w]>hits[best])best=w;
	clear_screen();
	Big_text title={"世界迎來了早晨",ART_W/2,60,36,14};
	big_texts.push_back(title);
	put_picture(7,46,jobs[job].name,6);
	put_text(14,20,string(jobs[job].name)+number(level)+"級  回合數"+number(turns)+"  打倒怪物"+number(kills)+"隻  倒下"+number(deaths)+"次",15);
	put_text(15,20,string("最拿手的武器:")+weapon_name[best]+"(熟練度"+number(mastery(best))+"級)",7);
	put_text(16,20,"寶箱"+number(count(opened,opened+CHESTS,true))+"/"+number(CHESTS)+"  去過的地圖"+number(count(visited,visited+MAPS,true))+"/"+number(MAPS-1)
		+"  裝備"+number(count(owned,owned+ITEMS,true))+"/"+number(ITEMS)+"  成就"+number(count(achieved,achieved+ACHIEVEMENTS,true))+"/"+number(ACHIEVEMENTS),7);
	put_text(18,20,string("你的稱號:")+(deaths==0?"不死的傳說":hard==2?"真正的勇者":deaths<5?"七珠英雄":"永不放棄的冒險者"),14);
	put_text(21,20,in_color("J",14)+"  繼續在和平的世界裡冒險",15);
	put_text(22,20,in_color("N",14)+"  開始第"+number(round_no+2)+"輪:世界重新開始,怪物更強,等級、裝備和技能都留著",15);
	put_text(23,20,in_color("Esc",14)+"  回到標題畫面",15);
	put_text(25,20,"以後也可以從選單開始新的一輪",8);
	add_button(21,20,1,60,13);
	add_button(22,20,1,60,'n');
	add_button(23,20,1,60,KEY_ESC);
	show();
	int key;
	do key=read_key();
	while(!is_ok(key) && key!='n' && key!=KEY_ESC);
	return key;
}
