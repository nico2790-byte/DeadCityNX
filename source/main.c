#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <switch.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define RENDER_W 640
#define RENDER_H 360
#define MAP_W 28
#define MAP_H 28
#define TEX_SIZE 64
#define MAX_ZOMBIES 64
#define MAX_PROPS 72

#define RGBA8(r,g,b) (((Uint32)(r)) | ((Uint32)(g) << 8) | ((Uint32)(b) << 16) | (0xFFU << 24))

typedef uint32_t Uint32;
typedef uint8_t Uint8;

typedef struct {
    const char *name;
    int damage;
    int pellets;
    double spread;
    double fireRate;
    double reloadTime;
    int clipSize;
    int maxReserve;
    int autoFire;
    int special;
    Uint8 r, g, b;
} WeaponDef;

#define NUM_WEAPONS 11
const WeaponDef WEAPONS[NUM_WEAPONS] = {
    {"PISTOL",     32,  1, 0.015, 0.24, 1.0, 15,  999, 0, 0, 130, 140, 155},
    {"UZI SMG",    24,  1, 0.045, 0.09, 1.3, 32,  256, 1, 0, 58,  66,  76},
    {"SAW-OFF DB", 26,  8, 0.130, 0.35, 1.5, 2,   48,  0, 0, 125, 75,  42},
    {"AK-47",      48,  1, 0.025, 0.12, 1.5, 30,  210, 1, 0, 155, 95,  45},
    {"PUMP SHOT",  30,  8, 0.080, 0.60, 1.7, 8,   64,  0, 0, 80,  86,  94},
    {"50 SNIPER",  220, 1, 0.002, 0.75, 1.8, 5,   40,  0, 1, 68,  98,  72},
    {"AUTO SHOT",  28,  7, 0.095, 0.22, 1.8, 12,  96,  1, 0, 52,  58,  66},
    {"GRENADE LN", 190, 1, 0.015, 0.85, 1.9, 6,   36,  0, 2, 88,  105, 62},
    {"HEAVY LMG",  58,  1, 0.038, 0.10, 2.2, 100, 400, 1, 0, 72,  78,  88},
    {"MINIGUN",    44,  1, 0.055, 0.05, 2.5, 250, 750, 1, 0, 48,  54,  64},
    {"RAILGUN",    450, 1, 0.001, 0.90, 2.0, 4,   32,  0, 1, 45,  175, 220}
};

typedef struct { int id, clip, reserve; } WeaponSlot;
typedef struct { double x, y; int type, weaponOffer, cost; double timer; } Prop;
typedef struct { double x, y; int variant, hp, maxHp; double speed; int alive, hurtTimer; double attackCooldown; } Zombie;

int worldMap[MAP_W][MAP_H];
Uint32 textures[6][TEX_SIZE * TEX_SIZE]; // 1:Skyscraper, 2:Condo, 3:Concrete, 4:Exit, 5:Asphalt Road
double zBuffer[RENDER_W];
Uint32 lowResBuf[RENDER_W * RENDER_H];

Zombie zombies[MAX_ZOMBIES];
Prop props[MAX_PROPS];
int numZombies = 0, numProps = 0;

double posX, posY, dirX, dirY, planeX, planeY;
double exitX = 24.5, exitY = 24.5;
double startDistToExit = 25.0;
double hp = 100.0, maxHp = 100.0, armor = 25.0, maxArmor = 100.0;
double regenDelay = 0.0;
int cash = 200, level = 1, boughtWeaponThisLevel = 0;

WeaponSlot slots[2];
int activeSlot = 0;
double fireCooldown = 0.0, reloadTimer = 0.0, dropNotifyTimer = 0.0;
int muzzleFlash = 0, hurtFlash = 0, explosionFlash = 0;
int beamEffect = 0, beamColorType = 0;
double weaponBob = 0.0;

Uint32 *fbPtr = NULL;
u32 fbStride = 0;

Uint32 shade_color(Uint32 col, double factor) {
    if (factor >= 1.0) return col;
    if (factor < 0.08) factor = 0.08;
    Uint8 r = (Uint8)((col & 0xFF) * factor);
    Uint8 g = (Uint8)(((col >> 8) & 0xFF) * factor);
    Uint8 b = (Uint8)(((col >> 16) & 0xFF) * factor);
    return RGBA8(r, g, b);
}

void fill_rect(int x, int y, int w, int h, Uint32 col) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    for (int row = y; row < y + h; row++) {
        Uint32 *dst = &fbPtr[row * fbStride + x];
        for (int c = 0; c < w; c++) dst[c] = col;
    }
}

void draw_line(int x0, int y0, int x1, int y1, Uint32 col) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;
    while (1) {
        if (x0 >= 0 && x0 < SCREEN_W && y0 >= 0 && y0 < SCREEN_H) fbPtr[y0 * fbStride + x0] = col;
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void draw_rect_outline(int x, int y, int w, int h, int thick, Uint32 col) {
    fill_rect(x, y, w, thick, col);
    fill_rect(x, y + h - thick, w, thick, col);
    fill_rect(x, y, thick, h, col);
    fill_rect(x + w - thick, y, thick, h, col);
}

const Uint8 FONT5X7[][5] = {
    {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00}, {0x42,0x61,0x51,0x49,0x46},
    {0x21,0x41,0x45,0x4B,0x31}, {0x18,0x14,0x12,0x7F,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03}, {0x36,0x49,0x49,0x49,0x36},
    {0x06,0x49,0x49,0x29,0x1E}, {0x24,0x2A,0x7F,0x2A,0x12}, {0x60,0x18,0x06,0x01,0x00},
    {0x08,0x08,0x08,0x08,0x08}, {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36},
    {0x3E,0x41,0x41,0x41,0x22}, {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41},
    {0x7F,0x09,0x09,0x09,0x01}, {0x3E,0x41,0x49,0x49,0x7A}, {0x7F,0x08,0x08,0x08,0x7F},
    {0x00,0x41,0x7F,0x41,0x00}, {0x7F,0x08,0x14,0x22,0x41}, {0x7F,0x40,0x40,0x40,0x40},
    {0x7F,0x02,0x0C,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06}, {0x7F,0x09,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01}, {0x3F,0x40,0x40,0x40,0x3F}, {0x3F,0x40,0x38,0x40,0x3F},
    {0x07,0x08,0x70,0x08,0x07}, {0x61,0x51,0x49,0x45,0x43}, {0x00,0x36,0x36,0x00,0x00},
    {0x08,0x08,0x3E,0x08,0x08}
};

int glyph_index(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    switch (c) {
        case '$': return 10; case '/': return 11; case '-': return 12;
        case 'A': return 13; case 'B': return 14; case 'C': return 15;
        case 'D': return 16; case 'E': return 17; case 'F': return 18;
        case 'G': return 19; case 'H': return 20; case 'I': return 21;
        case 'K': return 22; case 'L': return 23; case 'M': return 24;
        case 'N': return 25; case 'O': return 26; case 'P': return 27;
        case 'R': return 28; case 'S': return 29; case 'T': return 30;
        case 'U': return 31; case 'W': return 32; case 'Y': return 33;
        case 'Z': return 34; case ':': return 35; case '+': return 36;
        default: return -1;
    }
}

void draw_text(int x, int y, int scale, const char *str, Uint32 col) {
    for (int i = 0; str[i]; i++) {
        int idx = glyph_index(str[i]);
        if (idx >= 0) {
            for (int colIdx = 0; colIdx < 5; colIdx++) {
                Uint8 bits = FONT5X7[idx][colIdx];
                for (int row = 0; row < 7; row++) {
                    if (bits & (1 << row)) {
                        fill_rect(x + (colIdx * scale), y + (row * scale), scale, scale, col);
                    }
                }
            }
        }
        x += 6 * scale;
    }
}

// High-detail 64x64 procedural city textures
void generate_textures() {
    for (int y = 0; y < TEX_SIZE; y++) {
        for (int x = 0; x < TEX_SIZE; x++) {
            int grain = ((x * 17 + y * 31) % 13) - 6;

            // 1: Boarded-up Concrete Skyscraper (with recessed windows & diagonal wooden planks)
            int r1 = 58 + grain, g1 = 63 + grain, b1 = 72 + grain;
            if (x % 16 == 0 || y % 16 == 0) { r1 -= 16; g1 -= 16; b1 -= 16; }
            Uint32 c1 = RGBA8(r1, g1, b1);

            int winX = x % 32, winY = y % 32;
            if (winX >= 6 && winX <= 25 && winY >= 5 && winY <= 26) {
                c1 = RGBA8(16, 20, 28); // Deep dark window interior
                if (winX == 6 || winX == 25 || winY == 5 || winY == 26) c1 = RGBA8(38, 42, 50); // Frame
                // Horizontal & angled wooden boards nailed across window
                if ((winY >= 9 && winY <= 12) || (winY >= 19 && winY <= 22) || (abs((winX - 6) - (winY - 6)) <= 1)) {
                    int woodGrain = ((x * 7 + y * 3) % 16) - 8;
                    c1 = RGBA8(132 + woodGrain, 86 + woodGrain, 46 + woodGrain);
                    if ((winX == 8 || winX == 23) && (winY == 10 || winY == 20)) c1 = RGBA8(40, 40, 45); // Nail heads
                }
            }
            textures[1][y * TEX_SIZE + x] = c1;

            // 2: Abandoned Red-Brick Condo (with mortar lines & jagged shattered glass)
            int brickRow = y / 4;
            int brickCol = (x + (brickRow % 2) * 6) / 12;
            int brickShade = ((brickRow * 13 + brickCol * 7) % 18) - 9;
            Uint32 c2 = RGBA8(116 + brickShade, 52 + brickShade / 2, 42 + brickShade / 2);
            if (y % 4 == 0 || (x + (brickRow % 2) * 6) % 12 == 0) {
                c2 = RGBA8(58, 34, 30); // Dark brick mortar
            }
            if (winX >= 8 && winX <= 23 && winY >= 7 && winY <= 25) {
                c2 = RGBA8(14, 16, 22);
                // Jagged broken glass shards around window edges
                if ((winX < 11 || winX > 20 || winY < 10) && ((winX + winY) % 3 == 0)) {
                    c2 = RGBA8(95, 130, 155);
                }
            }
            textures[2][y * TEX_SIZE + x] = c2;

            // 3: Cracked Urban Concrete / Rubble Wall
            int r3 = 76 + grain, g3 = 80 + grain, b3 = 86 + grain;
            if (((x * 3 + y * 5) % 29 == 0) || ((x - y + 64) % 31 == 0)) { r3 -= 25; g3 -= 25; b3 -= 25; }
            textures[3][y * TEX_SIZE + x] = RGBA8(r3, g3, b3);

            // 4: Extraction Safe-House Gate
            Uint32 c4 = (x < 5 || x > 58 || y < 5) ? RGBA8(34, 139, 34) : RGBA8(24, 68, 52);
            if (x > 22 && x < 41 && y > 18 && y < 48) c4 = RGBA8(50, 225, 90);
            textures[4][y * TEX_SIZE + x] = c4;

            // 5: Textured Asphalt Road & Sidewalk Curbs (for floor casting)
            int roadNoise = ((x * 23 + y * 19) % 14) - 7;
            Uint32 c5 = RGBA8(34 + roadNoise, 36 + roadNoise, 40 + roadNoise);
            // Concrete sidewalk edges
            if (x < 8 || x > 55 || y < 8 || y > 55) {
                c5 = RGBA8(62 + roadNoise / 2, 65 + roadNoise / 2, 70 + roadNoise / 2);
            }
            // Dashed yellow center road stripe
            if (x >= 30 && x <= 33 && (y % 32) < 18) {
                c5 = RGBA8(175, 145, 45);
            }
            textures[5][y * TEX_SIZE + x] = c5;
        }
    }
}
// Randomized city block generator so every level has a unique street layout, spawn, and exit
void generate_city_level(int lvl) {
    memset(worldMap, 0, sizeof(worldMap));
    numZombies = 0;
    numProps = 0;
    boughtWeaponThisLevel = 0;

    // Outer city perimeter
    for (int i = 0; i < MAP_W; i++) {
        worldMap[i][0] = 1;
        worldMap[i][MAP_H - 1] = 1;
        worldMap[0][i] = 2;
        worldMap[MAP_W - 1][i] = 2;
    }

    // Pick 1 of 4 corners for Player Spawn, and the opposite corner for the Extraction Beacon
    int corner = (lvl + rand()) % 4;
    int sx = (corner == 0 || corner == 2) ? 3 : (MAP_W - 4);
    int sy = (corner == 0 || corner == 1) ? 3 : (MAP_H - 4);
    int ex = (sx < MAP_W / 2) ? (MAP_W - 4) : 3;
    int ey = (sy < MAP_H / 2) ? (MAP_H - 4) : 3;

    posX = sx + 0.5;
    posY = sy + 0.5;
    exitX = ex + 0.5;
    exitY = ey + 0.5;

    // Aim camera initially toward the center of the city
    double toCenterX = (MAP_W * 0.5) - posX;
    double toCenterY = (MAP_H * 0.5) - posY;
    double len = hypot(toCenterX, toCenterY);
    dirX = toCenterX / len;
    dirY = toCenterY / len;
    planeX = -dirY * 0.66;
    planeY = dirX * 0.66;

    // Generate randomized city buildings (skyscrapers, brick condos, and ruined plazas)
    int numBuildings = 14 + (rand() % 6);
    for (int b = 0; b < numBuildings; b++) {
        int bw = 2 + (rand() % 3); // Width 2..4
        int bh = 2 + (rand() % 3); // Depth 2..4
        int bx = 2 + (rand() % (MAP_W - bw - 4));
        int by = 2 + (rand() % (MAP_H - bh - 4));

        // Keep wide safe-zone plazas clear around Spawn and Extraction Beacon
        if (hypot((bx + bw * 0.5) - posX, (by + bh * 0.5) - posY) < 5.5) continue;
        if (hypot((bx + bw * 0.5) - exitX, (by + bh * 0.5) - exitY) < 4.5) continue;

        int bType = (rand() % 10 < 5) ? 1 : ((rand() % 10 < 8) ? 2 : 3);
        for (int ix = bx; ix < bx + bw; ix++) {
            for (int iy = by; iy < by + bh; iy++) {
                worldMap[ix][iy] = bType;
            }
        }
    }

    // Place Extraction Beacon
    props[numProps++] = (Prop){ exitX, exitY, 1, 0, 0, 0.0 };
    startDistToExit = hypot(exitX - posX, exitY - posY);

    // Progressive L4D2 Weapon Stands ($300 -> $500 -> $750 -> $1000 -> $1250+)
    int standCost = (lvl == 1) ? 300 : (500 + (lvl - 2) * 250);
    int wpnA = 1, wpnB = 2;
    if (lvl == 1)      { wpnA = 1; wpnB = 2; }
    else if (lvl == 2) { wpnA = 3; wpnB = 4; }
    else if (lvl == 3) { wpnA = 5; wpnB = 6; }
    else if (lvl == 4) { wpnA = 7; wpnB = 8; }
    else               { wpnA = 9; wpnB = 10; }

    double offX = (sx < MAP_W / 2) ? 1.8 : -1.8;
    double offY = (sy < MAP_H / 2) ? 1.8 : -1.8;
    props[numProps++] = (Prop){ posX + offX, posY, 2, wpnA, standCost, 0.0 };
    props[numProps++] = (Prop){ posX, posY + offY, 3, wpnB, standCost, 0.0 };

    if (lvl >= 2) {
        int medCost = 100 + (lvl - 2) * 25;
        props[numProps++] = (Prop){ posX + offX, posY + offY, 4, 0, medCost, 0.0 };
    }

    // Exploded burning cars in open streets
    int carCount = 7 + (rand() % 5);
    for (int i = 0; i < carCount && numProps < MAX_PROPS; i++) {
        int cx = 3 + rand() % (MAP_W - 6);
        int cy = 3 + rand() % (MAP_H - 6);
        if (worldMap[cx][cy] == 0 && hypot(cx - posX, cy - posY) > 4.5 && hypot(cx - exitX, cy - exitY) > 3.0) {
            props[numProps++] = (Prop){ cx + 0.5, cy + 0.5, 0, 0, 0, 0.0 };
        }
    }

    // Spawn 4 distinct WW2 Military Zombie classes
    int zCount = 12 + (lvl * 5);
    if (zCount > MAX_ZOMBIES) zCount = MAX_ZOMBIES;
    for (int i = 0; i < zCount; i++) {
        for (int tries = 0; tries < 30; tries++) {
            int zx = 2 + rand() % (MAP_W - 4);
            int zy = 2 + rand() % (MAP_H - 4);
            if (worldMap[zx][zy] == 0 && hypot(zx - posX, zy - posY) > 6.5) {
                Zombie z;
                z.x = zx + 0.5;
                z.y = zy + 0.5;

                int roll = rand() % 100;
                if (lvl == 1) {
                    z.variant = (roll < 60) ? 0 : ((roll < 85) ? 1 : 2);
                } else {
                    if (roll < 40) z.variant = 0;
                    else if (roll < 66) z.variant = 1;
                    else if (roll < 85) z.variant = 2;
                    else z.variant = 3;
                }

                int baseHp = 65 + (lvl - 1) * 35;
                double baseSpd = 1.15 + (lvl * 0.08);
                if (baseSpd > 2.5) baseSpd = 2.5;

                if (z.variant == 0) { z.maxHp = baseHp; z.speed = baseSpd; }
                else if (z.variant == 1) { z.maxHp = (int)(baseHp * 1.25); z.speed = baseSpd * 1.1; }
                else if (z.variant == 2) { z.maxHp = (int)(baseHp * 0.85); z.speed = baseSpd * 1.45; }
                else { z.maxHp = (int)(baseHp * 2.4); z.speed = baseSpd * 0.75; }

                z.hp = z.maxHp;
                z.alive = 1;
                z.hurtTimer = 0;
                z.attackCooldown = 0;
                zombies[numZombies++] = z;
                break;
            }
        }
    }
}

void draw_ww2_zombie(int stripe, int drawStartY, int drawEndY, int spriteHeight, double u, int variant, int hurt, double fog) {
    // 3D cylindrical shading across the zombie body
    double shade = fog * (0.75 + 0.35 * sin(u * 3.14159));

    for (int y = drawStartY; y < drawEndY; y++) {
        if (y < 0 || y >= RENDER_H) continue;
        double v = (double)(y - drawStartY) / spriteHeight;
        Uint32 col = 0;

        if (variant == 0) {
            // 0: WW2 INFANTRY GRUNT (Stahlhelm + Feldgrau Tunic + Webbing)
            if (v > 0.09 && v < 0.20 && u > 0.34 && u < 0.66) {
                col = hurt ? RGBA8(255,255,255) : RGBA8(68,78,66);
                if (v > 0.16 && u > 0.31 && u < 0.69) col = RGBA8(44,52,44); // Helmet brim
            } else if (v >= 0.20 && v < 0.31 && u > 0.39 && u < 0.61) {
                col = hurt ? RGBA8(255,255,255) : RGBA8(92,122,82);
                if (v > 0.22 && v < 0.25 && ((u > 0.42 && u < 0.47) || (u > 0.53 && u < 0.58))) col = RGBA8(255,30,30);
                if (v > 0.27 && v < 0.29 && u > 0.45 && u < 0.55) col = RGBA8(55,25,25); // Mouth
            } else if (v >= 0.31 && v < 0.72 && u > 0.28 && u < 0.72) {
                col = hurt ? RGBA8(255,136,136) : RGBA8(78,90,74);
                if ((u > 0.38 && u < 0.41) || (u > 0.59 && u < 0.62)) col = RGBA8(38,34,30); // Y-straps
                if (v > 0.50 && v < 0.55) col = RGBA8(26,28,30); // Belt
                if (v > 0.50 && v < 0.55 && u > 0.47 && u < 0.53) col = RGBA8(165,170,175); // Buckle
            } else if (v >= 0.72 && v < 0.98 && ((u > 0.33 && u < 0.47) || (u > 0.53 && u < 0.67))) {
                col = (v > 0.84) ? RGBA8(22,22,24) : RGBA8(60,70,58);
            }
        } else if (variant == 1) {
            // 1: WW2 OFFICER (Peaked Visor Cap + Dark Trenchcoat + Red Armband)
            if (v > 0.08 && v < 0.19 && u > 0.32 && u < 0.68) {
                col = hurt ? RGBA8(255,255,255) : RGBA8(42,46,52);
                if (v > 0.14 && v < 0.17 && u > 0.46 && u < 0.54) col = RGBA8(225,200,80); // Gold eagle badge
                if (v >= 0.17) col = RGBA8(15,16,18);
            } else if (v >= 0.19 && v < 0.30 && u > 0.39 && u < 0.61) {
                col = hurt ? RGBA8(255,255,255) : RGBA8(102,126,90);
                if (v > 0.22 && v < 0.25 && ((u > 0.42 && u < 0.47) || (u > 0.53 && u < 0.58))) col = RGBA8(255,45,0);
            } else if (v >= 0.30 && v < 0.83 && u > 0.27 && u < 0.73) {
                col = hurt ? RGBA8(255,136,136) : RGBA8(46,50,56);
                if (u > 0.46 && u < 0.54 && v < 0.46) col = RGBA8(155,30,30); // Collar tab
                if (u > 0.27 && u < 0.35 && v > 0.42 && v < 0.50) col = RGBA8(215,35,35); // Red armband
            } else if (v >= 0.83 && v < 0.98 && ((u > 0.34 && u < 0.47) || (u > 0.53 && u < 0.66))) {
                col = RGBA8(18,19,22);
            }
        } else if (variant == 2) {
            // 2: TRENCH GAS-MASK RUNNER (Brass Goggles + Filter Canister)
            if (v > 0.15 && v < 0.33 && u > 0.36 && u < 0.64) {
                col = hurt ? RGBA8(255,255,255) : RGBA8(64,66,60);
                if (v > 0.21 && v < 0.26 && ((u > 0.40 && u < 0.48) || (u > 0.52 && u < 0.60))) col = RGBA8(255,180,20);
                if (v >= 0.27 && u > 0.44 && u < 0.56) col = RGBA8(98,105,95);
            } else if (v >= 0.33 && v < 0.70 && u > 0.25 && u < 0.75) {
                col = hurt ? RGBA8(255,136,136) : RGBA8(84,76,62);
                if ((u > 0.36 && u < 0.40) || (u > 0.60 && u < 0.64)) col = RGBA8(44,40,34);
            } else if (v >= 0.70 && v < 0.98 && ((u > 0.31 && u < 0.46) || (u > 0.54 && u < 0.69))) {
                col = RGBA8(46,42,36);
            }
        } else {
            // 3: ARMORED WW2 JUGGERNAUT (Steel Visor + Riveted Breastplate)
            if (v > 0.08 && v < 0.28 && u > 0.31 && u < 0.69) {
                col = hurt ? RGBA8(255,255,255) : RGBA8(82,88,98);
                if (v > 0.18 && v < 0.22 && u > 0.38 && u < 0.62) col = RGBA8(255,40,40);
            } else if (v >= 0.28 && v < 0.75 && u > 0.21 && u < 0.79) {
                col = hurt ? RGBA8(255,153,153) : RGBA8(95,104,116);
                if ((u > 0.25 && u < 0.29) || (u > 0.71 && u < 0.75)) col = RGBA8(155,165,180);
                if (v > 0.48 && v < 0.54) col = RGBA8(34,37,42);
            } else if (v >= 0.75 && v < 0.98 && ((u > 0.28 && u < 0.46) || (u > 0.54 && u < 0.72))) {
                col = RGBA8(52,58,66);
            }
        }
        if (col != 0) lowResBuf[y * RENDER_W + stripe] = hurt ? col : shade_color(col, shade);
    }
}

void draw_billboard(double sx, double sy, int kind, int subType, int hurt, u64 tick) {
    double spriteX = sx - posX;
    double spriteY = sy - posY;
    double invDet = 1.0 / (planeX * dirY - dirX * planeY);
    double transformX = invDet * (dirY * spriteX - dirX * spriteY);
    double transformY = invDet * (-planeY * spriteX + planeX * spriteY);
    if (transformY <= 0.2) return;

    double fog = 1.0 - (transformY / 22.0);
    if (fog < 0.18) fog = 0.18;
    if (fog > 1.0) fog = 1.0;

    int spriteScreenX = (int)((RENDER_W / 2) * (1 + transformX / transformY));
    int spriteHeight = abs((int)(RENDER_H / transformY));
    int spriteWidth = spriteHeight;

    int drawStartY = -spriteHeight / 2 + RENDER_H / 2;
    int drawEndY = spriteHeight / 2 + RENDER_H / 2;
    int drawStartX = -spriteWidth / 2 + spriteScreenX;
    int drawEndX = spriteWidth / 2 + spriteScreenX;

    for (int stripe = drawStartX; stripe < drawEndX; stripe++) {
        if (stripe < 0 || stripe >= RENDER_W || transformY >= zBuffer[stripe]) continue;
        double u = (double)(stripe - drawStartX) / spriteWidth;
        if (kind == 0) { draw_ww2_zombie(stripe, drawStartY, drawEndY, spriteHeight, u, subType, hurt, fog); continue; }

        for (int y = drawStartY; y < drawEndY; y++) {
            if (y < 0 || y >= RENDER_H) continue;
            double v = (double)(y - drawStartY) / spriteHeight;
            Uint32 col = 0;

            if (kind == 1) {
                // Detailed Exploded Burning Car
                if (v > 0.56 && v < 0.95 && u > 0.10 && u < 0.90) {
                    if (v < 0.70 && u > 0.24 && u < 0.76) {
                        col = (u > 0.30 && u < 0.46) ? RGBA8(20,24,30) : RGBA8(52,56,62); // Roof + shattered windshield
                    } else {
                        col = ((int)(u * 20 + v * 20) % 3 == 0) ? RGBA8(95,48,28) : RGBA8(58,62,68); // Rusted & scorched body
                    }
                    if (v > 0.80 && ((u > 0.18 && u < 0.34) || (u > 0.66 && u < 0.82))) col = RGBA8(16,16,18); // Tires
                } else if (v > 0.22 && v <= 0.60 && u > 0.26 && u < 0.74) {
                    double flicker = sin((u * 14.0) + (tick * 0.018)) * 0.14;
                    if (v > 0.34 + flicker) col = (v > 0.48) ? RGBA8(255,220,40) : ((v > 0.40) ? RGBA8(255,110,15) : RGBA8(220,40,10));
                }
            } else if (kind == 2) {
                // Glowing Green Extraction Pillar
                if (u > 0.40 && u < 0.60 && v > 0.02 && v < 0.96) {
                    double pulse = 0.75 + 0.25 * sin(tick * 0.01);
                    col = (u > 0.46 && u < 0.54) ? RGBA8(180,255,180) : shade_color(RGBA8(40,245,85), pulse);
                }
            } else if (kind == 3 || kind == 4) {
                // Wooden Crate Weapon Stand + Floating Gun Silhouette
                if (v > 0.62 && v < 0.96 && u > 0.18 && u < 0.82) {
                    col = (v < 0.68 || v > 0.90 || u < 0.24 || u > 0.76) ? RGBA8(145,96,52) : RGBA8(105,68,36);
                } else if (!boughtWeaponThisLevel && v > 0.42 && v < 0.54 && u > 0.24 && u < 0.76) {
                    col = (kind == 3) ? RGBA8(0,235,255) : RGBA8(255,185,20);
                }
            } else if (kind == 5) {
                if (v > 0.62 && v < 0.96 && u > 0.24 && u < 0.76) col = RGBA8(58,74,90);
                else if (v > 0.36 && v < 0.58 && u > 0.36 && u < 0.64) {
                    col = RGBA8(64,169,255);
                    if ((u > 0.46 && u < 0.54) || (v > 0.44 && v < 0.50)) col = RGBA8(255,255,255);
                }
            } else if (kind == 6) {
                double r = hypot(u - 0.5, v - 0.55);
                if (r < 0.38) col = (r < 0.18) ? RGBA8(255,255,170) : ((r < 0.28) ? RGBA8(255,136,0) : RGBA8(255,51,0));
            }
            if (col != 0) lowResBuf[y * RENDER_W + stripe] = (kind == 2 || kind == 6) ? col : shade_color(col, fog);
        }
    }
}
void show_loading_screen(Framebuffer *fb, int nextLvl) {
    char buf[32];
    snprintf(buf, sizeof(buf), "SECTOR %d", nextLvl);

    for (int p = 0; p <= 320; p += 32) {
        u32 strideBytes;
        fbPtr = (Uint32*)framebufferBegin(fb, &strideBytes);
        if (!fbPtr) return;
        fbStride = strideBytes / sizeof(Uint32);

        fill_rect(0, 0, SCREEN_W, SCREEN_H, RGBA8(12, 14, 18));
        draw_text(640 - 95, 300, 4, buf, RGBA8(230, 235, 240));
        fill_rect(640 - 160, 355, 320, 18, RGBA8(45, 50, 60));
        fill_rect(640 - 160, 355, p, 18, RGBA8(50, 220, 110));

        framebufferEnd(fb);
        svcSleepThread(22000000ULL);
    }
}

void reset_player_run() {
    level = 1;
    cash = 200;
    boughtWeaponThisLevel = 0;
    maxHp = 100.0; hp = 100.0;
    armor = 25.0; maxArmor = 100.0;
    slots[0] = (WeaponSlot){ 0, WEAPONS[0].clipSize, 999 };
    slots[1] = (WeaponSlot){ -1, 0, 0 };
    activeSlot = 0;
}

void award_zombie_kill(WeaponSlot *curSlot, const WeaponDef *curWpn) {
    cash += 75;
    if (curSlot->id != 0) {
        curSlot->reserve += 20;
        if (curSlot->reserve > curWpn->maxReserve) {
            curSlot->reserve = curWpn->maxReserve;
        }
        dropNotifyTimer = 1.4;
    }
}

void draw_detailed_viewmodel(int wpnId, int bobX, int bobY, u64 nowMs) {
    // Gloved tactical hand holding the weapon
    fill_rect(640 - 44 + bobX, 625 + bobY, 88, 95, RGBA8(34, 36, 40));
    fill_rect(640 - 38 + bobX, 632 + bobY, 76, 20, RGBA8(52, 56, 62));

    // Weapon lower frame & metallic highlight
    Uint32 baseCol = RGBA8(WEAPONS[wpnId].r, WEAPONS[wpnId].g, WEAPONS[wpnId].b);
    Uint32 hiCol = shade_color(baseCol, 1.35);
    fill_rect(640 - 28 + bobX, 515 + bobY, 56, 135, baseCol);
    fill_rect(640 - 24 + bobX, 518 + bobY, 12, 125, hiCol);

    if (wpnId == 9) {
        // Minigun: Rotating multi-barrel cluster + heat shroud
        int spinOffset = ((nowMs / 40) % 2) * 6;
        fill_rect(640 - 36 + bobX, 510 + bobY, 72, 26, RGBA8(75, 82, 92));
        fill_rect(640 - 30 + bobX + spinOffset, 470 + bobY, 13, 160, RGBA8(35, 39, 46));
        fill_rect(640 + 17 + bobX - spinOffset, 470 + bobY, 13, 160, RGBA8(35, 39, 46));
        fill_rect(640 - 6 + bobX, 462 + bobY, 12, 168, RGBA8(55, 62, 72));
    } else if (wpnId == 10) {
        // Gauss Railgun: Glowing cyan accelerator rails & coils
        fill_rect(640 - 22 + bobX, 470 + bobY, 9, 165, RGBA8(0, 230, 255));
        fill_rect(640 + 13 + bobX, 470 + bobY, 9, 165, RGBA8(0, 230, 255));
        fill_rect(640 - 5 + bobX, 480 + bobY, 10, 145, RGBA8(180, 250, 255));
    } else if (wpnId == 7) {
        // Grenade Launcher: Wide heavy drum & bore
        fill_rect(640 - 40 + bobX, 525 + bobY, 80, 76, RGBA8(44, 52, 38));
        fill_rect(640 - 20 + bobX, 482 + bobY, 40, 150, RGBA8(32, 38, 28));
        fill_rect(640 - 12 + bobX, 482 + bobY, 24, 14, RGBA8(15, 18, 15));
    } else if (wpnId == 5) {
        // .50 Sniper: Long fluted barrel + side optic scope
        fill_rect(640 - 10 + bobX, 450 + bobY, 20, 195, RGBA8(36, 42, 38));
        fill_rect(640 + 16 + bobX, 492 + bobY, 20, 74, RGBA8(24, 26, 30));
        fill_rect(640 + 19 + bobX, 495 + bobY, 14, 8, RGBA8(50, 140, 220));
    } else {
        // Pistol / SMG / Rifle / Shotgun slide & iron sights
        fill_rect(640 - 16 + bobX, 490 + bobY, 32, 150, RGBA8(44, 48, 56));
        fill_rect(640 - 12 + bobX, 492 + bobY, 8, 140, RGBA8(78, 84, 96));
        fill_rect(640 - 3 + bobX, 484 + bobY, 6, 12, RGBA8(25, 28, 32));
        fill_rect(640 - 2 + bobX, 485 + bobY, 4, 4, RGBA8(80, 255, 120)); // Tritium front sight dot
    }
}

int main(int argc, char *argv[]) {
    srand(time(NULL));

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    NWindow *win = nwindowGetDefault();
    nwindowSetDimensions(win, SCREEN_W, SCREEN_H);
    Framebuffer fb;
    if (R_FAILED(framebufferCreate(&fb, win, SCREEN_W, SCREEN_H, PIXEL_FORMAT_RGBA_8888, 2))) return 0;
    framebufferMakeLinear(&fb);

    generate_textures();
    reset_player_run();
    show_loading_screen(&fb, level);
    generate_city_level(level);

    u64 lastTick = armGetSystemTick();
    u64 freq = armGetSystemTickFreq();

    while (appletMainLoop()) {
        u64 nowTick = armGetSystemTick();
        double dt = (double)(nowTick - lastTick) / (double)freq;
        if (dt > 0.05) dt = 0.05;
        lastTick = nowTick;
        u64 nowMs = (nowTick * 1000ULL) / freq;

        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        u64 kHeld = padGetButtons(&pad);
        HidAnalogStickState lStick = padGetStickPos(&pad, 0);
        HidAnalogStickState rStick = padGetStickPos(&pad, 1);

        if (kDown & HidNpadButton_Plus) break;

        double forward = lStick.y / 32768.0;
        double strafe = lStick.x / 32768.0;
        if (kHeld & HidNpadButton_Up)    forward = 1.0;
        if (kHeld & HidNpadButton_Down)  forward = -1.0;
        if (kHeld & HidNpadButton_Left)  strafe = -1.0;
        if (kHeld & HidNpadButton_Right) strafe = 1.0;

        double sprint = ((kHeld & HidNpadButton_L) || (kHeld & HidNpadButton_ZL)) ? 1.55 : 1.0;
        double moveSpeed = 3.5 * sprint * dt;

        double turnInput = rStick.x / 32768.0;
        if (fabs(turnInput) < 0.12) turnInput = 0.0;
        double rotSpeed = -turnInput * 2.8 * dt;

        if (rotSpeed != 0.0) {
            double oldDirX = dirX;
            dirX = dirX * cos(rotSpeed) - dirY * sin(rotSpeed);
            dirY = oldDirX * sin(rotSpeed) + dirY * cos(rotSpeed);
            double oldPlaneX = planeX;
            planeX = planeX * cos(rotSpeed) - planeY * sin(rotSpeed);
            planeY = oldPlaneX * sin(rotSpeed) + planeY * cos(rotSpeed);
        }

        // Fixed Left/Right strafing (+ planeX * strafe)
        double dx = (dirX * forward + planeX * strafe * 0.85) * moveSpeed;
        double dy = (dirY * forward + planeY * strafe * 0.85) * moveSpeed;
        if (worldMap[(int)(posX + dx * 1.6)][(int)posY] == 0) posX += dx;
        if (worldMap[(int)posX][(int)(posY + dy * 1.6)] == 0) posY += dy;
        if (fabs(dx) > 0.001 || fabs(dy) > 0.001) weaponBob += dt * 10.0 * sprint;

        if (regenDelay > 0.0) regenDelay -= dt;
        else if (hp < maxHp) {
            hp += 16.0 * dt;
            if (hp > maxHp) hp = maxHp;
        }

        if (dropNotifyTimer > 0.0) dropNotifyTimer -= dt;
        if (explosionFlash > 0) explosionFlash--;
        if (beamEffect > 0) beamEffect--;

        for (int i = 0; i < numProps; i++) {
            if (props[i].type == 5) {
                props[i].timer -= dt;
                if (props[i].timer <= 0.0) {
                    props[i] = props[numProps - 1];
                    numProps--;
                    i--;
                }
            }
        }

        if ((kDown & HidNpadButton_R) && slots[1].id != -1 && reloadTimer <= 0.0) {
            activeSlot = 1 - activeSlot;
            fireCooldown = 0.15;
        }

        WeaponSlot *curSlot = &slots[activeSlot];
        const WeaponDef *curWpn = &WEAPONS[curSlot->id];

        int nearStandIdx = -1;
        for (int i = 0; i < numProps; i++) {
            if (props[i].type >= 2 && props[i].type <= 4 && hypot(props[i].x - posX, props[i].y - posY) < 1.45) {
                nearStandIdx = i;
                break;
            }
        }

        if (nearStandIdx != -1 && (kDown & HidNpadButton_B)) {
            Prop *st = &props[nearStandIdx];
            if ((st->type == 2 || st->type == 3) && !boughtWeaponThisLevel && cash >= st->cost) {
                cash -= st->cost;
                boughtWeaponThisLevel = 1;
                int wid = st->weaponOffer;
                slots[1] = (WeaponSlot){ wid, WEAPONS[wid].clipSize, WEAPONS[wid].maxReserve };
                activeSlot = 1;
                reloadTimer = 0.0;
                curSlot = &slots[activeSlot];
                curWpn = &WEAPONS[curSlot->id];
            } else if (st->type == 4 && cash >= st->cost && (hp < maxHp || armor < maxArmor)) {
                cash -= st->cost;
                hp = maxHp;
                armor = maxArmor;
            }
        }

        if (fireCooldown > 0.0) fireCooldown -= dt;
        if (muzzleFlash > 0) muzzleFlash--;
        if (hurtFlash > 0) hurtFlash--;

        if (reloadTimer > 0.0) {
            reloadTimer -= dt;
            if (reloadTimer <= 0.0) {
                if (curSlot->id == 0) {
                    curSlot->clip = curWpn->clipSize;
                } else {
                    int needed = curWpn->clipSize - curSlot->clip;
                    int take = (curSlot->reserve < needed) ? curSlot->reserve : needed;
                    curSlot->clip += take;
                    curSlot->reserve -= take;
                }
            }
        } else if (((kDown & HidNpadButton_Y) || (kDown & HidNpadButton_X)) && curSlot->clip < curWpn->clipSize && curSlot->reserve > 0) {
            reloadTimer = curWpn->reloadTime;
        }

        int triggerPulled = curWpn->autoFire ? (kHeld & HidNpadButton_ZR) : (kDown & HidNpadButton_ZR);
        if ((kDown & HidNpadButton_A) && !curWpn->autoFire) triggerPulled = 1;
        if ((kHeld & HidNpadButton_A) && curWpn->autoFire) triggerPulled = 1;

        if (triggerPulled && fireCooldown <= 0.0 && reloadTimer <= 0.0) {
            if (curSlot->clip > 0) {
                curSlot->clip--;
                fireCooldown = curWpn->fireRate;
                muzzleFlash = 3;

                beamEffect = (curSlot->id == 10) ? 5 : ((curSlot->id == 5) ? 4 : 2);
                beamColorType = curSlot->id;

                for (int p = 0; p < curWpn->pellets; p++) {
                    double spreadAngle = (((rand() % 200) - 100) / 100.0) * curWpn->spread;
                    double shotDirX = dirX * cos(spreadAngle) - dirY * sin(spreadAngle);
                    double shotDirY = dirX * sin(spreadAngle) + dirY * cos(spreadAngle);

                    if (curWpn->special == 1) {
                        for (int i = 0; i < numZombies; i++) {
                            if (!zombies[i].alive) continue;
                            double vx = zombies[i].x - posX;
                            double vy = zombies[i].y - posY;
                            double dist = hypot(vx, vy);
                            double dot = (vx * shotDirX + vy * shotDirY) / dist;
                            if (dot > 0.972) {
                                zombies[i].hp -= curWpn->damage;
                                zombies[i].hurtTimer = 5;
                                zombies[i].x += shotDirX * 0.25;
                                zombies[i].y += shotDirY * 0.25;
                                if (zombies[i].hp <= 0 && zombies[i].alive) {
                                    zombies[i].alive = 0;
                                    award_zombie_kill(curSlot, curWpn);
                                }
                            }
                        }
                    } else {
                        int bestIdx = -1;
                        double bestDist = 999.0;
                        for (int i = 0; i < numZombies; i++) {
                            if (!zombies[i].alive) continue;
                            double vx = zombies[i].x - posX;
                            double vy = zombies[i].y - posY;
                            double dist = hypot(vx, vy);
                            double dot = (vx * shotDirX + vy * shotDirY) / dist;
                            if (dot > 0.968 && dist < bestDist) {
                                bestDist = dist;
                                bestIdx = i;
                            }
                        }

                        if (bestIdx != -1) {
                            if (curWpn->special == 2) {
                                double hitX = zombies[bestIdx].x;
                                double hitY = zombies[bestIdx].y;
                                explosionFlash = 4;
                                if (numProps < MAX_PROPS) {
                                    props[numProps++] = (Prop){ hitX, hitY, 5, 0, 0, 0.25 };
                                }
                                for (int j = 0; j < numZombies; j++) {
                                    if (!zombies[j].alive) continue;
                                    double splashDist = hypot(zombies[j].x - hitX, zombies[j].y - hitY);
                                    if (splashDist < 2.8) {
                                        zombies[j].hp -= curWpn->damage;
                                        zombies[j].hurtTimer = 6;
                                        if (zombies[j].hp <= 0 && zombies[j].alive) {
                                            zombies[j].alive = 0;
                                            award_zombie_kill(curSlot, curWpn);
                                        }
                                    }
                                }
                            } else {
                                zombies[bestIdx].hp -= curWpn->damage;
                                zombies[bestIdx].hurtTimer = 4;
                                zombies[bestIdx].x += shotDirX * 0.14;
                                zombies[bestIdx].y += shotDirY * 0.14;
                                if (zombies[bestIdx].hp <= 0 && zombies[bestIdx].alive) {
                                    zombies[bestIdx].alive = 0;
                                    award_zombie_kill(curSlot, curWpn);
                                }
                            }
                        }
                    }
                }

                if (curSlot->clip == 0 && curSlot->reserve > 0) {
                    reloadTimer = curWpn->reloadTime;
                }
            }
        }

        for (int i = 0; i < numZombies; i++) {
            if (!zombies[i].alive) continue;
            if (zombies[i].hurtTimer > 0) zombies[i].hurtTimer--;
            if (zombies[i].attackCooldown > 0.0) zombies[i].attackCooldown -= dt;

            double vx = posX - zombies[i].x;
            double vy = posY - zombies[i].y;
            double dist = hypot(vx, vy);

            if (dist > 0.75) {
                double stepX = (vx / dist) * zombies[i].speed * dt;
                double stepY = (vy / dist) * zombies[i].speed * dt;
                if (worldMap[(int)(zombies[i].x + stepX * 1.5)][(int)zombies[i].y] == 0) zombies[i].x += stepX;
                if (worldMap[(int)zombies[i].x][(int)(zombies[i].y + stepY * 1.5)] == 0) zombies[i].y += stepY;
            } else if (zombies[i].attackCooldown <= 0.0) {
                double dmg = (zombies[i].variant == 3) ? 42.0 : 32.0;
                if (armor > 0.0) {
                    double absorbed = dmg * 0.5;
                    if (armor >= absorbed) { armor -= absorbed; dmg -= absorbed; }
                    else { dmg -= armor; armor = 0.0; }
                }
                hp -= dmg;
                zombies[i].attackCooldown = 1.15;
                regenDelay = 6.0;
                hurtFlash = 6;
            }
        }

        if (hp <= 0.0) {
            reset_player_run();
            show_loading_screen(&fb, level);
            generate_city_level(level);
            continue;
        }

        double distToExit = hypot(exitX - posX, exitY - posY);
        if (distToExit < 1.35) {
            level++;
            show_loading_screen(&fb, level);
            generate_city_level(level);
            continue;
        }

        // Raycast Textured Asphalt Road Floor & Smoky Night Sky Ceiling
        for (int y = 0; y < RENDER_H; y++) {
            if (y < RENDER_H / 2) {
                // Dark moody night sky gradient
                double skyT = (double)y / (RENDER_H / 2);
                Uint8 sr = (Uint8)(10 + skyT * 14);
                Uint8 sg = (Uint8)(14 + skyT * 18);
                Uint8 sb = (Uint8)(24 + skyT * 24);
                Uint32 skyCol = RGBA8(sr, sg, sb);
                for (int x = 0; x < RENDER_W; x++) lowResBuf[y * RENDER_W + x] = skyCol;
            } else {
                // Textured asphalt floor casting with distance fog
                double rayDirX0 = dirX - planeX, rayDirY0 = dirY - planeY;
                double rayDirX1 = dirX + planeX, rayDirY1 = dirY + planeY;
                int p = y - RENDER_H / 2;
                if (p == 0) p = 1;
                double posZ = 0.5 * RENDER_H;
                double rowDistance = posZ / p;
                double floorStepX = rowDistance * (rayDirX1 - rayDirX0) / RENDER_W;
                double floorStepY = rowDistance * (rayDirY1 - rayDirY0) / RENDER_W;
                double floorX = posX + rowDistance * rayDirX0;
                double floorY = posY + rowDistance * rayDirY0;

                double fog = 1.0 - (rowDistance / 20.0);
                if (fog < 0.14) fog = 0.14;
                if (fog > 1.0) fog = 1.0;

                for (int x = 0; x < RENDER_W; x++) {
                    int tx = (int)(TEX_SIZE * (floorX - floor(floorX))) & (TEX_SIZE - 1);
                    int ty = (int)(TEX_SIZE * (floorY - floor(floorY))) & (TEX_SIZE - 1);
                    floorX += floorStepX;
                    floorY += floorStepY;
                    lowResBuf[y * RENDER_W + x] = shade_color(textures[5][TEX_SIZE * ty + tx], fog);
                }
            }
        }

        // Raycast City Buildings with Distance Fog
        for (int x = 0; x < RENDER_W; x++) {
            double cameraX = 2.0 * x / (double)RENDER_W - 1.0;
            double rayDirX = dirX + planeX * cameraX;
            double rayDirY = dirY + planeY * cameraX;

            int mapX = (int)posX, mapY = (int)posY;
            double sideDistX, sideDistY;
            double deltaDistX = (rayDirX == 0) ? 1e30 : fabs(1.0 / rayDirX);
            double deltaDistY = (rayDirY == 0) ? 1e30 : fabs(1.0 / rayDirY);
            double perpWallDist;
            int stepX, stepY, hit = 0, side = 0;

            if (rayDirX < 0) { stepX = -1; sideDistX = (posX - mapX) * deltaDistX; }
            else { stepX = 1; sideDistX = (mapX + 1.0 - posX) * deltaDistX; }
            if (rayDirY < 0) { stepY = -1; sideDistY = (posY - mapY) * deltaDistY; }
            else { stepY = 1; sideDistY = (mapY + 1.0 - posY) * deltaDistY; }

            while (hit == 0) {
                if (sideDistX < sideDistY) { sideDistX += deltaDistX; mapX += stepX; side = 0; }
                else { sideDistY += deltaDistY; mapY += stepY; side = 1; }
                if (mapX < 0 || mapX >= MAP_W || mapY < 0 || mapY >= MAP_H) { hit = 1; break; }
                if (worldMap[mapX][mapY] > 0) hit = 1;
            }

            perpWallDist = (side == 0) ? (sideDistX - deltaDistX) : (sideDistY - deltaDistY);
            if (perpWallDist < 0.05) perpWallDist = 0.05;
            zBuffer[x] = perpWallDist;

            double fog = 1.0 - (perpWallDist / 22.0);
            if (fog < 0.14) fog = 0.14;
            if (fog > 1.0) fog = 1.0;
            if (side == 1) fog *= 0.72;

            int lineHeight = (int)(RENDER_H / perpWallDist);
            int wallType = worldMap[mapX][mapY];
            int tallMult = (wallType == 1) ? 3 : ((wallType == 2) ? 2 : 1); // Skyscrapers 3x tall, Condos 2x tall!
            int drawStart = -lineHeight * tallMult + RENDER_H / 2;
            int drawEnd = lineHeight / 2 + RENDER_H / 2;
            if (drawStart < 0) drawStart = 0;
            if (drawEnd >= RENDER_H) drawEnd = RENDER_H - 1;

            double wallX = (side == 0) ? (posY + perpWallDist * rayDirY) : (posX + perpWallDist * rayDirX);
            wallX -= floor(wallX);
            int texX = (int)(wallX * TEX_SIZE);
            if (texX < 0) texX = 0;
            if (texX >= TEX_SIZE) texX = TEX_SIZE - 1;

            double step = (double)TEX_SIZE / (lineHeight * tallMult);
            double texPos = (drawStart - RENDER_H / 2 + lineHeight * tallMult) * step;

            for (int y = drawStart; y <= drawEnd; y++) {
                int texY = ((int)texPos) & (TEX_SIZE - 1);
                texPos += step;
                Uint32 color = textures[wallType][TEX_SIZE * texY + texX];
                lowResBuf[y * RENDER_W + x] = shade_color(color, fog);
            }
        }

        for (int i = 0; i < numProps; i++) {
            int k = 1;
            if (props[i].type == 1) k = 2;
            else if (props[i].type == 2) k = 3;
            else if (props[i].type == 3) k = 4;
            else if (props[i].type == 4) k = 5;
            else if (props[i].type == 5) k = 6;
            draw_billboard(props[i].x, props[i].y, k, 0, 0, nowMs);
        }
        for (int i = 0; i < numZombies; i++) {
            if (zombies[i].alive) {
                draw_billboard(zombies[i].x, zombies[i].y, 0, zombies[i].variant, zombies[i].hurtTimer > 0, nowMs);
            }
        }

        u32 strideBytes;
        fbPtr = (Uint32*)framebufferBegin(&fb, &strideBytes);
        if (!fbPtr) continue;
        fbStride = strideBytes / sizeof(Uint32);

        for (int y = 0; y < RENDER_H; y++) {
            Uint32 *src = &lowResBuf[y * RENDER_W];
            Uint32 *dst0 = &fbPtr[(y * 2) * fbStride];
            Uint32 *dst1 = &fbPtr[(y * 2 + 1) * fbStride];
            for (int x = 0; x < RENDER_W; x++) {
                Uint32 px = src[x];
                dst0[x * 2] = px; dst0[x * 2 + 1] = px;
                dst1[x * 2] = px; dst1[x * 2 + 1] = px;
            }
        }

        int bobX = (int)(cos(weaponBob) * 14.0);
        int bobY = (int)(fabs(sin(weaponBob)) * 12.0) + (muzzleFlash * 16);

        if (beamEffect > 0) {
            if (beamColorType == 10) {
                fill_rect(635, 360, 10, 140 + bobY, RGBA8(0, 220, 255));
                fill_rect(638, 360, 4, 140 + bobY, RGBA8(255, 255, 255));
            } else if (beamColorType == 5) {
                draw_line(640 + bobX, 495 + bobY, 640, 360, RGBA8(255, 240, 180));
                draw_line(641 + bobX, 495 + bobY, 640, 360, RGBA8(255, 240, 180));
            } else if (beamColorType == 2 || beamColorType == 4 || beamColorType == 6) {
                for (int s = -3; s <= 3; s++) {
                    draw_line(640 + bobX, 495 + bobY, 640 + (s * 22), 360 + ((s % 2) * 14), RGBA8(255, 190, 60));
                }
            } else if (beamColorType == 9 || beamColorType == 8 || beamColorType == 1 || beamColorType == 3) {
                int jitter = (rand() % 18) - 9;
                draw_line(640 + bobX, 495 + bobY, 640 + jitter, 360 + (jitter / 2), RGBA8(255, 175, 40));
            }
        }

        if (muzzleFlash > 0) {
            Uint32 fCol = (curSlot->id == 10) ? RGBA8(60, 230, 255) : ((curSlot->id == 7) ? RGBA8(255, 110, 30) : RGBA8(255, 220, 80));
            fill_rect(640 - 40 + bobX, 455 + bobY, 80, 80, fCol);
        }

        draw_detailed_viewmodel(curSlot->id, bobX, bobY, nowMs);

        Uint32 chCol = RGBA8(80, 255, 120);
        draw_line(628, 360, 636, 360, chCol);
        draw_line(644, 360, 652, 360, chCol);
        draw_line(640, 348, 640, 356, chCol);
        draw_line(640, 364, 640, 372, chCol);

        if (nearStandIdx != -1) {
            Prop *st = &props[nearStandIdx];
            char prompt[48];
            int canBuy = 0;

            if (st->type == 2 || st->type == 3) {
                if (boughtWeaponThisLevel) {
                    snprintf(prompt, sizeof(prompt), "SOLD OUT THIS LVL");
                    canBuy = 0;
                } else {
                    snprintf(prompt, sizeof(prompt), "B: BUY %s $%d", WEAPONS[st->weaponOffer].name, st->cost);
                    canBuy = (cash >= st->cost);
                }
            } else {
                snprintf(prompt, sizeof(prompt), "B: MED/ARMOR $%d", st->cost);
                canBuy = (cash >= st->cost);
            }

            fill_rect(640 - 195, 425, 390, 34, RGBA8(15, 18, 24));
            draw_text(640 - 180, 434, 2, prompt, canBuy ? RGBA8(80, 255, 80) : RGBA8(230, 80, 80));
        }

        // Top-Left Mini-Map Radar
        int mapOriginX = 24, mapOriginY = 24, cell = 5;
        fill_rect(mapOriginX - 4, mapOriginY - 4, MAP_W * cell + 8, MAP_H * cell + 8, RGBA8(12, 15, 20));

        for (int mx = 0; mx < MAP_W; mx++) {
            for (int my = 0; my < MAP_H; my++) {
                if (worldMap[mx][my] > 0) {
                    fill_rect(mapOriginX + mx * cell, mapOriginY + my * cell, cell, cell, RGBA8(75, 82, 95));
                }
            }
        }
        for (int i = 0; i < numProps; i++) {
            if (props[i].type >= 2 && props[i].type <= 4) {
                Uint32 sc = ((props[i].type == 2 || props[i].type == 3) && boughtWeaponThisLevel) ? RGBA8(110, 100, 60) : RGBA8(255, 210, 40);
                fill_rect(mapOriginX + (int)(props[i].x * cell) - 2, mapOriginY + (int)(props[i].y * cell) - 2, 5, 5, sc);
            }
        }
        fill_rect(mapOriginX + (int)(exitX * cell) - 3, mapOriginY + (int)(exitY * cell) - 3, 7, 7, RGBA8(50, 255, 90));

        for (int i = 0; i < numZombies; i++) {
            if (zombies[i].alive) {
                fill_rect(mapOriginX + (int)(zombies[i].x * cell) - 1, mapOriginY + (int)(zombies[i].y * cell) - 1, 3, 3, RGBA8(240, 50, 50));
            }
        }
        int pMapX = mapOriginX + (int)(posX * cell);
        int pMapY = mapOriginY + (int)(posY * cell);
        fill_rect(pMapX - 2, pMapY - 2, 5, 5, RGBA8(255, 255, 255));
        draw_line(pMapX, pMapY, pMapX + (int)(dirX * 10), pMapY + (int)(dirY * 10), RGBA8(255, 255, 255));

        // Bottom-Left HUD
        fill_rect(24, 595, 280, 102, RGBA8(15, 18, 24));
        char cashStr[32];
        snprintf(cashStr, sizeof(cashStr), "$%d   LVL %d", cash, level);
        draw_text(36, 605, 2, cashStr, RGBA8(110, 245, 120));

        fill_rect(36, 630, 254, 12, RGBA8(35, 45, 60));
        fill_rect(36, 630, (int)(254.0 * (armor / maxArmor)), 12, RGBA8(55, 165, 255));

        fill_rect(36, 648, 254, 18, RGBA8(50, 25, 25));
        fill_rect(36, 648, (int)(254.0 * (hp / maxHp)), 18, RGBA8(225, 45, 55));

        double progress = 1.0 - (distToExit / startDistToExit);
        if (progress < 0.0) progress = 0.0;
        if (progress > 1.0) progress = 1.0;
        fill_rect(36, 673, 254, 12, RGBA8(30, 45, 35));
        fill_rect(36, 673, (int)(254.0 * progress), 12, RGBA8(60, 235, 115));

        // Bottom-Right HUD
        if (dropNotifyTimer > 0.0) {
            draw_text(1030, 568, 2, "+$75  +20 AMMO", RGBA8(255, 220, 60));
        }

        fill_rect(976, 595, 280, 102, RGBA8(15, 18, 24));
        char ammoStr[32];
        Uint32 ammoCol = RGBA8(245, 245, 250);
        if (reloadTimer > 0.0) {
            snprintf(ammoStr, sizeof(ammoStr), "RELOADING");
            ammoCol = RGBA8(255, 180, 50);
        } else if (curSlot->id == 0) {
            snprintf(ammoStr, sizeof(ammoStr), "%d / INF", curSlot->clip);
        } else {
            snprintf(ammoStr, sizeof(ammoStr), "%d / %d", curSlot->clip, curSlot->reserve);
        }
        draw_text(992, 608, 3, ammoStr, ammoCol);

        for (int s = 0; s < 2; s++) {
            int boxX = 992 + (s * 130);
            fill_rect(boxX, 648, 122, 36, (activeSlot == s) ? RGBA8(60, 140, 95) : RGBA8(28, 32, 40));
            Uint32 txtCol = (activeSlot == s) ? RGBA8(255, 255, 255) : RGBA8(130, 135, 145);
            if (slots[s].id != -1) {
                draw_text(boxX + 6, 659, 2, WEAPONS[slots[s].id].name, txtCol);
            } else {
                draw_text(boxX + 18, 659, 2, "EMPTY", txtCol);
            }
        }

        if (explosionFlash > 0) draw_rect_outline(0, 0, SCREEN_W, SCREEN_H, 6, RGBA8(255, 160, 40));
        if (hurtFlash > 0) draw_rect_outline(0, 0, SCREEN_W, SCREEN_H, 8, RGBA8(220, 25, 25));

        framebufferEnd(&fb);
    }

    framebufferClose(&fb);
    return 0;
}
