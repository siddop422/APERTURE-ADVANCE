#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

#define W 120
#define H 80
#define HAND_MAX 8
#define DECK_SIZE 52
#define JOKER_MAX 5
#define KA 0x0001
#define KB 0x0002
#define KSEL 0x0004
#define KSTART 0x0008
#define KRIGHT 0x0010
#define KLEFT 0x0020
#define KUP 0x0040
#define KDOWN 0x0080
#define KR 0x0100
#define KL 0x0200

#define REG_DISPCNT (*(volatile u16*)0x04000000)
#define REG_VCOUNT (*(volatile u16*)0x04000006)
#define REG_KEYINPUT (*(volatile u16*)0x04000130)
#define REG_SOUNDCNT_L (*(volatile u16*)0x04000080)
#define REG_SOUNDCNT_X (*(volatile u16*)0x04000084)
#define REG_SOUND1CNT_L (*(volatile u16*)0x04000060)
#define REG_SOUND1CNT_H (*(volatile u16*)0x04000062)
#define REG_SOUND1CNT_X (*(volatile u16*)0x04000064)
#define VRAM ((volatile u8*)0x06000000)
#define PAL ((volatile u16*)0x05000000)

enum { ST_TITLE, ST_HELP, ST_HAND, ST_SCORE, ST_SHOP, ST_PAUSE, ST_SETTINGS, ST_WIN, ST_LOSE };
enum { HIGH_CARD, ONE_PAIR, TWO_PAIR, THREE_KIND, STRAIGHT, FLUSH, FULL_HOUSE, FOUR_KIND, STRAIGHT_FLUSH, ROYAL_FLUSH, HAND_TYPES };

typedef struct { u8 rank, suit, selected, age; } Card;

static u8 pixels[W*H];
static Card deck[DECK_SIZE], hand[HAND_MAX], discardPile[DECK_SIZE], scoreCards[5];
static int deckPos, handCount, discardCount, scoreCardCount, focusCard;
static u8 jokerIds[JOKER_MAX], jokerCount;
static int shopOffers[3];
static u8 shopFocus, settingsReturnState;
static u8 handLevel[HAND_TYPES];
static u8 state, ante, blind, pauseFocus, settingsFocus, titleFocus;
static u8 handsLeft, discardsLeft, soundOn=1, animationsOn=1, highContrast=0, sortOn=1;
static u8 bossType;
static u16 oldKeys;
static u32 ticks, rngState=0xBADC0FFEUL;
static u32 roundScore, targetScore, lastScore, scoreShown, scoreChips;
static u32 money=4, lastMult;
static u16 scoreTimer;
static int lastHandType=HIGH_CARD;
static int runBestScore;
static char statusLine[32]="SELECT CARDS";

static const u8 FONT[48][5]={
{7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
{7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7},
{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},{7,4,6,4,4},
{3,4,5,5,3},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,2},{5,5,6,5,5},
{4,4,4,4,7},{5,7,7,5,5},{5,7,7,7,5},{2,5,5,5,2},{6,5,6,4,4},
{2,5,5,7,3},{6,5,6,5,5},{3,4,2,1,6},{7,2,2,2,2},{5,5,5,5,7},
{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},{7,1,2,4,7},
{0,0,7,0,0},{0,2,0,2,0},{0,0,0,0,2},{2,2,2,0,2},{1,1,2,4,4},
{6,1,2,0,2},{7,0,7,0,7},{0,0,0,0,0},{7,0,0,0,7},{2,5,7,4,7},
{0,2,7,2,0},{0,0,0,0,0},{7,5,7,5,7}
};

static const u16 JOKER_SPRITES[12][12]={
{0x0180,0x03C0,0x07E0,0x0FF0,0x1FF8,0x3FFC,0x3FFC,0x1FF8,0x0FF0,0x0660,0x0660,0x0000},
{0x0000,0x0180,0x0180,0x3FFC,0x1FF8,0x0FF0,0x07E0,0x0FF0,0x1FF8,0x3FFC,0x0180,0x0180},
{0x0000,0x0FF0,0x1818,0x300C,0x6006,0x7FFE,0x6006,0x300C,0x1818,0x0FF0,0x0180,0x03C0},
{0x0180,0x03C0,0x07E0,0x0FF0,0x1FF8,0x3FFC,0x0180,0x0180,0x0180,0x0180,0x03C0,0x07E0},
{0x0000,0x0660,0x0FF0,0x1FF8,0x3FFC,0x399C,0x399C,0x3FFC,0x1FF8,0x0FF0,0x0660,0x0000},
{0x0180,0x03C0,0x07E0,0x0FF0,0x1FF8,0x3FFC,0x3FFC,0x3FFC,0x1FF8,0x0FF0,0x0660,0x0C30},
{0x0000,0x07E0,0x1FF8,0x3FFC,0x7FFE,0x7FFE,0x7FFE,0x3FFC,0x1FF8,0x07E0,0x0180,0x0000},
{0x0000,0x0180,0x03C0,0x07E0,0x0FF0,0x1FF8,0x3FFC,0x1FF8,0x0FF0,0x0660,0x0FF0,0x0000},
{0x0000,0x1FF8,0x300C,0x6006,0x6006,0x6006,0x6006,0x6006,0x300C,0x1FF8,0x0180,0x03C0},
{0x0000,0x3FFC,0x2004,0x2FF4,0x2804,0x2FF4,0x2004,0x2FF4,0x2004,0x3FFC,0x0180,0x0180},
{0x0000,0x0180,0x03C0,0x07E0,0x0FF0,0x1FF8,0x3FFC,0x7FFE,0x1FF8,0x0FF0,0x0660,0x0000},
{0x0000,0x3FFC,0x2004,0x2004,0x3FFC,0x0180,0x0180,0x3FFC,0x2004,0x2004,0x3FFC,0x0000}
};

static const u8 FACE_ART[3][10]={
{0x18,0x3C,0x7E,0x5A,0x7E,0x3C,0x3C,0x66,0xFF,0x81},
{0x3C,0x7E,0xDB,0xFF,0xFF,0x7E,0x3C,0x66,0xFF,0x81},
{0x7E,0xFF,0xDB,0xFF,0x7E,0x3C,0x7E,0x66,0xFF,0x81}
};

static const char* HAND_NAMES[HAND_TYPES]={
"HIGH CARD","PAIR","TWO PAIR","THREE KIND","STRAIGHT","FLUSH","FULL HOUSE","FOUR KIND","STRAIGHT FLUSH","ROYAL FLUSH"
};
static const u8 BASE_CHIPS[HAND_TYPES]={5,10,20,30,30,35,40,60,100,100};
static const u8 BASE_MULT[HAND_TYPES]={1,2,2,3,4,4,4,7,8,10};

static const char* JOKER_NAMES[12]={
"RED SEAL","LUCK STAR","PAIR ENG","STRAIGHT",
"HEARTBEAT","EXTRA HAND","CASHBACK","HEART KING",
"HEAVY DECK","MIRROR","WILD CHIP","CROWN"
};
static const char* JOKER_DESC[12]={
"+4 MULT EVERY HAND","+30 CHIPS EVERY HAND","+8 MULT ON PAIRS","+4 MULT ON STRAIGHTS",
"+2 MULT PER HEART","+1 HAND EACH BLIND","+1 CASH ON BLIND WIN","+10 MULT IF HEARTS",
"+10 CHIPS PER CARD","X1.5 MULT EACH HAND","+1 DISCARD EACH BLIND","+50 CHIPS AND +2 MULT"
};
static const u8 JOKER_COST[12]={5,5,6,6,6,8,5,7,6,8,6,9};
static const u32 TARGETS[3][3]={{300,450,650},{650,950,1400},{1400,2000,2800}};

void *memset(void *dest,int value,unsigned int n){volatile u8* b=(volatile u8*)dest;unsigned int i;for(i=0;i<n;i++)b[i]=(u8)value;return dest;}
void *memcpy(void *dest,const void *src,unsigned int n){volatile u8* d=(volatile u8*)dest;const volatile u8* s=(const volatile u8*)src;unsigned int i;for(i=0;i<n;i++)d[i]=s[i];return dest;}
static void memzero(void* p,u32 n){volatile u8* b=(volatile u8*)p;u32 i;for(i=0;i<n;i++)b[i]=0;}
static u32 min32(u32 a,u32 b){return a<b?a:b;}
static u32 rnd(void){rngState=rngState*1664525UL+1013904223UL;return rngState;}
static int rand_range(int n){return n>0?(int)(rnd()%(u32)n):0;}

static void palette_init(void){
    int i;for(i=0;i<256;i++)PAL[i]=0;
    PAL[0]=0x0000;PAL[1]=0x0842;PAL[2]=0x10A4;PAL[3]=0x18E7;
    PAL[4]=0x294A;PAL[5]=0x4210;PAL[6]=0x5AD6;PAL[7]=0x7FFF;
    PAL[8]=0x001F;PAL[9]=0x03FF;PAL[10]=0x7FE0;PAL[11]=0x7FFF;
    PAL[12]=0x03E0;PAL[13]=0x2D6B;PAL[14]=0x56B5;PAL[15]=0x2108;
    PAL[16]=0x14A5;PAL[17]=0x294A;PAL[18]=0x3DEF;PAL[19]=0x6318;
    PAL[20]=0x7D00;PAL[21]=0x4010;PAL[22]=0x7C1F;PAL[23]=0x021F;
    PAL[24]=0x03E8;PAL[25]=0x5A80;PAL[26]=0x2D00;PAL[27]=0x421F;
    PAL[28]=0x0010;PAL[29]=0x2C00;PAL[30]=0x03A0;PAL[31]=0x6B5A;
    if(highContrast){PAL[2]=0x0000;PAL[3]=0x318C;PAL[4]=0x6318;PAL[5]=0x7FFF;PAL[6]=0x7FFF;}
}
static void sound_init(void){REG_SOUNDCNT_X=0x0080;REG_SOUNDCNT_L=0x1177;}
static void tone(int hz,int frames){
    u16 p;volatile int i;
    if(!soundOn)return;
    if(hz<80)hz=80;
    if(hz>1800)hz=1800;
    p=(u16)(2048-(131072/hz));
    REG_SOUND1CNT_L=0x00F0;REG_SOUND1CNT_H=0xF080;REG_SOUND1CNT_X=(u16)(0x8000|p);
    for(i=0;i<frames*220;i++){}
    REG_SOUND1CNT_X=0;
}
static u16 keys_now(void){return (u16)(~REG_KEYINPUT)&0x03FF;}
static u16 pressed(u16 k){return (u16)(k&~oldKeys);}

static void put(int x,int y,u8 c){if((unsigned)x<W&&(unsigned)y<H)pixels[y*W+x]=c;}
static void fill(u8 c){int i;for(i=0;i<W*H;i++)pixels[i]=c;}
static void rect(int x,int y,int w,int h,u8 c){int xx,yy;for(yy=y;yy<y+h;yy++)for(xx=x;xx<x+w;xx++)put(xx,yy,c);}
static void outline(int x,int y,int w,int h,u8 c){rect(x,y,w,1,c);rect(x,y+h-1,w,1,c);rect(x,y,1,h,c);rect(x+w-1,y,1,h,c);}
static const u8* glyph(char c){
    static const u8 blank[5]={0,0,0,0,0};int n=-1;
    if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
    if(c>='0'&&c<='9')return FONT[c-'0'];
    if(c>='A'&&c<='Z')return FONT[10+c-'A'];
    if(c=='-')n=35;else if(c==':')n=36;else if(c=='.')n=37;
    else if(c=='!')n=38;else if(c=='/')n=39;else if(c=='?')n=40;
    else if(c=='=')n=41;else if(c=='#')n=42;else if(c=='_')n=43;
    else if(c=='$')n=44;else if(c=='+')n=45;else if(c=='*')n=47;
    if(n<0)return blank;
    return FONT[n];
}
static int slen(const char*s){int n=0;while(s[n])n++;return n;}
static void text(int x,int y,const char*s,u8 col){
    int ox=x,r,k;
    while(*s){
        if(*s=='\n'){x=ox;y+=6;s++;continue;}
        if(x>116){x=ox;y+=6;}
        if(y>75)break;
        {const u8*g=glyph(*s++);for(r=0;r<5;r++)for(k=0;k<3;k++)if(g[r]&(1<<(2-k)))put(x+k,y+r,col);}
        x+=4;
    }
}
static void center_text(int y,const char*s,u8 col){int x=(W-slen(s)*4+1)/2;text(x,y,s,col);}
static void number_text(int x,int y,u32 value,u8 col){
    char b[11];int n=0,i;if(value==0)b[n++]='0';
    while(value&&n<10){b[n++]=(char)('0'+value%10);value/=10;}
    for(i=0;i<n/2;i++){char t=b[i];b[i]=b[n-1-i];b[n-1-i]=t;}
    b[n]=0;text(x,y,b,col);
}
static void bar(int x,int y,int w,int h,u32 value,u32 total){
    int i,filled=0;
    if(total){
        if(value>=total)filled=w;
        else {while(total>38000000UL){value>>=1;total>>=1;}filled=(int)((value*(u32)w)/total);}
    }
    if(filled>w)filled=w;
    rect(x,y,w,h,4);rect(x+1,y+1,w-2,h-2,1);
    for(i=1;i<filled;i++)rect(x+i,y+1,1,h-2,12);
    if(filled>0)rect(x,y,filled,h,10);
}

static void background(void){
    int x,y;fill(1);
    for(y=0;y<H;y+=8)rect(0,y,W,1,2);
    for(x=0;x<W;x+=12)rect(x,0,1,H,2);
    rect(1,1,118,78,3);rect(3,3,114,74,1);outline(2,2,116,76,10);
    for(x=7;x<120;x+=18){
        put(x,7,4);put(x+1,7,4);put(x,8,4);put(x+1,8,4);
        put(x,71,4);put(x+1,71,4);put(x,72,4);put(x+1,72,4);
    }
}
static void sparkle(int x,int y,u8 c){put(x,y,c);put(x-1,y,c);put(x+1,y,c);put(x,y-1,c);put(x,y+1,c);}

static void draw_suit(int suit,int x,int y,u8 c,int scale){
    static const u8 bits[4][5]={
        {10,31,31,14,4},{4,14,31,14,4},{4,14,31,4,14},{14,31,31,14,4}
    };
    int r,k;if(scale<1)scale=1;
    for(r=0;r<5;r++)for(k=0;k<5;k++)if(bits[suit&3][r]&(1<<(4-k)))rect(x+k*scale,y+r*scale,scale,scale,c);
}
static char rank_char(int rank){
    if(rank==14)return 'A';
    if(rank==13)return 'K';
    if(rank==12)return 'Q';
    if(rank==11)return 'J';
    if(rank==10)return 'T';
    return (char)('0'+rank);
}
static void draw_face_art(int x,int y,int rank,u8 ink,u8 accent){
    int r,k,fi=rank==11?0:(rank==12?1:2);
    for(r=0;r<10;r++)for(k=0;k<8;k++)if(FACE_ART[fi][r]&(1<<(7-k))){
        put(x+k,y+r,((r+k)&3)==0?accent:ink);
    }
}
static void draw_card(const Card*c,int x,int baseY,int selected,int focus){
    int y=baseY,i,rank=c->rank,suit=c->suit,ink=(suit==0||suit==1)?9:15;
    if(animationsOn&&c->age<7)y+=(7-c->age)*2;
    if(selected)y-=5;
    rect(x,y,12,25,focus?10:5);rect(x+1,y+1,10,23,7);rect(x+2,y+2,8,21,6);
    rect(x+2,y+2,8,1,7);rect(x+2,y+22,8,1,7);
    text(x+2,y+3,(char[]){rank_char(rank),0},ink);
    draw_suit(suit,x+7,y+3,ink,1);
    if(rank>=11)draw_face_art(x+2,y+9,rank,ink,10);
    else{
        int pipCount=rank;
        if(pipCount>10)pipCount=10;
        for(i=0;i<pipCount;i++){
            int px=x+3+(i>=5?4:0),py=y+9+(i%5)*2;
            put(px,py,ink);put(px+1,py,ink);
        }
    }
    text(x+7,y+19,(char[]){rank_char(rank),0},ink);
    if(selected){outline(x,y,12,25,10);put(x+5,y+1,11);}
}
static void draw_mini_card(const Card*c,int x,int y){
    int ink=(c->suit==0||c->suit==1)?9:15;
    rect(x,y,9,16,5);rect(x+1,y+1,7,14,7);
    text(x+2,y+2,(char[]){rank_char(c->rank),0},ink);
    draw_suit(c->suit,x+2,y+8,ink,1);
}
static void draw_joker_sprite(int id,int x,int y,int size,u8 accent){
    int r,k;u16 row;
    if(size<1)return;
    for(r=0;r<size;r++){
        int sy=(r*12)/size;row=JOKER_SPRITES[id%12][sy];
        for(k=0;k<size;k++)if(row&(1u<<(11-((k*12)/size))))put(x+k,y+r,((r+k)%5==0)?11:accent);
    }
}
static void draw_joker_badge(int id,int x,int y,int size,int active){
    rect(x,y,size,size,active?10:5);rect(x+1,y+1,size-2,size-2,1);
    draw_joker_sprite(id,x+2,y+2,size-4,active?12:23);
}
static int joker_owned(int id){int i;for(i=0;i<jokerCount;i++)if(jokerIds[i]==id)return 1;return 0;}

static void add_discard(Card c){if(discardCount<DECK_SIZE)discardPile[discardCount++]=c;}
static void shuffle_cards(Card*c,int n){int i;for(i=n-1;i>0;i--){int j=rand_range(i+1);Card t=c[i];c[i]=c[j];c[j]=t;}}
static void make_deck(void){
    int s,r,k=0;for(s=0;s<4;s++)for(r=2;r<=14;r++){deck[k].rank=(u8)r;deck[k].suit=(u8)s;deck[k].selected=0;deck[k].age=0;k++;}
    shuffle_cards(deck,DECK_SIZE);deckPos=0;discardCount=0;handCount=0;
}
static void sort_hand(void){
    int i,j;if(!sortOn)return;
    for(i=1;i<handCount;i++){Card c=hand[i];j=i-1;while(j>=0&&(hand[j].rank>c.rank||(hand[j].rank==c.rank&&hand[j].suit>c.suit))){hand[j+1]=hand[j];j--;}hand[j+1]=c;}
}
static void draw_one(void){
    if(deckPos>=DECK_SIZE&&discardCount>0){
        int i;for(i=0;i<discardCount;i++)deck[i]=discardPile[i];
        shuffle_cards(deck,discardCount);deckPos=0;discardCount=0;
    }
    if(deckPos<DECK_SIZE&&handCount<HAND_MAX){
        hand[handCount]=deck[deckPos++];hand[handCount].selected=0;hand[handCount].age=0;handCount++;
    }
}
static void fill_hand(void){while(handCount<HAND_MAX)draw_one();sort_hand();if(focusCard>=handCount)focusCard=handCount?handCount-1:0;}
static int selected_count(void){int i,n=0;for(i=0;i<handCount;i++)if(hand[i].selected)n++;return n;}
static void remove_selected(void){
    int i,n=0;for(i=0;i<handCount;i++){if(hand[i].selected)add_discard(hand[i]);else hand[n++]=hand[i];}
    handCount=n;fill_hand();
}
static void clear_selection(void){int i;for(i=0;i<handCount;i++)hand[i].selected=0;}
static int joker_count_id(int id){int i,n=0;for(i=0;i<jokerCount;i++)if(jokerIds[i]==id)n++;return n;}

static void start_blind(void){
    int extraHands=joker_count_id(5),extraDiscards=joker_count_id(10);
    make_deck();roundScore=0;handsLeft=(u8)(4+extraHands);discardsLeft=(u8)(3+extraDiscards);
    if(blind==2){
        bossType=(u8)((ante+1)%4);
        if(bossType==0&&handsLeft>1)handsLeft--;
        if(bossType==1&&discardsLeft>0)discardsLeft--;
    }else bossType=0;
    targetScore=TARGETS[ante-1][blind];
    if(blind==2&&bossType==3)targetScore=(targetScore*5UL)/4UL;
    if(blind==1)targetScore=(targetScore*1UL);
    fill_hand();scoreTimer=0;state=ST_HAND;
    statusLine[0]=0;
    tone(520+blind*140,4);
}
static void start_run(void){
    ante=1;blind=0;money=4;jokerCount=0;memzero(jokerIds,sizeof(jokerIds));
    memzero(handLevel,sizeof(handLevel));runBestScore=0;focusCard=0;
    rngState^=(u32)REG_VCOUNT+(ticks*7919UL);start_blind();
}
static void generate_shop(void){
    int i,id;for(i=0;i<3;i++){
        int attempts=0;do{id=rand_range(12);attempts++;}while(attempts<20&&(joker_owned(id)|| (i>0&&shopOffers[0]==id) || (i>1&&shopOffers[1]==id)));
        shopOffers[i]=id;
    }
    shopFocus=0;state=ST_SHOP;
}
static void finish_blind(void){
    u32 reward=3UL+(u32)handsLeft;
    int i;for(i=0;i<jokerCount;i++)if(jokerIds[i]==6)reward++;
    money+=reward;generate_shop();tone(1000,8);
}
static void advance_blind(void){
    if(blind<2)blind++;
    else{blind=0;ante++;if(ante>3){state=ST_WIN;tone(1200,12);return;}}
    start_blind();
}

static int evaluate_hand(int *chosen,int *countOut,u32 *chipsOut,u32 *multOut){
    int counts[15]={0},suits[4]={0},i,n=0,pairs=0,three=0,four=0,flush=0,straight=0,high=0;
    int heartCount=0,rankSum=0,top=0,second=0,type=HIGH_CARD;
    u32 chips,mult;
    for(i=0;i<handCount;i++)if(hand[i].selected&&n<5){
        int r=hand[i].rank;counts[r]++;suits[hand[i].suit]++;if(hand[i].suit==0)heartCount++;
        rankSum+=(r>10?10:r);chosen[n++]=i;
    }
    if(n==0&&handCount){hand[focusCard].selected=1;chosen[n++]=focusCard;counts[hand[focusCard].rank]++;suits[hand[focusCard].suit]++;rankSum+=hand[focusCard].rank>10?10:hand[focusCard].rank;if(hand[focusCard].suit==0)heartCount++;}
    for(i=2;i<=14;i++){
        if(counts[i]==4)four=1;
        if(counts[i]==3)three=1;
        if(counts[i]==2){pairs++;if(i>top){second=top;top=i;}else if(i>second)second=i;}
    }
    if(n==5){for(i=0;i<4;i++)if(suits[i]==5)flush=1;}
    if(n==5){
        int unique=1,lo=15,hi=0;
        for(i=2;i<=14;i++)if(counts[i]){if(counts[i]>1)unique=0;if(i<lo)lo=i;if(i>hi)hi=i;}
        if(unique&&(hi-lo==4)) {straight=1;high=hi;}
        if(unique&&counts[14]&&counts[2]&&counts[3]&&counts[4]&&counts[5]){straight=1;high=5;}
    }
    if(straight&&flush)type=(high==14)?ROYAL_FLUSH:STRAIGHT_FLUSH;
    else if(four)type=FOUR_KIND;
    else if(three&&pairs)type=FULL_HOUSE;
    else if(flush)type=FLUSH;
    else if(straight)type=STRAIGHT;
    else if(three)type=THREE_KIND;
    else if(pairs>=2)type=TWO_PAIR;
    else if(pairs==1)type=ONE_PAIR;
    else type=HIGH_CARD;

    chips=(u32)BASE_CHIPS[type]+(u32)rankSum+(u32)(handLevel[type])*10UL;
    mult=(u32)BASE_MULT[type]+(u32)handLevel[type];
    for(i=0;i<jokerCount;i++){
        switch(jokerIds[i]){
            case 0: mult+=4;break;
            case 1: chips+=30;break;
            case 2: if(type==ONE_PAIR||type==TWO_PAIR||type==THREE_KIND||type==FULL_HOUSE||type==FOUR_KIND)mult+=8;break;
            case 3: if(type==STRAIGHT||type==STRAIGHT_FLUSH||type==ROYAL_FLUSH)mult+=4;break;
            case 4: mult+=(u32)heartCount*2UL;break;
            case 7: if(heartCount)mult+=10;break;
            case 8: chips+=(u32)n*10UL;break;
            case 9: mult=(mult*3UL)/2UL;break;
            case 11: chips+=50;mult+=2;break;
            default: break;
        }
    }
    if(type<HAND_TYPES&&handLevel[type]<9)handLevel[type]++;
    if(mult>9999)mult=9999;
    if(chips>999999)chips=999999;
    *countOut=n;*chipsOut=chips;*multOut=mult;return type;
}
static void play_hand(void){
    int chosen[5],n=0,i;u32 chips=0,mult=1,score;
    if(!handCount||handsLeft==0)return;
    lastHandType=evaluate_hand(chosen,&n,&chips,&mult);
    scoreCardCount=n;for(i=0;i<n;i++){scoreCards[i]=hand[chosen[i]];scoreCards[i].selected=0;}
    scoreChips=chips;lastMult=mult;score=chips*mult;
    if(score>99999999UL)score=99999999UL;
    lastScore=score;scoreShown=0;scoreTimer=0;roundScore+=score;
    if(roundScore>99999999UL)roundScore=99999999UL;
    if(roundScore>(u32)runBestScore)runBestScore=(int)min32(roundScore,2147483647UL);
    handsLeft--;
    if(blind==2&&bossType==2&&money>0)money--;
    remove_selected();
    state=ST_SCORE;
    tone(700+(int)(mult*28),5);
}
static void discard_hand(void){
    int n=selected_count();if(n==0||discardsLeft==0)return;
    remove_selected();discardsLeft--;statusLine[0]=0;tone(260,3);
}
static void toggle_card(void){
    int n;if(handCount==0)return;
    if(hand[focusCard].selected){hand[focusCard].selected=0;return;}
    n=selected_count();if(n>=5)return;
    hand[focusCard].selected=1;tone(480,2);
}
static void move_focus(int dir){
    if(handCount==0)return;
    focusCard+=dir;if(focusCard<0)focusCard=handCount-1;if(focusCard>=handCount)focusCard=0;
}
static void toggle_sort(void){sortOn^=1;if(sortOn)sort_hand();tone(500,3);}

static void draw_joker_row(int y){
    int i;for(i=0;i<JOKER_MAX;i++){
        int x=4+i*23;
        if(i<jokerCount){draw_joker_badge(jokerIds[i],x,y,12,1);}
        else{rect(x,y,12,12,4);outline(x,y,12,12,5);}
    }
}
static void draw_header(void){
    char b[20];int p=0;
    rect(0,0,120,10,15);text(3,2,"ODD HAND",10);
    text(46,2,"ANTE",6);number_text(63,2,ante,11);
    text(78,2,blind==2?"BOSS":(blind==1?"BIG":"SMALL"),23);
    text(101,2,"$ ",11);number_text(110,2,money,7);
    (void)b;(void)p;
}
static void draw_progress(void){bar(4,21,112,4,roundScore,targetScore);}
static void draw_hand_screen(void){
    int i,sel;char nbuf[12];
    background();draw_header();
    text(4,13,"SCORE",7);number_text(26,13,roundScore,10);
    text(72,13,"GOAL",7);number_text(90,13,targetScore,11);
    draw_progress();
    text(4,27,"HANDS",23);number_text(27,27,handsLeft,7);
    text(43,27,"DISCARDS",23);number_text(78,27,discardsLeft,7);
    sel=selected_count();text(93,27,"SEL",6);number_text(108,27,(u32)sel,10);
    for(i=0;i<handCount;i++)draw_card(&hand[i],7+i*13,38,hand[i].selected,i==focusCard);
    if(handCount==0)center_text(47,"NO CARDS LEFT",9);
    draw_joker_row(63);
    rect(0,75,120,5,15);
    text(2,75,"A PICK B PLAY L DISCARD START",7);
    if(blind==2){
        text(91,34,bossType==0?"-1 HAND":(bossType==1?"-1 DISCARD":(bossType==2?"TAX":"+25% GOAL")),9);
    }
    for(i=0;i<3;i++)if(animationsOn&&((ticks+i*7)%23)==0)sparkle(9+i*43,17,10);
    if(statusLine[0])text(4,32,statusLine,10);
    (void)nbuf;
}
static void draw_score_screen(void){
    int i,x;
    background();draw_header();
    center_text(14,HAND_NAMES[lastHandType],11);
    text(4,23,"CHIPS",6);number_text(28,23,scoreChips,7);
    text(62,23,"MULT",6);number_text(83,23,lastMult,10);
    rect(4,31,112,1,5);
    center_text(35,"SCORE",23);
    number_text(31,43,scoreShown,10);
    bar(8,54,104,4,scoreShown,lastScore?lastScore:1);
    for(i=0;i<scoreCardCount;i++){x=20+i*17;draw_mini_card(&scoreCards[i],x,58);}
    if(animationsOn){
        sparkle(12+(ticks*3)%95,41,11);
        sparkle(106-(ticks*2)%90,49,10);
    }
    text(4,77,"HAND LEVEL UP   NEXT",7);
}
static void draw_offer(int i){
    int id=shopOffers[i],x=4+i*39,selected=(i==shopFocus);
    rect(x,20,34,39,selected?10:5);rect(x+1,21,32,37,1);
    if(id<0){text(x+7,38,"SOLD",9);return;}
    draw_joker_badge(id,x+10,24,14,selected);
    text(x+4,41,"JOKER",6);
    text(x+2,48,JOKER_NAMES[id],7);
    text(x+4,54,"COST",6);number_text(x+21,54,(u32)JOKER_COST[id],11);
}
static void draw_shop(void){
    int i;background();draw_header();
    center_text(13,"THE SHOP",11);
    text(4,16,"CHOOSE ONE - A TO BUY",7);
    for(i=0;i<3;i++)draw_offer(i);
    if(shopFocus<3&&shopOffers[shopFocus]>=0){
        int id=shopOffers[shopFocus];
        center_text(62,JOKER_NAMES[id],10);
        center_text(68,JOKER_DESC[id],23);
    }
    text(3,75,"L REROLL  B / START NEXT BLIND",7);
}
static void draw_title(void){
    int i;fill(1);
    for(i=0;i<80;i+=4)rect(0,i,120,1,2);
    rect(7,7,106,64,15);rect(9,9,102,60,1);outline(8,8,104,62,10);
    rect(18,15,84,29,2);outline(18,15,84,29,11);
    draw_joker_badge(0,24,22,17,1);draw_joker_badge(6,79,22,17,1);
    center_text(18,"ODD HAND",7);
    center_text(38,"POKER ROGUELIKE",23);
    if(titleFocus==0)rect(27,48,66,8,10);
    else if(titleFocus==1)rect(27,57,66,8,10);
    else rect(27,66,66,8,10);
    text(38,49,"NEW RUN",titleFocus==0?1:7);
    text(39,58,"SETTINGS",titleFocus==1?1:7);
    text(38,67,"HOW TO PLAY",titleFocus==2?1:7);
    text(17,75,"A / START SELECT   UP DOWN",11);
}
static void draw_help(void){
    background();center_text(8,"HOW TO PLAY",10);
    text(7,20,"BUILD POKER HANDS TO SCORE",7);
    text(7,28,"A SELECT CARD   LEFT RIGHT MOVE",23);
    text(7,36,"B PLAY HAND   L DISCARD",23);
    text(7,44,"R SORT   SELECT CLEAR   START PAUSE",23);
    text(7,54,"BEAT SMALL BIG AND BOSS BLINDS",10);
    text(7,62,"BUY JOKERS IN THE SHOP",10);
    text(7,73,"B BACK",11);
}
static void draw_pause(void){
    background();rect(13,11,94,58,15);rect(15,13,90,54,1);
    center_text(18,"PAUSED",10);
    text(25,30,pauseFocus==0?"> RESUME":"  RESUME",pauseFocus==0?11:7);
    text(25,39,pauseFocus==1?"> SETTINGS":"  SETTINGS",pauseFocus==1?11:7);
    text(25,48,pauseFocus==2?"> RESTART RUN":"  RESTART RUN",pauseFocus==2?11:7);
    text(25,57,pauseFocus==3?"> TITLE":"  TITLE",pauseFocus==3?11:7);
    text(25,75,"A SELECT   B RESUME",23);
}
static void draw_settings(void){
    background();center_text(9,"SETTINGS",10);
    text(15,22,settingsFocus==0?"> ANIMATIONS":"  ANIMATIONS",settingsFocus==0?11:7);
    text(15,32,settingsFocus==1?"> SOUND":"  SOUND",settingsFocus==1?11:7);
    text(15,42,settingsFocus==2?"> HIGH CONTRAST":"  HIGH CONTRAST",settingsFocus==2?11:7);
    text(15,52,settingsFocus==3?"> AUTO SORT":"  AUTO SORT",settingsFocus==3?11:7);
    text(80,22,animationsOn?"ON":"OFF",animationsOn?12:9);
    text(80,32,soundOn?"ON":"OFF",soundOn?12:9);
    text(80,42,highContrast?"ON":"OFF",highContrast?12:9);
    text(80,52,sortOn?"ON":"OFF",sortOn?12:9);
    text(15,72,"A TOGGLE   B BACK",23);
}
static void draw_end(int won){
    background();rect(8,12,104,55,15);rect(10,14,100,51,1);
    center_text(23,won?"RUN COMPLETE":"RUN OVER",10);
    center_text(35,won?"ALL BLINDS DEFEATED":"THE HOUSE WINS",23);
    text(18,48,"BEST SCORE",7);number_text(65,48,runBestScore,11);
    center_text(61,"A NEW RUN   B TITLE",10);
}

static void score_finished(void){
    if(roundScore>=targetScore){finish_blind();return;}
    if(handsLeft==0){state=ST_LOSE;return;}
    state=ST_HAND;
}
static void tick_score(void){
    u32 gap;if(scoreShown<lastScore){
        gap=lastScore-scoreShown;
        if(!animationsOn)scoreShown=lastScore;
        else{u32 step=gap/5UL;if(step<1)step=1;if(step>gap)step=gap;scoreShown+=step;}
    }
    scoreTimer++;if(animationsOn&&scoreTimer<48)return;
    if(scoreShown>=lastScore||scoreTimer>=70)score_finished();
}
static void buy_joker(void){
    int id=shopOffers[shopFocus],price;
    if(id<0)return;
    price=JOKER_COST[id];
    if(joker_owned(id)){statusLine[0]=0;tone(160,3);return;}
    if(money<(u32)price){tone(130,4);return;}
    if(jokerCount>=JOKER_MAX){tone(130,4);return;}
    money-=(u32)price;jokerIds[jokerCount++]=(u8)id;shopOffers[shopFocus]=-1;tone(900,6);
}
static void reroll_shop(void){
    int i,id;if(money<2){tone(130,3);return;}money-=2;
    for(i=0;i<3;i++){int a=0;do{id=rand_range(12);a++;}while(a<20&&(joker_owned(id)||(i>0&&shopOffers[0]==id)||(i>1&&shopOffers[1]==id)));shopOffers[i]=id;}
    shopFocus=0;tone(560,3);
}
static void change_menu_focus(u8*focus,int max,int dir){int v=(int)*focus+dir;if(v<0)v=max-1;if(v>=max)v=0;*focus=(u8)v;}
static void update_settings(u16 j){
    if(j&(KB|KSTART)){state=settingsReturnState;tone(500,3);return;}
    if(j&KUP)change_menu_focus(&settingsFocus,4,-1);
    if(j&KDOWN)change_menu_focus(&settingsFocus,4,1);
    if(j&KA){
        if(settingsFocus==0)animationsOn^=1;
        if(settingsFocus==1)soundOn^=1;
        if(settingsFocus==2){highContrast^=1;palette_init();}
        if(settingsFocus==3){sortOn^=1;if(sortOn)sort_hand();}
        tone(620,3);
    }
}
static void update_pause(u16 j){
    if(j&KB){state=ST_HAND;return;}
    if(j&KUP)change_menu_focus(&pauseFocus,4,-1);
    if(j&KDOWN)change_menu_focus(&pauseFocus,4,1);
    if(j&(KA|KSTART)){
        if(pauseFocus==0)state=ST_HAND;
        else if(pauseFocus==1){settingsFocus=0;settingsReturnState=ST_PAUSE;state=ST_SETTINGS;}
        else if(pauseFocus==2)start_run();
        else state=ST_TITLE;
        tone(650,3);
    }
}
static void update_title(u16 j){
    if(j&KUP)change_menu_focus(&titleFocus,3,-1);
    if(j&KDOWN)change_menu_focus(&titleFocus,3,1);
    if(j&(KA|KSTART)){
        if(titleFocus==0)start_run();
        else if(titleFocus==1){settingsFocus=0;settingsReturnState=ST_TITLE;state=ST_SETTINGS;}
        else state=ST_HELP;
        tone(720,4);
    }
}
static void update_hand(u16 k,u16 j){
    int i;for(i=0;i<handCount;i++)if(hand[i].age<20)hand[i].age++;
    if(j&KSTART){pauseFocus=0;state=ST_PAUSE;return;}
    if(j&KLEFT)move_focus(-1);
    if(j&KRIGHT)move_focus(1);
    if(j&KA)toggle_card();
    if(j&KSEL)clear_selection();
    if(j&KR)toggle_sort();
    if(j&KL)discard_hand();
    if(j&KB)play_hand();
    (void)k;
}
static void update_shop(u16 j){
    if(j&KLEFT)change_menu_focus(&shopFocus,3,-1);
    if(j&KRIGHT)change_menu_focus(&shopFocus,3,1);
    if(j&KA)buy_joker();
    if(j&KL)reroll_shop();
    if(j&(KB|KSTART))advance_blind();
}
static void update_end(u16 j){
    if(j&KA)start_run();
    if(j&KB){state=ST_TITLE;titleFocus=0;}
}

static void present(void){
    static u8 page=0;volatile u8*dst;int x,y;
    page^=1;dst=VRAM+(page?0xA000:0);
    for(y=0;y<160;y++){
        volatile u8*row=dst+y*240;
        const u8*src=pixels+((y*H)/160)*W;
        for(x=0;x<240;x++)row[x]=src[(x*W)/240];
    }
    while(REG_VCOUNT>=160){}while(REG_VCOUNT<160){}
    REG_DISPCNT=(u16)(0x0404|(page?0x0010:0));
}

int main(void){
    u16 k,j;sound_init();palette_init();REG_DISPCNT=0x0404;
    state=ST_TITLE;titleFocus=0;
    for(;;){
        k=keys_now();j=pressed(k);ticks++;
        if(state==ST_TITLE){update_title(j);draw_title();}
        else if(state==ST_HELP){if(j&(KB|KSTART))state=ST_TITLE;draw_help();}
        else if(state==ST_HAND){update_hand(k,j);draw_hand_screen();}
        else if(state==ST_SCORE){tick_score();draw_score_screen();}
        else if(state==ST_SHOP){update_shop(j);draw_shop();}
        else if(state==ST_PAUSE){update_pause(j);draw_pause();}
        else if(state==ST_SETTINGS){update_settings(j);draw_settings();}
        else if(state==ST_WIN){if(j&(KA|KSTART))start_run();if(j&KB)state=ST_TITLE;draw_end(1);}
        else{update_end(j);draw_end(0);}
        present();oldKeys=k;
    }
    return 0;
}
