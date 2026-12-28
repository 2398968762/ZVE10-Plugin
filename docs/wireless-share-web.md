# Trang chia sẻ Wi-Fi (ZV-E10 Share) — bản tuỳ biến

*English summary at the end.*

Trang web mà máy ảnh phục vụ ở `http://<IP máy ảnh>:8080` đã được viết lại:

* **Đa ngôn ngữ thật sự** — trước đây trang này là một chuỗi C viết cứng bằng tiếng Trung nên
  mọi bản dựng (`vi`, `en`, `ja`, `th`, `id`, `tw`) đều hiện tiếng Trung
  ([issue #185](https://github.com/nolan2628/ZVE10-Plugin/issues/185)). Mỗi bản dựng firmware
  chỉ nhúng **đúng một ngôn ngữ** — ngôn ngữ UI của chính nó.
* **Lưu thẳng vào thư viện Ảnh** của điện thoại thay vì chỉ tải về thư mục Download / Files
  ([issue #179](https://github.com/nolan2628/ZVE10-Plugin/issues/179)).
* **Giao diện mới**: tối/sáng tự động, thanh lọc cuộn ngang gọn trên điện thoại, nhóm theo ngày
  có dính mép, 3 mức mật độ lưới, xem ảnh toàn màn hình vuốt qua lại, đánh dấu “đã lưu”,
  trình duyệt thẻ SD và trang cấu hình Wi-Fi/FTP gọn hơn.

---

## 1. Mã nguồn nằm ở đâu

| Tệp | Vai trò |
| :--- | :--- |
| `web/index.html` | Khung trang. Mọi chữ hiển thị đều qua `data-t` / `data-tp` / `data-tt`, không viết cứng. |
| `web/app.css` | Toàn bộ giao diện (biến CSS, chủ đề tối/sáng, safe-area cho iPhone). |
| `web/app.js` | Logic: i18n, thư viện ảnh, chọn nhiều, lưu vào Ảnh, thẻ SD, cấu hình. |
| `web/i18n/<lang>.json` | Từ điển cho `zh` `tw` `en` `vi` `ja` `th` `id`. `en.json` là bản gốc chuẩn. |
| `tools/gen_share_web.py` | Sinh ra `include/zvp_share_web.h` từ các tệp trên. |
| `include/zvp_share_web.h` | **Tệp sinh tự động — đừng sửa tay.** |

Sau khi sửa bất cứ thứ gì trong `web/`:

```bash
uv run python tools/gen_share_web.py          # sinh lại header
uv run python tools/gen_share_web.py --check  # CI: báo lỗi nếu header cũ
```

## 2. Mỗi bản dựng firmware mang đúng một ngôn ngữ

Header định nghĩa một macro từ điển và một trang PIN cho mỗi ngôn ngữ; chuỗi `#if` trong
header chọn đúng một cặp theo `ZVP_LANG_*` của bản dựng. **Chỉ macro được chọn mới được
tham chiếu nên chỉ nó đi vào `.so`**; sáu ngôn ngữ còn lại không tốn byte nào.

* Mỗi bản dựng (`zh` mặc định, hoặc `-DZVP_LANG_EN/VI/JA/TH/ID/TW=ON`) nhúng **duy nhất
  từ điển của chính ngôn ngữ đó** — không có bản dự phòng tiếng Anh, không có bộ chọn ngôn
  ngữ trên giao diện và không có tùy chọn gom nhiều ngôn ngữ vào một `.so`.
* `window.ZVP_I18N` là một từ điển phẳng `{"key": "..."}` của đúng ngôn ngữ bản dựng.
* `<html lang>` được đặt sẵn lúc sinh trang (ví dụ `vi`, `zh-CN`, `en`); tham số `?lang=`
  hay `localStorage` không làm thay đổi ngôn ngữ.
* Muốn đổi ngôn ngữ trang web thì dùng bản dựng firmware tương ứng.
* **Mã PIN truy cập**: trang PIN dùng mã 6 chữ số (0-9). Mặc định mỗi lần bật chia sẻ sẽ tạo một mã
  ngẫu nhiên 6 chữ số (hiển thị trong hộp **网页快传码** trên máy ảnh; quét QR sẽ tự đăng nhập).
  Trong tab **Wi-Fi / FTP** có ô **访问 PIN (6 位数字)**: nhập 6 chữ số rồi lưu để cố định (`http_pin=`
  trong `/setting/zvc/share.ini`, giữ nguyên sau khi khởi động lại); để trống để quay lại chế độ
  ngẫu nhiên mỗi lần. Cookie `zvp_tok` được lưu 1 năm (`Max-Age=31536000`) nên cùng trình duyệt
  không phải nhập lại, và tự làm mới khi đổi PIN.

## 3. Lưu ảnh thẳng vào thư viện Ảnh

Nút **“Lưu vào Ảnh”** (trong thanh chọn ở dưới, và trong khung xem ảnh) chọn một trong ba
đường đi, tự động theo trình duyệt:

| Trình duyệt | Cách làm | Kết quả |
| :--- | :--- | :--- |
| Có Web Share API (`navigator.canShare({files})`) | Tải các tệp về bộ nhớ rồi đưa cả lô sang bảng chia sẻ hệ thống | iOS: “Save N Images” → vào thẳng app Ảnh. Một bước cho cả lô. |
| **iOS/iPadOS qua HTTP thường** | Mở trình trợ giúp toàn màn hình, từng ảnh một | Bạn **nhấn giữ ảnh → “Add to Photos”**, rồi bấm “Đã lưu → tiếp” |
| Android / máy tính | Tải tuần tự về thư mục Download | App thư viện ảnh tự nhận |

**Vì sao iOS cần thao tác tay?** Safari chỉ mở bảng chia sẻ cho trang chạy **HTTPS**, còn máy
ảnh chỉ phát **HTTP thường** trên Wi-Fi của nó. Không có cách nào vòng qua giới hạn này từ phía
trang web, nên bản này làm cho thao tác tay nhanh nhất có thể: ảnh gốc hiện toàn màn hình, một
nút để chuyển ảnh, và đếm tiến độ `3 / 12`.

Vài điểm nữa:

* Chỉ **JPG** mới vào được app Ảnh bằng cách nhấn giữ. ARW và MP4 sẽ được tải về (Files /
  Download) và trang sẽ nói rõ điều đó. Khi có bảng chia sẻ thì MP4 cũng vào được app Ảnh.
* Ảnh đã lưu được đánh dấu **ĐÃ LƯU** và nhớ trong `localStorage` của trình duyệt. Nút
  **“Chưa lưu”** lọc ra những ảnh còn lại — rất tiện khi lưu cả buổi chụp làm nhiều đợt.
  Xoá dấu này ở tab **Wi-Fi / FTP → Lưu vào thư viện Ảnh**.
* **Ảnh dùng khi lưu**: *Tệp gốc* (mặc định) hoặc *Bản xem trước* nếu Wi-Fi yếu.

## 4. Chạy thử trên máy tính (không cần máy ảnh)

```bash
# giao diện trong Chromium + máy ảnh giả lập (27 kiểm thử)
node --test tests/web/ui.test.mjs

# kiểm tra header sinh ra + đủ khoá dịch (chỉ cần trình biên dịch C)
uv run python tests/test_share_web_header.py

# ảnh chụp màn hình để xem nhanh
node tools/shot_share_web.mjs build-shots vi
```

Cả hai bộ trên cũng chạy trong `ctest` khi bật `-DZVP_BUILD_HOST_TESTS=ON`
(`zvp_share_web_header`, `zvp_share_web_ui`).

Trang được kiểm thử là **đúng trang mà firmware phục vụ**: `tests/web/dump_share_page.c` được
biên dịch cùng `include/zvp_share_web.h` với đúng cờ `-DZVP_LANG_*`, nên mọi lỗi của bộ sinh,
của macro i18n hay của phần escape chuỗi C đều làm test đỏ.

## 5. Ảnh hưởng tới kích thước

| | PR #190 (ngôn ngữ UI + tiếng Anh) | Bản này (chỉ ngôn ngữ UI) |
| :--- | ---: | ---: |
| Trang phục vụ (`vi`) | 72 537 B | 65 264 B (**−7 273 B, −10,0 %**) |
| Trang phục vụ (`zh`) | 71 836 B | 64 568 B (**−7 268 B, −10,1 %**) |
| Trang phục vụ (`en`) | 66 913 B | 64 484 B (**−2 429 B, −3,6 %**) |
| `g_zvp_share_index_html` trong `.so` (FULL, `zh`) | 71 837 B | 64 569 B (**−7 268 B**) |
| `.rodata` trong `libzve10plugin.so` (FULL, `zh`) | 1 025 368 B | 1 018 100 B (**−7 268 B**) |
| Tệp `libzve10plugin.so` (FULL, `zh`) | 1 960 748 B | 1 960 748 B * |

\* Kích thước tệp `.so` giữ nguyên trong bản dựng thử vì khoảng căn chỉnh 64 KB giữa hai
LOAD segment lớn hơn mức tiết kiệm 7,3 KB; phần `.rodata` thực sự nhỏ đi 7 268 B.

Trang chỉ nằm trong `.rodata` và được gửi một lần mỗi lần tải trang.

---

## English summary

The wireless-share page served at `http://<camera-ip>:8080` is now generated from readable
sources in `web/` instead of one hand-written Chinese C string.

* Every `-DZVP_LANG_*` build serves its own language, and `<html lang>` matches (issue #185).
  Each build embeds **only its own single dictionary** (no English fallback, no language
  picker in the header bar, no `?lang=` override, and no multi-language `ALL_LANGS` option);
  `window.ZVP_I18N` is a flat single-language dictionary.
* **Access PIN**: 6 decimal digits. Leave the PIN field empty to generate a random 6-digit
  PIN per share session (shown in the camera's QR popup); set a fixed 6-digit PIN in the
  Wi-Fi / FTP settings tab to persist `http_pin=` in `/setting/zvc/share.ini`. The auth
  cookie is persistent (`Max-Age=31536000`) and is refreshed automatically when the PIN
  changes.
* Size: the served `vi` page drops from 72,537 B to 65,264 B (−7,273 B, −10.0%) and `zh`
  from 71,836 B to 64,568 B (−7,268 B, −10.1%); `.rodata` in the ARM FULL `zh` build drops
  by 7,268 B (the `.so` file size stays at 1,960,748 B because the 64 KB LOAD-segment
  alignment gap absorbs the smaller `.rodata`).
* **Save to Photos** (issue #179): Web Share API when the browser offers it (one step for the
  whole selection), a full-screen long-press assistant on plain-HTTP iOS, plain downloads
  elsewhere. iOS gates the share sheet behind HTTPS and the camera only speaks HTTP, so the
  assistant makes the manual route as fast as it can be. Saved items are marked and can be
  filtered out, which makes a long import session easy to resume.
* Edit `web/*`, then run `uv run python tools/gen_share_web.py`; never edit
  `include/zvp_share_web.h` by hand. Tests: `node --test tests/web/ui.test.mjs` and
  `uv run python tests/test_share_web_header.py`, both wired into `ctest`.
