/**
 * NeuroShell v4.0 - Win32 Tabbed AI Terminal
 * Adds black theme, multiple tabs (+), and history option.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <richedit.h>
#include <dwmapi.h>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <algorithm>
#include <sstream>
#include <cctype>

#include "AIClient.h"
#include "ShellExecutor.h"
#include "ConfigManager.h"
#include "SafetyPolicy.h"
#include "TaskEngine.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "dwmapi.lib")

#define IDC_TERM_BASE      2000
#define IDC_STAT           102
#define IDC_TABS           103
#define IDC_BTN_ADD_TAB    104
#define IDC_BTN_HISTORY    105
#define IDC_HISTORY_PANEL  106
#define IDC_HISTORY_LIST   107

#define WM_TERM_LOG        (WM_USER + 1)
#define WM_TERM_PROMPT     (WM_USER + 2)
#define WM_TERM_STATUS     (WM_USER + 3)

// Pure black terminal theme.
#define CLR_BG        RGB(0, 0, 0)
#define CLR_PROMPT    RGB(80, 220, 130)
#define CLR_INPUT     RGB(255, 215, 90)
#define CLR_OUTPUT    RGB(220, 220, 220)
#define CLR_AI        RGB(0, 200, 255)
#define CLR_WARN      RGB(255, 90, 90)
#define CLR_GRAY      RGB(95, 95, 95)
#define CLR_GREEN     RGB(90, 225, 110)
#define CLR_INFO      RGB(170, 170, 200)

struct TerminalTab {
    int id = 0;
    std::wstring title;
    HWND hTerm = NULL;
    WNDPROC origProc = NULL;
    bool busy = false;
    bool awaitConfirm = false;
    std::string confirmCmd;
    std::wstring confirmMode = L"executed";
    bool requireExactYes = false;
    std::string exactToken = "YES";
    TaskPlan activeTask;
    size_t activeTaskStep = 0;
    bool taskRunning = false;
    bool taskAuto = false;
    std::vector<std::wstring> history;
    int histIdx = -1;
    LONG promptStart = 0;
};

struct LogMsg {
    int tabId;
    std::wstring text;
    COLORREF color;
};

struct StatusMsg {
    int tabId;
    std::wstring text;
};

struct HistoryEntry {
    SYSTEMTIME when = {};
    int tabId = 0;
    std::wstring tabTitle;
    std::wstring command;
    std::wstring mode;
};

HWND g_hWnd = NULL;
HWND g_hStatus = NULL;
HWND g_hTabs = NULL;
HWND g_hAddTab = NULL;
HWND g_hHistory = NULL;
HWND g_hHistoryPanel = NULL;
HWND g_hHistoryList = NULL;
HFONT g_hFont = NULL;
HWND g_hHistoryHeader = NULL;
UINT_PTR g_loaderTimer = 0;
int g_loaderPhase = 0;

std::vector<TerminalTab> g_tabs;
int g_activeTabIndex = -1;
int g_nextTabId = 1;
bool g_historyVisible = true;
std::mutex g_stateMtx;
std::vector<HistoryEntry> g_historyEntries;

// ---------------- String helpers ----------------
std::wstring ToW(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring out(n - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &out[0], n);
    return out;
}

std::string ToA(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(n - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &out[0], n, nullptr, nullptr);
    return out;
}

std::string Trim(std::string s) {
    size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::string LowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string NormalizeUserCommand(const std::string& raw) {
    std::string cmd = Trim(raw);
    if (cmd.empty()) return cmd;

    std::string lower = LowerCopy(cmd);

    // Common typo normalization for high-frequency intents.
    if (lower == "task bild") return "/task build";
    if (lower.rfind("task bild ", 0) == 0) {
        return "/task build " + cmd.substr(10);
    }

    // Allow slashless app commands for better UX.
    const std::vector<std::string> slashless = {
        "task", "model", "policy", "history", "help", "clear", "exit", "key"
    };
    if (lower == "local" || lower.rfind("local ", 0) == 0) {
        return "/model local" + cmd.substr(5);
    }
    for (const auto& k : slashless) {
        if (lower == k || lower.rfind(k + " ", 0) == 0) {
            return "/" + cmd;
        }
    }

    return cmd;
}

std::wstring FormatTimestamp(const SYSTEMTIME& st) {
    wchar_t buf[64];
    swprintf_s(buf, L"%04d-%02d-%02d %02d:%02d:%02d",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

void RefreshHistoryList() {
    if (!g_hHistoryList) return;
    ListView_DeleteAllItems(g_hHistoryList);

    if (g_historyEntries.empty()) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = 0;
        item.pszText = const_cast<LPWSTR>(L"No commands yet");
        ListView_InsertItem(g_hHistoryList, &item);
        ListView_SetItemText(g_hHistoryList, 0, 1, const_cast<LPWSTR>(L"-"));
        ListView_SetItemText(g_hHistoryList, 0, 2, const_cast<LPWSTR>(L"-"));
        ListView_SetItemText(g_hHistoryList, 0, 3, const_cast<LPWSTR>(L"Type a command to populate history"));
        return;
    }

    int row = 0;
    for (auto it = g_historyEntries.rbegin(); it != g_historyEntries.rend(); ++it, ++row) {
        LVITEMW item = {};
        item.mask = LVIF_TEXT;
        item.iItem = row;

        std::wstring ts = FormatTimestamp(it->when);
        item.pszText = const_cast<LPWSTR>(ts.c_str());
        ListView_InsertItem(g_hHistoryList, &item);

        ListView_SetItemText(g_hHistoryList, row, 1, const_cast<LPWSTR>(it->tabTitle.c_str()));
        ListView_SetItemText(g_hHistoryList, row, 2, const_cast<LPWSTR>(it->mode.c_str()));
        ListView_SetItemText(g_hHistoryList, row, 3, const_cast<LPWSTR>(it->command.c_str()));
    }
}

void AddHistoryEntry(int tabId, const std::wstring& tabTitle, const std::wstring& command, const std::wstring& mode) {
    HistoryEntry e;
    GetLocalTime(&e.when);
    e.tabId = tabId;
    e.tabTitle = tabTitle;
    e.command = command;
    e.mode = mode;
    g_historyEntries.push_back(e);
    if (g_historyEntries.size() > 1000) {
        g_historyEntries.erase(g_historyEntries.begin());
    }
    RefreshHistoryList();
}

// ---------------- Tab helpers ----------------
int FindTabIndexById(int id) {
    for (size_t i = 0; i < g_tabs.size(); ++i) {
        if (g_tabs[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

int FindTabIndexByHwnd(HWND hTerm) {
    for (size_t i = 0; i < g_tabs.size(); ++i) {
        if (g_tabs[i].hTerm == hTerm) return static_cast<int>(i);
    }
    return -1;
}

TerminalTab* ActiveTab() {
    if (g_activeTabIndex < 0 || g_activeTabIndex >= static_cast<int>(g_tabs.size())) return nullptr;
    return &g_tabs[g_activeTabIndex];
}

void UpdateStatusForActive(const std::wstring& fallback = L"  Ready") {
    TerminalTab* tab = ActiveTab();
    if (!tab) {
        SetWindowTextW(g_hStatus, L"  Ready");
        return;
    }
    if (tab->awaitConfirm) {
        SetWindowTextW(g_hStatus, tab->requireExactYes ? L"  Awaiting confirmation (YES)" : L"  Awaiting confirmation (Y/n)");
    } else if (tab->busy) {
        SetWindowTextW(g_hStatus, L"  Running...");
    } else {
        SetWindowTextW(g_hStatus, fallback.c_str());
    }
}

std::wstring BuildLoadingText(const std::wstring& base) {
    static const wchar_t* dots[] = {L"", L".", L"..", L"..."};
    return base + dots[g_loaderPhase % 4];
}

void RefreshStatusForActiveTab() {
    TerminalTab* tab = ActiveTab();
    if (!tab) {
        SetWindowTextW(g_hStatus, L"  Ready");
        return;
    }

    if (tab->awaitConfirm) {
        const std::wstring base = tab->requireExactYes ? L"  Awaiting confirmation (YES)" : L"  Awaiting confirmation (Y/n)";
        const std::wstring text = BuildLoadingText(base);
        SetWindowTextW(g_hStatus, text.c_str());
    } else if (tab->busy) {
        const std::wstring text = BuildLoadingText(L"  AI thinking");
        SetWindowTextW(g_hStatus, text.c_str());
    }
}

void UpdateHistoryHeader() {
    if (!g_hHistoryHeader) return;
    SetWindowTextW(g_hHistoryHeader, g_historyVisible ? L"Recent Commands" : L"Recent Commands (hidden)");
}

void LayoutHistoryPane(HWND hwnd) {
    if (!g_hHistoryPanel || !g_hHistoryList) return;

    RECT client = {};
    GetClientRect(hwnd, &client);

    int W = client.right - client.left;
    int H = client.bottom - client.top;
    RECT statusRect = {};
    GetWindowRect(g_hStatus, &statusRect);
    int statusH = statusRect.bottom - statusRect.top;

    const int topH = 36;
    const int sidePanelW = g_historyVisible ? 440 : 0;
    const int historyGap = 10;
    const int headerH = 24;

    if (g_historyVisible) {
        ShowWindow(g_hHistoryPanel, SW_SHOW);
        SetWindowPos(g_hHistoryPanel, NULL, W - sidePanelW, topH, sidePanelW, H - topH - statusH, SWP_NOZORDER);
        SetWindowPos(g_hHistoryHeader, NULL, historyGap, 6, sidePanelW - (historyGap * 2), headerH, SWP_NOZORDER);
        SetWindowPos(g_hHistoryList, NULL, historyGap, 32, sidePanelW - (historyGap * 2), H - topH - statusH - 40, SWP_NOZORDER);

        ListView_SetColumnWidth(g_hHistoryList, 0, 130);
        ListView_SetColumnWidth(g_hHistoryList, 1, 70);
        ListView_SetColumnWidth(g_hHistoryList, 2, 90);
        ListView_SetColumnWidth(g_hHistoryList, 3, max(160, sidePanelW - 320));
    } else {
        ShowWindow(g_hHistoryPanel, SW_HIDE);
    }

    int termWidth = W - sidePanelW;
    if (termWidth < 200) termWidth = 200;

    for (auto& tab : g_tabs) {
        SetWindowPos(tab.hTerm, NULL, 0, topH, termWidth, H - topH - statusH, SWP_NOZORDER);
    }
}

void ShowOnlyActiveTerm() {
    for (size_t i = 0; i < g_tabs.size(); ++i) {
        const bool active = (static_cast<int>(i) == g_activeTabIndex);
        ShowWindow(g_tabs[i].hTerm, active ? SW_SHOW : SW_HIDE);
        EnableWindow(g_tabs[i].hTerm, active ? TRUE : FALSE);
        if (active) {
            BringWindowToTop(g_tabs[i].hTerm);
        }
    }
    TerminalTab* tab = ActiveTab();
    if (tab) SetFocus(tab->hTerm);
}

// ---------------- Terminal rendering ----------------
void TermAppend(int tabIndex, const std::wstring& text, COLORREF clr) {
    if (tabIndex < 0 || tabIndex >= static_cast<int>(g_tabs.size())) return;
    HWND hTerm = g_tabs[tabIndex].hTerm;

    GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
    LRESULT len = SendMessage(hTerm, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    SendMessage(hTerm, EM_SETSEL, len, len);

    CHARFORMAT2W cf = {};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR | CFM_SIZE | CFM_FACE;
    cf.dwEffects = 0;
    cf.crTextColor = clr;
    cf.yHeight = 185;
    wcsncpy_s(cf.szFaceName, LF_FACESIZE, L"Consolas", _TRUNCATE);

    SendMessage(hTerm, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SendMessage(hTerm, EM_REPLACESEL, FALSE, (LPARAM)text.c_str());
    SendMessage(hTerm, WM_VSCROLL, SB_BOTTOM, 0);
}

void TermLine(int tabIndex, const std::wstring& text, COLORREF clr = CLR_OUTPUT) {
    TermAppend(tabIndex, text + L"\r\n", clr);
}

void PrintPrompt(int tabIndex) {
    if (tabIndex < 0 || tabIndex >= static_cast<int>(g_tabs.size())) return;
    TermAppend(tabIndex, L"\r\n>> ", CLR_PROMPT);

    HWND hTerm = g_tabs[tabIndex].hTerm;
    GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
    g_tabs[tabIndex].promptStart = (LONG)SendMessage(hTerm, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    SendMessage(hTerm, EM_SETSEL, g_tabs[tabIndex].promptStart, g_tabs[tabIndex].promptStart);

    CHARFORMAT2W cf = {};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR | CFM_SIZE | CFM_FACE;
    cf.crTextColor = CLR_INPUT;
    cf.yHeight = 185;
    wcsncpy_s(cf.szFaceName, LF_FACESIZE, L"Consolas", _TRUNCATE);
    SendMessage(hTerm, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SendMessage(hTerm, WM_VSCROLL, SB_BOTTOM, 0);
}

void PrintBanner(int tabIndex) {
    TermLine(tabIndex, L"  NeuroShell v4.0  --  AI-Powered Terminal", CLR_AI);
    TermLine(tabIndex, L"  -------------------------------------------------", CLR_GRAY);
    TermLine(tabIndex, L"  Type any shell command and press Enter.", CLR_INFO);
    TermLine(tabIndex, L"  Or type plain English and AI will translate it.", CLR_INFO);
    TermLine(tabIndex, L"  /key [provider] [KEY]  /model [name]  /task [goal]  /clear  /history  /help  /exit", CLR_GRAY);
    TermLine(tabIndex, L"  -------------------------------------------------", CLR_GRAY);

    ConfigManager::loadConfig();
    const std::string geminiKey = ConfigManager::getApiKey("gemini");
    const std::string groqKey = ConfigManager::getApiKey("groq");
    AIClient::setGeminiApiKey(geminiKey);
    AIClient::setGroqApiKey(groqKey);

    if (geminiKey.empty() && groqKey.empty()) {
        TermLine(tabIndex, L"  [!] No cloud keys set. Use /key groq YOUR_KEY or /key gemini YOUR_KEY", CLR_WARN);
    } else {
        if (!groqKey.empty()) TermLine(tabIndex, L"  [OK] Groq key loaded.", CLR_GREEN);
        if (!geminiKey.empty()) TermLine(tabIndex, L"  [OK] Gemini key loaded.", CLR_GREEN);
    }
    TermLine(tabIndex, ToW("  [Keys File] " + ConfigManager::getWorkspaceConfigPath()), CLR_GRAY);
    TermLine(tabIndex, ToW("  [Policy] " + SafetyPolicy::modeLabel(SafetyPolicy::getMode())), CLR_INFO);
}

std::wstring GetCurrentInput(int tabIndex) {
    if (tabIndex < 0 || tabIndex >= static_cast<int>(g_tabs.size())) return L"";
    HWND hTerm = g_tabs[tabIndex].hTerm;

    GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
    LRESULT total = SendMessage(hTerm, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    if (total <= g_tabs[tabIndex].promptStart) return L"";

    std::wstring buf((size_t)(total - g_tabs[tabIndex].promptStart) + 1, L'\0');
    TEXTRANGEW tr;
    tr.chrg.cpMin = g_tabs[tabIndex].promptStart;
    tr.chrg.cpMax = (LONG)total;
    tr.lpstrText = &buf[0];
    SendMessage(hTerm, EM_GETTEXTRANGE, 0, (LPARAM)&tr);
    buf.resize(wcslen(buf.c_str()));
    while (!buf.empty() && (buf.back() == L'\r' || buf.back() == L'\n')) buf.pop_back();
    return buf;
}

// ---------------- Intent detection ----------------
static const char* g_knownCmds[] = {
    "dir","cd","echo","mkdir","md","rmdir","rd","del","copy","move",
    "ren","rename","type","set","cls","exit","ping","ipconfig","netstat",
    "tasklist","taskkill","start","where","whoami","systeminfo","tree",
    "findstr","find","sort","more","cat","ls","pwd","touch","grep","curl",
    "powershell","python","node","npm","git","code","notepad","calc",
    "explorer","wmic","sc","net","nslookup","tracert","wsl","cmake","make",
    "cargo","go","java","javac","pip","conda","chkdsk","sfc","attrib",
    "icacls","diskpart","/key","/model","/policy","/task","/clear","/history","/help","/exit","ask"
};

bool IsNaturalLanguage(const std::string& cmd) {
    const bool hasSpaces = (cmd.find(' ') != std::string::npos);
    const bool hasPathChars = (cmd.find(':') != std::string::npos || cmd.find('\\') != std::string::npos);
    if (!hasSpaces || hasPathChars) return false;

    std::istringstream iss(cmd);
    std::string first;
    iss >> first;
    first = LowerCopy(first);

    bool isKnown = false;
    for (const auto& k : g_knownCmds) {
        if (first == k) {
            isKnown = true;
            break;
        }
    }
    if (!isKnown) return true;

    if (first == "make") {
        std::vector<std::string> tokens;
        iss.clear();
        iss.str(cmd);
        std::string token;
        while (iss >> token) tokens.push_back(LowerCopy(token));

        if (tokens.size() >= 2) {
            const std::string& second = tokens[1];
            if (second == "a" || second == "an" || second == "the" || second == "new" ||
                second == "folder" || second == "directory" || second == "file" ||
                second == "named" || second == "called") {
                return true;
            }
        }
        for (const auto& t : tokens) {
            if (t == "folder" || t == "directory" || t == "file") return true;
        }
    }

    return false;
}

// ---------------- UI messaging ----------------
void PostLog(int tabId, const std::wstring& text, COLORREF color = CLR_OUTPUT) {
    LogMsg* msg = new LogMsg{ tabId, text + L"\r\n", color };
    PostMessage(g_hWnd, WM_TERM_LOG, (WPARAM)msg, 0);
}

void PostPrompt(int tabId) {
    PostMessage(g_hWnd, WM_TERM_PROMPT, (WPARAM)tabId, 0);
}

void PostStatus(int tabId, const std::wstring& text) {
    StatusMsg* msg = new StatusMsg{ tabId, text };
    PostMessage(g_hWnd, WM_TERM_STATUS, (WPARAM)msg, 0);
}

// ---------------- Actions ----------------
void ExecuteConfirmedShellCommand(int tabId, const std::string& cmd, const std::wstring& mode);
void QueueTaskStep(int tabIndex);

void ArmCommandConfirmation(int tabIndex, const std::string& command, const std::wstring& mode, const std::wstring& contextLine) {
    if (tabIndex < 0 || tabIndex >= static_cast<int>(g_tabs.size())) return;
    TerminalTab& tab = g_tabs[tabIndex];

    PolicyDecision policy = SafetyPolicy::evaluate(command);
    if (policy.blocked) {
        PostLog(tab.id, ToW("  [Blocked] " + policy.reason), CLR_WARN);
        PostStatus(tab.id, L"  Blocked by safety policy");
        PostPrompt(tab.id);
        return;
    }

    tab.confirmCmd = command;
    tab.confirmMode = mode;
    tab.awaitConfirm = true;
    tab.requireExactYes = policy.requireExactYes;

    const std::wstring confirmHint = tab.requireExactYes
        ? L"Type YES to execute"
        : L"Execute this command? (Y/n)";

    PostLog(tab.id, L"  ------------------------------------------", CLR_GRAY);
    if (!contextLine.empty()) {
        PostLog(tab.id, contextLine, CLR_INFO);
    }
    PostLog(tab.id, ToW("  Command:     " + command), CLR_AI);
    PostLog(tab.id, ToW("  Risk:        " + SafetyPolicy::riskLabel(policy.level) + " - " + policy.reason),
        policy.level == RiskLevel::Low ? CLR_INFO : CLR_WARN);
    PostLog(tab.id, L"  " + confirmHint, CLR_INPUT);
    PostLog(tab.id, L"  ------------------------------------------", CLR_GRAY);
    PostStatus(tab.id, tab.requireExactYes ? L"  Awaiting confirmation (YES)" : L"  Awaiting confirmation (Y/n)");
    PostPrompt(tab.id);
}

void QueueTaskStep(int tabIndex) {
    if (tabIndex < 0 || tabIndex >= static_cast<int>(g_tabs.size())) return;
    TerminalTab& tab = g_tabs[tabIndex];
    if (!tab.taskRunning || tab.activeTask.steps.empty() || tab.activeTaskStep >= tab.activeTask.steps.size()) return;

    const TaskStep& step = tab.activeTask.steps[tab.activeTaskStep];
    const std::wstring ctx = L"  Task step " + std::to_wstring(tab.activeTaskStep + 1) + L"/" +
        std::to_wstring(tab.activeTask.steps.size()) + L": " + ToW(step.title);

    PolicyDecision policy = SafetyPolicy::evaluate(step.command);
    if (policy.blocked) {
        PostLog(tab.id, ToW("  [Task] Blocked step: " + policy.reason), CLR_WARN);
        tab.taskRunning = false;
        tab.taskAuto = false;
        tab.activeTask.steps.clear();
        tab.activeTaskStep = 0;
        PostStatus(tab.id, L"  Task blocked by policy");
        PostPrompt(tab.id);
        return;
    }

    if (tab.taskAuto && !policy.requireExactYes && policy.level != RiskLevel::High && policy.level != RiskLevel::Critical) {
        PostLog(tab.id, L"  [Task] Auto-running safe step.", CLR_GREEN);
        ExecuteConfirmedShellCommand(tab.id, step.command, L"task-step");
        return;
    }

    ArmCommandConfirmation(tabIndex, step.command, L"task-step", ctx);
}

void RouteToAI(int tabId, const std::string& query) {
    int tabIndex = FindTabIndexById(tabId);
    if (tabIndex < 0) return;

    {
        std::lock_guard<std::mutex> lock(g_stateMtx);
        g_tabs[tabIndex].busy = true;
    }
    PostStatus(tabId, L"  AI thinking...");

    std::thread([tabId, query]() {
        PostLog(tabId, L"  [AI] Thinking...", CLR_AI);
        AIResponse resp = AIClient::translateCommand(query);

        int idx = FindTabIndexById(tabId);
        if (idx < 0) return;

        if (resp.command.empty()) {
            {
                std::lock_guard<std::mutex> lock(g_stateMtx);
                g_tabs[idx].busy = false;
            }
            PostLog(tabId, ToW("  [Error] " + resp.explanation), CLR_WARN);
            PostStatus(tabId, L"  Ready");
            PostPrompt(tabId);
            return;
        }

        PostLog(tabId, L"  ------------------------------------------", CLR_GRAY);
        PostLog(tabId, ToW("  Command:     " + resp.command), CLR_AI);
        PostLog(tabId, ToW("  Explanation: " + resp.explanation), CLR_INFO);
        if (resp.isDangerous) PostLog(tabId, L"  [!] WARNING: Potentially destructive!", CLR_WARN);
        {
            std::lock_guard<std::mutex> lock(g_stateMtx);
            g_tabs[idx].busy = false;
        }
        ArmCommandConfirmation(idx, resp.command, L"ai-executed", ToW("  Explanation: " + resp.explanation));
    }).detach();
}

void ShowHistoryDialog(int tabIndex) {
    if (tabIndex < 0 || tabIndex >= static_cast<int>(g_tabs.size())) return;

    const auto& h = g_tabs[tabIndex].history;
    std::wstring text = L"Command History (most recent first):\r\n\r\n";
    if (h.empty()) {
        text += L"(empty)";
    } else {
        int limit = min(50, (int)h.size());
        for (int i = 0; i < limit; ++i) {
            text += std::to_wstring(i + 1) + L". " + h[i] + L"\r\n";
        }
    }

    MessageBoxW(g_hWnd, text.c_str(), g_tabs[tabIndex].title.c_str(), MB_OK | MB_ICONINFORMATION);
}

void RunCommand(int tabIndex, const std::wstring& wInput) {
    if (tabIndex < 0 || tabIndex >= static_cast<int>(g_tabs.size())) return;

    TerminalTab& tab = g_tabs[tabIndex];
    std::string cmd = NormalizeUserCommand(ToA(wInput));
    std::string cmdLower = LowerCopy(cmd);
    if (cmd.empty()) {
        PrintPrompt(tabIndex);
        return;
    }

    if (tab.awaitConfirm) {
        bool accepted = false;
        if (tab.requireExactYes) {
            accepted = (cmd == tab.exactToken);
        } else {
            accepted = (cmd.empty() || cmd == "Y" || cmd == "y");
        }

        if (accepted) {
            TermLine(tabIndex, L"  [Running...]", CLR_GREEN);
            std::string toRun = tab.confirmCmd;
            std::wstring mode = tab.confirmMode;
            tab.awaitConfirm = false;
            tab.requireExactYes = false;
            ExecuteConfirmedShellCommand(tab.id, toRun, mode);
        } else {
            const bool wasTaskStep = (tab.confirmMode == L"task-step");
            tab.awaitConfirm = false;
            tab.requireExactYes = false;
            tab.busy = false;
            if (wasTaskStep) {
                tab.taskRunning = false;
                tab.taskAuto = false;
                tab.activeTask.steps.clear();
                tab.activeTaskStep = 0;
            }
            TermLine(tabIndex, L"  [Cancelled]", CLR_WARN);
            PostStatus(tab.id, L"  Ready");
            PrintPrompt(tabIndex);
        }
        return;
    }

    if (tab.history.empty() || tab.history.front() != wInput) {
        tab.history.insert(tab.history.begin(), wInput);
        if (tab.history.size() > 300) tab.history.pop_back();
    }
    tab.histIdx = -1;
    AddHistoryEntry(tab.id, tab.title, wInput, L"input");

    if (tab.busy) {
        TermLine(tabIndex, L"  [Busy...]", CLR_WARN);
        PrintPrompt(tabIndex);
        return;
    }

    if (cmd == "/exit") {
        PostMessage(g_hWnd, WM_CLOSE, 0, 0);
        return;
    }
    if (cmd == "/clear") {
        SetWindowTextW(tab.hTerm, L"");
        PrintBanner(tabIndex);
        PrintPrompt(tabIndex);
        return;
    }
    if (cmd == "/history") {
        TermLine(tabIndex, L"  Recent commands:", CLR_AI);
        if (tab.history.empty()) {
            TermLine(tabIndex, L"  (empty)", CLR_INFO);
        } else {
            int limit = min(15, (int)tab.history.size());
            for (int i = 0; i < limit; ++i) {
                TermLine(tabIndex, L"  " + std::to_wstring(i + 1) + L". " + tab.history[i], CLR_INFO);
            }
        }
        PrintPrompt(tabIndex);
        return;
    }
    if (cmd == "/help") {
        TermLine(tabIndex, L"  /key gemini [KEY]   Set Gemini API key", CLR_AI);
        TermLine(tabIndex, L"  /key groq [KEY]     Set Groq API key", CLR_INFO);
        TermLine(tabIndex, L"  /key show           Show key file path and key status", CLR_INFO);
        TermLine(tabIndex, L"  /model [name]       Select fixed model (local/groq/gemini)", CLR_INFO);
        TermLine(tabIndex, L"  /policy [strict|balanced|off]  Set safety policy mode", CLR_INFO);
        TermLine(tabIndex, L"  /clear       Clear current tab", CLR_INFO);
        TermLine(tabIndex, L"  /history     Show tab command history", CLR_INFO);
        TermLine(tabIndex, L"  /task [goal] Build deterministic multi-step plan", CLR_INFO);
        TermLine(tabIndex, L"  /task run    Run current plan step-by-step", CLR_INFO);
        TermLine(tabIndex, L"  /task auto   Run plan in autopilot for low-risk steps", CLR_INFO);
        TermLine(tabIndex, L"  /task status Show current task progress", CLR_INFO);
        TermLine(tabIndex, L"  /task cancel Cancel current plan", CLR_INFO);
        TermLine(tabIndex, L"  Tip: / is optional for app commands (e.g. 'model', 'task build')", CLR_INFO);
        TermLine(tabIndex, L"  /exit        Quit", CLR_INFO);
        TermLine(tabIndex, L"  + button     Open new tab", CLR_INFO);
        TermLine(tabIndex, L"  History btn  Toggle history sidebar", CLR_INFO);
        PrintPrompt(tabIndex);
        return;
    }

    if (cmdLower == "/policy" || cmdLower.rfind("/policy ", 0) == 0) {
        std::string arg = cmd.size() > 8 ? LowerCopy(Trim(cmd.substr(8))) : "";
        if (arg.empty()) {
            TermLine(tabIndex, ToW("  [Policy] Current mode: " + SafetyPolicy::modeLabel(SafetyPolicy::getMode())), CLR_INFO);
            TermLine(tabIndex, L"  Usage: /policy strict | /policy balanced | /policy off", CLR_INFO);
            PrintPrompt(tabIndex);
            return;
        }

        if (arg == "strict") SafetyPolicy::setMode(PolicyMode::Strict);
        else if (arg == "balanced") SafetyPolicy::setMode(PolicyMode::Balanced);
        else if (arg == "off") SafetyPolicy::setMode(PolicyMode::Off);
        else {
            TermLine(tabIndex, L"  Invalid policy mode. Use strict|balanced|off.", CLR_WARN);
            PrintPrompt(tabIndex);
            return;
        }

        TermLine(tabIndex, ToW("  [Policy] Mode set to " + SafetyPolicy::modeLabel(SafetyPolicy::getMode())), CLR_GREEN);
        PostStatus(tab.id, ToW("  Policy: " + SafetyPolicy::modeLabel(SafetyPolicy::getMode())));
        PrintPrompt(tabIndex);
        return;
    }
    if (cmdLower == "/key" || cmdLower.rfind("/key ", 0) == 0) {
        std::string arg = cmd.size() > 5 ? Trim(cmd.substr(5)) : "";
        std::string argLower = LowerCopy(arg);

        if (arg.empty() || argLower == "show") {
            const std::string geminiKey = ConfigManager::getApiKey("gemini");
            const std::string groqKey = ConfigManager::getApiKey("groq");
            TermLine(tabIndex, ToW("  Keys file: " + ConfigManager::getWorkspaceConfigPath()), CLR_INFO);
            TermLine(tabIndex, ToW(std::string("  groq_api_key: ") + (groqKey.empty() ? "not set" : "set")), CLR_INFO);
            TermLine(tabIndex, ToW(std::string("  gemini_api_key: ") + (geminiKey.empty() ? "not set" : "set")), CLR_INFO);
            TermLine(tabIndex, L"  Usage: /key groq YOUR_KEY", CLR_INFO);
            TermLine(tabIndex, L"         /key gemini YOUR_KEY", CLR_INFO);
            PrintPrompt(tabIndex);
            return;
        }

        std::istringstream iss(arg);
        std::string first;
        iss >> first;
        std::string firstLower = LowerCopy(first);

        std::string provider = "gemini";
        std::string key;

        if (firstLower == "gemini" || firstLower == "groq") {
            provider = firstLower;
            std::getline(iss, key);
            key = Trim(key);
        } else {
            key = arg;
        }

        if (key.empty()) {
            TermLine(tabIndex, L"  Missing key value. Example: /key groq gsk_xxx", CLR_WARN);
            PrintPrompt(tabIndex);
            return;
        }

        ConfigManager::saveApiKey(provider, key);
        if (provider == "groq") {
            AIClient::setGroqApiKey(key);
        } else {
            AIClient::setGeminiApiKey(key);
        }

        TermLine(tabIndex, ToW("  [OK] " + provider + " key saved to workspace keys file."), CLR_GREEN);
        PrintPrompt(tabIndex);
        return;
    }

    if (cmdLower == "/model" || cmdLower.rfind("/model ", 0) == 0) {
        std::string arg = cmd.size() > 7 ? Trim(cmd.substr(7)) : "";
        if (arg.empty()) {
            std::string active = AIClient::getPreferredModel();
            if (active.empty()) active = "auto";
            TermLine(tabIndex, ToW("  [Model] Active: " + active), CLR_INFO);
            TermLine(tabIndex, L"  Supported models:", CLR_INFO);
            for (const auto& m : AIClient::supportedModels()) {
                TermLine(tabIndex, ToW("  - " + m), CLR_INFO);
            }
            TermLine(tabIndex, L"  Use '/model auto' for fallback routing.", CLR_INFO);
            PrintPrompt(tabIndex);
            return;
        }

        std::string lowerArg = LowerCopy(arg);
        if (lowerArg == "auto") {
            AIClient::setPreferredModel("");
            TermLine(tabIndex, L"  [Model] Set to AUTO fallback mode.", CLR_GREEN);
            PrintPrompt(tabIndex);
            return;
        }

        bool found = false;
        for (const auto& m : AIClient::supportedModels()) {
            if (m == arg) {
                found = true;
                break;
            }
        }

        if (!found) {
            TermLine(tabIndex, L"  Unknown model. Run '/model' to list supported models.", CLR_WARN);
            PrintPrompt(tabIndex);
            return;
        }

        AIClient::setPreferredModel(arg);
        TermLine(tabIndex, ToW("  [Model] Preferred model set: " + arg), CLR_GREEN);
        PrintPrompt(tabIndex);
        return;
    }

    if (cmdLower == "/task" || cmdLower.rfind("/task ", 0) == 0) {
        std::string taskArg = cmd.size() > 6 ? Trim(cmd.substr(6)) : "";
        std::string taskArgLower = LowerCopy(taskArg);

        if (taskArg.empty()) {
            TermLine(tabIndex, L"  Task Engine usage:", CLR_AI);
            TermLine(tabIndex, L"  /task build", CLR_INFO);
            TermLine(tabIndex, L"  /task test", CLR_INFO);
            TermLine(tabIndex, L"  /task build and run", CLR_INFO);
            TermLine(tabIndex, L"  /task health check", CLR_INFO);
            TermLine(tabIndex, L"  /task run", CLR_INFO);
            TermLine(tabIndex, L"  /task auto", CLR_INFO);
            TermLine(tabIndex, L"  /task status", CLR_INFO);
            TermLine(tabIndex, L"  /task cancel", CLR_INFO);
            PrintPrompt(tabIndex);
            return;
        }

        if (taskArgLower == "cancel") {
            tab.taskRunning = false;
            tab.taskAuto = false;
            tab.activeTask.steps.clear();
            tab.activeTaskStep = 0;
            TermLine(tabIndex, L"  [Task] Cancelled active task plan.", CLR_WARN);
            PrintPrompt(tabIndex);
            return;
        }

        if (taskArgLower == "status") {
            if (tab.activeTask.steps.empty()) {
                TermLine(tabIndex, L"  [Task] No active plan.", CLR_INFO);
            } else {
                TermLine(tabIndex, ToW("  [Task] Goal: " + tab.activeTask.goal), CLR_AI);
                TermLine(tabIndex, L"  [Task] Progress: " + std::to_wstring(tab.activeTaskStep + 1) + L"/" + std::to_wstring(tab.activeTask.steps.size()), CLR_INFO);
                TermLine(tabIndex, ToW("  [Task] Mode: " + std::string(tab.taskAuto ? "AUTO" : "STEP")), CLR_INFO);
            }
            PrintPrompt(tabIndex);
            return;
        }

        if (taskArgLower == "run" || taskArgLower == "auto") {
            if (tab.activeTask.steps.empty()) {
                TermLine(tabIndex, L"  [Task] No active plan. Create one with /task <goal>.", CLR_WARN);
                PrintPrompt(tabIndex);
                return;
            }
            if (tab.taskRunning) {
                TermLine(tabIndex, L"  [Task] A task is already running.", CLR_WARN);
                PrintPrompt(tabIndex);
                return;
            }

            tab.taskRunning = true;
            tab.taskAuto = (taskArgLower == "auto");
            tab.activeTaskStep = 0;
            TermLine(tabIndex, ToW("  [Task] Starting in " + std::string(tab.taskAuto ? "AUTO" : "STEP") + " mode."), CLR_GREEN);
            QueueTaskStep(tabIndex);
            return;
        }

        TaskPlan plan = TaskEngine::buildPlan(taskArg);
        if (plan.steps.empty()) {
            TermLine(tabIndex, L"  [Task] No deterministic plan for that goal yet.", CLR_WARN);
            TermLine(tabIndex, L"  Try goals like: /task build, /task test, /task build and run", CLR_INFO);
            PrintPrompt(tabIndex);
            return;
        }

        tab.activeTask = plan;
        tab.activeTaskStep = 0;
        tab.taskRunning = false;
        tab.taskAuto = false;
        TermLine(tabIndex, ToW("  [Task] Plan created: " + plan.goal), CLR_AI);
        for (size_t i = 0; i < plan.steps.size(); ++i) {
            TermLine(tabIndex, L"  " + std::to_wstring(i + 1) + L". " + ToW(plan.steps[i].title) + L" -> " + ToW(plan.steps[i].command), CLR_INFO);
        }
        TermLine(tabIndex, L"  Run with /task run  or  /task auto", CLR_GREEN);
        PrintPrompt(tabIndex);
        return;
    }

    std::string deterministicCmd;
    std::string deterministicWhy;
    if (TaskEngine::tryDeterministicIntent(cmd, deterministicCmd, deterministicWhy)) {
        AddHistoryEntry(tab.id, tab.title, ToW(cmd), L"deterministic-input");
        ArmCommandConfirmation(tabIndex, deterministicCmd, L"deterministic-executed", ToW("  " + deterministicWhy));
        return;
    }

    if (cmd.rfind("ask ", 0) == 0) {
        AddHistoryEntry(tab.id, tab.title, ToW(cmd), L"ai-request");
        RouteToAI(tab.id, Trim(cmd.substr(4)));
        return;
    }
    if (IsNaturalLanguage(cmd)) {
        AddHistoryEntry(tab.id, tab.title, ToW(cmd), L"ai-request");
        RouteToAI(tab.id, cmd);
        return;
    }

    ArmCommandConfirmation(tabIndex, cmd, L"executed", L"");
}

void ExecuteConfirmedShellCommand(int tabId, const std::string& cmd, const std::wstring& mode) {
    int idx = FindTabIndexById(tabId);
    if (idx < 0) return;

    {
        std::lock_guard<std::mutex> lock(g_stateMtx);
        g_tabs[idx].busy = true;
    }
    PostStatus(tabId, L"  Running...");
    std::thread([tabId, cmd, mode]() {
        CommandResult run = ShellExecutor::execute(cmd);
        int idx = FindTabIndexById(tabId);
        if (idx >= 0) {
            {
                std::lock_guard<std::mutex> lock(g_stateMtx);
                g_tabs[idx].busy = false;
            }
            AddHistoryEntry(g_tabs[idx].id, g_tabs[idx].title, ToW(cmd), mode);
            if (!run.output.empty()) PostLog(tabId, ToW(run.output), CLR_OUTPUT);

            if (mode == L"task-step") {
                bool queueNext = false;
                {
                    std::lock_guard<std::mutex> lock(g_stateMtx);
                    if (g_tabs[idx].taskRunning) {
                        if (run.exitCode == 0 && g_tabs[idx].activeTaskStep + 1 < g_tabs[idx].activeTask.steps.size()) {
                            g_tabs[idx].activeTaskStep += 1;
                            queueNext = true;
                        } else {
                            if (run.exitCode != 0) {
                                PostLog(tabId, L"  [Task] Step failed; task stopped.", CLR_WARN);
                            } else {
                                PostLog(tabId, L"  [Task] Completed all steps.", CLR_GREEN);
                            }
                            g_tabs[idx].taskRunning = false;
                            g_tabs[idx].taskAuto = false;
                            g_tabs[idx].activeTask.steps.clear();
                            g_tabs[idx].activeTaskStep = 0;
                        }
                    }
                }

                if (queueNext) {
                    QueueTaskStep(idx);
                    return;
                }
            }

            PostStatus(tabId, L"  Ready");
            PostPrompt(tabId);
        }
    }).detach();
}

void ActivateTab(int newIndex) {
    if (newIndex < 0 || newIndex >= static_cast<int>(g_tabs.size())) return;
    g_activeTabIndex = newIndex;
    TabCtrl_SetCurSel(g_hTabs, newIndex);
    ShowOnlyActiveTerm();
    if (g_tabs[newIndex].promptStart == 0) {
        PrintPrompt(newIndex);
    }
    UpdateStatusForActive();
}

void CreateTerminalTab(const std::wstring& title, bool activate) {
    TerminalTab tab;
    tab.id = g_nextTabId++;
    tab.title = title;

    tab.hTerm = CreateWindowExW(
        0, MSFTEDIT_CLASS, L"",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL,
        0, 0, 100, 100,
        g_hWnd, (HMENU)(INT_PTR)(IDC_TERM_BASE + tab.id), GetModuleHandle(NULL), NULL
    );

    SendMessage(tab.hTerm, WM_SETFONT, (WPARAM)g_hFont, TRUE);
    SendMessage(tab.hTerm, EM_SETBKGNDCOLOR, 0, (LPARAM)CLR_BG);
    SendMessage(tab.hTerm, EM_LIMITTEXT, 0x7FFFFFFE, 0);
    SendMessage(tab.hTerm, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELONG(10, 10));

    tab.origProc = (WNDPROC)SetWindowLongPtr(tab.hTerm, GWLP_WNDPROC, (LONG_PTR)+[](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> LRESULT {
        int tabIndex = FindTabIndexByHwnd(hwnd);
        if (tabIndex < 0) return DefWindowProcW(hwnd, msg, wParam, lParam);
        TerminalTab& tab = g_tabs[tabIndex];

        if (msg == WM_KEYDOWN) {
            if (wParam == VK_RETURN) {
                GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
                LRESULT total = SendMessage(hwnd, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
                SendMessage(hwnd, EM_SETSEL, total, total);
                std::wstring input = GetCurrentInput(tabIndex);
                TermAppend(tabIndex, L"\r\n", CLR_OUTPUT);
                RunCommand(tabIndex, input);
                return 0;
            }
            if (wParam == VK_BACK) {
                DWORD s, e;
                SendMessage(hwnd, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
                if (s <= (DWORD)tab.promptStart) return 0;
            }
            if (wParam == VK_DELETE) {
                DWORD s, e;
                SendMessage(hwnd, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
                if (s < (DWORD)tab.promptStart) return 0;
            }
            if (wParam == VK_UP) {
                if (!tab.history.empty() && tab.histIdx < (int)tab.history.size() - 1) {
                    tab.histIdx++;
                    GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
                    LRESULT total = SendMessage(hwnd, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
                    SendMessage(hwnd, EM_SETSEL, tab.promptStart, total);
                    SendMessage(hwnd, EM_REPLACESEL, FALSE, (LPARAM)tab.history[tab.histIdx].c_str());
                }
                return 0;
            }
            if (wParam == VK_DOWN) {
                GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
                LRESULT total = SendMessage(hwnd, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
                SendMessage(hwnd, EM_SETSEL, tab.promptStart, total);
                if (tab.histIdx > 0) {
                    tab.histIdx--;
                    SendMessage(hwnd, EM_REPLACESEL, FALSE, (LPARAM)tab.history[tab.histIdx].c_str());
                } else {
                    tab.histIdx = -1;
                    SendMessage(hwnd, EM_REPLACESEL, FALSE, (LPARAM)L"");
                }
                return 0;
            }
            if (wParam == VK_LEFT || wParam == VK_HOME) {
                DWORD s, e;
                SendMessage(hwnd, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
                if (s <= (DWORD)tab.promptStart) return 0;
            }
        }

        if (msg == WM_CHAR) {
            if (wParam == VK_RETURN) return 0;
            DWORD s, e;
            SendMessage(hwnd, EM_GETSEL, (WPARAM)&s, (LPARAM)&e);
            if (s < (DWORD)tab.promptStart) {
                GETTEXTLENGTHEX gtl = { GTL_DEFAULT, 1200 };
                LRESULT total = SendMessage(hwnd, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
                SendMessage(hwnd, EM_SETSEL, total, total);
            }
        }

        return CallWindowProcW(tab.origProc, hwnd, msg, wParam, lParam);
    });

    g_tabs.push_back(tab);

    TCITEMW item = {};
    item.mask = TCIF_TEXT;
    item.pszText = const_cast<LPWSTR>(g_tabs.back().title.c_str());
    TabCtrl_InsertItem(g_hTabs, (int)g_tabs.size() - 1, &item);

    int newIndex = (int)g_tabs.size() - 1;
    PrintBanner(newIndex);
    PrintPrompt(newIndex);

    if (activate || g_activeTabIndex < 0) {
        ActivateTab(newIndex);
    } else {
        ShowWindow(g_tabs[newIndex].hTerm, SW_HIDE);
    }
}

void ForceRelayout(HWND hwnd) {
    RECT r = {};
    GetClientRect(hwnd, &r);
    SendMessage(hwnd, WM_SIZE, 0, MAKELPARAM(r.right - r.left, r.bottom - r.top));
}

// ---------------- Window proc ----------------
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        LoadLibraryW(L"Msftedit.dll");

        INITCOMMONCONTROLSEX icex = { sizeof(icex), ICC_BAR_CLASSES | ICC_TAB_CLASSES };
        InitCommonControlsEx(&icex);

        LOGFONTW lf = {};
        lf.lfHeight = -16;
        lf.lfCharSet = ANSI_CHARSET;
        lf.lfQuality = CLEARTYPE_QUALITY;
        lf.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
        wcsncpy_s(lf.lfFaceName, LF_FACESIZE, L"Consolas", _TRUNCATE);
        g_hFont = CreateFontIndirectW(&lf);

        g_hTabs = CreateWindowExW(
            0, WC_TABCONTROLW, L"",
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
            0, 0, 100, 30,
            hwnd, (HMENU)IDC_TABS, GetModuleHandle(NULL), NULL
        );
        SendMessage(g_hTabs, WM_SETFONT, (WPARAM)g_hFont, TRUE);

        g_hAddTab = CreateWindowExW(
            0, L"BUTTON", L"+ New Tab",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0, 90, 28,
            hwnd, (HMENU)IDC_BTN_ADD_TAB, GetModuleHandle(NULL), NULL
        );
        SendMessage(g_hAddTab, WM_SETFONT, (WPARAM)g_hFont, TRUE);

        g_hHistory = CreateWindowExW(
            0, L"BUTTON", L"History",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0, 85, 28,
            hwnd, (HMENU)IDC_BTN_HISTORY, GetModuleHandle(NULL), NULL
        );
        SendMessage(g_hHistory, WM_SETFONT, (WPARAM)g_hFont, TRUE);

        g_hHistoryPanel = CreateWindowExW(
            0, L"STATIC", L"",
            WS_CHILD | WS_VISIBLE,
            0, 0, 300, 300,
            hwnd, (HMENU)IDC_HISTORY_PANEL, GetModuleHandle(NULL), NULL
        );

        g_hHistoryHeader = CreateWindowExW(
            0, L"STATIC", L"Recent Commands",
            WS_CHILD | WS_VISIBLE,
            0, 0, 100, 24,
            g_hHistoryPanel, NULL, GetModuleHandle(NULL), NULL
        );
        SendMessageW(g_hHistoryHeader, WM_SETFONT, (WPARAM)g_hFont, TRUE);

        g_hHistoryList = CreateWindowExW(
            WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            0, 0, 300, 300,
            g_hHistoryPanel, (HMENU)IDC_HISTORY_LIST, GetModuleHandle(NULL), NULL
        );
        SendMessage(g_hHistoryList, WM_SETFONT, (WPARAM)g_hFont, TRUE);
        ListView_SetExtendedListViewStyle(g_hHistoryList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

        LVCOLUMNW col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

        col.pszText = const_cast<LPWSTR>(L"Date/Time"); col.cx = 150; col.iSubItem = 0;
        ListView_InsertColumn(g_hHistoryList, 0, &col);
        col.pszText = const_cast<LPWSTR>(L"Tab"); col.cx = 70; col.iSubItem = 1;
        ListView_InsertColumn(g_hHistoryList, 1, &col);
        col.pszText = const_cast<LPWSTR>(L"Mode"); col.cx = 90; col.iSubItem = 2;
        ListView_InsertColumn(g_hHistoryList, 2, &col);
        col.pszText = const_cast<LPWSTR>(L"Command"); col.cx = 420; col.iSubItem = 3;
        ListView_InsertColumn(g_hHistoryList, 3, &col);

        RefreshHistoryList();

        g_hStatus = CreateWindowExW(
            0, STATUSCLASSNAMEW, L"  Ready",
            WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
            0, 0, 0, 0,
            hwnd, (HMENU)IDC_STAT, GetModuleHandle(NULL), NULL
        );

        g_loaderTimer = SetTimer(hwnd, 1, 350, NULL);

        CreateTerminalTab(L"Tab 1", true);
        SetWindowTextW(g_hHistory, L"Hide History");

        // Defer layout/focus until after window is shown to avoid zero-sized client calculations.
        PostMessage(hwnd, WM_SHOWWINDOW, TRUE, 0);
        break;
    }

    case WM_SIZE: {
        SendMessage(g_hStatus, WM_SIZE, 0, 0);
        RECT r = {};
        GetClientRect(hwnd, &r);
        int W = r.right - r.left;
        int H = r.bottom - r.top;

        const int topH = 36;
        const int historyW = 88;
        const int addW = 96;
        const int gap = 8;
        const int sidePanelW = g_historyVisible ? 440 : 0;

        int tabsW = max(220, W - historyW - addW - (gap * 3));
        SetWindowPos(g_hTabs, NULL, gap, 4, tabsW, topH - 6, SWP_NOZORDER);
        SetWindowPos(g_hAddTab, NULL, gap + tabsW + gap, 4, addW, topH - 8, SWP_NOZORDER);
        SetWindowPos(g_hHistory, NULL, gap + tabsW + gap + addW + gap, 4, historyW, topH - 8, SWP_NOZORDER);

        LayoutHistoryPane(hwnd);
        break;
    }

    case WM_COMMAND: {
        if (LOWORD(wParam) == IDC_BTN_ADD_TAB) {
            int n = (int)g_tabs.size() + 1;
            CreateTerminalTab(L"Tab " + std::to_wstring(n), true);
            ForceRelayout(hwnd);
            PostMessage(hwnd, WM_SETFOCUS, 0, 0);
            return 0;
        }
        if (LOWORD(wParam) == IDC_BTN_HISTORY) {
            g_historyVisible = !g_historyVisible;
            SetWindowTextW(g_hHistory, g_historyVisible ? L"Hide History" : L"History");
            RECT r = {};
            GetClientRect(hwnd, &r);
            SendMessage(hwnd, WM_SIZE, 0, MAKELPARAM(r.right - r.left, r.bottom - r.top));
            return 0;
        }
        break;
    }

    case WM_SHOWWINDOW: {
        if (wParam) {
            ForceRelayout(hwnd);
            PostMessage(hwnd, WM_SETFOCUS, 0, 0);
        }
        break;
    }

    case WM_NOTIFY: {
        LPNMHDR hdr = (LPNMHDR)lParam;
        if (hdr && hdr->idFrom == IDC_TABS && hdr->code == TCN_SELCHANGE) {
            int sel = TabCtrl_GetCurSel(g_hTabs);
            ActivateTab(sel);
            return 0;
        }
        break;
    }

    case WM_SETFOCUS: {
        TerminalTab* tab = ActiveTab();
        if (tab) SetFocus(tab->hTerm);
        break;
    }

    case WM_TERM_LOG: {
        LogMsg* log = (LogMsg*)wParam;
        int idx = FindTabIndexById(log->tabId);
        if (idx >= 0) TermAppend(idx, log->text, log->color);
        delete log;
        return 0;
    }

    case WM_TERM_PROMPT: {
        int tabId = (int)wParam;
        int idx = FindTabIndexById(tabId);
        if (idx >= 0) PrintPrompt(idx);
        return 0;
    }

    case WM_TERM_STATUS: {
        StatusMsg* st = (StatusMsg*)wParam;
        int idx = FindTabIndexById(st->tabId);
        if (idx == g_activeTabIndex) {
            SetWindowTextW(g_hStatus, st->text.c_str());
        }
        delete st;
        return 0;
    }

    case WM_TIMER: {
        if (wParam == g_loaderTimer) {
            ++g_loaderPhase;
            RefreshStatusForActiveTab();
        }
        return 0;
    }

    case WM_DESTROY:
        if (g_loaderTimer) KillTimer(hwnd, g_loaderTimer);
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nShow) {
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(CLR_BG);
    wc.lpszClassName = L"NeuroShellClass";
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassExW(&wc);

    g_hWnd = CreateWindowExW(
        0, L"NeuroShellClass", L"NeuroShell  AI Terminal",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1180, 760,
        NULL, NULL, hInst, NULL
    );

    BOOL dark = TRUE;
    DwmSetWindowAttribute(g_hWnd, 20, &dark, sizeof(dark));
    ShowWindow(g_hWnd, nShow);
    UpdateWindow(g_hWnd);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}
