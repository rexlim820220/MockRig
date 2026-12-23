# MockRig

C++17 hardware abstraction & mock framework for **hardware-agnostic test automation**.
Develop against mocks, deploy to real devices — zero code changes.

## Problem

In industrial test automation, development and validation are often separated:
you write code in an office, then wait days for machine time to test on the real
rig. This kills iteration speed.

**MockRig solves this** by letting you write test logic against an abstract
interface, run it against mocks in your CI (or laptop), and swap to real
hardware in production — without changing a single line of test code.

## Architecture

```
┌─────────────────────────────────────────────────────┐
│  Your Test Code (alignment_demo.cpp, etc.)          │
│  Uses only IVisionDevice, IIODevice, IMotionDevice  │
└──────────────────────┬──────────────────────────────┘
                       │
          ┌────────────┴────────────┐
          │                         │
  ┌───────▼────────┐       ┌───────▼────────┐
  │  MockRig       │       │  RealRig       │
  │  (zero hardware)│       │  (TCP/serial/  │
  │  CI / laptop   │       │   GPIO, etc.)  │
  └────────────────┘       └────────────────┘
```

## Device Interfaces

| Interface | Purpose | Example |
|-----------|---------|---------|
| `IVisionDevice` | Send commands, get numeric results | Keyence XG-X, Cognex, HikRobot |
| `IIODevice` | Digital read/write (sensors, actuators) | Grippers, photo-eyes, solenoids |
| `IMotionDevice` | Move to position, query position | XY stage, robot arm |

## Quick Start

```cpp
#include <mockrig/rig.h>
#include <mockrig/mock_rig.h>

int main() {
    mockrig::MockRig rig;
    auto* xg    = rig.addVision("cam1", "192.168.0.10");
    auto* grip  = rig.addIO("gripper");
    auto* stage = rig.addMotion("xy_stage");

    // Configure mock behavior
    xg->whenCommand(2, {
        {"x", 100.523, 0.05},
        {"y", 200.087, 0.05},
    });
    grip->whenRead("part_present", true);

    rig.openAll();

    // Test logic — identical to production
    stage->moveTo(100, 200);
    auto result = xg->runCommand(2, {100.0, 200.0});
    bool pass = std::abs(result[0].value - 100.0) <= result[0].tolerance;

    // Verify calls
    assert(stage->moves().size() == 1);
    assert(grip->wasWritten("claw", true));

    rig.closeAll();
    return pass ? 0 : 1;
}
```

## Build

### Prerequisites
- CMake ≥ 3.15
- C++17 compiler (MSVC 2019+, GCC 9+, Clang 10+)
- No external dependencies (header-only)

### Build & Run Tests
```bash
cmake -B build
cmake --build build
cd build && ctest --output-on-failure
```

### Run the Demo
```bash
./build/alignment_demo
```

## Project Structure

```
include/mockrig/
├── rig.h          # Abstract interfaces (IVisionDevice, IIODevice, IMotionDevice, Rig)
└── mock_rig.h     # Mock implementations (MockVisionDevice, MockIODevice, etc.)

examples/
└── alignment_demo.cpp   # End-to-end pick & place demo

tests/
└── test_mocks.cpp       # Unit tests (self-contained, no GTest)
```

## Design Decisions

- **Header-only**: zero build complexity, easy to embed in any project
- **No external deps**: runs anywhere C++17 runs (CI containers, embedded hosts)
- **Call recording**: mocks log every call for test assertions
- **Configurable responses**: simulate success, specific values, or failure
- **RAII**: no resource leaks, deterministic cleanup

## Roadmap

- [ ] `RealVisionDevice` (Winsock2 TCP, XG-X protocol)
- [ ] `RealIODevice` (GPIO via libgpiod / Windows Win32)
- [ ] `RealMotionDevice` (Modbus TCP / vendor SDK)
- [ ] Scripted scenarios (YAML-defined test sequences)
- [ ] Result reporting (JSON/CSV output for MES integration)

## License

MIT — see [LICENSE](LICENSE).
