# ZVE10-Plugin cho Sony ZV-E10 đời đầu

[English](README.en.md) · [简体中文](README.md) · **Tiếng Việt**

Plugin bổ sung bảng chỉnh màu, điều khiển cảm ứng, khung bố cục và âm màn trập cho Sony ZV-E10 đời đầu (`ILCE-ZV-E10`). Bản Việt hóa dịch các menu và thông báo của plugin. Menu gốc của Sony dùng ngôn ngữ đã chọn trên máy.

## Dùng giao diện

- Nhấn **C1** để mở hoặc đóng menu chính Bento gồm **5 thẻ trên cùng (`Màn / Ảnh / Công / Phím / Hệ`)**. Vuốt từ cạnh trái màn hình sang phải ở chế độ ngắm chụp để mở nhanh **ngăn kéo Bộ lọc** (hỗ trợ chụp trực tiếp không gián đoạn nút chụp S1/S2). Trong thẻ **Phím**, có thể đổi C1 sang chế độ nhấn giữ, bật/tắt vuốt trái mở bộ lọc, cảm ứng Menu/Fn gốc và gán chức năng riêng cho **Cần zoom** W/T.
- Trong **ngăn kéo Bộ lọc**, tích hợp sẵn cả **Gói V2 (mặc định, 56 mẫu hiệu chuẩn mới)** lẫn **Gói V1 (cổ điển 56 mẫu)** ngay trong plugin (chuyển đổi không cần thẻ nhớ trong mục **SD** và tự lưu qua lần khởi động lại), hỗ trợ 9 thanh tinh chỉnh (`Drag-to-Peek`, chạm giữ/đặt lại) hoặc mở thẻ **SD** để nhập tệp `.zplook` từ `/ZVP/` trên thẻ SD hay `/setting/zvp/bundles/` trên máy (tải thêm tại [Chợ Bộ Lọc Trực Tuyến / ZVE10-Looks](https://nolan2628.github.io/ZVE10-Looks/)).
- Trong thẻ **Màn** (`Hiển thị`): cân chỉnh màn hình LCD qua **bàn chỉnh màu trong suốt** (**BH** và **TP** là bão hòa và tương phản, chỉ tác động màn hình), mở **bàn chọn Khung tỷ lệ** (12 khung & lưới 1/3), chuyển **LUT Xem** (Log/HLG), mở **Bảng màu** (giữ **Fn** ngoài màn hình chụp) và bật/tắt **Khung AF** khi xem lại ảnh đơn (`0x2027`/`0x2037`, bảo vệ xóa ảnh và RAW+JPEG).
- Trong thẻ **Ảnh**: chỉnh **Lấy mẫu video** (**4.9K -> HD/4K** hoặc **Gộp HD 3×3** giữ góc nhìn 1.00× giảm méo rolling shutter; phát lại trên máy hỗ trợ `8bit 420`, `422` xem trên PC) và **Tốc độ an toàn**.
- Trong thẻ **Công**: điều khiển **Chụp chồng nét** (Focus Bracket) và chọn/nghe thử **Âm thanh màn trập**.
- Trong thẻ **Hệ**: bật/tắt tự xoay 180°, **Wi-Fi 5GHz (CN)**, kiểm tra trạng thái thẻ nhớ và **Khôi phục gốc** an toàn.

## Biên dịch bản tiếng Việt

Bản tiếng Việt hiện được cung cấp dưới dạng mã nguồn. Trên Linux hoặc WSL2, chuẩn bị môi trường biên dịch ARM của dự án theo [hướng dẫn dành cho nhà phát triển](README.en.md#%EF%B8%8F-installation--developer-guide), rồi chạy các lệnh sau từ thư mục gốc của repo.

```sh
cmake -S . -B build-arm-vi -DCMAKE_TOOLCHAIN_FILE=cmake/zve10_arm_soft.cmake -DZVP_LANG_VI=ON
cmake --build build-arm-vi -j
```

Thư viện được tạo tại `build-arm-vi/libzve10plugin.so`. Bộ chọn `--lang vi` dùng tệp này. Ba cỡ phông tiếng Việt đã có sẵn trong mã nguồn.

Để kiểm tra trên máy tính, chạy bộ kiểm thử chung và hai bộ kiểm thử giao diện.

```sh
cmake -S . -B build-host -DZVP_BUILD_HOST_TESTS=ON
cmake --build build-host -j
ctest --test-dir build-host --output-on-failure
```
