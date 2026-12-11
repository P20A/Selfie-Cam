#include <Arduino.h>
#include <SPI.h>
#include <FS.h>
#include <SD_MMC.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include "esp_camera.h"

#include <Adafruit_GFX.h>
#include <Adafruit_GC9A01A.h>

// ============================================================
// TFT PINS
// ============================================================

#define TFT_SCLK  1
#define TFT_MOSI  2
#define TFT_DC    42
#define TFT_CS    41
#define TFT_RST   45

SPIClass *displaySPI = &SPI;

Adafruit_GC9A01A tft(
  displaySPI,
  TFT_DC,
  TFT_CS,
  TFT_RST
);

// ============================================================
// CAMERA PINS
// ============================================================

#define PWDN_GPIO_NUM    -1
#define RESET_GPIO_NUM   -1
#define XCLK_GPIO_NUM    15
#define SIOD_GPIO_NUM     4
#define SIOC_GPIO_NUM     5

#define Y9_GPIO_NUM      16
#define Y8_GPIO_NUM      17
#define Y7_GPIO_NUM      18
#define Y6_GPIO_NUM      12
#define Y5_GPIO_NUM      10
#define Y4_GPIO_NUM       8
#define Y3_GPIO_NUM       9
#define Y2_GPIO_NUM      11

#define VSYNC_GPIO_NUM    6
#define HREF_GPIO_NUM     7
#define PCLK_GPIO_NUM    13

// ============================================================
// CAMERA / DISPLAY SIZE
// ============================================================

#define CAMERA_WIDTH   320
#define CAMERA_HEIGHT  240

#define DISPLAY_WIDTH  240
#define DISPLAY_HEIGHT 240

#define CROP_X ((CAMERA_WIDTH - DISPLAY_WIDTH) / 2)

// ============================================================
// BUTTON
// ============================================================

#define BUTTON_PIN 21

// ============================================================
// SD MMC PINS
// ============================================================

#define SD_CLK 39
#define SD_CMD 38
#define SD_D0  40

// ============================================================
// PERSISTENT FRAME COUNTER
// ============================================================

// ESP32 internal non-volatile storage
Preferences preferences;

#define PREF_NAMESPACE "camera"
#define PREF_NEXT_FRAME "nextFrame"

int nextFrameNumber = 1;


// ============================================================
// WIFI HOTSPOT + WEB SERVER
// ============================================================

const char *AP_SSID = "ESP32-Camera";
const char *AP_PASSWORD = "Camera123";

WebServer server(80);

IPAddress local_IP(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

bool wifiReady = false;

// ============================================================
// SD CARD LIST
// ============================================================

void listSDCard()
{
  Serial.println();
  Serial.println("================================");
  Serial.println("SD CARD CONTENTS");
  Serial.println("================================");

  File root = SD_MMC.open("/");

  if (!root)
  {
    Serial.println("Failed to open SD root.");
    return;
  }

  File file = root.openNextFile();

  while (file)
  {
    if (file.isDirectory())
    {
      Serial.print(file.name());
      Serial.println("  <DIR>");
    }
    else
    {
      Serial.print(file.name());
      Serial.print("  ");
      Serial.print(file.size());
      Serial.println(" bytes");
    }

    file.close();
    file = root.openNextFile();
  }

  root.close();

  Serial.println("================================");
}

// ============================================================
// FIND HIGHEST FRAME NUMBER ON SD CARD
// ============================================================

int findHighestSDFrameNumber()
{
  int highest = 0;

  File root = SD_MMC.open("/");

  if (!root)
  {
    return 0;
  }

  File file = root.openNextFile();

  while (file)
  {
    if (!file.isDirectory())
    {
      String name = file.name();

      // Look for:
      // frame_0001.bmp
      if (name.startsWith("/frame_") &&
          name.endsWith(".bmp"))
      {
        String numberString =
          name.substring(7, name.length() - 4);

        int number =
          numberString.toInt();

        if (number > highest)
        {
          highest = number;
        }
      }
    }

    file.close();
    file = root.openNextFile();
  }

  root.close();

  return highest;
}

// ============================================================
// LOAD PERSISTENT FRAME NUMBER
// ============================================================

void loadFrameNumber()
{
  Serial.println();
  Serial.println("================================");
  Serial.println("FRAME COUNTER");
  Serial.println("================================");

  // Open NVS namespace
  preferences.begin(
    PREF_NAMESPACE,
    false
  );

  // Read saved next-frame number
  int storedNext =
    preferences.getUInt(
      PREF_NEXT_FRAME,
      1
    );

  // Safety check
  if (storedNext < 1)
  {
    storedNext = 1;
  }

  // ----------------------------------------------------------
  // Also inspect SD card
  //
  // This protects against a situation where:
  //
  // NVS says frame 3
  // but SD contains frame 10
  // ----------------------------------------------------------

  int highestSD =
    findHighestSDFrameNumber();

  int nextFromSD =
    highestSD + 1;

  // Use whichever is higher
  if (nextFromSD > storedNext)
  {
    nextFrameNumber = nextFromSD;
  }
  else
  {
    nextFrameNumber = storedNext;
  }

  // Store the corrected value
  preferences.putUInt(
    PREF_NEXT_FRAME,
    nextFrameNumber
  );

  Serial.print("NVS next frame: ");
  Serial.println(storedNext);

  Serial.print("Highest SD frame: ");
  Serial.println(highestSD);

  Serial.print("Next frame number: ");
  Serial.println(nextFrameNumber);

  Serial.println("================================");
}

// ============================================================
// RESERVE NEXT FRAME NUMBER
// ============================================================
//
// IMPORTANT:
//
// We increment NVS BEFORE writing the file.
//
// Example:
//
// Current number = 5
//
// NVS is immediately changed to 6
//
// Then we write frame_0005.bmp
//
// If power is suddenly lost during the write,
// frame_0005 will never be reused.
//
// The worst case is simply a skipped number.
//
// ============================================================

int reserveFrameNumber()
{
  int reservedNumber =
    nextFrameNumber;

  nextFrameNumber++;

  preferences.putUInt(
    PREF_NEXT_FRAME,
    nextFrameNumber
  );

  Serial.print("Reserved frame number: ");
  Serial.println(reservedNumber);

  Serial.print("Next persistent number: ");
  Serial.println(nextFrameNumber);

  return reservedNumber;
}

// ============================================================
// WRITE 16-BIT LITTLE-ENDIAN
// ============================================================

void write16(File &file, uint16_t value)
{
  file.write(value & 0xFF);
  file.write((value >> 8) & 0xFF);
}

// ============================================================
// WRITE 32-BIT LITTLE-ENDIAN
// ============================================================

void write32(File &file, uint32_t value)
{
  file.write(value & 0xFF);
  file.write((value >> 8) & 0xFF);
  file.write((value >> 16) & 0xFF);
  file.write((value >> 24) & 0xFF);
}

// ============================================================
// SD READ-BACK DIAGNOSTIC
// ============================================================

void readBackDiagnostic(const char *filename)
{
  Serial.println();
  Serial.println("--------------------------------");
  Serial.println("SD READ-BACK DIAGNOSTIC");
  Serial.println("--------------------------------");

  File file =
    SD_MMC.open(filename, FILE_READ);

  if (!file)
  {
    Serial.println(
      "ERROR: Could not reopen saved file!"
    );

    Serial.println("--------------------------------");

    return;
  }

  size_t fileSize =
    file.size();

  Serial.print("Read-back filename: ");
  Serial.println(filename);

  Serial.print("Read-back size: ");
  Serial.print(fileSize);
  Serial.println(" bytes");

  // ----------------------------------------------------------
  // First 16 bytes of BMP
  // ----------------------------------------------------------

  uint8_t header[16];

  file.seek(0);

  size_t headerRead =
    file.read(header, 16);

  Serial.print("First 16 BMP bytes: ");

  for (int i = 0; i < headerRead; i++)
  {
    if (header[i] < 0x10)
      Serial.print("0");

    Serial.print(
      header[i],
      HEX
    );

    Serial.print(" ");
  }

  Serial.println();

  // ----------------------------------------------------------
  // First 16 bytes of pixel data
  //
  // BMP pixel data starts at byte 54
  // ----------------------------------------------------------

  uint8_t pixels[16];

  file.seek(54);

  size_t pixelRead =
    file.read(pixels, 16);

  Serial.print("First 16 pixel bytes: ");

  for (int i = 0; i < pixelRead; i++)
  {
    if (pixels[i] < 0x10)
      Serial.print("0");

    Serial.print(
      pixels[i],
      HEX
    );

    Serial.print(" ");
  }

  Serial.println();

  // ----------------------------------------------------------
  // Calculate checksum
  // ----------------------------------------------------------

  file.seek(54);

  uint32_t checksum = 0;

  uint8_t buffer[512];

  while (file.available())
  {
    int bytesRead =
      file.read(
        buffer,
        sizeof(buffer)
      );

    if (bytesRead <= 0)
      break;

    for (int i = 0; i < bytesRead; i++)
    {
      checksum += buffer[i];
    }
  }

  Serial.print("Pixel data checksum: ");
  Serial.println(checksum);

  file.close();

  Serial.println("--------------------------------");
  Serial.println("READ-BACK COMPLETE");
  Serial.println("--------------------------------");
}

// ============================================================
// SAVE CAMERA FRAME AS 24-BIT BMP
// ============================================================

bool saveFrameBMP(camera_fb_t *fb)
{
  Serial.println();
  Serial.println("===============================");
  Serial.println("SAVING PHOTO");
  Serial.println("===============================");

  // ----------------------------------------------------------
  // Reserve a unique number
  // ----------------------------------------------------------

  int frameNumber =
    reserveFrameNumber();

  char filename[32];

  sprintf(
    filename,
    "/frame_%04d.bmp",
    frameNumber
  );

  Serial.print("Filename: ");
  Serial.println(filename);

  // ----------------------------------------------------------
  // CAMERA DEBUG
  // ----------------------------------------------------------

  Serial.print("First 16 camera bytes: ");

  for (int i = 0; i < 16; i++)
  {
    if (fb->buf[i] < 0x10)
      Serial.print("0");

    Serial.print(
      fb->buf[i],
      HEX
    );

    Serial.print(" ");
  }

  Serial.println();

  // ----------------------------------------------------------
  // BMP PARAMETERS
  // ----------------------------------------------------------

  const uint32_t width = 240;
  const uint32_t height = 240;

  const uint32_t bytesPerPixel = 3;

  const uint32_t rowSize =
    width * bytesPerPixel;

  const uint32_t pixelDataSize =
    rowSize * height;

  const uint32_t fileSize =
    54 + pixelDataSize;

  // Expected:
  //
  // 54 + (240 * 240 * 3)
  //
  // = 172854 bytes

  // ----------------------------------------------------------
  // CREATE FILE
  // ----------------------------------------------------------

  File file =
    SD_MMC.open(
      filename,
      FILE_WRITE
    );

  if (!file)
  {
    Serial.println(
      "ERROR: Failed to create BMP file!"
    );

    return false;
  }

  // ----------------------------------------------------------
  // BMP HEADER
  // ----------------------------------------------------------

  // Signature
  file.write('B');
  file.write('M');

  // File size
  write32(
    file,
    fileSize
  );

  // Reserved
  write16(file, 0);
  write16(file, 0);

  // Pixel data offset
  write32(file, 54);

  // DIB header size
  write32(file, 40);

  // Width
  write32(file, width);

  // Height
  write32(file, height);

  // Planes
  write16(file, 1);

  // Bits per pixel
  write16(file, 24);

  // Compression
  write32(file, 0);

  // Image size
  write32(
    file,
    pixelDataSize
  );

  // X pixels per meter
  write32(file, 0);

  // Y pixels per meter
  write32(file, 0);

  // Colors used
  write32(file, 0);

  // Important colors
  write32(file, 0);

  // ----------------------------------------------------------
  // WRITE PIXELS
  // ----------------------------------------------------------

  uint8_t *buffer =
    fb->buf;

  const int cropX = 40;

  for (int y = height - 1; y >= 0; y--)
  {
    for (int x = 0; x < width; x++)
    {
      int cameraX =
        x + cropX;

      int index =
        (y * CAMERA_WIDTH + cameraX) * 2;

      // ------------------------------------------------------
      // KEEP THIS EXACT CONVERSION
      // Your colors are correct with this.
      // ------------------------------------------------------

      uint8_t byte0 =
        buffer[index];

      uint8_t byte1 =
        buffer[index + 1];

      uint16_t pixel =
        ((uint16_t)byte0 << 8) |
        byte1;

      uint8_t r =
        ((pixel >> 11) & 0x1F)
        * 255 / 31;

      uint8_t g =
        ((pixel >> 5) & 0x3F)
        * 255 / 63;

      uint8_t b =
        (pixel & 0x1F)
        * 255 / 31;

      // BMP = BGR
      file.write(b);
      file.write(g);
      file.write(r);
    }
  }

  // ----------------------------------------------------------
  // FLUSH + CLOSE
  // ----------------------------------------------------------

  file.flush();

  delay(50);

  file.close();

  delay(100);

  // ----------------------------------------------------------
  // CHECK FILE SIZE
  // ----------------------------------------------------------

  File checkFile =
    SD_MMC.open(
      filename,
      FILE_READ
    );

  if (!checkFile)
  {
    Serial.println(
      "ERROR: Could not reopen saved file!"
    );

    return false;
  }

  size_t savedSize =
    checkFile.size();

  Serial.print("Saved size: ");
  Serial.print(savedSize);
  Serial.println(" bytes");

  checkFile.close();

  // ----------------------------------------------------------
  // VERIFY SIZE
  // ----------------------------------------------------------

  if (savedSize != fileSize)
  {
    Serial.println(
      "ERROR: FILE SIZE IS WRONG!"
    );

    return false;
  }

  Serial.println(
    "File size is correct."
  );

  // ----------------------------------------------------------
  // READ-BACK DIAGNOSTIC
  // ----------------------------------------------------------

  readBackDiagnostic(filename);

  // ----------------------------------------------------------
  // SUCCESS
  // ----------------------------------------------------------

  Serial.println(
    "PHOTO SAVED SUCCESSFULLY!"
  );

  Serial.println(
    "==============================="
  );

  return true;
}


// ============================================================
// PHOTO GALLERY - FILE NAME VALIDATION
// ============================================================

bool isValidPhotoName(String name)
{
  // Accept only names like frame_0001.bmp.
  // No directory paths or other files are allowed.

  if (name.startsWith("/"))
    name.remove(0, 1);

  if (!name.startsWith("frame_") || !name.endsWith(".bmp"))
    return false;

  String number = name.substring(6, name.length() - 4);

  if (number.length() == 0)
    return false;

  for (int i = 0; i < number.length(); i++)
  {
    if (!isDigit(number[i]))
      return false;
  }

  return true;
}

// ============================================================
// PHOTO GALLERY - MAIN WEB PAGE
// ============================================================

void handleGallery()
{
  Serial.println("WEB: Gallery page requested.");

  static const char page[] = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#101114">
  <title>ESP32 Camera Gallery</title>
  <style>
    *{box-sizing:border-box}
    body{margin:0;padding:20px;background:#101114;color:#fff;font-family:Arial,sans-serif}
    .container{max-width:1000px;margin:auto}
    header{padding:20px 0;border-bottom:1px solid #303238;margin-bottom:25px}
    h1{margin:0;font-size:25px}
    h2{margin-bottom:8px}
    .subtitle{color:#999;margin-top:8px}
    .status{display:inline-block;background:#163c2a;color:#6ee7a0;padding:7px 12px;border-radius:20px;font-size:12px;margin-top:15px}
    .toolbar{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;margin:18px 0}
    .count{color:#aaa;font-size:13px}
    button{border:0;background:#d9f36a;color:#151515;padding:10px 14px;border-radius:8px;font-weight:bold;cursor:pointer}
    button:disabled{opacity:.55;cursor:wait}
    .wipe{background:#a83232;color:#fff}
    .gallery{display:grid;grid-template-columns:repeat(auto-fill,minmax(190px,1fr));gap:16px}
    .card{background:#1c1e23;border:1px solid #303238;border-radius:13px;padding:12px;overflow:hidden}
    .photo{display:block;width:100%;aspect-ratio:1;object-fit:contain;background:#08090b;border-radius:8px}
    .filename{font-size:13px;margin:12px 0;color:#ddd;overflow-wrap:anywhere}
    .download{display:block;text-align:center;background:#d9f36a;color:#151515;text-decoration:none;padding:11px;border-radius:8px;font-weight:bold;font-size:13px}
    .empty{color:#999;padding:35px 10px;text-align:center;background:#1c1e23;border-radius:12px;grid-column:1/-1}
    footer{color:#777;font-size:12px;text-align:center;margin-top:40px;padding:20px}
  </style>
</head>
<body>
  <div class="container">
    <header>
      <h1>ESP32 Camera</h1>
      <div class="subtitle">Your personal photo gallery</div>
      <div class="status">● Camera is online</div>
    </header>

    <h2>Your Photos</h2>
    <div class="subtitle">Photos stored on your SD card</div>

    <div class="toolbar">
      <div class="count" id="count">Checking SD card...</div>
      <div style="display:flex;gap:8px;flex-wrap:wrap">
        <button onclick="loadPhotos()">Refresh gallery</button>
        <button class="wipe" id="wipeButton" onclick="wipePhotos()">Wipe photos &amp; reset counter</button>
      </div>
    </div>

    <div class="gallery" id="gallery">
      <div class="empty">Loading photos...</div>
    </div>

    <footer>ESP32-S3 Camera System<br>Photos are stored locally on your SD card.</footer>
  </div>

<script>
let previousNames = null;

async function loadPhotos(){
  const count = document.getElementById('count');
  try {
    const response = await fetch('/photos?ts=' + Date.now(), {cache:'no-store'});
    if(!response.ok) throw new Error('HTTP ' + response.status);
    const data = await response.json();
    const photos = data.photos || [];
    count.textContent = photos.length + (photos.length === 1 ? ' photo stored' : ' photos stored');

    const names = photos.map(p => p.name).join('|');
    if(names === previousNames) return;
    previousNames = names;

    const gallery = document.getElementById('gallery');
    if(photos.length === 0){
      gallery.innerHTML = '<div class="empty"><h3>No photos yet</h3><p>Press the camera button to take your first photo.</p></div>';
      return;
    }

    gallery.innerHTML = photos.map(p => {
      const file = encodeURIComponent(p.name);
      const sizeKB = Math.round(p.size / 1024);
      return `<div class="card">
        <a href="/view?file=${file}" target="_blank">
          <img class="photo" loading="lazy" src="/view?file=${file}" alt="${p.name}">
        </a>
        <div class="filename">${p.name} · ${sizeKB} KB</div>
        <a class="download" href="/download?file=${file}">Download Photo ↓</a>
      </div>`;
    }).join('');
  } catch(error) {
    count.textContent = 'Could not read photos. Retrying...';
    console.log(error);
  }
}

async function wipePhotos(){
  const confirmed = confirm(
    'PERMANENTLY DELETE all camera photos from the SD card and reset the photo counter to frame_0001? This cannot be undone.'
  );
  if(!confirmed) return;

  const button = document.getElementById('wipeButton');
  button.disabled = true;
  button.textContent = 'Wiping photos...';

  try {
    const response = await fetch('/wipe', {
      method: 'POST',
      cache: 'no-store'
    });
    const result = await response.json();

    if(!response.ok || !result.success){
      throw new Error(result.message || ('HTTP ' + response.status));
    }

    alert('Wipe complete. Deleted ' + result.deleted + ' photo(s). The next photo will be frame_0001.bmp.');
    previousNames = null;
    await loadPhotos();
  } catch(error) {
    alert('Could not complete the wipe: ' + error.message);
    console.log(error);
  } finally {
    button.disabled = false;
    button.textContent = 'Wipe photos & reset counter';
  }
}

loadPhotos();
setInterval(loadPhotos, 3000);
</script>
</body>
</html>
)rawliteral";

  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.sendHeader("Pragma", "no-cache");
  server.sendHeader("Expires", "0");
  server.send(200, "text/html; charset=utf-8", page);
}

// ============================================================
// PHOTO LIST API - RESCANS THE SD CARD ON EVERY REQUEST
// ============================================================

void handlePhotoList()
{
  Serial.println("WEB: /photos requested - scanning SD card...");

  String json;
  json.reserve(1024);
  json = "{\"photos\":[";

  int photoCount = 0;
  File root = SD_MMC.open("/");

  if (!root)
  {
    Serial.println("WEB: Failed to open SD root.");
    server.send(500, "application/json", "{\"error\":\"SD card unavailable\",\"photos\":[]}");
    return;
  }

  File file = root.openNextFile();

  while (file)
  {
    if (!file.isDirectory())
    {
      String filename = file.name();
      if (filename.startsWith("/"))
        filename.remove(0, 1);

      if (isValidPhotoName(filename))
      {
        if (photoCount > 0)
          json += ",";

        json += "{\"name\":\"";
        json += filename;
        json += "\",\"size\":";
        json += String((unsigned long)file.size());
        json += "}";

        photoCount++;
      }
    }

    file.close();
    file = root.openNextFile();
  }

  root.close();
  json += "]}";

  Serial.print("WEB: Photos found on SD: ");
  Serial.println(photoCount);

  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.send(200, "application/json; charset=utf-8", json);
}

// ============================================================
// PHOTO PREVIEW
// ============================================================

void handlePhotoPreview()
{
  String filename = server.arg("file");

  if (!isValidPhotoName(filename))
  {
    server.send(400, "text/plain", "Invalid filename");
    return;
  }

  if (filename.startsWith("/"))
    filename.remove(0, 1);

  String path = "/" + filename;
  File file = SD_MMC.open(path, FILE_READ);

  if (!file)
  {
    server.send(404, "text/plain", "Photo not found");
    return;
  }

  server.sendHeader("Cache-Control", "no-store");
  server.streamFile(file, "image/bmp");
  file.close();
}

// ============================================================
// PHOTO DOWNLOAD
// ============================================================

void handlePhotoDownload()
{
  String filename = server.arg("file");

  if (!isValidPhotoName(filename))
  {
    server.send(400, "text/plain", "Invalid filename");
    return;
  }

  if (filename.startsWith("/"))
    filename.remove(0, 1);

  String path = "/" + filename;
  File file = SD_MMC.open(path, FILE_READ);

  if (!file)
  {
    server.send(404, "text/plain", "Photo not found");
    return;
  }

  server.sendHeader(
    "Content-Disposition",
    "attachment; filename=\"" + filename + "\""
  );
  server.sendHeader("Cache-Control", "no-store");
  server.streamFile(file, "image/bmp");
  file.close();
}

// ============================================================
// WIPE CAMERA PHOTOS AND RESET FRAME COUNTER
// ============================================================

void handleWipePhotos()
{
  Serial.println();
  Serial.println("WEB: Wipe requested.");
  Serial.println("WEB: Deleting saved camera photos...");

  int deletedCount = 0;

  // Re-scan the root directory after each deletion. This avoids
  // changing a directory iterator while it is being traversed.
  while (true)
  {
    String photoPath = "";

    File root = SD_MMC.open("/");
    if (!root)
    {
      Serial.println("WEB: Could not open SD root during wipe.");
      String response = "{\"success\":false,\"deleted\":" +
                        String(deletedCount) +
                        ",\"message\":\"Could not open SD card\"}";
      server.send(500, "application/json", response);
      return;
    }

    File file = root.openNextFile();
    while (file)
    {
      if (!file.isDirectory())
      {
        String filename = file.name();
        if (filename.startsWith("/"))
          filename.remove(0, 1);

        // Delete only this camera's numbered BMP photos.
        // Other files and folders on the SD card are preserved.
        if (isValidPhotoName(filename))
        {
          photoPath = "/" + filename;
          file.close();
          break;
        }
      }

      file.close();
      file = root.openNextFile();
    }

    root.close();

    // No more camera photos found.
    if (photoPath.length() == 0)
      break;

    if (!SD_MMC.remove(photoPath))
    {
      Serial.print("WEB: Failed to delete: ");
      Serial.println(photoPath);

      String response = "{\"success\":false,\"deleted\":" +
                        String(deletedCount) +
                        ",\"message\":\"Failed to delete " +
                        photoPath + "\"}";
      server.send(500, "application/json", response);
      return;
    }

    deletedCount++;
    Serial.print("WEB: Deleted ");
    Serial.println(photoPath);
  }

  // Reset both the RAM counter and persistent NVS counter.
  nextFrameNumber = 1;
  bool counterSaved = preferences.putUInt(PREF_NEXT_FRAME, 1) > 0;

  Serial.print("WEB: Photos deleted: ");
  Serial.println(deletedCount);
  Serial.println(counterSaved
    ? "WEB: Frame counter reset to 1."
    : "WEB: WARNING - could not save reset counter to NVS.");

  if (!counterSaved)
  {
    server.send(500, "application/json",
      "{\"success\":false,\"deleted\":" + String(deletedCount) +
      ",\"message\":\"Photos deleted, but counter reset could not be saved\"}");
    return;
  }

  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
  server.send(200, "application/json",
    "{\"success\":true,\"deleted\":" + String(deletedCount) + "}");
}

// ============================================================
// START WIFI HOTSPOT AND WEB SERVER
// ============================================================

void startWebServer()
{
  Serial.println();
  Serial.println("================================");
  Serial.println("STARTING CAMERA WIFI HOTSPOT");
  Serial.println("================================");

  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);

  if (!WiFi.softAPConfig(local_IP, gateway, subnet))
  {
    Serial.println("Hotspot IP configuration failed!");
    return;
  }

  if (!WiFi.softAP(AP_SSID, AP_PASSWORD))
  {
    Serial.println("Hotspot initialization failed!");
    return;
  }

  Serial.println("WiFi hotspot started!");
  Serial.print("SSID: ");
  Serial.println(AP_SSID);
  Serial.print("Password: ");
  Serial.println(AP_PASSWORD);
  Serial.print("IP Address: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", HTTP_GET, handleGallery);
  server.on("/photos", HTTP_GET, handlePhotoList);
  server.on("/view", HTTP_GET, handlePhotoPreview);
  server.on("/download", HTTP_GET, handlePhotoDownload);
  server.on("/wipe", HTTP_POST, handleWipePhotos);

  server.onNotFound([]()
  {
    server.send(404, "text/plain", "Page not found");
  });

  server.begin();
  wifiReady = true;

  Serial.println("Web server started on port 80.");
  Serial.println("Open http://192.168.4.1");
  Serial.println("================================");
}

// ============================================================
// INITIALIZE CAMERA
// ============================================================

bool initCamera()
{
  Serial.println(
    "Initializing camera..."
  );

  camera_config_t config = {};

  config.ledc_channel =
    LEDC_CHANNEL_0;

  config.ledc_timer =
    LEDC_TIMER_0;

  config.pin_d0 =
    Y2_GPIO_NUM;

  config.pin_d1 =
    Y3_GPIO_NUM;

  config.pin_d2 =
    Y4_GPIO_NUM;

  config.pin_d3 =
    Y5_GPIO_NUM;

  config.pin_d4 =
    Y6_GPIO_NUM;

  config.pin_d5 =
    Y7_GPIO_NUM;

  config.pin_d6 =
    Y8_GPIO_NUM;

  config.pin_d7 =
    Y9_GPIO_NUM;

  config.pin_xclk =
    XCLK_GPIO_NUM;

  config.pin_pclk =
    PCLK_GPIO_NUM;

  config.pin_vsync =
    VSYNC_GPIO_NUM;

  config.pin_href =
    HREF_GPIO_NUM;

  config.pin_sccb_sda =
    SIOD_GPIO_NUM;

  config.pin_sccb_scl =
    SIOC_GPIO_NUM;

  config.pin_pwdn =
    PWDN_GPIO_NUM;

  config.pin_reset =
    RESET_GPIO_NUM;

  config.xclk_freq_hz =
    20000000;

  config.pixel_format =
    PIXFORMAT_RGB565;

  config.frame_size =
    FRAMESIZE_QVGA;

  config.fb_location =
    CAMERA_FB_IN_PSRAM;

  config.fb_count = 2;

  config.grab_mode =
    CAMERA_GRAB_LATEST;

  esp_err_t err =
    esp_camera_init(&config);

  if (err != ESP_OK)
  {
    Serial.print(
      "Camera init failed: 0x"
    );

    Serial.println(
      err,
      HEX
    );

    return false;
  }

  Serial.println(
    "Camera initialized successfully."
  );

  sensor_t *sensor =
    esp_camera_sensor_get();

  if (sensor)
  {
    Serial.print(
      "Sensor PID: 0x"
    );

    Serial.println(
      sensor->id.PID,
      HEX
    );
  }

  return true;
}

// ============================================================
// INITIALIZE DISPLAY
// ============================================================

void initDisplay()
{
  Serial.println(
    "Initializing GC9A01..."
  );

  SPI.begin(
    TFT_SCLK,
    -1,
    TFT_MOSI,
    TFT_CS
  );

  tft.begin(40000000);

  tft.setSPISpeed(40000000);

  tft.fillScreen(
    GC9A01A_BLACK
  );

  Serial.println(
    "GC9A01 initialized."
  );
}

// ============================================================
// INITIALIZE SD
// ============================================================

bool initSD()
{
  Serial.println(
    "Initializing microSD..."
  );

  SD_MMC.setPins(
    SD_CLK,
    SD_CMD,
    SD_D0
  );

  // true = 1-bit mode
  if (!SD_MMC.begin(
        "/sdcard",
        true
      ))
  {
    Serial.println(
      "SD card initialization failed!"
    );

    return false;
  }

  Serial.println(
    "SD card initialized successfully."
  );

  uint8_t cardType =
    SD_MMC.cardType();

  Serial.print(
    "Card type: "
  );

  if (cardType == CARD_NONE)
  {
    Serial.println("NONE");
  }
  else if (cardType == CARD_MMC)
  {
    Serial.println("MMC");
  }
  else if (cardType == CARD_SD)
  {
    Serial.println("SDSC");
  }
  else if (cardType == CARD_SDHC)
  {
    Serial.println("SDHC");
  }
  else if (cardType == CARD_UNKNOWN)
  {
    Serial.println("UNKNOWN");
  }
  else
  {
    Serial.println("OTHER");
  }

  uint64_t cardSize =
    SD_MMC.cardSize()
    / (1024 * 1024);

  Serial.print(
    "Card size: "
  );

  Serial.print(
    cardSize
  );

  Serial.println(
    " MB"
  );

  return true;
}

// ============================================================
// SETUP
// ============================================================

void setup()
{
  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println(
    "================================="
  );

  Serial.println(
    "ESP32-S3 CAMERA SYSTEM"
  );

  Serial.println(
    "================================="
  );

  // ----------------------------------------------------------
  // BUTTON
  // ----------------------------------------------------------

  pinMode(
    BUTTON_PIN,
    INPUT_PULLUP
  );

  // ----------------------------------------------------------
  // DISPLAY
  // ----------------------------------------------------------

  initDisplay();

  // ----------------------------------------------------------
  // CAMERA
  // ----------------------------------------------------------

  if (!initCamera())
  {
    Serial.println(
      "Camera initialization failed."
    );

    return;
  }

  // ----------------------------------------------------------
  // SD
  // ----------------------------------------------------------

  if (!initSD())
  {
    Serial.println(
      "SD initialization failed."
    );

    return;
  }

  // ----------------------------------------------------------
  // SD CONTENTS
  // ----------------------------------------------------------

  listSDCard();

  // ----------------------------------------------------------
  // LOAD PERSISTENT FRAME NUMBER
  // ----------------------------------------------------------

  loadFrameNumber();

  // ----------------------------------------------------------
  // START WIFI HOTSPOT + PHOTO GALLERY
  // ----------------------------------------------------------

  startWebServer();

  // ----------------------------------------------------------
  // READY
  // ----------------------------------------------------------

  Serial.println();
  Serial.println(
    "==============================="
  );

  Serial.println(
    "SYSTEM READY"
  );

  Serial.println(
    "Press GPIO45 button to save."
  );

  Serial.println(
    "==============================="
  );
}

// ============================================================
// LOOP
// ============================================================

void loop()
{
  // Handle browser requests on every loop iteration.
  if (wifiReady)
  {
    server.handleClient();
  }

  // ----------------------------------------------------------
  // GET CAMERA FRAME
  // ----------------------------------------------------------

  camera_fb_t *fb =
    esp_camera_fb_get();

  if (!fb)
  {
    Serial.println(
      "Camera capture failed!"
    );

    delay(100);

    return;
  }

  // ----------------------------------------------------------
  // DISPLAY CENTER-CROPPED IMAGE
  // ----------------------------------------------------------

  tft.startWrite();

  tft.setAddrWindow(
    0,
    0,
    DISPLAY_WIDTH,
    DISPLAY_HEIGHT
  );

  for (int y = 0;
       y < DISPLAY_HEIGHT;
       y++)
  {
    uint16_t *row =
      (uint16_t *)fb->buf +
      (y * CAMERA_WIDTH) +
      CROP_X;

    tft.writePixels(
      row,
      DISPLAY_WIDTH,
      true,
      true
    );
  }

  tft.endWrite();

  // Give the web server another opportunity after updating the display.
  if (wifiReady)
  {
    server.handleClient();
  }

  // ----------------------------------------------------------
  // BUTTON
  // ----------------------------------------------------------

  if (digitalRead(BUTTON_PIN) == LOW)
  {
    Serial.println();
    Serial.println(
      "BUTTON PRESSED"
    );

    // --------------------------------------------------------
    // Return live-view frame
    // --------------------------------------------------------

    esp_camera_fb_return(fb);

    fb = nullptr;

    // --------------------------------------------------------
    // Capture a fresh frame for saving
    // --------------------------------------------------------

    camera_fb_t *newFrame =
      esp_camera_fb_get();

    if (newFrame)
    {
      saveFrameBMP(newFrame);

      esp_camera_fb_return(
        newFrame
      );
    }
    else
    {
      Serial.println(
        "ERROR: Could not capture fresh frame!"
      );
    }

    // --------------------------------------------------------
    // Button debounce
    // --------------------------------------------------------

    delay(500);
  }
  else
  {
    // --------------------------------------------------------
    // Return normal live frame
    // --------------------------------------------------------

    esp_camera_fb_return(fb);
  }
}