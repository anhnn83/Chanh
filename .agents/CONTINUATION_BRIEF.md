# GLB Long-Task Continuation Brief (`Chanh`)
Updated: `2026-12-26T10:59:12.524Z`

## Active Goal
Hoàn thiện lớp Win32 Hook/Injection, Smart Switch, Password Guard (tùy chọn), Phím tắt chuyển bộ gõ tùy chỉnh và lưu cấu hình cho Chanh (D:\Project\Chanh), giữ nguyên kiến trúc offline 100%, /MT, ExcludeManager và MacroManager.

## Latest Verified Progress
Đã hoàn tất Giai đoạn 1 (thay lõi vikey_engine, build chanh.exe 4.17 MB, 0 DLL mạng) và lập xong TASK_PLAN.md Giai đoạn 2 gồm toàn bộ cải tiến P0–P2 cùng 2 tùy chỉnh Dashboard (Password-field guard toggle + chọn phím tắt chuyển bộ gõ mặc định Ctrl+Shift).

**Verification:** TASK_PLAN.md đã được cập nhật đầy đủ Giai đoạn 2 tại D:\Project\Chanh\TASK_PLAN.md.

## Immediate Next Step
Giao subagent agy (model mặc định) triển khai tuần tự Giai đoạn 2 (Bước 1–7) trong D:\Project\Chanh\TASK_PLAN.md, build Release x64 (/MT), kiểm tra 0 DLL mạng và cập nhật [x] khi hoàn tất.

## Remaining Checklist Items (`TASK_PLAN.md`)
- - [ ] **Bước 1: Đổi ký tự dummy chống autocomplete từ `L' '` sang `U+202F` và thêm guard `MAX_BUFF - 1`**
- - [ ] **Bước 2: Bỏ debounce bitmask `_keyState[4]` cho phím gõ, truyền đúng `LLKHF_EXTENDED` và sửa `ToUnicode`**
- - [ ] **Bước 3: Sửa state machine phím tắt chuyển bộ gõ + thêm tùy chọn phím tắt trong Dashboard**
- - [ ] **Bước 4: Thêm kiểm tra bộ gõ hệ thống không phải Latin (`HKL` / `vOtherLanguage`)**
- - [ ] **Bước 5: Lưu cấu hình bền vững (`chanh_settings.ini`) & bật tùy chọn Smart Switch theo ứng dụng**
- - [ ] **Bước 6: Bảo vệ ô mật khẩu (Password-field guard — tùy chọn bật/tắt trong Dashboard)**
- - [ ] **Bước 7: Đóng khoảng cách EN-mode trong `ChanhEngine` (D51 mũi tên `←`/`→` & `_enAfterShortcut`) + Polish P2 & Dọn repo**
- - [ ] **Bước 8: Build Release x64 (`/MT`), kiểm tra 0 DLL mạng và chạy smoke test**

## 1-Call Resume Command
`workspace_bootstrap({ workspace: "Chanh", compact: true })`
