# Local MCP Project Cache & Memory Digest (Chanh)

Generated: 2026-12-26 17:51:30+07:00

## Active Goal & Checkpoint

- **Active Goal:** Thay lõi gõ tiếng Việt của Chanh (D:\Project\Chanh) bằng vikey_engine (VikeyDriver từ D:\Project\Vikey\Engine), giữ nguyên khung Win32 offline 100%, App Bypass (ExcludeManager) và Gõ tắt (MacroManager).

- **PDCA Cycle:** #1 (plan)

- **Last Checkpoint Summary:** Subagent agy [skills: ponytail]: GOAL
Perform a strict READ-ONLY cross-comparison between Chanh (D:\Project\Chanh) and Vikey (D:\Project\Vikey), focusing ONLY on the smart Vietnamese typing cor

- **Next Step:** Launch `D:\Project\Chanh\build\Release\chanh.exe` for interactive desktop typing verification, then implement P0 fixes (`0x202F` dummy char, remove `_keyState[4]` typing debounce + fix `ToUnicode`, fix `Ctrl+Shift` chord/mouse cancel, add `HKL` non-Latin IME guard) and delete obs

## Constitution

```json

{}

```

## Recent Decisions & Pitfalls
- **[decision]** Cả Chanh và Vikey Windows đều dùng CMake C++17 /MT; VikeyDriver: :press() trả VKEdit khớp 1-1 với InputInjector::ReplaceText(), nhưng Adapter cần pass-through khi không sửa ký tự và tách \n/\t thành VK_RETURN/VK_TAB.
- **[decision]** Global `Chanh: :TelexEngine g_engine` must lazy-construct `VikeyDriver` (instead of calling `vKeyInit()` in its global ctor) to avoid C++ static initialization order fiasco against `Engine.cpp`'s static `std::list` `_typingStates`; also `KEY_EMPTY` must only reset context on `vikey::unmodeledKeyEndsWord(vk)` so Shift/CapsLock presses mid-word do not clear typing state.
- **[decision]** Chanh's `third_party/vikey_engine` and `KeyMap.h` are 100% SHA-256 identical to Vikey's desktop : Chanh's `third_party/vikey_engine` and `KeyMap.h` are 100% SHA-256 identical to Vikey's desktop engine (overall weighted similarity ~77%), with the remaining typing-quality gaps concentrated in Chanh's Windows hook/injection layer (`L' '` vs `0x202F` dummy char, `_keyState[4]` debounce blinding held keys, stateful `ToUnicode(..., 0)` in `WH_KEYBOARD_LL`, `Ctrl+Shift+Click` hotkey misfire, missing `HKL` non-Latin IME check, missing password-field guard, and missing `VikeyDriver` EN-mode D51 arrow round-trip).

## Recent Episodes
- `task_plan`: Updated TASK_PLAN.md
- `task_checkpoint`: Đã khảo sát giao diện Engine/Driver của Vikey và toàn bộ mã nguồn Chanh; chốt hướng giữ khung Chanh + thay lõi bằng vikey_engine và lưu kế hoạch 6 bước vào TASK_PLAN.md (chưa sửa code).
- `subagent_exec`: Subagent agy [skills: ponytail]: GOAL
Implement Steps 1 through 6 in D:\Project\Chanh\TASK_PLAN.md sequentially: replace Chanh's Vietnamese typing core with vikey_engine (from D:\Project\Vikey\
- `subagent_exec`: Subagent agy [skills: ponytail]: GOAL
Perform a strict read-only cross-comparison between Chanh (D:\Project\Chanh) and Vikey (D:\Project\Vikey), focusing ONLY on the smart Vietnamese typing cor
- `subagent_exec`: Subagent agy [skills: ponytail]: GOAL
Perform a strict READ-ONLY cross-comparison between Chanh (D:\Project\Chanh) and Vikey (D:\Project\Vikey), focusing ONLY on the smart Vietnamese typing cor

## Current TASK_PLAN.md
# Task Plan
Last Updated: 2026-12-26T10:31:00.399Z

# TASK_PLAN — Thay lõi gõ tiếng Việt của Chanh bằng `vikey_engine`

Mục tiêu: Giữ nguyên khung Win32 siêu nhẹ, offline 100%, **App Bypass (`ExcludeManager`)** và **Gõ tắt (`MacroManager`)** của **Chanh**, thay bộ lõi `ChanhEngine` bằng `vikey_engine` (`VikeyDriver` + Telex/Auto-switch/Undo) từ `D:\Project\Vikey`.

## Kế hoạch 6 bước

- [x] **Bước 1: Đưa `vikey_engine` vào cấu trúc build của Chanh**
  - Chép từ `D:\Project\Vikey\Engine\` vào `third_party/vikey_engine/`:
    - `.cpp`: `Engine.cpp`, `Vietnamese.cpp`, `SmartSwitchKey.cpp`, `Driver.cpp` (bỏ `TouchModel.cpp`).
    - `.h` / `.inc`: `Engine.h`, `Driver.h`, `DataType.h`, `Vietnamese.h`, `SmartSwitchKey.h`, `AutoSwitchData.h`, `BigramData.h`, `EnglishFormsData.h`, `TeencodeData.h`, `KeepWords.inc`, `platforms/mac.h`.
  - Chép `D:\Project\Vikey\Windows\App\KeyMap.h` vào `src/KeyMap.h`.
  - Cập nhật `CMakeLists.txt`: tạo static lib `vikey_engine` (`/utf-8 /W0 /EHsc /O2 /bigobj`, `NOMINMAX`, `WIN32_LEAN_AND_MEAN`, `_CRT_SECURE_NO_WARNINGS`), link vào `chanh`, gỡ `src/ChanhData.cpp` (dọn `ChanhData.h/.cpp` sau khi ổn định).

- [x] **Bước 2: Viết lại `src/ChanhEngine.h/.cpp` thành Adapter bọc `VikeyDriver`**
  - Giữ giao diện công khai gọn (`OnKeyDown`, `OnKeyUp`, `ResetFull`, `ManualSwitch`, `SyncSettings`, callback đổi ngôn ngữ).
  - Đồng bộ cấu hình Chanh sang biến global Vikey: `g_normalizeTone -> vUseModernOrthography`, `g_shortcutW -> vTelexStyle` (`0` = Telex chuẩn, `1` = Simple Telex 1), bật `vCheckSpelling = 1`, `vRestoreIfWrongSpelling = 1`, `vTeencode = 1`, `vAutoSwitchByTyping = 1`.
  - Map `e.keyCode` qua `vikey::engineKey(...)`; xử lý `unmodeledKeyEndsWord` / `KEY_EMPTY` bằng `resetContext()` + pass-through.
  - Tính `shift = (ShiftDown ^ (isLetter && CapsLockOn))`, gọi `VikeyDriver::press(key, shift, nowSeconds)`.
  - Tối ưu pass-through: khi `VKEdit` chỉ là phím gốc (không sửa/thêm dấu/auto-switch/undo), giữ `e.handled = false` để Windows xử lý tự nhiên.
  - Khi `edit.languageChanged == true`, gọi callback cập nhật `g_enabled` và tray icon.

- [x] **Bước 3: Nâng cấp `src/InputInjector.cpp` và `src/KeyboardHookManager.cpp`**
  - `InputInjector.cpp`: tăng buffer `INPUT` từ `256` lên `512`; tách ký tự `L'\n'` / `L'\t'` ở cuối `newText` gửi bằng `VK_RETURN` / `VK_TAB` thay vì `KEYEVENTF_UNICODE`.
  - `KeyboardHookManager.cpp`: xử lý lặp phím `VK_BACK` khi giữ đè (không bỏ qua bởi debounce bitmask) để buffer của `VikeyDriver` luôn khớp chữ trên màn hình.

- [x] **Bước 4: Cập nhật luồng sự kiện trong `src/main.cpp`**
  - Cho phép `VikeyDriver` nhận phím cả khi `g_enabled == false` (trừ khi `g_isGameFocused == true` / App Bypass) để Auto-switch Anh → Việt hoạt động.
  - Chỉ chạy `MacroManager` khi `g_enabled == true` (hoặc theo cấu hình mong muốn) và `ResetFull()` ngay sau khi Macro bung chữ.
  - Cập nhật `Toggle()` gọi `g_engine.ManualSwitch(now)` để kích hoạt tạm nghỉ auto-switch 5 giây (`pauseAfterManual = 5`).
  - Trong `WinEventProc` (`EVENT_SYSTEM_FOREGROUND`) và `OnMouseClickHook`: gọi cả `g_engine.ResetFull()` và `MacroManager::GetInstance().ResetBuffer()`.

- [x] **Bước 5: Nối `src/SettingsUI.cpp` với cấu hình mới**
  - Giữ nguyên 2 cột **Gõ tắt (Macro)** và **Danh sách ngủ đông (App Bypass)**.
  - Gọi `g_engine.SyncSettings()` ngay khi người dùng tick/bỏ tick `Chuẩn hóa dấu` hoặc `Gõ w = ư`.
  - *(Tùy chọn)* Thêm checkbox `Tự chuyển Việt ↔ Anh (Auto-switch)` ở footer.

- [x] **Bước 6: Build & kiểm thử thực tế**
  - Build Release x64 (`/MT`) bằng CMake; kiểm tra `chanh.exe` không link thư viện mạng (`dumpbin /dependents`).
  - Kiểm thử 6 kịch bản: Telex bỏ dấu tự do, Auto-switch 2 chiều (`more`, `treen`, `this makes sense`), từ khóa code (`var`, `const`, `git push`, `my_var`), Undo bằng `Backspace`, Macro (`=))`, `11`), và App Bypass (`ExcludeManager`).


## Offloaded Local Cache Payloads
- `2026-12-26-native_job_status-ff82b038.json` (26701 bytes)
