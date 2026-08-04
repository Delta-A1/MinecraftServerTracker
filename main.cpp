#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <propkey.h>
#include <propvarutil.h>
#include <strsafe.h>
#include <roapi.h>
#include <winstring.h>
#include <windows.data.xml.dom.h>
#include <windows.ui.notifications.h>
#define min(a, b) (((a) < (b)) ? (a) : (b))
#define max(a, b) (((a) > (b)) ? (a) : (b))
#include <gdiplus.h>
#undef min
#undef max
#include <objidl.h>
#include <wincrypt.h>
#include <winhttp.h>
#include <ws2tcpip.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "ws2_32.lib")

namespace {

constexpr UINT WM_STATUS_UPDATED = WM_APP + 1;
constexpr UINT WM_SERVER_BASIC_RESULT = WM_APP + 3;
constexpr UINT WM_SERVER_LOADER_RESULT = WM_APP + 4;
constexpr UINT WM_SERVER_MODS_RESULT = WM_APP + 5;
constexpr UINT WM_SERVER_SKIN_RESULT = WM_APP + 6;
constexpr UINT WM_HISTORY_SKIN_RESULT = WM_APP + 7;
constexpr UINT WM_UPDATE_RESULT = WM_APP + 8;
constexpr int kOverlayWidth = 440;
constexpr int kCompactOverlayWidth = 360;
constexpr int kHeaderHeight = 44;
constexpr int kCardHeight = 126;
constexpr int kCompactCardHeight = 42;
constexpr UINT_PTR kStateClockTimerId = 88;

constexpr int ID_LIST = 100;
constexpr int ID_NAME = 101;
constexpr int ID_HOST = 102;
constexpr int ID_PORT = 103;
constexpr int ID_ADD = 104;
constexpr int ID_UPDATE = 105;
constexpr int ID_REMOVE = 106;
constexpr int ID_SAVE = 107;
constexpr int ID_TRACK = 108;
constexpr int ID_TAB = 109;
constexpr int ID_TRACK_LIST = 110;
constexpr int ID_SERVER_TITLE = 111;
constexpr int ID_NAME_LABEL = 112;
constexpr int ID_HOST_LABEL = 113;
constexpr int ID_PORT_LABEL = 114;
constexpr int ID_TRACK_TITLE = 115;
constexpr int ID_LANGUAGE_TITLE = 116;
constexpr int ID_LANGUAGE_COMBO = 117;
constexpr int ID_TRACK_INPUT = 118;
constexpr int ID_TRACK_ADD = 119;
constexpr int ID_TRACK_REMOVE = 120;
constexpr int ID_NOTIFY_ENABLED = 121;
constexpr int ID_NOTIFY_SOUND = 122;
constexpr int ID_NOTIFY_SERVER = 123;
constexpr int ID_REFRESH = 124;
constexpr int ID_REFRESH_TITLE = 125;
constexpr int ID_MOD_LIST = 126;
constexpr int ID_THEME_TITLE = 127;
constexpr int ID_THEME_COMBO = 128;
constexpr int ID_CREDITS_TITLE = 129;
constexpr int ID_CREDITS_TEXT = 130;
constexpr int ID_SHOW_TASKBAR_ICON = 131;
constexpr int ID_HISTORY_LIST = 132;
constexpr int ID_UPDATE_INFO = 133;
constexpr int IDI_APP_ICON = 1;
constexpr int IDR_CREDITS_BACKGROUND = 2;
constexpr UINT WM_TRACKED_JOIN = WM_APP + 2;

struct Server {
    std::string name = "My Server";
    std::string host = "play.example.com";
    unsigned short port = 25565;
};

struct Settings {
    int refreshMs = 3000;
    int x = 30;
    int y = 30;
    int opacity = 235;
    std::vector<Server> servers = {Server{}};
    std::vector<std::string> trackedUsers;
    bool korean = true;
    bool notificationsEnabled = true;
    bool serverStatusNotifications = true;
    int soundStyle = 0;
    int theme = 0; // 0 = dark, 1 = light
    bool showTaskbarIcon = true;
};

constexpr char kAppVersion[] = "1.1.0";
constexpr wchar_t kLatestReleaseUrl[] = L"https://github.com/Delta-A1/MinecraftServerTracker/releases/latest";

struct UpdateResult {
    std::wstring message;
    bool updateAvailable = false;
    std::wstring releaseUrl;
    std::wstring version;
};

struct Status {
    bool online = false;
    bool endpointReachable = false;
    bool estimatedOnline = false;
    std::time_t stateSince = 0;
    bool stateObservedAtStartup = true;
    std::string detail = "Checking server...";
    std::string motd;
    int players = 0;
    int maximum = 0;
    int pingMs = 0;
    std::string serverVersion;
    std::string loader;
    bool loaderLoading = false;
    bool modsLoading = false;
    std::string rawStatusJson;
    std::vector<std::string> installedMods;
    struct PlayerSkin {
        std::string name;
        std::vector<unsigned char> facePng;
        std::vector<unsigned char> bodyPng;
    };
    std::vector<PlayerSkin> samplePlayers;
    std::vector<unsigned char> faviconPng;
};

struct BasicServerResult {
    size_t index = 0;
    Server server;
    Status status;
};

struct ServerDetailResult {
    size_t index = 0;
    Server server;
    std::string loader;
    std::vector<std::string> mods;
    bool detected = false;
};

struct ServerSkinResult {
    size_t index = 0;
    Server server;
    Status::PlayerSkin skin;
};

struct PlayerSession {
    Status::PlayerSkin player;
    std::time_t joinedAt = 0;
    std::time_t lastSeenAt = 0;
    bool online = true;
    bool observedAtStartup = false;
};

struct HistoricalPlayer {
    std::string name;
    std::time_t lastDisconnectedAt = 0;
    std::vector<unsigned char> facePng;
};

struct HistorySkinResult {
    std::string serverKey;
    std::string name;
    std::vector<unsigned char> facePng;
};

Settings g_settings;
std::vector<Status> g_statuses;
std::mutex g_dataMutex;
std::atomic_bool g_running(true);
std::atomic_bool g_refreshRequested(true);
std::atomic_bool g_updateChecking(false);
bool g_updateAvailable = false;
std::wstring g_updateReleaseUrl;
bool g_updateNotificationShown = false;
HWND g_overlay = nullptr;
HWND g_settingsWindow = nullptr;
std::vector<Server> g_draftServers;
std::vector<bool> g_playersExpanded;
std::vector<bool> g_leftPlayersExpanded;
std::vector<std::map<std::string, PlayerSession>> g_playerSessions;
std::map<std::string, std::vector<HistoricalPlayer>> g_playerHistory;
std::vector<bool> g_receivedInitialSample;
std::vector<bool> g_receivedInitialServerStatus;
std::vector<bool> g_forgeProbeCompleted;
std::vector<int> g_consecutiveInvalidResponses;
PlayerSession g_selectedSession;
std::string g_selectedServer;
HWND g_playerWindow = nullptr;
HWND g_modWindow = nullptr;
std::vector<std::string> g_selectedMods;
std::string g_selectedModServer;
HWND g_historyWindow = nullptr;
std::vector<HistoricalPlayer> g_selectedHistory;
std::string g_selectedHistoryServer;
std::string g_selectedHistoryServerKey;
std::set<std::string> g_historySkinRequests;
ULONG_PTR g_gdiplusToken = 0;
std::wstring g_notificationText;
bool g_notificationVisible = false;
bool g_compactMode = false;
HFONT g_uiFont = nullptr;
int g_settingsThemePreview = -1;
HBRUSH g_settingsDarkBrush = nullptr;
Gdiplus::Image* g_creditsBackground = nullptr;
IStream* g_creditsBackgroundStream = nullptr;
NOTIFYICONDATAW g_notifyIcon{};
constexpr wchar_t kToastAppId[] = L"MinecraftServerOverlay.Desktop";

std::string serverHistoryKey(const Server& server) {
    return server.host + ":" + std::to_string(server.port);
}

std::vector<HistoricalPlayer> historicalPlayers(size_t serverIndex) {
    std::vector<HistoricalPlayer> result;
    std::lock_guard<std::mutex> lock(g_dataMutex);
    if (serverIndex >= g_settings.servers.size()) return result;
    const auto history = g_playerHistory.find(serverHistoryKey(g_settings.servers[serverIndex]));
    if (history == g_playerHistory.end()) return result;
    for (const HistoricalPlayer& player : history->second) {
        if (serverIndex >= g_playerSessions.size() || g_playerSessions[serverIndex].find(player.name) == g_playerSessions[serverIndex].end()) result.push_back(player);
    }
    return result;
}

const wchar_t* localize(const wchar_t* korean, const wchar_t* english) {
    std::lock_guard<std::mutex> lock(g_dataMutex);
    return g_settings.korean ? korean : english;
}

void registerToastApplication() {
    // Register an AppUserModelID and Start-menu shortcut for Windows toast
    // notification history. Both registrations are per-user and repeat-safe.
    SetCurrentProcessExplicitAppUserModelID(kToastAppId);
    HKEY appKey = nullptr;
    const std::wstring registryPath = std::wstring(L"Software\\Classes\\AppUserModelId\\") + kToastAppId;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, registryPath.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &appKey, nullptr) == ERROR_SUCCESS) {
        const wchar_t displayName[] = L"Minecraft Server Overlay";
        const DWORD showInActionCenter = 1;
        RegSetValueExW(appKey, L"DisplayName", 0, REG_SZ, reinterpret_cast<const BYTE*>(displayName), sizeof(displayName));
        RegSetValueExW(appKey, L"ShowInActionCenter", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&showInActionCenter), sizeof(showInActionCenter));
        RegCloseKey(appKey);
    }
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return;
    PWSTR startMenu = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_StartMenu, 0, nullptr, &startMenu))) {
        wchar_t executable[MAX_PATH]{};
        GetModuleFileNameW(nullptr, executable, ARRAYSIZE(executable));
        std::wstring shortcut = startMenu;
        shortcut += L"\\Programs\\Minecraft Server Overlay.lnk";
        IShellLinkW* link = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link)))) {
            link->SetPath(executable);
            IPropertyStore* properties = nullptr;
            if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&properties)))) {
                PROPVARIANT appId{};
                if (SUCCEEDED(InitPropVariantFromString(kToastAppId, &appId))) {
                    properties->SetValue(PKEY_AppUserModel_ID, appId);
                    properties->Commit();
                    PropVariantClear(&appId);
                }
                properties->Release();
            }
            IPersistFile* file = nullptr;
            if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))) { file->Save(shortcut.c_str(), TRUE); file->Release(); }
            link->Release();
            SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
        }
        CoTaskMemFree(startMenu);
    }
    if (SUCCEEDED(initialized)) CoUninitialize();
}

HRESULT showWindowsToast(const std::wstring& message) {
    using namespace ABI::Windows::Data::Xml::Dom;
    using namespace ABI::Windows::UI::Notifications;
    const HRESULT initialized = RoInitialize(RO_INIT_MULTITHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return initialized;
    HSTRING managerClass = nullptr, toastClass = nullptr, appId = nullptr, textTag = nullptr, title = nullptr, body = nullptr;
    IToastNotificationManagerStatics* manager = nullptr;
    IXmlDocument* document = nullptr;
    IXmlNodeList* textNodes = nullptr;
    IToastNotificationFactory* toastFactory = nullptr;
    IToastNotification* toast = nullptr;
    IToastNotifier* notifier = nullptr;
    WindowsCreateString(RuntimeClass_Windows_UI_Notifications_ToastNotificationManager, static_cast<UINT32>(wcslen(RuntimeClass_Windows_UI_Notifications_ToastNotificationManager)), &managerClass);
    WindowsCreateString(RuntimeClass_Windows_UI_Notifications_ToastNotification, static_cast<UINT32>(wcslen(RuntimeClass_Windows_UI_Notifications_ToastNotification)), &toastClass);
    WindowsCreateString(kToastAppId, static_cast<UINT32>(wcslen(kToastAppId)), &appId);
    WindowsCreateString(L"text", 4, &textTag);
    WindowsCreateString(L"Minecraft Server Overlay", 24, &title);
    WindowsCreateString(message.c_str(), static_cast<UINT32>(message.size()), &body);
    HRESULT result = E_FAIL;
    if (SUCCEEDED(RoGetActivationFactory(managerClass, IID_PPV_ARGS(&manager))) &&
        SUCCEEDED(manager->GetTemplateContent(ToastTemplateType_ToastText02, &document)) &&
        SUCCEEDED(document->GetElementsByTagName(textTag, &textNodes))) {
        for (UINT32 i = 0; i < 2; ++i) {
            IXmlNode* node = nullptr;
            if (SUCCEEDED(textNodes->Item(i, &node))) {
                IXmlNodeSerializer* serializer = nullptr;
                if (SUCCEEDED(node->QueryInterface(IID_PPV_ARGS(&serializer)))) {
                    serializer->put_InnerText(i == 0 ? title : body);
                    serializer->Release();
                }
                node->Release();
            }
        }
        if (SUCCEEDED(RoGetActivationFactory(toastClass, IID_PPV_ARGS(&toastFactory))) &&
            SUCCEEDED(toastFactory->CreateToastNotification(document, &toast)) &&
            SUCCEEDED(manager->CreateToastNotifierWithId(appId, &notifier))) result = notifier->Show(toast);
    }
    if (notifier) notifier->Release(); if (toast) toast->Release(); if (toastFactory) toastFactory->Release(); if (textNodes) textNodes->Release(); if (document) document->Release(); if (manager) manager->Release();
    if (body) WindowsDeleteString(body); if (title) WindowsDeleteString(title); if (textTag) WindowsDeleteString(textTag); if (appId) WindowsDeleteString(appId); if (toastClass) WindowsDeleteString(toastClass); if (managerClass) WindowsDeleteString(managerClass);
    if (SUCCEEDED(initialized)) RoUninitialize();
    return result;
}


int cardHeight(size_t index, size_t playerCount = 0) {
    if (g_compactMode) return kCompactCardHeight;
    if (index >= g_playersExpanded.size() || !g_playersExpanded[index]) return kCardHeight;
    int offlineCount = 0;
    { std::lock_guard<std::mutex> lock(g_dataMutex); if (index < g_playerSessions.size()) for (const auto& item : g_playerSessions[index]) if (!item.second.online) ++offlineCount; }
    int height = 174 + static_cast<int>(std::min<size_t>(playerCount, 8)) * 38;
    if (index < g_leftPlayersExpanded.size() && g_leftPlayersExpanded[index]) height += std::min(offlineCount, 8) * 34;
    return std::max(140, height);
}

int desiredOverlayHeight() {
    std::vector<Status> snapshot;
    { std::lock_guard<std::mutex> lock(g_dataMutex); snapshot = g_statuses; }
    int height = kHeaderHeight + 10;
    for (size_t i = 0; i < g_playersExpanded.size(); ++i) height += cardHeight(i, i < snapshot.size() ? snapshot[i].samplePlayers.size() : 0);
    if (g_notificationVisible) height += 56;
    return g_compactMode ? std::max(90, height) : std::max(160, height);
}

int desiredOverlayWidth() {
    return g_compactMode ? kCompactOverlayWidth : kOverlayWidth;
}

std::string trim(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::wstring toWide(const std::string& text) {
    if (text.empty()) return L"";
    const int count = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    std::wstring result(static_cast<size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, result.data(), count);
    result.pop_back();
    return result;
}

std::string toUtf8(const std::wstring& text) {
    if (text.empty()) return "";
    const int count = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string result(static_cast<size_t>(count), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, result.data(), count, nullptr, nullptr);
    result.pop_back();
    return result;
}

std::filesystem::path settingsFilePath() {
#if defined(PORTABLE_CONFIG)
    // 포터블 배포판은 실행한 현재 폴더의 config.ini만 사용합니다.
    return std::filesystem::path(L"config.ini");
#else
    static const std::filesystem::path path = [] {
        PWSTR roamingAppData = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &roamingAppData))) return std::filesystem::path(L"config.ini");

        const std::filesystem::path deltaDirectory = std::filesystem::path(roamingAppData) / L"Delta Technology";
        CoTaskMemFree(roamingAppData);
        std::error_code error;
        std::filesystem::create_directories(deltaDirectory / L"Minecraft Server Tracker", error);
        if (error) return std::filesystem::path(L"config.ini");
        return deltaDirectory / L"Minecraft Server Tracker" / L"config.ini";
    }();
    return path;
#endif
}

std::filesystem::path playerHistoryFilePath() {
    return settingsFilePath().parent_path() / L"player_history.txt";
}

std::map<std::string, std::vector<HistoricalPlayer>> loadPlayerHistory() {
    std::map<std::string, std::vector<HistoricalPlayer>> history;
    std::ifstream file(playerHistoryFilePath(), std::ios::binary);
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t separator = line.find('\t');
        if (separator == std::string::npos) continue;
        const size_t timeSeparator = line.find('\t', separator + 1);
        const std::string server = line.substr(0, separator);
        const std::string player = line.substr(separator + 1, timeSeparator == std::string::npos ? std::string::npos : timeSeparator - separator - 1);
        std::time_t disconnectedAt = 0;
        if (timeSeparator != std::string::npos) { try { disconnectedAt = static_cast<std::time_t>(std::stoll(line.substr(timeSeparator + 1))); } catch (...) {} }
        if (server.empty() || player.empty()) continue;
        auto& players = history[server];
        const auto existing = std::find_if(players.begin(), players.end(), [&](const HistoricalPlayer& item) { return item.name == player; });
        if (existing == players.end()) players.push_back(HistoricalPlayer{player, disconnectedAt, {}});
        else existing->lastDisconnectedAt = std::max(existing->lastDisconnectedAt, disconnectedAt);
    }
    return history;
}

void savePlayerHistoryUnlocked() {
    std::ofstream file(playerHistoryFilePath(), std::ios::binary | std::ios::trunc);
    for (const auto& server : g_playerHistory) {
        for (const HistoricalPlayer& player : server.second) file << server.first << '\t' << player.name << '\t' << player.lastDisconnectedAt << '\n';
    }
}

std::string getControlText(HWND control) {
    const int length = GetWindowTextLengthW(control);
    std::wstring text(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(control, text.data(), length + 1);
    return trim(toUtf8(text));
}

void setControlText(HWND control, const std::string& text) {
    const std::wstring wide = toWide(text);
    SetWindowTextW(control, wide.c_str());
}

std::map<std::string, std::string> readIni() {
    std::map<std::string, std::string> values;
    std::ifstream file(settingsFilePath(), std::ios::binary);
    // 기존 작업 폴더의 설정은 한 번만 읽어 새 AppData 설정으로 자연스럽게 이전합니다.
    if (!file) file.open("config.ini", std::ios::binary);
    std::string line;
    while (std::getline(file, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        const size_t equals = line.find('=');
        if (equals != std::string::npos) {
            values[trim(line.substr(0, equals))] = trim(line.substr(equals + 1));
        }
    }
    return values;
}

int iniNumber(const std::map<std::string, std::string>& values, const std::string& key, int fallback) {
    const auto found = values.find(key);
    if (found == values.end()) return fallback;
    try { return std::stoi(found->second); }
    catch (...) { return fallback; }
}

Settings loadSettings() {
    Settings result;
    const auto values = readIni();
    result.refreshMs = std::max(1000, iniNumber(values, "refresh_ms", result.refreshMs));
    result.x = iniNumber(values, "x", result.x);
    result.y = iniNumber(values, "y", result.y);
    result.opacity = std::clamp(iniNumber(values, "opacity", result.opacity), 40, 255);
    const auto language = values.find("language");
    if (language != values.end()) result.korean = language->second != "en";
    result.notificationsEnabled = iniNumber(values, "notifications_enabled", 1) != 0;
    result.serverStatusNotifications = iniNumber(values, "server_status_notifications", 1) != 0;
    result.soundStyle = std::clamp(iniNumber(values, "notification_sound", 0), 0, 4);
    result.theme = std::clamp(iniNumber(values, "theme", 0), 0, 1);
    result.showTaskbarIcon = iniNumber(values, "show_taskbar_icon", 1) != 0;
    const auto tracked = values.find("tracked_users");
    if (tracked != values.end()) {
        size_t start = 0;
        while (start <= tracked->second.size()) { const size_t end = tracked->second.find(',', start); const std::string name = trim(tracked->second.substr(start, end - start)); if (!name.empty()) result.trackedUsers.push_back(name); if (end == std::string::npos) break; start = end + 1; }
    }

    result.servers.clear();
    const int count = std::clamp(iniNumber(values, "server_count", 1), 1, 50);
    for (int i = 0; i < count; ++i) {
        Server server;
        const std::string prefix = "server." + std::to_string(i) + ".";
        const auto name = values.find(prefix + "name");
        const auto host = values.find(prefix + "host");
        if (name != values.end()) server.name = name->second;
        if (host != values.end()) server.host = host->second;
        server.port = static_cast<unsigned short>(std::clamp(iniNumber(values, prefix + "port", server.port), 1, 65535));
        if (!server.host.empty()) result.servers.push_back(server);
    }
    if (result.servers.empty()) result.servers.push_back(Server{});
    return result;
}

void saveSettings() {
    Settings snapshot;
    { std::lock_guard<std::mutex> lock(g_dataMutex); snapshot = g_settings; }
    std::ofstream file(settingsFilePath(), std::ios::binary | std::ios::trunc);
    file << "; Minecraft Server Overlay settings\n";
    file << "refresh_ms=" << snapshot.refreshMs << "\n";
    file << "x=" << snapshot.x << "\n";
    file << "y=" << snapshot.y << "\n";
    file << "opacity=" << snapshot.opacity << "\n";
    file << "language=" << (snapshot.korean ? "ko" : "en") << "\n";
    file << "notifications_enabled=" << (snapshot.notificationsEnabled ? 1 : 0) << "\n";
    file << "server_status_notifications=" << (snapshot.serverStatusNotifications ? 1 : 0) << "\n";
    file << "notification_sound=" << snapshot.soundStyle << "\n";
    file << "theme=" << snapshot.theme << "\n";
    file << "show_taskbar_icon=" << (snapshot.showTaskbarIcon ? 1 : 0) << "\n";
    file << "tracked_users="; for (size_t i = 0; i < snapshot.trackedUsers.size(); ++i) { if (i) file << ','; file << snapshot.trackedUsers[i]; } file << "\n";
    file << "server_count=" << snapshot.servers.size() << "\n";
    for (size_t i = 0; i < snapshot.servers.size(); ++i) {
        const Server& server = snapshot.servers[i];
        file << "server." << i << ".name=" << server.name << "\n";
        file << "server." << i << ".host=" << server.host << "\n";
        file << "server." << i << ".port=" << server.port << "\n";
    }
}

void appendVarInt(std::vector<uint8_t>& output, uint32_t value) {
    do {
        uint8_t byte = static_cast<uint8_t>(value & 0x7F);
        value >>= 7;
        if (value != 0) byte |= 0x80;
        output.push_back(byte);
    } while (value != 0);
}

bool readVarInt(const std::vector<uint8_t>& input, size_t& position, uint32_t& value) {
    value = 0;
    for (int shift = 0; shift <= 28 && position < input.size(); shift += 7) {
        const uint8_t byte = input[position++];
        value |= static_cast<uint32_t>(byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) return true;
    }
    return false;
}

bool receiveVarInt(SOCKET socket, uint32_t& value) {
    value = 0;
    for (int shift = 0; shift <= 28; shift += 7) {
        unsigned char byte = 0;
        if (recv(socket, reinterpret_cast<char*>(&byte), 1, 0) != 1) return false;
        value |= static_cast<uint32_t>(byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) return true;
    }
    return false;
}

void appendString(std::vector<uint8_t>& output, const std::string& text) {
    appendVarInt(output, static_cast<uint32_t>(text.size()));
    output.insert(output.end(), text.begin(), text.end());
}

std::vector<uint8_t> makePacket(const std::vector<uint8_t>& payload) {
    std::vector<uint8_t> packet;
    appendVarInt(packet, static_cast<uint32_t>(payload.size()));
    packet.insert(packet.end(), payload.begin(), payload.end());
    return packet;
}

bool sendAll(SOCKET socket, const std::vector<uint8_t>& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        const int result = send(socket, reinterpret_cast<const char*>(data.data() + sent), static_cast<int>(data.size() - sent), 0);
        if (result <= 0) return false;
        sent += static_cast<size_t>(result);
    }
    return true;
}

bool receiveExact(SOCKET socket, std::vector<uint8_t>& data, size_t bytes) {
    data.resize(bytes);
    size_t received = 0;
    while (received < bytes) {
        const int result = recv(socket, reinterpret_cast<char*>(data.data() + received), static_cast<int>(bytes - received), 0);
        if (result <= 0) return false;
        received += static_cast<size_t>(result);
    }
    return true;
}

std::string cleanText(std::string text) {
    for (size_t i = 0; i + 2 < text.size();) {
        if (static_cast<uint8_t>(text[i]) == 0xC2 && static_cast<uint8_t>(text[i + 1]) == 0xA7) text.erase(i, 3);
        else ++i;
    }
    std::string result;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            const char escaped = text[++i];
            result += (escaped == 'n' || escaped == 't') ? ' ' : escaped;
        } else result += text[i];
    }
    return result;
}

std::string jsonString(const std::string& json, const char* key) {
    const std::string marker = std::string("\"") + key + "\"";
    size_t position = json.find(marker);
    if (position == std::string::npos) return "";
    position = json.find(':', position + marker.size());
    if (position == std::string::npos) return "";
    position = json.find('"', position + 1);
    if (position == std::string::npos) return "";
    const size_t start = ++position;
    bool escaped = false;
    while (position < json.size()) {
        if (!escaped && json[position] == '"') return cleanText(json.substr(start, position - start));
        escaped = !escaped && json[position] == '\\';
        if (json[position] != '\\') escaped = false;
        ++position;
    }
    return "";
}

int jsonNumber(const std::string& json, const char* key) {
    const std::string marker = std::string("\"") + key + "\"";
    size_t position = json.find(marker);
    if (position == std::string::npos) return 0;
    position = json.find(':', position + marker.size());
    if (position == std::string::npos) return 0;
    try { return std::stoi(json.substr(position + 1)); }
    catch (...) { return 0; }
}

std::vector<std::string> jsonPlayerSample(const std::string& json) {
    std::vector<std::string> names;
    size_t begin = json.find("\"sample\"");
    if (begin == std::string::npos) return names;
    const size_t end = json.find(']', begin);
    while (begin != std::string::npos && begin < end) {
        begin = json.find("\"name\"", begin);
        if (begin == std::string::npos || begin >= end) break;
        const std::string name = jsonString(json.substr(begin), "name");
        if (!name.empty()) names.push_back(name);
        begin += 6;
    }
    return names;
}

std::vector<std::string> jsonStringList(const std::string& json, const char* key, size_t limit = 50) {
    std::vector<std::string> values;
    const std::string marker = std::string("\"") + key + "\"";
    size_t position = 0;
    while (values.size() < limit && (position = json.find(marker, position)) != std::string::npos) {
        const std::string value = jsonString(json.substr(position), key);
        if (!value.empty() && std::find(values.begin(), values.end(), value) == values.end()) values.push_back(value);
        position += marker.size();
    }
    return values;
}

std::vector<unsigned char> downloadHttps(const std::wstring& host, const std::wstring& path) {
    std::vector<unsigned char> bytes;
    HINTERNET session = WinHttpOpen(L"MinecraftServerOverlay/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return bytes;
    HINTERNET connection = WinHttpConnect(session, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (!request || !WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request, nullptr)) {
        if (request) WinHttpCloseHandle(request); if (connection) WinHttpCloseHandle(connection); WinHttpCloseHandle(session); return bytes;
    }
    DWORD status = 0, size = sizeof(status);
    WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
    if (status == 200) {
        DWORD available = 0;
        while (WinHttpQueryDataAvailable(request, &available) && available > 0) {
            const size_t start = bytes.size(); bytes.resize(start + available);
            DWORD read = 0;
            if (!WinHttpReadData(request, bytes.data() + start, available, &read)) { bytes.clear(); break; }
            bytes.resize(start + read);
        }
    }
    WinHttpCloseHandle(request); WinHttpCloseHandle(connection); WinHttpCloseHandle(session);
    return bytes;
}

std::vector<unsigned char> downloadTextUrl(const std::wstring& url, const wchar_t* headers = nullptr) {
    URL_COMPONENTS parts{}; parts.dwStructSize = sizeof(parts); parts.dwHostNameLength = static_cast<DWORD>(-1); parts.dwUrlPathLength = static_cast<DWORD>(-1); parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS) return {};
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.lpszExtraInfo && parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    std::vector<unsigned char> bytes;
    HINTERNET session = WinHttpOpen(L"MinecraftServerTracker/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET connection = session ? WinHttpConnect(session, host.c_str(), parts.nPort, 0) : nullptr;
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    if (request && WinHttpSendRequest(request, headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS, headers ? static_cast<DWORD>(-1) : 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr)) {
        DWORD status = 0, statusSize = sizeof(status); WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
        if (status == 200) {
            DWORD available = 0;
            while (bytes.size() < 1024 * 1024 && WinHttpQueryDataAvailable(request, &available) && available > 0) {
                const size_t start = bytes.size(); bytes.resize(start + available); DWORD read = 0;
                if (!WinHttpReadData(request, bytes.data() + start, available, &read)) { bytes.clear(); break; }
                bytes.resize(start + read);
            }
        }
    }
    if (request) WinHttpCloseHandle(request); if (connection) WinHttpCloseHandle(connection); if (session) WinHttpCloseHandle(session);
    return bytes;
}

std::vector<int> versionParts(const std::string& version) {
    std::vector<int> parts; int value = -1;
    for (char character : version) { if (character >= '0' && character <= '9') value = std::max(0, value) * 10 + character - '0'; else if (value >= 0) { parts.push_back(value); value = -1; } }
    if (value >= 0) parts.push_back(value); return parts;
}

bool isNewerVersion(const std::string& candidate) {
    std::vector<int> next = versionParts(candidate), current = versionParts(kAppVersion); const size_t count = std::max(next.size(), current.size()); next.resize(count); current.resize(count);
    return next > current;
}

void startGitHubUpdateCheck() {
    if (g_updateChecking.exchange(true)) return;
    std::thread([] {
        auto finish = [](const std::wstring& message, bool available = false, const std::wstring& url = L"", const std::wstring& version = L"") { g_updateChecking = false; if (IsWindow(g_overlay)) PostMessageW(g_overlay, WM_UPDATE_RESULT, 0, reinterpret_cast<LPARAM>(new UpdateResult{message, available, url, version})); };
        const std::wstring api = L"https://api.github.com/repos/Delta-A1/MinecraftServerTracker/releases/latest";
        const std::vector<unsigned char> response = downloadTextUrl(api, L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n");
        if (response.empty()) { finish(L"GitHub 릴리스 정보를 가져오지 못했습니다."); return; }
        const std::string json(response.begin(), response.end()); const std::string tag = jsonString(json, "tag_name");
        if (tag.empty()) { finish(L"최신 릴리스 버전을 확인할 수 없습니다."); return; }
        if (!isNewerVersion(tag)) { finish(L"현재 최신 버전을 사용하고 있습니다. (" + toWide(tag) + L")"); return; }
        const std::string releaseUrl = jsonString(json, "html_url");
        finish(L"새 버전을 사용할 수 있습니다. (" + toWide(tag) + L")", true, releaseUrl.empty() ? kLatestReleaseUrl : toWide(releaseUrl), toWide(tag));
    }).detach();
}

Status::PlayerSkin loadPlayerSkin(const std::string& name) {
    static std::mutex cacheMutex;
    static std::map<std::string, Status::PlayerSkin> cache;
    { std::lock_guard<std::mutex> lock(cacheMutex); const auto found = cache.find(name); if (found != cache.end()) return found->second; }
    Status::PlayerSkin player; player.name = name;
    const std::vector<unsigned char> profile = downloadHttps(L"api.mojang.com", L"/users/profiles/minecraft/" + toWide(name));
    const std::string profileJson(profile.begin(), profile.end());
    const std::string uuid = jsonString(profileJson, "id");
    if (!uuid.empty()) {
        player.facePng = downloadHttps(L"crafatar.com", L"/avatars/" + toWide(uuid) + L"?size=32&overlay=true");
        player.bodyPng = downloadHttps(L"crafatar.com", L"/renders/body/" + toWide(uuid) + L"?scale=4&overlay=true");
        // A second renderer keeps skins available if Crafatar is temporarily unavailable.
        if (player.facePng.empty()) player.facePng = downloadHttps(L"mc-heads.net", L"/avatar/" + toWide(uuid) + L"/32");
        if (player.bodyPng.empty()) player.bodyPng = downloadHttps(L"mc-heads.net", L"/body/" + toWide(uuid) + L"/128");
    }
    { std::lock_guard<std::mutex> lock(cacheMutex); cache[name] = player; }
    return player;
}

std::vector<unsigned char> jsonFavicon(const std::string& json) {
    std::string encoded = jsonString(json, "favicon");
    const std::string prefix = "data:image/png;base64,";
    if (encoded.rfind(prefix, 0) != 0) return {};
    encoded.erase(0, prefix.size());
    DWORD bytes = 0;
    if (!CryptStringToBinaryA(encoded.c_str(), static_cast<DWORD>(encoded.size()), CRYPT_STRING_BASE64, nullptr, &bytes, nullptr, nullptr)) return {};
    std::vector<unsigned char> image(bytes);
    if (!CryptStringToBinaryA(encoded.c_str(), static_cast<DWORD>(encoded.size()), CRYPT_STRING_BASE64, image.data(), &bytes, nullptr, nullptr)) return {};
    image.resize(bytes);
    return image;
}

// 0 = regular Java status ping, 1 = legacy FML (1.7-1.12),
// 2 = FML2 (Forge 1.13 and newer).
bool isServerPortReachable(const Server& server, int timeoutMs = 750) {
    addrinfo hints{};
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_family = AF_UNSPEC;
    addrinfo* addresses = nullptr;
    if (getaddrinfo(server.host.c_str(), std::to_string(server.port).c_str(), &hints, &addresses) != 0) return false;

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    bool reachable = false;
    for (addrinfo* address = addresses; address && !reachable; address = address->ai_next) {
        SOCKET probe = ::socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (probe == INVALID_SOCKET) continue;
        u_long nonBlocking = 1;
        if (ioctlsocket(probe, FIONBIO, &nonBlocking) != 0) { closesocket(probe); continue; }

        const int connected = connect(probe, address->ai_addr, static_cast<int>(address->ai_addrlen));
        if (connected == 0) reachable = true;
        else if (WSAGetLastError() == WSAEWOULDBLOCK || WSAGetLastError() == WSAEINPROGRESS) {
            const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
            if (remaining > 0) {
                fd_set writable{}, failed{};
                FD_ZERO(&writable); FD_ZERO(&failed);
                FD_SET(probe, &writable); FD_SET(probe, &failed);
                timeval wait{static_cast<long>(remaining / 1000), static_cast<long>((remaining % 1000) * 1000)};
                if (select(0, nullptr, &writable, &failed, &wait) > 0 && FD_ISSET(probe, &writable)) {
                    int socketError = 0; int errorSize = sizeof(socketError);
                    reachable = getsockopt(probe, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&socketError), &errorSize) == 0 && socketError == 0;
                }
            }
        }
        closesocket(probe);
        if (std::chrono::steady_clock::now() >= deadline) break;
    }
    freeaddrinfo(addresses);
    return reachable;
}

Status queryServer(const Server& server, int forgeProbe = 0) {
    Status status;
    addrinfo hints{};
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_family = AF_UNSPEC;
    addrinfo* addresses = nullptr;
    if (getaddrinfo(server.host.c_str(), std::to_string(server.port).c_str(), &hints, &addresses) != 0) {
        status.detail = "Address not found";
        return status;
    }

    SOCKET socket = INVALID_SOCKET;
    for (addrinfo* address = addresses; address; address = address->ai_next) {
        socket = ::socket(address->ai_family, address->ai_socktype, address->ai_protocol);
        if (socket == INVALID_SOCKET) continue;
        DWORD timeout = 4000;
        setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        if (connect(socket, address->ai_addr, static_cast<int>(address->ai_addrlen)) == 0) break;
        closesocket(socket);
        socket = INVALID_SOCKET;
    }
    freeaddrinfo(addresses);
    if (socket == INVALID_SOCKET) { status.detail = "Offline or unreachable"; return status; }
    status.endpointReachable = true;

    const auto started = std::chrono::steady_clock::now();
    std::vector<uint8_t> handshake{0};
    // Minecraft Java 26.2 uses protocol version 776.  Forge's status-ping
    // compatibility information can depend on this handshake value.
    appendVarInt(handshake, 776);
    // Forge encodes its generation in the host field of a handshake. Legacy
    // FML uses NUL/FML/NUL; FML2 (1.13+) uses NUL/FML2/NUL.
    std::string handshakeHost = server.host;
    if (forgeProbe == 1) handshakeHost.append("\0FML\0", 5);
    else if (forgeProbe == 2) handshakeHost.append("\0FML2\0", 6);
    appendString(handshake, handshakeHost);
    handshake.push_back(static_cast<uint8_t>(server.port >> 8));
    handshake.push_back(static_cast<uint8_t>(server.port & 0xFF));
    appendVarInt(handshake, 1);

    if (!sendAll(socket, makePacket(handshake)) || !sendAll(socket, makePacket({0}))) {
        closesocket(socket);
        status.detail = "Connection failed";
        return status;
    }

    uint32_t length = 0;
    if (!receiveVarInt(socket, length) || length > 1024 * 1024) {
        closesocket(socket);
        status.detail = "Invalid response";
        return status;
    }

    std::vector<uint8_t> response;
    if (!receiveExact(socket, response, length)) {
        closesocket(socket);
        status.detail = "No status response";
        return status;
    }
    closesocket(socket);

    size_t position = 0;
    uint32_t packetId = 0;
    uint32_t jsonLength = 0;
    if (!readVarInt(response, position, packetId) || packetId != 0 || !readVarInt(response, position, jsonLength) || position + jsonLength > response.size()) {
        status.detail = "Unsupported response";
        return status;
    }

    const std::string json(reinterpret_cast<const char*>(response.data() + position), jsonLength);
    status.rawStatusJson = json;
    status.online = true;
    status.detail = "ONLINE";
    status.players = jsonNumber(json, "online");
    status.maximum = jsonNumber(json, "max");
    status.pingMs = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    status.motd = jsonString(json, "text");
    if (status.motd.empty()) status.motd = jsonString(json, "description");
    if (status.motd.empty()) status.motd = "No server description";
    const size_t versionSection = json.find("\"version\"");
    if (versionSection != std::string::npos) status.serverVersion = jsonString(json.substr(versionSection), "name");
    const bool hasLegacyForgeStatus = json.find("\"modinfo\"") != std::string::npos;
    // Modern Forge variants may rename the containing object, but the FML2
    // network-version field itself remains the reliable loader signature.
    const bool hasFml2Status = json.find("\"fmlNetworkVersion\"") != std::string::npos;
    const bool hasForgeStatus = hasLegacyForgeStatus || hasFml2Status;
    if (hasFml2Status) status.loader = "Forge / FML2";
    else if (hasLegacyForgeStatus) status.loader = "Forge / FML";
    else if (json.find("fabric") != std::string::npos || json.find("Fabric") != std::string::npos) status.loader = "Fabric";
    else status.loader = "Unknown";
    // Forge puts its status-ping module identifiers in the lowercase "modid"
    // field (inside modinfo.modList).  "modId" is used by some non-Forge APIs.
    status.installedMods = jsonStringList(json, "modid");
    if (status.installedMods.empty()) status.installedMods = jsonStringList(json, "modId");
    // Stage 1 is only the standard Java status response.  Loader and mod
    // fields are published later, even if this response already contains them.
    if (forgeProbe == 0) {
        status.loader.clear();
        status.installedMods.clear();
        status.loaderLoading = true;
        status.modsLoading = true;
    }
    // Names arrive in the status response.  Image downloads are deferred so
    // they never hold up the server card's first on-screen update.
    for (const std::string& name : jsonPlayerSample(json)) {
        Status::PlayerSkin player;
        player.name = name;
        status.samplePlayers.push_back(std::move(player));
    }
    status.faviconPng = jsonFavicon(json);
    return status;
}

// The sample array returned by a server has no defined order.  Keep names that
// were already visible in their prior positions, and order only newly seen
// names predictably so a refresh does not make the list appear to shuffle.
void stabilizePlayerOrder(Status& next, const Status& previous) {
    std::map<std::string, size_t> previousOrder;
    for (size_t i = 0; i < previous.samplePlayers.size(); ++i) previousOrder[previous.samplePlayers[i].name] = i;
    for (Status::PlayerSkin& player : next.samplePlayers) {
        const auto old = previousOrder.find(player.name);
        if (old != previousOrder.end()) {
            const Status::PlayerSkin& prior = previous.samplePlayers[old->second];
            if (player.facePng.empty()) player.facePng = prior.facePng;
            if (player.bodyPng.empty()) player.bodyPng = prior.bodyPng;
        }
    }
    std::stable_sort(next.samplePlayers.begin(), next.samplePlayers.end(), [&previousOrder](const Status::PlayerSkin& left, const Status::PlayerSkin& right) {
        const auto leftIt = previousOrder.find(left.name);
        const auto rightIt = previousOrder.find(right.name);
        if (leftIt != previousOrder.end() && rightIt != previousOrder.end()) return leftIt->second < rightIt->second;
        if (leftIt != previousOrder.end()) return true;
        if (rightIt != previousOrder.end()) return false;
        return left.name < right.name;
    });
}

void drawText(HDC dc, const std::wstring& text, int x, int y, int width, int height, int size, COLORREF color, bool bold = false) {
    HFONT font = CreateFontW(-size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ old = SelectObject(dc, font);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    RECT area{x, y, x + width, y + height};
    DrawTextW(dc, text.c_str(), -1, &area, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
    SelectObject(dc, old);
    DeleteObject(font);
}

void drawPng(HDC dc, const std::vector<unsigned char>& png, int x, int y, int width, int height) {
    HBRUSH fallback = CreateSolidBrush(RGB(55, 67, 88));
    RECT square{x, y, x + width, y + height};
    FillRect(dc, &square, fallback);
    DeleteObject(fallback);
    if (png.empty()) {
        // Minecraft-inspired image placeholder: grass block for server icons,
        // and a simple skin silhouette for large player previews.
        HBRUSH grass = CreateSolidBrush(RGB(96, 173, 69));
        HBRUSH dirt = CreateSolidBrush(RGB(122, 85, 53));
        RECT top{x + 2, y + 2, x + width - 2, y + std::max(8, height / 4)};
        RECT bottom{x + 2, top.bottom, x + width - 2, y + height - 2};
        FillRect(dc, &top, grass); FillRect(dc, &bottom, dirt);
        DeleteObject(grass); DeleteObject(dirt);
        if (height >= 100) {
            HBRUSH skin = CreateSolidBrush(RGB(239, 190, 151));
            RECT head{x + width / 2 - 18, y + 10, x + width / 2 + 18, y + 46};
            RECT body{x + width / 2 - 23, y + 46, x + width / 2 + 23, y + 96};
            RECT leg1{x + width / 2 - 21, y + 96, x + width / 2 - 2, y + height - 8};
            RECT leg2{x + width / 2 + 2, y + 96, x + width / 2 + 21, y + height - 8};
            FillRect(dc, &head, skin); FillRect(dc, &body, skin); FillRect(dc, &leg1, skin); FillRect(dc, &leg2, skin); DeleteObject(skin);
        }
        return;
    }

    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, png.size());
    if (!memory) return;
    void* bytes = GlobalLock(memory);
    if (!bytes) { GlobalFree(memory); return; }
    memcpy(bytes, png.data(), png.size());
    GlobalUnlock(memory);
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(memory, TRUE, &stream))) { GlobalFree(memory); return; }
    Gdiplus::Image image(stream);
    if (image.GetLastStatus() == Gdiplus::Ok) {
        Gdiplus::Graphics graphics(dc);
        // Keep the source aspect ratio: skin renders are often portrait while
        // favicon and face images are square.
        const float sourceWidth = static_cast<float>(image.GetWidth());
        const float sourceHeight = static_cast<float>(image.GetHeight());
        const float scale = std::min(static_cast<float>(width) / sourceWidth, static_cast<float>(height) / sourceHeight);
        const int drawWidth = static_cast<int>(sourceWidth * scale);
        const int drawHeight = static_cast<int>(sourceHeight * scale);
        graphics.DrawImage(&image, x + (width - drawWidth) / 2, y + (height - drawHeight) / 2, drawWidth, drawHeight);
    }
    stream->Release();
}

Gdiplus::Image* creditBackgroundImage() {
    if (g_creditsBackground) return g_creditsBackground;
    HRSRC resource = FindResourceW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_CREDITS_BACKGROUND), RT_RCDATA);
    if (!resource) return nullptr;
    const DWORD size = SizeofResource(GetModuleHandleW(nullptr), resource);
    const void* source = LockResource(LoadResource(GetModuleHandleW(nullptr), resource));
    if (!source || size == 0) return nullptr;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!memory) return nullptr;
    void* bytes = GlobalLock(memory);
    if (!bytes) { GlobalFree(memory); return nullptr; }
    memcpy(bytes, source, size);
    GlobalUnlock(memory);
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(memory, TRUE, &stream))) { GlobalFree(memory); return nullptr; }
    auto* image = new Gdiplus::Image(stream);
    if (image->GetLastStatus() != Gdiplus::Ok) { delete image; stream->Release(); return nullptr; }
    // GDI+ 이미지 객체는 원본 스트림이 살아 있는 동안에만 안정적으로 렌더링됩니다.
    g_creditsBackground = image;
    g_creditsBackgroundStream = stream;
    return g_creditsBackground;
}

void drawCreditBackground(HDC dc, const RECT& content) {
    Gdiplus::Image* image = creditBackgroundImage();
    if (!image) return;
    const float sourceWidth = static_cast<float>(image->GetWidth());
    const float sourceHeight = static_cast<float>(image->GetHeight());
    const float scale = std::max(static_cast<float>(content.right - content.left) / sourceWidth, static_cast<float>(content.bottom - content.top) / sourceHeight);
    const int width = static_cast<int>(sourceWidth * scale);
    const int height = static_cast<int>(sourceHeight * scale);
    const int x = content.left + ((content.right - content.left) - width) / 2;
    const int y = content.top + ((content.bottom - content.top) - height) / 2;
    Gdiplus::ColorMatrix transparency = {{
        {1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 1.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f, 0.22f, 0.0f},
        {0.0f, 0.0f, 0.0f, 0.0f, 1.0f}
    }};
    Gdiplus::ImageAttributes attributes;
    attributes.SetColorMatrix(&transparency);
    Gdiplus::Graphics graphics(dc);
    graphics.DrawImage(image, Gdiplus::Rect(x, y, width, height), 0, 0, static_cast<INT>(sourceWidth), static_cast<INT>(sourceHeight), Gdiplus::UnitPixel, &attributes);
}

void updatePlayerSessions(const std::vector<Status>& found) {
    const std::time_t now = std::time(nullptr);
    bool historyChanged = false;
    if (g_playerSessions.size() != found.size()) { g_playerSessions.assign(found.size(), {}); g_receivedInitialSample.assign(found.size(), false); }
    for (size_t i = 0; i < found.size(); ++i) {
        const bool initialSample = !g_receivedInitialSample[i];
        std::map<std::string, bool> seen;
        for (const Status::PlayerSkin& player : found[i].samplePlayers) {
            seen[player.name] = true;
            if (i < g_settings.servers.size()) {
                auto& history = g_playerHistory[serverHistoryKey(g_settings.servers[i])];
                auto recorded = std::find_if(history.begin(), history.end(), [&](const HistoricalPlayer& item) { return item.name == player.name; });
                if (recorded == history.end()) { history.push_back(HistoricalPlayer{player.name, 0, player.facePng}); historyChanged = true; }
                else if (!player.facePng.empty()) recorded->facePng = player.facePng;
            }
            PlayerSession& session = g_playerSessions[i][player.name];
            const bool joinedNow = session.joinedAt == 0 || !session.online;
            if (joinedNow) { session.joinedAt = now; session.observedAtStartup = initialSample; }
            session.player = player;
            session.lastSeenAt = now;
            session.online = true;
            if (g_settings.notificationsEnabled && joinedNow && !initialSample && std::find(g_settings.trackedUsers.begin(), g_settings.trackedUsers.end(), player.name) != g_settings.trackedUsers.end()) {
                PostMessageW(g_overlay, WM_TRACKED_JOIN, 0, reinterpret_cast<LPARAM>(new std::wstring(toWide(player.name + " 님이 접속했습니다."))));
            }
        }
        for (auto& item : g_playerSessions[i]) {
            if (seen.find(item.first) != seen.end() || !item.second.online) continue;
            item.second.online = false;
            item.second.lastSeenAt = now;
            if (i < g_settings.servers.size()) {
                auto& history = g_playerHistory[serverHistoryKey(g_settings.servers[i])];
                auto recorded = std::find_if(history.begin(), history.end(), [&](const HistoricalPlayer& player) { return player.name == item.first; });
                if (recorded == history.end()) history.push_back(HistoricalPlayer{item.first, now, item.second.player.facePng});
                else { recorded->lastDisconnectedAt = now; if (!item.second.player.facePng.empty()) recorded->facePng = item.second.player.facePng; }
                historyChanged = true;
            }
        }
        g_receivedInitialSample[i] = true;
    }
    if (historyChanged) savePlayerHistoryUnlocked();
}

std::wstring timeText(std::time_t time) {
    std::tm local{}; localtime_s(&local, &time);
    wchar_t buffer[64]{}; wcsftime(buffer, 64, L"%Y-%m-%d %H:%M:%S", &local);
    return buffer;
}

std::wstring durationText(std::time_t started) {
    const long long seconds = std::max<long long>(0, std::time(nullptr) - started);
    return std::to_wstring(seconds / 3600) + L"h " + std::to_wstring((seconds / 60) % 60) + L"m " + std::to_wstring(seconds % 60) + L"s";
}

LRESULT CALLBACK playerProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_CREATE) {
        CreateWindowW(L"BUTTON", L"추적 사용자에 추가", WS_CHILD | WS_VISIBLE, 195, 224, 150, 28, window, reinterpret_cast<HMENU>(ID_TRACK), nullptr, nullptr);
        return 0;
    }
    if (message == WM_COMMAND && LOWORD(wParam) == ID_TRACK) {
        bool tracked = false;
        { std::lock_guard<std::mutex> lock(g_dataMutex);
            auto found = std::find(g_settings.trackedUsers.begin(), g_settings.trackedUsers.end(), g_selectedSession.player.name);
            if (found == g_settings.trackedUsers.end()) g_settings.trackedUsers.push_back(g_selectedSession.player.name);
            else { g_settings.trackedUsers.erase(found); tracked = true; }
        }
        saveSettings();
        SetWindowTextW(GetDlgItem(window, ID_TRACK), tracked ? L"추적 사용자에 추가" : L"추적 사용자에서 제거");
        return 0;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); RECT area{}; GetClientRect(window, &area);
        HBRUSH bg = CreateSolidBrush(RGB(24, 30, 42)); FillRect(dc, &area, bg); DeleteObject(bg);
        drawPng(dc, g_selectedSession.player.bodyPng, 22, 30, 150, 210);
        drawText(dc, toWide(g_selectedSession.player.name), 195, 35, area.right - 215, 28, 21, RGB(240, 245, 250), true);
        drawText(dc, toWide(g_selectedServer), 195, 68, area.right - 215, 22, 14, RGB(160, 180, 205));
        if (g_selectedSession.online) {
            drawText(dc, L"관측된 접속 시각", 195, 108, 130, 20, 13, RGB(155, 170, 190), true);
            drawText(dc, timeText(g_selectedSession.joinedAt), 195, 130, area.right - 215, 22, 14, RGB(230, 235, 242));
            drawText(dc, L"세션 유지 시간", 195, 166, 130, 20, 13, RGB(155, 170, 190), true);
            drawText(dc, durationText(g_selectedSession.joinedAt), 195, 188, area.right - 215, 22, 16, RGB(100, 220, 165), true);
            if (g_selectedSession.observedAtStartup) drawText(dc, L"앱 시작 전부터 접속했을 수 있습니다.", 195, 208, area.right - 215, 18, 11, RGB(180, 185, 200));
        } else {
            drawText(dc, L"접속 종료 시각", 195, 108, 130, 20, 13, RGB(155, 170, 190), true);
            drawText(dc, g_selectedSession.lastSeenAt > 0 ? timeText(g_selectedSession.lastSeenAt) : L"알 수 없음", 195, 130, area.right - 215, 22, 14, RGB(230, 235, 242));
            drawText(dc, L"오프라인", 195, 178, 130, 24, 18, RGB(210, 125, 135), true);
        }
        EndPaint(window, &ps); return 0;
    }
    if (message == WM_DESTROY) { g_playerWindow = nullptr; return 0; }
    return DefWindowProcW(window, message, wParam, lParam);
}

void openPlayerWindow(const PlayerSession& session, const std::string& serverName) {
    g_selectedSession = session; g_selectedServer = serverName;
    if (g_playerWindow) { InvalidateRect(g_playerWindow, nullptr, TRUE); ShowWindow(g_playerWindow, SW_SHOW); SetForegroundWindow(g_playerWindow); return; }
    WNDCLASSW wc{}; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"MinecraftPlayerDetails"; wc.lpfnWndProc = playerProc; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(IDI_APP_ICON)); wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); RegisterClassW(&wc);
    g_playerWindow = CreateWindowExW(WS_EX_DLGMODALFRAME, wc.lpszClassName, L"플레이어 정보", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 480, 300, g_overlay, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_playerWindow, SW_SHOW);
}

LRESULT CALLBACK modListProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_CREATE) {
        HWND list = CreateWindowW(L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT, 16, 42, 390, 280, window, reinterpret_cast<HMENU>(ID_MOD_LIST), GetModuleHandleW(nullptr), nullptr);
        for (const std::string& mod : g_selectedMods) {
            const std::wstring text = toWide(mod);
            SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str()));
        }
        return 0;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); RECT area{}; GetClientRect(window, &area);
        HBRUSH bg = CreateSolidBrush(RGB(24, 30, 42)); FillRect(dc, &area, bg); DeleteObject(bg);
        drawText(dc, toWide(g_selectedModServer), 16, 10, area.right - 32, 20, 15, RGB(235, 240, 250), true);
        EndPaint(window, &ps);
        return 0;
    }
    if (message == WM_DESTROY) { g_modWindow = nullptr; return 0; }
    return DefWindowProcW(window, message, wParam, lParam);
}

void openModListWindow(const Status& status, const std::string& serverName) {
    if (status.installedMods.empty()) return;
    g_selectedMods = status.installedMods;
    g_selectedModServer = serverName;
    if (g_modWindow) { InvalidateRect(g_modWindow, nullptr, TRUE); ShowWindow(g_modWindow, SW_SHOW); SetForegroundWindow(g_modWindow); return; }
    WNDCLASSW wc{}; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"MinecraftModList"; wc.lpfnWndProc = modListProc; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(IDI_APP_ICON)); wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); RegisterClassW(&wc);
    g_modWindow = CreateWindowExW(WS_EX_DLGMODALFRAME, wc.lpszClassName, localize(L"설치된 모드", L"Installed mods"), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 440, 380, g_overlay, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_modWindow, SW_SHOW);
}

LRESULT CALLBACK historyListSubclass(HWND list, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (message == WM_LBUTTONUP) {
        RECT area{}; GetClientRect(list, &area);
        const int x = GET_X_LPARAM(lParam);
        if (x >= area.right - 116) {
            const DWORD itemFromPoint = static_cast<DWORD>(SendMessageW(list, LB_ITEMFROMPOINT, 0, lParam));
            const int index = LOWORD(itemFromPoint);
            const bool outside = HIWORD(itemFromPoint) != 0;
            if (!outside && index >= 0 && index < static_cast<int>(g_selectedHistory.size())) {
                const std::string name = g_selectedHistory[index].name;
                { std::lock_guard<std::mutex> lock(g_dataMutex);
                    const auto tracked = std::find(g_settings.trackedUsers.begin(), g_settings.trackedUsers.end(), name);
                    if (tracked == g_settings.trackedUsers.end()) g_settings.trackedUsers.push_back(name);
                    else g_settings.trackedUsers.erase(tracked);
                }
                saveSettings();
                InvalidateRect(list, nullptr, TRUE);
                return 0;
            }
        }
    }
    if (message == WM_NCDESTROY) RemoveWindowSubclass(list, historyListSubclass, 1);
    return DefSubclassProc(list, message, wParam, lParam);
}

LRESULT CALLBACK historyListProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_CREATE) {
        HWND list = CreateWindowW(L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_OWNERDRAWFIXED, 16, 48, 392, 300, window, reinterpret_cast<HMENU>(ID_HISTORY_LIST), nullptr, nullptr);
        SendMessageW(list, WM_SETFONT, reinterpret_cast<WPARAM>(g_uiFont ? g_uiFont : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
        SendMessageW(list, LB_SETITEMHEIGHT, 0, 58);
        SetWindowSubclass(list, historyListSubclass, 1, 0);
        for (const HistoricalPlayer& player : g_selectedHistory) {
            const std::wstring item = toWide(player.name);
            SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
        }
        return 0;
    }
    if (message == WM_HISTORY_SKIN_RESULT) {
        HistorySkinResult* result = reinterpret_cast<HistorySkinResult*>(lParam);
        if (result && result->serverKey == g_selectedHistoryServerKey) {
            for (HistoricalPlayer& player : g_selectedHistory) if (player.name == result->name) { player.facePng = result->facePng; break; }
            { std::lock_guard<std::mutex> lock(g_dataMutex); auto history = g_playerHistory.find(result->serverKey); if (history != g_playerHistory.end()) for (HistoricalPlayer& player : history->second) if (player.name == result->name) { player.facePng = result->facePng; break; } }
            InvalidateRect(GetDlgItem(window, ID_HISTORY_LIST), nullptr, TRUE);
        }
        delete result;
        return 0;
    }
    if (message == WM_DRAWITEM) {
        const DRAWITEMSTRUCT* item = reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
        if (!item || item->CtlID != ID_HISTORY_LIST || item->itemID == static_cast<UINT>(-1) || item->itemID >= g_selectedHistory.size()) return TRUE;
        const HistoricalPlayer& player = g_selectedHistory[item->itemID];
        const bool selected = (item->itemState & ODS_SELECTED) != 0;
        HBRUSH background = CreateSolidBrush(selected ? RGB(52, 67, 91) : RGB(30, 36, 50)); FillRect(item->hDC, &item->rcItem, background); DeleteObject(background);
        drawPng(item->hDC, player.facePng, item->rcItem.left + 8, item->rcItem.top + 9, 40, 40);
        drawText(item->hDC, toWide(player.name), item->rcItem.left + 60, item->rcItem.top + 8, item->rcItem.right - item->rcItem.left - 190, 20, 14, RGB(238, 243, 250), true);
        const std::wstring disconnected = player.lastDisconnectedAt > 0 ? timeText(player.lastDisconnectedAt) : (g_settings.korean ? L"알 수 없음" : L"Unknown");
        drawText(item->hDC, (g_settings.korean ? L"마지막 접속 종료: " : L"Last disconnected: ") + disconnected, item->rcItem.left + 60, item->rcItem.top + 31, item->rcItem.right - item->rcItem.left - 190, 18, 12, RGB(165, 180, 202));
        bool tracked = false;
        { std::lock_guard<std::mutex> lock(g_dataMutex); tracked = std::find(g_settings.trackedUsers.begin(), g_settings.trackedUsers.end(), player.name) != g_settings.trackedUsers.end(); }
        RECT trackButton{item->rcItem.right - 112, item->rcItem.top + 14, item->rcItem.right - 8, item->rcItem.bottom - 14};
        HBRUSH trackBrush = CreateSolidBrush(tracked ? RGB(60, 145, 100) : RGB(70, 82, 105)); FillRect(item->hDC, &trackButton, trackBrush); DeleteObject(trackBrush);
        drawText(item->hDC, tracked ? (g_settings.korean ? L"추적 끄기" : L"Disable") : (g_settings.korean ? L"추적 켜기" : L"Enable"), trackButton.left + 10, trackButton.top + 5, trackButton.right - trackButton.left - 18, 18, 12, RGB(245, 248, 252), true);
        if (player.facePng.empty()) {
            const std::string requestKey = g_selectedHistoryServerKey + "\t" + player.name;
            if (g_historySkinRequests.insert(requestKey).second) {
                const std::string serverKey = g_selectedHistoryServerKey;
                const std::string name = player.name;
                std::thread([window, serverKey, name] { Status::PlayerSkin skin = loadPlayerSkin(name); if (IsWindow(window)) PostMessageW(window, WM_HISTORY_SKIN_RESULT, 0, reinterpret_cast<LPARAM>(new HistorySkinResult{serverKey, name, std::move(skin.facePng)})); }).detach();
            }
        }
        return TRUE;
    }
    if (message == WM_SIZE) {
        RECT area{}; GetClientRect(window, &area);
        MoveWindow(GetDlgItem(window, ID_HISTORY_LIST), 16, 48, static_cast<int>(std::max<LONG>(120, area.right - 32)), static_cast<int>(std::max<LONG>(80, area.bottom - 64)), TRUE);
        return 0;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); RECT area{}; GetClientRect(window, &area);
        HBRUSH background = CreateSolidBrush(RGB(24, 30, 42)); FillRect(dc, &area, background); DeleteObject(background);
        drawText(dc, toWide(g_selectedHistoryServer + (g_settings.korean ? " - 과거 접속 기록" : " - Permanent history")), 16, 13, area.right - 32, 24, 15, RGB(235, 240, 250), true);
        EndPaint(window, &ps);
        return 0;
    }
    if (message == WM_DESTROY) { g_historyWindow = nullptr; return 0; }
    return DefWindowProcW(window, message, wParam, lParam);
}

void openHistoryWindow(size_t serverIndex) {
    g_selectedHistory = historicalPlayers(serverIndex);
    { std::lock_guard<std::mutex> lock(g_dataMutex); g_selectedHistoryServer = serverIndex < g_settings.servers.size() ? g_settings.servers[serverIndex].name : "Server"; g_selectedHistoryServerKey = serverIndex < g_settings.servers.size() ? serverHistoryKey(g_settings.servers[serverIndex]) : ""; }
    g_historySkinRequests.clear();
    if (g_historyWindow) {
        HWND list = GetDlgItem(g_historyWindow, ID_HISTORY_LIST);
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
        for (const HistoricalPlayer& player : g_selectedHistory) { const std::wstring item = toWide(player.name); SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str())); }
        InvalidateRect(g_historyWindow, nullptr, TRUE);
        ShowWindow(g_historyWindow, SW_SHOW);
        SetForegroundWindow(g_historyWindow);
        return;
    }
    WNDCLASSW wc{}; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"MinecraftPlayerHistory"; wc.lpfnWndProc = historyListProc; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(IDI_APP_ICON)); wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); RegisterClassW(&wc);
    g_historyWindow = CreateWindowExW(WS_EX_DLGMODALFRAME, wc.lpszClassName, localize(L"과거 접속 기록", L"Permanent history"), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_SIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 440, 410, g_overlay, nullptr, wc.hInstance, nullptr);
    ShowWindow(g_historyWindow, SW_SHOW);
}

void refreshDraftList(HWND window) {
    HWND list = GetDlgItem(window, ID_LIST);
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    for (const Server& server : g_draftServers) {
        const std::wstring line = toWide(server.name + " - " + server.host + ":" + std::to_string(server.port));
        SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
    }
}

Server serverFromFields(HWND window) {
    Server server;
    server.name = getControlText(GetDlgItem(window, ID_NAME));
    server.host = getControlText(GetDlgItem(window, ID_HOST));
    if (server.name.empty()) server.name = server.host.empty() ? "New Server" : server.host;
    try { server.port = static_cast<unsigned short>(std::clamp(std::stoi(getControlText(GetDlgItem(window, ID_PORT))), 1, 65535)); }
    catch (...) {}
    return server;
}

void loadSelectedServer(HWND window) {
    const int selected = static_cast<int>(SendMessageW(GetDlgItem(window, ID_LIST), LB_GETCURSEL, 0, 0));
    if (selected < 0 || selected >= static_cast<int>(g_draftServers.size())) return;
    const Server& server = g_draftServers[selected];
    setControlText(GetDlgItem(window, ID_NAME), server.name);
    setControlText(GetDlgItem(window, ID_HOST), server.host);
    setControlText(GetDlgItem(window, ID_PORT), std::to_string(server.port));
}

void refreshTrackedList(HWND window) {
    HWND list = GetDlgItem(window, ID_TRACK_LIST);
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    std::lock_guard<std::mutex> lock(g_dataMutex);
    for (const std::string& name : g_settings.trackedUsers) {
        const std::wstring item = toWide(name);
        SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
    }
}

void showSettingsTab(HWND window, int tabIndex) {
    const int serverControls[] = { ID_SERVER_TITLE, ID_LIST, ID_NAME_LABEL, ID_NAME, ID_HOST_LABEL, ID_HOST, ID_PORT_LABEL, ID_PORT, ID_ADD, ID_UPDATE, ID_REMOVE };
    for (int id : serverControls) ShowWindow(GetDlgItem(window, id), tabIndex == 0 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_TRACK_TITLE), tabIndex == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_TRACK_LIST), tabIndex == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_TRACK_INPUT), tabIndex == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_TRACK_ADD), tabIndex == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_TRACK_REMOVE), tabIndex == 1 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_LANGUAGE_TITLE), tabIndex == 2 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_LANGUAGE_COMBO), tabIndex == 2 ? SW_SHOW : SW_HIDE);
    const int notificationControls[] = { ID_NOTIFY_ENABLED, ID_NOTIFY_SOUND, ID_NOTIFY_SERVER };
    for (int id : notificationControls) ShowWindow(GetDlgItem(window, id), tabIndex == 3 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_REFRESH_TITLE), tabIndex == 4 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_REFRESH), tabIndex == 4 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_THEME_TITLE), tabIndex == 5 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_THEME_COMBO), tabIndex == 5 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_SHOW_TASKBAR_ICON), tabIndex == 5 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_CREDITS_TITLE), tabIndex == 6 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_CREDITS_TEXT), tabIndex == 6 ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(window, ID_UPDATE_INFO), tabIndex == 6 ? SW_SHOW : SW_HIDE);
    if (tabIndex == 1) refreshTrackedList(window);
    InvalidateRect(window, nullptr, TRUE);
}

LRESULT CALLBACK settingsProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_CREATE) {
        if (!g_settingsDarkBrush) g_settingsDarkBrush = CreateSolidBrush(RGB(30, 36, 50));
        HWND tabs = CreateWindowW(WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 12, 10, 420, 32, window, reinterpret_cast<HMENU>(ID_TAB), nullptr, nullptr);
        TCITEMW serverTab{}; serverTab.mask = TCIF_TEXT; serverTab.pszText = const_cast<wchar_t*>(localize(L"서버", L"Servers")); TabCtrl_InsertItem(tabs, 0, &serverTab);
        TCITEMW trackedTab{}; trackedTab.mask = TCIF_TEXT; trackedTab.pszText = const_cast<wchar_t*>(localize(L"추적 사용자", L"Tracked users")); TabCtrl_InsertItem(tabs, 1, &trackedTab);
        TCITEMW languageTab{}; languageTab.mask = TCIF_TEXT; languageTab.pszText = const_cast<wchar_t*>(localize(L"언어", L"Language")); TabCtrl_InsertItem(tabs, 2, &languageTab);
        TCITEMW notificationTab{}; notificationTab.mask = TCIF_TEXT; notificationTab.pszText = const_cast<wchar_t*>(localize(L"알림", L"Notifications")); TabCtrl_InsertItem(tabs, 3, &notificationTab);
        TCITEMW refreshTab{}; refreshTab.mask = TCIF_TEXT; refreshTab.pszText = const_cast<wchar_t*>(localize(L"새로고침", L"Refresh")); TabCtrl_InsertItem(tabs, 4, &refreshTab);
        TCITEMW themeTab{}; themeTab.mask = TCIF_TEXT; themeTab.pszText = const_cast<wchar_t*>(localize(L"테마", L"Theme")); TabCtrl_InsertItem(tabs, 5, &themeTab);
        TCITEMW creditsTab{}; creditsTab.mask = TCIF_TEXT; creditsTab.pszText = const_cast<wchar_t*>(localize(L"크레딧", L"Credits")); TabCtrl_InsertItem(tabs, 6, &creditsTab);
        SendMessageW(tabs, WM_SETFONT, reinterpret_cast<WPARAM>(g_uiFont), TRUE);
        CreateWindowW(L"STATIC", localize(L"등록된 서버", L"Registered servers"), WS_CHILD | WS_VISIBLE, 15, 52, 160, 20, window, reinterpret_cast<HMENU>(ID_SERVER_TITLE), nullptr, nullptr);
        CreateWindowW(L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOTIFY | WS_VSCROLL, 15, 74, 410, 150, window, reinterpret_cast<HMENU>(ID_LIST), nullptr, nullptr);
        CreateWindowW(L"STATIC", localize(L"이름", L"Name"), WS_CHILD | WS_VISIBLE, 15, 238, 70, 20, window, reinterpret_cast<HMENU>(ID_NAME_LABEL), nullptr, nullptr);
        CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER, 90, 234, 335, 24, window, reinterpret_cast<HMENU>(ID_NAME), nullptr, nullptr);
        CreateWindowW(L"STATIC", localize(L"주소", L"Host"), WS_CHILD | WS_VISIBLE, 15, 272, 70, 20, window, reinterpret_cast<HMENU>(ID_HOST_LABEL), nullptr, nullptr);
        CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER, 90, 268, 335, 24, window, reinterpret_cast<HMENU>(ID_HOST), nullptr, nullptr);
        CreateWindowW(L"STATIC", localize(L"포트", L"Port"), WS_CHILD | WS_VISIBLE, 15, 306, 70, 20, window, reinterpret_cast<HMENU>(ID_PORT_LABEL), nullptr, nullptr);
        CreateWindowW(L"EDIT", L"25565", WS_CHILD | WS_VISIBLE | WS_BORDER, 90, 302, 100, 24, window, reinterpret_cast<HMENU>(ID_PORT), nullptr, nullptr);
        CreateWindowW(L"BUTTON", localize(L"추가", L"Add"), WS_CHILD | WS_VISIBLE, 15, 350, 85, 28, window, reinterpret_cast<HMENU>(ID_ADD), nullptr, nullptr);
        CreateWindowW(L"BUTTON", localize(L"수정", L"Update"), WS_CHILD | WS_VISIBLE, 110, 350, 85, 28, window, reinterpret_cast<HMENU>(ID_UPDATE), nullptr, nullptr);
        CreateWindowW(L"BUTTON", localize(L"삭제", L"Remove"), WS_CHILD | WS_VISIBLE, 205, 350, 85, 28, window, reinterpret_cast<HMENU>(ID_REMOVE), nullptr, nullptr);
        CreateWindowW(L"STATIC", localize(L"플레이어 정보 창에서 추적 사용자를 관리합니다.", L"Manage tracked users from a player details window."), WS_CHILD, 25, 60, 390, 25, window, reinterpret_cast<HMENU>(ID_TRACK_TITLE), nullptr, nullptr);
        CreateWindowW(L"LISTBOX", L"", WS_CHILD | WS_BORDER | WS_VSCROLL, 25, 92, 390, 205, window, reinterpret_cast<HMENU>(ID_TRACK_LIST), nullptr, nullptr);
        CreateWindowW(L"EDIT", L"", WS_CHILD | WS_BORDER | ES_AUTOHSCROLL, 25, 312, 270, 24, window, reinterpret_cast<HMENU>(ID_TRACK_INPUT), nullptr, nullptr);
        CreateWindowW(L"BUTTON", localize(L"추가", L"Add"), WS_CHILD, 305, 312, 110, 24, window, reinterpret_cast<HMENU>(ID_TRACK_ADD), nullptr, nullptr);
        CreateWindowW(L"BUTTON", localize(L"선택 삭제", L"Remove selected"), WS_CHILD, 25, 350, 130, 26, window, reinterpret_cast<HMENU>(ID_TRACK_REMOVE), nullptr, nullptr);
        CreateWindowW(L"STATIC", localize(L"표시 언어", L"Display language"), WS_CHILD, 25, 70, 180, 24, window, reinterpret_cast<HMENU>(ID_LANGUAGE_TITLE), nullptr, nullptr);
        HWND languages = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL, 25, 98, 230, 120, window, reinterpret_cast<HMENU>(ID_LANGUAGE_COMBO), nullptr, nullptr);
        SendMessageW(languages, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
        SendMessageW(languages, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"한국어"));
        SendMessageW(languages, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"English"));
        { std::lock_guard<std::mutex> lock(g_dataMutex); SendMessageW(languages, CB_SETCURSEL, g_settings.korean ? 0 : 1, 0); }
        HWND enabled = CreateWindowW(L"BUTTON", localize(L"플레이어 접속 알림 사용", L"Enable player join alerts"), WS_CHILD | BS_AUTOCHECKBOX, 25, 65, 280, 24, window, reinterpret_cast<HMENU>(ID_NOTIFY_ENABLED), nullptr, nullptr);
        HWND serverAlert = CreateWindowW(L"BUTTON", localize(L"서버 온라인/오프라인 알림", L"Notify server online/offline"), WS_CHILD | BS_AUTOCHECKBOX, 25, 98, 300, 24, window, reinterpret_cast<HMENU>(ID_NOTIFY_SERVER), nullptr, nullptr);
        CreateWindowW(L"STATIC", localize(L"알림 소리", L"Alert sound"), WS_CHILD, 25, 140, 120, 22, window, nullptr, nullptr, nullptr);
        HWND sound = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST, 25, 165, 250, 120, window, reinterpret_cast<HMENU>(ID_NOTIFY_SOUND), nullptr, nullptr);
        SendMessageW(sound, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(localize(L"기본 알림음", L"Default")));
        SendMessageW(sound, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(localize(L"경고음", L"Exclamation")));
        SendMessageW(sound, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(localize(L"질문음", L"Question")));
        SendMessageW(sound, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(localize(L"오류음", L"Error")));
        SendMessageW(sound, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(localize(L"소리 없음", L"No sound")));
        CreateWindowW(L"STATIC", localize(L"서버 상태 새로고침 주기 (밀리초)", L"Server refresh interval (milliseconds)"), WS_CHILD, 25, 70, 300, 22, window, reinterpret_cast<HMENU>(ID_REFRESH_TITLE), nullptr, nullptr);
        HWND refresh = CreateWindowW(L"EDIT", L"", WS_CHILD | ES_NUMBER | WS_BORDER, 25, 100, 180, 24, window, reinterpret_cast<HMENU>(ID_REFRESH), nullptr, nullptr);
        CreateWindowW(L"STATIC", localize(L"앱 테마", L"App theme"), WS_CHILD, 25, 70, 180, 24, window, reinterpret_cast<HMENU>(ID_THEME_TITLE), nullptr, nullptr);
        HWND theme = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST, 25, 98, 230, 100, window, reinterpret_cast<HMENU>(ID_THEME_COMBO), nullptr, nullptr);
        SendMessageW(theme, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(localize(L"어두운 테마", L"Dark")));
        SendMessageW(theme, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(localize(L"밝은 테마", L"Light")));
        HWND showTaskbarIcon = CreateWindowW(L"BUTTON", localize(L"작업 표시줄에 아이콘 표시", L"Show icon on the taskbar"), WS_CHILD | BS_AUTOCHECKBOX, 25, 145, 300, 24, window, reinterpret_cast<HMENU>(ID_SHOW_TASKBAR_ICON), nullptr, nullptr);
        CreateWindowW(L"STATIC", localize(L"크레딧", L"Credits"), WS_CHILD, 25, 70, 380, 26, window, reinterpret_cast<HMENU>(ID_CREDITS_TITLE), nullptr, nullptr);
        CreateWindowW(L"STATIC", L"Delta Technology 제작\r\n마인크래프트 서버 추적기\r\n공개판 v1.1.0\r\n\r\n히어로 레드와 불꽃단 여러분께\r\n무한한 감사를 표합니다.", WS_CHILD | SS_LEFT, 25, 108, 380, 140, window, reinterpret_cast<HMENU>(ID_CREDITS_TEXT), nullptr, nullptr);
        CreateWindowW(L"STATIC", localize(L"현재 버전: 1.1.0\r\n새 버전이 있으면 메인 창의 설정 버튼 왼쪽에 업데이트 버튼이 표시됩니다.", L"Current version: 1.1.0\r\nAn Update button appears to the left of Settings when a new release is available."), WS_CHILD, 25, 260, 390, 60, window, reinterpret_cast<HMENU>(ID_UPDATE_INFO), nullptr, nullptr);
        { std::lock_guard<std::mutex> lock(g_dataMutex); SendMessageW(enabled, BM_SETCHECK, g_settings.notificationsEnabled ? BST_CHECKED : BST_UNCHECKED, 0); SendMessageW(serverAlert, BM_SETCHECK, g_settings.serverStatusNotifications ? BST_CHECKED : BST_UNCHECKED, 0); SendMessageW(sound, CB_SETCURSEL, g_settings.soundStyle, 0); setControlText(refresh, std::to_string(g_settings.refreshMs)); SendMessageW(theme, CB_SETCURSEL, g_settings.theme, 0); SendMessageW(showTaskbarIcon, BM_SETCHECK, g_settings.showTaskbarIcon ? BST_CHECKED : BST_UNCHECKED, 0); g_settingsThemePreview = g_settings.theme; }
        CreateWindowW(L"BUTTON", localize(L"저장", L"Save"), WS_CHILD | WS_VISIBLE, 330, 415, 95, 28, window, reinterpret_cast<HMENU>(ID_SAVE), nullptr, nullptr);
        refreshDraftList(window);
        showSettingsTab(window, 0);
        return 0;
    }
    if (message == WM_ERASEBKGND) {
        const bool dark = g_settingsThemePreview == 0;
        RECT area{}; GetClientRect(window, &area);
        HBRUSH background = dark ? g_settingsDarkBrush : CreateSolidBrush(RGB(248, 250, 255));
        FillRect(reinterpret_cast<HDC>(wParam), &area, background);
        if (!dark) DeleteObject(background);
        if (TabCtrl_GetCurSel(GetDlgItem(window, ID_TAB)) == 6) { RECT creditsArea{12, 43, area.right - 12, area.bottom - 42}; drawCreditBackground(reinterpret_cast<HDC>(wParam), creditsArea); return 1; }
        return 1;
    }
    if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN || message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX) {
        const bool creditsControl = message == WM_CTLCOLORSTATIC && (GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) == ID_CREDITS_TITLE || GetDlgCtrlID(reinterpret_cast<HWND>(lParam)) == ID_CREDITS_TEXT);
        if (creditsControl) {
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, g_settingsThemePreview == 0 ? RGB(242, 246, 255) : RGB(28, 36, 48));
            SetBkMode(dc, TRANSPARENT);
            return reinterpret_cast<LRESULT>(GetStockObject(NULL_BRUSH));
        }
        if (g_settingsThemePreview == 0) {
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, RGB(232, 237, 246));
            SetBkColor(dc, RGB(30, 36, 50));
            return reinterpret_cast<LRESULT>(g_settingsDarkBrush);
        }
    }
    if (message == WM_NOTIFY) {
        const NMHDR* notify = reinterpret_cast<const NMHDR*>(lParam);
        if (notify->idFrom == ID_TAB && notify->code == TCN_SELCHANGE) { showSettingsTab(window, TabCtrl_GetCurSel(GetDlgItem(window, ID_TAB))); return 0; }
    }
    if (message == WM_COMMAND) {
        const int id = LOWORD(wParam);
        const int selected = static_cast<int>(SendMessageW(GetDlgItem(window, ID_LIST), LB_GETCURSEL, 0, 0));
        if (id == ID_THEME_COMBO && HIWORD(wParam) == CBN_SELCHANGE) { g_settingsThemePreview = static_cast<int>(SendMessageW(GetDlgItem(window, ID_THEME_COMBO), CB_GETCURSEL, 0, 0)); InvalidateRect(window, nullptr, TRUE); return 0; }
        if (id == ID_LIST && HIWORD(wParam) == LBN_SELCHANGE) { loadSelectedServer(window); return 0; }
        if (id == ID_TRACK_ADD) {
            const std::string name = getControlText(GetDlgItem(window, ID_TRACK_INPUT));
            if (!name.empty()) {
                std::lock_guard<std::mutex> lock(g_dataMutex);
                if (std::find(g_settings.trackedUsers.begin(), g_settings.trackedUsers.end(), name) == g_settings.trackedUsers.end()) g_settings.trackedUsers.push_back(name);
                SetWindowTextW(GetDlgItem(window, ID_TRACK_INPUT), L"");
            }
            refreshTrackedList(window);
            return 0;
        }
        if (id == ID_TRACK_REMOVE) {
            const int tracked = static_cast<int>(SendMessageW(GetDlgItem(window, ID_TRACK_LIST), LB_GETCURSEL, 0, 0));
            if (tracked >= 0) { std::lock_guard<std::mutex> lock(g_dataMutex); if (tracked < static_cast<int>(g_settings.trackedUsers.size())) g_settings.trackedUsers.erase(g_settings.trackedUsers.begin() + tracked); }
            refreshTrackedList(window);
            return 0;
        }
        if (id == ID_ADD) {
            const Server server = serverFromFields(window);
            if (!server.host.empty() && g_draftServers.size() < 50) { g_draftServers.push_back(server); refreshDraftList(window); }
            return 0;
        }
        if (id == ID_UPDATE && selected >= 0) {
            const Server server = serverFromFields(window);
            if (!server.host.empty()) { g_draftServers[selected] = server; refreshDraftList(window); }
            return 0;
        }
        if (id == ID_REMOVE && selected >= 0 && g_draftServers.size() > 1) { g_draftServers.erase(g_draftServers.begin() + selected); refreshDraftList(window); return 0; }
        if (id == ID_SAVE) {
            const bool korean = SendMessageW(GetDlgItem(window, ID_LANGUAGE_COMBO), CB_GETCURSEL, 0, 0) != 1;
            const bool showTaskbarIcon = SendMessageW(GetDlgItem(window, ID_SHOW_TASKBAR_ICON), BM_GETCHECK, 0, 0) == BST_CHECKED;
            int refreshMs = 3000; try { refreshMs = std::max(1000, std::stoi(getControlText(GetDlgItem(window, ID_REFRESH)))); } catch (...) {}
            { std::lock_guard<std::mutex> lock(g_dataMutex);
                const std::vector<Server> previousServers = g_settings.servers;
                const auto previousStatuses = g_statuses;
                const auto previousSessions = g_playerSessions;
                const auto previousPlayersExpanded = g_playersExpanded;
                const auto previousLeftExpanded = g_leftPlayersExpanded;
                const auto previousInitialSamples = g_receivedInitialSample;
                const auto previousInitialStatuses = g_receivedInitialServerStatus;
                const auto previousForgeCompleted = g_forgeProbeCompleted;
                const auto previousInvalidResponses = g_consecutiveInvalidResponses;

                std::vector<Status> preservedStatuses(g_draftServers.size());
                std::vector<std::map<std::string, PlayerSession>> preservedSessions(g_draftServers.size());
                std::vector<bool> preservedPlayersExpanded(g_draftServers.size(), false);
                std::vector<bool> preservedLeftExpanded(g_draftServers.size(), false);
                std::vector<bool> preservedInitialSamples(g_draftServers.size(), false);
                std::vector<bool> preservedInitialStatuses(g_draftServers.size(), false);
                std::vector<bool> preservedForgeCompleted(g_draftServers.size(), false);
                std::vector<int> preservedInvalidResponses(g_draftServers.size(), 0);
                for (size_t next = 0; next < g_draftServers.size(); ++next) {
                    const auto previous = std::find_if(previousServers.begin(), previousServers.end(), [&](const Server& server) { return server.host == g_draftServers[next].host && server.port == g_draftServers[next].port; });
                    if (previous == previousServers.end()) continue;
                    const size_t old = static_cast<size_t>(std::distance(previousServers.begin(), previous));
                    if (old < previousStatuses.size()) preservedStatuses[next] = previousStatuses[old];
                    if (old < previousSessions.size()) preservedSessions[next] = previousSessions[old];
                    if (old < previousPlayersExpanded.size()) preservedPlayersExpanded[next] = previousPlayersExpanded[old];
                    if (old < previousLeftExpanded.size()) preservedLeftExpanded[next] = previousLeftExpanded[old];
                    if (old < previousInitialSamples.size()) preservedInitialSamples[next] = previousInitialSamples[old];
                    if (old < previousInitialStatuses.size()) preservedInitialStatuses[next] = previousInitialStatuses[old];
                    if (old < previousForgeCompleted.size()) preservedForgeCompleted[next] = previousForgeCompleted[old];
                    if (old < previousInvalidResponses.size()) preservedInvalidResponses[next] = previousInvalidResponses[old];
                }
                g_settings.servers = g_draftServers; g_settings.korean = korean; g_settings.refreshMs = refreshMs; g_settings.notificationsEnabled = SendMessageW(GetDlgItem(window, ID_NOTIFY_ENABLED), BM_GETCHECK, 0, 0) == BST_CHECKED; g_settings.serverStatusNotifications = SendMessageW(GetDlgItem(window, ID_NOTIFY_SERVER), BM_GETCHECK, 0, 0) == BST_CHECKED; g_settings.soundStyle = static_cast<int>(SendMessageW(GetDlgItem(window, ID_NOTIFY_SOUND), CB_GETCURSEL, 0, 0)); g_settings.theme = static_cast<int>(SendMessageW(GetDlgItem(window, ID_THEME_COMBO), CB_GETCURSEL, 0, 0)); g_settings.showTaskbarIcon = showTaskbarIcon;
                g_statuses = std::move(preservedStatuses); g_playerSessions = std::move(preservedSessions); g_playersExpanded = std::move(preservedPlayersExpanded); g_leftPlayersExpanded = std::move(preservedLeftExpanded); g_receivedInitialSample = std::move(preservedInitialSamples); g_receivedInitialServerStatus = std::move(preservedInitialStatuses); g_forgeProbeCompleted = std::move(preservedForgeCompleted); g_consecutiveInvalidResponses = std::move(preservedInvalidResponses);
            }
            saveSettings();
            g_refreshRequested = true;
            SetWindowPos(g_overlay, HWND_TOPMOST, 0, 0, desiredOverlayWidth(), desiredOverlayHeight(), SWP_NOMOVE | SWP_NOACTIVATE);
            InvalidateRect(g_overlay, nullptr, TRUE);
            DestroyWindow(window);
            ShowWindow(g_overlay, SW_HIDE);
            LONG_PTR extendedStyle = GetWindowLongPtrW(g_overlay, GWL_EXSTYLE);
            extendedStyle &= ~(WS_EX_APPWINDOW | WS_EX_TOOLWINDOW);
            extendedStyle |= showTaskbarIcon ? WS_EX_APPWINDOW : WS_EX_TOOLWINDOW;
            SetWindowLongPtrW(g_overlay, GWL_EXSTYLE, extendedStyle);
            SetWindowPos(g_overlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            ShowWindow(g_overlay, SW_SHOWNOACTIVATE);
            return 0;
        }
    }
    if (message == WM_DESTROY) { g_settingsThemePreview = -1; if (g_settingsDarkBrush) { DeleteObject(g_settingsDarkBrush); g_settingsDarkBrush = nullptr; } g_settingsWindow = nullptr; return 0; }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK overlayProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_SERVER_BASIC_RESULT) {
        BasicServerResult* result = reinterpret_cast<BasicServerResult*>(lParam);
        if (result) {
            { std::lock_guard<std::mutex> lock(g_dataMutex);
                const size_t i = result->index;
                if (i < g_settings.servers.size() && g_settings.servers[i].host == result->server.host && g_settings.servers[i].port == result->server.port) {
                    if (g_receivedInitialServerStatus.size() != g_settings.servers.size()) g_receivedInitialServerStatus.assign(g_settings.servers.size(), false);
                    if (g_forgeProbeCompleted.size() != g_settings.servers.size()) g_forgeProbeCompleted.assign(g_settings.servers.size(), false);
                    if (g_consecutiveInvalidResponses.size() != g_settings.servers.size()) g_consecutiveInvalidResponses.assign(g_settings.servers.size(), 0);
                    const bool invalidResponse = !result->status.online && result->status.detail == "Invalid response";
                    if (invalidResponse) ++g_consecutiveInvalidResponses[i];
                    else g_consecutiveInvalidResponses[i] = 0;

                    // A malformed status packet can be a transient network/server hiccup.
                    // Keep the last accepted value until the same server returns it five times in a row.
                    const bool acceptStatus = !invalidResponse || g_consecutiveInvalidResponses[i] >= 5;
                    if (acceptStatus) {
                        const bool hadInitialStatus = g_receivedInitialServerStatus[i];
                        const bool wasOnline = i < g_statuses.size() && g_statuses[i].online;
                        if (hadInitialStatus && g_settings.notificationsEnabled && g_settings.serverStatusNotifications && wasOnline != result->status.online) {
                            const std::string text = g_settings.servers[i].name + (result->status.online ? " 서버가 온라인 상태가 되었습니다." : " 서버가 오프라인 상태가 되었습니다.");
                            PostMessageW(window, WM_TRACKED_JOIN, 0, reinterpret_cast<LPARAM>(new std::wstring(toWide(text))));
                        }
                        if (!hadInitialStatus) {
                            result->status.stateSince = std::time(nullptr);
                            result->status.stateObservedAtStartup = true;
                        } else if (wasOnline != result->status.online) {
                            result->status.stateSince = std::time(nullptr);
                            result->status.stateObservedAtStartup = false;
                        } else if (i < g_statuses.size()) {
                            result->status.stateSince = g_statuses[i].stateSince;
                            result->status.stateObservedAtStartup = g_statuses[i].stateObservedAtStartup;
                        }
                        g_receivedInitialServerStatus[i] = true;
                        if (!result->status.online) g_forgeProbeCompleted[i] = false;
                        else if (wasOnline && i < g_statuses.size()) {
                            result->status.loader = g_statuses[i].loader;
                            result->status.installedMods = g_statuses[i].installedMods;
                            result->status.motd = g_statuses[i].motd;
                            result->status.serverVersion = g_statuses[i].serverVersion;
                            result->status.loaderLoading = false;
                            result->status.modsLoading = false;
                        }
                        if (i < g_statuses.size()) stabilizePlayerOrder(result->status, g_statuses[i]);
                        if (i < g_statuses.size()) g_statuses[i] = result->status;
                    }
                }
            }
            delete result;
        }
        InvalidateRect(window, nullptr, TRUE);
        return 0;
    }
    if (message == WM_SERVER_LOADER_RESULT || message == WM_SERVER_MODS_RESULT) {
        ServerDetailResult* result = reinterpret_cast<ServerDetailResult*>(lParam);
        if (result) {
            { std::lock_guard<std::mutex> lock(g_dataMutex);
                const size_t i = result->index;
                if (i < g_statuses.size() && i < g_settings.servers.size() && g_settings.servers[i].host == result->server.host && g_settings.servers[i].port == result->server.port) {
                    if (message == WM_SERVER_LOADER_RESULT) {
                        g_statuses[i].loader = result->detected ? result->loader : "Unknown";
                        g_statuses[i].loaderLoading = false;
                        g_statuses[i].modsLoading = true;
                    } else {
                        if (result->detected) g_statuses[i].installedMods = result->mods;
                        g_statuses[i].modsLoading = false;
                        if (i < g_forgeProbeCompleted.size()) g_forgeProbeCompleted[i] = true;
                    }
                }
            }
            delete result;
        }
        InvalidateRect(window, nullptr, TRUE);
        return 0;
    }
    if (message == WM_SERVER_SKIN_RESULT) {
        ServerSkinResult* result = reinterpret_cast<ServerSkinResult*>(lParam);
        if (result) {
            { std::lock_guard<std::mutex> lock(g_dataMutex);
                const size_t i = result->index;
                if (i < g_statuses.size() && i < g_settings.servers.size() && g_settings.servers[i].host == result->server.host && g_settings.servers[i].port == result->server.port) {
                    for (Status::PlayerSkin& displayed : g_statuses[i].samplePlayers) {
                        if (displayed.name == result->skin.name) { displayed.facePng = std::move(result->skin.facePng); displayed.bodyPng = std::move(result->skin.bodyPng); break; }
                    }
                }
            }
            delete result;
        }
        InvalidateRect(window, nullptr, TRUE);
        return 0;
    }
    if (message == WM_NCHITTEST) {
        POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(window, &point);
        RECT client{}; GetClientRect(window, &client);
        if (point.x >= client.right - 7 && point.y >= client.bottom - 7) return HTBOTTOMRIGHT;
        if (point.x >= client.right - 7) return HTRIGHT;
        if (point.y >= client.bottom - 7) return HTBOTTOM;
        // The settings button is inside the title area, but it must receive a
        // normal client click instead of being treated as a drag operation.
        if (point.x >= client.right - (g_updateAvailable ? 201 : 165) && point.y < kHeaderHeight) return HTCLIENT;
        return point.y < kHeaderHeight ? HTCAPTION : HTCLIENT;
    }
    if (message == WM_LBUTTONUP) {
        const int clickX = GET_X_LPARAM(lParam);
        const int clickY = GET_Y_LPARAM(lParam);
        RECT client{}; GetClientRect(window, &client);
        if (clickX >= client.right - 40 && clickY < kHeaderHeight) {
            DestroyWindow(window);
            return 0;
        }
        if (clickX >= client.right - 74 && clickX < client.right - 40 && clickY < kHeaderHeight) {
            g_compactMode = !g_compactMode;
            SetWindowPos(window, HWND_TOPMOST, 0, 0, desiredOverlayWidth(), desiredOverlayHeight(), SWP_NOMOVE | SWP_NOACTIVATE);
            InvalidateRect(window, nullptr, TRUE);
            return 0;
        }
        if (g_updateAvailable && clickX >= client.right - 196 && clickX < client.right - 168 && clickY >= 7 && clickY < 35) {
            const wchar_t* url = g_updateReleaseUrl.empty() ? kLatestReleaseUrl : g_updateReleaseUrl.c_str();
            ShellExecuteW(window, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }
        if (clickX >= client.right - 165 && clickX < client.right - 74 && clickY < kHeaderHeight && !g_settingsWindow) {
            { std::lock_guard<std::mutex> lock(g_dataMutex); g_draftServers = g_settings.servers; }
            WNDCLASSW wc{}; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = L"MinecraftOverlaySettings"; wc.lpfnWndProc = settingsProc; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(IDI_APP_ICON)); wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1); RegisterClassW(&wc);
            g_settingsWindow = CreateWindowExW(WS_EX_DLGMODALFRAME, wc.lpszClassName, localize(L"설정", L"Settings"), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 456, 500, window, nullptr, wc.hInstance, nullptr);
            ShowWindow(g_settingsWindow, SW_SHOW);
            return 0;
        }
        std::vector<Status> current;
        { std::lock_guard<std::mutex> lock(g_dataMutex); current = g_statuses; }
        int y = kHeaderHeight;
        for (size_t i = 0; i < g_playersExpanded.size(); ++i) {
            const size_t playerCount = i < current.size() ? current[i].samplePlayers.size() : 0;
            const int height = cardHeight(i, playerCount);
            if (!g_compactMode && clickY >= y && clickY < y + height) {
                if (i < current.size() && current[i].online && !current[i].installedMods.empty() && clickY >= y + 100 && clickY < y + 122) {
                    std::string serverName;
                    { std::lock_guard<std::mutex> lock(g_dataMutex); if (i < g_settings.servers.size()) serverName = g_settings.servers[i].name; }
                    openModListWindow(current[i], serverName);
                    return 0;
                }
                const int listTop = y + 122;
                const int row = (clickY - listTop) / 38;
                const int shownPlayers = static_cast<int>(std::min<size_t>(playerCount, 8));
                if (g_playersExpanded[i] && row >= 0 && row < shownPlayers) {
                    const std::string name = current[i].samplePlayers[row].name;
                    std::lock_guard<std::mutex> lock(g_dataMutex);
                    const auto found = g_playerSessions[i].find(name);
                    if (found != g_playerSessions[i].end()) openPlayerWindow(found->second, g_settings.servers[i].name);
                    return 0;
                }
                if (g_playersExpanded[i]) {
                    const int leftHeaderY = listTop + shownPlayers * 38;
                    int offlineCount = 0;
                    { std::lock_guard<std::mutex> lock(g_dataMutex); if (i < g_playerSessions.size()) for (const auto& item : g_playerSessions[i]) if (!item.second.online) ++offlineCount; }
                    const int shownOffline = i < g_leftPlayersExpanded.size() && g_leftPlayersExpanded[i] ? std::min(offlineCount, 8) : 0;
                    if (clickY >= leftHeaderY && clickY < leftHeaderY + 28) {
                        g_leftPlayersExpanded[i] = !g_leftPlayersExpanded[i];
                    } else if (shownOffline > 0 && clickY >= leftHeaderY + 28 && clickY < leftHeaderY + 28 + shownOffline * 34) {
                        const int offlineRow = (clickY - (leftHeaderY + 28)) / 34;
                    PlayerSession selectedSession;
                    bool foundSession = false;
                    std::string serverName;
                    { std::lock_guard<std::mutex> lock(g_dataMutex);
                        if (i < g_playerSessions.size()) {
                            int rowNumber = 0;
                            for (const auto& item : g_playerSessions[i]) {
                                if (item.second.online) continue;
                                if (rowNumber++ == offlineRow) { selectedSession = item.second; foundSession = true; break; }
                            }
                        }
                        if (i < g_settings.servers.size()) serverName = g_settings.servers[i].name;
                    }
                    if (foundSession) openPlayerWindow(selectedSession, serverName);
                    return 0;
                    } else {
                        const int historyHeaderY = leftHeaderY + 28 + shownOffline * 34;
                        if (clickY >= historyHeaderY && clickY < historyHeaderY + 28) {
                            openHistoryWindow(i);
                            return 0;
                        } else {
                            g_playersExpanded[i] = !g_playersExpanded[i];
                        }
                    }
                } else {
                    g_playersExpanded[i] = true;
                }
                SetWindowPos(window, HWND_TOPMOST, 0, 0, desiredOverlayWidth(), desiredOverlayHeight(), SWP_NOMOVE | SWP_NOACTIVATE);
                InvalidateRect(window, nullptr, TRUE);
                return 0;
            }
            y += height;
        }
        if (g_notificationVisible && clickY >= y && clickY < y + 56 && clickX >= client.right - 48) {
            g_notificationVisible = false;
            SetWindowPos(window, HWND_TOPMOST, 0, 0, desiredOverlayWidth(), desiredOverlayHeight(), SWP_NOMOVE | SWP_NOACTIVATE);
            InvalidateRect(window, nullptr, TRUE);
            return 0;
        }
    }
    if (message == WM_HOTKEY) { if (wParam == 2) g_refreshRequested = true; return 0; }
    if (message == WM_UPDATE_RESULT) {
        UpdateResult* result = reinterpret_cast<UpdateResult*>(lParam);
        if (result) {
            g_updateAvailable = result->updateAvailable;
            g_updateReleaseUrl = result->releaseUrl;
            if (result->updateAvailable && !g_updateNotificationShown) {
                bool korean = true;
                { std::lock_guard<std::mutex> lock(g_dataMutex); korean = g_settings.korean; }
                const std::wstring version = result->version.empty() ? L"" : L" (" + result->version + L")";
                const std::wstring text = (korean ? L"새로운 업데이트가 있습니다." : L"A new update is available.") + version;
                g_updateNotificationShown = true;
                PostMessageW(window, WM_TRACKED_JOIN, 0, reinterpret_cast<LPARAM>(new std::wstring(text)));
            }
            InvalidateRect(window, nullptr, TRUE);
            delete result;
        }
        return 0;
    }
    if (message == WM_TRACKED_JOIN) {
        std::wstring* notice = reinterpret_cast<std::wstring*>(lParam);
        g_notificationText = notice ? *notice : L"추적 사용자가 접속했습니다.";
        g_notificationVisible = true;
        int sound = 0;
        { std::lock_guard<std::mutex> lock(g_dataMutex); sound = g_settings.soundStyle; }
        if (sound == 0) MessageBeep(MB_ICONASTERISK);
        else if (sound == 1) MessageBeep(MB_ICONEXCLAMATION);
        else if (sound == 2) MessageBeep(MB_ICONQUESTION);
        else if (sound == 3) MessageBeep(MB_ICONHAND);
        SetWindowPos(window, HWND_TOPMOST, 0, 0, desiredOverlayWidth(), desiredOverlayHeight(), SWP_NOMOVE | SWP_NOACTIVATE);
        InvalidateRect(window, nullptr, TRUE);
        delete notice;
        return 0;
    }
    if (message == WM_TIMER && wParam == kStateClockTimerId) {
        // Status durations use the local system clock and repaint independently
        // from server polling. This does not request or perform network I/O.
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    }
    if (message == WM_STATUS_UPDATED) { InvalidateRect(window, nullptr, TRUE); return 0; }
    if (message == WM_PAINT) {
        PAINTSTRUCT ps{}; HDC paintDc = BeginPaint(window, &ps);
        RECT client{}; GetClientRect(window, &client);
        HDC memoryDc = CreateCompatibleDC(paintDc);
        HBITMAP frameBitmap = CreateCompatibleBitmap(paintDc, std::max(1L, client.right - client.left), std::max(1L, client.bottom - client.top));
        const bool buffered = memoryDc != nullptr && frameBitmap != nullptr;
        HGDIOBJ previousBitmap = buffered ? SelectObject(memoryDc, frameBitmap) : nullptr;
        HDC dc = buffered ? memoryDc : paintDc;
        Settings settings; std::vector<Status> statuses; std::vector<std::map<std::string, PlayerSession>> sessions;
        { std::lock_guard<std::mutex> lock(g_dataMutex); settings = g_settings; statuses = g_statuses; sessions = g_playerSessions; }
        const bool lightTheme = settings.theme == 1;
        const COLORREF backgroundColor = lightTheme ? RGB(240, 243, 248) : RGB(20, 24, 34);
        const COLORREF cardColor = lightTheme ? RGB(255, 255, 255) : RGB(28, 34, 47);
        const COLORREF primaryText = lightTheme ? RGB(35, 42, 55) : RGB(225, 230, 242);
        const COLORREF buttonColor = lightTheme ? RGB(210, 222, 240) : RGB(48, 60, 83);
        HBRUSH background = CreateSolidBrush(backgroundColor); FillRect(dc, &client, background); DeleteObject(background);
        drawText(dc, g_compactMode ? (settings.korean ? L"서버 추적기" : L"SERVER TRACKER") : (settings.korean ? L"마인크래프트 서버 추적기" : L"MINECRAFT SERVER TRACKER"), 18, 11, client.right - (g_updateAvailable ? 222 : 190), 22, 16, primaryText, true);
        if (g_updateAvailable) {
            HBRUSH updateBrush = CreateSolidBrush(lightTheme ? RGB(168, 215, 185) : RGB(42, 112, 77));
            RECT updateButton{client.right - 196, 7, client.right - 168, 35};
            FillRect(dc, &updateButton, updateBrush);
            DeleteObject(updateBrush);
            // Download icon: a downward arrow over a short tray. Drawing it
            // with GDI avoids font/encoding differences between languages.
            HPEN updatePen = CreatePen(PS_SOLID, 2, primaryText);
            HPEN previousPen = static_cast<HPEN>(SelectObject(dc, updatePen));
            const int centerX = client.right - 182;
            MoveToEx(dc, centerX, 13, nullptr); LineTo(dc, centerX, 25);
            MoveToEx(dc, centerX - 5, 20, nullptr); LineTo(dc, centerX, 25); LineTo(dc, centerX + 5, 20);
            MoveToEx(dc, centerX - 7, 29, nullptr); LineTo(dc, centerX + 7, 29);
            SelectObject(dc, previousPen);
            DeleteObject(updatePen);
        }
        HBRUSH buttonBrush = CreateSolidBrush(buttonColor); RECT button{client.right - 160, 7, client.right - 76, 35}; FillRect(dc, &button, buttonBrush);
        drawText(dc, settings.korean ? L"설정" : L"Settings", client.right - 150, 13, 68, 18, 13, primaryText, true);
        RECT compactButton{client.right - 70, 7, client.right - 42, 35}; FillRect(dc, &compactButton, buttonBrush); DeleteObject(buttonBrush);
        drawText(dc, g_compactMode ? L"+" : L"-", client.right - 62, 10, 16, 20, 17, primaryText, true);
        HBRUSH closeBrush = CreateSolidBrush(RGB(125, 55, 65)); RECT closeButton{client.right - 36, 7, client.right - 8, 35}; FillRect(dc, &closeButton, closeBrush); DeleteObject(closeBrush);
        drawText(dc, L"X", client.right - 28, 12, 16, 18, 15, RGB(255, 240, 242), true);
        int y = kHeaderHeight;
        for (size_t i = 0; i < settings.servers.size(); ++i) {
            const Server& server = settings.servers[i];
            const Status status = i < statuses.size() ? statuses[i] : Status{};
            const int height = cardHeight(i, status.samplePlayers.size());
            const COLORREF accent = status.estimatedOnline ? RGB(242, 158, 62) : (status.online ? RGB(65, 220, 135) : RGB(245, 90, 100));
            const wchar_t* stateLabel = status.estimatedOnline
                ? (settings.korean ? L"온라인(추정)" : L"ONLINE (EST.)")
                : (status.online ? (settings.korean ? L"온라인" : L"ONLINE") : (settings.korean ? L"오프라인" : L"OFFLINE"));
            HBRUSH card = CreateSolidBrush(cardColor); RECT cardArea{10, y + 3, client.right - 10, y + height - 5}; FillRect(dc, &cardArea, card); DeleteObject(card);
            HBRUSH marker = CreateSolidBrush(accent); RECT markerArea{10, y + 3, 15, y + height - 5}; FillRect(dc, &markerArea, marker); DeleteObject(marker);
            if (g_compactMode) {
                drawText(dc, toWide(server.name), 24, y + 11, client.right - 225, 20, 14, primaryText, true);
                drawText(dc, stateLabel, client.right - 190, y + 11, 102, 20, status.estimatedOnline ? 10 : 12, accent, true);
                drawText(dc, toWide(std::to_string(status.players) + "/" + std::to_string(status.maximum)), client.right - 82, y + 11, 62, 20, 13, primaryText, true);
                y += height;
                continue;
            }
            drawPng(dc, status.faviconPng, 25, y + 16, 52, 52);
            drawText(dc, toWide(server.name), 88, y + 13, client.right - 215, 22, 17, primaryText, true);
            drawText(dc, stateLabel, client.right - 120, y + 15, 94, 20, status.estimatedOnline ? 11 : 13, accent, true);
            drawText(dc, toWide(server.host + ":" + std::to_string(server.port)), 88, y + 38, client.right - 115, 18, 12, RGB(155, 170, 190));
            if (status.online) {
                drawText(dc, toWide(status.motd), 88, y + 58, client.right - 115, 20, 13, RGB(220, 225, 235));
                const std::wstring onlineDuration = status.stateSince > 0 ? durationText(status.stateSince) : L"0h 0m 0s";
                const std::wstring onlinePrefix = status.stateObservedAtStartup
                    ? (settings.korean ? L"온라인 확인 시간: " : L"Online observed: ")
                    : (settings.korean ? L"온라인 시간: " : L"Online for: ");
                drawText(dc, toWide(std::to_string(status.players) + "/" + std::to_string(status.maximum) + (settings.korean ? "명 | " : " players | ") + std::to_string(status.pingMs) + " ms") + L" | " + onlinePrefix + onlineDuration, 88, y + 82, client.right - 116, 18, 11, status.estimatedOnline ? RGB(242, 158, 62) : RGB(175, 210, 195));
                const std::string unknown = settings.korean ? "알 수 없음" : "Unknown";
                const std::string loading = settings.korean ? "불러오는 중..." : "Loading...";
                const std::string version = status.serverVersion.empty() ? unknown : status.serverVersion;
                const std::string loader = status.loaderLoading ? loading : (status.loader.empty() || status.loader == "Unknown" ? unknown : status.loader);
                std::string technical = (settings.korean ? "버전: " : "Version: ") + version + " | " + (settings.korean ? "구동기: " : "Loader: ") + loader;
                if (status.modsLoading) technical += settings.korean ? " | 모드: 불러오는 중..." : " | Mods: loading...";
                else if (status.installedMods.empty()) technical += settings.korean ? " | 모드: 알 수 없음" : " | Mods: unknown";
                else technical += settings.korean ? " | 모드: " + std::to_string(status.installedMods.size()) + "개 (클릭)" : " | Mods: " + std::to_string(status.installedMods.size()) + " (click)";
                drawText(dc, toWide(technical), 28, y + 104, client.right - 56, 17, 11, RGB(165, 180, 204));
                if (g_playersExpanded[i]) {
                    if (status.samplePlayers.empty()) drawText(dc, settings.korean ? L"서버에서 플레이어 목록을 제공하지 않습니다." : L"Player list not provided by this server", 28, y + 108, client.right - 56, 24, 13, RGB(220, 225, 235));
                    for (size_t n = 0; n < std::min<size_t>(status.samplePlayers.size(), 8); ++n) {
                        const int rowY = y + 122 + static_cast<int>(n) * 38;
                        const Status::PlayerSkin& player = status.samplePlayers[n];
                        drawPng(dc, player.facePng, 32, rowY, 28, 28);
                        drawText(dc, toWide(player.name), 72, rowY + 5, 170, 20, 14, RGB(225, 230, 240));
                    }
                    int offlineCount = 0;
                    if (i < sessions.size()) for (const auto& item : sessions[i]) if (!item.second.online) ++offlineCount;
                    const int leftY = y + 122 + static_cast<int>(std::min<size_t>(status.samplePlayers.size(), 8)) * 38;
                    drawText(dc, toWide((settings.korean ? "최근 접속 종료 (" : "Recently left (") + std::to_string(offlineCount) + ")"), 32, leftY, 240, 22, 13, RGB(165, 175, 195), true);
                    int shownOffline = 0;
                    if (i < g_leftPlayersExpanded.size() && g_leftPlayersExpanded[i]) {
                        int row = 0;
                        for (const auto& item : sessions[i]) {
                            if (item.second.online || row >= 8) continue;
                            const int rowY = leftY + 28 + row * 34;
                            drawPng(dc, item.second.player.facePng, 32, rowY, 24, 24);
                            drawText(dc, toWide(item.second.player.name), 68, rowY + 3, 135, 20, 13, RGB(150, 160, 180));
                            drawText(dc, item.second.lastSeenAt > 0 ? timeText(item.second.lastSeenAt) : (settings.korean ? L"알 수 없음" : L"Unknown"), 205, rowY + 3, client.right - 225, 20, 11, RGB(130, 145, 168));
                            ++row;
                        }
                        shownOffline = row;
                    }
                    const std::vector<HistoricalPlayer> history = historicalPlayers(i);
                    const int historyY = leftY + 28 + shownOffline * 34;
                    drawText(dc, toWide((settings.korean ? "과거 접속 기록 (" : "Permanent history (") + std::to_string(history.size()) + (settings.korean ? ") - 클릭" : ") - click")), 32, historyY, 300, 22, 13, RGB(145, 180, 215), true);
                }
            } else {
                drawText(dc, toWide(status.detail), 88, y + 60, client.right - 115, 22, 14, RGB(235, 180, 185));
                const std::wstring offlineDuration = status.stateSince > 0 ? durationText(status.stateSince) : L"0h 0m 0s";
                const std::wstring offlineText = status.stateObservedAtStartup
                    ? (settings.korean ? L"앱 실행 이전부터 오프라인 · 확인 시간: " : L"Offline before app start · observed: ") + offlineDuration
                    : (settings.korean ? L"오프라인 시간: " : L"Offline for: ") + offlineDuration;
                drawText(dc, offlineText, 88, y + 86, client.right - 115, 20, 11, RGB(215, 145, 105));
            }
            y += height;
        }
        if (g_notificationVisible) {
            HBRUSH notice = CreateSolidBrush(RGB(47, 72, 104));
            RECT panel{10, y + 4, client.right - 10, y + 52};
            FillRect(dc, &panel, notice);
            DeleteObject(notice);
            drawText(dc, settings.korean ? L"알림" : L"Notification", 24, y + 12, 55, 18, 13, RGB(165, 205, 255), true);
            drawText(dc, g_notificationText, 82, y + 12, client.right - 145, 22, 14, RGB(245, 248, 255));
            drawText(dc, L"X", client.right - 34, y + 12, 18, 20, 15, RGB(255, 235, 240), true);
        }
        if (buffered) {
            BitBlt(paintDc, 0, 0, client.right - client.left, client.bottom - client.top, memoryDc, 0, 0, SRCCOPY);
            SelectObject(memoryDc, previousBitmap);
        }
        if (frameBitmap) DeleteObject(frameBitmap);
        if (memoryDc) DeleteDC(memoryDc);
        EndPaint(window, &ps);
        return 0;
    }
    if (message == WM_DESTROY) { KillTimer(window, kStateClockTimerId); g_running = false; PostQuitMessage(0); return 0; }
    return DefWindowProcW(window, message, wParam, lParam);
}

} // namespace

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    g_settings = loadSettings();
    g_statuses.assign(g_settings.servers.size(), Status{});
    g_playersExpanded.assign(g_settings.servers.size(), false);
    g_leftPlayersExpanded.assign(g_settings.servers.size(), false);
    g_playerHistory = loadPlayerHistory();
    g_receivedInitialSample.assign(g_settings.servers.size(), false);
    g_forgeProbeCompleted.assign(g_settings.servers.size(), false);
    g_consecutiveInvalidResponses.assign(g_settings.servers.size(), 0);
    g_playerSessions.assign(g_settings.servers.size(), {});
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 1;
    registerToastApplication();
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_TAB_CLASSES};
    InitCommonControlsEx(&controls);
    Gdiplus::GdiplusStartupInput gdiplusInput;
    if (Gdiplus::GdiplusStartup(&g_gdiplusToken, &gdiplusInput, nullptr) != Gdiplus::Ok) { WSACleanup(); return 1; }

    WNDCLASSW windowClass{};
    windowClass.hInstance = instance;
    windowClass.lpszClassName = L"MinecraftServerOverlay";
    windowClass.lpfnWndProc = overlayProc;
    windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP_ICON));
    RegisterClassW(&windowClass);

    const int height = desiredOverlayHeight();
    const DWORD overlayExtendedStyle = WS_EX_TOPMOST | WS_EX_LAYERED | (g_settings.showTaskbarIcon ? WS_EX_APPWINDOW : WS_EX_TOOLWINDOW);
    g_overlay = CreateWindowExW(overlayExtendedStyle, windowClass.lpszClassName, L"Minecraft Server Overlay", WS_POPUP | WS_THICKFRAME | WS_VISIBLE, g_settings.x, g_settings.y, kOverlayWidth, height, nullptr, nullptr, instance, nullptr);
    SetTimer(g_overlay, kStateClockTimerId, 1000, nullptr);
    SendMessageW(g_overlay, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(windowClass.hIcon));
    SendMessageW(g_overlay, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(windowClass.hIcon));
    SetLayeredWindowAttributes(g_overlay, 0, static_cast<BYTE>(g_settings.opacity), LWA_ALPHA);
    RegisterHotKey(g_overlay, 2, 0, VK_F5);
    startGitHubUpdateCheck();

    std::thread worker([] {
        while (g_running) {
            if (g_refreshRequested.exchange(false)) {
                Settings snapshot;
                { std::lock_guard<std::mutex> lock(g_dataMutex); snapshot = g_settings; }
                std::vector<Status> found(snapshot.servers.size());
                std::vector<std::thread> jobs;
                for (size_t i = 0; i < snapshot.servers.size(); ++i) jobs.emplace_back([&found, &snapshot, i] {
                    Status result = queryServer(snapshot.servers[i]);
                    // A status-ping timeout can be momentary even while the server
                    // process is still accepting TCP connections. In that case,
                    // preserve the last complete online card instead of flashing
                    // an offline state and clearing the player/session display.
                    if (!result.online && !result.endpointReachable) result.endpointReachable = isServerPortReachable(snapshot.servers[i]);
                    if (!result.online && result.endpointReachable) {
                        std::lock_guard<std::mutex> lock(g_dataMutex);
                        if (i < g_statuses.size() && i < g_settings.servers.size()
                            && g_settings.servers[i].host == snapshot.servers[i].host
                            && g_settings.servers[i].port == snapshot.servers[i].port
                            && g_statuses[i].online) {
                            result = g_statuses[i];
                            result.estimatedOnline = true;
                        }
                    }
                    found[i] = result;
                    if (IsWindow(g_overlay)) PostMessageW(g_overlay, WM_SERVER_BASIC_RESULT, 0, reinterpret_cast<LPARAM>(new BasicServerResult{i, snapshot.servers[i], std::move(result)}));

                    bool shouldProbe = false;
                    { std::lock_guard<std::mutex> lock(g_dataMutex); shouldProbe = found[i].online && (i >= g_forgeProbeCompleted.size() || !g_forgeProbeCompleted[i]); }
                    if (shouldProbe) {
                        Status resolved = queryServer(snapshot.servers[i], 2);
                        if (resolved.loader != "Forge / FML2" && resolved.installedMods.empty()) resolved = queryServer(snapshot.servers[i], 1);
                        const bool detected = resolved.online && (resolved.loader == "Forge / FML" || resolved.loader == "Forge / FML2" || !resolved.installedMods.empty());
                        if (IsWindow(g_overlay)) PostMessageW(g_overlay, WM_SERVER_LOADER_RESULT, 0, reinterpret_cast<LPARAM>(new ServerDetailResult{i, snapshot.servers[i], resolved.loader, {}, detected}));
                        for (int elapsed = 0; g_running && elapsed < 125; elapsed += 25) std::this_thread::sleep_for(std::chrono::milliseconds(25));
                        if (IsWindow(g_overlay)) PostMessageW(g_overlay, WM_SERVER_MODS_RESULT, 0, reinterpret_cast<LPARAM>(new ServerDetailResult{i, snapshot.servers[i], resolved.loader, resolved.installedMods, detected}));
                    }

                    // Player images belong to this server's pipeline as well;
                    // they no longer wait for every other server to finish.
                    for (Status::PlayerSkin& listed : found[i].samplePlayers) {
                        Status::PlayerSkin skin = loadPlayerSkin(listed.name);
                        listed = skin;
                        if (IsWindow(g_overlay)) PostMessageW(g_overlay, WM_SERVER_SKIN_RESULT, 0, reinterpret_cast<LPARAM>(new ServerSkinResult{i, snapshot.servers[i], std::move(skin)}));
                    }
                });
                for (std::thread& job : jobs) job.join();
                { std::lock_guard<std::mutex> lock(g_dataMutex);
                    bool sameServers = g_settings.servers.size() == snapshot.servers.size();
                    for (size_t i = 0; sameServers && i < snapshot.servers.size(); ++i) sameServers = g_settings.servers[i].host == snapshot.servers[i].host && g_settings.servers[i].port == snapshot.servers[i].port;
                    if (sameServers) updatePlayerSessions(found);
                }

            }
            for (int elapsed = 0; g_running && elapsed < g_settings.refreshMs; elapsed += 100) std::this_thread::sleep_for(std::chrono::milliseconds(100));
            g_refreshRequested = true;
        }
    });

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) { TranslateMessage(&message); DispatchMessageW(&message); }
    g_running = false;
    worker.join();
    delete g_creditsBackground;
    g_creditsBackground = nullptr;
    if (g_creditsBackgroundStream) { g_creditsBackgroundStream->Release(); g_creditsBackgroundStream = nullptr; }
    Gdiplus::GdiplusShutdown(g_gdiplusToken);
    WSACleanup();
    return 0;
}

// MinGW's default Windows startup object looks for WinMain, while the MSVC
// release build uses wWinMain directly to retain the standard Windows entry point.
#if defined(__MINGW32__)
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR, int showCommand) {
    return wWinMain(instance, previous, GetCommandLineW(), showCommand);
}
#endif
