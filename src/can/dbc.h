#pragma once

// Minimal reader for Vector DBC files.
//
// Supports what an instrument cluster needs: messages (BO_), signals (SG_) in
// Intel and Motorola byte order, signed values, scaling, units and value
// tables (VAL_). Multiplexed signals are parsed but always decoded, so keep
// them out of the DBC used by the cluster. Everything else in the file is
// skipped.

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace dbc {

enum class ByteOrder { Intel, Motorola };

struct Signal {
    std::string name;
    int startBit = 0;
    int length = 0;
    ByteOrder order = ByteOrder::Intel;
    bool isSigned = false;
    double factor = 1.0;
    double offset = 0.0;
    double minimum = 0.0;
    double maximum = 0.0;
    std::string unit;
    std::map<std::int64_t, std::string> valueNames;

    // Reads the raw value from a frame payload. Returns nothing when the
    // payload is too short to contain the signal.
    std::optional<std::int64_t> extract(const std::uint8_t* data, std::size_t size) const;

    double scale(std::int64_t raw) const { return static_cast<double>(raw) * factor + offset; }

    // Name from the value table, or nullptr if the raw value has none.
    const std::string* nameOf(std::int64_t raw) const;
};

struct Message {
    std::uint32_t id = 0;  // CAN identifier without the extended-frame flag
    bool extended = false;
    std::string name;
    int size = 0;
    std::string sender;
    std::vector<Signal> signals;

    const Signal* signal(std::string_view signalName) const;
};

class Database {
public:
    // Parses DBC text. On failure returns nothing and, if `error` is given,
    // stores a message with the offending line number.
    static std::optional<Database> parse(std::string_view text, std::string* error = nullptr);

    const Message* find(std::uint32_t id, bool extended) const;
    const Message* find(std::string_view messageName) const;
    const std::vector<Message>& messages() const { return messages_; }

private:
    static std::uint64_t key(std::uint32_t id, bool extended)
    {
        return (static_cast<std::uint64_t>(extended) << 32) | id;
    }

    std::vector<Message> messages_;
    std::unordered_map<std::uint64_t, std::size_t> byId_;
};

}  // namespace dbc
