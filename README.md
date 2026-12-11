# ESP32-S3 Selfie Cam

A DIY digital selfie camera powered by the **ESP32-S3** and an **OV3660 camera module**. It features a live viewfinder on a 1.28-inch round GC9A01 display, physical shutter button, microSD photo storage, and a built-in Wi-Fi photo gallery accessible from any browser.

<p align="center">
  <img src="images/front-view.jpg" alt="ESP32-S3 Selfie Cam" width="75%">
</p>

<p align="center">
  <img src="images/side-view-1.jpg" width="32%" alt="Side view">
  <img src="images/side-view-2.jpg" width="32%" alt="Side view">
  <img src="images/inside.jpg" width="32%" alt="Internal components">
</p>

## Features

- **Live Camera Preview:** Real-time camera feed displayed on a 1.28-inch round GC9A01 TFT.
- **Physical Shutter Button:** Capture photos with a dedicated hardware button.
- **Square Photography:** Center-cropped 240 × 240 images.
- **microSD Storage:** Save photographs as 24-bit BMP files.
- **Persistent Photo Counter:** Automatically maintains photo numbering across restarts.
- **Built-in Wi-Fi Hotspot:** No external router or internet connection required.
- **Web Photo Gallery:** Browse, preview, and download photographs from your phone or computer.
- **Wipe Photos:** Delete saved camera photographs and reset the photo counter.

## Hardware

| Component | Specification |
|---|---|
| Microcontroller | ESP32-S3 |
| Camera | OV3660 |
| Display | GC9A01, 1.28-inch, 240 × 240 |
| Storage | microSD card |
| Button | Momentary push button |

## Hardware & Wiring

### Pinout Diagram

<p align="center">
  <img src="images/pinout.png" alt="ESP32-S3 Selfie Cam Pinout" width="85%">
</p>

### Camera (OV3660)

| Signal | GPIO |
|---|---:|
| XCLK | 15 |
| SIOD | 4 |
| SIOC | 5 |
| Y9 | 16 |
| Y8 | 17 |
| Y7 | 18 |
| Y6 | 12 |
| Y5 | 10 |
| Y4 | 8 |
| Y3 | 9 |
| Y2 | 11 |
| VSYNC | 6 |
| HREF | 7 |
| PCLK | 13 |

### GC9A01 Display

| Signal | GPIO |
|---|---:|
| SCLK | 1 |
| MOSI | 2 |
| DC | 42 |
| CS | 41 |
| RST | 45 |

### microSD (SD_MMC 1-bit mode)

| Signal | GPIO |
|---|---:|
| CLK | 39 |
| CMD | 38 |
| D0 | 40 |

### Shutter Button

| Connection | GPIO |
|---|---:|
| Button signal | 21 |
| Other terminal | GND |

The shutter button uses `INPUT_PULLUP`. Pressing it connects GPIO21 to GND.

## How It Works

1. The ESP32-S3 initializes the display, camera, and microSD card.
2. The system loads the persistent photo counter and checks existing photographs.
3. A Wi-Fi hotspot and web server are started.
4. The OV3660 continuously captures 320 × 240 RGB565 frames.
5. The center 240 × 240 section is displayed on the GC9A01.
6. Pressing the shutter button captures a fresh frame.
7. The image is converted into a 24-bit BMP and saved to the microSD card.

## Getting Started

### Requirements

- ESP32-S3 development board
- OV3660 camera module
- GC9A01 1.28-inch display
- microSD card
- Momentary push button
- Arduino IDE

### Required Libraries

Install the following libraries through Arduino IDE Library Manager:

- Adafruit GFX Library
- Adafruit GC9A01A

The ESP32 Arduino core provides the camera, Wi-Fi, WebServer, SD_MMC, and Preferences functionality.

### Installation

1. Clone or download this repository.
2. Open `selfie.ino` in Arduino IDE.
3. Install the required libraries.
4. Select your ESP32-S3 board.
5. Verify the GPIO assignments against your wiring.
6. Connect the board and upload the sketch.

## Connecting to the Camera

After startup, the ESP32-S3 creates its own Wi-Fi access point.

| Setting | Value |
|---|---|
| SSID | `ESP32-Camera` |
| Password | `Camera123` |
| IP Address | `192.168.4.1` |
| Gallery URL | http://192.168.4.1 |

Connect your phone or computer to the camera's Wi-Fi network and open:

**http://192.168.4.1**

> Change the default Wi-Fi credentials in the source code before using the camera in a shared environment.

## Web Photo Gallery

The built-in web interface allows you to manage photographs directly from your browser.

<p align="center">
  <img src="images/gallery.png" alt="Photo gallery interface" width="85%">
</p>

### Available Functions

| Function | Description |
|---|---|
| View Photos | Display photographs saved on the SD card. |
| Photo Preview | View individual photographs. |
| Download | Download photographs to your device. |
| Photo Counter | Display the number of saved photographs. |
| Wipe Photos | Delete camera photographs and reset numbering. |

The wipe operation only targets files matching the camera's `frame_XXXX.bmp` naming pattern. Other SD card files and folders are preserved.

### Web Server Endpoints

| Endpoint | Method | Description |
|---|---|---|
| `/` | GET | Main gallery |
| `/photos` | GET | List saved photographs |
| `/view?file=frame_0001.bmp` | GET | Preview photograph |
| `/download?file=frame_0001.bmp` | GET | Download photograph |
| `/wipe` | POST | Delete photographs and reset counter |

## Photo Specifications

| Property | Value |
|---|---|
| Camera Resolution | 320 × 240 |
| Saved Resolution | 240 × 240 |
| Pixel Format | RGB565 (camera) |
| Image Format | 24-bit BMP |
| File Naming | `frame_0001.bmp` |
| Storage | microSD |

The photo counter is stored in ESP32 non-volatile storage (Preferences), helping maintain sequential filenames after restarting the device.

## Repository Structure

```text
P20A-Selfie-Cam/
│
├── images/
│   ├── front-view.jpg
│   ├── side-view-1.jpg
│   ├── side-view-2.jpg
│   ├── inside.jpg
│   └── pinout.png
│
├── selfie.ino
│
└── README.md
```

## Future Improvements

- Battery-powered operation.
- Improved camera enclosure.
- Additional camera settings.
- More image capture options.
- Improved gallery interface.

## License

No license has been specified yet. All rights remain with the author unless a license is added to this repository.

---

<p align="center">
  **Built with ESP32-S3 ❤️**
</p>

<p align="center">
  Developed by <a href="https://github.com/P20A">Parsa Ataei</a>
</p>
