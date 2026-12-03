# Plate Recognition System

A multi-camera automatic license plate recognition (ALPR) system written in C++17 with OpenCV. It reads up to four RTSP/USB camera streams in parallel, detects plates with a YOLO-based ONNX model, reads the characters with a CRNN model, and serves a password-protected web dashboard for live monitoring and configuration.

Built during an internship as a prototype.

## Features

- **4 concurrent camera streams**: each camera runs on its own capture thread (`CameraStream.h`), forced to RTSP over TCP to avoid packet loss.
- **Plate detection + OCR**: YOLO detector (`models/best.onnx`) and CRNN character recognizer (`models/crnn.onnx`) run with OpenCV DNN (`PlateDetector.cpp`).
- **Voting system**: a plate is accepted only after consecutive matching reads within a time window, which filters out single-frame OCR errors (`VotingSystem.cpp`).
- **Region of interest & digital zoom** per camera, configurable from the web UI (`ROIManager.cpp`).
- **Embedded web server** ([cpp-httplib](https://github.com/yhirose/cpp-httplib)) with MJPEG live video, admin/guest roles and Basic Auth (`HttpServer.cpp`, `public/index.html`). Passwords are never returned by the API, and guest users see camera URLs with credentials masked.
- **SQLite storage** for detection logs, an allow-list of plates with validity dates, and settings, using parameterized queries throughout (`DatabaseManager.cpp`).
- **Asynchronous logging queue** so disk/database writes don't block the detection loop (`LogQueue.h`).
- **Stream finder tool** that tries common RTSP paths to discover a camera's stream URL (`StreamFinder.cpp`).

## Architecture

```
Cameras (RTSP/USB) ──► CameraStream threads ──► ROI / zoom ──► PlateDetector (YOLO + CRNN)
                                                                    │
                                                              VotingSystem
                                                                    │
                                     LogQueue ──► SQLite (logs, allow-list, settings) + snapshots
                                                                    │
                                              HttpServer ──► Web dashboard (live video, logs, settings)
```

## Building (Windows)

Requirements: CMake ≥ 3.10, a C++17 compiler (MSVC), OpenCV 4.x.

```bat
:: Point CMakeLists.txt's OpenCV_DIR at your OpenCV install if different
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

Then run `baslat.bat` (or `build\Release\camera.exe`) and open `http://localhost:3461/` in a browser.

### Models

The trained ONNX models are not included in this repository. Put a YOLO plate detector at `models/best.onnx` and a CRNN recognizer at `models/crnn.onnx`.

### Configuration

Camera URLs (e.g. `rtsp://<user>:<password>@<camera-ip>:554/<path>`), camera names, ROIs and passwords are set from the web dashboard's settings page and stored in the local `ocr.db` database, which is created on first run. No camera addresses or credentials are stored in the source code.

The stream finder reads its target from environment variables:

```bat
set CAMERA_IP=192.0.2.10
set CAMERA_USER=...
set CAMERA_PASS=...
stream_finder.exe
```

> **Note:** the default admin/guest password is `123`. Change it from the settings page before using the system on a real network.

## Tech stack

C++17 · OpenCV (DNN, VideoIO) · ONNX · SQLite · cpp-httplib · HTML/JavaScript · CMake
