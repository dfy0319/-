#include <graphics.h>
#include <windows.h>
#include <tchar.h>
#include <vector>
#include <cstdlib>
#include <ctime>
#include <cmath>

#define WIDTH  1280
#define HEIGHT 720
#define GROUND_Y 500
#define FIRST_BLOCK_X 220
#define INVINCIBLE_TIME 3000
#define LAVA_SPOUT_DAMAGE_LIVES 0.33f
#define LAVA_FLOOR_DAMAGE 1.0f
#define LAVA_MAX_HEIGHT 95.0f
#define PLAT_GAP_MIN 160.0f
#define PLAT_GAP_MAX 280.0f
#define SAFE_MARGIN 48
#define GAME_TIME_LIMIT 180.0f
#define SPEED      4.8f
#define GRAVITY    0.36f
#define JUMP_POWER -12.0f

struct Mario
{
    float x;
    float y;
    int w;
    int h;
    float vx;
    float vy;
    bool onGround;
};

struct Block
{
    float worldX;
    int y, w, h;
};

struct Coin
{
    float worldX;
    int y;
    bool exist;
};

struct Cloud
{
    float worldX;
    int y;
    int size;
};

struct LavaSpout
{
    float worldX;
    int width;
    float phase;
    float riseHeight;
};

Mario mario;
float cameraX = 0;
std::vector<Block> blocks;
std::vector<Coin> coins;
std::vector<Cloud> clouds;
std::vector<LavaSpout> spouts;

int coinScore = 0;
float lives = 3.0f;
bool gameOver = false;
bool loseByTime = false;
float lastBlockX = 0;
float lastSpoutX = 400;

bool isInvincible = false;
DWORD invincibleStart = 0;
DWORD spoutDamageCd = 0;
DWORD floorDamageCd = 0;
float lavaWave = 0;
DWORD gameStartTick = 0;
float finalRemainTime = 0.0f;
int frameCounter = 0;

bool deathFlash = false;
int flashAlpha = 0;

// HSV转RGB 彩虹文字
COLORREF HsvToRgb(float h, float s, float v)
{
    h = fmod(h, 360.f);
    if (h < 0) h += 360.f;
    int hi = (int)(h / 60.f) % 6;
    float f = h / 60.f - hi;
    float p = v * (1 - s);
    float q = v * (1 - f * s);
    float t = v * (1 - (1 - f) * s);
    float r, g, b;
    switch (hi)
    {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default:r = v; g = p; b = q; break;
    }
    return RGB((int)(r * 255), (int)(g * 255), (int)(b * 255));
}

void InitMario()
{
    mario.x = 80.0f;
    mario.y = 400.0f;
    mario.w = 32;
    mario.h = 40;
    mario.vx = 0.0f;
    mario.vy = 0.0f;
    mario.onGround = false;
}

void InitGame()
{
    cameraX = 0;
    lastBlockX = 200.0f;
    lastSpoutX = 400.0f;
    blocks.clear();
    coins.clear();
    clouds.clear();
    spouts.clear();
    coinScore = 0;
    lives = 3.0f;
    gameOver = false;
    loseByTime = false;
    isInvincible = false;
    lavaWave = 0.0f;
    spoutDamageCd = 0;
    floorDamageCd = 0;
    gameStartTick = GetTickCount();
    finalRemainTime = GAME_TIME_LIMIT;
    frameCounter = 0;
    deathFlash = false;
    flashAlpha = 0;

    InitMario();

    blocks.push_back({ 220.0f, 420, 40, 40 });
    blocks.push_back({ 380.0f, 360, 40, 40 });
    blocks.push_back({ 550.0f, 320, 40, 40 });
    coins.push_back({ 240.0f, 380, true });
    coins.push_back({ 400.0f, 320, true });
    coins.push_back({ 570.0f, 280, true });

    for (int i = 0; i < 8; i++)
    {
        Cloud c;
        c.worldX = static_cast<float>(i) * 180.0f;
        c.y = 50 + (rand() % 160);
        c.size = 35 + (rand() % 45);
        clouds.push_back(c);
    }
}

void SpawnCloud(float worldX)
{
    Cloud c;
    c.worldX = worldX;
    c.y = 50 + (rand() % 160);
    c.size = 35 + (rand() % 45);
    clouds.push_back(c);
}

void SpawnLavaSpout(float worldX)
{
    LavaSpout s;
    s.worldX = worldX;
    s.width = 32;
    s.phase = static_cast<float>(rand() % 360);
    s.riseHeight = 0.0f;
    spouts.push_back(s);
}

bool CheckCollision(float x1, float y1, int w1, int h1, float x2, float y2, int w2, int h2)
{
    return (x1 < x2 + static_cast<float>(w2)) && (x1 + static_cast<float>(w1) > x2) &&
        (y1 < y2 + static_cast<float>(h2)) && (y1 + static_cast<float>(h1) > y2);
}

Block* FindNearestForwardBlock(float playerX)
{
    Block* target = nullptr;
    float minDist = 99999.0f;
    for (auto& blk : blocks)
    {
        if (blk.worldX > playerX)
        {
            float dist = blk.worldX - playerX;
            if (dist < minDist)
            {
                minDist = dist;
                target = &blk;
            }
        }
    }
    return target;
}

void MarioDie()
{
    if (lives <= 0) return;

    deathFlash = true;
    flashAlpha = 255;

    lives -= LAVA_FLOOR_DAMAGE;
    if (lives <= 0)
    {
        lives = 0.0f;
        gameOver = true;
        loseByTime = false;
        DWORD tickNow = GetTickCount();
        float passedSec = static_cast<float>(tickNow - gameStartTick) / 1000.0f;
        finalRemainTime = GAME_TIME_LIMIT - passedSec;
        if (finalRemainTime < 0) finalRemainTime = 0.0f;
        return;
    }
    Block* targetBlock = FindNearestForwardBlock(mario.x);
    if (targetBlock != nullptr)
    {
        mario.x = targetBlock->worldX;
        mario.y = static_cast<float>(targetBlock->y) - mario.h - 10.0f;
    }
    else
    {
        mario.x = cameraX + 80.0f;
        mario.y = 300.0f;
    }
    mario.vx = 0.0f;
    mario.vy = 0.0f;

    isInvincible = true;
    invincibleStart = GetTickCount();
}

void TakeSpoutDamage()
{
    DWORD now = GetTickCount();
    if (now - spoutDamageCd < 800) return;
    if (isInvincible) return;

    lives -= LAVA_SPOUT_DAMAGE_LIVES;
    spoutDamageCd = now;
    if (lives <= 0)
    {
        lives = 0.0f;
        gameOver = true;
        loseByTime = false;
        DWORD tickNow = GetTickCount();
        float passedSec = static_cast<float>(tickNow - gameStartTick) / 1000.0f;
        finalRemainTime = GAME_TIME_LIMIT - passedSec;
        if (finalRemainTime < 0) finalRemainTime = 0.0f;
    }
}

bool IsBlockTooClose(float newX, int newY)
{
    const int BLOCK_SIZE = 40;
    for (auto& blk : blocks)
    {
        if (newX < blk.worldX + static_cast<float>(blk.w) + static_cast<float>(SAFE_MARGIN) &&
            newX + static_cast<float>(BLOCK_SIZE) > blk.worldX - static_cast<float>(SAFE_MARGIN) &&
            static_cast<float>(newY) < static_cast<float>(blk.y) + static_cast<float>(blk.h) + static_cast<float>(SAFE_MARGIN) &&
            static_cast<float>(newY) + static_cast<float>(BLOCK_SIZE) > static_cast<float>(blk.y) - static_cast<float>(SAFE_MARGIN))
        {
            return true;
        }
    }
    for (auto& sp : spouts)
    {
        float spTop = static_cast<float>(GROUND_Y) - sp.riseHeight;
        if (newX < sp.worldX + static_cast<float>(sp.width) + static_cast<float>(SAFE_MARGIN) &&
            newX + static_cast<float>(BLOCK_SIZE) > sp.worldX - static_cast<float>(SAFE_MARGIN) &&
            static_cast<float>(newY) < static_cast<float>(GROUND_Y) + static_cast<float>(SAFE_MARGIN) &&
            static_cast<float>(newY) + static_cast<float>(BLOCK_SIZE) > spTop - static_cast<float>(SAFE_MARGIN))
        {
            return true;
        }
    }
    return false;
}

void Update()
{
    frameCounter++;

    if (deathFlash)
    {
        flashAlpha -= 6;
        if (flashAlpha <= 0)
        {
            flashAlpha = 0;
            deathFlash = false;
        }
    }

    if (gameOver)
    {
        bool spaceKey = ((GetAsyncKeyState(VK_SPACE) & 0x8000) != 0);
        bool escKey = ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0);
        if (spaceKey)
        {
            InitGame();
        }
        if (escKey)
        {
            closegraph();
            exit(0);
        }
        mario.vy = 0;
        return;
    }

    DWORD tickNow = GetTickCount();
    float passedSec = static_cast<float>(tickNow - gameStartTick) / 1000.0f;
    if (passedSec >= GAME_TIME_LIMIT)
    {
        gameOver = true;
        loseByTime = true;
    }
    finalRemainTime = GAME_TIME_LIMIT - passedSec;
    if (finalRemainTime < 0) finalRemainTime = 0.0f;

    if (isInvincible)
    {
        if (static_cast<float>(tickNow - invincibleStart) > static_cast<float>(INVINCIBLE_TIME))
        {
            isInvincible = false;
        }
    }

    // ====== 关键修复：每一帧先强制速度清零，再判定按键 ======
    mario.vx = 0.0f;

    bool leftKey = ((GetAsyncKeyState(VK_LEFT) & 0x8000) || (GetAsyncKeyState('A') & 0x8000));
    bool rightKey = ((GetAsyncKeyState(VK_RIGHT) & 0x8000) || (GetAsyncKeyState('D') & 0x8000));
    bool jumpKey = ((GetAsyncKeyState(VK_UP) & 0x8000) || (GetAsyncKeyState(VK_SPACE) & 0x8000) || (GetAsyncKeyState('W') & 0x8000));

    if (leftKey && !rightKey)
        mario.vx = -SPEED;
    else if (rightKey && !leftKey)
        mario.vx = SPEED;

    static bool jumpHold = false;
    if (jumpKey && mario.onGround && !jumpHold)
    {
        mario.vy = JUMP_POWER;
        mario.onGround = false;
    }
    jumpHold = jumpKey;

    mario.x += mario.vx;
    for (auto& blk : blocks)
    {
        if (CheckCollision(mario.x, mario.y, mario.w, mario.h, blk.worldX, static_cast<float>(blk.y), blk.w, blk.h))
        {
            if (mario.vx > 0)
                mario.x = blk.worldX - static_cast<float>(mario.w);
            else if (mario.vx < 0)
                mario.x = blk.worldX + static_cast<float>(blk.w);
        }
    }

    mario.vy += GRAVITY;
    mario.y += mario.vy;

    mario.onGround = false;
    for (auto& blk : blocks)
    {
        if (CheckCollision(mario.x, mario.y, mario.w, mario.h, blk.worldX, static_cast<float>(blk.y), blk.w, blk.h))
        {
            if (mario.vy > 0)
            {
                mario.y = static_cast<float>(blk.y) - static_cast<float>(mario.h);
                mario.vy = 0.0f;
                mario.onGround = true;
            }
            else if (mario.vy < 0)
            {
                mario.y = static_cast<float>(blk.y) + static_cast<float>(blk.h);
                mario.vy = 0.0f;
            }
        }
    }

    for (auto& sp : spouts)
    {
        float spTop = static_cast<float>(GROUND_Y) - sp.riseHeight;
        if (CheckCollision(mario.x, mario.y, mario.w, mario.h, sp.worldX, spTop, sp.width, static_cast<int>(sp.riseHeight)))
        {
            TakeSpoutDamage();
        }
    }

    bool onSafeLand = false;
    float safeGroundWorldX = FIRST_BLOCK_X;
    if (mario.x + static_cast<float>(mario.w) <= safeGroundWorldX)
    {
        onSafeLand = true;
    }

    if (mario.y + static_cast<float>(mario.h) >= static_cast<float>(GROUND_Y))
    {
        if (!onSafeLand)
        {
            if (!isInvincible && (static_cast<float>(tickNow - floorDamageCd) > 1200.0f))
            {
                floorDamageCd = tickNow;
                MarioDie();
            }
        }
        else
        {
            mario.y = static_cast<float>(GROUND_Y - mario.h);
            mario.vy = 0.0f;
            mario.onGround = true;
        }
    }

    for (auto& coin : coins)
    {
        if (coin.exist && CheckCollision(mario.x, mario.y, mario.w, mario.h, coin.worldX, static_cast<float>(coin.y), 24, 24))
        {
            coin.exist = false;
            coinScore += 100;
        }
    }

    float targetCam = mario.x - static_cast<float>(WIDTH) * 0.35f;
    if (targetCam > cameraX)
        cameraX = targetCam;
    if (cameraX < 0) cameraX = 0.0f;

    while (lastBlockX < cameraX + static_cast<float>(WIDTH) + 300.0f)
    {
        float gap = PLAT_GAP_MIN + static_cast<float>(rand() % static_cast<int>(PLAT_GAP_MAX - PLAT_GAP_MIN));
        float newX = lastBlockX + gap;

        int randY;
        int type = rand() % 100;
        if (type < 70)
            randY = 400;
        else if (type < 90)
            randY = 340;
        else
            randY = 280;

        int safeY = randY;
        int maxAttempts = 6;
        bool validPos = false;
        while (maxAttempts-- > 0)
        {
            if (!IsBlockTooClose(newX, safeY))
            {
                validPos = true;
                break;
            }
            safeY -= 50;
        }

        if (validPos)
        {
            blocks.push_back({ newX, safeY, 40, 40 });
            coins.push_back({ newX + 10.0f, safeY - 40, true });
        }
        lastBlockX = newX;
    }

    while (lastSpoutX < cameraX + static_cast<float>(WIDTH) + 300.0f)
    {
        float gap = 350.0f + static_cast<float>(rand() % 200);
        lastSpoutX += gap;
        SpawnLavaSpout(lastSpoutX);
    }

    for (auto& sp : spouts)
    {
        sp.phase += 1.2f;
        sp.riseHeight = (sinf(sp.phase * 3.14159f / 180.f) + 1.0f) * LAVA_MAX_HEIGHT;
    }

    lavaWave += 0.08f;
}

void Render()
{
    BeginBatchDraw();
    cleardevice();

    setfillcolor(RGB(102, 186, 255));
    solidrectangle(0, 0, WIDTH, HEIGHT);

    setfillcolor(WHITE);
    for (auto& cloud : clouds)
    {
        int sx = static_cast<int>(cloud.worldX - cameraX);
        if (sx > -100 && sx < WIDTH + 100)
        {
            solidellipse(sx, cloud.y, sx + cloud.size, cloud.y + cloud.size / 2);
            solidellipse(static_cast<int>(sx + cloud.size * 0.3f), static_cast<int>(cloud.y - cloud.size * 0.2f), static_cast<int>(sx + cloud.size * 1.3f), static_cast<int>(cloud.y + cloud.size * 0.3f));
        }
    }

    int splitScreenX = static_cast<int>(FIRST_BLOCK_X - cameraX);
    setfillcolor(RGB(120, 80, 40));
    solidrectangle(0, GROUND_Y, splitScreenX, HEIGHT);
    setfillcolor(RGB(220, 60, 0));
    solidrectangle(splitScreenX, GROUND_Y, WIDTH, HEIGHT);

    setfillcolor(RGB(255, 140, 0));
    for (int i = splitScreenX; i < WIDTH + 40; i += 40)
    {
        float waveOffset = sinf(lavaWave + static_cast<float>(i) * 0.05f) * 5.0f;
        POINT tri[3] = {
            {i,               static_cast<int>(static_cast<float>(GROUND_Y) - 3.0f + waveOffset)},
            {i + 20,          static_cast<int>(static_cast<float>(GROUND_Y) - 10.0f + waveOffset)},
            {i + 40,          static_cast<int>(static_cast<float>(GROUND_Y) - 3.0f + waveOffset)}
        };
        solidpolygon(tri, 3);
    }
    setfillcolor(RGB(255, 200, 60));
    for (int i = splitScreenX + 20; i < WIDTH + 60; i += 50)
    {
        float waveOffset = sinf(lavaWave + static_cast<float>(i) * 0.08f) * 7.0f;
        POINT tri[3] = {
            {i,               static_cast<int>(static_cast<float>(GROUND_Y) - 6.0f + waveOffset)},
            {i + 15,          static_cast<int>(static_cast<float>(GROUND_Y) - 14.0f + waveOffset)},
            {i + 30,          static_cast<int>(static_cast<float>(GROUND_Y) - 6.0f + waveOffset)}
        };
        solidpolygon(tri, 3);
    }

    setfillcolor(RGB(255, 90, 0));
    for (auto& sp : spouts)
    {
        int sx = static_cast<int>(sp.worldX - cameraX);
        int topY = static_cast<int>(static_cast<float>(GROUND_Y) - sp.riseHeight);
        if (sx > -40 && sx < WIDTH + 40)
        {
            solidrectangle(sx, topY, sx + sp.width, GROUND_Y);
            setfillcolor(RGB(255, 220, 80));
            solidrectangle(sx, topY - 4, sx + sp.width, topY + 6);
            setfillcolor(RGB(255, 90, 0));
        }
    }

    setfillcolor(RGB(160, 120, 60));
    setlinecolor(RGB(80, 60, 30));
    for (auto& blk : blocks)
    {
        int sx = static_cast<int>(blk.worldX - cameraX);
        if (sx > -60 && sx < WIDTH + 60)
        {
            solidrectangle(sx, blk.y, sx + blk.w, blk.y + blk.h);
            rectangle(sx, blk.y, sx + blk.w, blk.y + blk.h);
        }
    }

    setfillcolor(RGB(255, 210, 0));
    setlinecolor(RGB(180, 130, 0));
    for (auto& coin : coins)
    {
        if (coin.exist)
        {
            int sx = static_cast<int>(coin.worldX - cameraX);
            if (sx > -30 && sx < WIDTH + 30)
            {
                solidellipse(sx, coin.y, sx + 24, coin.y + 24);
                ellipse(sx, coin.y, sx + 24, coin.y + 24);
            }
        }
    }

    if (!gameOver)
    {
        int mx = static_cast<int>(mario.x - cameraX);
        int my = static_cast<int>(mario.y);
        static int blinkFrame = 0;
        blinkFrame++;
        bool drawMario = true;
        if (isInvincible)
        {
            if ((blinkFrame / 12) % 12 == 1)
                drawMario = false;
        }
        if (drawMario)
        {
            setfillcolor(RGB(230, 0, 0));
            solidrectangle(mx + 2, my, mx + 30, my + 12);
            setfillcolor(RGB(255, 200, 160));
            solidrectangle(mx + 4, my + 12, mx + 28, my + 22);
            setfillcolor(RGB(230, 0, 0));
            solidrectangle(mx + 2, my + 22, mx + 30, my + 32);
            setfillcolor(RGB(20, 60, 180));
            solidrectangle(mx + 4, my + 32, mx + 28, my + 40);
        }
        if (isInvincible)
        {
            setlinecolor(WHITE);
            setlinestyle(PS_SOLID, 2);
            rectangle(mx - 2, my - 2, mx + 34, my + 42);
        }
    }

    if (deathFlash)
    {
        if (flashAlpha > 120)
        {
            setfillcolor(WHITE);
            solidrectangle(0, 0, WIDTH, HEIGHT);
        }
    }

    settextcolor(WHITE);
    settextstyle(24, 0, _T("宋体"));
    setbkmode(TRANSPARENT);
    TCHAR info[256];
    _stprintf_s(info, _T("剩余时间：%.1f 生命：%.2f 得分：%d"),
        finalRemainTime, lives, coinScore);
    outtextxy(10, 10, info);

    if (gameOver)
    {
        setfillcolor(RGB(0, 0, 0));
        solidrectangle(0, 0, WIDTH, HEIGHT);

        int boxW = 520;
        int boxH = 300;
        int bx = (WIDTH - boxW) / 2;
        int by = (HEIGHT - boxH) / 2;

        setfillcolor(RGB(30, 30, 30));
        setlinecolor(WHITE);
        rectangle(bx, by, bx + boxW, by + boxH);
        solidrectangle(bx, by, bx + boxW, by + boxH);

        static float hue = 0.f;
        hue += 0.6f;
        COLORREF rainbow = HsvToRgb(hue, 0.9f, 0.95f);

        settextstyle(42, 0, _T("微软雅黑"));
        settextcolor(rainbow);
        setbkmode(TRANSPARENT);

        TCHAR buf1[128], buf2[128], buf3[128], buf4[128];
        if (loseByTime)
        {
            _stprintf_s(buf1, _T("时间到！"));
        }
        else
        {
            _stprintf_s(buf1, _T("你输了！再来一次吧！"));
        }
        _stprintf_s(buf2, _T("剩余生命：%.1f"), lives);
        _stprintf_s(buf3, _T("总分数：%d"), coinScore);
        _stprintf_s(buf4, _T("【空格重新开始 | ESC退出】"));

        outtextxy(bx + 160, by + 40, buf1);
        outtextxy(bx + 140, by + 110, buf2);
        outtextxy(bx + 140, by + 160, buf3);
        outtextxy(bx + 110, by + 220, buf4);
    }

    EndBatchDraw();
}

int main()
{
    srand(static_cast<unsigned>(time(NULL)));
    initgraph(WIDTH, HEIGHT);
    setbkmode(TRANSPARENT);

    InitGame();
    while (true)
    {
        Update();
        Render();
        Sleep(16);
    }
    closegraph();
    return 0;
}