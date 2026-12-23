#pragma once
///
/// mockrig::mock — Mock implementations for hardware-free development & CI.
///
/// Each mock records its call history so tests can verify exactly what
/// commands were sent. Responses are pre-configurable to simulate
/// success, failure, or specific measured values.
///
#include "rig.h"
#include <unordered_map>
#include <deque>
#include <functional>
#include <cassert>

namespace mockrig {

// ---------------------------------------------------------------------------
// MockVisionDevice
// ---------------------------------------------------------------------------

class MockVisionDevice : public IVisionDevice {
public:
    explicit MockVisionDevice(const DeviceConfig& cfg) : cfg_(cfg) {}

    bool open() override { open_ = true; record("open"); return true; }
    void close() override { open_ = false; record("close"); }
    bool isOpen() const override { return open_; }

    /// Configure what runCommand() should return for a given command ID.
    void whenCommand(int commandId, std::vector<Measurement> result) {
        responses_[commandId] = std::move(result);
    }

    /// Configure runCommand() to fail (return empty vector).
    void whenCommandFails(int commandId) {
        responses_[commandId] = {};
    }

    std::vector<Measurement> runCommand(int commandId,
                                        const std::vector<double>& params = {}) override {
        record("runCommand(" + std::to_string(commandId) + ")");
        lastParams_ = params;

        auto it = responses_.find(commandId);
        if (it == responses_.end())
            throw std::runtime_error("MockVision: no response configured for command "
                                     + std::to_string(commandId));
        return it->second;
    }

    // --- Verification helpers ---

    struct CallRecord {
        std::string action;
        std::vector<double> params;
    };

    const std::vector<CallRecord>& calls() const { return calls_; }
    void resetCalls() { calls_.clear(); }

    const std::vector<double>& lastParams() const { return lastParams_; }

private:
    void record(const std::string& action, const std::vector<double>& p = {}) {
        calls_.push_back({action, p});
    }

    DeviceConfig cfg_;
    bool open_ = false;
    std::unordered_map<int, std::vector<Measurement>> responses_;
    std::vector<CallRecord> calls_;
    std::vector<double> lastParams_;
};

// ---------------------------------------------------------------------------
// MockIODevice
// ---------------------------------------------------------------------------

class MockIODevice : public IIODevice {
public:
    explicit MockIODevice(const DeviceConfig& cfg) : cfg_(cfg) {}

    bool open() override { open_ = true; return true; }
    void close() override { open_ = false; }

    /// Set what readDigital() returns for a channel.
    void whenRead(const std::string& channel, bool value) {
        states_[channel] = value;
    }

    bool writeDigital(const std::string& channel, bool level) override {
        states_[channel] = level;
        writes_[channel] = level;
        return true;
    }

    bool readDigital(const std::string& channel) override {
        auto it = states_.find(channel);
        if (it == states_.end())
            throw std::runtime_error("MockIO: channel '" + channel + "' not configured");
        return it->second;
    }

    // --- Verification helpers ---
    bool wasWritten(const std::string& channel, bool expectedLevel) const {
        auto it = writes_.find(channel);
        return it != writes_.end() && it->second == expectedLevel;
    }
    void reset() { writes_.clear(); states_.clear(); open_ = false; }

private:
    DeviceConfig cfg_;
    bool open_ = false;
    std::unordered_map<std::string, bool> states_;
    std::unordered_map<std::string, bool> writes_;
};

// ---------------------------------------------------------------------------
// MockMotionDevice
// ---------------------------------------------------------------------------

class MockMotionDevice : public IMotionDevice {
public:
    explicit MockMotionDevice(const DeviceConfig& cfg) : cfg_(cfg) {}

    bool open() override { open_ = true; return true; }
    void close() override { open_ = false; }

    /// Configure the position to "move to" (simulates the axis reaching target).
    void whenMoveTo(double x, double y, double z = 0.0) {
        target_ = {x, y, z};
    }

    /// Set current position (for getPosition() queries).
    void setPosition(double x, double y, double z = 0.0) {
        pos_ = {x, y, z};
    }

    bool moveTo(double x, double y, double z = 0.0) override {
        moves_.push_back({x, y, z});
        // Simulate: position becomes the target
        pos_ = {x, y, z};
        return true;
    }

    std::optional<Position> getPosition() const override {
        return pos_;
    }

    // --- Verification helpers ---
    const std::vector<Position>& moves() const { return moves_; }
    void reset() { moves_.clear(); pos_ = {0, 0, 0}; open_ = false; }

private:
    DeviceConfig cfg_;
    bool open_ = false;
    Position pos_{0, 0, 0};
    Position target_{0, 0, 0};
    std::vector<Position> moves_;
};

// ---------------------------------------------------------------------------
// MockRig: composes mock devices into a testable rig
// ---------------------------------------------------------------------------

class MockRig : public Rig {
public:
    MockRig() = default;
    explicit MockRig(std::string /*name*/) {}  // name reserved for future use

    // Factory: create a named mock device and register it.
    MockVisionDevice* addVision(const std::string& id,
                                const std::string& address = "192.168.0.10") {
        auto cfg = DeviceConfig{id, address, 8500};
        auto* dev = new MockVisionDevice(cfg);
        visionDevices_.emplace(id, dev);
        return dev;
    }

    MockIODevice* addIO(const std::string& id,
                        const std::string& address = "COM1") {
        auto cfg = DeviceConfig{id, address};
        auto* dev = new MockIODevice(cfg);
        ioDevices_.emplace(id, dev);
        return dev;
    }

    MockMotionDevice* addMotion(const std::string& id,
                                const std::string& address = "192.168.0.20") {
        auto cfg = DeviceConfig{id, address};
        auto* dev = new MockMotionDevice(cfg);
        motionDevices_.emplace(id, dev);
        return dev;
    }

    bool openAll() override {
        bool ok = true;
        for (auto& [id, d] : visionDevices_) ok = d->open() && ok;
        for (auto& [id, d] : ioDevices_)     ok = d->open() && ok;
        for (auto& [id, d] : motionDevices_) ok = d->open() && ok;
        return ok;
    }

    void closeAll() override {
        for (auto& [id, d] : visionDevices_) d->close();
        for (auto& [id, d] : ioDevices_)     d->close();
        for (auto& [id, d] : motionDevices_) d->close();
    }

    IVisionDevice* vision(const std::string& id) override {
        auto it = visionDevices_.find(id);
        return (it != visionDevices_.end()) ? it->second : nullptr;
    }
    IIODevice* io(const std::string& id) override {
        auto it = ioDevices_.find(id);
        return (it != ioDevices_.end()) ? it->second : nullptr;
    }
    IMotionDevice* motion(const std::string& id) override {
        auto it = motionDevices_.find(id);
        return (it != motionDevices_.end()) ? it->second : nullptr;
    }

    // Cleanup
    ~MockRig() override {
        for (auto& [id, d] : visionDevices_) delete d;
        for (auto& [id, d] : ioDevices_)     delete d;
        for (auto& [id, d] : motionDevices_) delete d;
    }

    // Non-copyable
    MockRig(const MockRig&) = delete;
    MockRig& operator=(const MockRig&) = delete;

private:
    std::unordered_map<std::string, MockVisionDevice*> visionDevices_;
    std::unordered_map<std::string, MockIODevice*>     ioDevices_;
    std::unordered_map<std::string, MockMotionDevice*> motionDevices_;
};

} // namespace mockrig
