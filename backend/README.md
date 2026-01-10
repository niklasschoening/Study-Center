# Study-Center Backend

C++ Backend für Study-Center - Handles file I/O, parsing, and API integration.

## 🏗️ Struktur

```
backend/
├── include/          # Header files (.h)
├── src/              # Implementation files (.cpp)
├── external/         # Third-party libraries
├── tests/            # Unit tests
└── CMakeLists.txt    # Build configuration
```

## 🛠️ Build Instructions

### macOS / Linux

```bash
# Configure
cmake -B build -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build build

# Run
./build/bin/StudyCenterBackend
```

### Windows

```bash
# Configure with Visual Studio
cmake -B build -G "Visual Studio 17 2022"

# Build
cmake --build build --config Release

# Run
.\build\bin\Release\StudyCenterBackend.exe
```

## 📦 Dependencies

### Required
- C++17 or higher compiler
- CMake 3.20+

### External Libraries (to be added)
- nlohmann/json (header-only)
- cpp-httplib (header-only)
- libcurl (system)
- SQLite3 (system)
- efsw (submodule)

## 🧪 Testing

```bash
cd build
ctest
```

## 📝 Development Status

- [x] Basic structure
- [x] CMakeLists.txt
- [x] main.cpp skeleton
- [ ] HTTP Server (Step 2)
- [ ] File Scanner (Step 4)
- [ ] Markdown Parser (Step 6)
