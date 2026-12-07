# H2 Live Studio

Phần mềm hát live cho Windows: ASIO độ trễ thấp, chạy plugin VST3 (auto-tune, nén, EQ),
phát beat đổi tone (Rubber Band), lấy tiếng YouTube qua WASAPI loopback, nút hiệu ứng,
ghi âm và cửa sổ chữ chạy cho OBS.

- Hướng dẫn sử dụng: [docs/HUONG-DAN.md](docs/HUONG-DAN.md)
- Bản .exe mới nhất: tab **Releases** → `moi-nhat` (GitHub Actions tự dịch mỗi lần có thay đổi).

## Dịch

```
cmake -S . -B build -A x64 -DJUCE_WEBVIEW2_PACKAGE_LOCATION=<thư mục chứa gói NuGet Microsoft.Web.WebView2>
cmake --build build --config Release
```

Thư viện: JUCE 9 (AGPLv3), Rubber Band (GPL), Steinberg ASIO SDK (GPLv3), VST3 SDK (MIT).
Vì vậy mã nguồn dự án này theo AGPLv3. Dùng cá nhân thoải mái; nếu phát hành/bán cần xem lại giấy phép.
