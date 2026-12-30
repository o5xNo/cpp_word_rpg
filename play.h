//遊戲的流程:讀按鍵、角色行動、其他東西行動

//關掉視窗之前先存進自動存檔
bool in_game;
void quit_game(){
	if(in_game && hp>0 && duel==-1)save_game(0);
	exit(0);
}

//一回合結束後:比試、復活、存檔、劇情、結局。要回標題就回傳true
bool after_turn(){
	if(duel!=-1){
		check_duel();
		if(duel!=-1)return false;
	}
	if(hp<=0 && feather>0 && !won && !feather_used){
		feather--;
		feather_used=true;
		hp=max(1,max_hp/2);
		memset(status,0,sizeof(status));
		hurt+=in_color("復活羽毛發光,你又站起來了!",14);
		play_sound("復活");
		paint(py,px,"光");
		show_heal(0);
		add_circle(px*16+8,py*16+8,6,60,0xffe27a,500);
	}
	if(need_save && hp>0){
		need_save=false;
		message+=save_game(0)?in_color("(自動存檔)",8):in_color("(自動存檔失敗!)",12);
	}
	if(next_scene!="" && hp>0){
		istringstream names(next_scene);
		string name;
		next_scene="";
		drew_map();
		hold_effect(400);
		if(strcmp(maps[cur_map].name,"宴會廳")==0)set_scenery(); //倒下的血肉王庭,動畫演完才躺在地上
		while(names>>name)show_scene(name);
	}
	if(won){
		won=false;
		int key=show_ending();
		if(key==KEY_ESC)return true;
		if(key=='n')new_round();
	}
	return false;
}

//用滑鼠點地圖的一格:旁邊的東西就互動,打得到的怪物就瞄準,不然就走過去。有花一回合才回傳true
bool click_map(Cell c){
	if(!inside(c.y,c.x))return false;
	int tile=map[c.y][c.x];
	int distance=abs(c.y-py)+abs(c.x-px);
	if(distance==0){
		rest();
		return true;
	}
	facing=key_direction(KEY_MAP+(c.y-view_y+1)*SCREEN_COLS+(c.x-view_x)*2);
	if(tile>=MONSTER_TILE){
		vector<Cell> cells=find_cells(shape_of(weapon()),NONE);
		for(size_t i=0;i<cells.size();i++){
			if(cells[i].y!=c.y || cells[i].x!=c.x)continue;
			int s=aim('j');
			if(s!=-1)use_skill(s);
			return s!=-1;
		}
	}
	if(distance>1)walk_to(c.y,c.x);
	if(!can_use(tile) || abs(c.y-py)+abs(c.x-px)!=1)return false;
	facing=key_direction(KEY_MAP+(c.y-view_y+1)*SCREEN_COLS+(c.x-view_x)*2);
	return interact();
}

//一直玩到回標題畫面
void play(){
	in_game=true;
	next_scene="";
	drew_map();
	while(true){
		play_music(now_song());
		int key=read_key();
		bool acted=false;
		if((key<256 && strchr("mbcvtsl",key)!=NULL) || key==KEY_ESC){
			play_sound("選單");
			if(key=='m')open_big_map();
			else if(key=='b')acted=open_bag();
			else if(key=='c')open_skill();
			else if(key=='v')open_equip();
			else if(key=='t')open_codex();
			else if(key=='s')open_saves(true);
			else if(key=='l')open_saves(false);
			else if(open_system())break;
			if(!acted){
				drew_map();
				continue;
			}
		}
		else message=hurt="";

		blocked=false;
		int old_hp=hp,old_level=level;
		int d=key<KEY_MAP?key_direction(key):-1;
		if(acted); //剛剛在背包裡用了東西
		else if(key>=KEY_MAP)acted=click_map(clicked_cell(key));
		else if(d!=-1)acted=move_player(d);
		else if(key==' '){
			rest();
			acted=true;
		}
		else if(key=='j' || (key>='0' && key<='9')){
			if(key=='j' && !can_hit() && interact())acted=true;
			else{
				int s=aim(key);
				if(s!=-1){
					use_skill(s);
					acted=true;
				}
			}
		}
		else if(key=='f')acted=gather();
		else if(key=='q')next_weapon();
		else if(key=='g'){
			message="要往哪邊走?按方向鍵";
			drew_map();
			d=key_direction(read_key());
			message="";
			if(d!=-1)auto_walk(d);
		}
		else continue;

		if(acted)end_turn();
		for(int n=status[STUN];n>0 && hp>0 && !won;n--){ //麻痺時怪物會繼續行動
			hurt+="你麻痺了,不能動! ";
			drew_map();
			hold_effect(350);
			end_turn();
		}
		status[STUN]=0; //剛醒來又被麻痺不算,不然會一直動不了
		if(after_turn())break;
		if(hp<=0){
			message="你倒下了......";
			play_music(-1);
			play_sound("倒下");
		}
		if(level>old_level){
			add_words(py,px,"升級!",14,20);
			paint(py,px,"戰");
			for(int i=0;i<3;i++)add_circle(px*16+8,py*16+8,6,30+i*14,0xffe27a,380,i*110);
		}
		drew_map();
		play_moves();
		if(fought)keys.clear(); //放攻擊動畫的時候按的鍵不算
		fought=false;
		if(!pictures_ready && (hp<old_hp || blocked)){
			paint(py,px,hp<old_hp?"爆":"盾");
			hold_effect(100);
			drew_map();
		}
		while(hp<=0){
			put_keys("R回到最後經過的小鎮 L讀檔");
			show();
			key=read_key();
			if(key=='r')revive();
			else if(key=='l')open_saves(false);
			else continue;
			drew_map();
		}
	}
	in_game=false;
}
