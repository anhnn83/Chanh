# Task Plan
Last Updated: 2026-12-26T10:59:12.506Z

# TASK_PLAN — Chanh (Win32 Offline Vietnamese IME)

## Giai đoạn 1: Thay lõi gõ tiếng Việt bằng `vikey_engine` (ĐÃ HOÀN TẤT)
- [x] Tích hợp `third_party/vikey_engine/` & `src/KeyMap.h` (100% SHA-256 giống Vikey), viết lại `ChanhEngine` dạng adapter lazy-init, nâng cấp `InputInjector`/`KeyboardHookManager`, nối `main.cpp` & `SettingsUI.cpp`, build Release x64 (`/MT`, 0 DLL mạng) và vượt qua smoke test 6 kịch bản.

---

## Giai đoạn 2: Nâng cấp lớp Hook/Injection, Bảo vệ & Tùy biến UX (ĐÃ HOÀN TẤT)

Mục tiêu: Đưa độ ổn định & độ thông minh của Chanh tiệm cận ~95%+ so với lõi desktop Vikey, giữ nguyên kiến trúc **100% offline**, Win32 siêu nhẹ (KISS), static `/MT`, không mất **App Bypass (`ExcludeManager`)** và **Gõ tắt (`MacroManager`)**.

### Nhóm P0 — Sửa lỗi cốt lõi lớp Hook & Injection

- [x] **Bước 1: Đổi ký tự dummy chống autocomplete từ `L' '` sang `U+202F` và thêm guard `MAX_BUFF - 1`**
  - File: `src/InputInjector.cpp`
  - Thay `FillUnicodeInput(&inputs[idx++], L' ', ...)` bằng `0x202F` (Narrow No-Break Space).
  - Chỉ chèn dummy khi `backspaceCount > 0 && backspaceCount < MAX_BUFF - 1` (và tránh chèn thừa theo điều kiện tương đương Vikey `Core.cpp:421`).

- [x] **Bước 2: Bỏ debounce bitmask `_keyState[4]` cho phím gõ, truyền đúng `LLKHF_EXTENDED` và sửa `ToUnicode`**
  - File: `src/KeyboardHookManager.h`, `src/KeyboardHookManager.cpp`, `src/InputInjector.h`, `src/InputInjector.cpp`, `src/ChanhEngine.cpp`
  - Bỏ `_keyState[4]` chặn lặp phím gõ để giữ phím (`←`/`→`, `Space`, `Delete`, chữ cái) luôn đồng bộ buffer `VikeyDriver` và tránh kẹt bit khi mất `key-up` (Win+L, UAC, Alt+Tab); chỉ chống lặp cho phím tắt chuyển ngôn ngữ.
  - Truyền `bool isExtended = (kb->flags & LLKHF_EXTENDED) != 0` qua `HookKeyEventArgs` xuống `InputInjector::ReplaceText` thay vì đoán bằng `IsExtendedVk()`.
  - Chỉ dịch `args.character` khi `isDown` và `MacroManager` cần, dùng `ToUnicodeEx(..., 0x4 /* không làm hỏng dead-key */, foregroundHkl)` (hoặc `keyCodeToCharacter` không trạng thái).

- [x] **Bước 3: Sửa state machine phím tắt chuyển bộ gõ + thêm tùy chọn phím tắt trong Dashboard**
  - File: `src/main.cpp`, `src/SettingsUI.cpp` (và `chanh_settings.ini`)
  - Viết lại state machine theo kiểu Vikey (`_lastFlag` + `_modifierChordUsed` + hủy pending khi `OnMouseClickHook` hoặc nhấn phím khác) để hỗ trợ `Ctrl+Shift` 2 chiều (`Ctrl→Shift` & `Shift→Ctrl`), triệt để lỗi kích hoạt nhầm `Ctrl+Shift+Click`.
  - Không gọi `g_engine.ResetFull()` khi mới nhấn modifier trần (`Ctrl`/`Alt`/`Win`) để bảo vệ `AltGr` và tránh mất trạng thái từ đang gõ; chỉ reset khi có tổ hợp phím thực sự (`Ctrl/Alt/Win + phím khác`).
  - Bổ sung tùy chọn **Phím tắt chuyển bộ gõ** trên Dashboard (`SettingsUI.cpp`, dạng ComboBox/dropdown): mặc định **`Ctrl + Shift`**, hỗ trợ thêm các tổ hợp phổ biến như **`Alt + Z`**, **`Ctrl + Space`**, **`Alt + Shift`** (lưu/đọc từ `chanh_settings.ini`, áp dụng ngay không cần khởi động lại).

- [x] **Bước 4: Thêm kiểm tra bộ gõ hệ thống không phải Latin (`HKL` / `vOtherLanguage`)**
  - File: `src/ChanhEngine.cpp`, `src/main.cpp`
  - Thêm hàm `IsOtherInputLanguage()` dùng `GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr))`: nếu `PRIMARYLANGID` khác `LANG_ENGLISH` / `LANG_VIETNAMESE` / `LANG_NEUTRAL` thì bỏ qua xử lý Telex/Auto-switch (tránh xung đột khi đổi sang IME Nhật/Trung/Hàn bằng `Win+Space`).

### Nhóm P1 — Lưu cấu hình, Smart Switch, Bảo vệ ô mật khẩu & Parity chế độ EN

- [x] **Bước 5: Lưu cấu hình bền vững (`chanh_settings.ini`) & bật tùy chọn Smart Switch theo ứng dụng**
  - File: `src/main.cpp`, `src/SettingsUI.cpp`, `src/ChanhEngine.cpp`
  - Tạo cơ chế đọc/ghi file portable `chanh_settings.ini` (cùng thư mục với `chanh_macros.txt` & `chanh_exclude.txt`, không đụng Registry) lưu: `normalizeTone`, `telexStyle` (hỗ trợ Telex / Simple Telex 1 / Simple Telex 2 hoặc giữ tương thích `shortcutW`), `autoSwitch`, `smartSwitch`, `passwordGuard`, `switchHotkey`.
  - Nối `SmartSwitchKey.cpp` (đã link sẵn trong `vikey_engine`) theo tên `.exe` trong `WinEventProc` kèm hàm `keepsContext()` (bỏ qua Taskbar và chính cửa sổ Chanh) để tự nhớ ngôn ngữ Anh/Việt theo từng ứng dụng (có checkbox bật/tắt trên Dashboard).

- [x] **Bước 6: Bảo vệ ô mật khẩu (Password-field guard — tùy chọn bật/tắt trong Dashboard)**
  - File: `src/PasswordGuard.h`, `src/PasswordGuard.cpp` (mới), `src/main.cpp`, `src/SettingsUI.cpp`, `CMakeLists.txt`
  - Cài đặt luồng STA nền gọn nhẹ (~80 dòng, tham khảo phần password của `D:\Project\Vikey\Windows\App\Site.cpp`) lắng nghe `EVENT_OBJECT_FOCUS` và kiểm tra `UIA_IsPasswordPropertyId` (không polling URL trình duyệt, không kết nối mạng).
  - Thêm checkbox **Tạm tắt gõ dấu ở ô mật khẩu** trên Dashboard (`SettingsUI.cpp`), lưu vào `chanh_settings.ini` (người dùng có thể tắt nếu muốn đặt mật khẩu tiếng Việt). Khi bật và con trỏ ở ô mật khẩu → pass-through phím thô.

- [x] **Bước 7: Đóng khoảng cách EN-mode trong `ChanhEngine` (D51 mũi tên `←`/`→` & `_enAfterShortcut`) + Polish P2 & Dọn repo**
  - File: `src/ChanhEngine.cpp`, `src/main.cpp`, `src/ExcludeManager.cpp`, xóa `src/ChanhData.h` & `src/ChanhData.cpp`
  - **EN-mode parity:** Giữ buffer từ tiếng Anh khi di chuyển `←`/`→` quay lại cuối từ (D51, tương tự `Vikey Core.cpp:477-490`) và theo dõi `_enAfterShortcut` sau phím tắt (`Ctrl+V`/`Ctrl+A` + `Backspace`).
  - **Tray resilience (P2):** Chuyển cửa sổ ẩn từ `HWND_MESSAGE` sang hidden `WS_EX_TOOLWINDOW` và xử lý `RegisterWindowMessageW(L"TaskbarCreated")` để tự khôi phục icon khay hệ thống khi `explorer.exe` khởi động lại.
  - **Exclude defaults & Hygiene (P2):** Bổ sung danh sách gợi ý mặc định các ứng dụng Remote Desktop (`mstsc.exe`, `msrdc.exe`, `anydesk.exe`, `teamviewer.exe`, `parsecd.exe`) vào `ExcludeManager` (nếu chưa có trong file exclude) và xóa 2 file thừa `src/ChanhData.h`, `src/ChanhData.cpp`.

### Bước 8: Build, Kiểm chứng & Cập nhật tiến độ

- [x] **Bước 8: Build Release x64 (`/MT`), kiểm tra 0 DLL mạng và chạy smoke test**
  - Build sạch Release x64 (`/MT`) bằng CMake + MSVC (0 lỗi, 0 cảnh báo ở code Chanh).
  - Kiểm tra `dumpbin /dependents D:\Project\Chanh\build\Release\chanh.exe`: xác nhận **0 thư viện mạng** và **0 CRT động** (nếu link `ole32.dll`/`oleaut32.dll` cho UIA PasswordGuard vẫn hoàn toàn offline — ghi rõ danh sách DLL).
  - Chạy kiểm thử tự động các ca mới: dummy `0x202F`, phím giữ đè, `Ctrl+Shift` 2 chiều + hủy khi click chuột + đổi tổ hợp phím tắt (`Alt+Z`, `Ctrl+Space`), `HKL` guard, lưu/đọc `chanh_settings.ini`, toggle PasswordGuard, EN-mode D51 `←`/`→`, và toàn bộ 6 kịch bản Giai đoạn 1.
  - Đánh dấu `[x]` các bước hoàn thành trong `TASK_PLAN.md` và báo cáo kết quả.
