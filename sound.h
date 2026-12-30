//聲音:把music.h的樂譜和音效算成聲波,再交給Windows播放,不需要任何音檔
const int RATE=32000;    //一秒有幾個取樣點
const int CHANNELS=11;   //第0個聲道放音樂,其他輪流放音效
const int SINE_BITS=13;
const double PI=3.141592653589793; //不是每個編譯器都有M_PI
int sine[1<<SINE_BITS];   //一個波,正負32767

//winmm.dll在執行時才載入,編譯時就不用多加-lwinmm。沒有喇叭時sound_ready是false,遊戲照常進行
typedef UINT (WINAPI *Wave_open)(HWAVEOUT*,UINT,const WAVEFORMATEX*,DWORD_PTR,DWORD_PTR,DWORD);
typedef UINT (WINAPI *Wave_call)(HWAVEOUT,WAVEHDR*,UINT);
typedef UINT (WINAPI *Wave_reset)(HWAVEOUT);
Wave_call wave_write,wave_prepare,wave_unprepare;
Wave_reset wave_reset;
HWAVEOUT wave_out[CHANNELS];
//每個聲道正在播放的聲波(已經乘上音量),最後多的一個是歌曲前面的音效
WAVEHDR wave_head[CHANNELS+1];
vector<short> playing[CHANNELS+1];
bool sound_ready;
int music_volume=6,sound_volume=7; //0到10
int now_playing=-1;                //現在是哪一首歌,-1是沒有
DWORD music_start;                 //這首歌是什麼時候開始的,封面要跟著標題曲走
vector<short> music;               //現在這首歌,還沒乘上音量

//要算幾百萬個取樣點,這一段請編譯器最佳化,不然換歌會卡一下
#pragma GCC push_options
#pragma GCC optimize("O2")

//一條弦。撥下去的形狀在弦上一直繞圈,每繞一圈高音就少一點,聽起來才像真的豎琴
struct Wire{
	vector<float> shape;
	int at;
	float now,last,low,place,step,mix,bend; //bend是抖音
	void pluck(double hz,Voice& v){
		const int size=(int)(RATE/hz)+1;
		shape.assign(size,0);
		for(int n=1;n<=size/3 && n<=20;n++){ //第n個泛音,撥的位置決定哪些比較大聲
			const float strength=sin(PI*n*v.ratio)/n*exp(-n/v.bright)/32767;
			for(int i=0;i<size;i++)shape[i]+=strength*sine[(i*n%size)*(1<<SINE_BITS)/size];
		}
		const double loss=v.dull*pow(hz/440,0.7)*RATE/hz*RATE/hz/hz/316;
		mix=(sqrt(1+4*loss)-1)/(2*loss);
		step=hz*(size+(1-mix)/mix)/RATE; //濾波器會慢一點點,補回來才不會走音
		at=0;
		now=last=low=place=0;
		bend=1;
	}
	float next(){
		for(place+=step*bend;place>=1;place--){
			last=now;
			now=shape[at];
			low+=mix*(now-low);
			shape[at]=low;
			if(++at==(int)shape.size())at=0;
		}
		return last+(now-last)*place;
	}
};

//把泛音疊成一個波,吹的和拉的樂器用。太高的泛音不放,不然會變成雜音
const int CYCLE_SIZE=2048;
void make_cycle(int* cycle,const char* partials,double hz){
	double sum[CYCLE_SIZE]={0},power=0;
	for(int n=1;partials[n-1]!=0 && n*hz<RATE*0.45;n++){
		if(partials[n-1]=='0')continue;
		const double strength=pow(10,(partials[n-1]-'9')*0.15);
		power+=strength*strength;
		for(int i=0;i<CYCLE_SIZE;i++)sum[i]+=strength*sine[((i*n<<SINE_BITS)/CYCLE_SIZE+n*n*300)%(1<<SINE_BITS)];
	}
	for(int i=0;i<CYCLE_SIZE;i++)cycle[i]=(int)(sum[i]/sqrt(power+1e-9));
}

//一首歌裡同樣的音會重複很多次,算過的聲波先留著,下次直接用
struct Kept{
	Voice* voice;
	double length,from,to;
	vector<int> wave;
};
const int KEEP=300;
Kept kept[KEEP];
int kept_count;
void forget_notes(){ //把記憶體還回去
	for(int i=0;i<KEEP;i++)vector<int>().swap(kept[i].wave);
	kept_count=0;
}

//算出一個音的聲波,左右聲道輪流放
void make_note(vector<int>& wave,double length,double from,double to,Voice& v){
	static unsigned noise=1;
	const int shift=32-SINE_BITS;
	const double circle=4294967296.0; //32位元的整數繞一圈剛好是一個波
	const int STEP=32;                //音量和音高每32個取樣點算一次,中間用直線連起來
	int hold=max(1,(int)(length*RATE));
	int total=hold+(int)(v.release*RATE);
	total=(total+STEP-1)/STEP*STEP;
	wave.assign(total*2,0);
	int* out=&wave[0];
	double fade=exp(-v.decay*STEP/RATE);
	double dim=exp(-v.dull*STEP/RATE);
	double slide=pow(2,(to-from)/12*STEP/hold);
	int times=v.wide>0?2:1; //左右一樣就算一次,不一樣才分開算
	for(int side=0;side<times;side++){
		double loud=v.volume*4096;
		double bright=v.bright*circle/(2*PI)/32767;
		double hz=440*pow(2,(from-69)/12)*(side==0?1-v.wide:1+v.wide);
		unsigned a=0,b=0;
		int level=0;
		float low=0,band=0,middle=0,before=0;
		const float gain=2*RATE/hz;
		Wire wire,fifth;
		int soft[CYCLE_SIZE],full[CYCLE_SIZE],rich=0;
		float air=0;
		if(v.kind==CYCLE){
			make_cycle(soft,partials[(int)v.ratio][0],hz);
			make_cycle(full,partials[(int)v.ratio][1],hz);
		}
		else if(v.kind>=PLUCK)wire.pluck(hz,v);
		if(v.kind==POWER)fifth.pluck(hz*1.5,v);
		int at=side;
		for(int i=0;i<total;i+=STEP){
			double time=(i+STEP)/(double)RATE;
			double open=min(1.0,time/(v.attack+0.0001)); //剛開始慢慢變大聲、變亮
			double close=i+STEP<=hold?1:max(0.0,1-(i+STEP-hold)/(v.release*RATE+1));
			loud*=fade;
			bright*=dim;
			if(i<hold)hz*=slide;
			int add=((int)(loud*open*close)-level)/STEP;
			unsigned step=0,step2=0,push=0;
			float cut=min(0.9,2*PI*hz/RATE);
			const double bend=1+v.vibrato*min(1.0,time*3)*sine[(unsigned)(long long)(5.5*time*circle)>>shift]/32767;
			wire.bend=bend;
			if(v.kind==TONE){
				double now=hz*bend;
				step=(unsigned)(now*circle/RATE);
				step2=(unsigned)(now*v.ratio*circle/RATE);
				push=(unsigned)(bright*open);
			}
			if(v.kind==CYCLE){
				step=(unsigned)(hz*bend*circle/RATE);
				rich=(int)(256*min(1.0,open*v.bright*min(1.0,500/hz)*(1+40*(bend-1)))); //高音比較柔,抖音的時候亮度也跟著變
				air=8*v.dull*(1+4*max(0.0,1-time*16)); //剛開始的氣音比較大聲
			}
			for(int j=0;j<STEP;j++){
				int x;
				level+=add;
				if(v.kind==TONE){ //用一個波(b)去推另一個波(a)
					a+=step;
					b+=step2;
					x=sine[(a+push*sine[b>>shift])>>shift]*(level>>4)>>8;
				}
				else if(v.kind==PLUCK)x=(int)(wire.next()*level*8);
				else if(v.kind==DRIVE || v.kind==POWER){ //電吉他聽的是弦動得多快。放大到破掉,上面和下面破得不一樣,再像音箱一樣蓋掉太尖的部分
					const float pull=wire.next()+(v.kind==POWER?fifth.next():0);
					float y=(pull-before)*gain;
					before=pull;
					y/=1+(y>0?y:-3*y);
					middle+=0.004f*(y-middle);
					low+=0.5f*(y-middle-low);
					band+=0.5f*(low-band);
					x=(int)(band*level*8);
				}
				else{ //雜音,用濾波器留下需要的部分
					noise=noise*1103515245+12345;
					float high=(int)noise/2147483648.0f-low-0.8f*band;
					band+=cut*high;
					low+=cut*band;
					if(v.kind==CYCLE){
						a+=step;
						const int i=a/(1u<<21);
						x=((soft[i]*(256-rich)+full[i]*rich)/256*(level>>4)>>8)+(int)(band*level*air);
					}
					else x=(int)((v.kind==RUMBLE?low:v.kind==WIND?band:high)*level*8);
				}
				out[at]=x;
				if(times==1)out[at+1]=x;
				at+=2;
			}
		}
	}
}

//把一個音加進mix。超過結尾會繞回開頭,音樂重播時才接得起來
void add_note(vector<int>& mix,double start,double length,double from,double to,Voice& v,double volume,double pan){
	int k=0;
	while(k<kept_count && !(kept[k].voice==&v && kept[k].length==length && kept[k].from==from && kept[k].to==to))k++;
	vector<int>& wave=kept[k%KEEP].wave;
	if(k==kept_count){
		if(k==KEEP)k=kept_count=0;
		kept[k].voice=&v;
		kept[k].length=length;
		kept[k].from=from;
		kept[k].to=to;
		make_note(wave,length,from,to,v);
		if(wave.size()<(size_t)RATE*4)kept_count++; //超過兩秒的音很少重複,不用留
	}
	const int left=(int)(256*volume*(1-pan)),right=(int)(256*volume*(1+pan));
	const int size=mix.size(),count=wave.size();
	int* out=&mix[0];
	const int* in=&wave[0];
	int at=(int)(start*RATE)*2%size;
	for(int i=0;i<count;i+=2){
		out[at]+=in[i]*left/256;
		out[at+1]+=in[i+1]*right/256;
		at+=2;
		if(at>=size)at-=size;
	}
}

//左右來回的回音,也是頭尾相接。back是每百分之一秒要往回找多遠,變快的段落才對得上拍子
void add_echo(vector<int>& mix,const vector<int>& back,int percent){
	const int size=mix.size(),step=RATE/100*2;
	vector<int> memory(size,0);
	int* out=&mix[0];
	int* echo=&memory[0];
	for(int turn=0;turn<2;turn++){ //算兩圈,開頭才聽得到結尾的回音
		for(int i=0;i<size;i++){
			int from=(i^1)-back[i/step],next=(i^1)-back[i/step+1];
			if(from<0)from+=size;
			if(next<0)next+=size;
			int heard=out[from]+echo[from];
			if(next!=from)heard+=(int)((double)(out[next]+echo[next]-heard)*(i%step)/step); //慢慢換過去才不會有雜音
			echo[i]=heard/100*percent;
		}
	}
	for(int i=0;i<size;i++)out[i]+=echo[i];
}

//換成16位元的整數,太大聲的地方慢慢壓平才不會破音。volume大於0就先調成固定的平均音量
vector<short> to_wave(vector<int>& mix,double volume){
	const int size=mix.size();
	vector<short> wave(size);
	int* from=&mix[0];
	short* to=&wave[0];
	float gain=1/32768.0;
	if(volume>0){
		double sum=0;
		for(int i=0;i<size;i++)sum+=(double)from[i]*from[i];
		gain=volume/sqrt(sum/size+1);
	}
	for(int i=0;i<size;i++){
		float x=from[i]*gain;
		if(x>1.5f)x=1.5f;
		if(x<-1.5f)x=-1.5f;
		to[i]=(short)(32000*(x-x*x*x*4/27));
	}
	return wave;
}

//複製聲波並乘上音量
void copy_wave(vector<short>& to,const vector<short>& from,int volume){
	to.resize(from.size());
	const int size=from.size();
	short* a=&to[0];
	const short* b=&from[0];
	for(int i=0;i<size;i++)a[i]=b[i]*volume/10;
}
#pragma GCC pop_options

//======== 看譜 ========
//時間的單位是小節
struct Note{
	double start,length;
	string name;
};

//把一小節拆成一個一個記號。大寫開頭的是和弦,用空格隔開;其他的是一個字,前面可以有#或b,後面可以有'(高八度)或,(低八度)
vector<string> split_bar(string bar){
	vector<string> marks;
	for(size_t i=0;i<bar.size();i++){
		if(bar[i]==' ')continue;
		size_t end=i;
		if(isupper(bar[i])){
			while(end+1<bar.size() && bar[end+1]!=' ')end++;
		}
		else{
			while(end+1<bar.size() && (bar[end]=='#' || bar[end]=='b'))end++;
			while(end+1<bar.size() && (bar[end+1]=='\'' || bar[end+1]==','))end++;
		}
		marks.push_back(bar.substr(i,end-i+1));
		i=end;
	}
	return marks;
}

//小節用|隔開,裡面有幾個記號就平分成幾份。-是延長前一個音,0是休息
vector<Note> read_score(string text){
	vector<Note> notes;
	istringstream lines(text);
	string bar;
	for(int n=0;getline(lines,bar,'|');n++){
		vector<string> marks=split_bar(bar);
		for(size_t i=0;i<marks.size();i++){
			Note a={n+i/(double)marks.size(),1.0/marks.size(),marks[i]};
			if(a.name!="-")notes.push_back(a);
			else if(!notes.empty())notes.back().length+=a.length;
		}
	}
	return notes;
}

//簡譜的1到7比1高幾個半音
int mark_pitch(string mark){
	const int scale[8]={0,0,2,4,5,7,9,11};
	int pitch=0;
	for(size_t i=0;i<mark.size();i++){
		char c=mark[i];
		pitch+=c=='#'?1:c=='b'?-1:c=='\''?12:c==','?-12:c>='1' && c<='7'?scale[c-'0']:0;
	}
	return pitch;
}

//和弦由低到高的音,從lowest以上開始排。bass是true時從根音開始,只要三個音。寫成Bb/Am的時候,低音是後面那個
vector<int> chord_notes(string name,int key,int lowest,bool bass){
	const size_t slash=name.find('/');
	if(slash!=string::npos)name=bass?name.substr(slash+1):name.substr(0,slash);
	const int letters[7]={9,11,0,2,4,5,7}; //A到G
	size_t i=1;
	int root=key+letters[name[0]-'A'];
	if(name[i]=='#' || name[i]=='b')root+=name[i++]=='#'?1:-1;
	string kind=name.substr(i);
	const char* shape="";
	for(int n=0;n<CHORDS;n++)if(kind==chord_shape[n].name)shape=chord_shape[n].notes;
	bool has[12]={0};
	for(int n=0;shape[n]!=0 && (!bass || n<3);n++)has[(root+(shape[n]>='a'?shape[n]-'a'+10:shape[n]-'0'))%12]=true;
	if(bass)while((lowest-root)%12!=0)lowest++;
	vector<int> notes;
	for(int pitch=lowest;pitch<lowest+12;pitch++)if(has[pitch%12])notes.push_back(pitch);
	return notes;
}

int count_bars(string text){
	return count(text.begin(),text.end(),'|')+1;
}

//這一段從頭到第x小節要多久,原本的一小節算1。速度會從speed[0]倍慢慢變成speed[1]倍
double bar_time(Music_part& p,double x){
	if(p.speed[0]==0)return x;
	const double change=(p.speed[1]-p.speed[0])/count_bars(p.chords);
	return change==0?x/p.speed[0]:log(1+change*x/p.speed[0])/change;
}
//開始以後過了time,現在是幾倍速度
double speed_at(Music_part& p,double time){
	return p.speed[0]==0?1:p.speed[0]*exp((p.speed[1]-p.speed[0])/count_bars(p.chords)*time);
}

//把一個音效加進mix,雜音和鼓以外的聲音移高shift個半音
void add_effect(vector<int>& mix,double start,string name,double volume,int shift){
	for(int i=0;i<BLIPS;i++){
		Blip& b=blips[i];
		if(name!=b.name)continue;
		int up=voices[b.voice].kind==TONE && b.voice!=THUMP?shift:0;
		add_note(mix,start+b.start,b.length,b.from+up,b.to+up,voices[b.voice],b.volume*volume,0);
	}
}

//把一首歌算成聲波
vector<short> make_song(int n){
	Song& s=songs[n];
	double bar=s.beats*60.0/s.tempo; //一小節幾秒
	double bars=0;
	vector<int> back; //回音
	for(int i=0;i<PARTS_OF_MUSIC;i++){
		Music_part& p=parts_of_music[i];
		if(p.song!=n)continue;
		const double end=bars+bar_time(p,count_bars(p.chords));
		while(back.size()<end*bar*100)back.push_back((int)(s.echo*60.0/s.tempo/speed_at(p,back.size()/(bar*100)-bars)*RATE)*2);
		bars=end;
	}
	back.resize(back.size()+2,back.back());
	vector<int> mix((int)(bars*bar*RATE)*2,0);
	const double loud[TRACKS]={1,0.42,0.33,0.3,0.8,0.5};   //主旋律 副旋律 分解和弦 襯底 低音 短句
	const double side[TRACKS]={0,0.35,-0.35,0.1,0,-0.15};  //負的偏左邊
	for(int drum=0;drum<2;drum++){ //鼓不加回音,最後才放進去
		if(drum)add_echo(mix,back,30);
		double from=0; //這一段從第幾小節開始
		for(int i=0;i<PARTS_OF_MUSIC;i++){
			Music_part& p=parts_of_music[i];
			if(p.song!=n)continue;
			int length=count_bars(p.chords);
			vector<Note> chords=read_score(p.chords);
			for(int t=drum?TRACKS+1:0;t<(drum?TRACKS+2:TRACKS+1);t++){ //旋律後面的兩條是場景的聲音和鼓
				const char* text=t<TRACKS?p.score[t]:t==TRACKS?p.scene:p.drums;
				string score=text==NULL?"":text;
				if(score=="")continue;
				vector<Note> notes=read_score(score);
				int repeat=count_bars(score); //比較短的就一直重複
				for(int again=0;again<length;again+=repeat){
					for(size_t k=0;k<notes.size();k++){
						Note a=notes[k];
						a.start+=again;
						if(a.name=="0" || a.start>=length)continue;
						double at=(from+bar_time(p,a.start))*bar;
						double beat=a.start*s.beats;
						double volume=beat-floor(beat+0.001)<0.01?1:0.85; //拍子上的音大聲一點
						if(t!=TRACKS)volume*=pow(10,-(p.soft[0]+(p.soft[1]-p.soft[0])*a.start/length)/20);
						if(t>=TRACKS){
							add_effect(mix,at,a.name,volume*1.4,0);
							continue;
						}
						Voice& v=voices[t<2 && p.lead[t]!=0?p.lead[t]:s.voice[t]];
						double time=a.length*bar*0.95/(floor(speed_at(p,bar_time(p,a.start))*20+0.5)/20); //速度只分很多小格,一樣長的音才不用重算
						if(t<2){
							int pitch=s.key+mark_pitch(a.name);
							add_note(mix,at,time,pitch,pitch,v,volume*loud[t],side[t]);
							for(int h=0;h<2 && t==0;h++)if(p.help[h][0]!=0)add_note(mix,at,time,pitch+p.help[h][1],pitch+p.help[h][1],voices[p.help[h][0]],volume*0.5,h==0?0.2:-0.2);
							continue;
						}
						size_t c=0;
						while(c+1<chords.size() && chords[c+1].start<=a.start+0.001)c++;
						vector<int> tones=chord_notes(chords[c].name,s.key,t<BASS_TRACK?55:t==BASS_TRACK?36:48,t>=BASS_TRACK);
						for(size_t j=0;j<tones.size();j++){
							int number=a.name[0]-'1'; //第幾個音,x是整個和弦一起
							if(a.name!="x" && number%tones.size()!=j)continue;
							int pitch=tones[j]+(a.name=="x"?0:number/tones.size()*12);
							add_note(mix,at,time,pitch,pitch,v,volume*loud[t]*(a.name=="x"?0.6:1),side[t]);
						}
					}
				}
			}
			from+=bar_time(p,length);
		}
	}
	forget_notes();
	return to_wave(mix,s.volume*0.16);
}

//把一個音效算成聲波,跟現在的歌用同一個調才不會打架
vector<short> make_effect(string name){
	double length=0;
	for(int i=0;i<BLIPS;i++)if(name==blips[i].name)length=max(length,blips[i].start+blips[i].length+voices[blips[i].voice].release);
	vector<int> mix((int)((length+0.02)*RATE)*2,0);
	add_effect(mix,0,name,1,now_playing==-1?0:(songs[now_playing].key-42)%12-6);
	forget_notes();
	return to_wave(mix,0);
}

//======== 播放 ========
void fill_sine(){
	for(int i=0;i<1<<SINE_BITS;i++)sine[i]=(int)(32767*sin(2*PI*i/(1<<SINE_BITS)));
}

//結束的時候要先停掉聲音,不然Windows會讀到已經還回去的聲波,偶爾會當掉
void stop_sound(){
	for(int c=0;c<CHANNELS && sound_ready;c++)wave_reset(wave_out[c]);
}

void setup_sound(){
	atexit(stop_sound);
	fill_sine();
	HMODULE dll=LoadLibraryA("winmm.dll");
	if(dll==NULL)return;
	Wave_open wave_open=(Wave_open)GetProcAddress(dll,"waveOutOpen");
	wave_write=(Wave_call)GetProcAddress(dll,"waveOutWrite");
	wave_prepare=(Wave_call)GetProcAddress(dll,"waveOutPrepareHeader");
	wave_unprepare=(Wave_call)GetProcAddress(dll,"waveOutUnprepareHeader");
	wave_reset=(Wave_reset)GetProcAddress(dll,"waveOutReset");
	WAVEFORMATEX format={WAVE_FORMAT_PCM,2,RATE,RATE*4,4,16,0};
	sound_ready=true;
	for(int c=0;c<CHANNELS;c++)if(wave_open(&wave_out[c],WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=0)sound_ready=false;
}

//把聲波排進聲道c,用第n個wave_head。loop是一直重複
void send_wave(int c,int n,const vector<short>& wave,int volume,bool loop){
	copy_wave(playing[n],wave,volume);
	WAVEHDR& head=wave_head[n];
	memset(&head,0,sizeof(head));
	head.lpData=(char*)&playing[n][0];
	head.dwBufferLength=wave.size()*sizeof(short);
	wave_prepare(wave_out[c],&head,sizeof(head));
	if(loop){
		head.dwFlags|=WHDR_BEGINLOOP|WHDR_ENDLOOP;
		head.dwLoops=INFINITE;
	}
	wave_write(wave_out[c],&head,sizeof(head));
}

//放一個音效。同一瞬間重複的只放一次,例如一次打中三隻怪物
void play_sound(string name){
	static int c=0;
	static DWORD last_time[BLIPS]; //每個音效上一次是什麼時候
	int id=0;
	while(id<BLIPS-1 && name!=blips[id].name)id++;
	if(!sound_ready || GetTickCount()-last_time[id]<50)return;
	last_time[id]=GetTickCount();
	c=c%(CHANNELS-1)+1;
	wave_reset(wave_out[c]);
	wave_unprepare(wave_out[c],&wave_head[c],sizeof(WAVEHDR));
	send_wave(c,c,make_effect(name),sound_volume,false);
}

//換成第n首歌,-1是停止。first是歌曲前面的音效,放完才接到歌
void play_music(int n,string first=""){
	if(!sound_ready)return;
	if(n==now_playing){
		if(first!="")play_sound(first);
		return;
	}
	now_playing=n;
	wave_reset(wave_out[0]);
	wave_unprepare(wave_out[0],&wave_head[0],sizeof(WAVEHDR));
	wave_unprepare(wave_out[0],&wave_head[CHANNELS],sizeof(WAVEHDR));
	if(n==-1)return;
	if(first!="")send_wave(0,CHANNELS,make_effect(first),sound_volume,false);
	music=make_song(n);
	send_wave(0,0,music,music_volume,true);
	music_start=GetTickCount();
}

//音樂會直接改正在播放的聲波,不用從頭開始
void change_volume(int& volume,int add){
	volume=min(max(volume+add,0),10);
	if(now_playing!=-1)copy_wave(playing[0],music,music_volume);
}

//不能做的事:發出聲音,原因留給畫面顯示
string wrong(string text){
	play_sound("不行");
	return text;
}
