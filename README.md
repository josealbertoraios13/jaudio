# jaudio

A lightweight Linux audio monitoring tool written entirely in **C** using the **ALSA (Advanced Linux Sound Architecture) API**. The project provides low-level interaction with audio hardware, allowing the enumeration and monitoring of 3.5 mm (TRS) audio input and output devices for debugging, diagnostics, and learning purposes.

## Features

- Enumerate all available ALSA audio devices.
- Monitor audio input and output devices.
- Direct interaction with ALSA control interfaces.
- Lightweight command-line application.
- Built with modern C and CMake.

## Technologies

| Technology | Description |
|------------|-------------|
| **Language** | C |
| **Build System** | CMake |
| **Audio API** | ALSA |
| **Platform** | Ubuntu Linux |

## Requirements

- Linux
- GCC or Clang
- CMake 3.16+
- ALSA development libraries (`libasound2-dev`)

## Build

```bash
git clone https://github.com/josealbertoraios13/jaudio.git
cd jaudio

cmake -S . -B build

cmake --build build
```

## Run

```bash
./build/jaudio
```

## Project Structure

```
├── CMakeLists.txt
├── include
└── src
    └── main.c
```

## License

This project is licensed under the MIT License.
