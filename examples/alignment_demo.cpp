///
/// alignment_demo.cpp — End-to-end demo: pick & place alignment test.
///
/// Simulates a production test flow:
///   1. Move stage to pick position
///   2. Vision: locate part
///   3. Check within tolerance
///   4. Gripper: pick
///   5. Move stage to place position
///   6. Gripper: release
///   7. Vision: verify placement
///
#include <mockrig/rig.h>
#include <mockrig/mock_rig.h>
#include <iostream>
#include <cmath>

int main() {
    std::cout << "=== MockRig: Pick & Place Alignment Demo ===\n\n";

    // --- Setup rig ---
    mockrig::MockRig rig;
    auto* xg     = rig.addVision("xg1", "192.168.0.10");
    auto* grip   = rig.addIO("gripper");
    auto* stage  = rig.addMotion("xy_stage");

    // Configure mock responses
    // Command 2 = locate part (returns x, y, angle)
    xg->whenCommand(2, {
        {"x",     100.482, 0.05},   // tolerance ±0.05mm
        {"y",     200.115, 0.05},
        {"angle", -0.003,  0.10},   // tolerance ±0.10°
    });
    // Command 15 = verify placement (returns offset_x, offset_y)
    xg->whenCommand(15, {
        {"offset_x", 0.008, 0.05},
        {"offset_y", -0.004, 0.05},
    });
    // Sensor: part is present
    grip->whenRead("part_present", true);

    // --- Open devices ---
    if (!rig.openAll()) {
        std::cerr << "FATAL: failed to open rig\n";
        return 1;
    }
    std::cout << "[OK] All devices open\n";

    // --- Step 1: Move to pick position ---
    std::cout << "\n[1] Moving stage to pick position (100, 200)...\n";
    stage->moveTo(100.0, 200.0);
    auto pos = stage->getPosition();
    std::cout << "    Position: (" << pos->x << ", " << pos->y << ")\n";

    // --- Step 2: Vision locate ---
    std::cout << "\n[2] Vision: locate part (CC, 2)...\n";
    auto loc = xg->runCommand(2, {100.0, 200.0, 0.0});
    for (const auto& m : loc) {
        std::cout << "    " << m.name << " = " << m.value << "\n";
    }

    // --- Step 3: Check within tolerance ---
    std::cout << "\n[3] Tolerance check...\n";
    bool allPass = true;
    for (const auto& m : loc) {
        double expected = (m.name == "x") ? 100.0 :
                          (m.name == "y") ? 200.0 : 0.0;
        m.pass = (std::abs(m.value - expected) <= m.tolerance);
        std::cout << "    " << m.name << ": |" << m.value
                  << " - " << expected << "| = "
                  << std::abs(m.value - expected)
                  << " " << (m.pass ? "✓" : "✗") << " (tol " << m.tolerance << ")\n";
        if (!m.pass) allPass = false;
    }
    if (!allPass) {
        std::cerr << "    RESULT: FAIL — out of tolerance\n";
        rig.closeAll();
        return 1;
    }
    std::cout << "    RESULT: PASS\n";

    // --- Step 4: Gripper pick ---
    std::cout << "\n[4] Gripper: check sensor & pick...\n";
    if (!grip->readDigital("part_present")) {
        std::cerr << "    FAIL: no part detected\n";
        rig.closeAll();
        return 1;
    }
    std::cout << "    Part present: yes\n";
    grip->writeDigital("claw", true);  // close
    std::cout << "    Gripper: CLOSED (pick)\n";

    // --- Step 5: Move to place position ---
    std::cout << "\n[5] Moving stage to place position (350, 450)...\n";
    stage->moveTo(350.0, 450.0);
    pos = stage->getPosition();
    std::cout << "    Position: (" << pos->x << ", " << pos->y << ")\n";

    // --- Step 6: Gripper release ---
    std::cout << "\n[6] Gripper: release...\n";
    grip->writeDigital("claw", false);  // open
    std::cout << "    Gripper: OPEN (place)\n";

    // --- Step 7: Verify placement ---
    std::cout << "\n[7] Vision: verify placement (CC, 15)...\n";
    auto verify = xg->runCommand(15);
    bool verifyPass = true;
    for (const auto& m : verify) {
        m.pass = (std::abs(m.value) <= m.tolerance);
        std::cout << "    " << m.name << " = " << m.value
                  << " " << (m.pass ? "✓" : "✗") << "\n";
        if (!m.pass) verifyPass = false;
    }

    // --- Summary ---
    std::cout << "\n=== " << (verifyPass ? "PASS" : "FAIL") << " ===\n";
    std::cout << "    Stage moves:  " << stage->moves().size() << "\n";
    std::cout << "    Vision calls: " << xg->calls().size() << "\n";
    std::cout << "    Gripper ops:  "
              << (grip->wasWritten("claw", true) ? "pick+release ✓" : "incomplete")
              << "\n";

    rig.closeAll();
    std::cout << "\nDone.\n";
    return verifyPass ? 0 : 1;
}
