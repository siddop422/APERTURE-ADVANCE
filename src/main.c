#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef int16_t s16;
typedef int32_t s32;

#define SCREEN_W 120
#define SCREEN_H 80
#define MAP_W 16
#define MAP_H 16
#define PI_F 3.14159265f
#define PLAYER_RADIUS 0.18f
#define PORTAL_HALF 0.36f

#define REG_DISPCNT (*(volatile u16*)0x04000000)
#define REG_VCOUNT  (*(volatile u16*)0x04000006)
#define REG_KEYINPUT (*(volatile u16*)0x04000130)
#define REG_SOUNDCNT_L (*(volatile u16*)0x04000080)
#define REG_SOUNDCNT_X (*(volatile u16*)0x04000084)
#define REG_SOUND1CNT_L (*(volatile u16*)0x04000060)
#define REG_SOUND1CNT_H (*(volatile u16*)0x04000062)
#define REG_SOUND1CNT_X (*(volatile u16*)0x04000064)
#define VRAM ((volatile u8*)0x06000000)
#define BG_PALETTE ((volatile u16*)0x05000000)

#define KEY_A      0x0001
#define KEY_B      0x0002
#define KEY_SELECT 0x0004
#define KEY_START  0x0008
#define KEY_RIGHT  0x0010
#define KEY_LEFT   0x0020
#define KEY_UP     0x0040
#define KEY_DOWN   0x0080
#define KEY_R      0x0100
#define KEY_L      0x0200

#define STATE_TITLE 0
#define STATE_GAME  1
#define STATE_PAUSE 2
#define STATE_WIN   3

typedef struct {
    float dist;
    float hitX, hitY;
    float wallU;
    int mapX, mapY;
    int side;
    int tile;
    int nx, ny;
} RayHit;

typedef struct {
    float x, y;
    int nx, ny;
    u8 active;
} Portal;

typedef struct {
    RayHit hit;
    float entryDist;
    float portalOffset;
    int through;
    int portalIndex;
} SceneHit;

static const s16 SIN_Q14[65] = {
     0,402,804,1205,1606,2006,2404,2801,3196,3590,3981,4370,4756,
     5139,5520,5897,6270,6639,7005,7366,7723,8076,8423,8765,9102,
     9434,9760,10080,10394,10702,11003,11297,11585,11866,12140,
     12406,12665,12916,13160,13395,13623,13842,14053,14256,14449,
     14635,14811,14978,15137,15286,15426,15557,15679,15791,15893,
     15986,16069,16143,16207,16261,16305,16340,16364,16379,16384
};

static const u8 FONT[45][5] = {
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

static u8 frame[SCREEN_W * SCREEN_H];
static float zBuffer[SCREEN_W];
static u8 world[MAP_H][MAP_W];
static u8 hazards[MAP_H][MAP_W];
static Portal portals[2];
static float playerX, playerY, velocityX, velocityY;
static float cubeX, cubeY, cubeVX, cubeVY;
static float plateX, plateY;
static u8 angle;
static u8 cubeHeld;
static u8 doorOpen;
static u8 currentLevel;
static u8 gameState;
static u16 previousKeys;
static const char* statusText = "FIND THE ENERGY CUBE";

static float absf1(float v) { return v < 0.0f ? -v : v; }
static float minf1(float a, float b) { return a < b ? a : b; }
static float maxf1(float a, float b) { return a > b ? a : b; }
static float clampf1(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static s16 sin_q14(u8 a) {
    u8 q = a >> 6;
    u8 i = a & 63;
    if (q == 0) return SIN_Q14[i];
    if (q == 1) return SIN_Q14[64 - i];
    if (q == 2) return (s16)-SIN_Q14[i];
    return (s16)-SIN_Q14[64 - i];
}

static float sin_a(u8 a) { return (float)sin_q14(a) / 16384.0f; }
static float cos_a(u8 a) { return sin_a((u8)(a + 64)); }

static int get_cell(int x, int y) {
    if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) return 1;
    if (world[y][x] == 3 && doorOpen) return 0;
    return world[y][x];
}

static int solid_at(float x, float y) {
    return get_cell((int)x, (int)y) != 0;
}

static void sound_tone(int hz, int frames) {
    u16 period;
    volatile int i;
    if (hz < 80) hz = 80;
    if (hz > 1800) hz = 1800;
    period = (u16)(2048 - (131072 / hz));
    REG_SOUND1CNT_L = 0x00F0;
    REG_SOUND1CNT_H = 0x0080;
    REG_SOUND1CNT_X = (u16)(0x8000 | period);
    for (i = 0; i < frames * 350; ++i) { }
    REG_SOUND1CNT_X = 0;
}

static void sound_init(void) {
    REG_SOUNDCNT_X = 0x0080;
    REG_SOUNDCNT_L = 0x1177;
}

static void set_palette(void) {
    int i;
    for (i = 0; i < 256; ++i) BG_PALETTE[i] = 0;
    BG_PALETTE[0]  = 0x0000;
    BG_PALETTE[1]  = 0x0429;
    BG_PALETTE[2]  = 0x0C52;
    BG_PALETTE[3]  = 0x14A5;
    BG_PALETTE[4]  = 0x0C63;
    BG_PALETTE[5]  = 0x5294;
    BG_PALETTE[6]  = 0x4210;
    BG_PALETTE[7]  = 0x7FFF;
    BG_PALETTE[8]  = 0x7E3F;
    BG_PALETTE[9]  = 0x7F1F;
    BG_PALETTE[10] = 0x03FF;
    BG_PALETTE[11] = 0x27FF;
    BG_PALETTE[12] = 0x001F;
    BG_PALETTE[13] = 0x03E0;
    BG_PALETTE[14] = 0x02BF;
    BG_PALETTE[15] = 0x0010;
    BG_PALETTE[16] = 0x03EF;
    BG_PALETTE[17] = 0x2FE0;
    BG_PALETTE[18] = 0x421F;
    BG_PALETTE[19] = 0x7C00;
    BG_PALETTE[20] = 0x5A00;
    BG_PALETTE[21] = 0x2D08;
    BG_PALETTE[22] = 0x1CE7;
    BG_PALETTE[23] = 0x7FFF;
    BG_PALETTE[24] = 0x56B5;
    BG_PALETTE[25] = 0x2529;
}

static void put_pixel(int x, int y, u8 color) {
    if ((unsigned)x < SCREEN_W && (unsigned)y < SCREEN_H)
        frame[y * SCREEN_W + x] = color;
}

static void fill_frame(u8 color) {
    int i;
    for (i = 0; i < SCREEN_W * SCREEN_H; ++i) frame[i] = color;
}

static void rect(int x, int y, int w, int h, u8 color) {
    int xx, yy;
    for (yy = y; yy < y + h; ++yy)
        for (xx = x; xx < x + w; ++xx)
            put_pixel(xx, yy, color);
}

static const u8* glyph_for(char c) {
    static const u8 blank[5] = {0,0,0,0,0};
    int n;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= '0' && c <= '9') return FONT[(int)(c - '0')];
    if (c >= 'A' && c <= 'Z') return FONT[10 + (int)(c - 'A')];
    if (c == '-') n = 36;
    else if (c == ':') n = 37;
    else if (c == '.') n = 38;
    else if (c == '!') n = 39;
    else if (c == '/') n = 40;
    else if (c == '?') n = 41;
    else if (c == '=') n = 42;
    else if (c == '#') n = 43;
    else if (c == '_') n = 44;
    else return blank;
    return FONT[n];
}

static void text(int x, int y, const char* s, u8 color) {
    int ox = x, row, col;
    while (*s) {
        const u8* g;
        if (*s == '\n') { y += 7; x = ox; ++s; continue; }
        g = glyph_for(*s++);
        for (row = 0; row < 5; ++row)
            for (col = 0; col < 3; ++col)
                if (g[row] & (1 << (2 - col))) put_pixel(x + col, y + row, color);
        x += 4;
    }
}

static void present(void) {
    static u8 page = 0;
    volatile u8* dst;
    int x, y;
    page ^= 1;
    dst = VRAM + (page ? 0xA000 : 0);
    for (y = 0; y < SCREEN_H; ++y) {
        volatile u8* row0 = dst + (y * 2) * 240;
        volatile u8* row1 = row0 + 240;
        const u8* src = frame + y * SCREEN_W;
        for (x = 0; x < SCREEN_W; ++x) {
            u8 c = src[x];
            row0[x * 2] = c;
            row0[x * 2 + 1] = c;
            row1[x * 2] = c;
            row1[x * 2 + 1] = c;
        }
    }
    while (REG_VCOUNT >= 160) { }
    while (REG_VCOUNT < 160) { }
    REG_DISPCNT = (u16)(0x0404 | (page ? 0x0010 : 0));
}

static u16 read_keys(void) { return (u16)(~REG_KEYINPUT) & 0x03FF; }
static u16 pressed(u16 keys) { return (u16)(keys & ~previousKeys); }

static RayHit cast_ray(float ox, float oy, float rdx, float rdy) {
    RayHit h;
    int mapX = (int)ox, mapY = (int)oy;
    int stepX, stepY, guard = 0;
    float deltaX = (rdx == 0.0f) ? 100000.0f : absf1(1.0f / rdx);
    float deltaY = (rdy == 0.0f) ? 100000.0f : absf1(1.0f / rdy);
    float sideX, sideY, dist;
    int side = 0, tile = 1;

    if (rdx < 0.0f) { stepX = -1; sideX = (ox - (float)mapX) * deltaX; }
    else { stepX = 1; sideX = ((float)mapX + 1.0f - ox) * deltaX; }
    if (rdy < 0.0f) { stepY = -1; sideY = (oy - (float)mapY) * deltaY; }
    else { stepY = 1; sideY = ((float)mapY + 1.0f - oy) * deltaY; }

    while (guard++ < 40) {
        if (sideX < sideY) {
            sideX += deltaX;
            mapX += stepX;
            side = 0;
        } else {
            sideY += deltaY;
            mapY += stepY;
            side = 1;
        }
        tile = get_cell(mapX, mapY);
        if (tile != 0) break;
    }

    if (side == 0) dist = ((float)mapX - ox + (1.0f - (float)stepX) * 0.5f) / (rdx == 0.0f ? 0.0001f : rdx);
    else dist = ((float)mapY - oy + (1.0f - (float)stepY) * 0.5f) / (rdy == 0.0f ? 0.0001f : rdy);
    if (dist < 0.03f) dist = 0.03f;

    h.dist = dist;
    h.hitX = ox + rdx * dist;
    h.hitY = oy + rdy * dist;
    h.mapX = mapX;
    h.mapY = mapY;
    h.side = side;
    h.tile = tile;
    h.nx = side == 0 ? -stepX : 0;
    h.ny = side == 1 ? -stepY : 0;
    h.wallU = side == 0 ? h.hitY - (float)(int)h.hitY : h.hitX - (float)(int)h.hitX;
    return h;
}

static int portal_match(const RayHit* h, int* index, float* offset) {
    int i;
    if (h->tile != 2) return 0;
    for (i = 0; i < 2; ++i) {
        float tx, ty, d;
        if (!portals[i].active || portals[i].nx != h->nx || portals[i].ny != h->ny) continue;
        tx = (float)-portals[i].ny;
        ty = (float)portals[i].nx;
        d = (h->hitX - portals[i].x) * tx + (h->hitY - portals[i].y) * ty;
        if (absf1(d) <= PORTAL_HALF) {
            *index = i;
            *offset = d;
            return 1;
        }
    }
    return 0;
}

static SceneHit trace_scene(float ox, float oy, float rdx, float rdy) {
    SceneHit out;
    RayHit first = cast_ray(ox, oy, rdx, rdy);
    int i = -1;
    float off = 0.0f;
    out.hit = first;
    out.entryDist = first.dist;
    out.portalOffset = 0.0f;
    out.through = 0;
    out.portalIndex = -1;

    if (portal_match(&first, &i, &off) && portals[1 - i].active) {
        Portal* a = &portals[i];
        Portal* b = &portals[1 - i];
        float atx = (float)-a->ny, aty = (float)a->nx;
        float btx = (float)-b->ny, bty = (float)b->nx;
        float vn = rdx * (float)a->nx + rdy * (float)a->ny;
        float vt = rdx * atx + rdy * aty;
        float outX = b->x + btx * off + (float)b->nx * 0.035f;
        float outY = b->y + bty * off + (float)b->ny * 0.035f;
        float outDX = btx * vt - (float)b->nx * vn;
        float outDY = bty * vt - (float)b->ny * vn;
        RayHit second = cast_ray(outX, outY, outDX, outDY);
        second.dist += first.dist;
        out.hit = second;
        out.through = 1;
        out.portalIndex = i;
        out.portalOffset = off;
    } else if (portal_match(&first, &i, &off)) {
        out.portalIndex = i;
        out.portalOffset = off;
    }
    return out;
}

static int find_angle(float dx, float dy) {
    int i, best = 0;
    float bestDot = -1000.0f;
    for (i = 0; i < 256; ++i) {
        float d = dx * cos_a((u8)i) + dy * sin_a((u8)i);
        if (d > bestDot) { bestDot = d; best = i; }
    }
    return best;
}

static int try_portal_cross(float oldX, float oldY, float newX, float newY) {
    int i;
    for (i = 0; i < 2; ++i) {
        Portal* a = &portals[i];
        Portal* b = &portals[1 - i];
        float tx, ty, d0, d1, s, vn, vt;
        float btx, bty, ndx, ndy;
        if (!a->active || !b->active) continue;
        tx = (float)-a->ny;
        ty = (float)a->nx;
        d0 = (oldX - a->x) * a->nx + (oldY - a->y) * a->ny;
        d1 = (newX - a->x) * a->nx + (newY - a->y) * a->ny;
        if (!(d0 > PLAYER_RADIUS && d1 <= PLAYER_RADIUS)) continue;
        s = (newX - a->x) * tx + (newY - a->y) * ty;
        if (absf1(s) > PORTAL_HALF - 0.10f) continue;

        btx = (float)-b->ny;
        bty = (float)b->nx;
        vn = velocityX * a->nx + velocityY * a->ny;
        vt = velocityX * tx + velocityY * ty;
        velocityX = btx * vt - b->nx * vn;
        velocityY = bty * vt - b->ny * vn;

        ndx = cos_a(angle) * tx + sin_a(angle) * ty;
        ndy = cos_a(angle) * a->nx + sin_a(angle) * a->ny;
        /* Recompute the transformed facing vector with the portal basis. */
        {
            float inDx = cos_a(angle), inDy = sin_a(angle);
            float fvn = inDx * a->nx + inDy * a->ny;
            float fvt = inDx * tx + inDy * ty;
            ndx = btx * fvt - b->nx * fvn;
            ndy = bty * fvt - b->ny * fvn;
        }
        playerX = b->x + btx * s + b->nx * (PLAYER_RADIUS + 0.06f);
        playerY = b->y + bty * s + b->ny * (PLAYER_RADIUS + 0.06f);
        angle = (u8)find_angle(ndx, ndy);
        sound_tone(920, 4);
        return 1;
    }
    return 0;
}

static void place_portal(int which) {
    float dx = cos_a(angle), dy = sin_a(angle);
    RayHit h = cast_ray(playerX, playerY, dx, dy);
    Portal p;
    int nx, ny;
    if (h.tile != 2) {
        statusText = "AIM AT GREEN PANELS";
        sound_tone(180, 2);
        return;
    }
    nx = h.nx;
    ny = h.ny;
    if (get_cell(h.mapX + nx, h.mapY + ny) != 0) {
        statusText = "PANEL BLOCKED";
        sound_tone(180, 2);
        return;
    }
    p.nx = nx;
    p.ny = ny;
    p.active = 1;
    if (h.side == 0) {
        p.x = (float)h.mapX + (nx < 0 ? 0.0f : 1.0f);
        p.y = clampf1(h.hitY, (float)h.mapY + 0.40f, (float)h.mapY + 0.60f);
    } else {
        p.y = (float)h.mapY + (ny < 0 ? 0.0f : 1.0f);
        p.x = clampf1(h.hitX, (float)h.mapX + 0.40f, (float)h.mapX + 0.60f);
    }
    portals[which] = p;
    statusText = which == 0 ? "BLUE PORTAL SET" : "AMBER PORTAL SET";
    sound_tone(which == 0 ? 620 : 420, 5);
}

static int circle_hits_wall(float x, float y, float r) {
    return solid_at(x - r, y - r) || solid_at(x + r, y - r) ||
           solid_at(x - r, y + r) || solid_at(x + r, y + r);
}

static void load_level(u8 level) {
    int x, y;
    for (y = 0; y < MAP_H; ++y) {
        for (x = 0; x < MAP_W; ++x) {
            world[y][x] = (x == 0 || y == 0 || x == MAP_W - 1 || y == MAP_H - 1) ? 1 : 0;
            hazards[y][x] = 0;
        }
    }

    /* Original Aperture Advance test panels. */
    world[8][0] = 2;
    world[8][15] = 2;
    world[0][8] = 2;
    world[15][5] = 2;
    world[15][11] = 2;
    world[15][8] = 3;

    if (level == 0) {
        world[4][7] = 1;
        world[5][7] = 1;
        world[11][7] = 1;
        world[11][8] = 1;
        world[4][11] = 1;
    } else if (level == 1) {
        for (x = 2; x < 14; ++x) if (x != 8) world[5][x] = 1;
        for (x = 2; x < 14; ++x) if (x != 12) world[10][x] = 1;
        hazards[8][8] = 1;
        hazards[8][9] = 1;
    } else if (level == 2) {
        for (y = 2; y < 14; ++y) if (y != 8) world[y][5] = 1;
        for (y = 1; y < 14; ++y) if (y != 5 && y != 11) world[y][10] = 1;
        hazards[8][8] = 1;
    } else if (level == 3) {
        for (x = 2; x < 14; ++x) if (x != 5 && x != 10) world[6][x] = 1;
        for (x = 2; x < 14; ++x) if (x != 8) world[11][x] = 1;
        world[3][7] = 1;
        world[4][7] = 1;
        hazards[8][6] = 1;
        hazards[8][7] = 1;
        hazards[8][9] = 1;
    } else {
        for (y = 2; y < 13; ++y) if (y != 4 && y != 9) world[y][4] = 1;
        for (y = 2; y < 14; ++y) if (y != 7 && y != 11) world[y][9] = 1;
        for (x = 10; x < 14; ++x) world[5][x] = 1;
        hazards[7][6] = 1;
        hazards[8][6] = 1;
        hazards[9][6] = 1;
        hazards[12][11] = 1;
    }

    /* Portal faces and the exit are kept clear in every chamber. */
    world[8][0] = 2;
    world[8][15] = 2;
    world[0][8] = 2;
    world[15][5] = 2;
    world[15][11] = 2;
    world[15][8] = 3;

    playerX = 2.6f;
    playerY = 8.45f;
    velocityX = velocityY = 0.0f;
    cubeX = 4.4f;
    cubeY = 8.45f;
    cubeVX = cubeVY = 0.0f;
    plateX = 12.4f;
    plateY = 12.5f;
    cubeHeld = 0;
    doorOpen = 0;
    angle = 0;
    portals[0].active = portals[1].active = 0;
    statusText = "FIND THE ENERGY CUBE";
}

static void update_game(u16 keys, u16 just) {
    float dx, dy, ax = 0.0f, ay = 0.0f;
    float oldX, oldY, nextX, nextY;
    if (just & KEY_START) {
        gameState = STATE_PAUSE;
        return;
    }
    if (just & KEY_A) place_portal(0);
    if (just & KEY_B) place_portal(1);

    if (keys & KEY_LEFT) angle = (u8)(angle - 2);
    if (keys & KEY_RIGHT) angle = (u8)(angle + 2);

    dx = cos_a(angle);
    dy = sin_a(angle);
    if (keys & KEY_UP)    { ax += dx * 0.0042f; ay += dy * 0.0042f; }
    if (keys & KEY_DOWN)  { ax -= dx * 0.0035f; ay -= dy * 0.0035f; }
    if (keys & KEY_L)     { ax += dy * 0.0038f; ay -= dx * 0.0038f; }
    if (keys & KEY_R)     { ax -= dy * 0.0038f; ay += dx * 0.0038f; }

    velocityX = velocityX * 0.90f + ax;
    velocityY = velocityY * 0.90f + ay;
    oldX = playerX;
    oldY = playerY;
    nextX = playerX + velocityX;
    nextY = playerY + velocityY;

    if (!try_portal_cross(oldX, oldY, nextX, nextY)) {
        if (!circle_hits_wall(nextX, playerY, PLAYER_RADIUS)) playerX = nextX;
        else velocityX = 0.0f;
        if (!circle_hits_wall(playerX, nextY, PLAYER_RADIUS)) playerY = nextY;
        else velocityY = 0.0f;
    }

    if (hazards[(int)playerY][(int)playerX]) {
        playerX = 2.6f; playerY = 8.45f;
        velocityX = velocityY = 0.0f;
        statusText = "HAZARD RESET - TRY AGAIN";
        sound_tone(140, 8);
    }

    if (just & KEY_SELECT) {
        float qx = cubeX - playerX, qy = cubeY - playerY;
        if (cubeHeld) {
            cubeHeld = 0;
            cubeVX = velocityX * 0.35f;
            cubeVY = velocityY * 0.35f;
            statusText = "CUBE RELEASED";
            sound_tone(360, 3);
        } else if (qx * qx + qy * qy < 2.4f) {
            cubeHeld = 1;
            statusText = "CUBE IN HAND";
            sound_tone(720, 4);
        } else {
            statusText = "MOVE CLOSER TO CUBE";
        }
    }

    if (cubeHeld) {
        float targetX = playerX + dx * 0.78f;
        float targetY = playerY + dy * 0.78f;
        if (!circle_hits_wall(targetX, targetY, 0.18f)) {
            cubeX = targetX;
            cubeY = targetY;
        }
        cubeVX = cubeVY = 0.0f;
    } else {
        float oldCubeX = cubeX, oldCubeY = cubeY;
        cubeVX *= 0.88f;
        cubeVY *= 0.88f;
        if (!circle_hits_wall(cubeX + cubeVX, cubeY, 0.19f)) cubeX += cubeVX;
        else cubeVX = 0.0f;
        if (!circle_hits_wall(cubeX, cubeY + cubeVY, 0.19f)) cubeY += cubeVY;
        else cubeVY = 0.0f;
        if ((cubeX - playerX) * (cubeX - playerX) + (cubeY - playerY) * (cubeY - playerY) < 0.30f) {
            cubeVX += velocityX * 0.55f;
            cubeVY += velocityY * 0.55f;
        }
        if (oldCubeX != cubeX || oldCubeY != cubeY) statusText = "MOVE CUBE TO FLOOR PLATE";
    }

    if (!doorOpen && absf1(cubeX - plateX) < 0.42f && absf1(cubeY - plateY) < 0.42f) {
        doorOpen = 1;
        statusText = "EXIT UNLOCKED - GO!";
        sound_tone(980, 10);
        sound_tone(1240, 8);
    }

    if (doorOpen && playerY > 14.25f && absf1(playerX - 8.0f) < 0.85f) {
        ++currentLevel;
        if (currentLevel >= 5) gameState = STATE_WIN;
        else {
            load_level(currentLevel);
            sound_tone(840, 5);
        }
    }
}

static void draw_wall_pixel(int x, int top, int bottom, const RayHit* h, float dist) {
    int y;
    int base = h->tile == 2 ? 17 : (h->side ? 6 : 5);
    int stripe = ((int)(h->wallU * 12.0f)) & 7;
    if (dist > 8.0f) base = h->tile == 2 ? 13 : 21;
    else if (dist > 5.0f) base = h->tile == 2 ? 17 : 22;
    if (stripe == 0 || stripe == 7) base = h->tile == 2 ? 14 : 7;
    for (y = top; y <= bottom; ++y) {
        u8 c = (u8)base;
        if (((y >> 2) & 1) && stripe == 3) c = (u8)(base == 5 ? 6 : base);
        put_pixel(x, y, c);
    }
}

static void draw_scene_column(int x, float rdx, float rdy) {
    SceneHit s = trace_scene(playerX, playerY, rdx, rdy);
    RayHit* h = &s.hit;
    int y, horizon = SCREEN_H / 2;
    int lineH = (int)((float)SCREEN_H / maxf1(h->dist, 0.08f));
    int top = horizon - lineH / 2;
    int bottom = horizon + lineH / 2;
    int portalHalf = 0;
    int through = s.through;
    int portalIndex = s.portalIndex;

    if (top < 0) top = 0;
    if (bottom >= SCREEN_H) bottom = SCREEN_H - 1;
    zBuffer[x] = s.entryDist;

    for (y = 0; y < SCREEN_H; ++y) {
        u8 bg;
        if (y < horizon) bg = (u8)(y < 17 ? 1 : 2);
        else bg = (u8)(y > 65 ? 4 : 3);
        put_pixel(x, y, bg);
    }

    if (h->tile == 2 && portalIndex >= 0) {
        if (through) {
            int apTop, apBottom;
            int destTop = horizon - lineH / 2;
            int destBottom = horizon + lineH / 2;
            portalHalf = (int)((float)SCREEN_H * 0.95f / maxf1(s.entryDist, 0.25f));
            if (portalHalf > 38) portalHalf = 38;
            apTop = horizon - portalHalf;
            apBottom = horizon + portalHalf;
            if (apTop < 1) apTop = 1;
            if (apBottom > SCREEN_H - 2) apBottom = SCREEN_H - 2;
            for (y = apTop; y <= apBottom; ++y) {
                if (absf1(s.portalOffset) > 0.30f) put_pixel(x, y, portalIndex == 0 ? 9 : 11);
                else if (y >= destTop && y <= destBottom) {
                    u8 c = (u8)(h->side ? 6 : 5);
                    if (h->tile == 2) c = 18;
                    if (h->dist > 8.0f) c = 21;
                    put_pixel(x, y, c);
                } else {
                    put_pixel(x, y, y < horizon ? 2 : 3);
                }
            }
            /* Thin high-energy portal lip. */
            put_pixel(x, apTop, portalIndex == 0 ? 10 : 11);
            put_pixel(x, apBottom, portalIndex == 0 ? 10 : 11);
        } else {
            int half = (int)((float)SCREEN_H * 0.95f / maxf1(s.entryDist, 0.25f));
            int a = horizon - half, b = horizon + half;
            u8 fill = portalIndex == 0 ? 8 : 10;
            if (a < 1) a = 1;
            if (b > SCREEN_H - 2) b = SCREEN_H - 2;
            draw_wall_pixel(x, top, bottom, h, h->dist);
            for (y = a; y <= b; ++y) {
                if (absf1(s.portalOffset) > 0.30f || y == a || y == b) put_pixel(x, y, portalIndex == 0 ? 9 : 11);
                else put_pixel(x, y, fill);
            }
        }
    } else {
        draw_wall_pixel(x, top, bottom, h, h->dist);
        if (h->tile == 2) {
            for (y = top; y <= bottom; ++y) {
                if (((y >> 2) & 1) == 0) put_pixel(x, y, 17);
            }
        }
    }
}

static void draw_sprite_cube(float dx, float dy) {
    float sx = cubeX - playerX, sy = cubeY - playerY;
    float planeX = -dy * 0.66f, planeY = dx * 0.66f;
    float det = planeX * dy - dx * planeY;
    float invDet, tx, ty;
    int screenX, spriteH, spriteW, startX, endX, x, y, top, bottom;
    if (absf1(det) < 0.0001f) return;
    invDet = 1.0f / det;
    tx = invDet * (dy * sx - dx * sy);
    ty = invDet * (-planeY * sx + planeX * sy);
    if (ty <= 0.15f) return;
    screenX = (int)((SCREEN_W / 2.0f) * (1.0f + tx / ty));
    spriteH = (int)(SCREEN_H / ty * 0.78f);
    spriteW = spriteH;
    if (spriteH < 2) spriteH = 2;
    if (spriteW < 2) spriteW = 2;
    top = SCREEN_H / 2 - spriteH / 2;
    bottom = top + spriteH;
    startX = screenX - spriteW / 2;
    endX = screenX + spriteW / 2;
    for (x = startX; x <= endX; ++x) {
        if (x < 0 || x >= SCREEN_W || ty >= zBuffer[x]) continue;
        for (y = top; y <= bottom; ++y) {
            u8 c = 16;
            if (x == startX || x == endX || y == top || y == bottom) c = 7;
            else if (((x + y) & 7) == 0) c = 24;
            else if (x < screenX) c = 25;
            put_pixel(x, y, c);
        }
    }
}

static void draw_plate(float dx, float dy) {
    float sx = plateX - playerX, sy = plateY - playerY;
    float planeX = -dy * 0.66f, planeY = dx * 0.66f;
    float det = planeX * dy - dx * planeY;
    float invDet, tx, ty;
    int screenX, width, y, x, baseY;
    if (absf1(det) < 0.0001f) return;
    invDet = 1.0f / det;
    tx = invDet * (dy * sx - dx * sy);
    ty = invDet * (-planeY * sx + planeX * sy);
    if (ty <= 0.25f) return;
    screenX = (int)((SCREEN_W / 2.0f) * (1.0f + tx / ty));
    width = (int)(SCREEN_H / ty * 0.32f);
    if (width < 2) width = 2;
    baseY = SCREEN_H / 2 + (int)(SCREEN_H / ty * 0.34f);
    for (x = screenX - width; x <= screenX + width; ++x) {
        if (x < 0 || x >= SCREEN_W || ty >= zBuffer[x]) continue;
        for (y = baseY - 2; y <= baseY + 1; ++y) put_pixel(x, y, doorOpen ? 13 : 14);
    }
}

static void draw_minimap(void) {
    int x, y, ox = 100, oy = 4;
    rect(ox - 2, oy - 2, 20, 20, 0);
    for (y = 0; y < MAP_H; ++y) {
        for (x = 0; x < MAP_W; ++x) {
            u8 c = world[y][x] == 2 ? 17 : (world[y][x] == 3 ? (doorOpen ? 13 : 19) : (world[y][x] ? 6 : 1));
            if (hazards[y][x]) c = 19;
            put_pixel(ox + x, oy + y, c);
        }
    }
    put_pixel(ox + (int)plateX, oy + (int)plateY, 14);
    put_pixel(ox + (int)cubeX, oy + (int)cubeY, 16);
    put_pixel(ox + (int)playerX, oy + (int)playerY, 7);
    if (portals[0].active) put_pixel(ox + (int)clampf1(portals[0].x,0,15), oy + (int)clampf1(portals[0].y,0,15), 8);
    if (portals[1].active) put_pixel(ox + (int)clampf1(portals[1].x,0,15), oy + (int)clampf1(portals[1].y,0,15), 10);
}

static void draw_hud(void) {
    rect(0, 0, 98, 9, 15);
    text(3, 2, "FACILITY 09", 7);
    text(59, 2, currentLevel < 9 ? "TEST 0" : "TEST", 7);
    if (currentLevel < 9) {
        put_pixel(83, 3, (u8)(currentLevel + 1));
    }
    draw_minimap();
    rect(0, 71, 120, 9, 15);
    text(3, 73, statusText, 23);
    /* Crosshair */
    put_pixel(58, 39, 7); put_pixel(60, 39, 7);
    put_pixel(59, 38, 7); put_pixel(59, 40, 7);
    if (portals[0].active) { rect(3, 12, 4, 2, 8); }
    if (portals[1].active) { rect(9, 12, 4, 2, 10); }
    if (doorOpen) text(3, 17, "EXIT OPEN", 14);
}

static void render_game(void) {
    int x;
    float dx = cos_a(angle), dy = sin_a(angle);
    float planeX = -dy * 0.66f, planeY = dx * 0.66f;
    for (x = 0; x < SCREEN_W; ++x) {
        float cameraX = 2.0f * (float)x / (float)SCREEN_W - 1.0f;
        float rdx = dx + planeX * cameraX;
        float rdy = dy + planeY * cameraX;
        draw_scene_column(x, rdx, rdy);
    }
    draw_plate(dx, dy);
    if (!cubeHeld) draw_sprite_cube(dx, dy);
    else {
        /* Held cube is shown directly in front of the player. */
        draw_sprite_cube(dx, dy);
    }
    draw_hud();
}

static void draw_title(void) {
    int i;
    fill_frame(1);
    for (i = 0; i < 80; ++i) {
        int y = 10 + i;
        if (y < SCREEN_H) {
            rect(0, y, SCREEN_W, 1, (u8)(i % 4 == 0 ? 2 : 1));
        }
    }
    rect(12, 12, 96, 45, 15);
    rect(14, 14, 92, 41, 6);
    rect(18, 18, 84, 33, 1);
    rect(22, 24, 6, 22, 8);
    rect(92, 24, 6, 22, 10);
    text(34, 21, "APERTURE", 7);
    text(34, 29, "ADVANCE", 23);
    text(28, 43, "PORTAL TEST SYSTEM", 14);
    text(20, 61, "A BLUE  B AMBER", 23);
    text(20, 68, "SELECT CUBE  START", 7);
    text(28, 75, "PRESS START", 10);
}

static void draw_pause(void) {
    render_game();
    rect(24, 28, 72, 25, 15);
    rect(26, 30, 68, 21, 6);
    text(45, 34, "PAUSED", 7);
    text(31, 43, "START RESUME", 23);
}

static void draw_win(void) {
    fill_frame(1);
    rect(12, 17, 96, 46, 15);
    rect(14, 19, 92, 42, 6);
    text(36, 27, "TESTS DONE", 7);
    text(25, 38, "FACILITY 09 CLEAR", 14);
    text(23, 52, "START REPLAY", 23);
}

int main(void) {
    u16 keys, just;
    sound_init();
    set_palette();
    REG_DISPCNT = 0x0404;
    gameState = STATE_TITLE;
    currentLevel = 0;
    load_level(0);

    for (;;) {
        keys = read_keys();
        just = pressed(keys);

        if (gameState == STATE_TITLE) {
            if (just & KEY_START) {
                load_level(0);
                gameState = STATE_GAME;
                sound_tone(760, 5);
            }
            draw_title();
        } else if (gameState == STATE_GAME) {
            update_game(keys, just);
            render_game();
        } else if (gameState == STATE_PAUSE) {
            if (just & KEY_START) gameState = STATE_GAME;
            draw_pause();
        } else {
            if (just & KEY_START) {
                currentLevel = 0;
                load_level(0);
                gameState = STATE_GAME;
            }
            draw_win();
        }

        present();
        previousKeys = keys;
    }
    return 0;
}
