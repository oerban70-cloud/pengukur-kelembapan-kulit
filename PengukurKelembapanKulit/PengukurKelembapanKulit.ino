/*
 * Video YouTube (Short): https://youtube.com/shorts/InKK2CfHvdU
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

// PengukurKelembapanKulit — Pengukur kelembapan kulit (ESP32 + sensor kulit analog)
// ---------------------------------------------------------------------------
// Tempelkan dua elektroda sensor kelembapan kulit di permukaan kulit.
// Sensor mengukur konduktansi kulit: makin lembap kulit, makin tinggi
// konduktansinya, makin tinggi tegangan keluaran analog (AO) sensor.
// ESP32 membaca tegangan itu lewat ADC 12-bit, mengubahnya jadi angka
// (0-4095) dan persentase kelembapan relatif, lalu menampilkannya di OLED
// SSD1306 128x64 beserta kategorinya: KERING, NORMAL, atau BERMINYAK.
// Saat kulit KERING, layar berkedip menampilkan peringatan "KULIT KERING!".
//
// CATATAN KALIBRASI (PENTING): ambang KERING/NORMAL/BERMINYAK di bawah ini
// adalah KALIBRASI AWAL, bukan standar baku. Sensor kelembapan kulit murah
// tidak punya standar kalibrasi baku, dan nilai ADC sangat bergantung pada
// jenis kulit, kelembapan ruangan, tekanan elektroda, dan suhu. Uji di
// kulitmu sendiri lalu sesuaikan AMBANG_KERING dan AMBANG_BERMINYAK sampai
// kategorinya cocok dengan kondisi kulitmu. Angka ADC dan persentase di
// sini adalah indikator RELATIF untuk memantau kondisi kulitmu dari hari
// ke hari: bandingkan angkamu hari ini dengan angkamu kemarin, bukan
// dengan orang lain.
//
// PERHATIAN: alat ini hanya untuk edukasi dan pemantauan kondisi kulit,
// BUKAN alat medis dan BUKAN untuk diagnosis. Kalau ada keluhan kulit,
// periksa ke tenaga medis.
//
// Cara pakai: nyalakan alat, tempel kedua elektroda di kulit (misalnya
// punggung tangan), lalu baca angka dan kategorinya di OLED.
//
// Wiring (lihat README.md):
//   Sensor kelembapan kulit  VCC -> 3V3, GND -> GND, AO -> GPIO34 (ADC1_CH6)
//   OLED SSD1306 128x64 I2C  VCC -> 3V3, GND -> GND,
//                             SDA -> GPIO21, SCL -> GPIO22, alamat 0x3C
//   ESP32 dicatu USB 5V.
//
// Library yang dipakai:
//   Adafruit SSD1306 (versi 2.x, kompatibel ESP32 core 4.x)
//   Adafruit GFX Library
//   Adafruit BusIO (dependensi SSD1306)
// ---------------------------------------------------------------------------

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ------------------------- Konfigurasi -------------------------------------
// Pin sensor dan I2C.
constexpr uint8_t PIN_SENSOR = 34;  // AO sensor -> ADC1 channel 6 (input only)
constexpr uint8_t PIN_SDA    = 21;  // SDA: OLED I2C
constexpr uint8_t PIN_SCL    = 22;  // SCL: OLED I2C

// OLED SSD1306 128x64, alamat I2C 0x3C.
constexpr uint8_t  ALAMAT_OLED_I2C = 0x3C;
constexpr uint8_t  LEBAR_OLED      = 128;
constexpr uint8_t  TINGGI_OLED     = 64;
constexpr int8_t   PIN_RESET_OLED  = -1;  // OLED tanpa pin reset terpisah

// ADC ESP32 12-bit dan referensi tegangan (aten 11 dB -> 0-3,3 V).
constexpr uint16_t ADC_MAKSIMAL = 4095;

// Ambang kategori kelembapan (ADC, kalibrasi awal — lihat catatan di atas).
//   di bawah AMBANG_KERING   = KERING
//   AMBANG_KERING s.d. AMBANG_BERMINYAK = NORMAL
//   di atas AMBANG_BERMINYAK = BERMINYAK
constexpr uint16_t AMBANG_KERING    = 1200;
constexpr uint16_t AMBANG_BERMINYAK = 2500;

// Pengambilan sampel dan tampilan.
constexpr uint8_t  JUMLAH_RATA_RATA      = 10;    // rata-rata bergerak 10 sampel
constexpr uint32_t INTERVAL_BACA_MS      = 100;   // baca ADC tiap 100 ms
constexpr uint32_t INTERVAL_OLED_MS      = 500;   // perbarui OLED tiap 500 ms
constexpr uint32_t INTERVAL_SERIAL_MS    = 1000;  // print Serial tiap 1 detik
constexpr uint32_t INTERVAL_KEDIP_MS     = 500;   // periode kedip peringatan KERING
constexpr uint32_t BAUD_SERIAL           = 115200;
constexpr uint8_t  PERSEN_MAKSIMAL       = 100;   // persentase kelembapan 0-100%

// ------------------------- Objek global ------------------------------------
Adafruit_SSD1306 oled(LEBAR_OLED, TINGGI_OLED, &Wire, PIN_RESET_OLED);

uint16_t sampelTerakhir[JUMLAH_RATA_RATA] = {0};  // buffer rata-rata bergerak
uint8_t  indeksSampel = 0;                        // posisi tulis buffer
uint16_t nilaiAdc = 0;                            // nilai ADC (dirata-rata)
uint8_t  persenKelembapan = 0;                     // kelembapan relatif 0-100%
uint32_t waktuBacaTerakhir = 0;                   // millis() baca ADC terakhir
uint32_t waktuOledTerakhir = 0;                   // millis() update OLED terakhir
uint32_t waktuSerialTerakhir = 0;                 // millis() print Serial terakhir
uint32_t waktuKedipTerakhir = 0;                  // millis() toggle kedip terakhir
bool     tampilPeringatan = true;                 // status kedip peringatan KERING

// ------------------------- Fungsi bantu ------------------------------------
// Kategori kelembapan: 0 = KERING, 1 = NORMAL, 2 = BERMINYAK.
uint8_t klasifikasiKulit(uint16_t adc) {
  if (adc < AMBANG_KERING) return 0;
  if (adc <= AMBANG_BERMINYAK) return 1;
  return 2;
}

const char* namaKategori(uint8_t kategori) {
  switch (kategori) {
    case 0: return "KERING";
    case 1: return "NORMAL";
    case 2: return "BERMINYAK";
    default: return "-";
  }
}

// Baca satu sampel ADC mentah (0-4095) dari sensor kulit.
uint16_t bacaSensor() {
  return (uint16_t)analogRead(PIN_SENSOR);
}

// Rata-rata 10 sampel terakhir di buffer.
uint16_t rataRataSampel() {
  uint32_t jumlah = 0;
  for (uint8_t i = 0; i < JUMLAH_RATA_RATA; i++) jumlah += sampelTerakhir[i];
  return (uint16_t)(jumlah / JUMLAH_RATA_RATA);
}

// Ubah nilai ADC (0-4095) jadi persentase kelembapan relatif (0-100%).
uint8_t adcKePersen(uint16_t adc) {
  return (uint8_t)((uint32_t)adc * PERSEN_MAKSIMAL / ADC_MAKSIMAL);
}

// Tampilkan nilai ADC, persentase, kategori, dan peringatan KERING di OLED.
void tampilkanOled(uint16_t adc, uint8_t persen, uint8_t kategori) {
  char baris[24];
  oled.clearDisplay();

  // Judul.
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.print("Kelembapan Kulit");

  // Nilai ADC dan persentase.
  snprintf(baris, sizeof(baris), "ADC: %u", adc);
  oled.setCursor(0, 12);
  oled.print(baris);
  snprintf(baris, sizeof(baris), "Lembap: %u%%", persen);
  oled.setCursor(0, 22);
  oled.print(baris);

  // Kategori besar.
  oled.setTextSize(2);
  oled.setCursor(0, 34);
  oled.print(namaKategori(kategori));

  // Peringatan berkedip saat KERING (hanya saat fase kedip menyala).
  if (kategori == 0 && tampilPeringatan) {
    oled.setTextSize(1);
    oled.setCursor(0, 54);
    oled.print("KULIT KERING!");
  }

  oled.display();
}

// Print nilai, persentase, dan kategori ke Serial Monitor.
void cetakSerial(uint16_t adc, uint8_t persen, uint8_t kategori) {
  Serial.print("ADC: ");
  Serial.print(adc);
  Serial.print(" (");
  Serial.print(persen);
  Serial.print("%, ");
  Serial.print(namaKategori(kategori));
  Serial.println(")");
}

// ------------------------- setup / loop ------------------------------------
void setup() {
  Serial.begin(BAUD_SERIAL);
  analogReadResolution(12);        // ADC 12-bit (0-4095)
  analogSetAttenuation(ADC_11db);  // rentang 0-3,3 V
  pinMode(PIN_SENSOR, INPUT);

  Wire.begin(PIN_SDA, PIN_SCL);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, ALAMAT_OLED_I2C)) {
    Serial.println("OLED SSD1306 tidak ditemukan! Periksa wiring I2C.");
    while (true) delay(1000);  // berhenti: tanpa layar alat tak berguna
  }
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.print("Pengukur");
  oled.setCursor(0, 10);
  oled.print("Kelembapan Kulit");
  oled.display();
  delay(1500);
  oled.clearDisplay();
  oled.display();

  Serial.println("Pengukur kelembapan kulit siap.");
  Serial.println("Tempel kedua elektroda di kulit.");
}

void loop() {
  uint32_t sekarang = millis();

  // Baca ADC tiap 100 ms, simpan di buffer rata-rata bergerak.
  if (sekarang - waktuBacaTerakhir >= INTERVAL_BACA_MS) {
    waktuBacaTerakhir = sekarang;
    sampelTerakhir[indeksSampel] = bacaSensor();
    indeksSampel = (indeksSampel + 1) % JUMLAH_RATA_RATA;
    nilaiAdc = rataRataSampel();
    persenKelembapan = adcKePersen(nilaiAdc);
  }

  uint8_t kategori = klasifikasiKulit(nilaiAdc);

  // Toggle fase kedip peringatan KERING tiap 500 ms.
  if (kategori == 0 && sekarang - waktuKedipTerakhir >= INTERVAL_KEDIP_MS) {
    waktuKedipTerakhir = sekarang;
    tampilPeringatan = !tampilPeringatan;
  }

  // Perbarui OLED tiap 500 ms.
  if (sekarang - waktuOledTerakhir >= INTERVAL_OLED_MS) {
    waktuOledTerakhir = sekarang;
    tampilkanOled(nilaiAdc, persenKelembapan, kategori);
  }

  // Print Serial tiap 1 detik.
  if (sekarang - waktuSerialTerakhir >= INTERVAL_SERIAL_MS) {
    waktuSerialTerakhir = sekarang;
    cetakSerial(nilaiAdc, persenKelembapan, kategori);
  }
}
