#pragma once
///
/// mockrig::rig — Abstract hardware interfaces for test automation.
///
/// Each device type defines the operations your test code needs.
/// Production: implement against real hardware (TCP, serial, GPIO).
/// Development / CI: use the Mock implementations (zero hardware required).
///
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>

namespace mockrig {

// ---------------------------------------------------------------------------
// Common types
// ---------------------------------------------------------------------------

/// Numeric result from a device query.
struct Measurement {
    std::string name;
    double      value;
    double      tolerance = 0.0;   // acceptable deviation from expected
    bool        pass  = false;     // filled after validation
};

/// Configuration for a device (IP, port, COM, etc.)
struct DeviceConfig {
    std::string id;          // unique identifier within a rig
    std::string address;     // e.g., "192.168.0.10" or "COM3"
    int         port        = 0;
    int         timeoutMs   = 5000;
};

// ---------------------------------------------------------------------------
// Abstract device interfaces
// ---------------------------------------------------------------------------

/// A vision controller (e.g., Keyence XG-X, Cognex, HikRobot).
class IVisionDevice {
public:
    virtual ~IVisionDevice() = default;
    virtual bool  open()   = 0;
    virtual void  close()  = 0;
    virtual bool  isOpen() const = 0;

    /// Send a command and collect numeric results.
    /// @param commandId  device-specific command number
    /// @param params     input parameters (e.g., expected position)
    /// @return           measurement results, or empty on error
    virtual std::vector<Measurement> runCommand(int commandId,
                                                const std::vector<double>& params = {}) = 0;
};

/// Digital I/O (sensors, actuators, grippers).
class IIODevice {
public:
    virtual ~IIODevice() = default;
    virtual bool  open()  = 0;
    virtual void  close() = 0;

    virtual bool  writeDigital(const std::string& channel, bool level) = 0;
    virtual bool  readDigital(const std::string& channel)              = 0;
};

/// Positional motion (stage, robot arm, conveyor).
class IMotionDevice {
public:
    virtual ~IMotionDevice() = default;
    virtual bool  open()  = 0;
    virtual void  close() = 0;

    /// Move to absolute position. Blocks until complete (or timeout).
    virtual bool moveTo(double x, double y, double z = 0.0) = 0;

    /// Query current position.
    struct Position { double x, y, z; };
    virtual std::optional<Position> getPosition() const = 0;
};

// ---------------------------------------------------------------------------
// Rig: top-level container for a set of devices
// ---------------------------------------------------------------------------

/// A "rig" is a collection of devices that work together in a test setup.
/// Example: one vision camera + one gripper + one XY stage.
class Rig {
public:
    virtual ~Rig() = default;

    virtual bool openAll()  = 0;
    virtual void closeAll() = 0;

    virtual IVisionDevice* vision(const std::string& id)  = 0;
    virtual IIODevice*     io(const std::string& id)      = 0;
    virtual IMotionDevice* motion(const std::string& id)  = 0;
};

} // namespace mockrig
