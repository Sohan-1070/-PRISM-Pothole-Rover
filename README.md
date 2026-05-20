# **P.R.I.S.M.**
## **P**othole **R**ecognition **I**mage & **S**urface **M**apping System

[![Python](https://img.shields.io/badge/Python-3.9+-blue.svg)](https://www.python.org/)
[![Arduino](https://img.shields.io/badge/Arduino-ESP32-00979D.svg)](https://www.arduino.cc/)
[![YOLOv8](https://img.shields.io/badge/YOLO-v8-00FFAA.svg)](https://ultralytics.com/)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)

**P.R.I.S.M.** is an autonomous/semi-autonomous pothole detection rover designed to automate road maintenance surveys. Using an ESP32-CAM module, custom-trained YOLOv8/Roboflow vision models, and a 2.5D mapping dashboard, **P.R.I.S.M.** identifies, captures, and maps potholes in real-time to prevent accidents and optimize road repair workflows.

---

## 🚀 Key Features

- **Real-Time Computer Vision:** Uses YOLOv8 and Roboflow models running locally on a GPU (RTX 3050) for high-frequency detection.
- **2.5D Navigation Dashboard:** A custom-built OpenCV & Ursina Engine interface that provides a "Tesla-style" world view and GPS-scaled radar.
- **Embedded Hardware Integration:** ESP32-CAM video streaming and UDP-based motor/buzzer control.
- **Automated Mapping:** Every detection triggers an image capture, timestamped and logged with relative coordinates on a survey map.
- **Safety Alerts:** Local audio feedback (buzzer) and visual UI indicators for immediate hazard awareness.

---

## 🛠 Tech Stack

- **Hardware:** ESP32-CAM, 4WD Chassis, L298N Motor Driver, I2C LCD, Buzzer, IR Sensor.
- **Software:** Python (OpenCV, Ursina Engine, Ultralytics YOLO).
- **Firmware:** C++ (Arduino/ESP32).
- **AI Model:** YOLOv8 trained on custom pothole datasets via Roboflow.

---

## 📸 System Overview

### 1. FSD Command Center (Live Dashboard)
The dashboard combines a live AI video feed with a 2.5D simulation of the rover's environment.
![Dashboard UI](assets/Screenshot%202026-04-09%20152607.png)
![Mapping Interface](assets/Screenshot%202026-04-09%20155048.png)

### 2. Autonomous Mapping & Detection
Real-time pothole identification with relative coordinate logging and visual feedback.
![Pothole Mapping](assets/Screenshot%20(271).png)

### 3. Physical Prototype
The rover is built on a 4WD chassis with an integrated ESP32-CAM and custom wiring harness.
![Rover Prototype](assets/wpimg%20-%20Copy.jpeg)

---

## 📊 Presentation & Documentation
- **Project Presentation:** [Download PPTX](Vision-Based-Crowdsourced-Pothole-Mapping.pptx)
- **Technical Reports:** Found in the `docs/` folder.

---

## 📂 Project Structure

```text
├── final_code/           # ESP32 Arduino Sketch
├── pcapture.py           # Main Detection & Local AI Processing
├── slir_command_center.py # Legacy & Experimental Dashboards
├── rover_photos/         # Automated capture storage
└── docs/                 # Reports and Presentations
```

---

## 🚦 Getting Started

### Prerequisites
- Python 3.9+
- Arduino IDE with ESP32 Board Support
- Local GPU with CUDA (recommended for real-time inference)

### Installation
1. **Clone the Repo:**
   ```bash
   git clone https://github.com/YOUR_USERNAME/PRISM-Pothole-Rover.git
   cd PRISM-Pothole-Rover
   ```
2. **Install Dependencies:**
   ```bash
   pip install -r requirements.txt
   ```
3. **Flash ESP32:** Open `final_code/final_code.ino` in Arduino IDE and upload to your ESP32-CAM.
4. **Run the Dashboard:**
   ```bash
   python pcapture.py
   ```

---

## 🗺 Future Roadmap

- [ ] **Google Maps API Integration:** Export pothole database to live Google Maps "Hazard" markers.
- [ ] **GPS Integration:** Replace relative movement with real-world Lat/Long via NEO-6M.
- [ ] **Edge Deployment:** Optimizing the model for on-board inference using Coral TPU or Jetson Nano.

---

## 👨‍💻 Author
**Sohan** - *Lead Developer & Hardware Architect*

---

## 📄 License
This project is licensed under the MIT License - see the LICENSE file for details.
