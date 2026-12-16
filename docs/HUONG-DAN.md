# H2 Live Studio – Hướng dẫn sử dụng

Phần mềm hát live: ASIO độ trễ thấp, chạy plugin VST3 (auto-tune, nén, EQ), phát beat đổi tone,
lấy tiếng YouTube, nút hiệu ứng (vỗ tay, cười...), ghi âm và chữ chạy cho OBS / TikTok LIVE Studio.

---------------------------------------------------------------------

## 1. Mở phần mềm

1. Giải nén file zip, chạy **H2 Live Studio.exe**.
2. Nếu Windows hiện "Windows protected your PC": bấm **More info** → **Run anyway**
   (phần mềm tự dịch nên chưa có chữ ký số).

## 2. Chọn card âm thanh (ASIO)

Card ICON Upod Pro hiện trong Windows với tên **USB AUDIO CODEC**. Dùng **ASIO4ALL** để có độ trễ thấp:

1. Bấm **Cài đặt âm thanh**.
2. *Audio device type*: chọn **ASIO**. *Device*: chọn **ASIO4ALL v2**.
3. Bấm **Show control panel** (bảng ASIO4ALL hiện ra), bấm biểu tượng cờ lê (chế độ nâng cao):
   - Chỉ bật **USB AUDIO CODEC** (cả đầu vào và đầu ra), tắt hết thiết bị khác (Realtek, HDMI...).
   - Kéo *ASIO Buffer Size* về **128** hoặc **256**.
4. *Sample rate*: **48000**. *Buffer*: 128 (nếu nghe lẹt xẹt thì tăng lên 256).
5. Dòng trạng thái trên cùng sẽ ghi **ASIO: ASIO4ALL v2 ... trễ ~x ms**.

Không chọn "ASIO Link Pro" (đó là driver ảo của phần mềm khác).

Nút trên card Upod Pro giữ như khi dùng TX Live Studio:
- **+48V**: bật nếu dùng mic condenser (Takstar). Tắt nếu dùng đầu thu mic không dây.
- **Mic with DSP**, **Mixing**, **Direct Out**, **Direct Out + DSP**, **Voice-Over**: **TẮT hết**.
- Điện thoại live: dây live cắm **Stereo Out** (mặt sau). Loa: cắm **HP2** (mặt trước).
- Núm **Master**: chỉnh tiếng sang điện thoại. Núm **HP2**: chỉnh tiếng loa.

Ô **Mic ở cổng 1 / 2** (dưới cùng) chọn mic đang cắm ở cổng nào trên card.

## 3. Cài plugin miễn phí (làm giọng hay như Cubase)

Tải và cài các plugin bản **VST3** (miễn phí):
- **Graillon 3 Free** (auto-tune) – auburnsounds.com
- **TDR Nova** (EQ thông minh, khử xì) và **TDR Kotelnikov** (nén giọng) – tokyodawn.net

Khi cài, để thư mục VST3 mặc định: `C:\Program Files\Common Files\VST3`.

Sau đó trong phần mềm:
1. Bấm **Quét plugin** (đợi dòng trạng thái báo "Đã tìm thấy ... plugin").
2. Bấm **Tự cài plugin miễn phí** → phần mềm tự xếp Graillon → Nova → Kotelnikov.
3. Bấm **Mở** ở dòng Graillon: chọn **Key/Scale** (giọng của bài) và mức chỉnh cao độ.
   Kéo mức chỉnh nhẹ để nghe tự nhiên, kéo mạnh để ra kiểu "robot".

### Tự dò tone bài hát (tự bật/tắt nốt cho auto-tune)

Ô **Tự dò tone bài hát** (ngay dưới tiêu đề plugin): H2 nghe nhạc beat/YouTube khoảng 7–10 giây,
tự đoán tone (ví dụ **Bbm**) và gửi danh sách nốt của tone đó cho plugin auto-tune.
Khi bấm Tone +/-, tone mới cũng được tính lại tự động. Đổi bài (hoặc YouTube chuyển video) là dò lại.

Với **Graillon** cần bật một lần: trong cửa sổ Graillon, phần OPTIONS, bấm nút **→Midi**
(dòng chữ giữa màn hình đổi thành "MIDI In Enabled = yes"). H2 gửi các nốt cho Graillon qua MIDI.

- Dò sai tone: chọn tay tone đúng trong ô đó (H2 vẫn tự cộng/trừ khi đổi tone nhạc).
- Không muốn giới hạn nốt: chọn **Không giới hạn (12 nốt)**.

Muốn dùng plugin khác: bấm vào ô trống của một dòng để chọn, **Bật/Tắt** để so sánh, **X** để gỡ.
Nút **TUNE [3]** bật/tắt cả chuỗi plugin cùng lúc.

## 4. Chỉnh giọng để không bị "oét"

1. Hát **to nhất** của bài và nhìn thanh **MIC** góc trên bên phải: chỉ được lên vàng, không chạm đỏ.
   Đỏ thì vặn **Gain trên card** xuống (đừng chỉnh trong phần mềm trước).
2. Chữ đỏ **QUÁ TO** hiện lên nghĩa là tổng đang vượt ngưỡng: giảm **Âm lượng giọng** hoặc **Tổng**.
3. Giữ **Chống vỡ tiếng** bật.
4. Các núm:
   - **Lọc ồn**: chặn tiếng ồn lúc không hát (càng cao càng chặn mạnh).
   - **Cắt trầm**: bỏ tiếng ù, tiếng phả hơi (80–120 Hz là vừa).
   - **Trầm / Trung / Cao**: chỉnh màu giọng.
   - **Nén giọng**: làm giọng đều, hát nhẹ vẫn rõ (30–50% là vừa; nếu đã dùng Kotelnikov thì giảm còn 10–20%).
   - **Vang, Độ rộng vang, Echo, Thời gian echo, Lặp echo**: hiệu ứng karaoke. Nút **VANG [2]** bật/tắt nhanh.
   Nhấp đúp vào núm để về mặc định.

## 5. Nhạc beat

- Tab **Nhạc beat** → **+ Thêm bài** (mp3, wav, flac, m4a...). Nhấp đúp để phát.
- **Tone nhạc + / -** (hoặc phím `[` `]`): nâng/hạ tone, không đổi tốc độ.
- **Âm lượng nhạc** ở dưới cùng.

## 6. Hát theo YouTube

1. Cài **VB-Audio Virtual Cable** (miễn phí, vb-audio.com), khởi động lại máy.
2. Windows: chuột phải biểu tượng loa → Sound settings → chọn **CABLE Input** làm loa mặc định.
3. Trong phần mềm, tab **YouTube**: ô thiết bị chọn **CABLE Input**, bấm **Đưa tiếng YouTube vào phần mềm**.
4. Tìm bài, bấm phát. Tiếng YouTube đi qua phần mềm → nâng/hạ tone được, ra loa và điện thoại cùng giọng hát.

Lưu ý: khi bật chế độ này, mọi âm thanh khác của Windows cũng đi qua phần mềm.
Khi không hát nữa, đổi loa mặc định của Windows về như cũ.

## 7. Nút hiệu ứng (vỗ tay, cười...)

- 6 nút hiệu ứng (phím **4 → 9**). Lần đầu bấm vào nút trống để **chọn file âm thanh** của bạn.
- Đã gán rồi: bấm để phát. **Chuột phải** để đổi file / xoá. Phím **Esc** dừng mọi hiệu ứng.

## 8. Chữ chạy trên live (khi live từ máy tính)

1. Tab **Chữ chạy**: gõ nội dung, chọn cỡ chữ, tốc độ, màu → **Mở cửa sổ chữ chạy**.
2. Trong OBS / TikTok LIVE Studio: thêm nguồn **Window Capture**, chọn cửa sổ **H2 Chu chay**,
   thêm bộ lọc **Chroma Key** (màu xanh lá) để xoá nền.

Live bằng camera điện thoại thì không chèn chữ được (máy tính không can thiệp vào hình của điện thoại).

## 9. Ghi âm

Nút **Ghi âm** ghi lại đúng tiếng đang ra loa/điện thoại (giọng + nhạc + hiệu ứng),
lưu ở `Tài liệu\H2 Live Studio\Thu am`.

## 10. Phím tắt

| Phím | Tác dụng |
|---|---|
| 1 | Bật/tắt MIC |
| 2 | Bật/tắt VANG (reverb + echo) |
| 3 | Bật/tắt TUNE (chuỗi plugin) |
| 4–9 | Phát nút hiệu ứng |
| [ / ] | Hạ / nâng tone nhạc |
| Space | Phát / tạm dừng nhạc |
| Esc | Dừng hiệu ứng |

## 11. Lỗi thường gặp

- **Không có tiếng**: xem dòng trạng thái có đúng ASIO4ALL không; trong bảng ASIO4ALL đã bật USB AUDIO CODEC chưa;
  nút **MIC** có đang xanh không; dây USB của card có lỏng không.
- **Lẹt xẹt**: tăng buffer lên 256; đóng bớt phần mềm nặng; cắm card vào cổng USB phía sau thùng máy.
- **Nghe 2 giọng chồng nhau**: trên card còn nút **Direct Out** đang bật.
- **Hú**: quay mic ra xa loa, giảm âm lượng loa (núm HP2).
- Cài đặt được lưu tự động; lần sau mở lên là như cũ.
