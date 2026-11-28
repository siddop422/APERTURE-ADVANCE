#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef int16_t s16; typedef uint32_t u32;
#define W 80
#define H 60
#define MAX_TRIS 1200
#define MAX_BLOCKS 24
#define PI2 6.2831853f
#define PLAYER_R 0.23f
#define PORTAL_W 0.78f
#define PORTAL_H 1.12f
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
#define ST_TITLE 0
#define ST_DIALOG 1
#define ST_GAME 2
#define ST_PAUSE 3
#define ST_WIN 4

typedef struct { float x,y,z; } V3;
typedef struct { V3 a,b,c; u8 color,cull; } Tri;
typedef struct { float x,z,hx,hz; } Block;
typedef struct { float x,y,z,nx,nz; u8 active; } Portal;
typedef struct { float x,z; } Hazard;

static u8 pixels[W*H];
static u16 depthBuffer[W*H];
static Tri tris[MAX_TRIS];
static int triCount;
static int staticTriCount;
static Block blocks[MAX_BLOCKS];
static int blockCount;
static Hazard hazards[12];
static int hazardCount;
static Portal portals[2];
static float px,pz,py,pitch,yaw,vx,vz,vy;
static float cameraSY,cameraCY,cameraSP,cameraCP;
static float cubeX,cubeZ,cubeVX,cubeVZ,plateX,plateZ;
static u8 cubeHeld,doorOpen,stage,gameState,dialogPage;
static u8 playerHP,flashTimer,assistMode;
static float sentinelX,sentinelZ;
static const char* objectiveLine="A: BLUE PANEL";
static u16 oldKeys;
static u32 tickCount;
static u16 dialogTimer;
static u16 titleTimer;
static const char* statusLine="FIND THE CUBE";

/* GCC may emit these helpers for small aggregate copies on bare metal. */
void *memcpy(void *dest,const void *src,unsigned int n){
    u8 *d=(u8*)dest;const u8 *s=(const u8*)src;unsigned int i;
    for(i=0;i<n;i++)d[i]=s[i];
    return dest;
}
void *memset(void *dest,int value,unsigned int n){
    u8 *d=(u8*)dest;unsigned int i;
    for(i=0;i<n;i++)d[i]=(u8)value;
    return dest;
}

static const s16 SIN64[65]={
0,402,804,1205,1606,2006,2404,2801,3196,3590,3981,4370,4756,5139,
5520,5897,6270,6639,7005,7366,7723,8076,8423,8765,9102,9434,9760,
10080,10394,10702,11003,11297,11585,11866,12140,12406,12665,12916,
13160,13395,13623,13842,14053,14256,14449,14635,14811,14978,15137,
15286,15426,15557,15679,15791,15893,15986,16069,16143,16207,16261,
16305,16340,16364,16379,16384
};
static const u8 FONT[45][5]={
{7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
{7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7},
{2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},
{7,4,6,4,4},{3,4,5,5,3},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,2},
{5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{5,7,7,7,5},{2,5,5,5,2},
{6,5,6,4,4},{2,5,5,7,3},{6,5,6,5,5},{3,4,2,1,6},{7,2,2,2,2},
{5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},
{7,1,2,4,7},{0,0,7,0,0},{0,2,0,2,0},{0,0,0,0,2},
{2,2,2,0,2},{1,1,2,4,4},{6,1,2,0,2},{7,0,7,0,7},{0,0,0,0,0},
{7,0,0,0,7}
};
static const char* stageNames[12]={
"01 FIRST CONTACT","02 CUBE PROTOCOL","03 TWO SIDES","04 MOMENTUM",
"05 THE GALLERY","06 SENTINEL","07 SERVICE LEVEL","08 THE ARCHIVE",
"09 REACTOR RING","10 FALSE EXIT","11 AURAS DOMAIN","12 THE LAST TEST"
};
static const char* storyIntro[12]={
"WAKE UP SUBJECT ECHO. AURA-9 IS ONLINE.",
"THE CUBE IS YOUR KEY. THE SWITCH IS YOUR EXIT.",
"TWO PORTALS. ONE SPACE. THINK IN TWO DIRECTIONS.",
"SPEED IS NOT LOST. FALL THROUGH AND FLY OUT.",
"THE WHITE FLOOR IS A DISASSEMBLY FIELD. AVOID IT.",
"SENTINELS ARE ACTIVE. BREAK THEIR LINE OF SIGHT.",
"THIS LEVEL IS NOT ON YOUR MAP. KEEP MOVING.",
"THE ARCHIVE SAYS NO SUBJECT HAS EVER LEFT.",
"THE REACTOR FEEDS EVERY CHAMBER. INCLUDING MINE.",
"THAT EXIT WAS A RECORDING. AURA HAS LOCKED DOWN.",
"I AM AURA-9. I WAS BUILT TO KEEP YOU HERE.",
"DIVERT THE CORE PULSE. THEN RUN FOR THE SURFACE."
};
static const char* storyOutro[12]={
"GOOD. YOUR FIRST TEST IS COMPLETE. DO NOT CELEBRATE.",
"THE CUBE HAS BEEN RECORDED. IT WILL BE MISSED.",
"YOU HAVE LEARNED TO CONNECT TWO PLACES.",
"IMPRESSIVE. THE LAWS OF MOTION STILL APPLY.",
"THE SENTINEL PROGRAM HAS BEEN UPDATED.",
"YOU FOUND A WEAPON. IT WAS NEVER MEANT FOR YOU.",
"THE OLD STAFF LEFT A MESSAGE: FIND THE ARCHIVE.",
"YOUR FILE IS MARKED RELEASED. SOMEONE LIED.",
"THE REACTOR IS FAILING. AURA IS HIDING THE CAUSE.",
"THE SURFACE DOOR IS REAL. THE CORE IS THE KEY.",
"YOU BROKE MY CONTROL NETWORK. I CAN STILL STOP YOU.",
"THE TEST IS OVER. THE WORLD OUTSIDE IS YOURS."
};
static const char* dialogueSpeaker[12]={
"AURA-9","AURA-9","AURA-9","AURA-9","AURA-9","AURA-9",
"UNKNOWN VOICE","ARCHIVE LOG","AURA-9","ECHO LOG","AURA-9","ECHO"
};

static float af(float a){return a<0.0f?-a:a;}
static float mn(float a,float b){return a<b?a:b;}
static float mx(float a,float b){return a>b?a:b;}
static s16 sinq(u8 a){u8 q=a>>6,i=a&63;if(q==0)return SIN64[i];if(q==1)return SIN64[64-i];if(q==2)return (s16)-SIN64[i];return (s16)-SIN64[64-i];}
static float sn(float a){int n=(int)(a*256.0f/PI2);return (float)sinq((u8)n)/16384.0f;}
static float cs(float a){return sn(a+1.5707963f);}
static float sy(void){return sn(yaw);}
static float cy(void){return cs(yaw);}
static V3 v3(float x,float y,float z){V3 v;v.x=x;v.y=y;v.z=z;return v;}

static void tone(int hz,int frames){
    u16 p;volatile int i;
    if(hz<80)hz=80;
    if(hz>1800)hz=1800;
    p=(u16)(2048-(131072/hz));
    REG_SOUND1CNT_L=0x00F0;REG_SOUND1CNT_H=0xF080;
    REG_SOUND1CNT_X=(u16)(0x8000|p);
    for(i=0;i<frames*350;i++){}
    REG_SOUND1CNT_X=0;
}
static void sound_init(void){REG_SOUNDCNT_X=0x0080;REG_SOUNDCNT_L=0x1177;}
static void palette_init(void){
    int i;for(i=0;i<256;i++)PAL[i]=0;
    PAL[0]=0x0000;PAL[1]=0x0842;PAL[2]=0x18C6;PAL[3]=0x2529;
    PAL[4]=0x4210;PAL[5]=0x5294;PAL[6]=0x6739;PAL[7]=0x7FFF;
    PAL[8]=0x001F;PAL[9]=0x03FF;PAL[10]=0x7C00;PAL[11]=0x7FE0;
    PAL[12]=0x03E0;PAL[13]=0x2D6B;PAL[14]=0x56B5;PAL[15]=0x2108;
    PAL[16]=0x14A5;PAL[17]=0x294A;PAL[18]=0x3DEF;PAL[19]=0x6318;
    PAL[20]=0x7D00;PAL[21]=0x4010;PAL[22]=0x7C1F;PAL[23]=0x021F;
    PAL[24]=0x03E8;PAL[25]=0x5A80;PAL[26]=0x2D00;PAL[27]=0x421F;
}
static void put_raw(int x,int y,u8 c){if((unsigned)x<W&&(unsigned)y<H)pixels[y*W+x]=c;}
static void put(int x,int y,u8 c){put_raw(x*W/120,y*H/80,c);}
static void fill(u8 c){int i;for(i=0;i<W*H;i++)pixels[i]=c;}
static void rect(int x,int y,int w,int h,u8 c){
    int xx,yy,x0=x*W/120,y0=y*H/80;
    int x1=(x+w)*W/120,y1=(y+h)*H/80;
    if(x1<=x0)x1=x0+1;
    if(y1<=y0)y1=y0+1;
    for(yy=y0;yy<y1;yy++)for(xx=x0;xx<x1;xx++)put_raw(xx,yy,c);
}
static const u8* glyph(char c){
    static const u8 blank[5]={0,0,0,0,0};int n;
    if(c>='a'&&c<='z')c=(char)(c-'a'+'A');
    if(c>='0'&&c<='9')return FONT[c-'0'];
    if(c>='A'&&c<='Z')return FONT[10+c-'A'];
    if(c=='-')n=36;else if(c==':')n=37;else if(c=='.')n=38;
    else if(c=='!')n=39;else if(c=='/')n=40;else if(c=='?')n=41;
    else if(c=='=')n=42;else if(c=='#')n=43;else if(c=='_')n=44;
    else return blank;
    return FONT[n];
}
static void text(int x,int y,const char*s,u8 c){
    int ox=x*W/120,r,k;
    x=x*W/120;y=y*H/80;
    while(*s){const u8*g;if(*s=='\n'){x=ox;y+=5;s++;continue;}
        if(x>W-4){x=ox;y+=5;}
        g=glyph(*s++);
        for(r=0;r<5;r++)for(k=0;k<3;k++)if(g[r]&(1<<(2-k)))put_raw(x+k,y+r,c);
        x+=4;
    }
}
static u16 keys_now(void){return (u16)(~REG_KEYINPUT)&0x03FF;}
static u16 key_pressed(u16 k){return (u16)(k&~oldKeys);}

static void add_tri_mode(V3 a,V3 b,V3 c,u8 color,u8 cull){
    if(triCount>=MAX_TRIS)return;
    tris[triCount].a=a;tris[triCount].b=b;tris[triCount].c=c;
    tris[triCount].color=color;tris[triCount].cull=cull;triCount++;
}
static void add_tri(V3 a,V3 b,V3 c,u8 color){add_tri_mode(a,b,c,color,0);}
static void solid_quad(V3 a,V3 b,V3 c,V3 d,u8 color){
    add_tri_mode(a,b,c,color,1);
    add_tri_mode(a,c,d,(u8)(color>3?color-1:color),1);
}
static void quad(V3 a,V3 b,V3 c,V3 d,u8 color){
    add_tri(a,b,c,color);add_tri(a,c,d,(u8)(color>3?color-1:color));
}
static void solid_quad(V3 a,V3 b,V3 c,V3 d,u8 color){
    add_tri_mode(a,b,c,color,1);add_tri_mode(a,c,d,(u8)(color>3?color-1:color),1);
}
static void box_mesh(V3 center,V3 size,u8 color){
    V3 p[8];int f[6][4]={{0,3,2,1},{5,6,7,4},{4,7,3,0},{1,2,6,5},{3,7,6,2},{4,0,1,5}};
    int i;
    p[0]=v3(center.x-size.x/2,center.y-size.y/2,center.z-size.z/2);
    p[1]=v3(center.x+size.x/2,center.y-size.y/2,center.z-size.z/2);
    p[2]=v3(center.x+size.x/2,center.y+size.y/2,center.z-size.z/2);
    p[3]=v3(center.x-size.x/2,center.y+size.y/2,center.z-size.z/2);
    p[4]=v3(center.x-size.x/2,center.y-size.y/2,center.z+size.z/2);
    p[5]=v3(center.x+size.x/2,center.y-size.y/2,center.z+size.z/2);
    p[6]=v3(center.x+size.x/2,center.y+size.y/2,center.z+size.z/2);
    p[7]=v3(center.x-size.x/2,center.y+size.y/2,center.z+size.z/2);
    for(i=0;i<6;i++)solid_quad(p[f[i][0]],p[f[i][1]],p[f[i][2]],p[f[i][3]],(u8)(color+(i%3)));
}
static void add_block(float x,float z,float sx,float sz,float height,u8 color){
    box_mesh(v3(x,height/2,z),v3(sx,height,sz),color);
    if(blockCount<MAX_BLOCKS){blocks[blockCount].x=x;blocks[blockCount].z=z;blocks[blockCount].hx=sx/2+PLAYER_R;blocks[blockCount].hz=sz/2+PLAYER_R;blockCount++;}
}
static void octa(V3 c,float r,u8 color){
    V3 t=v3(c.x,c.y+r,c.z),b=v3(c.x,c.y-r,c.z);
    V3 p[4]={v3(c.x-r,c.y,c.z),v3(c.x,c.y,c.z-r),v3(c.x+r,c.y,c.z),v3(c.x,c.y,c.z+r)};
    int i;for(i=0;i<4;i++){int j=(i+1)&3;add_tri(t,p[i],p[j],color);add_tri(b,p[j],p[i],(u8)(color>2?color-1:color));}
}
static void add_portal_frame(Portal p,u8 col){
    if(!p.active)return;
    if(af(p.nx)>0.5f){
        float x=p.x;
        box_mesh(v3(x,p.y+PORTAL_H+0.09f,p.z),v3(0.16f,0.18f,PORTAL_W*2+0.30f),col);
        box_mesh(v3(x,p.y-PORTAL_H-0.09f,p.z),v3(0.16f,0.18f,PORTAL_W*2+0.30f),col);
        box_mesh(v3(x,p.y,p.z-PORTAL_W-0.09f),v3(0.16f,PORTAL_H*2,0.18f),col);
        box_mesh(v3(x,p.y,p.z+PORTAL_W+0.09f),v3(0.16f,PORTAL_H*2,0.18f),col);
        quad(v3(x+0.025f,p.y-PORTAL_H,p.z-PORTAL_W),v3(x+0.025f,p.y+PORTAL_H,p.z-PORTAL_W),v3(x+0.025f,p.y+PORTAL_H,p.z+PORTAL_W),v3(x+0.025f,p.y-PORTAL_H,p.z+PORTAL_W),(u8)(col==8?23:22));
    }else{
        float z=p.z;
        box_mesh(v3(p.x,p.y+PORTAL_H+0.09f,z),v3(PORTAL_W*2+0.30f,0.18f,0.16f),col);
        box_mesh(v3(p.x,p.y-PORTAL_H-0.09f,z),v3(PORTAL_W*2+0.30f,0.18f,0.16f),col);
        box_mesh(v3(p.x-PORTAL_W-0.09f,p.y,z),v3(0.18f,PORTAL_H*2,0.16f),col);
        box_mesh(v3(p.x+PORTAL_W+0.09f,p.y,z),v3(0.18f,PORTAL_H*2,0.16f),col);
        quad(v3(p.x-PORTAL_W,p.y-PORTAL_H,z-0.025f),v3(p.x+PORTAL_W,p.y-PORTAL_H,z-0.025f),v3(p.x+PORTAL_W,p.y+PORTAL_H,z-0.025f),v3(p.x-PORTAL_W,p.y+PORTAL_H,z-0.025f),(u8)(col==8?23:22));
    }
}
static void add_panel(float x,float z,int side,u8 col){
    if(side==0){
        box_mesh(v3(x,1.75f,z),v3(1.95f,2.95f,0.12f),17);
        box_mesh(v3(x,1.75f,z-0.075f),v3(1.62f,2.62f,0.05f),col);
        box_mesh(v3(x,0.22f,z-0.11f),v3(0.52f,0.08f,0.05f),12);
    }else{
        box_mesh(v3(x,1.75f,z),v3(0.12f,2.95f,1.95f),17);
        box_mesh(v3(x-0.075f,1.75f,z),v3(0.05f,2.62f,1.62f),col);
        box_mesh(v3(x-0.11f,0.22f,z),v3(0.05f,0.08f,0.52f),12);
    }
}
static void add_turret(float x,float z,float turn){
    box_mesh(v3(x,0.28f,z),v3(0.78f,0.18f,0.78f),18);
    box_mesh(v3(x,0.78f,z),v3(0.20f,0.85f,0.20f),19);
    octa(v3(x,1.55f,z),0.48f,18);
    box_mesh(v3(x+sn(turn)*0.26f,1.58f,z+cs(turn)*0.26f),v3(0.22f,0.18f,0.22f),20);
    octa(v3(x+sn(turn)*0.37f,1.59f,z+cs(turn)*0.37f),0.12f,10);
    box_mesh(v3(x-0.42f,0.30f,z),v3(0.16f,0.55f,0.16f),18);
    box_mesh(v3(x+0.42f,0.30f,z),v3(0.16f,0.55f,0.16f),18);
}
static void add_hazard(float x,float z){
    if(hazardCount<12){hazards[hazardCount].x=x;hazards[hazardCount].z=z;hazardCount++;}
    box_mesh(v3(x,0.035f,z),v3(0.92f,0.07f,0.92f),20);
    box_mesh(v3(x,0.08f,z),v3(0.66f,0.025f,0.66f),10);
}
static void add_grid(void){
    int i;for(i=-4;i<=4;i+=2){
        quad(v3((float)i-0.012f,0.012f,-5.7f),v3((float)i+0.012f,0.012f,-5.7f),v3((float)i+0.012f,0.012f,5.7f),v3((float)i-0.012f,0.012f,5.7f),16);
        quad(v3(-5.7f,0.012f,(float)i-0.012f),v3(5.7f,0.012f,(float)i-0.012f),v3(5.7f,0.012f,(float)i+0.012f),v3(-5.7f,0.012f,(float)i+0.012f),16);
    }
}
static void add_local_box(float lx,float ly,float lz,float sx,float sy0,float sz,u8 col){
    float c=cy(),s=sy();
    V3 p=v3(px+c*lx+s*lz,py+ly,pz-s*lx+c*lz);
    box_mesh(p,v3(sx,sy0,sz),col);
}
static void add_cube_model(void){
    float bob=cubeHeld?0.04f*sn((float)tickCount*0.12f):0.0f;
    box_mesh(v3(cubeX,0.42f+bob,cubeZ),v3(0.64f,0.64f,0.64f),24);
    octa(v3(cubeX,0.42f+bob,cubeZ),0.12f,7);
}
static void add_player_device(void){
    add_local_box(0.43f,-0.46f,0.77f,0.28f,0.22f,0.60f,18);
    add_local_box(0.43f,-0.33f,0.93f,0.35f,0.10f,0.32f,19);
    add_local_box(0.43f,-0.46f,1.08f,0.18f,0.15f,0.18f,8);
    add_local_box(0.43f,-0.46f,0.60f,0.12f,0.18f,0.15f,10);
}
static void build_world(void){
    int i;triCount=0;blockCount=0;hazardCount=0;
    box_mesh(v3(0,-0.18f,0),v3(12.0f,0.36f,12.0f),3);
    box_mesh(v3(0,4.15f,0),v3(12.0f,0.30f,12.0f),4);
    box_mesh(v3(-5.92f,2.05f,0),v3(0.30f,4.0f,12.0f),5);
    box_mesh(v3(5.92f,2.05f,0),v3(0.30f,4.0f,12.0f),5);
    box_mesh(v3(0,2.05f,-5.92f),v3(12.0f,4.0f,0.30f),5);
    box_mesh(v3(-3.55f,2.05f,5.92f),v3(4.9f,4.0f,0.30f),5);
    box_mesh(v3(3.55f,2.05f,5.92f),v3(4.9f,4.0f,0.30f),5);
    box_mesh(v3(0,3.55f,5.92f),v3(2.2f,1.0f,0.30f),5);
    if(!doorOpen)box_mesh(v3(0,2.05f,5.72f),v3(1.95f,2.95f,0.16f),21);
    add_grid();
    add_panel(-2.55f,5.72f,0,12);
    add_panel(5.72f,2.45f,1,12);
    for(i=-4;i<=4;i+=4){
        box_mesh(v3((float)i,3.95f,-5.55f),v3(0.10f,0.18f,0.50f),14);
        box_mesh(v3((float)i,3.95f,0.0f),v3(0.08f,0.12f,0.80f),14);
        box_mesh(v3(-5.70f,2.15f,(float)i),v3(0.10f,3.6f,0.12f),14);
    }
    box_mesh(v3(0,3.90f,0),v3(1.7f,0.10f,1.7f),18);
    box_mesh(v3(0,3.82f,0),v3(1.2f,0.06f,1.2f),7);

    if(stage==0){
        add_block(0.0f,2.1f,1.1f,0.9f,1.6f,17);
        add_block(-1.6f,3.6f,0.7f,0.7f,0.8f,16);
    }else if(stage==1){
        add_block(-0.9f,1.4f,1.6f,1.0f,2.0f,17);
        add_block(1.6f,2.9f,1.0f,1.0f,1.2f,16);
        add_block(0.2f,-2.2f,1.0f,1.0f,1.5f,17);
    }else if(stage==2){
        add_block(-1.7f,0.5f,0.8f,3.5f,2.8f,17);
        add_block(1.5f,2.8f,0.9f,2.4f,1.6f,16);
        add_block(0.0f,-3.0f,2.0f,0.8f,1.0f,18);
    }else if(stage==3){
        add_block(-1.8f,2.5f,0.8f,2.1f,1.0f,18);
        add_block(1.5f,-1.6f,0.8f,0.8f,2.6f,17);
        add_block(0.0f,4.0f,2.8f,0.7f,1.1f,16);
    }else if(stage==4){
        add_block(-1.8f,1.0f,0.9f,3.0f,1.7f,17);
        add_block(0.2f,3.0f,2.2f,0.8f,2.5f,18);
        add_block(2.5f,-1.4f,0.8f,0.8f,1.1f,16);
        add_hazard(-0.7f,4.4f);add_hazard(0.3f,4.4f);
    }else if(stage==5){
        add_block(-1.8f,2.0f,0.8f,2.4f,1.8f,17);
        add_block(1.4f,-2.3f,0.8f,2.4f,1.8f,17);
        add_turret(2.9f,0.6f,0.0f);add_turret(-2.8f,-2.6f,1.2f);
        add_hazard(0.0f,4.2f);
    }else if(stage==6){
        add_block(-2.4f,0.5f,1.0f,3.5f,2.3f,17);
        add_block(0.0f,-2.5f,3.5f,0.65f,1.2f,16);
        add_block(2.0f,2.7f,0.8f,2.3f,2.8f,18);
        add_turret(0.0f,3.7f,0.0f);
    }else if(stage==7){
        add_block(-2.5f,1.3f,0.8f,2.8f,2.1f,17);
        add_block(0.0f,2.9f,0.8f,2.8f,2.1f,17);
        add_block(2.5f,-1.4f,0.8f,2.8f,2.1f,17);
        add_hazard(-0.5f,-3.3f);add_hazard(0.5f,-3.3f);
    }else if(stage==8){
        add_block(-2.6f,0.7f,1.1f,1.1f,3.0f,18);
        add_block(0.0f,1.0f,1.1f,1.1f,3.0f,18);
        add_block(2.6f,0.7f,1.1f,1.1f,3.0f,18);
        add_turret(0.0f,-3.0f,0.0f);
        add_hazard(-2.0f,3.2f);add_hazard(2.0f,3.2f);
    }else if(stage==9){
        add_block(-2.0f,0.0f,1.2f,4.0f,2.0f,17);
        add_block(2.0f,0.0f,1.2f,4.0f,2.0f,17);
        add_block(0.0f,-3.5f,3.0f,0.8f,3.0f,18);
        add_turret(0.0f,2.6f,0.0f);
    }else if(stage==10){
        add_block(-2.5f,0.0f,1.0f,4.5f,2.6f,18);
        add_block(2.5f,0.0f,1.0f,4.5f,2.6f,18);
        add_block(0.0f,3.0f,3.0f,0.8f,2.5f,17);
        add_turret(-2.9f,3.4f,0.0f);add_turret(2.9f,3.4f,0.0f);
        add_hazard(0.0f,4.6f);
    }else{
        box_mesh(v3(0,0.5f,-2.6f),v3(2.8f,0.5f,2.8f),18);
        box_mesh(v3(0,1.6f,-2.6f),v3(1.8f,1.6f,1.8f),17);
        octa(v3(0,2.65f,-2.6f),0.92f,10);octa(v3(0,2.65f,-2.6f),0.52f,7);
        add_turret(-3.0f,1.2f,0.0f);add_turret(3.0f,1.2f,0.0f);
        add_hazard(-1.4f,2.8f);add_hazard(1.4f,2.8f);
    }
    plateX=3.85f;plateZ=4.45f;
    box_mesh(v3(plateX,0.07f,plateZ),v3(1.1f,0.12f,1.1f),doorOpen?12:25);
    box_mesh(v3(plateX,0.14f,plateZ),v3(0.72f,0.04f,0.72f),doorOpen?7:10);
    cubeX=-3.65f;cubeZ=0.1f;cubeHeld=0;cubeVX=cubeVZ=0;
    portals[0].active=portals[1].active=0;
    portals[0].x=-2.55f;portals[0].y=1.8f;portals[0].z=5.59f;portals[0].nx=0;portals[0].nz=-1;
    portals[1].x=5.59f;portals[1].y=1.8f;portals[1].z=2.45f;portals[1].nx=-1;portals[1].nz=0;
    px=0.0f;pz=-0.6f;py=1.58f;yaw=0.0f;pitch=0.0f;vx=vz=vy=0;
    playerHP=3;flashTimer=0;statusLine="FIND THE CUBE";
    staticTriCount=triCount;
}
static void begin_stage(int n){stage=(u8)n;doorOpen=0;build_world();dialogPage=0;dialogTimer=0;gameState=ST_DIALOG;tone(640,5);}
static int blocked(float x,float z){
    int i;
    if(x<-5.58f||x>5.58f||z<-5.58f)return 1;
    if(z>5.58f&&(!doorOpen||af(x)>0.92f))return 1;
    for(i=0;i<blockCount;i++)if(af(x-blocks[i].x)<blocks[i].hx&&af(z-blocks[i].z)<blocks[i].hz)return 1;
    return 0;
}
static void respawn(void){px=0;pz=-0.6f;py=1.58f;vx=vz=vy=0;playerHP=3;statusLine="CHAMBER RESET";tone(130,8);}
static int ray_panel(Portal p,float* hitU){
    float fx=sn(yaw)*cs(pitch),fz=cs(yaw)*cs(pitch),fy=sn(pitch);
    float denom=fx*p.nx+fz*p.nz,t,ix,iz,iy,tx,tz;
    if(af(denom)<0.0001f)return 0;
    t=((p.x-px)*p.nx+(p.z-pz)*p.nz)/denom;
    if(t<0.1f||t>14.0f)return 0;
    ix=px+fx*t;iz=pz+fz*t;iy=py+fy*t;tx=p.nz;tz=-p.nx;
    *hitU=(ix-p.x)*tx+(iz-p.z)*tz;
    return af(*hitU)<1.08f&&iy>p.y-1.22f&&iy<p.y+1.22f;
}
static void fire_portal(int which){
    float u=0;Portal target=portals[which];
    if(ray_panel(target,&u)){
        target.active=1;target.x+=target.nx*0.02f;target.z+=target.nz*0.02f;
        portals[which]=target;statusLine=which==0?"BLUE LINK ESTABLISHED":"AMBER LINK ESTABLISHED";
        tone(which==0?740:510,5);
    }else{statusLine="AIM AT THE MATCHING PANEL";tone(170,2);}
}
static int portal_cross(float ox,float oz,float nx,float nz){
    int i;
    for(i=0;i<2;i++){
        Portal a=portals[i],b=portals[1-i];
        float atx=a.nz,atz=-a.nx,btx=b.nz,btz=-b.nx;
        float d0=(ox-a.x)*a.nx+(oz-a.z)*a.nz;
        float d1=(nx-a.x)*a.nx+(nz-a.z)*a.nz;
        float u=(nx-a.x)*atx+(nz-a.z)*atz;
        float vn,vt,fn,ft,fx,fz;
        if(!a.active||!b.active||d0<PLAYER_R+0.04f||d1>PLAYER_R)continue;
        if(af(u)>PORTAL_W-0.12f||py<a.y-PORTAL_H+0.2f||py>a.y+PORTAL_H-0.2f)continue;
        vn=vx*a.nx+vz*a.nz;vt=vx*atx+vz*atz;
        vx=-btx*vt-b.nx*vn;vz=-btz*vt-b.nz*vn;
        fn=sn(yaw)*a.nx+cs(yaw)*a.nz;ft=sn(yaw)*atx+cs(yaw)*atz;
        fx=-btx*ft-b.nx*fn;fz=-btz*ft-b.nz*fn;
        px=b.x-btx*u+b.nx*(PLAYER_R+0.08f);
        pz=b.z-btz*u+b.nz*(PLAYER_R+0.08f);
        {int q,best=0;float bd=-10.0f;for(q=0;q<256;q++){float d=sn((float)q*PI2/256.0f)*fx+cs((float)q*PI2/256.0f)*fz;if(d>bd){bd=d;best=q;}}yaw=(float)best*PI2/256.0f;}
        tone(980,4);return 1;
    }
    return 0;
}
static void rebuild_room_keep_state(void){
    float sx=px,sz=pz,sy0=py,sa=yaw,sp=pitch,svx=vx,svz=vz,svy=vy;
    float scx=cubeX,scz=cubeZ,scvx=cubeVX,scvz=cubeVZ;
    u8 held=cubeHeld,hp=playerHP,fl=flashTimer;
    Portal p0=portals[0],p1=portals[1];
    build_world();
    px=sx;pz=sz;py=sy0;yaw=sa;pitch=sp;vx=svx;vz=svz;vy=svy;
    cubeX=scx;cubeZ=scz;cubeVX=scvx;cubeVZ=scvz;cubeHeld=held;
    playerHP=hp;flashTimer=fl;portals[0]=p0;portals[1]=p1;
}
static void update_cube(void){
    if(cubeHeld){cubeX=px+sn(yaw)*0.72f;cubeZ=pz+cs(yaw)*0.72f;cubeVX=cubeVZ=0;}
    else{
        float nx=cubeX+cubeVX,nz=cubeZ+cubeVZ;
        cubeVX*=0.90f;cubeVZ*=0.90f;
        if(!blocked(nx,nz)){cubeX=nx;cubeZ=nz;}else{cubeVX=0;cubeVZ=0;}
        if(af(cubeX-px)<0.45f&&af(cubeZ-pz)<0.45f){cubeVX+=vx*0.38f;cubeVZ+=vz*0.38f;}
    }
    if(!doorOpen&&af(cubeX-plateX)<0.56f&&af(cubeZ-plateZ)<0.56f){
        doorOpen=1;statusLine="PRESSURE PLATE ACTIVE - EXIT OPEN";tone(900,8);tone(1200,8);
        rebuild_room_keep_state();
    }
}
static void damage_tick(void){
    int i;
    if(assistMode)return;
    for(i=0;i<hazardCount;i++)if(af(px-hazards[i].x)<0.48f&&af(pz-hazards[i].z)<0.48f){respawn();return;}
    if(stage>=5&&stage!=7&&stage!=8&&(tickCount%110)==0){
        float dx=px-sentinelX,dz=pz-sentinelZ;
        if(dx*dx+dz*dz<12.0f){if(playerHP>0)playerHP--;flashTimer=14;tone(200,3);if(playerHP==0)respawn();}
    }
}
static void update_game(u16 k,u16 just){
    float ax=0,az=0,fx=sn(yaw),fz=cs(yaw),ox=px,oz=pz,nx,nz;
    float phase=(float)(tickCount&255u)*PI2/256.0f;
    sentinelX=(stage==11?0.0f:2.9f)+sn(phase)*0.85f;
    sentinelZ=(stage==11?-2.6f:0.6f)+cs(phase)*0.85f;
    if(just&KSTART){gameState=ST_PAUSE;return;}
    if(just&KA)fire_portal(0);
    if(just&KB)fire_portal(1);
    if(k&KLEFT)yaw-=0.035f;
    if(k&KRIGHT)yaw+=0.035f;
    if(k&KUP){ax+=fx*0.0072f;az+=fz*0.0072f;}
    if(k&KDOWN){ax-=fx*0.0048f;az-=fz*0.0048f;}
    if(k&KL){ax+=fz*0.0054f;az-=fx*0.0054f;}
    if(k&KR){ax-=fz*0.0054f;az+=fx*0.0054f;}
    vx=vx*0.91f+ax;vz=vz*0.91f+az;nx=px+vx;nz=pz+vz;
    if(!portal_cross(ox,oz,nx,nz)){if(!blocked(nx,pz))px=nx;else vx=0;if(!blocked(px,nz))pz=nz;else vz=0;}
    if(just&KSEL){
        float dx=cubeX-px,dz=cubeZ-pz;
        if(cubeHeld){cubeHeld=0;cubeVX=vx*0.4f;cubeVZ=vz*0.4f;statusLine="CUBE RELEASED";tone(380,3);}
        else if(dx*dx+dz*dz<2.4f){cubeHeld=1;statusLine="CUBE ACQUIRED";tone(720,4);}
        else statusLine="MOVE CLOSER TO THE CUBE";
    }
    update_cube();damage_tick();
    if(doorOpen&&pz>5.48f&&af(px)<0.95f){gameState=ST_DIALOG;dialogPage=1;dialogTimer=0;statusLine="CHAMBER COMPLETE";tone(1100,10);}
    if(flashTimer)flashTimer--;
}

static void prepare_camera(void){cameraSY=sn(yaw);cameraCY=cs(yaw);cameraSP=sn(pitch);cameraCP=cs(pitch);}
static V3 camera_point(V3 p){
    float dx=p.x-px,dz=p.z-pz;
    float right=dx*cameraCY-dz*cameraSY,forward=dx*cameraSY+dz*cameraCY;
    float up=(p.y-py)*cameraCP-forward*cameraSP;
    float dep=forward*cameraCP+(p.y-py)*cameraSP;
    return v3(right,up,dep);
}
typedef struct {float x,y,z;} SV;
static SV project(V3 p){SV s;float invz=1.0f/p.z;s.x=40.0f+p.x*43.0f*invz;s.y=30.0f-p.y*48.0f*invz;s.z=invz;return s;}
static int edge_fixed(int ax,int ay,int bx,int by,int x,int y){
    return (x-ax)*(by-ay)-(y-ay)*(bx-ax);
}
static void raster_tri(V3 wa,V3 wb,V3 wc,u8 color,u8 cull){
    V3 ca=camera_point(wa),cb=camera_point(wb),cc=camera_point(wc);
    SV a,b,c,t;
    int ax,ay,bx,by,cx,cy,area,x0,x1,y0,y1,x,y;
    int e0row,e1row,e2row,e0,e1,e2,gx,gy,izrow;
    float fgx,fgy,start;
    if(ca.z<0.18f||cb.z<0.18f||cc.z<0.18f)return;
    if(cull){
        float ux=cb.x-ca.x,uy=cb.y-ca.y,uz=cb.z-ca.z;
        float vx0=cc.x-ca.x,vy0=cc.y-ca.y,vz0=cc.z-ca.z;
        float nx=uy*vz0-uz*vy0,ny=uz*vx0-ux*vz0,nz=ux*vy0-uy*vx0;
        float facing=nx*(-ca.x-cb.x-cc.x)+ny*(-ca.y-cb.y-cc.y)+nz*(-ca.z-cb.z-cc.z);
        if(facing<=0.0f)return;
    }
    a=project(ca);b=project(cb);c=project(cc);
    a.x=mx(-W*2.0f,mn(W*3.0f,a.x));a.y=mx(-H*2.0f,mn(H*3.0f,a.y));
    b.x=mx(-W*2.0f,mn(W*3.0f,b.x));b.y=mx(-H*2.0f,mn(H*3.0f,b.y));
    c.x=mx(-W*2.0f,mn(W*3.0f,c.x));c.y=mx(-H*2.0f,mn(H*3.0f,c.y));
    a.x*=16.0f;a.y*=16.0f;b.x*=16.0f;b.y*=16.0f;c.x*=16.0f;c.y*=16.0f;
    ax=(int)a.x;ay=(int)a.y;bx=(int)b.x;by=(int)b.y;cx=(int)c.x;cy=(int)c.y;
    a.z=mx(1.0f,mn(65535.0f,8192.0f*a.z));
    b.z=mx(1.0f,mn(65535.0f,8192.0f*b.z));
    c.z=mx(1.0f,mn(65535.0f,8192.0f*c.z));
    area=edge_fixed(ax,ay,bx,by,cx,cy);
    if(area<0){
        t=b;b=c;c=t;
        {int q=bx;bx=cx;cx=q;q=by;by=cy;cy=q;}
        area=-area;
    }
    if(area<32)return;
    x0=ax;if(bx<x0)x0=bx;if(cx<x0)x0=cx;
    x1=ax;if(bx>x1)x1=bx;if(cx>x1)x1=cx;
    y0=ay;if(by<y0)y0=by;if(cy<y0)y0=cy;
    y1=ay;if(by>y1)y1=by;if(cy>y1)y1=cy;
    x0>>=4;x1>>=4;y0>>=4;y1>>=4;
    if(x0<0)x0=0;if(y0<0)y0=0;
    if(x1>=W)x1=W-1;if(y1>=H)y1=H-1;
    if(x0>x1||y0>y1)return;

    fgx=-(((b.z-a.z)*(float)(cy-ay)-(c.z-a.z)*(float)(by-ay))*16.0f)/(float)area;
    fgy=-(((float)(bx-ax)*(c.z-a.z)-(float)(cx-ax)*(b.z-a.z))*16.0f)/(float)area;
    fgx*=256.0f;fgy*=256.0f;
    if(fgx>2000000.0f)fgx=2000000.0f;
    if(fgx< -2000000.0f)fgx= -2000000.0f;
    if(fgy>2000000.0f)fgy=2000000.0f;
    if(fgy< -2000000.0f)fgy= -2000000.0f;
    gx=(int)fgx;gy=(int)fgy;
    start=a.z*256.0f+(float)gx*(x0+0.5f-(float)ax/16.0f)
                       +(float)gy*(y0+0.5f-(float)ay/16.0f);
    izrow=(int)start;
    e0row=edge_fixed(bx,by,cx,cy,x0*16+8,y0*16+8);
    e1row=edge_fixed(cx,cy,ax,ay,x0*16+8,y0*16+8);
    e2row=edge_fixed(ax,ay,bx,by,x0*16+8,y0*16+8);
    for(y=y0;y<=y1;y++){
        int idx=y*W+x0,iz=izrow;
        e0=e0row;e1=e1row;e2=e2row;
        for(x=x0;x<=x1;x++,idx++){
            if(e0>=0&&e1>=0&&e2>=0&&iz>0){
                int zi=iz>>8;
                if(zi>65535)zi=65535;
                if(zi>depthBuffer[idx]){depthBuffer[idx]=(u16)zi;pixels[idx]=color;}
            }
            e0+=16*(cy-by);e1+=16*(ay-cy);e2+=16*(by-ay);
            iz+=gx;
        }
        e0row-=16*(cx-bx);e1row-=16*(ax-cx);e2row-=16*(bx-ax);
        izrow+=gy;
    }
}
static void render_triangles(void){
    int i;prepare_camera();memset(depthBuffer,0,sizeof(depthBuffer));fill(1);
    for(i=0;i<H;i++){int x;u8 c=i<34?(u8)(i<18?1:2):(u8)(i>61?3:4);for(x=0;x<W;x++)pixels[i*W+x]=c;}
    for(i=0;i<triCount;i++)raster_tri(tris[i].a,tris[i].b,tris[i].c,tris[i].color,tris[i].cull);
}
static void add_dynamic_models(void){
    float ex,ez;
    triCount=staticTriCount;
    add_cube_model();add_portal_frame(portals[0],8);add_portal_frame(portals[1],10);
    if(stage>=5&&stage!=7&&stage!=8){
        ex=sentinelX;ez=sentinelZ;
        box_mesh(v3(ex,0.3f,ez),v3(0.95f,0.25f,0.95f),18);
        octa(v3(ex,1.3f,ez),0.58f,18);octa(v3(ex,1.38f,ez+0.30f),0.13f,10);
        if((tickCount%80)<30)box_mesh(v3((ex+px)*0.5f,1.25f,(ez+pz)*0.5f),v3(0.045f,0.045f,mn(5.0f,af(pz-ez)+af(px-ex))),20);
    }
    if(stage==11){octa(v3(0,2.65f,-2.6f),0.98f,(u8)((tickCount/8)%2?10:7));}
    add_player_device();
}
static void update_objective(void){
    float dx,dz,side;
    if(!portals[0].active){
        dx=portals[0].x-px;dz=portals[0].z-pz;side=dx*cy()-dz*sy();
        objectiveLine=side>0.35f?"A BLUE PANEL - TURN RIGHT":(side< -0.35f?"A BLUE PANEL - TURN LEFT":"A BLUE PANEL - LOOK UP");
    }else if(!portals[1].active){
        dx=portals[1].x-px;dz=portals[1].z-pz;side=dx*cy()-dz*sy();
        objectiveLine=side>0.35f?"B AMBER PANEL - TURN RIGHT":(side< -0.35f?"B AMBER PANEL - TURN LEFT":"B AMBER PANEL - LOOK UP");
    }else if(doorOpen)objectiveLine="EXIT THROUGH OPEN DOOR";
    else if(cubeHeld)objectiveLine="CARRY CUBE TO GREEN PLATE";
    else objectiveLine="SELECT NEAR CUBE - MOVE TO PLATE";
}
static void hud(void){
    float bu=0,au=0;
    int blueAim=!portals[0].active&&ray_panel(portals[0],&bu);
    int amberAim=!portals[1].active&&ray_panel(portals[1],&au);
    rect(0,0,120,9,15);text(2,2,stageNames[stage],7);
    text(2,11,"ECHO",23);
    rect(23,12,3,3,playerHP>=1?10:15);
    rect(28,12,3,3,playerHP>=2?10:15);
    rect(33,12,3,3,playerHP>=3?10:15);
    rect(91,11,5,3,portals[0].active?8:6);
    rect(98,11,5,3,portals[1].active?10:6);
    if(assistMode)text(78,2,"ASSIST",12);
    text(2,61,objectiveLine,14);
    rect(0,71,120,9,15);text(2,73,statusLine,7);
    {u8 cross=blueAim?9:(amberAim?10:7);put(58,39,cross);put(60,39,cross);put(59,38,cross);put(59,40,cross);}
    if(flashTimer){rect(0,0,120,1,10);rect(0,79,120,1,10);}
}
static void draw_game(void){add_dynamic_models();render_triangles();update_objective();hud();}
static void draw_title(void){
    int i;fill(1);for(i=0;i<80;i++)rect(0,i,120,1,(u8)(i%8<4?1:2));
    rect(10,10,100,52,15);rect(12,12,96,48,5);rect(17,17,86,37,1);
    rect(21,22,8,27,8);rect(23,24,4,23,23);rect(91,22,8,27,10);rect(93,24,4,23,22);
    text(38,22,"APERTURE",7);text(39,31,"ADVANCE",7);text(26,45,"A 3D PORTAL ADVENTURE",14);
    text(22,65,"START - BEGIN TESTING",23);text(30,73,"GBA ORIGINAL STORY",7);
}
static void draw_dialog(void){
    fill(1);
    rect(4,5,112,68,15);rect(6,7,108,64,5);
    rect(10,12,100,25,1);
    rect(17,17,5,14,8);rect(98,17,5,14,10);
    text(27,12,stageNames[stage],7);
    text(28,24,"AURA TESTING DIVISION",14);
    rect(9,42,102,25,1);
    text(12,45,dialogueSpeaker[stage],7);
    if(dialogPage==0)text(12,53,storyIntro[stage],23);
    else text(12,53,storyOutro[stage],23);
    text(12,63,"A / B / START",14);
    rect(5,76,110,2,dialogPage==0?8:10);
}
static void draw_pause(void){
    fill(1);rect(12,10,96,60,15);rect(14,12,92,56,5);
    text(36,19,"PAUSED",7);
    text(20,32,"START RESUME",23);
    text(20,42,"A RESTART CHAMBER",14);
    text(20,52,assistMode?"B ASSIST: ON":"B ASSIST: OFF",assistMode?12:7);
    text(20,62,"D-PAD MOVE  L/R STRAFE",7);
}
static void draw_win(void){
    fill(1);rect(8,12,104,56,15);rect(10,14,100,52,5);
    text(29,22,"TESTS COMPLETE",7);text(20,33,"AURA-9 CONTROL LOST",10);
    text(18,43,"THE SURFACE IS OPEN",23);text(16,55,"ECHO: I AM FREE.",14);text(20,73,"START - REPLAY",7);
}
static void present(void){
    static u8 page=0;volatile u8*dst;int x,y;page^=1;dst=VRAM+(page?0xA000:0);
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
    stage=0;doorOpen=0;build_world();gameState=ST_TITLE;
    for(;;){
        k=keys_now();j=key_pressed(k);tickCount++;
        if(gameState==ST_TITLE){if(j&(KSTART|KA|KB|KSEL)||++titleTimer>=180)begin_stage(0);draw_title();}
        else if(gameState==ST_DIALOG){
            if(dialogTimer<240)dialogTimer++;
            if((j&(KSEL|KSTART|KA|KB))||dialogTimer>=240){
                if(dialogPage==0){gameState=ST_GAME;statusLine="FIND THE CUBE";tone(780,4);}
                else if(stage>=11){gameState=ST_WIN;tone(1200,12);}
                else begin_stage(stage+1);
            }
            draw_dialog();
        }else if(gameState==ST_GAME){
            update_game(k,j);
            if((tickCount&1u)==0)draw_game();
        }
        else if(gameState==ST_PAUSE){
            if(j&KSTART)gameState=ST_GAME;
            if(j&KA){build_world();gameState=ST_GAME;statusLine="CHAMBER RESTARTED";}
            if(j&KB){assistMode^=1;statusLine=assistMode?"STORY ASSIST ON":"STORY ASSIST OFF";}
            draw_pause();
        }
        else{if(j&KSTART)begin_stage(0);draw_win();}
        present();oldKeys=k;
    }
    return 0;
}
