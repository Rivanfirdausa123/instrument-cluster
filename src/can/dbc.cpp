#include "can/dbc.h"

#include <charconv>
#include <regex>

namespace dbc {

namespace {

constexpr std::uint32_t kExtendedFlag = 0x80000000u;

// std::stod follows the C locale, which Qt sets from the environment. On a
// system with a comma decimal separator "0.25" would parse as 0, so numbers
// are read with from_chars, which is locale independent.
bool toDouble(const std::string& text, double& out)
{
    const char* begin = text.data();
    const char* end = begin + text.size();
    while (begin < end && *begin == ' ') {
        ++begin;
    }
    if (begin < end && *begin == '+') {
        ++begin;
    }
    const auto result = std::from_chars(begin, end, out);
    return result.ec == std::errc{};
}

template <typename T>
bool toInt(const std::string& text, T& out)
{
    const auto result = std::from_chars(text.data(), text.data() + text.size(), out);
    return result.ec == std::errc{};
}

std::string_view trim(std::string_view s)
{
    const auto first = s.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r");
    return s.substr(first, last - first + 1);
}

bool startsWith(std::string_view s, std::string_view prefix)
{
    return s.substr(0, prefix.size()) == prefix;
}

const std::regex& messagePattern()
{
    static const std::regex re(R"(^BO_\s+(\d+)\s+(\w+)\s*:\s*(\d+)\s+(\w+))");
    return re;
}

const std::regex& signalPattern()
{
    // SG_ Name [M|mN] : start|length@order sign (factor,offset) [min|max] "unit" receivers
    static const std::regex re(
        R"re(^SG_\s+(\w+)\s*(?:M|m\d+)?\s*:\s*(\d+)\|(\d+)@([01])([+-])\s*)re"
        R"re(\(\s*([^,]+),\s*([^)]+)\)\s*\[\s*([^|]*)\|\s*([^\]]*)\]\s*"([^"]*)")re");
    return re;
}

const std::regex& valuesPattern()
{
    static const std::regex re(R"(^VAL_\s+(\d+)\s+(\w+)\s+(.*);)");
    return re;
}

const std::regex& valuePairPattern()
{
    static const std::regex re(R"re((-?\d+)\s+"([^"]*)")re");
    return re;
}

}  // namespace

std::optional<std::int64_t> Signal::extract(const std::uint8_t* data, std::size_t size) const
{
    if (length <= 0 || length > 64) {
        return std::nullopt;
    }

    std::uint64_t value = 0;
    if (order == ByteOrder::Intel) {
        const int lastBit = startBit + length - 1;
        if (static_cast<std::size_t>(lastBit / 8) >= size) {
            return std::nullopt;
        }
        for (int i = length - 1; i >= 0; --i) {
            const int bit = startBit + i;
            value = (value << 1) | ((data[bit / 8] >> (bit % 8)) & 1u);
        }
    } else {
        // Motorola: the start bit is the most significant bit. Walk down
        // inside a byte, then jump to bit 7 of the next byte.
        int bit = startBit;
        for (int i = 0; i < length; ++i) {
            if (bit < 0 || static_cast<std::size_t>(bit / 8) >= size) {
                return std::nullopt;
            }
            value = (value << 1) | ((data[bit / 8] >> (bit % 8)) & 1u);
            bit = (bit % 8 == 0) ? bit + 15 : bit - 1;
        }
    }

    if (isSigned && length < 64 && ((value >> (length - 1)) & 1u)) {
        value |= ~std::uint64_t{0} << length;
    }
    return static_cast<std::int64_t>(value);
}

const std::string* Signal::nameOf(std::int64_t raw) const
{
    const auto it = valueNames.find(raw);
    return it == valueNames.end() ? nullptr : &it->second;
}

const Signal* Message::signal(std::string_view signalName) const
{
    for (const Signal& s : signals) {
        if (s.name == signalName) {
            return &s;
        }
    }
    return nullptr;
}

std::optional<Database> Database::parse(std::string_view text, std::string* error)
{
    Database db;
    Message* current = nullptr;
    int lineNumber = 0;

    auto fail = [&](const std::string& what) -> std::optional<Database> {
        if (error) {
            *error = "line " + std::to_string(lineNumber) + ": " + what;
        }
        return std::nullopt;
    };

    // Value tables can appear before or after the messages they refer to, so
    // they are applied once everything else is read.
    struct PendingValues {
        std::uint32_t rawId;
        std::string signal;
        std::string body;
    };
    std::vector<PendingValues> pendingValues;

    std::size_t pos = 0;
    while (pos <= text.size()) {
        const auto eol = text.find('\n', pos);
        const std::string_view rawLine =
            text.substr(pos, eol == std::string_view::npos ? std::string_view::npos : eol - pos);
        pos = (eol == std::string_view::npos) ? text.size() + 1 : eol + 1;
        ++lineNumber;

        const std::string line(trim(rawLine));
        if (line.empty()) {
            current = nullptr;
            continue;
        }

        std::smatch m;
        if (startsWith(line, "BO_ ")) {
            if (!std::regex_search(line, m, messagePattern())) {
                return fail("malformed BO_ line");
            }
            std::uint32_t rawId = 0;
            if (!toInt(m[1].str(), rawId)) {
                return fail("bad message id");
            }
            Message msg;
            msg.extended = (rawId & kExtendedFlag) != 0;
            msg.id = rawId & ~kExtendedFlag;
            msg.name = m[2].str();
            toInt(m[3].str(), msg.size);
            msg.sender = m[4].str();
            db.byId_[key(msg.id, msg.extended)] = db.messages_.size();
            db.messages_.push_back(std::move(msg));
            current = &db.messages_.back();
        } else if (startsWith(line, "SG_ ")) {
            if (!current) {
                return fail("SG_ outside of a message");
            }
            if (!std::regex_search(line, m, signalPattern())) {
                return fail("malformed SG_ line");
            }
            Signal sig;
            sig.name = m[1].str();
            toInt(m[2].str(), sig.startBit);
            toInt(m[3].str(), sig.length);
            sig.order = m[4].str() == "1" ? ByteOrder::Intel : ByteOrder::Motorola;
            sig.isSigned = m[5].str() == "-";
            if (!toDouble(m[6].str(), sig.factor) || !toDouble(m[7].str(), sig.offset)) {
                return fail("bad factor or offset for " + sig.name);
            }
            toDouble(m[8].str(), sig.minimum);
            toDouble(m[9].str(), sig.maximum);
            sig.unit = m[10].str();
            if (sig.length < 1 || sig.length > 64) {
                return fail("signal " + sig.name + " has invalid length");
            }
            current->signals.push_back(std::move(sig));
        } else if (startsWith(line, "VAL_ ")) {
            if (std::regex_search(line, m, valuesPattern())) {
                std::uint32_t rawId = 0;
                if (toInt(m[1].str(), rawId)) {
                    pendingValues.push_back({rawId, m[2].str(), m[3].str()});
                }
            }
            current = nullptr;
        } else {
            current = nullptr;
        }
    }

    for (const PendingValues& pv : pendingValues) {
        const auto it = db.byId_.find(key(pv.rawId & ~kExtendedFlag, (pv.rawId & kExtendedFlag) != 0));
        if (it == db.byId_.end()) {
            continue;
        }
        for (Signal& sig : db.messages_[it->second].signals) {
            if (sig.name != pv.signal) {
                continue;
            }
            for (std::sregex_iterator v(pv.body.begin(), pv.body.end(), valuePairPattern()), end; v != end; ++v) {
                std::int64_t raw = 0;
                if (toInt((*v)[1].str(), raw)) {
                    sig.valueNames[raw] = (*v)[2].str();
                }
            }
        }
    }

    return db;
}

const Message* Database::find(std::uint32_t id, bool extended) const
{
    const auto it = byId_.find(key(id, extended));
    return it == byId_.end() ? nullptr : &messages_[it->second];
}

const Message* Database::find(std::string_view messageName) const
{
    for (const Message& msg : messages_) {
        if (msg.name == messageName) {
            return &msg;
        }
    }
    return nullptr;
}

}  // namespace dbc
