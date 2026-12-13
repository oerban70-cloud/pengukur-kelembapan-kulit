# Pengukur Kelembapan Kulit — ESP32 + Sensor Kulit Analog + OLED SSD1306

Kulitmu kering atau berminyak, tapi kamu tidak tahu? Alat kecil ini
menempel di kulitmu dan langsung membaca kelembapannya. Dua elektroda
sensor kelembapan kulit mengukur konduktansi kulitmu — makin lembap
kulit, makin tinggi konduktansinya, makin tinggi tegangan keluarannya.
ESP32 membaca tegangan itu sebagai angka ADC, lalu menampilkannya di
OLED beserta persentase kelembapan relatif dan kategorinya (KERING,
NORMAL, BERMINYAK). Begitu angkanya di bawah ambang kering, layar
berkedip memberi peringatan "KULIT KERING!".

Video Short (60 detik): https://youtube.com/shorts/InKK2CfHvdU

## Cara kerja

1. Dua elektroda sensor kelembapan kulit ditempel di permukaan kulit
   (misalnya punggung tangan). Sensor mengukur konduktansi kulit dan
   mengeluarkan tegangan analog yang naik mengikuti kelembapan kulit.
2. ESP32 membaca tegangan itu lewat ADC 12-bit di GPIO34 tiap 100 ms,
   merata-ratakan 10 sampel terakhir, lalu mengubahnya jadi persentase
   kelembapan relatif (0–100% dari ADC/4095).
3. Hasil tampil di OLED SSD1306 128x64 I2C: nilai ADC, persentase
   kelembapan, dan kategori besar — KERING (di bawah 1200), NORMAL
   (1200–2500), atau BERMINYAK (di atas 2500).
4. Saat kulit KERING, layar berkedip menampilkan peringatan
   "KULIT KERING!" tiap 500 ms — tandanya kulitmu butuh pelembap.
5. Nilai, persentase, dan kategori juga dikirim ke Serial Monitor
   tiap 1 detik (baud 115200).

CATATAN KALIBRASI: ambang 1200 dan 2500 adalah KALIBRASI AWAL, bukan
standar baku. Sensor kelembapan kulit murah tidak punya standar
kalibrasi baku, dan nilai ADC sangat bergantung pada jenis kulit,
kelembapan ruangan, tekanan elektroda, dan suhu. Uji di kulitmu sendiri
lalu sesuaikan `AMBANG_KERING` dan `AMBANG_BERMINYAK` di sketch sampai
kategorinya cocok dengan kondisi kulitmu.

CATATAN KEJUJURAN ANGKA: angka ADC dan persentase di sini adalah
indikator RELATIF untuk memantau kondisi kulitmu dari hari ke hari:
bandingkan angkamu hari ini dengan angkamu kemarin, bukan dengan
orang lain.

PERHATIAN: alat ini hanya untuk edukasi dan pemantauan kondisi kulit,
BUKAN alat medis dan BUKAN untuk diagnosis. Kalau ada keluhan kulit,
periksa ke tenaga medis.

## Wiring

| Komponen | Pin modul | ESP32 |
| --- | --- | --- |
| Sensor kelembapan kulit VCC | VCC | 3V3 |
| Sensor kelembapan kulit GND | GND | GND |
| Sensor kelembapan kulit AO | AO | GPIO34 (ADC1_CH6) |
| OLED SSD1306 VCC | VCC | 3V3 |
| OLED SSD1306 GND | GND | GND |
| OLED SSD1306 SDA | SDA | GPIO21 |
| OLED SSD1306 SCL | SCL | GPIO22 |
| ESP32 | USB | Adaptor USB 5V |

OLED SSD1306 128x64 alamat I2C 0x3C. Sensor kelembapan kulit tidak
butuh library khusus: keluarannya tegangan analog biasa, dibaca
langsung dengan `analogRead`.

## Konfigurasi

Di `PengukurKelembapanKulit/PengukurKelembapanKulit.ino`:

- `AMBANG_KERING` (1200) / `AMBANG_BERMINYAK` (2500) — batas kategori
  KERING dan BERMINYAK; sesuaikan dengan kulitmu (lihat catatan
  kalibrasi di atas).
- `JUMLAH_RATA_RATA` (10) / `INTERVAL_BACA_MS` (100) — rata-rata
  bergerak 10 sampel, baca ADC tiap 100 ms.
- `INTERVAL_OLED_MS` (500) — perbarui OLED tiap 500 ms.
- `INTERVAL_SERIAL_MS` (1000) — print Serial tiap 1 detik.
- `INTERVAL_KEDIP_MS` (500) — periode kedip peringatan "KULIT KERING!".

## Komponen

- ESP32 DevKit
- Sensor kelembapan kulit modul analog (2 elektroda, output AO)
- OLED SSD1306 128x64 I2C (alamat 0x3C)
- Adaptor USB 5V untuk ESP32

## Compile (terverifikasi)

Terverifikasi 13 Des 2026 dengan `arduino-cli` 1.6.0, ESP32 core 4.0.0:

```sh
arduino-cli compile --fqbn esp32:esp32:esp32 PengukurKelembapanKulit
```

- Sketch memakai 336.101 byte (25%) dari program storage (maks. 1.310.720 byte).
- Variabel global memakai 24.912 byte (7%) dari dynamic memory (maks. 327.680 byte).

## Library

Pasang lewat Arduino Library Manager (Sketch > Include Library >
Manage Libraries), atau lewat arduino-cli:

```
arduino-cli lib install "Adafruit SSD1306"
arduino-cli lib install "Adafruit GFX Library"
```

- Adafruit SSD1306 2.5.18
- Adafruit GFX Library 2.0.0
- Adafruit BusIO 1.17.4 (dependensi SSD1306)
- Adafruit Unified Sensor 1.1.15
