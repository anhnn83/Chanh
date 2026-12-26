#pragma once
#include <windows.h>
#include <string>
#include <unordered_map>
#include <vector>

class MacroManager {
public:
    static MacroManager& GetInstance();

    bool ProcessChar(wchar_t ch);
    bool MatchChar(wchar_t ch, std::wstring& outText, int& outBsCount);
    void SetLastCharScreenDelta(int delta);
    void ResetBuffer();
    size_t MaxTriggerLength() const;

    // Nạp và lưu danh sách Macro từ file txt
    void LoadFromFile();
    bool SaveToFile();
    void LoadFromPath(const std::wstring& path);
    bool SaveToPath(const std::wstring& path) const;

    // Dùng cho giao diện UI sau này
    std::unordered_map<std::wstring, std::wstring>& GetMacros() { return m_macros; }

private:
    MacroManager();
    std::unordered_map<std::wstring, std::wstring> m_macros;
    std::wstring m_recentChars;
    std::vector<int> m_recentDeltas;
    std::wstring m_filePath;
};