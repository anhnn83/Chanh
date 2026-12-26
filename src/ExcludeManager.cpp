#include "ExcludeManager.h"
#include <cwctype>
#include <fstream>
#include <sstream>
#include <windows.h>

static std::wstring Utf8ToW(const std::string& str) {
    if (str.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
    std::wstring wstr(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstr[0], size);
    return wstr;
}
static std::string WToUtf8(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
    std::string str(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &str[0], size, NULL, NULL);
    return str;
}

static void TrimWhitespace(std::wstring& s) {
    size_t start = 0;
    while (start < s.size() && std::iswspace(s[start])) ++start;
    size_t end = s.size();
    while (end > start && std::iswspace(s[end - 1])) --end;
    s = s.substr(start, end - start);
}

std::wstring ExcludeManager::NormalizeExeName(const std::wstring& exeName) {
    std::wstring s = exeName;
    TrimWhitespace(s);
    while (s.size() >= 2 &&
           ((s.front() == L'"' && s.back() == L'"') ||
            (s.front() == L'\'' && s.back() == L'\''))) {
        s = s.substr(1, s.size() - 2);
        TrimWhitespace(s);
    }
    size_t pos = s.find_last_of(L"\\/");
    if (pos != std::wstring::npos) {
        s = s.substr(pos + 1);
        TrimWhitespace(s);
    }
    for (auto& c : s) {
        c = static_cast<wchar_t>(towlower(c));
    }
    return s;
}

ExcludeManager& ExcludeManager::GetInstance() {
    static ExcludeManager instance;
    return instance;
}

ExcludeManager::ExcludeManager() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(NULL, path, MAX_PATH);
    std::wstring exePath(path);
    size_t pos = exePath.find_last_of(L"\\/");
    m_filePath = (pos == std::wstring::npos) ? L"chanh_exclude.txt" : (exePath.substr(0, pos) + L"\\chanh_exclude.txt");
    LoadFromFile();

    if (m_excluded.empty()) {
        m_excluded.insert(L"csgo.exe");
        m_excluded.insert(L"league of legends.exe");
        m_excluded.insert(L"dota2.exe");
        m_excluded.insert(L"valorant-win64-shipping.exe");
        m_excluded.insert(L"mstsc.exe");
        m_excluded.insert(L"msrdc.exe");
        m_excluded.insert(L"anydesk.exe");
        m_excluded.insert(L"teamviewer.exe");
        m_excluded.insert(L"parsecd.exe");
        SaveToFile();
    }
}

bool ExcludeManager::EnsureRemoteDesktopDefaults() {
    static const wchar_t* kRdpDefaults[] = {
        L"mstsc.exe",
        L"msrdc.exe",
        L"anydesk.exe",
        L"teamviewer.exe",
        L"parsecd.exe"
    };
    bool added = false;
    for (const wchar_t* app : kRdpDefaults) {
        if (m_excluded.insert(app).second) {
            added = true;
        }
    }
    if (added) {
        SaveToFile();
    }
    return added;
}

void ExcludeManager::LoadFromPath(const std::wstring& path) {
    m_excluded.clear();
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return;
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::wstring norm = NormalizeExeName(Utf8ToW(line));
        if (!norm.empty()) {
            m_excluded.insert(norm);
        }
    }
}

void ExcludeManager::LoadFromFile() {
    LoadFromPath(m_filePath);
}

bool ExcludeManager::SaveToPath(const std::wstring& path) const {
    std::ostringstream oss;
    for (const auto& app : m_excluded) {
        oss << WToUtf8(app) << "\r\n";
    }
    const std::string content = oss.str();
    const std::wstring tmpPath = path + L".tmp";
    {
        std::ofstream file(tmpPath, std::ios::out | std::ios::trunc | std::ios::binary);
        if (!file.is_open()) return false;
        if (!content.empty()) {
            file.write(content.data(), static_cast<std::streamsize>(content.size()));
        }
        file.flush();
        if (!file.good()) {
            file.close();
            DeleteFileW(tmpPath.c_str());
            return false;
        }
    }
    if (!MoveFileExW(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmpPath.c_str());
        return false;
    }
    return true;
}

bool ExcludeManager::SaveToFile() {
    return SaveToPath(m_filePath);
}

bool ExcludeManager::IsExcluded(const std::wstring& exeName) {
    std::wstring norm = NormalizeExeName(exeName);
    if (norm.empty()) return false;
    return m_excluded.find(norm) != m_excluded.end();
}

bool ExcludeManager::Add(const std::wstring& exeName) {
    std::wstring norm = NormalizeExeName(exeName);
    if (norm.empty()) return false;
    bool inserted = m_excluded.insert(norm).second;
    if (inserted) {
        SaveToFile();
    }
    return inserted;
}

void ExcludeManager::Remove(const std::wstring& exeName) {
    std::wstring norm = NormalizeExeName(exeName);
    if (norm.empty()) return;
    if (m_excluded.erase(norm) > 0) {
        SaveToFile();
    }
}