# ESP32-S3 Selfie Cam

A compact DIY digital camera built around the **ESP32-S3** and the **RHYX M21-45 camera module**. It features a circular live viewfinder, a physical shutter button, microSD photo storage, and a built-in Wi-Fi photo gallery that you can access from your phone or computer.

<p align="center">
  <img src="images/front-view.jpg" alt="ESP32-S3 Selfie Cam — front view" width="75%">
</p>

<p align="center">
  <em>A closer look at the camera from different angles.</em>
</p>

<p align="center">
  <img src="images/side-view-1.jpg" alt="Selfie Cam side view 1" width="32%">
  <img src="images/side-view-2.jpg" alt="Selfie Cam side view 2" width="32%">
  <img src="images/inside.jpg" alt="Selfie Cam internal components" width="32%">
</p>

## Features

- **Live Viewfinder:** Real-time camera preview on a 1.28-inch circular GC9A01 display.
- **Physical Shutter:** Take photos using a dedicated push button.
- **Square Photos:** Center-cropped 240 × 240 pixel photographs.
- **microSD Storage:** Save captured images as 24-bit BMP files.
- **Persistent Photo Counter:** Photo numbering is preserved across restarts.
- **Wi-Fi Access Point:** The camera creates its own wireless network.
- **Web Photo Gallery:** Browse, preview, and download photos from a browser.
- **Photo Management:** Refresh the gallery and check the number of saved photos.
- **Wipe Photos:** Delete the camera's saved photos and reset the counter to start again from `frame_0001.bmp`.

## Hardware

| Component | Specification |
|---|---|
| Microcontroller | ESP32-S3 |
| Camera | RHYX M21-45 |
| Display | GC9A01, 1.28-inch, 240 × 240 |
| Storage | microSD card |
| Shutter | Momentary push button |

## Hardware & Wiring

### Pinout Diagram

<p align="center">
  <img src="images/pinout.png" alt="ESP32-S3 Selfie Cam wiring and pinout" width="85%">
</p>

### Camera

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

### microSD — SD_MMC 1-bit Mode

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

The button uses `INPUT_PULLUP`. Pressing it connects GPIO21 to GND.

## How It Works

1. The ESP32-S3 initializes the display, camera, and microSD card.
2. The camera starts capturing 320 × 240 RGB565 frames.
3. The center 240 × 240 section is displayed on the circular screen.
4. Pressing the shutter button captures a fresh frame.
5. The captured image is converted into a 24-bit BMP file.
6. The photograph is saved to the microSD card using sequential filenames.
7. The built-in Wi-Fi access point and web server allow you to access and manage your photos.

## Getting Started

### Requirements

- ESP32-S3 development board
- RHYX M21-45 camera module
- GC9A01 1.28-inch display
- microSD card
- Momentary push button
- Arduino IDE

### Required Libraries

Install these libraries through the Arduino IDE Library Manager:

- **Adafruit GFX Library**
- **Adafruit GC9A01A**

The ESP32 Arduino core provides the camera, Wi-Fi, WebServer, SD_MMC, and Preferences functionality.

### Installation

1. Clone or download this repository.
2. Open `selfie.ino` in Arduino IDE.
3. Install the required libraries.
4. Select your ESP32-S3 board.
5. Check that your wiring matches the pin assignments.
6. Connect the board and upload the sketch.

## Connecting to the Camera

After startup, the ESP32-S3 creates its own Wi-Fi access point.

| Setting | Value |
|---|---|
| Network name (SSID) | `ESP32-Camera` |
| Password | `Camera123` |
| IP address | `192.168.4.1` |
| Gallery | [http://192.168.4.1](http://192.168.4.1) |

Connect your phone or computer to the camera's Wi-Fi network and open **http://192.168.4.1** in your browser.

> **Security note:** Change the default Wi-Fi credentials in the source code before using the camera in a shared environment.

## Web Photo Gallery

The built-in web interface lets you manage your photographs without removing the microSD card.

<p align="center">
  <img src="images/website.png" alt="Selfie Cam web photo gallery" width="90%">
</p>

### Gallery Functions

| Function | Description |
|---|---|
| View Photos | Browse photographs saved on the microSD card. |
| Photo Preview | Open an individual photograph in your browser. |
| Download | Save a photograph to your phone or computer. |
| Photo Counter | See how many photographs are stored. |
| Refresh Gallery | Reload the photo list. |
| Wipe Photos | Delete camera photographs and reset the counter. |

The gallery automatically refreshes its photo list periodically.

### Wiping Photos

The **Wipe Photos & Reset Counter** button permanently deletes the camera's saved photographs.

- A confirmation prompt appears before deletion.
- Only files matching the camera's numbered `frame_XXXX.bmp` naming pattern are deleted.
- Other files and folders on the microSD card are preserved.
- The persistent counter is reset to `1`.
- The next photograph will be saved as `frame_0001.bmp`.

**This operation cannot be undone.**

### Web Server Endpoints

| Endpoint | Method | Description |
|---|---|---|
| `/` | GET | Main photo gallery |
| `/photos` | GET | List saved photographs |
| `/view?file=frame_0001.bmp` | GET | Preview a photograph |
| `/download?file=frame_0001.bmp` | GET | Download a photograph |
| `/wipe` | POST | Delete camera photos and reset the counter |

## Photo Specifications

| Property | Value |
|---|---|
| Camera Frame | 320 × 240 |
| Saved Image | 240 × 240 |
| Camera Pixel Format | RGB565 |
| Output Image Format | 24-bit BMP |
| File Naming | `frame_0001.bmp` |
| Storage | microSD |

<p align="center">
  <em>Example photograph captured with the camera:</em>
</p>

<p align="center">
  <img src="images/taken%20photo.bmp" alt="Example photo captured using Selfie Cam" width="45%">
</p>

The photo counter is stored in ESP32 non-volatile storage using Preferences. On startup, the firmware also checks the existing photographs on the SD card to determine the next available number.

## Repository Structure

```text
Selfie-Cam/
│
├── images/
│   ├── front-view.jpg
│   ├── in action.jpg
│   ├── inside.jpg
│   ├── pinout.png
│   ├── side-view-1.jpg
│   ├── side-view-2.jpg
│   ├── taken photo.bmp
│   └── website.png
│
├── selfie.ino
└── README.md
```

## Project in Action

<p align="center">
  <img src="images/in%20action.jpg" alt="Selfie Cam in action" width="75%">
</p>

---

<p align="center">
  **Built with ESP32-S3 ❤️**
  <br>
  Developed by <a href="https://github.com/P20A">Parsa Ataei</a>
  <br>
  <a href="https://github.com/P20A/Selfie-Cam">View the project on GitHub</a>
</p>
