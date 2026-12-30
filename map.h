//地圖的產生和大地圖
//同一個map_seed每次都會產生一樣的地圖,換數字就換一組地圖
int map_seed=2026;

int move_x[4]={0,1,0,-1};
int move_y[4]={-1,0,1,0};
struct Cell{
	int y,x,distance;
};

bool inside(int y,int x){
	return y>=0 && y<rows && x>=0 && x<cols;
}

//擋得住攻擊和視線的東西,人也算
bool is_solid(int tile){
	return tile<PERSON_TILE?tiles[tile].solid:tile<MONSTER_TILE;
}

//名稱是name的地圖是第幾張,-1是沒有
int find_map(string name){
	for(int m=0;m<MAPS;m++)if(name==maps[m].name)return m;
	return -1;
}
const int DOJO=find_map("試煉場"); //跟導師比試的地方,不在大地圖上

//大地圖上第y列第x欄的地圖編號,-1是沒有
int world_map(int y,int x){
	if(y<0 || y>=WORLD_ROWS || x<0 || x>=WORLD_COLS || world[y*2][x*4]==' ')return -1;
	return atoi(string(world[y*2]+x*4,3).c_str());
}

//從大地圖的(y,x)往d方向的那一格寫什麼
char world_link(int y,int x,int d){
	int row=y*2+move_y[d];
	int col=x*4+1+move_x[d]*2;
	return row<0 || row>=WORLD_ROWS*2-1 || col<0 || col>=WORLD_COLS*4-1?' ':world[row][col];
}

//每張地圖往四個方向通到哪裡,-1是沒有。way是大地圖上那條路的符號
int link_to[MAPS][4];
char way[MAPS][4];
bool read_world(){
	memset(link_to,-1,sizeof(link_to));
	for(int y=0;y<WORLD_ROWS;y++){
		for(int x=0;x<WORLD_COLS;x++){
			int m=world_map(y,x);
			for(int d=0;d<4 && m!=-1;d++){
				way[m][d]=world_link(y,x,d);
				if(way[m][d]!=' ')link_to[m][d]=world_map(y+move_y[d],x+move_x[d]);
			}
		}
	}
	return true;
}
bool world_ready=read_world();

//地圖m往d方向的鄰居,-1是沒有
int neighbor(int m,int d){
	return link_to[m][d];
}

//往d方向的路是不是還鎖著的捷徑
bool is_locked(int m,int d){
	return strchr("><^v",way[m][d])!=NULL && way[m][d]!='\0' && !unlocked[m][d];
}

//捷徑的門可不可以從這一邊打開:箭頭要指向外面
bool can_unlock(int m,int d){
	return way[m][d]=="^>v<"[d];
}

bool has_thing(int m,char thing){
	return strchr(maps[m].things,thing)!=NULL;
}

//大王以上的王有自己的房間
bool is_arena(int m){
	return boss_at(m)!=-1 && monster_type[boss_at(m)].rank>=BIG;
}

//小王不在自己的地盤,也不是去幫忙別的王,就是菁英怪
bool is_elite(int type){
	return monster_type[type].rank==SMALL && boss_at(cur_map)!=type && !is_arena(cur_map);
}

//往d方向的出口中間那一格,出口寬3格
Cell exit_cell(int d){
	Cell c={d==0?0:d==2?rows-1:rows/2,d==3?0:d==1?cols-1:cols/2,0};
	return c;
}

//離最近的出口幾格
int exit_distance(int y,int x){
	int best=99;
	for(int d=0;d<4;d++){
		if(neighbor(cur_map,d)==-1)continue;
		Cell c=exit_cell(d);
		best=min(best,max(abs(y-c.y),abs(x-c.x)));
	}
	return best;
}

//放障礙物,邊界和出口前面不放,對稱的地圖兩邊一起放
void put(int y,int x,int tile){
	if(y<1 || y>rows-2 || x<1 || x>cols-2 || exit_distance(y,x)<3)return;
	map[y][x]=tile;
	if(terrain[maps[cur_map].type].mirror)map[y][cols-1-x]=tile;
}

//一整片的樹林、岩堆或水潭
void add_patch(int tile,int size){
	int y=2+rand()%(rows-4);
	int x=2+rand()%(cols-4);
	for(int i=-size;i<=size;i++){
		for(int j=-size;j<=size;j++){
			if(size==0 || i*i+j*j<=size*size/2+rand()%(size*2))put(y+i,x+j,tile);
		}
	}
}

//寬2格的河,從地圖一邊彎到另一邊,每隔一段留一座橋
void add_river(){
	bool vertical=rand()%2;
	int length=vertical?rows:cols;
	int width=vertical?cols:rows;
	int c=3+rand()%(width-7);
	int bridge=4+rand()%5;
	for(int k=1;k<length-1;k++){
		for(int w=-1;w<3;w++){
			int tile=POND;
			if(k%12==bridge)tile=0;
			else if(w<0 || w>1)continue;
			if(vertical)put(k,c+w,tile);
			else put(c+w,k,tile);
		}
		c=min(max(c+rand()%3-1,2),width-4);
	}
}

//3*2的房屋,彼此至少隔一格
void add_houses(){
	int count=rows*cols/85;
	for(int n=0;n<500 && count>0;n++){
		int y=2+rand()%(rows-5);
		int x=2+rand()%(cols-6);
		bool ok=true;
		for(int i=-1;i<3;i++){
			for(int j=-1;j<4;j++){
				if(map[y+i][x+j]!=0 || exit_distance(y+i,x+j)<4)ok=false;
			}
		}
		if(!ok)continue;
		for(int i=0;i<6;i++)put(y+i/3,x+i%3,HOUSE);
		count--;
	}
}

//先隨機放岩石,再讓每一格跟著周圍變,幾次之後就會變成自然的洞穴
void add_cave(){
	for(int i=1;i<rows-1;i++){
		for(int j=1;j<cols-1;j++)if(rand()%100<44)put(i,j,STONE);
	}
	for(int n=0;n<4;n++){
		int old[MAX][MAX];
		memcpy(old,map,sizeof(old));
		for(int i=1;i<rows-1;i++){
			for(int j=1;j<cols-1;j++){
				int walls=0;
				for(int k=0;k<9;k++)if(old[i-1+k/3][j-1+k%3]!=0)walls++;
				put(i,j,walls>=5?STONE:0);
			}
		}
	}
}

//從一格開始隨機挖路,走到底就退回來,最後再打掉幾面牆讓路可以繞
void add_maze(){
	for(int i=1;i<rows-1;i++){
		for(int j=1;j<cols-1;j++)map[i][j]=WALL;
	}
	vector<Cell> path;
	Cell start={1,1,0};
	path.push_back(start);
	map[1][1]=0;
	while(!path.empty()){
		Cell c=path.back();
		vector<int> ways;
		for(int d=0;d<4;d++){
			int y=c.y+move_y[d]*2;
			int x=c.x+move_x[d]*2;
			if(y>0 && y<rows-1 && x>0 && x<cols-1 && map[y][x]==WALL)ways.push_back(d);
		}
		if(ways.empty()){
			path.pop_back();
			continue;
		}
		int d=ways[rand()%ways.size()];
		map[c.y+move_y[d]][c.x+move_x[d]]=0;
		Cell next={c.y+move_y[d]*2,c.x+move_x[d]*2,0};
		map[next.y][next.x]=0;
		path.push_back(next);
	}
	for(int n=0;n<rows*cols/12;n++){
		int y=2+rand()%(rows-4);
		int x=2+rand()%(cols-4);
		if(y%2!=x%2)map[y][x]=0; //只打掉兩條路中間的牆
	}
}

//從一格空地出發走得到的地方要走幾步,走不到是-1。回傳有幾格
int walk[MAX][MAX];
int flood(int y,int x){
	vector<Cell> cells;
	Cell start={y,x,0};
	cells.push_back(start);
	memset(walk,-1,sizeof(walk));
	walk[y][x]=0;
	for(size_t i=0;i<cells.size();i++){
		for(int d=0;d<4;d++){
			Cell next={cells[i].y+move_y[d],cells[i].x+move_x[d],cells[i].distance+1};
			if(!inside(next.y,next.x) || walk[next.y][next.x]!=-1 || map[next.y][next.x]!=0)continue;
			walk[next.y][next.x]=next.distance;
			cells.push_back(next);
		}
	}
	return cells.size();
}

//所有空地是不是都連在一起
bool all_connected(){
	int empty=0;
	Cell first={0,0,0};
	for(int i=0;i<rows;i++){
		for(int j=0;j<cols;j++){
			if(map[i][j]!=0)continue;
			empty++;
			first.y=i;
			first.x=j;
		}
	}
	return empty>0 && flood(first.y,first.x)==empty;
}

//隨機找一格離出口夠遠的空地放東西,而且不能擋住路
bool place(int tile,int distance,int& y,int& x){
	for(int n=0;n<800;n++){
		y=1+rand()%(rows-2);
		x=1+rand()%(cols-2);
		if(map[y][x]!=0 || exit_distance(y,x)<distance)continue;
		map[y][x]=tile;
		if(all_connected())return true;
		map[y][x]=0;
	}
	return false;
}

//寶箱放在幾個位置之中離出口最遠的
bool place_chest(int c){
	int best=-1;
	for(int n=0;n<4;n++){
		int y,x;
		if(!place(CHEST,4,y,x))continue;
		map[y][x]=0;
		if(exit_distance(y,x)<=best)continue;
		best=exit_distance(y,x);
		chest_y[c]=y;
		chest_x[c]=x;
	}
	if(best==-1)return false;
	map[chest_y[c]][chest_x[c]]=CHEST;
	return true;
}

//第c個寶箱在哪一張地圖
int chest_map(int c){
	static int in[CHESTS];
	static bool ready=false;
	for(int i=0;i<CHESTS && !ready;i++)in[i]=find_map(chests[i].map);
	ready=true;
	return in[c];
}

//密室:3*3的牆中間放寶箱,其中一面是裂開的牆
bool place_secret(int c){
	for(int n=0;n<2000;n++){
		int y=3+rand()%(rows-6);
		int x=3+rand()%(cols-6);
		bool ok=exit_distance(y,x)>4;
		//前1500次找現成的空地,再找不到就把障礙物清掉
		for(int k=0;k<25;k++){
			int tile=map[y-2+k/5][x-2+k%5];
			if(n<1500?tile!=0:(tile==CHEST || tile==CRACK || (tile>=SHOP && tile<=SIGN && tile!=PILLAR && tile!=TOMB && tile!=LAVA && tile!=DUNE && tile!=CACTUS)))ok=false;
		}
		if(!ok)continue;
		for(int k=0;k<25;k++)map[y-2+k/5][x-2+k%5]=0;
		for(int k=0;k<9;k++)map[y-1+k/3][x-1+k%3]=WALL;
		int d=rand()%4;
		map[y+move_y[d]][x+move_x[d]]=CRACK;
		map[y][x]=CHEST;
		chest_y[c]=y;
		chest_x[c]=x;
		return true;
	}
	return false;
}

//這個人已經去了下一個地方,這裡只留下一封信
bool moved_on(int i){
	for(int n=i+1;n<PERSONS;n++){ //商人每一區都有,不會離開
		if(strcmp(persons[n].name,persons[i].name)==0 && persons[n].orbs>persons[i].orbs && persons[n].orbs!=AFTER && orbs()>=persons[n].orbs)return true;
	}
	return false;
}

//這個人現在在不在。寶珠夠了才會出現;去了下一個地方以後,信看過了就沒有了
bool person_here(int i){
	Person& p=persons[i];
	bool after=at_peace(maps[find_map(p.map)].region);
	if(p.orbs==AFTER?!after:orbs()<p.orbs || (met[i] && moved_on(i)))return false;
	for(int n=i+1;n<PERSONS;n++)if(strcmp(persons[n].name,p.name)==0 && persons[n].orbs==AFTER && after)return false;
	return true;
}

//掉在地圖m的是第幾本書,-1是沒有
int book_at(int m){
	for(int b=0;b<BOOKS;b++)if(strcmp(books[b].map,maps[m].name)==0)return b;
	return -1;
}

//掉在地圖m的是第幾顆記憶水晶,-1是沒有
int crystal_at(int m){
	for(int c=0;c<CRYSTALS;c++)if(strcmp(crystals[c].map,maps[m].name)==0)return c;
	return -1;
}

//小王睡在離出口最遠的地方,把周圍清成空地才打得起來
int den_y,den_x;
void add_den(){
	int best=-1;
	for(int n=0;n<60;n++){
		int y=5+rand()%(rows-10);
		int x=5+rand()%(cols-10);
		if(walk[y][x]==-1 || exit_distance(y,x)<=best)continue;
		best=exit_distance(y,x);
		den_y=y;
		den_x=x;
	}
	for(int i=-4;i<=4 && best!=-1;i++){
		for(int j=-4;j<=4;j++)if(i*i+j*j<=18)map[den_y+i][den_x+j]=0;
	}
}

//產生地形,有出口走不到或空地太少就回傳false。easy越大障礙物越少
bool add_terrain(int easy){
	Map_info& m=maps[cur_map];
	bool arena=is_arena(cur_map);
	//洞穴裡的王要有岩石可以躲,所以借用山路的障礙物
	Terrain& t=terrain[arena && m.type==CAVE?ROAD:m.type];
	for(int i=0;i<rows;i++){
		for(int j=0;j<cols;j++)map[i][j]=(i==0 || i==rows-1 || j==0 || j==cols-1)?t.border:0;
	}
	if(m.type==CAVE && !arena)add_cave();
	if(m.type==MAZE)add_maze();
	for(int k=0;k<3;k++){
		if(t.tile[k]==0)continue;
		int count=(t.count[k]*rows*cols+288)/289;
		if(arena)count=count/2+1; //王的房間空一點才好躲
		for(int i=easy;i<count;i++)add_patch(t.tile[k],t.size[k]);
	}
	if((rand()%100<t.river || has_thing(cur_map,'R')) && !arena)add_river();
	if(has_thing(cur_map,'L'))add_patch(POND,4);
	if(m.type==TOWN)add_houses();
	Cell start={rows/2,cols/2,0}; //試煉場沒有出口,從中間開始算
	map[start.y][start.x]=0;
	for(int d=0;d<4;d++){
		if(neighbor(cur_map,d)==-1)continue;
		start=exit_cell(d);
		for(int k=-1;k<2;k++)map[start.y+(d%2)*k][start.x+(1-d%2)*k]=0;
	}
	int size=flood(start.y,start.x);
	//走不到的小空地填滿
	for(int i=1;i<rows-1;i++){
		for(int j=1;j<cols-1;j++)if(map[i][j]==0 && walk[i][j]==-1)map[i][j]=t.border;
	}
	for(int d=0;d<4;d++){
		Cell c=exit_cell(d);
		if(neighbor(cur_map,d)!=-1 && walk[c.y][c.x]==-1)return false;
	}
	if(boss_at(cur_map)!=-1 && !arena)add_den();
	return size*100>=(rows-2)*(cols-2)*45;
}

//第m張地圖的d方向是不是王的門口,捷徑不算
bool boss_door(int m,int d){
	int n=neighbor(m,d);
	return n!=-1 && is_arena(n) && (way[m][d]=='-' || way[m][d]=='|');
}

//在離王的門口c最近的地方放傳送石。可以換掉一格牆,不然迷宮裡會放得很遠
bool place_stone(Cell c){
	for(int n=1;n<MAX;n++)for(int y=1;y<rows-1;y++)for(int x=1;x<cols-1;x++){
		int old=map[y][x],dy=abs(y-c.y),dx=abs(x-c.x);
		if((old!=0 && old!=terrain[maps[cur_map].type].border) || dy+dx>n+1 || min(dy,dx)<2)continue; //不能擋在門的前面
		map[y][x]=PORTAL;
		bool ok=all_connected();
		flood(c.y,c.x);
		int farthest=0; //傳送過來會站在傳送石的某一邊,每一邊都要離門口很近
		for(int k=0;k<4;k++)farthest=max(farthest,walk[y+move_y[k]][x+move_x[k]]);
		if(ok && farthest==n)return true;
		map[y][x]=old;
	}
	return false;
}

//======== 地圖上的擺設 ========
vector<int> props;     //這張地圖有哪幾個擺設
Cell spots[SCENERIES]; //只放一個的放在哪裡,左上角那一格。y是-1就是找不到地方放

bool is_alone(const Scenery& s){
	return s.every==ALONE || s.every==NORTH || s.every==EAST;
}

//(y,x)是空地嗎。站在上面的人、怪物和寶箱不算,擺設才不會跟著他們換位置
bool is_ground(int y,int x){
	const int tile=map[y][x];
	return tile>=PERSON_TILE || tile==METEOR || (!tiles[tile].solid && tile!=POND && tile!=LAVA && tile!=CLOUD);
}

//(y,x)這一格可以放擺設s嗎。牆要看得到正面
bool can_put(const Scenery& s,int y,int x){
	const int tile=map[y][x];
	if(s.tile==FLOOR)return is_ground(y,x);
	if(s.tile==ANY)return !is_ground(y,x) && tile!=POND && tile!=LAVA;
	return tile==s.tile && (tile!=WALL || (y<rows-1 && map[y+1][x]!=WALL && map[y+1][x]!=CRACK));
}

//只放一個的擺設i還在不在(y,x)。樹燒掉、岩石打碎了就不在了
bool covers(int i,int y,int x){
	const Scenery& s=sceneries[i];
	const Cell c=spots[i];
	if(c.y==-1 || y<c.y || y>=c.y+max(s.h,1) || x<c.x || x>=c.x+max(s.w,1))return false;
	for(int k=0;k<max(s.h,1)*max(s.w,1);k++)if(!can_put(s,c.y+k/max(s.w,1),c.x+k%max(s.w,1)))return false;
	return true;
}

//找出這張地圖的擺設放在哪裡。不用亂數,讀檔以後才會在一樣的地方
void set_scenery(){
	props.clear();
	for(int i=0;i<SCENERIES;i++){
		const Scenery& s=sceneries[i];
		if(strcmp(s.map,maps[cur_map].name)!=0)continue;
		if(s.tile==ON_TOP)continue; //跟著前一列的那一個畫
		if(strcmp(s.picture,"倒下的血肉王庭")==0 && (!beaten[boss_at(cur_map)] || world_saved()))continue; //打倒以後留在原地,到結局才變成灰
		props.push_back(i);
		spots[i].y=-1;
		if(!is_alone(s))continue;
		const int w=max(s.w,1),h=max(s.h,1);
		const bool stands=s.tile>FLOOR && s.tile!=POND; //前面最好有空地,才看得到整個
		double best=1e9;
		Cell found={-1,0,0};
		for(int y=0;y+h<=rows;y++)for(int x=0;x+w<=cols;x++){
			bool ok=true;
			for(int k=0;k<w*h && ok;k++){
				ok=can_put(s,y+k/w,x+k%w);
				for(size_t n=0;n+1<props.size() && ok;n++)ok=!is_alone(sceneries[props[n]]) || !covers(props[n],y+k/w,x+k%w);
			}
			const double dy=s.every==NORTH?y:y-(rows-h)/2.0,dx=s.every==EAST?x+w-cols:x-(cols-w)/2.0;
			double away=dy*dy+dx*dx;
			for(int k=0;k<w && stands;k++)if(y+h>=rows || !is_ground(y+h,x+k))away+=100;
			if(!ok || away>=best)continue;
			best=away;
			found.y=y;
			found.x=x;
		}
		spots[i]=found;
	}
}

bool at_border(int y,int x){
	return y==0 || x==0 || y==rows-1 || x==cols-1;
}

//擺設i在(y,x)這一格有沒有。每次都一樣,不會跳來跳去
bool has_prop(int i,int y,int x){
	const Scenery& s=sceneries[i];
	if(is_alone(s))return covers(i,y,x);
	if(!can_put(s,y,x) || (s.every<0 && at_border(y,x)))return false;
	if(s.every!=ROUND)return (y*73+x*151+y*x*29+i*31)%97%abs(s.every)==0;
	const int away=(int)(sqrt((y-rows/2)*(y-rows/2)+(x-cols/2)*(x-cols/2))+0.5);
	return away>3 && away<rows/2 && away%2==0;
}

//(y,x)的牆、樹、水......要換成哪一個擺設,-1是沒有
int prop_at(int y,int x){
	for(size_t n=0;n<props.size();n++){
		const int tile=sceneries[props[n]].tile;
		if(tile!=FLOOR && tile!=ANY && has_prop(props[n],y,x))return props[n];
	}
	return -1;
}

//產生目前這張地圖的地形和東西,已經打開的寶箱和用過的石碑不會再出現
void load_map(){
	unsigned luck=rand()*32768u+rand(); //地圖有自己的亂數,做完再換回戰鬥用的亂數
	srand(map_seed*1000+cur_map);
	Map_info& m=maps[cur_map];
	rows=m.rows;
	cols=m.cols;
	for(int n=0;;n++){
		if(!add_terrain(n/20))continue;
		bool ok=true;
		//先放密室,它需要最大的空地
		for(int c=0;c<CHESTS;c++){
			if(chest_map(c)==cur_map && chests[c].kind==2)ok=ok && place_secret(c);
		}
		for(int c=0;c<CHESTS;c++){
			if(chest_map(c)==cur_map && chests[c].kind!=2)ok=ok && place_chest(c);
		}
		const char* letters="SMBEFTI";
		int thing[7]={PORTAL,SHOP,SMITH,ELDER,FOUNTAIN,TABLET,SIGN};
		int door=-1;
		for(int d=0;d<4 && has_thing(cur_map,'S');d++)if(boss_door(cur_map,d))door=d;
		for(int i=0;i<7;i++){
			int y,x;
			if(has_thing(cur_map,letters[i]) && (thing[i]!=PORTAL || door==-1))ok=ok && place(thing[i],4,y,x);
		}
		for(int i=0;i<PERSONS;i++){
			int y,x;
			if(cur_map==find_map(persons[i].map) && person_here(i))ok=ok && place(PERSON_TILE+i,3,y,x);
		}
		for(int i=0;i<JOBS+FIST;i++){ //職業導師只會看到自己職業的那一位
			int y,x;
			if((i>=JOBS || i==job) && cur_map==find_map(monster_type[MENTORS+i].home))ok=ok && place(MENTOR_TILE+i,3,y,x);
		}
		int book_y,book_x;
		if(book_at(cur_map)!=-1)ok=ok && place(BOOK,3,book_y,book_x); //放在所有的人後面,前面的東西才不會換位置
		if(crystal_at(cur_map)!=-1)ok=ok && place(CRYSTAL,3,book_y,book_x);
		if(door!=-1)ok=ok && place_stone(exit_cell(door)); //最後才放,旁邊才不會被別的東西擋住
		if(ok && all_connected())break;
	}
	srand(luck);
	for(int c=0;c<CHESTS;c++){
		if(chest_map(c)==cur_map && opened[c])map[chest_y[c]][chest_x[c]]=0;
	}
	for(int i=0;i<rows;i++){
		for(int j=0;j<cols;j++){
			if((map[i][j]==TABLET && blessed[cur_map]) || (map[i][j]==BOOK && found_book[book_at(cur_map)]) || (map[i][j]==CRYSTAL && found_crystal[crystal_at(cur_map)]))map[i][j]=0;
		}
	}
	for(int d=0;d<4;d++){ //鎖著的捷徑,門寬3格
		Cell c=exit_cell(d);
		if(neighbor(cur_map,d)==-1 || !is_locked(cur_map,d))continue;
		for(int k=-1;k<2;k++)map[c.y+(d%2)*k][c.x+(1-d%2)*k]=DOOR;
	}
	memset(pool,0,sizeof(pool));
	for(int i=0;i<SHOTS;i++)shots[i].skill=-1;
	for(int i=0;i<BLASTS;i++)blasts[i].skill=-1;
	set_scenery();
}
