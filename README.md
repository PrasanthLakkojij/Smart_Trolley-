# Smart Trolley — RFID-Based Automated Billing System

An Arduino UNO and RFID-based smart shopping trolley prototype that automatically identifies products, maintains a live running bill on a 16×2 I2C LCD, and streams real-time cart activity to a companion web dashboard with PDF receipt generation and email delivery.

![Hardware Prototype](assets/hardware-prototype.jpg)

---

## Features

- **Automatic RFID Item Detection:** Reads passive 13.56 MHz RFID tags/cards via an RC522 reader over SPI and matches UIDs against the product catalog.
- **Add & Remove Modes:** Switch between adding and removing items using the keypad, with instant LCD and buzzer feedback.
- **Duplicate Scan Protection:** Prompts the shopper (`1 = Add`, `2 = Cancel`) within a 10-second timeout when scanning an item already in the cart, preventing accidental double billing.
- **Unregistered Tag Rejection:** Alerts the user with an error beep and displays the unknown UID on the LCD and Serial Monitor.
- **Resilient Reader Monitoring:** Periodically verifies RC522 SPI communication and automatically re-initializes the reader if disconnected.
- **Live Web Monitor Dashboard:** Connects directly to the Arduino UNO over the browser's Web Serial API (`9600` baud) to display live cart events, running total, and product thumbnails, plus a built-in demo mode.
- **PDF Receipts & Email Delivery:** Local Python HTTP server generates formatted A4 PDF receipts using ReportLab and optionally emails them via Gmail SMTP.

![Smart Trolley Monitor Web Dashboard](assets/web-dashboard.jpg)

---

## System Architecture & Workflow

| System Architecture | RFID Scan Processing Flow |
| :---: | :---: |
| ![System Architecture](assets/system-architecture.png) | ![RFID Scan Flowchart](assets/rfid-flowchart.png) |

---

## Hardware Components & Wiring

Built with low-cost, off-the-shelf modules (~₹910–₹1,290):

| Component | Purpose | Interface |
| :--- | :--- | :--- |
| Arduino UNO R3 | Main microcontroller | USB Serial (9600 baud) |
| MFRC522 RFID Reader | Reads 13.56 MHz passive RFID tags | SPI (3.3 V) |
| 16×2 LCD with I2C Backpack | Displays mode, item status, and bill | I2C (`0x27`, 5 V) |
| Matrix Keypad | Mode selection, reset, and total display | Digital / Analog GPIO |
| Active Buzzer | Audible confirmation and error alerts | Digital GPIO |

### Pin Connections (from `firmware/smart_trolley/smart_trolley.ino`)

| Module | Module Pin | Arduino UNO Pin |
| :--- | :--- | :--- |
| **RC522 RFID** | `SDA (SS)` | `D10` |
| **RC522 RFID** | `RST` | `D9` |
| **RC522 RFID** | `SCK` | `D13` |
| **RC522 RFID** | `MOSI` | `D11` |
| **RC522 RFID** | `MISO` | `D12` |
| **RC522 RFID** | `3.3V`, `GND` | `3.3V`, `GND` *(Do not connect to 5V)* |
| **I2C LCD (0x27)** | `SDA`, `SCL` | `A4`, `A5` |
| **I2C LCD (0x27)** | `VCC`, `GND` | `5V`, `GND` |
| **Keypad** | Rows (`1`, `2`, `4`, `5`) | `A0`, `A1` |
| **Keypad** | Columns | `A2`, `A3` |
| **Buzzer** | `+`, `-` | `D5`, `GND` |

---

## Keypad Controls & Product Catalog

### Keypad Controls

| Key | Function |
| :---: | :--- |
| `1` | Switch to **Add Mode** (also confirms duplicate item addition) |
| `2` | Switch to **Remove Mode** (also cancels duplicate item prompt) |
| `4` | **Reset Cart** (clears all quantities and resets bill to `Rs 0`) |
| `5` | **Show Total Bill** on LCD and Serial Monitor |

### Registered Products

| Product | RFID UID | Price |
| :--- | :--- | :--- |
| Tea | `81B0FF06` | ₹20 |
| Milk | `651D1106` | ₹30 |

> Additional products can be added in `items[]` inside `firmware/smart_trolley/smart_trolley.ino` and `CATALOG` inside `interface/trolley-server.py`.

---

## Repository Structure

```text
Smart_Trolley-/
├── assets/                                  # Architecture diagrams, flowchart, and prototype photos
├── docs/                                    # Project report (PDF), presentation (PPTX), and demo video (MP4)
│   ├── Smart_Trolley_Batch_12_Documentation.pdf
│   ├── Smart_Trolley_Presentation_Batch_12.pptx
│   └── Smart_Trolley_Batch_12_Working_video.mp4
├── firmware/
│   ├── smart_trolley/
│   │   └── smart_trolley.ino                # Main Arduino UNO RFID billing firmware
│   ├── esp32_blink_test/
│   │   └── esp32_blink_test.ino             # Basic ESP32 board test sketch
│   └── libraries/                           # Required Arduino libraries (MFRC522, LiquidCrystal_I2C, Keypad, etc.)
└── interface/
    ├── smart-trolley-monitor.html           # Web Serial live monitoring dashboard
    ├── trolley-server.py                    # Local HTTP server for PDF bills & Gmail receipt delivery
    ├── requirements.txt                     # Python dependencies (reportlab)
    └── START-HERE.txt                       # Quick-start instructions for the dashboard
```

---

## Getting Started

### 1. Upload the Arduino Firmware

1. Open `firmware/smart_trolley/smart_trolley.ino` in the **Arduino IDE**.
2. Install or copy the libraries from `firmware/libraries/` (`MFRC522`, `LiquidCrystal_I2C-master`, `Keypad-master`) into your Arduino `libraries` folder if not already installed.
3. Select **Arduino UNO** and the appropriate COM port, then click **Upload**.
4. *(Optional)* Open Serial Monitor at **9600 baud** to view raw scan logs.

### 2. Run the Web Dashboard & PDF Receipt Server

1. Install Python 3 and the PDF dependency:
   ```bash
   cd interface
   pip install -r requirements.txt
   ```
2. Start the local server (PDF-only mode):
   ```bash
   python trolley-server.py
   ```
3. Open **http://localhost:8000** in desktop **Chrome** or **Edge** (required for Web Serial API).
4. Click **Run demo** to test without hardware, or close Arduino Serial Monitor and click **Connect Uno** to stream live scans from your trolley.

#### Optional: Enable Automatic Gmail Receipts

1. Enable 2-Step Verification on your Gmail account and generate an [App Password](https://myaccount.google.com/apppasswords).
2. Start the server with `--enable-email`:
   ```bash
   python trolley-server.py --enable-email
   ```
3. Enter your Gmail address and app password when prompted.

---

## Team — Batch 12

Department of Artificial Intelligence and Data Science, **Vignan's Institute of Information Technology (Autonomous), Visakhapatnam**.

- **L. Naga Prasanth** (`24L31A5497`)
- **K. Durga Sai Narasimha Sathiraju** (`24L31A5480`)
- **M. Venkata Mohith Reddy** (`24L31A54B7`)
- **K. Preetham Sai Chowdary** (`24L31A5482`)
- **K. Hemanth Sai** (`24L31A5488`)

Guided by **Dr. Ch. V. V. Ramana**, Associate Professor, Dept. of AI & DS.
