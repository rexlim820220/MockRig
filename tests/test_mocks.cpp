///
/// test_mocks.cpp — Self-contained unit tests for MockRig.
/// No external test framework required (plain assert + counters).
///
#include <mockrig/rig.h>
#include <mockrig/mock_rig.h>
#include <iostream>
#include <string>

static int testsPassed = 0;
static int testsFailed = 0;

#define CHECK(expr)                                                       \
    do {                                                                  \
        if (expr) { ++testsPassed; }                                       \
        else {                                                            \
            ++testsFailed;                                                \
            std::cerr << "  FAIL [" << __FILE__ << ":" << __LINE__        \
                      << "] " << #expr << "\n";                           \
        }                                                                 \
    } while (0)

#define CHECK_NEAR(a, b, eps) CHECK(std::abs((a) - (b)) < (eps))

// ---------------------------------------------------------------------------
// Test: MockVisionDevice basic flow
// ---------------------------------------------------------------------------
void test_vision_basic() {
    std::cout << "test_vision_basic\n";
    mockrig::MockVisionDevice dev({.id = "cam1", .address = "192.168.0.10"});

    CHECK(!dev.isOpen());
    dev.open();
    CHECK(dev.isOpen());

    // Configure response for command 2 (alignment)
    dev.whenCommand(2, {
        {"x", 100.523, 0.01},
        {"y", 200.087, 0.01},
        {"angle", -0.012, 0.05},
    });

    auto results = dev.runCommand(2, {100.5, 200.1, 0.0});
    CHECK(results.size() == 3);
    CHECK_NEAR(results[0].value, 100.523, 0.001);
    CHECK_NEAR(results[1].value, 200.087, 0.001);
    CHECK_NEAR(results[2].value, -0.012, 0.001);

    // Verify call history
    CHECK(dev.calls().size() == 2);  // open + runCommand
    CHECK(dev.calls()[1].action == "runCommand(2)");
    CHECK(dev.lastParams().size() == 3);
    CHECK_NEAR(dev.lastParams()[0], 100.5, 0.001);

    dev.close();
    CHECK(!dev.isOpen());
}

// ---------------------------------------------------------------------------
// Test: MockVisionDevice unconfigured command throws
// ---------------------------------------------------------------------------
void test_vision_unconfigured_throws() {
    std::cout << "test_vision_unconfigured_throws\n";
    mockrig::MockVisionDevice dev({.id = "cam1"});
    dev.open();

    bool threw = false;
    try {
        dev.runCommand(99);  // not configured
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
}

// ---------------------------------------------------------------------------
// Test: MockIODevice digital I/O
// ---------------------------------------------------------------------------
void test_io_basic() {
    std::cout << "test_io_basic\n";
    mockrig::MockIODevice dev({.id = "gripper"});
    dev.open();

    // Write then read back
    CHECK(dev.writeDigital("claw", true));
    CHECK(dev.readDigital("claw") == true);
    CHECK(dev.wasWritten("claw", true));

    // Configure a sensor input
    dev.whenRead("part_present", true);
    CHECK(dev.readDigital("part_present") == true);

    // Unconfigured channel throws
    bool threw = false;
    try {
        dev.readDigital("unknown");
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
}

// ---------------------------------------------------------------------------
// Test: MockMotionDevice move & position
// ---------------------------------------------------------------------------
void test_motion_basic() {
    std::cout << "test_motion_basic\n";
    mockrig::MockMotionDevice dev({.id = "stage"});
    dev.open();

    // Initial position
    auto pos = dev.getPosition();
    CHECK(pos.has_value());
    CHECK_NEAR(pos->x, 0.0, 0.001);
    CHECK_NEAR(pos->y, 0.0, 0.001);

    // Move
    CHECK(dev.moveTo(50.0, -30.0, 0.0));

    // Position should reflect target
    pos = dev.getPosition();
    CHECK(pos.has_value());
    CHECK_NEAR(pos->x, 50.0, 0.001);
    CHECK_NEAR(pos->y, -30.0, 0.001);

    // Verify move history
    CHECK(dev.moves().size() == 1);
    CHECK_NEAR(dev.moves()[0].x, 50.0, 0.001);
}

// ---------------------------------------------------------------------------
// Test: MockRig composition
// ---------------------------------------------------------------------------
void test_rig_composition() {
    std::cout << "test_rig_composition\n";
    mockrig::MockRig rig;

    auto* cam    = rig.addVision("xg1", "192.168.0.10");
    auto* grip   = rig.addIO("gripper");
    auto* stage  = rig.addMotion("xy_stage");

    // Open all
    CHECK(rig.openAll());
    CHECK(cam->isOpen());

    // Configure
    cam->whenCommand(15, {{"trigger", 1.0}});
    grip->whenRead("part_present", true);
    stage->setPosition(10.0, 20.0);

    // Full test sequence: detect → pick → place
    auto result = cam->runCommand(15);
    CHECK(result.size() == 1);

    CHECK(grip->readDigital("part_present"));
    CHECK(grip->writeDigital("claw", true));  // close gripper
    CHECK(grip->wasWritten("claw", true));

    CHECK(stage->moveTo(100.0, 200.0));
    auto pos = stage->getPosition();
    CHECK(pos.has_value());
    CHECK_NEAR(pos->x, 100.0, 0.001);
    CHECK_NEAR(pos->y, 200.0, 0.001);

    // Lookup by interface (polymorphism)
    mockrig::IVisionDevice* v = rig.vision("xg1");
    CHECK(v == cam);
    CHECK(rig.vision("nonexistent") == nullptr);

    rig.closeAll();
    CHECK(!cam->isOpen());
}

// ---------------------------------------------------------------------------
// Test: MockRig call reset
// ---------------------------------------------------------------------------
void test_call_reset() {
    std::cout << "test_call_reset\n";
    mockrig::MockVisionDevice dev({.id = "cam"});
    dev.open();
    dev.whenCommand(1, {{"val", 42.0}});

    dev.runCommand(1);
    CHECK(dev.calls().size() == 2);  // open + runCommand

    dev.resetCalls();
    CHECK(dev.calls().size() == 0);

    dev.runCommand(1);
    CHECK(dev.calls().size() == 1);
}

// ---------------------------------------------------------------------------
int main() {
    std::cout << "=== MockRig Test Suite ===\n\n";

    test_vision_basic();
    test_vision_unconfigured_throws();
    test_io_basic();
    test_motion_basic();
    test_rig_composition();
    test_call_reset();

    std::cout << "\n=== Results: "
              << testsPassed << " passed, "
              << testsFailed << " failed ===\n";

    return testsFailed > 0 ? 1 : 0;
}
