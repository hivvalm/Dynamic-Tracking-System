# 🎯 DTS-1: Dynamic Tracking System

![C++](https://img.shields.io/badge/Standard-C%2B%2B17-blue.svg?logo=c%2B%2B)
![Qt](https://img.shields.io/badge/Framework-Qt_6.2-41CD52.svg?logo=qt)
![OpenCV](https://img.shields.io/badge/Vision-OpenCV_4-5C3EE8.svg?logo=opencv)
![ONNX](https://img.shields.io/badge/ML-ONNX_Runtime-005CED.svg?logo=onnx)
![Arduino](https://img.shields.io/badge/Hardware-Arduino-00979D.svg?logo=arduino)

**DTS-1** is a high-performance, low-latency target acquisition and tracking system. Built entirely in C++17, the software bridges advanced Deep Learning object detection with deterministic classical computer vision to actively drive a 2-axis (Pan/Tilt) kinematic gimbal.

This project demonstrates the integration of asynchronous machine learning inference, multithreaded video processing, and hardware control theory within a modern Qt Quick architecture.

---

## ✨ System Architecture & Key Features

### 1. Hybrid Cascade Tracking Pipeline
To combat neural network failure caused by high-speed motion blur and dynamic lighting, the system utilizes a dual-layer detection architecture:
*   **Primary CNN Tracker:** Utilizes a `YOLO11n` model executed via the ONNX Runtime C++ API, featuring dynamic tensor letterboxing and CUDA execution provider support for GPU acceleration.
*   **Deterministic Fallback (Zero-Latency):** If the primary inference confidence drops below the acceptable threshold (e.g., due to sensor motion smear), the pipeline immediately diverts the frame to a heavily optimized HSV thresholding algorithm. This morphological filter utilizes strict contour area constraints ($200px < Area < 30\% \text{ of frame}$) to eliminate false positives and maintain tracking integrity.

### 2. Proportional Kinematic Control (P-Controller)
Servo motor commands are governed by a closed-loop Proportional (P) control algorithm rather than discrete absolute positioning. 
*   **Error Calculation:** The system computes the spatial delta $(\Delta x, \Delta y)$ between the dynamic bounding box centroid and the optical center of the frame.
*   **Gain & Deadzones:** A tuned proportional gain ($K_p = 0.008$) is applied to smooth servo deceleration, alongside a configurable radial deadzone ($\delta = 40px$) to eliminate mechanical jitter and prevent overcorrection.

### 3. Temporal Memory & State Management
The tracking core includes a localized state machine equipped with a "patience" frame counter. During brief physical occlusions or single-frame detection drops, the system maintains the last-known target trajectory (dead-reckoning), preventing violent servo resets and ensuring a continuous user experience.

### 4. Asynchronous Hardware Telemetry
Hardware communication is handled by a dedicated `SerialManager` operating over UART. 
*   **Fault Tolerance:** The subsystem actively monitors port state. In the event of an abrupt hardware disconnect (e.g., USB unplugged), the system initiates an automated exponential backoff timer to reacquire the port, ensuring seamless recovery without requiring an application restart.

---

## 🛠️ Technology Stack

| Domain | Technology | Implementation Details |
| :--- | :--- | :--- |
| **Core Logic** | C++17 | Strict memory management (`std::unique_ptr`, `std::atomic`), multithreaded workers. |
| **UI Framework** | Qt 6.2 | Hardware-accelerated QML, `QVideoSink` integration, dynamic rendering. |
| **Computer Vision** | OpenCV 4.x | Matrice transformations, morphological operations, color-space mapping. |
| **Machine Learning** | ONNX Runtime | Direct graph execution, tensor manipulation, FP32 normalizations. |
| **Hardware** | Arduino | Serial command parsing and PWM servo actuation. |
| **Package Management** | CMake / vcpkg | Modular dependency linking and post-build asset deployment. |

---

## 📁 Repository Structure

```text
├── CMakeLists.txt              # Build configuration and asset deployment
├── vcpkg.json                  # OpenCV and C++ dependency manifest
├── main.cpp                    # Application entry point and signal routing
├── firmware/
│   └── gimbal_controller.ino   # Arduino PWM servo and serial parsing logic
├── models/                     # Pre-trained ONNX weights (e.g., yolo11n.onnx)
├── third_party/                # ONNX Runtime library files
├── *.cpp / *.h                 # Core tracking, controller, and serial logic
└── *.qml                       # Qt Quick UI components (Main, CameraPane, etc.)
```

---

## 🚀 Build Instructions

### Prerequisites
1.  **Qt 6.2+** (Requires `Core`, `Quick`, `Multimedia`, `SerialPort`, `QuickControls2`)
2.  **vcpkg** configured for OpenCV 4 integration.
3.  **ONNX Runtime** (Extracted to `third_party/onnxruntime` relative to the source tree).
4.  **Hardware:** Standard USB Web Camera & Arduino running compatible Pan/Tilt serial firmware.

### Compilation
The project utilizes CMake for dependency resolution and build generation. The `CMakeLists.txt` is configured to automatically deploy the `models` directory to the target executable path upon a successful build.

```bash
# 1. Clone the repository
git clone [https://github.com/hivvalm/Dynamic-Tracking-System.git](https://github.com/hivvalm/Dynamic-Tracking-System.git)
cd Dynamic-Tracking-System

# 2. Configure via CMake
mkdir build && cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=[path_to_vcpkg]/scripts/buildsystems/vcpkg.cmake

# 3. Compile
make -j$(nproc)
```

---

## 📜 License
Developed as an applied engineering project demonstrating the intersection of embedded systems communication, object-oriented software architecture, and artificial intelligence integration.