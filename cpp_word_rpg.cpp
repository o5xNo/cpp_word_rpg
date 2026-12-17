#include <iostream>
#include <cstdlib>
#include <conio.h>
using namespace std;

int map[12][12]={
	{1,1,1,1,1,1,1,1,1,1,1,1},
	{1,0,0,0,0,0,0,0,0,0,0,1},
	{1,0,0,0,0,0,0,0,0,0,0,1},
	{1,0,0,0,0,0,0,0,0,0,0,1},
	{1,0,0,0,0,0,0,0,0,0,0,1},
	{1,0,0,0,0,0,0,0,0,0,0,1},
	{1,0,0,0,0,0,0,0,0,0,0,1},
	{1,0,0,0,0,0,0,0,0,0,0,1},
	{1,0,0,0,0,0,0,0,0,0,0,1},
	{1,0,0,0,0,0,0,0,0,0,0,1},
	{1,2,0,0,0,0,0,0,0,0,0,1},
	{1,1,1,1,1,1,1,1,1,1,1,1},
};


void drew_map(int u_direction){
	system("cls");
	for(int i=0;i<=11;i++){
		cout<<endl;
		for(int j=0;j<=11;j++){
			if(map[i][j]==1)cout<<"Àð";
			else if(map[i][j]==0)cout<<"  ";
			else if(map[i][j]==2){
				if(u_direction==0)cout<<"¤W";
				else if(u_direction==1)cout<<"¥k";
				else if(u_direction==2)cout<<"¤U";
				else if(u_direction==3)cout<<"¥ª";
			}
			
		}
	}

}

int main(){
	drew_map(0);
	int px=1;
	int py=10;
	
    while (1) {
        int key = _getch();

        char ch = tolower(key);
        if (ch=='w' & py>1 & map[py-1][px]!=1){
        	map[py][px]=0;
        	py--;
        	map[py][px]=2;
        	drew_map(0);
		}
        else if (ch=='s' & py<11 & map[py+1][px]!=1){
        	map[py][px]=0;
        	py++;
        	map[py][px]=2;
        	drew_map(2);
		}
        else if (ch=='a' & px>1 & map[py][px-1]!=1){
        	map[py][px]=0;
        	px--;
        	map[py][px]=2;
        	drew_map(3);
		}
        else if (ch=='d' & px<11 & map[py][px+1]!=1){
        	map[py][px]=0;
        	px++;
        	map[py][px]=2;
        	drew_map(1);
		}
    } 
} 
