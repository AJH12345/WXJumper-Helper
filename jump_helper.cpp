// jump_helper.cpp
// ============================================================
// 微信「跳一跳」辅助工具 (纯 PC 版，直接模拟鼠标长按)
// ------------------------------------------------------------
// 原理：
//   1. 第一次按【空格】：记录鼠标指针位置 = 小人当前位置。
//   2. 第二次按【空格】：记录鼠标指针位置 = 目标落点。
//   3. 计算两点距离，按压时长 = 距离 × 系数。
//   4. 在电脑上模拟「鼠标左键在角色处按下 → 保持时长 → 松开」，
//      完成跳跃（跳一跳由按住时长决定距离，按下位置任意）。
//
// 编译：
//   MinGW : g++ jump_helper.cpp -o jump_helper.exe -luser32
//   MSVC  : cl jump_helper.cpp user32.lib
//
// 用法：运行电脑版跳一跳，鼠标移到角色按空格，再移到目标按空格即可。
// ============================================================

#include <windows.h>
#include <iostream>
#include <cmath>

// MinGW 等环境可能未定义该宏，手动补上（KBDLLHOOKSTRUCT.flags 第0位 = 之前已按下）
#ifndef LLKHF_PREVIOUS
#define LLKHF_PREVIOUS 0x01
#endif

// ====================== 可配置参数 ======================
static double g_coeff = 6.15;    // 按压毫秒 / 屏幕像素，需校准
static int    g_maxHold = 3000; // 按压安全上限(ms)
// ==========================================================

// ===== 全局状态(键盘钩子写入, 主循环消费) =====
static HHOOK  g_hHook = NULL;
static bool   g_pendingSpace = false;
static bool   g_pendingQuit  = false;
static bool   g_pendingReset = false;
static bool   g_coeffChanged = false;

// 模拟鼠标在 at 处按下并保持 ms 毫秒后松开
void pressHold(POINT at, int ms) {
    if (ms < 1) ms = 1;
    if (ms > g_maxHold) ms = g_maxHold;

    SetCursorPos(at.x, at.y);

    INPUT down = {0};
    down.type = INPUT_MOUSE;
    down.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    SendInput(1, &down, sizeof(down));

    Sleep(ms);

    INPUT up = {0};
    up.type = INPUT_MOUSE;
    up.mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(1, &up, sizeof(up));
}

// 全局低级别键盘钩子(任意窗口焦点下都能捕获)
LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && wParam == WM_KEYDOWN) {
        KBDLLHOOKSTRUCT* ks = (KBDLLHOOKSTRUCT*)lParam;
        bool prevDown = (ks->flags & LLKHF_PREVIOUS) != 0; // 0x01 = 自动重复
        switch (ks->vkCode) {
            case VK_SPACE:
                if (!prevDown) g_pendingSpace = true;
                break;
            case 'Q':
                g_pendingQuit = true;
                break;
            case 'R':
                if (!prevDown) g_pendingReset = true;
                break;
            case VK_OEM_PLUS:   // = 键(Shift 为 +)
            case VK_ADD:        // 小键盘 +
                if (!prevDown) { g_coeff += 0.05; g_coeffChanged = true; }
                break;
            case VK_OEM_MINUS:  // - 键
            case VK_SUBTRACT:   // 小键盘 -
                if (!prevDown) { g_coeff = std::max(0.05, g_coeff - 0.05); g_coeffChanged = true; }
                break;
        }
    }
    return CallNextHookEx(g_hHook, nCode, wParam, lParam);
}

int main() {
    SetConsoleOutputCP(65001); // 支持中文输出
    std::cout << "========================================\n";
    std::cout << "   微信「跳一跳」辅助工具 (纯 PC 版)\n";
    std::cout << "========================================\n";

    std::cout << "[*] 当前按压系数: " << g_coeff << " ms / 屏幕像素\n";
    std::cout << "\n操作说明:\n";
    std::cout << "  [空格] 第1次 = 小人当前位置, 第2次 = 目标落点 -> 自动起跳\n";
    std::cout << "  [+] / [-] 增大 / 减小 按压系数 (每次 0.05)\n";
    std::cout << "  [R]  取消本次选择(点错了重来)\n";
    std::cout << "  [Q]  退出\n\n";
    std::cout << "提示: 直接在电脑上玩跳一跳，鼠标移到角色处按空格，\n";
    std::cout << "      再移到目标处按空格，程序会模拟鼠标长按完成跳跃。\n\n";

    POINT src = {0, 0};
    bool haveSrc = false;

    g_hHook = SetWindowsHookEx(WH_KEYBOARD_LL, LowLevelKeyboardProc, GetModuleHandle(NULL), 0);
    if (!g_hHook) {
        std::cerr << "[!] 无法安装键盘钩子，请以管理员权限运行。\n";
        return 1;
    }

    MSG msg;
    while (!g_pendingQuit) {
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (g_coeffChanged) {
            g_coeffChanged = false;
            std::cout << "[*] 按压系数 -> " << g_coeff << " ms/像素\n";
        }
        if (g_pendingReset) {
            g_pendingReset = false;
            haveSrc = false;
            std::cout << "[*] 已重置选择\n";
        }
        if (g_pendingSpace) {
            g_pendingSpace = false;
            POINT p;
            GetCursorPos(&p);
            if (!haveSrc) {
                src = p;
                haveSrc = true;
                std::cout << "① 小人位置: (" << p.x << ", " << p.y << ")\n";
            } else {
                double dx = p.x - src.x;
                double dy = p.y - src.y;
                double dist = std::sqrt(dx * dx + dy * dy);
                int ms = (int)std::round(dist * g_coeff);
                std::cout << "② 目标位置: (" << p.x << ", " << p.y << ")  距离="
                          << (int)ms << " px  按压 " << ms << " ms\n";
                pressHold(src, ms);
                haveSrc = false;
            }
        }
        Sleep(20);
    }

    UnhookWindowsHookEx(g_hHook);
    std::cout << "已退出。\n";
    return 0;
}
