#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <switch.h>
#include <SDL2/SDL.h>

#define SCREEN_W 640
#define SCREEN_H 360
#define MAP_W 24
#define MAP_H 24
#define TEX_SIZE 32
#define MAX_ZOMBIES 64
#define MAX_PROPS 64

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
    {"PISTOL",     32,  1, 0.015, 0.24, 1.0, 15,  999, 0, 0, 140, 150, 165},
    {"UZI SMG",    24,  1, 0.045, 0.09, 1.3, 32,  256, 1, 0, 60,  70,  80},
    {"SAW-OFF DB", 26,  8, 0.130, 0.35, 1.5, 2,   48,  0, 0, 120, 75,  45},
    {"AK-47",      48,  1, 0.025, 0.12, 1.5, 30,  210, 1, 0, 165, 110, 50},
    {"PUMP SHOT",  30,  8, 0.080, 0.60, 1.7, 8,   64,  0, 0, 85,  90,  95},
    {"50 SNIPER",  220, 1, 0.002, 0.75, 1.8, 5,   40,  0, 1, 70,  110, 80},
    {"AUTO SHOT",  28,  7, 0.095, 0.22, 1.8, 12,  96,  1, 0, 55,  60,  68},
    {"GRENADE LN", 190, 1, 0.015, 0.85, 1.9, 6,   36,  0, 2, 95,  115, 65},
    {"HEAVY LMG",  58,  1, 0.038, 0.10, 2.2, 100, 400, 1, 0, 80,  85,  95},
    {"MINIGUN",    44,  1, 0.055, 0.05, 2.5, 250, 750, 1, 0, 45,  50,  58},
    {"RAILGUN",    450, 1, 0.001, 0.90, 2.0, 4,   32,  0, 1, 40,  190, 235}
};

typedef struct {
    int id;
    int clip;
    int reserve;
} WeaponSlot;

typedef struct {
    double x, y;
    int type;
    int weaponOffer;
    int cost;
    double timer;
} Prop;

typedef struct {
    double x, y;
    int variant;
    int hp, maxHp;
    double speed;
    int alive;
    int hurtTimer;
    double attackCooldown;
} Zombie;

int worldMap[MAP_W][MAP_H];
Uint32 textures[5][TEX_SIZE * TEX_SIZE];
double zBuffer[SCREEN_W];

Zombie zombies[MAX_ZOMBIES];
Prop props[MAX_PROPS];
int numZombies = 0, numProps = 0;

double posX, posY, dirX, dirY, planeX, planeY;
double startDistToExit = 20.0;
double hp = 100.0, maxHp = 100.0, armor = 25.0, maxArmor = 100.0;
double regenDelay = 0.0;
int cash = 200;
int level = 1;
int boughtWeaponThisLevel = 0;

WeaponSlot slots[2];
int activeSlot = 0;
double fireCooldown = 0.0, reloadTimer = 0.0;
double dropNotifyTimer = 0.0;
int muzzleFlash = 0, hurtFlash = 0, explosionFlash = 0;
int beamEffect = 0, beamColorType = 0;
double weaponBob = 0.0;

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

void draw_text(SDL_Renderer *r, int x, int y, int scale, const char *str) {
    for (int i = 0; str[i]; i++) {
        int idx = glyph_index(str[i]);
        if (idx >= 0) {
            for (int col = 0; col < 5; col++) {
                Uint8 bits = FONT5X7[idx][col];
                for (int row = 0; row < 7; row++) {
                    if (bits & (1 << row)) {
                        SDL_Rect px = { x + (col * scale), y + (row * scale), scale, scale };
                        SDL_RenderFillRect(r, &px);
                    }
                }
            }
        }
        x += 6 * scale;
    }
}

void generate_textures() {
    for (int y = 0; y < TEX_SIZE; y++) {
        for (int x = 0; x < TEX_SIZE; x++) {
            Uint32 c1 = ((x % 8 == 0) || (y % 8 == 0)) ? 0xFF282C34 : 0xFF3E4451;
            if ((x >= 6 && x <= 25) && ((y >= 5 && y <= 12) || (y >= 19 && y <= 26))) {
                c1 = 0xFF141820;
                if ((y == 7 || y == 10 || y == 21 || y == 24) && (x % 2 == 0)) c1 = 0xFF7A5230;
            }
            textures[1][y * TEX_SIZE + x] = c1;

            Uint32 c2 = ((y % 4 == 0) || ((x + (y / 4) * 4) % 8 == 0)) ? 0xFF4A2520 : 0xFF6E352C;
            if ((x >= 8 && x <= 23) && (y >= 8 && y <= 23)) {
                c2 = ((x + y) % 5 == 0) ? 0xFF5C768D : 0xFF181A1F;
            }
            textures[2][y * TEX_SIZE + x] = c2;

            Uint32 c3 = ((x + y * 3) % 7 == 0) ? 0xFF424548 : 0xFF55595C;
            textures[3][y * TEX_SIZE + x] = c3;

            Uint32 c4 = (x < 3 || x > 28 || y < 3) ? 0xFF228B22 : 0xFF1B4D3E;
            if (x > 12 && x < 19 && y > 10 && y < 22) c4 = 0xFF32CD32;
            textures[4][y * TEX_SIZE + x] = c4;
        }
    }
}

void generate_city_level(int lvl) {
    memset(worldMap, 0, sizeof(worldMap));
    numZombies = 0;
    numProps = 0;
    boughtWeaponThisLevel = 0;

    for (int i = 0; i < MAP_W; i++) {
        worldMap[i][0] = 1;
        worldMap[i][MAP_H - 1] = 1;
        worldMap[0][i] = 2;
        worldMap[MAP_W - 1][i] = 2;
    }

    for (int x = 5; x < MAP_W - 4; x += 5) {
        for (int y = 5; y < MAP_H - 4; y += 5) {
            int bType = (rand() % 2) + 1;
            int w = 2 + (rand() % 2);
            int h = 2 + (rand() % 2);
            for (int bx = x; bx < x + w && bx < MAP_W - 2; bx++) {
                for (int by = y; by < y + h && by < MAP_H - 2; by++) {
                    worldMap[bx][by] = bType;
                }
            }
        }
    }

    posX = 2.5; posY = 2.5;
    dirX = 0.707; dirY = 0.707;
    planeX = 0.46; planeY = -0.46;

    worldMap[MAP_W - 3][MAP_H - 2] = 4;
    props[numProps++] = (Prop){ MAP_W - 3.5, MAP_H - 3.5, 1, 0, 0, 0.0 };
    startDistToExit = hypot((MAP_W - 3.5) - posX, (MAP_H - 3.5) - posY);

    int standCost = (lvl == 1) ? 300 : (500 + (lvl - 2) * 250);
    int wpnA = 1, wpnB = 2;
    if (lvl == 1)      { wpnA = 1; wpnB = 2; }
    else if (lvl == 2) { wpnA = 3; wpnB = 4; }
    else if (lvl == 3) { wpnA = 5; wpnB = 6; }
    else if (lvl == 4) { wpnA = 7; wpnB = 8; }
    else               { wpnA = 9; wpnB = 10; }

    props[numProps++] = (Prop){ 4.2, 2.0, 2, wpnA, standCost, 0.0 };
    props[numProps++] = (Prop){ 2.0, 4.2, 3, wpnB, standCost, 0.0 };

    if (lvl >= 2) {
        int medCost = 100 + (lvl - 2) * 25;
        props[numProps++] = (Prop){ 4.2, 4.2, 4, 0, medCost, 0.0 };
    }

    int carCount = 6 + (lvl % 5);
    for (int i = 0; i < carCount && numProps < MAX_PROPS; i++) {
        int cx = 5 + rand() % (MAP_W - 8);
        int cy = 5 + rand() % (MAP_H - 8);
        if (worldMap[cx][cy] == 0 && hypot(cx - posX, cy - posY) > 5.0) {
            props[numProps++] = (Prop){ cx + 0.5, cy + 0.5, 0, 0, 0, 0.0 };
        }
    }

    int zCount = 10 + (lvl * 5);
    if (zCount > MAX_ZOMBIES) zCount = MAX_ZOMBIES;
    for (int i = 0; i < zCount; i++) {
        for (int tries = 0; tries < 25; tries++) {
            int zx = 5 + rand() % (MAP_W - 7);
            int zy = 5 + rand() % (MAP_H - 7);
            if (worldMap[zx][zy] == 0 && hypot(zx - posX, zy - posY) > 6.5) {
                Zombie z;
                z.x = zx + 0.5;
                z.y = zy + 0.5;

                int roll = rand() % 100;
                if (lvl == 1) {
                    z.variant = (roll < 65) ? 0 : ((roll < 88) ? 1 : 2);
                } else {
                    if (roll < 42) z.variant = 0;
                    else if (roll < 68) z.variant = 1;
                    else if (roll < 86) z.variant = 2;
                    else z.variant = 3;
                }

                int baseHp = 65 + (lvl - 1) * 35;
                double baseSpd = 1.15 + (lvl * 0.08);
                if (baseSpd > 2.5) baseSpd = 2.5;

                if (z.variant == 0) {
                    z.maxHp = baseHp;
                    z.speed = baseSpd;
                } else if (z.variant == 1) {
                    z.maxHp = (int)(baseHp * 1.25);
                    z.speed = baseSpd * 1.1;
                } else if (z.variant == 2) {
                    z.maxHp = (int)(baseHp * 0.85);
                    z.speed = baseSpd * 1.45;
                } else {
                    z.maxHp = (int)(baseHp * 2.4);
                    z.speed = baseSpd * 0.75;
                }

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

void show_loading_screen(SDL_Renderer *renderer, int nextLvl) {
    SDL_SetRenderDrawColor(renderer, 12, 14, 18, 255);
    SDL_RenderClear(renderer);

    char buf[32];
    snprintf(buf, sizeof(buf), "SECTOR %d", nextLvl);
    SDL_SetRenderDrawColor(renderer, 230, 235, 240, 255);
    draw_text(renderer, 640 - 95, 300, 4, buf);

    SDL_Rect barBg = { 640 - 160, 355, 320, 18 };
    SDL_SetRenderDrawColor(renderer, 45, 50, 60, 255);
    SDL_RenderFillRect(renderer, &barBg);

    for (int p = 0; p <= 320; p += 32) {
        SDL_Rect fill = { 640 - 160, 355, p, 18 };
        SDL_SetRenderDrawColor(renderer, 50, 220, 110, 255);
        SDL_RenderFillRect(renderer, &fill);
        SDL_RenderPresent(renderer);
        SDL_Delay(22);
    }
}

void draw_ww2_zombie(Uint32 *pixels, int stripe, int drawStartY, int drawEndY, int spriteHeight, double u, int variant, int hurt) {
    for (int y = drawStartY; y < drawEndY; y++) {
        if (y < 0 || y >= SCREEN_H) continue;
        double v = (double)(y - drawStartY) / spriteHeight;
        Uint32 col = 0;

        if (variant == 0) {
            // WW2 INFANTRY GRUNT (Stahlhelm + Feldgrau Tunic)
            if (v > 0.10 && v < 0.20 && u > 0.34 && u < 0.66) {
                col = hurt ? 0xFFFFFFFF : 0xFF3E483E;
                if (v > 0.17 && u > 0.32 && u < 0.68) col = 0xFF2D352D;
            } else if (v >= 0.20 && v < 0.31 && u > 0.39 && u < 0.61) {
                col = hurt ? 0xFFFFFFFF : 0xFF56734D;
                if (v > 0.22 && v < 0.25 && ((u > 0.42 && u < 0.47) || (u > 0.53 && u < 0.58)))
                    col = 0xFFFF2222;
            } else if (v >= 0.31 && v < 0.72 && u > 0.30 && u < 0.70) {
                col = hurt ? 0xFFFF8888 : 0xFF4B5749;
                if (v > 0.50 && v < 0.55) col = 0xFF1D1F21;
                if (u > 0.48 && u < 0.52) col = 0xFF8A9488;
            } else if (v >= 0.72 && v < 0.98 && ((u > 0.33 && u < 0.47) || (u > 0.53 && u < 0.67))) {
                col = (v > 0.85) ? 0xFF18181A : 0xFF3B443A;
            }
        } else if (variant == 1) {
            // WW2 OFFICER (Peaked Cap + Dark Trenchcoat + Red Armband)
            if (v > 0.08 && v < 0.19 && u > 0.33 && u < 0.67) {
                col = hurt ? 0xFFFFFFFF : 0xFF26292E;
                if (v > 0.15 && v < 0.17 && u > 0.46 && u < 0.54) col = 0xFFD8D8D8;
                if (v >= 0.17) col = 0xFF111214;
            } else if (v >= 0.19 && v < 0.30 && u > 0.39 && u < 0.61) {
                col = hurt ? 0xFFFFFFFF : 0xFF637A58;
                if (v > 0.22 && v < 0.25 && ((u > 0.42 && u < 0.47) || (u > 0.53 && u < 0.58)))
                    col = 0xFFFF3300;
            } else if (v >= 0.30 && v < 0.82 && u > 0.28 && u < 0.72) {
                col = hurt ? 0xFFFF8888 : 0xFF2A2E33;
                if (u > 0.46 && u < 0.54 && v < 0.46) col = 0xFF8B1E1E;
                if (u > 0.28 && u < 0.35 && v > 0.42 && v < 0.50) col = 0xFFCC2222;
            } else if (v >= 0.82 && v < 0.98 && ((u > 0.34 && u < 0.47) || (u > 0.53 && u < 0.66))) {
                col = 0xFF141517;
            }
        } else if (variant == 2) {
            // TRENCH GAS-MASK RUNNER (Brass Goggles + Filter Canister)
            if (v > 0.15 && v < 0.33 && u > 0.37 && u < 0.63) {
                col = hurt ? 0xFFFFFFFF : 0xFF3A3C38;
                if (v > 0.21 && v < 0.26 && ((u > 0.40 && u < 0.48) || (u > 0.52 && u < 0.60)))
                    col = 0xFFFFAA00;
                if (v >= 0.27 && u > 0.45 && u < 0.55)
                    col = 0xFF5C635A;
            } else if (v >= 0.33 && v < 0.70 && u > 0.26 && u < 0.74) {
                col = hurt ? 0xFFFF8888 : 0xFF4D473B;
                if ((u > 0.36 && u < 0.40) || (u > 0.60 && u < 0.64)) col = 0xFF292620;
            } else if (v >= 0.70 && v < 0.98 && ((u > 0.31 && u < 0.46) || (u > 0.54 && u < 0.69))) {
                col = 0xFF2B2823;
            }
        } else {
            // ARMORED WW2 JUGGERNAUT (Steel Visor + Riveted Breastplate)
            if (v > 0.08 && v < 0.28 && u > 0.32 && u < 0.68) {
                col = hurt ? 0xFFFFFFFF : 0xFF4A5058;
                if (v > 0.18 && v < 0.22 && u > 0.38 && u < 0.62)
                    col = 0xFFFF2A2A;
            } else if (v >= 0.28 && v < 0.75 && u > 0.22 && u < 0.78) {
                col = hurt ? 0xFFFF9999 : 0xFF59616B;
                if ((u > 0.26 && u < 0.30) || (u > 0.70 && u < 0.74)) col = 0xFF8C96A4;
                if (v > 0.48 && v < 0.54) col = 0xFF22252A;
            } else if (v >= 0.75 && v < 0.98 && ((u > 0.28 && u < 0.46) || (u > 0.54 && u < 0.72))) {
                col = 0xFF2E333A;
            }
        }

        if (col != 0) pixels[y * SCREEN_W + stripe] = col;
    }
}

void draw_billboard(Uint32 *pixels, double sx, double sy, int kind, int subType, int hurt, Uint32 tick) {
    double spriteX = sx - posX;
    double spriteY = sy - posY;
    double invDet = 1.0 / (planeX * dirY - dirX * planeY);
    double transformX = invDet * (dirY * spriteX - dirX * spriteY);
    double transformY = invDet * (-planeY * spriteX + planeX * spriteY);

    if (transformY <= 0.2) return;

    int spriteScreenX = (int)((SCREEN_W / 2) * (1 + transformX / transformY));
    int spriteHeight = abs((int)(SCREEN_H / transformY));
    int spriteWidth = spriteHeight;

    int drawStartY = -spriteHeight / 2 + SCREEN_H / 2;
    int drawEndY = spriteHeight / 2 + SCREEN_H / 2;
    int drawStartX = -spriteWidth / 2 + spriteScreenX;
    int drawEndX = spriteWidth / 2 + spriteScreenX;

    for (int stripe = drawStartX; stripe < drawEndX; stripe++) {
        if (stripe < 0 || stripe >= SCREEN_W || transformY >= zBuffer[stripe]) continue;
        double u = (double)(stripe - drawStartX) / spriteWidth;

        if (kind == 0) {
            draw_ww2_zombie(pixels, stripe, drawStartY, drawEndY, spriteHeight, u, subType, hurt);
            continue;
        }

        for (int y = drawStartY; y < drawEndY; y++) {
            if (y < 0 || y >= SCREEN_H) continue;
            double v = (double)(y - drawStartY) / spriteHeight;
            Uint32 col = 0;

            if (kind == 1) {
                if (v > 0.58 && v < 0.95 && u > 0.12 && u < 0.88) {
                    col = (v < 0.72 && u > 0.25 && u < 0.75) ? 0xFF2B2D30 : 0xFF4A2518;
                    if (v > 0.82 && ((u > 0.20 && u < 0.34) || (u > 0.66 && u < 0.80))) col = 0xFF111111;
                } else if (v > 0.28 && v <= 0.62 && u > 0.28 && u < 0.72) {
                    double flicker = sin((u * 12.0) + (tick * 0.015)) * 0.12;
                    if (v > 0.38 + flicker) col = (v > 0.48) ? 0xFFFFCC00 : 0xFFFF4500;
                }
            } else if (kind == 2) {
                if (u > 0.42 && u < 0.58 && v > 0.05 && v < 0.95) {
                    col = ((tick / 120) % 2 == 0) ? 0xFF39FF14 : 0xFF00CC44;
                }
            } else if (kind == 3 || kind == 4) {
                if (v > 0.62 && v < 0.96 && u > 0.20 && u < 0.80) {
                    col = (v < 0.68) ? 0xFF9E6B3B : 0xFF6B4423;
                } else if (!boughtWeaponThisLevel && v > 0.42 && v < 0.54 && u > 0.24 && u < 0.76) {
                    col = (kind == 3) ? 0xFF00E5FF : 0xFFFFB300;
                }
            } else if (kind == 5) {
                if (v > 0.62 && v < 0.96 && u > 0.24 && u < 0.76) {
                    col = 0xFF3A4A5A;
                } else if (v > 0.36 && v < 0.58 && u > 0.36 && u < 0.64) {
                    col = 0xFF40A9FF;
                    if ((u > 0.46 && u < 0.54) || (v > 0.44 && v < 0.50)) col = 0xFFFFFFFF;
                }
            } else if (kind == 6) {
                double dx = u - 0.5, dy = v - 0.55;
                double r = hypot(dx, dy);
                if (r < 0.38) {
                    col = (r < 0.18) ? 0xFFFFFFAA : ((r < 0.28) ? 0xFFFF8800 : 0xFFFF3300);
                }
            }

            if (col != 0) pixels[y * SCREEN_W + stripe] = col;
        }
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

int main(int argc, char *argv[]) {
    srand(time(NULL));

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow("CityDeadNX", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720, SDL_WINDOW_FULLSCREEN);
    if (!window) {
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_Texture *screenTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    Uint32 *pixels = malloc(SCREEN_W * SCREEN_H * sizeof(Uint32));
    if (!screenTex || !pixels) {
        return 1;
    }

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);


    Uint32 lastTick = SDL_GetTicks();

    while (appletMainLoop()) {
        Uint32 now = SDL_GetTicks();
        double dt = (now - lastTick) / 1000.0;
        if (dt > 0.05) dt = 0.05;
        lastTick = now;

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
        double moveSpeed = 3.4 * sprint * dt;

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

        double dx = (dirX * forward - planeX * strafe * 0.85) * moveSpeed;
        double dy = (dirY * forward - planeY * strafe * 0.85) * moveSpeed;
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
            show_loading_screen(renderer, level);
            generate_city_level(level);
            continue;
        }

        double distToExit = hypot((MAP_W - 3.5) - posX, (MAP_H - 3.5) - posY);
        if (distToExit < 1.35) {
            level++;
            show_loading_screen(renderer, level);
            generate_city_level(level);
            continue;
        }

        for (int y = 0; y < SCREEN_H; y++) {
            Uint32 rowCol = (y < SCREEN_H / 2) ? 0xFF151922 : 0xFF26282C;
            for (int x = 0; x < SCREEN_W; x++) pixels[y * SCREEN_W + x] = rowCol;
        }

        for (int x = 0; x < SCREEN_W; x++) {
            double cameraX = 2.0 * x / (double)SCREEN_W - 1.0;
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

            int lineHeight = (int)(SCREEN_H / perpWallDist);
            int wallType = worldMap[mapX][mapY];
            int tallMult = (wallType == 1 || wallType == 2) ? 2 : 1;
            int drawStart = -lineHeight * tallMult + SCREEN_H / 2;
            int drawEnd = lineHeight / 2 + SCREEN_H / 2;
            if (drawStart < 0) drawStart = 0;
            if (drawEnd >= SCREEN_H) drawEnd = SCREEN_H - 1;

            double wallX = (side == 0) ? (posY + perpWallDist * rayDirY) : (posX + perpWallDist * rayDirX);
            wallX -= floor(wallX);
            int texX = (int)(wallX * TEX_SIZE);
            if (texX < 0) texX = 0;
            if (texX >= TEX_SIZE) texX = TEX_SIZE - 1;

            double step = (double)TEX_SIZE / (lineHeight * tallMult);
            double texPos = (drawStart - SCREEN_H / 2 + lineHeight * tallMult) * step;

            for (int y = drawStart; y <= drawEnd; y++) {
                int texY = ((int)texPos) & (TEX_SIZE - 1);
                texPos += step;
                Uint32 color = textures[wallType][TEX_SIZE * texY + texX];
                if (side == 1) color = (color >> 1) & 0xFF7F7F7F;
                pixels[y * SCREEN_W + x] = color;
            }
        }

        for (int i = 0; i < numProps; i++) {
            int k = 1;
            if (props[i].type == 1) k = 2;
            else if (props[i].type == 2) k = 3;
            else if (props[i].type == 3) k = 4;
            else if (props[i].type == 4) k = 5;
            else if (props[i].type == 5) k = 6;
            draw_billboard(pixels, props[i].x, props[i].y, k, 0, 0, now);
        }
        for (int i = 0; i < numZombies; i++) {
            if (zombies[i].alive) {
                draw_billboard(pixels, zombies[i].x, zombies[i].y, 0, zombies[i].variant, zombies[i].hurtTimer > 0, now);
            }
        }

        SDL_UpdateTexture(screenTex, NULL, pixels, SCREEN_W * sizeof(Uint32));
        SDL_RenderCopy(renderer, screenTex, NULL, NULL);

        int bobX = (int)(cos(weaponBob) * 14.0);
        int bobY = (int)(fabs(sin(weaponBob)) * 12.0) + (muzzleFlash * 16);

        if (beamEffect > 0) {
            if (beamColorType == 10) {
                SDL_SetRenderDrawColor(renderer, 0, 220, 255, 255);
                SDL_Rect coreBeam = { 635, 360, 10, 140 + bobY };
                SDL_RenderFillRect(renderer, &coreBeam);
                SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
                SDL_Rect innerBeam = { 638, 360, 4, 140 + bobY };
                SDL_RenderFillRect(renderer, &innerBeam);
            } else if (beamColorType == 5) {
                SDL_SetRenderDrawColor(renderer, 255, 240, 180, 255);
                SDL_RenderDrawLine(renderer, 640 + bobX, 495 + bobY, 640, 360);
                SDL_RenderDrawLine(renderer, 641 + bobX, 495 + bobY, 640, 360);
            } else if (beamColorType == 2 || beamColorType == 4 || beamColorType == 6) {
                SDL_SetRenderDrawColor(renderer, 255, 190, 60, 255);
                for (int s = -3; s <= 3; s++) {
                    SDL_RenderDrawLine(renderer, 640 + bobX, 495 + bobY, 640 + (s * 22), 360 + ((s % 2) * 14));
                }
            } else if (beamColorType == 9 || beamColorType == 8 || beamColorType == 1 || beamColorType == 3) {
                int jitter = (rand() % 18) - 9;
                SDL_SetRenderDrawColor(renderer, 255, 175, 40, 255);
                SDL_RenderDrawLine(renderer, 640 + bobX, 495 + bobY, 640 + jitter, 360 + (jitter / 2));
            }
        }

        if (muzzleFlash > 0) {
            if (curSlot->id == 10) SDL_SetRenderDrawColor(renderer, 60, 230, 255, 255);
            else if (curSlot->id == 7) SDL_SetRenderDrawColor(renderer, 255, 110, 30, 255);
            else SDL_SetRenderDrawColor(renderer, 255, 220, 80, 255);
            SDL_Rect flash = { 640 - 40 + bobX, 455 + bobY, 80, 80 };
            SDL_RenderFillRect(renderer, &flash);
        }

        SDL_SetRenderDrawColor(renderer, curWpn->r, curWpn->g, curWpn->b, 255);
        SDL_Rect gunBody = { 640 - 28 + bobX, 515 + bobY, 56, 205 };
        SDL_RenderFillRect(renderer, &gunBody);

        if (curSlot->id == 9) {
            int spinOffset = ((now / 40) % 2) * 6;
            SDL_SetRenderDrawColor(renderer, 30, 34, 40, 255);
            SDL_Rect bLeft = { 640 - 30 + bobX + spinOffset, 475 + bobY, 14, 180 };
            SDL_Rect bRight = { 640 + 16 + bobX - spinOffset, 475 + bobY, 14, 180 };
            SDL_Rect bCenter = { 640 - 7 + bobX, 468 + bobY, 14, 185 };
            SDL_RenderFillRect(renderer, &bLeft);
            SDL_RenderFillRect(renderer, &bRight);
            SDL_RenderFillRect(renderer, &bCenter);
        } else if (curSlot->id == 10) {
            SDL_SetRenderDrawColor(renderer, 0, 230, 255, 255);
            SDL_Rect railL = { 640 - 20 + bobX, 475 + bobY, 8, 170 };
            SDL_Rect railR = { 640 + 12 + bobX, 475 + bobY, 8, 170 };
            SDL_RenderFillRect(renderer, &railL);
            SDL_RenderFillRect(renderer, &railR);
        } else if (curSlot->id == 7) {
            SDL_SetRenderDrawColor(renderer, 35, 42, 30, 255);
            SDL_Rect drum = { 640 - 38 + bobX, 525 + bobY, 76, 80 };
            SDL_Rect wideBore = { 640 - 20 + bobX, 485 + bobY, 40, 160 };
            SDL_RenderFillRect(renderer, &drum);
            SDL_RenderFillRect(renderer, &wideBore);
        } else if (curSlot->id == 5) {
            SDL_SetRenderDrawColor(renderer, 30, 35, 32, 255);
            SDL_Rect longBarrel = { 640 - 10 + bobX, 455 + bobY, 20, 200 };
            SDL_Rect scope = { 640 + 14 + bobX, 495 + bobY, 18, 70 };
            SDL_RenderFillRect(renderer, &longBarrel);
            SDL_RenderFillRect(renderer, &scope);
        } else {
            SDL_SetRenderDrawColor(renderer, 40, 44, 52, 255);
            SDL_Rect gunBarrel = { 640 - 14 + bobX, 495 + bobY, 28, 160 };
            SDL_RenderFillRect(renderer, &gunBarrel);
        }

        SDL_SetRenderDrawColor(renderer, 80, 255, 120, 255);
        SDL_RenderDrawLine(renderer, 628, 360, 636, 360);
        SDL_RenderDrawLine(renderer, 644, 360, 652, 360);
        SDL_RenderDrawLine(renderer, 640, 348, 640, 356);
        SDL_RenderDrawLine(renderer, 640, 364, 640, 372);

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

            SDL_SetRenderDrawColor(renderer, 15, 18, 24, 210);
            SDL_Rect pBg = { 640 - 195, 425, 390, 34 };
            SDL_RenderFillRect(renderer, &pBg);
            SDL_SetRenderDrawColor(renderer, canBuy ? 80 : 230, canBuy ? 255 : 80, 80, 255);
            draw_text(renderer, 640 - 180, 434, 2, prompt);
        }

        int mapOriginX = 24, mapOriginY = 24, cell = 6;
        SDL_SetRenderDrawColor(renderer, 12, 15, 20, 220);
        SDL_Rect mmBg = { mapOriginX - 4, mapOriginY - 4, MAP_W * cell + 8, MAP_H * cell + 8 };
        SDL_RenderFillRect(renderer, &mmBg);

        for (int mx = 0; mx < MAP_W; mx++) {
            for (int my = 0; my < MAP_H; my++) {
                if (worldMap[mx][my] > 0) {
                    if (worldMap[mx][my] == 4) SDL_SetRenderDrawColor(renderer, 50, 255, 80, 255);
                    else SDL_SetRenderDrawColor(renderer, 75, 82, 95, 255);
                    SDL_Rect wallCell = { mapOriginX + mx * cell, mapOriginY + my * cell, cell, cell };
                    SDL_RenderFillRect(renderer, &wallCell);
                }
            }
        }
        for (int i = 0; i < numProps; i++) {
            if (props[i].type >= 2 && props[i].type <= 4) {
                if ((props[i].type == 2 || props[i].type == 3) && boughtWeaponThisLevel)
                    SDL_SetRenderDrawColor(renderer, 110, 100, 60, 255);
                else
                    SDL_SetRenderDrawColor(renderer, 255, 210, 40, 255);
                SDL_Rect stDot = { mapOriginX + (int)(props[i].x * cell) - 2, mapOriginY + (int)(props[i].y * cell) - 2, 5, 5 };
                SDL_RenderFillRect(renderer, &stDot);
            }
        }
        SDL_SetRenderDrawColor(renderer, 50, 255, 90, 255);
        SDL_Rect exDot = { mapOriginX + (int)((MAP_W - 3.5) * cell) - 3, mapOriginY + (int)((MAP_H - 3.5) * cell) - 3, 7, 7 };
        SDL_RenderFillRect(renderer, &exDot);

        SDL_SetRenderDrawColor(renderer, 240, 50, 50, 255);
        for (int i = 0; i < numZombies; i++) {
            if (zombies[i].alive) {
                SDL_Rect zDot = { mapOriginX + (int)(zombies[i].x * cell) - 1, mapOriginY + (int)(zombies[i].y * cell) - 1, 3, 3 };
                SDL_RenderFillRect(renderer, &zDot);
            }
        }
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        int pMapX = mapOriginX + (int)(posX * cell);
        int pMapY = mapOriginY + (int)(posY * cell);
        SDL_Rect pDot = { pMapX - 2, pMapY - 2, 5, 5 };
        SDL_RenderFillRect(renderer, &pDot);
        SDL_RenderDrawLine(renderer, pMapX, pMapY, pMapX + (int)(dirX * 10), pMapY + (int)(dirY * 10));

        SDL_SetRenderDrawColor(renderer, 15, 18, 24, 215);
        SDL_Rect blPanel = { 24, 595, 280, 102 };
        SDL_RenderFillRect(renderer, &blPanel);

        char cashStr[32];
        snprintf(cashStr, sizeof(cashStr), "$%d   LVL %d", cash, level);
        SDL_SetRenderDrawColor(renderer, 110, 245, 120, 255);
        draw_text(renderer, 36, 605, 2, cashStr);

        SDL_SetRenderDrawColor(renderer, 35, 45, 60, 255);
        SDL_Rect armBg = { 36, 630, 254, 12 };
        SDL_RenderFillRect(renderer, &armBg);
        SDL_SetRenderDrawColor(renderer, 55, 165, 255, 255);
        SDL_Rect armFill = { 36, 630, (int)(254.0 * (armor / maxArmor)), 12 };
        SDL_RenderFillRect(renderer, &armFill);

        SDL_SetRenderDrawColor(renderer, 50, 25, 25, 255);
        SDL_Rect hpBg = { 36, 648, 254, 18 };
        SDL_RenderFillRect(renderer, &hpBg);
        SDL_SetRenderDrawColor(renderer, 225, 45, 55, 255);
        SDL_Rect hpFill = { 36, 648, (int)(254.0 * (hp / maxHp)), 18 };
        SDL_RenderFillRect(renderer, &hpFill);

        double progress = 1.0 - (distToExit / startDistToExit);
        if (progress < 0.0) progress = 0.0;
        if (progress > 1.0) progress = 1.0;
        SDL_SetRenderDrawColor(renderer, 30, 45, 35, 255);
        SDL_Rect distBg = { 36, 673, 254, 12 };
        SDL_RenderFillRect(renderer, &distBg);
        SDL_SetRenderDrawColor(renderer, 60, 235, 115, 255);
        SDL_Rect distFill = { 36, 673, (int)(254.0 * progress), 12 };
        SDL_RenderFillRect(renderer, &distFill);

        if (dropNotifyTimer > 0.0) {
            SDL_SetRenderDrawColor(renderer, 255, 220, 60, 255);
            draw_text(renderer, 1030, 568, 2, "+$75  +20 AMMO");
        }

        SDL_SetRenderDrawColor(renderer, 15, 18, 24, 215);
        SDL_Rect brPanel = { 976, 595, 280, 102 };
        SDL_RenderFillRect(renderer, &brPanel);

        char ammoStr[32];
        if (reloadTimer > 0.0) {
            snprintf(ammoStr, sizeof(ammoStr), "RELOADING");
            SDL_SetRenderDrawColor(renderer, 255, 180, 50, 255);
        } else if (curSlot->id == 0) {
            snprintf(ammoStr, sizeof(ammoStr), "%d / INF", curSlot->clip);
            SDL_SetRenderDrawColor(renderer, 245, 245, 250, 255);
        } else {
            snprintf(ammoStr, sizeof(ammoStr), "%d / %d", curSlot->clip, curSlot->reserve);
            SDL_SetRenderDrawColor(renderer, 245, 245, 250, 255);
        }
        draw_text(renderer, 992, 608, 3, ammoStr);

        for (int s = 0; s < 2; s++) {
            int boxX = 992 + (s * 130);
            SDL_SetRenderDrawColor(renderer, (activeSlot == s) ? 60 : 28, (activeSlot == s) ? 140 : 32, (activeSlot == s) ? 95 : 40, 255);
            SDL_Rect slotBox = { boxX, 648, 122, 36 };
            SDL_RenderFillRect(renderer, &slotBox);

            SDL_SetRenderDrawColor(renderer, (activeSlot == s) ? 255 : 130, (activeSlot == s) ? 255 : 135, (activeSlot == s) ? 255 : 145, 255);
            if (slots[s].id != -1) {
                draw_text(renderer, boxX + 6, 659, 2, WEAPONS[slots[s].id].name);
            } else {
                draw_text(renderer, boxX + 18, 659, 2, "EMPTY");
            }
        }

        if (explosionFlash > 0) {
            SDL_SetRenderDrawColor(renderer, 255, 160, 40, 90);
            SDL_Rect expTint = { 0, 0, 1280, 720 };
            SDL_RenderDrawRect(renderer, &expTint);
        }

        if (hurtFlash > 0) {
            SDL_SetRenderDrawColor(renderer, 200, 20, 20, 140);
            SDL_Rect border = { 0, 0, 1280, 720 };
            SDL_RenderDrawRect(renderer, &border);
        }

        SDL_RenderPresent(renderer);
    }

    free(pixels);
    SDL_DestroyTexture(screenTex);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
