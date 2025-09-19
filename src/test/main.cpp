#include <Windows.h>
#include <iostream>
#include <vector>
#include <thread>
#include <atomic>
#include <map>
#include <cwchar>
#include <string>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "comctl32.lib")
#pragma comment(linker, "/SUBSYSTEM:WINDOWS")

// 虚拟键码映射
std::map<std::wstring, WORD> keyMap = {
    {L"A", 0x41}, {L"B", 0x42}, {L"C", 0x43}, {L"D", 0x44}, {L"E", 0x45},
    {L"F", 0x46}, {L"G", 0x47}, {L"H", 0x48}, {L"I", 0x49}, {L"J", 0x4A},
    {L"K", 0x4B}, {L"L", 0x4C}, {L"M", 0x4D}, {L"N", 0x4E}, {L"O", 0x4F},
    {L"P", 0x50}, {L"Q", 0x51}, {L"R", 0x52}, {L"S", 0x53}, {L"T", 0x54},
    {L"U", 0x55}, {L"V", 0x56}, {L"W", 0x57}, {L"X", 0x58}, {L"Y", 0x59},
    {L"Z", 0x5A},
    {L"0", 0x30}, {L"1", 0x31}, {L"2", 0x32}, {L"3", 0x33}, {L"4", 0x34},
    {L"5", 0x35}, {L"6", 0x36}, {L"7", 0x37}, {L"8", 0x38}, {L"9", 0x39},
    {L"F1", 0x70}, {L"F2", 0x71}, {L"F3", 0x72}, {L"F4", 0x73}, {L"F5", 0x74},
    {L"F6", 0x75}, {L"F7", 0x76}, {L"F8", 0x77}, {L"F9", 0x78}, {L"F10", 0x79},
    {L"F11", 0x7A}, {L"F12", 0x7B},
    {L"SPACE", VK_SPACE}, {L"ENTER", VK_RETURN}, {L"ESC", VK_ESCAPE},
    {L"TAB", VK_TAB}, {L"BACK", VK_BACK},
    {L"LEFT", VK_LEFT}, {L"UP", VK_UP}, {L"RIGHT", VK_RIGHT}, {L"DOWN", VK_DOWN},
    {L"CTRL", VK_CONTROL}, {L"ALT", VK_MENU}, {L"SHIFT", VK_SHIFT},
    {L"INS", VK_INSERT}, {L"DEL", VK_DELETE}, {L"HOME", VK_HOME},
    {L"END", VK_END}, {L"PGUP", VK_PRIOR}, {L"PGDN", VK_NEXT}
};

// 全局变量
std::atomic<bool> running(true);
std::atomic<int> sensitivity(5);
std::wstring targetWindow;
std::wstring upKey = L"T";
std::wstring downKey = L"G";
std::wstring leftKey = L"F";
std::wstring rightKey = L"H";
std::atomic<bool> activeOnly(true);
std::atomic<bool> sendKeys(false);
HWND hMainWnd = NULL;
HWND hStatus = NULL;
std::wstring lastDirection = L"-";

// 获取虚拟键码
WORD GetKeyCode(const std::wstring& keyName) {
    auto it = keyMap.find(keyName);
    if (it != keyMap.end()) {
        return it->second;
    }
    return 0;
}

// 查找目标窗口
HWND FindTargetWindow(const std::wstring& partialTitle) {
    struct WindowSearchData {
        std::wstring partialTitle;
        HWND result = NULL;
    } searchData = { partialTitle };

    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        WindowSearchData* data = reinterpret_cast<WindowSearchData*>(lParam);
        
        // 检查窗口是否可见
        if (!IsWindowVisible(hwnd)) {
            return TRUE;
        }
        
        // 获取窗口标题
        wchar_t title[256];
        GetWindowTextW(hwnd, title, 256);
        
        // 检查标题是否包含搜索字符串
        if (wcsstr(title, data->partialTitle.c_str()) != nullptr) {
            data->result = hwnd;
            return FALSE; // 停止枚举
        }
        
        return TRUE; // 继续枚举
    }, reinterpret_cast<LPARAM>(&searchData));
    
    return searchData.result;
}

// 向窗口发送按键
void SendKeyToWindow(WORD vkCode, HWND hwnd) {
    if (activeOnly) {
        HWND foreground = GetForegroundWindow();
        if (foreground != hwnd) return;
    }
    
    PostMessage(hwnd, WM_KEYDOWN, vkCode, 0);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    PostMessage(hwnd, WM_KEYUP, vkCode, 0);    
}

// 全局模拟按键
void SendKeyGlobal(WORD vkCode) {
    INPUT inputs[2] = {};
    ZeroMemory(inputs, sizeof(inputs));

    // 按键按下
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = vkCode;
    
    // 按键释放
    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = vkCode;
    inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
    
    // 发送输入
    UINT uSent = SendInput(ARRAYSIZE(inputs), inputs, sizeof(INPUT));
    
    if (uSent != ARRAYSIZE(inputs)) {
        if (hStatus) {
            DWORD error = GetLastError();
            wchar_t errorMsg[256];
            swprintf_s(errorMsg, L"全局发送按键失败 (错误: %lu)", error);
            SetWindowTextW(hStatus, errorMsg);
        }
    }
}

void SendKey(WORD vkCode, HWND hwnd = nullptr) {
    return hwnd ? SendKeyToWindow(vkCode, hwnd) : SendKeyGlobal(vkCode);
}

// 鼠标监听线程
void MouseListener() {
    POINT lastPos;
    GetCursorPos(&lastPos);
    
    while (running) {
        POINT currentPos;
        GetCursorPos(&currentPos);
        
        int dx = currentPos.x - lastPos.x;
        int dy = currentPos.y - lastPos.y;
        
        // 计算阈值（灵敏度越高，阈值越低）
        int threshold = 50 / sensitivity;
        
        if (abs(dx) > threshold || abs(dy) > threshold) {
            if (abs(dy) > abs(dx)) { // 垂直移动
                if (dy < 0) { // 向上
                    lastDirection = L"↑";
                    if (sendKeys && !targetWindow.empty()) {
                        HWND hwnd = FindTargetWindow(targetWindow);
                        if (hwnd) {
                            WORD keyCode = GetKeyCode(upKey);
                            if (keyCode) {
                                SendKey(keyCode);
                                if (hStatus) {
                                    std::wstring status = L"发送按键: " + upKey + L" 到窗口: " + targetWindow;
                                    SetWindowTextW(hStatus, status.c_str());
                                }
                            }
                        }
                        else {
                            if (hStatus) {
                                std::wstring status = L"未找到窗口: " + targetWindow;
                                SetWindowTextW(hStatus, status.c_str());
                            }
                        }
                    }
                } else { // 向下
                    lastDirection = L"↓";
                    if (sendKeys && !targetWindow.empty()) {
                        HWND hwnd = FindTargetWindow(targetWindow);
                        if (hwnd) {
                            WORD keyCode = GetKeyCode(downKey);
                            if (keyCode) {
                                SendKey(keyCode);
                                if (hStatus) {
                                    std::wstring status = L"发送按键: " + downKey + L" 到窗口: " + targetWindow;
                                    SetWindowTextW(hStatus, status.c_str());
                                }
                            }
                        }
                        else {
                            if (hStatus) {
                                std::wstring status = L"未找到窗口: " + targetWindow;
                                SetWindowTextW(hStatus, status.c_str());
                            }
                        }
                    }
                }
            } else { // 水平移动
                if (dx > 0) { // 向右
                    lastDirection = L"→";
                    if (sendKeys && !targetWindow.empty()) {
                        HWND hwnd = FindTargetWindow(targetWindow);
                        if (hwnd) {
                            WORD keyCode = GetKeyCode(rightKey);
                            if (keyCode) {
                                SendKey(keyCode);
                                if (hStatus) {
                                    std::wstring status = L"发送按键: " + rightKey + L" 到窗口: " + targetWindow;
                                    SetWindowTextW(hStatus, status.c_str());
                                }
                            }
                        }
                        else {
                            if (hStatus) {
                                std::wstring status = L"未找到窗口: " + targetWindow;
                                SetWindowTextW(hStatus, status.c_str());
                            }
                        }
                    }
                } else { // 向左
                    lastDirection = L"←";
                    if (sendKeys && !targetWindow.empty()) {
                        HWND hwnd = FindTargetWindow(targetWindow);
                        if (hwnd) {
                            WORD keyCode = GetKeyCode(leftKey);
                            if (keyCode) {
                                SendKey(keyCode);
                                if (hStatus) {
                                    std::wstring status = L"发送按键: " + leftKey + L" 到窗口: " + targetWindow;
                                    SetWindowTextW(hStatus, status.c_str());
                                }
                            }
                        }
                        else {
                            if (hStatus) {
                                std::wstring status = L"未找到窗口: " + targetWindow;
                                SetWindowTextW(hStatus, status.c_str());
                            }
                        }
                    }
                }
            }
            
            // 更新最后位置
            lastPos = currentPos;
        }
        
        // 根据灵敏度调整休眠时间
        int sleepTime = 1;//00 / sensitivity;
        std::this_thread::sleep_for(std::chrono::milliseconds(sleepTime));
    }
}

// 窗口过程函数
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static HWND hTargetWnd = NULL;
    static HWND hUpKey = NULL;
    static HWND hDownKey = NULL;
    static HWND hLeftKey = NULL;
    static HWND hRightKey = NULL;
    static HWND hSensitivity = NULL;
    static HWND hActiveOnly = NULL;
    static HWND hStartBtn = NULL;
    static HWND hDirection = NULL;
    
    switch (msg) {
        case WM_CREATE: {
            // 创建控件
            CreateWindowW(L"STATIC", L"目标窗口标题:", WS_VISIBLE | WS_CHILD, 
                          20, 20, 120, 25, hwnd, NULL, NULL, NULL);
            
            hTargetWnd = CreateWindowW(L"EDIT", L"", WS_VISIBLE | WS_CHILD | WS_BORDER, 
                                      150, 20, 300, 25, hwnd, NULL, NULL, NULL);
            
            CreateWindowW(L"STATIC", L"按键映射:", WS_VISIBLE | WS_CHILD, 
                          20, 60, 120, 25, hwnd, NULL, NULL, NULL);
            
            CreateWindowW(L"STATIC", L"向上:", WS_VISIBLE | WS_CHILD, 
                          150, 60, 50, 25, hwnd, NULL, NULL, NULL);
            hUpKey = CreateWindowW(L"EDIT", L"UP", WS_VISIBLE | WS_CHILD | WS_BORDER, 
                                  200, 60, 100, 25, hwnd, NULL, NULL, NULL);
            
            CreateWindowW(L"STATIC", L"向下:", WS_VISIBLE | WS_CHILD, 
                          320, 60, 50, 25, hwnd, NULL, NULL, NULL);
            hDownKey = CreateWindowW(L"EDIT", L"DOWN", WS_VISIBLE | WS_CHILD | WS_BORDER, 
                                    370, 60, 100, 25, hwnd, NULL, NULL, NULL);
            
            CreateWindowW(L"STATIC", L"向左:", WS_VISIBLE | WS_CHILD, 
                          150, 90, 50, 25, hwnd, NULL, NULL, NULL);
            hLeftKey = CreateWindowW(L"EDIT", L"LEFT", WS_VISIBLE | WS_CHILD | WS_BORDER, 
                                    200, 90, 100, 25, hwnd, NULL, NULL, NULL);
            
            CreateWindowW(L"STATIC", L"向右:", WS_VISIBLE | WS_CHILD, 
                          320, 90, 50, 25, hwnd, NULL, NULL, NULL);
            hRightKey = CreateWindowW(L"EDIT", L"RIGHT", WS_VISIBLE | WS_CHILD | WS_BORDER, 
                                     370, 90, 100, 25, hwnd, NULL, NULL, NULL);
            
            CreateWindowW(L"STATIC", L"灵敏度 (1-10):", WS_VISIBLE | WS_CHILD, 
                          20, 130, 120, 25, hwnd, NULL, NULL, NULL);
            hSensitivity = CreateWindowW(L"EDIT", L"5", WS_VISIBLE | WS_CHILD | WS_BORDER, 
                                        150, 130, 100, 25, hwnd, NULL, NULL, NULL);
            
            hActiveOnly = CreateWindowW(L"BUTTON", L"仅当目标窗口激活时发送", 
                                       WS_VISIBLE | WS_CHILD | BS_CHECKBOX, 
                                       20, 170, 250, 25, hwnd, NULL, NULL, NULL);
            SendMessage(hActiveOnly, BM_SETCHECK, BST_CHECKED, 0); // 修复: 使用BM_SETCHECK消息
            
            hStartBtn = CreateWindowW(L"BUTTON", L"开始发送按键", WS_VISIBLE | WS_CHILD, 
                                     300, 170, 150, 30, hwnd, (HMENU)1, NULL, NULL);
            
            CreateWindowW(L"STATIC", L"最后检测方向:", WS_VISIBLE | WS_CHILD, 
                          20, 220, 120, 25, hwnd, NULL, NULL, NULL);
            
            hDirection = CreateWindowW(L"STATIC", L"-", WS_VISIBLE | WS_CHILD | SS_CENTER, 
                                      150, 220, 100, 50, hwnd, NULL, NULL, NULL);
            HFONT hFont = CreateFont(36, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, 
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, 
                                    CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, 
                                    DEFAULT_PITCH | FF_DONTCARE, "Arial");
            SendMessage(hDirection, WM_SETFONT, (WPARAM)hFont, TRUE);
            
            hStatus = CreateWindowW(L"STATIC", L"状态: 准备就绪", 
                                    WS_VISIBLE | WS_CHILD | SS_LEFT,
                                    20, 280, 450, 25, hwnd, NULL, NULL, NULL);
            
            break;
        }
        
        case WM_COMMAND: {
            if (LOWORD(wParam) == 1) { // 开始/停止按钮
                wchar_t buffer[256];
                
                // 获取目标窗口标题
                GetWindowTextW(hTargetWnd, buffer, 256);
                targetWindow = buffer;
                
                // 获取按键设置
                GetWindowTextW(hUpKey, buffer, 256);
                upKey = buffer;
                
                GetWindowTextW(hDownKey, buffer, 256);
                downKey = buffer;
                
                GetWindowTextW(hLeftKey, buffer, 256);
                leftKey = buffer;
                
                GetWindowTextW(hRightKey, buffer, 256);
                rightKey = buffer;
                
                // 获取灵敏度
                GetWindowTextW(hSensitivity, buffer, 256);
                sensitivity = _wtoi(buffer);
                if (sensitivity < 1) sensitivity = 1;
                if (sensitivity > 10) sensitivity = 10;
                
                // 获取激活窗口选项 - 修复: 使用BM_GETCHECK消息
                LRESULT checkState = SendMessage(hActiveOnly, BM_GETCHECK, 0, 0);
                activeOnly = (checkState == BST_CHECKED);
                
                // 切换发送状态
                sendKeys = !sendKeys;
                
                if (sendKeys) {
                    SetWindowTextW(hStartBtn, L"停止发送");
                    SetWindowTextW(hStatus, L"状态: 正在发送按键...");
                } else {
                    SetWindowTextW(hStartBtn, L"开始发送");
                    SetWindowTextW(hStatus, L"状态: 已停止发送");
                }
            }
            break;
        }
        
        case WM_TIMER: {
            // 更新方向显示
            SetWindowTextW(hDirection, lastDirection.c_str());
            break;
        }
        
        case WM_CLOSE:
            running = false;
            DestroyWindow(hwnd);
            break;
            
        case WM_DESTROY:
            PostQuitMessage(0);
            break;
            
        default:
            return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// WinMain 入口函数
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // 注册窗口类
    WNDCLASSW wc = {0};
    wc.lpszClassName = L"MouseDirectionMapper";
    wc.hInstance = hInstance;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW);
    wc.lpfnWndProc = WndProc;
    wc.hCursor = LoadCursor(0, IDC_ARROW);
    
    if (!RegisterClassW(&wc)) {
        MessageBoxW(NULL, L"窗口注册失败!", L"错误", MB_ICONERROR);
        return 1;
    }
    
    // 创建主窗口
    hMainWnd = CreateWindowW(wc.lpszClassName, L"鼠标方向按键映射工具",
                            WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                            CW_USEDEFAULT, CW_USEDEFAULT, 500, 400, 
                            NULL, NULL, hInstance, NULL);
    
    if (!hMainWnd) {
        MessageBoxW(NULL, L"窗口创建失败!", L"错误", MB_ICONERROR);
        return 1;
    }
    
    // 设置定时器更新UI
    SetTimer(hMainWnd, 1, 100, NULL);
    
    // 启动鼠标监听线程
    std::thread mouseThread(MouseListener);
    
    // 消息循环
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    // 清理
    running = false;
    KillTimer(hMainWnd, 1);
    if (mouseThread.joinable()) {
        mouseThread.join();
    }
    
    return (int)msg.wParam;
}