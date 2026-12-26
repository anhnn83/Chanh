#undef WIN32_LEAN_AND_MEAN // UIAutomation requires OLE/RPC types excluded by WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <uiautomation.h>
#include "PasswordGuard.h"
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

namespace Chanh {

namespace {

enum FocusState : unsigned long long {
    FOCUS_PLAIN         = 0,
    FOCUS_PASSWORD      = 1,
    FOCUS_UNKNOWN       = 2,
    FOCUS_ASSUMED_PLAIN = 3,
    FOCUS_STATE_MASK    = 3
};

struct FocusKey {
    HWND hwnd = nullptr;
    LONG object = 0;
    LONG child = 0;
    bool operator==(const FocusKey& o) const {
        return hwnd == o.hwnd && object == o.object && child == o.child;
    }
};

std::atomic<bool>               g_enabled{true};
std::atomic<bool>               g_stop{false};
std::atomic<unsigned long long> g_focus{FOCUS_ASSUMED_PLAIN};
HANDLE                          g_wake = nullptr;
HWINEVENTHOOK                   g_focusHook = nullptr;
std::thread                     g_worker;

FocusKey                        g_lastFocus = {}; // Main thread only
std::mutex                      g_focusMutex;
FocusKey                        g_eventKey = {};
std::vector<FocusKey>           g_ambiguous;

bool OwnWindowInFront(HWND w) {
    if (!w) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

bool IsAmbiguous(const FocusKey& k) {
    std::lock_guard<std::mutex> lock(g_focusMutex);
    for (const auto& item : g_ambiguous) {
        if (item == k) return true;
    }
    return false;
}

void PublishFocus(unsigned long long seen, FocusState state) {
    g_focus.compare_exchange_strong(
        seen,
        (seen & ~FOCUS_STATE_MASK) | static_cast<unsigned long long>(state)
    );
}

IUIAutomation* CreateUia() {
    IUIAutomation2* uia2 = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&uia2))) && uia2) {
        uia2->put_ConnectionTimeout(1000);
        uia2->put_TransactionTimeout(2000);
        return uia2;
    }
    IUIAutomation* uia = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&uia))) && uia) {
        return uia;
    }
    return nullptr;
}

bool WaitPumping(HANDLE ev, DWORD ms) {
    ULONGLONG end = GetTickCount64() + ms;
    for (;;) {
        if (g_stop.load(std::memory_order_acquire)) return true;
        ULONGLONG now = GetTickCount64();
        DWORD left = (end > now) ? static_cast<DWORD>(end - now) : 0;
        DWORD r = MsgWaitForMultipleObjects(ev ? 1 : 0, ev ? &ev : nullptr, FALSE, left, QS_ALLINPUT);
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            DispatchMessageW(&msg);
        }
        if (ev && r == WAIT_OBJECT_0) return true;
        if (r != (ev ? WAIT_OBJECT_0 + 1 : WAIT_OBJECT_0) || GetTickCount64() >= end) return false;
    }
}

std::vector<int> GetRuntimeId(IUIAutomationElement* el) {
    std::vector<int> id;
    SAFEARRAY* sa = nullptr;
    if (FAILED(el->GetRuntimeId(&sa)) || !sa) return id;
    LONG lo = 0, hi = -1;
    int* data = nullptr;
    if (SUCCEEDED(SafeArrayGetLBound(sa, 1, &lo)) &&
        SUCCEEDED(SafeArrayGetUBound(sa, 1, &hi)) &&
        hi >= lo &&
        SUCCEEDED(SafeArrayAccessData(sa, reinterpret_cast<void**>(&data)))) {
        id.assign(data, data + (hi - lo + 1));
        SafeArrayUnaccessData(sa);
    }
    SafeArrayDestroy(sa);
    return id;
}

void RunWorker() {
    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IUIAutomation* uia = nullptr;
    FocusKey plainKey = {};
    std::vector<int> plainId;

    while (!g_stop.load(std::memory_order_acquire)) {
        WaitPumping(g_wake, 1000);
        if (g_stop.load(std::memory_order_acquire)) break;
        if (!g_enabled.load(std::memory_order_relaxed)) continue;

        unsigned long long seen = g_focus.load();
        if (!uia && !(uia = CreateUia())) {
            PublishFocus(seen, FOCUS_ASSUMED_PLAIN);
            continue;
        }
        if (OwnWindowInFront(GetForegroundWindow())) {
            PublishFocus(seen, FOCUS_ASSUMED_PLAIN);
            continue;
        }

        IUIAutomationElement* el = nullptr;
        if (FAILED(uia->GetFocusedElement(&el)) || !el) {
            PublishFocus(seen, FOCUS_ASSUMED_PLAIN);
            continue;
        }

        FocusKey key;
        {
            std::lock_guard<std::mutex> lock(g_focusMutex);
            key = g_eventKey;
        }

        VARIANT vPw;
        VariantInit(&vPw);
        BOOL isPw = FALSE;
        if (SUCCEEDED(el->GetCurrentPropertyValue(UIA_IsPasswordPropertyId, &vPw))) {
            if (vPw.vt == VT_BOOL) {
                isPw = (vPw.boolVal != VARIANT_FALSE) ? TRUE : FALSE;
            }
            VariantClear(&vPw);
        }
        std::vector<int> id = GetRuntimeId(el);
        el->Release();

        if (((g_focus.load() ^ seen) & ~FOCUS_STATE_MASK) == 0 && !id.empty()) {
            if (key == plainKey && !plainId.empty() && id != plainId) {
                std::lock_guard<std::mutex> lock(g_focusMutex);
                if (g_ambiguous.size() >= 64) g_ambiguous.clear();
                bool listed = false;
                for (const auto& a : g_ambiguous) {
                    if (a == key) { listed = true; break; }
                }
                if (!listed) g_ambiguous.push_back(key);
            }
            if (!isPw) {
                plainKey = key;
                plainId = std::move(id);
            }
        }
        PublishFocus(seen, isPw ? FOCUS_PASSWORD : FOCUS_PLAIN);
    }

    if (uia) uia->Release();
    if (SUCCEEDED(hrCom)) CoUninitialize();
}

void CALLBACK FocusEventProc(HWINEVENTHOOK, DWORD, HWND hwnd, LONG idObject, LONG idChild, DWORD, DWORD) {
    PasswordGuard::PollFocus(hwnd, idObject, idChild);
}

} // namespace

void PasswordGuard::Start() {
    if (g_wake) return;
    g_stop.store(false, std::memory_order_release);
    g_focus.store(FOCUS_ASSUMED_PLAIN, std::memory_order_release);
    g_wake = CreateEventW(nullptr, FALSE, TRUE, nullptr);
    g_focusHook = SetWinEventHook(
        EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS,
        nullptr, FocusEventProc, 0, 0,
        WINEVENT_OUTOFCONTEXT
    );
    g_worker = std::thread(RunWorker);
}

void PasswordGuard::Stop() {
    if (g_focusHook) {
        UnhookWinEvent(g_focusHook);
        g_focusHook = nullptr;
    }
    if (!g_wake) return;
    g_stop.store(true, std::memory_order_release);
    SetEvent(g_wake);
    if (g_worker.joinable()) {
        g_worker.join();
    }
    CloseHandle(g_wake);
    g_wake = nullptr;
}

void PasswordGuard::SetEnabled(bool enabled) {
    bool prev = g_enabled.exchange(enabled, std::memory_order_acq_rel);
    if (enabled && !prev && g_wake) {
        SetEvent(g_wake);
    }
}

bool PasswordGuard::IsEnabled() {
    return g_enabled.load(std::memory_order_relaxed);
}

bool PasswordGuard::IsPasswordFocused() {
    if (!g_enabled.load(std::memory_order_relaxed)) return false;
    unsigned long long state = g_focus.load(std::memory_order_acquire) & FOCUS_STATE_MASK;
    return state == FOCUS_PASSWORD;
}

void PasswordGuard::PollFocus(HWND hwnd, LONG idObject, LONG idChild) {
    if (!g_enabled.load(std::memory_order_relaxed)) return;
    FocusKey key = {hwnd, idObject, idChild};
    bool same = (key == g_lastFocus);
    g_lastFocus = key;
    {
        std::lock_guard<std::mutex> lock(g_focusMutex);
        g_eventKey = key;
    }

    if (OwnWindowInFront(hwnd)) {
        unsigned long long v = g_focus.load(std::memory_order_acquire);
        while (!g_focus.compare_exchange_weak(
            v, ((v & ~FOCUS_STATE_MASK) + 4) | FOCUS_PLAIN)) {}
        return;
    }

    unsigned long long v = g_focus.load(std::memory_order_acquire);
    if (same && (v & FOCUS_STATE_MASK) == FOCUS_PLAIN && !IsAmbiguous(key)) {
        if (g_wake) SetEvent(g_wake);
        return;
    }
    while (!g_focus.compare_exchange_weak(
        v, ((v & ~FOCUS_STATE_MASK) + 4) | FOCUS_UNKNOWN)) {}
    if (g_wake) SetEvent(g_wake);
}

} // namespace Chanh
