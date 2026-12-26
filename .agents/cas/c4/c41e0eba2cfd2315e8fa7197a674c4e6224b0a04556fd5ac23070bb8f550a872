#pragma once
#include <windows.h>
#include <string>
#include <unordered_set>

class ExcludeManager {
public:
    static ExcludeManager& GetInstance();
    static std::wstring NormalizeExeName(const std::wstring& exeName);
    bool IsExcluded(const std::wstring& exeName);
    bool Add(const std::wstring& exeName);
    void Remove(const std::wstring& exeName);
    bool EnsureRemoteDesktopDefaults();
    std::unordered_set<std::wstring>& GetList() { return m_excluded; }
    bool SaveToFile();
    bool SaveToPath(const std::wstring& path) const;
    void LoadFromPath(const std::wstring& path);

private:
    ExcludeManager();
    void LoadFromFile();
    std::unordered_set<std::wstring> m_excluded;
    std::wstring m_filePath;
};