#include "MacroManager.h"
#include "InputInjector.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <windows.h>

// --- HÀM CÔNG CỤ XỬ LÝ UNICODE/UTF-8 ---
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
// ----------------------------------------

MacroManager& MacroManager::GetInstance() {
    static MacroManager instance;
    return instance;
}

MacroManager::MacroManager() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(NULL, path, MAX_PATH);
    std::wstring exePath(path);
    size_t pos = exePath.find_last_of(L"\\/");
    m_filePath = (pos == std::wstring::npos) ? L"chanh_macros.txt" : (exePath.substr(0, pos) + L"\\chanh_macros.txt");

    LoadFromFile();
}

void MacroManager::LoadFromPath(const std::wstring& path) {
    m_macros.clear();
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return;

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        std::wstring wline = Utf8ToW(line);
        size_t delim = wline.find(L'\t');
        if (delim == std::wstring::npos && wline.size() >= 3) {
            // Legacy '=' format fallback:
            // Skip index 0 so triggers starting with '=' (e.g. "=))=😁") stay intact,
            // and consume consecutive '=' so triggers ending with '=' (e.g. "!==≠") stay intact.
            delim = wline.find(L'=', 1);
            if (delim != std::wstring::npos) {
                while (delim + 1 < wline.size() && wline[delim + 1] == L'=') {
                    ++delim;
                }
            }
        }

        if (delim != std::wstring::npos) {
            std::wstring trigger = wline.substr(0, delim);
            std::wstring result = wline.substr(delim + 1);
            if (!trigger.empty() && !result.empty()) {
                m_macros[trigger] = result;
            }
        }
    }
}

void MacroManager::LoadFromFile() {
    LoadFromPath(m_filePath);
}

bool MacroManager::SaveToPath(const std::wstring& path) const {
    std::ostringstream oss;
    for (const auto& pair : m_macros) {
        if (pair.first.empty() || pair.second.empty()) continue;
        oss << WToUtf8(pair.first) << "\t" << WToUtf8(pair.second) << "\r\n";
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

bool MacroManager::SaveToFile() {
    return SaveToPath(m_filePath);
}

void MacroManager::ResetBuffer() {
    m_recentChars.clear();
    m_recentDeltas.clear();
}

size_t MacroManager::MaxTriggerLength() const {
    size_t maxLen = 0;
    for (const auto& pair : m_macros) {
        if (pair.first.size() > maxLen) {
            maxLen = pair.first.size();
        }
    }
    return maxLen;
}

void MacroManager::SetLastCharScreenDelta(int delta) {
    if (!m_recentDeltas.empty()) {
        m_recentDeltas.back() = delta;
    }
}

bool MacroManager::MatchChar(wchar_t ch, std::wstring& outText, int& outBsCount) {
    if (ch == 0 || m_macros.empty()) return false;

    const size_t maxLen = MaxTriggerLength();
    if (maxLen == 0) return false;

    m_recentChars.push_back(ch);
    m_recentDeltas.push_back(1);
    if (m_recentChars.length() > maxLen) {
        const size_t excess = m_recentChars.length() - maxLen;
        m_recentChars.erase(0, excess);
        m_recentDeltas.erase(m_recentDeltas.begin(),
                             m_recentDeltas.begin() + static_cast<std::ptrdiff_t>(excess));
    }

    for (size_t len = m_recentChars.length(); len > 0; --len) {
        const size_t start = m_recentChars.length() - len;
        std::wstring trigger = m_recentChars.substr(start);
        auto it = m_macros.find(trigger);
        if (it != m_macros.end()) {
            int bsCount = 0;
            for (size_t i = start; i + 1 < m_recentDeltas.size(); ++i) {
                bsCount += m_recentDeltas[i];
            }
            const int maxBs = static_cast<int>(len) - 1;
            if (bsCount < 0) bsCount = 0;
            if (bsCount > maxBs) bsCount = maxBs;

            outBsCount = bsCount;
            outText = it->second;
            ResetBuffer();
            return true;
        }
    }
    return false;
}

bool MacroManager::ProcessChar(wchar_t ch) {
    std::wstring replacement;
    int bsCount = 0;
    if (!MatchChar(ch, replacement, bsCount)) return false;

    ChanhIME::InputInjector::ReplaceText(bsCount, replacement.c_str(), static_cast<int>(replacement.length()));
    return true;
}