//編譯:g++ cpp_word_rpg.cpp -static -o cpp_word_rpg.exe
//其他的.h檔和images資料夾要放在同一個資料夾,全部都是UTF-8
#include <iostream>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sstream>
#include <string>
#include <vector>
#include <windows.h>
using namespace std;

#include "data.h"   //遊戲內容:職業、技能、裝備、怪物、王的招式、地圖、寶箱、人物、劇情
#include "music.h"  //樂譜和音效
#include "sound.h"  //把樂譜和音效算成聲音並播放
#include "window.h" //視窗、圖片、按鍵和滑鼠
#include "save.h"   //遊戲的狀態、存檔、成就
#include "map.h"    //產生地圖
#include "hero.h"   //角色的能力
#include "screen.h" //遊戲的畫面
#include "effect.h" //動畫和特效
#include "battle.h" //戰鬥和換地圖
#include "menu.h"   //大地圖、背包、技能、裝備、圖鑑
#include "town.h"   //小鎮的人、商店、導師、事件
#include "memory.h" //記憶水晶的動畫
#include "title.h"  //標題、存檔、設定、說明、結局
#include "play.h"   //遊戲的流程

int main(){
	load_settings();
	if(!setup_pictures() || !open_window()){
		cout<<"打不開視窗";
		return 1;
	}
	FreeConsole(); //編譯時附帶的黑色視窗用不到
	srand(time(0));
	load_achievements();
	setup_sound();
	while(title_screen())play();
}
