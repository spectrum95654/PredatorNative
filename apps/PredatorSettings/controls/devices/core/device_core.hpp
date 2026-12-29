#pragma once

// Platform-neutral device model shared by the UI and operating-system providers.
// Keep Windows handles, API structs and UI types out of this header so that a
// future Linux provider can publish the same records.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace devices_core {

enum class Category : std::uint8_t {
    Serial = 0,
    Usb,
    Bluetooth,
    Display,
    Audio,
    Network,
    Storage,
    Usb4,
    PrinterScanner,
    Camera,
    Hid,
    Count
};

enum class Transport : std::uint8_t {
    Unknown = 0,
    Serial,
    Usb,
    Bluetooth,
    Display,
    Audio,
    Ethernet,
    Wifi,
    Nvme,
    Sata,
    Scsi,
    UsbStorage,
    Thunderbolt,
    Virtual
};

enum class State : std::uint8_t {
    Unknown = 0,
    Connected,
    Paired,
    Disconnected,
    Available,
    Disabled,
    Problem
};

struct DeviceRecord {
    // Keep these legacy display fields first to make the migration source-compatible
    // with existing provider aggregate initializers.
    std::wstring key, title, detail, port, manufacturer, driver, instance;

    Category category = Category::Usb;
    Transport transport = Transport::Unknown;
    State state = State::Unknown;

    // Stable identity supplied by the provider. Prefer instance IDs, interface
    // GUIDs or volume GUIDs; never use the display name as the identity.
    std::wstring hardware_id;
    std::wstring container_id;
    std::wstring location;
    std::wstring service;
    std::uint32_t problem_code = 0;
};

struct Diff {
    std::size_t added = 0;
    std::size_t removed = 0;
    std::size_t updated = 0;

    bool changed() const noexcept { return added || removed || updated; }
};

class Registry {
public:
    // Replaces the current snapshot, canonicalizes identities, merges exact
    // duplicates and returns the minimal set of observable changes.
    Diff replace(std::vector<DeviceRecord> snapshot);

    const std::vector<DeviceRecord> &records() const noexcept { return records_; }
    const DeviceRecord *find(Category category, const std::wstring &id) const;
    void clear() noexcept { records_.clear(); }

    static std::wstring identity(Category category, const std::wstring &id);

private:
    std::vector<DeviceRecord> records_;
};

} // namespace devices_core
