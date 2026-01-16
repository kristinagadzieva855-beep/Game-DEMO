// main.cpp - Windows Forms Shooter with AimBot (REAL GUI)
#define UNICODE
#include <windows.h>
#include <windowsx.h>
#include <vector>
#include <cmath>
#include <string>
#include <sstream>
#include <ctime>
#include <algorithm>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

using namespace std;

// ==================== КОНСТАНТЫ ====================
const int WINDOW_WIDTH = 800;
const int WINDOW_HEIGHT = 600;
const int PLAYER_SIZE = 20;
const int ENEMY_SIZE = 15;
const int BULLET_SIZE = 5;

// ==================== ГЛОБАЛЬНЫЕ ПЕРЕМЕННЫЕ ====================
HWND hwnd;
PAINTSTRUCT ps;
HDC hdc;
HBITMAP hBitmap;
HDC hdcMem;
RECT clientRect;
HFONT hFont;

bool gameRunning = true;
bool aimbotEnabled = false;
int score = 0;
int kills = 0;

// ==================== КЛАССЫ ====================
class Vector2 {
public:
    float x, y;
    
    Vector2(float x = 0, float y = 0) : x(x), y(y) {}
    
    float Distance(const Vector2& other) const {
        return sqrt((x - other.x) * (x - other.x) + (y - other.y) * (y - other.y));
    }
    
    Vector2 Lerp(const Vector2& target, float t) const {
        return Vector2(x + (target.x - x) * t, y + (target.y - y) * t);
    }
};

class Player {
public:
    Vector2 position;
    Vector2 velocity;
    COLORREF color;
    int health;
    bool shooting;
    Vector2 shootDirection;
    
    Player() : position(WINDOW_WIDTH/2, WINDOW_HEIGHT/2), color(RGB(0, 255, 0)), health(100), shooting(false) {}
    
    void Update() {
        position.x += velocity.x;
        position.y += velocity.y;
        
        // Границы экрана
        if (position.x < PLAYER_SIZE) position.x = PLAYER_SIZE;
        if (position.x > WINDOW_WIDTH - PLAYER_SIZE) position.x = WINDOW_WIDTH - PLAYER_SIZE;
        if (position.y < PLAYER_SIZE) position.y = PLAYER_SIZE;
        if (position.y > WINDOW_HEIGHT - PLAYER_SIZE) position.y = WINDOW_HEIGHT - PLAYER_SIZE;
    }
    
    void Draw(HDC hdc) {
        HBRUSH brush = CreateSolidBrush(color);
        HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, brush);
        HPEN pen = CreatePen(PS_SOLID, 2, RGB(0, 200, 0));
        HPEN oldPen = (HPEN)SelectObject(hdc, pen);
        
        // Тело игрока
        Ellipse(hdc, position.x - PLAYER_SIZE, position.y - PLAYER_SIZE,
                       position.x + PLAYER_SIZE, position.y + PLAYER_SIZE);
        
        // Прицел
        MoveToEx(hdc, position.x, position.y, NULL);
        LineTo(hdc, position.x + shootDirection.x * 30, position.y + shootDirection.y * 30);
        
        // Крестик прицела
        Ellipse(hdc, position.x + shootDirection.x * 30 - 5, position.y + shootDirection.y * 30 - 5,
                       position.x + shootDirection.x * 30 + 5, position.y + shootDirection.y * 30 + 5);
        
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(brush);
        DeleteObject(pen);
    }
    
    void Move(float dx, float dy) {
        velocity.x = dx * 5.0f;
        velocity.y = dy * 5.0f;
    }
    
    void AimAt(float targetX, float targetY) {
        float dx = targetX - position.x;
        float dy = targetY - position.y;
        float length = sqrt(dx * dx + dy * dy);
        if (length > 0) {
            shootDirection.x = dx / length;
            shootDirection.y = dy / length;
        }
    }
};

class Enemy {
public:
    Vector2 position;
    Vector2 velocity;
    COLORREF color;
    int health;
    bool alive;
    int type;
    
    Enemy(float x, float y, int type = 0) : position(x, y), alive(true), type(type) {
        color = (type == 0) ? RGB(255, 0, 0) : RGB(255, 100, 0);
        health = 100;
        velocity.x = (rand() % 100 - 50) / 50.0f;
        velocity.y = (rand() % 100 - 50) / 50.0f;
    }
    
    void Update(Player& player) {
        if (!alive) return;
        
        // ИИ врага: преследование игрока
        float dx = player.position.x - position.x;
        float dy = player.position.y - position.y;
        float dist = sqrt(dx * dx + dy * dy);
        
        if (dist > 0 && dist < 300) {
            velocity.x += dx / dist * 0.1f;
            velocity.y += dy / dist * 0.1f;
        }
        
        // Ограничение скорости
        float speed = sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
        if (speed > 2.0f) {
            velocity.x = velocity.x / speed * 2.0f;
            velocity.y = velocity.y / speed * 2.0f;
        }
        
        position.x += velocity.x;
        position.y += velocity.y;
        
        // Отскок от границ
        if (position.x < ENEMY_SIZE || position.x > WINDOW_WIDTH - ENEMY_SIZE) velocity.x *= -1;
        if (position.y < ENEMY_SIZE || position.y > WINDOW_HEIGHT - ENEMY_SIZE) velocity.y *= -1;
    }
    
    void Draw(HDC hdc) {
        if (!alive) return;
        
        HBRUSH brush = CreateSolidBrush(color);
        HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, brush);
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(100, 0, 0));
        HPEN oldPen = (HPEN)SelectObject(hdc, pen);
        
        if (type == 0) {
            // Обычный враг - треугольник
            POINT points[3] = {
                {position.x, position.y - ENEMY_SIZE},
                {position.x - ENEMY_SIZE, position.y + ENEMY_SIZE},
                {position.x + ENEMY_SIZE, position.y + ENEMY_SIZE}
            };
            Polygon(hdc, points, 3);
        } else {
            // Босс - квадрат
            Rectangle(hdc, position.x - ENEMY_SIZE, position.y - ENEMY_SIZE,
                            position.x + ENEMY_SIZE, position.y + ENEMY_SIZE);
        }
        
        // Полоска здоровья
        int healthWidth = (ENEMY_SIZE * 2 * health) / 100;
        HBRUSH healthBrush = CreateSolidBrush(RGB(0, 255, 0));
        HBRUSH healthBrushRed = CreateSolidBrush(RGB(255, 0, 0));
        
        Rectangle(hdc, position.x - ENEMY_SIZE, position.y - ENEMY_SIZE - 10,
                        position.x - ENEMY_SIZE + healthWidth, position.y - ENEMY_SIZE - 5);
        
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(brush);
        DeleteObject(pen);
        DeleteObject(healthBrush);
        DeleteObject(healthBrushRed);
    }
    
    bool CheckHit(const Vector2& bulletPos, float radius) {
        if (!alive) return false;
        return position.Distance(bulletPos) < (ENEMY_SIZE + radius);
    }
};

class Bullet {
public:
    Vector2 position;
    Vector2 velocity;
    COLORREF color;
    bool active;
    float lifetime;
    
    Bullet() : active(false), lifetime(0) {}
    
    void Shoot(const Vector2& startPos, const Vector2& direction) {
        position = startPos;
        velocity.x = direction.x * 10.0f;
        velocity.y = direction.y * 10.0f;
        color = RGB(255, 255, 0);
        active = true;
        lifetime = 100.0f;
    }
    
    void Update() {
        if (!active) return;
        
        position.x += velocity.x;
        position.y += velocity.y;
        lifetime -= 1.0f;
        
        if (lifetime <= 0 || 
            position.x < 0 || position.x > WINDOW_WIDTH ||
            position.y < 0 || position.y > WINDOW_HEIGHT) {
            active = false;
        }
    }
    
    void Draw(HDC hdc) {
        if (!active) return;
        
        HBRUSH brush = CreateSolidBrush(color);
        HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, brush);
        
        Ellipse(hdc, position.x - BULLET_SIZE, position.y - BULLET_SIZE,
                       position.x + BULLET_SIZE, position.y + BULLET_SIZE);
        
        SelectObject(hdc, oldBrush);
        DeleteObject(brush);
    }
};

// ==================== ГЛОБАЛЬНЫЕ ОБЪЕКТЫ ====================
Player player;
vector<Enemy> enemies;
vector<Bullet> bullets(100);
int currentBullet = 0;
clock_t lastEnemySpawn = 0;
clock_t lastAimUpdate = 0;

// ==================== AIMBOT СИСТЕМА ====================
void UpdateAimBot() {
    if (!aimbotEnabled || enemies.empty()) return;
    
    float closestDist = 999999;
    Enemy* closestEnemy = nullptr;
    
    for (auto& enemy : enemies) {
        if (!enemy.alive) continue;
        
        float dist = player.position.Distance(enemy.position);
        if (dist < closestDist) {
            closestDist = dist;
            closestEnemy = &enemy;
        }
    }
    
    if (closestEnemy && closestDist < 500) {
        player.AimAt(closestEnemy->position.x, closestEnemy->position.y);
        
        // Автоматическая стрельба
        if (closestDist < 200 && (clock() - lastAimUpdate) > 300) {
            bullets[currentBullet].Shoot(player.position, player.shootDirection);
            currentBullet = (currentBullet + 1) % bullets.size();
            lastAimUpdate = clock();
        }
    }
}

// ==================== ИНИЦИАЛИЗАЦИЯ ====================
void InitGame() {
    srand(time(NULL));
    player = Player();
    
    // Создаем начальных врагов
    for (int i = 0; i < 5; i++) {
        enemies.push_back(Enemy(rand() % (WINDOW_WIDTH - 100) + 50, 
                                rand() % (WINDOW_HEIGHT - 100) + 50));
    }
    
    // Создаем босса
    enemies.push_back(Enemy(WINDOW_WIDTH - 100, 100, 1));
}

// ==================== ОБНОВЛЕНИЕ ИГРЫ ====================
void UpdateGame() {
    if (!gameRunning) return;
    
    player.Update();
    UpdateAimBot();
    
    // Обновление пуль
    for (auto& bullet : bullets) {
        if (bullet.active) {
            bullet.Update();
            
            // Проверка попаданий
            for (auto& enemy : enemies) {
                if (enemy.alive && enemy.CheckHit(bullet.position, BULLET_SIZE)) {
                    enemy.health -= 25;
                    bullet.active = false;
                    
                    if (enemy.health <= 0) {
                        enemy.alive = false;
                        kills++;
                        score += (enemy.type == 0) ? 100 : 500;
                    }
                    break;
                }
            }
        }
    }
    
    // Обновление врагов
    for (auto& enemy : enemies) {
        enemy.Update(player);
        
        // Проверка столкновения с игроком
        if (enemy.alive && player.position.Distance(enemy.position) < (PLAYER_SIZE + ENEMY_SIZE)) {
            player.health -= 1;
        }
    }
    
    // Спавн новых врагов
    if ((clock() - lastEnemySpawn) > 3000 && enemies.size() < 15) {
        enemies.push_back(Enemy(rand() % (WINDOW_WIDTH - 100) + 50, 
                                rand() % (WINDOW_HEIGHT - 100) + 50,
                                (rand() % 5 == 0) ? 1 : 0));
        lastEnemySpawn = clock();
    }
    
    // Удаление мертвых врагов
    enemies.erase(
        remove_if(enemies.begin(), enemies.end(), 
                  [](const Enemy& e) { return !e.alive && e.health <= 0; }),
        enemies.end()
    );
    
    // Конец игры
    if (player.health <= 0) {
        gameRunning = false;
    }
}

// ==================== ОТРИСОВКА ====================
void DrawGame(HDC hdc) {
    // Очистка экрана
    HBRUSH bgBrush = CreateSolidBrush(RGB(15, 15, 35));
    FillRect(hdc, &clientRect, bgBrush);
    DeleteObject(bgBrush);
    
    // Отрисовка сетки фона
    HPEN gridPen = CreatePen(PS_SOLID, 1, RGB(30, 30, 60));
    HPEN oldPen = (HPEN)SelectObject(hdc, gridPen);
    
    for (int x = 0; x < clientRect.right; x += 40) {
        MoveToEx(hdc, x, 0, NULL);
        LineTo(hdc, x, clientRect.bottom);
    }
    for (int y = 0; y < clientRect.bottom; y += 40) {
        MoveToEx(hdc, 0, y, NULL);
        LineTo(hdc, clientRect.right, y);
    }
    
    SelectObject(hdc, oldPen);
    DeleteObject(gridPen);
    
    // Отрисовка врагов
    for (auto& enemy : enemies) {
        enemy.Draw(hdc);
    }
    
    // Отрисовка пуль
    for (auto& bullet : bullets) {
        if (bullet.active) {
            bullet.Draw(hdc);
        }
    }
    
    // Отрисовка игрока
    player.Draw(hdc);
    
    // Отрисовка HUD
    HFONT oldFont = (HFONT)SelectObject(hdc, hFont);
    SetBkMode(hdc, TRANSPARENT);
    
    // Панель статистики
    HBRUSH hudBrush = CreateSolidBrush(RGB(40, 40, 80));
    RECT hudRect = {0, 0, WINDOW_WIDTH, 40};
    FillRect(hdc, &hudRect, hudBrush);
    DeleteObject(hudBrush);
    
    // Текст статистики
    SetTextColor(hdc, RGB(255, 255, 255));
    
    stringstream ss;
    ss << "Score: " << score << " | Kills: " << kills << " | Health: " << player.health;
    string stats = ss.str();
    TextOutA(hdc, 10, 10, stats.c_str(), stats.length());
    
    ss.str("");
    ss << "AimBot: " << (aimbotEnabled ? "ON" : "OFF") << " | Enemies: " << enemies.size();
    string status = ss.str();
    TextOutA(hdc, 10, 30, status.c_str(), status.length());
    
    // Инструкции
    string instructions = "WASD: Move | Mouse: Aim | LMB: Shoot | F1: Toggle AimBot | R: Restart";
    TextOutA(hdc, WINDOW_WIDTH - 450, 10, instructions.c_str(), instructions.length());
    
    // Конец игры
    if (!gameRunning) {
        RECT gameOverRect = {WINDOW_WIDTH/2 - 150, WINDOW_HEIGHT/2 - 100,
                            WINDOW_WIDTH/2 + 150, WINDOW_HEIGHT/2 + 100};
        HBRUSH gameOverBrush = CreateSolidBrush(RGB(0, 0, 0));
        FillRect(hdc, &gameOverRect, gameOverBrush);
        DeleteObject(gameOverBrush);
        
        SetTextColor(hdc, RGB(255, 50, 50));
        string gameOver = "GAME OVER";
        TextOutA(hdc, WINDOW_WIDTH/2 - 50, WINDOW_HEIGHT/2 - 50, gameOver.c_str(), gameOver.length());
        
        ss.str("");
        ss << "Final Score: " << score;
        string finalScore = ss.str();
        TextOutA(hdc, WINDOW_WIDTH/2 - 60, WINDOW_HEIGHT/2, finalScore.c_str(), finalScore.length());
        
        string restart = "Press R to restart";
        TextOutA(hdc, WINDOW_WIDTH/2 - 70, WINDOW_HEIGHT/2 + 50, restart.c_str(), restart.length());
    }
    
    SelectObject(hdc, oldFont);
}

// ==================== ОБРАБОТЧИКИ СОБЫТИЙ ====================
void OnMouseMove(int x, int y) {
    player.AimAt(x, y);
}

void OnMouseClick(int x, int y, bool leftButton) {
    if (leftButton && gameRunning) {
        player.AimAt(x, y);
        bullets[currentBullet].Shoot(player.position, player.shootDirection);
        currentBullet = (currentBullet + 1) % bullets.size();
    }
}

void OnKeyDown(WPARAM wParam) {
    switch (wParam) {
        case 'W': case VK_UP: player.Move(0, -1); break;
        case 'S': case VK_DOWN: player.Move(0, 1); break;
        case 'A': case VK_LEFT: player.Move(-1, 0); break;
        case 'D': case VK_RIGHT: player.Move(1, 0); break;
        case VK_F1: aimbotEnabled = !aimbotEnabled; break;
        case 'R': 
            if (!gameRunning) {
                InitGame();
                gameRunning = true;
                score = 0;
                kills = 0;
            }
            break;
        case VK_ESCAPE: gameRunning = !gameRunning; break;
    }
}

void OnKeyUp(WPARAM wParam) {
    switch (wParam) {
        case 'W': case 'S': case VK_UP: case VK_DOWN: 
            player.Move(0, 0); 
            break;
        case 'A': case 'D': case VK_LEFT: case VK_RIGHT: 
            player.Move(0, 0); 
            break;
    }
}

// ==================== ОКНО WINDOWS ====================
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE:
            // Создаем шрифт
            hFont = CreateFont(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Arial");
            InitGame();
            SetTimer(hwnd, 1, 16, NULL); // ~60 FPS
            return 0;
            
        case WM_TIMER:
            if (gameRunning) {
                UpdateGame();
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
            
        case WM_PAINT:
            hdc = BeginPaint(hwnd, &ps);
            GetClientRect(hwnd, &clientRect);
            
            // Двойная буферизация
            hdcMem = CreateCompatibleDC(hdc);
            hBitmap = CreateCompatibleBitmap(hdc, clientRect.right, clientRect.bottom);
            SelectObject(hdcMem, hBitmap);
            
            // Рисуем в буфере
            DrawGame(hdcMem);
            
            // Копируем на экран
            BitBlt(hdc, 0, 0, clientRect.right, clientRect.bottom, hdcMem, 0, 0, SRCCOPY);
            
            // Очистка
            DeleteDC(hdcMem);
            DeleteObject(hBitmap);
            
            EndPaint(hwnd, &ps);
            return 0;
            
        case WM_MOUSEMOVE:
            OnMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
            
        case WM_LBUTTONDOWN:
            OnMouseClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), true);
            return 0;
            
        case WM_KEYDOWN:
            OnKeyDown(wParam);
            return 0;
            
        case WM_KEYUP:
            OnKeyUp(wParam);
            return 0;
            
        case WM_ERASEBKGND:
            return 1; // Предотвращаем мерцание
            
        case WM_DESTROY:
            DeleteObject(hFont);
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

// ==================== ТОЧКА ВХОДА ====================
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // Регистрация класса окна
    const WCHAR CLASS_NAME[] = L"ShooterWindowClass";

    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_CROSS);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    
    RegisterClass(&wc);
    
    // Создание окна
    hwnd = CreateWindowEx(
        0,
        CLASS_NAME,
        "Old School Shooter with AimBot - F1: Toggle AimBot | WASD: Move | Mouse: Aim | LMB: Shoot",
        WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT,
        WINDOW_WIDTH, WINDOW_HEIGHT,
        NULL, NULL, hInstance, NULL
    );
    
    if (hwnd == NULL) return 0;
    
    // Показ окна
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
    
    // Цикл сообщений
    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    return 0;
}