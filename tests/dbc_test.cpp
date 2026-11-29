// Decoding checks for the DBC reader.
//
// The expected frames were encoded with cantools from dbc/cluster.dbc, so a
// pass here means the C++ side reads the bus exactly like the Python tools
// write it.

#include "can/dbc.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

int failures = 0;
int checks = 0;

void check(bool ok, const std::string& what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

std::vector<std::uint8_t> bytes(const char* hex)
{
    std::vector<std::uint8_t> out;
    for (const char* p = hex; p[0] && p[1]; p += 2) {
        out.push_back(static_cast<std::uint8_t>(std::stoul(std::string(p, 2), nullptr, 16)));
    }
    return out;
}

void expectSignal(const dbc::Database& db, const char* message, const char* signal, const char* hex,
                  double expected)
{
    const std::string label = std::string(message) + "." + signal;
    const dbc::Message* msg = db.find(message);
    if (!msg) {
        check(false, label + ": message missing");
        return;
    }
    const dbc::Signal* sig = msg->signal(signal);
    if (!sig) {
        check(false, label + ": signal missing");
        return;
    }
    const auto data = bytes(hex);
    const auto raw = sig->extract(data.data(), data.size());
    if (!raw) {
        check(false, label + ": payload too short");
        return;
    }
    const double value = sig->scale(*raw);
    const bool ok = std::fabs(value - expected) < 1e-6 * std::max(1.0, std::fabs(expected));
    check(ok, label + " = " + std::to_string(value) + ", expected " + std::to_string(expected));
}

std::string readFile(const char* path)
{
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void clusterDbc()
{
    std::string error;
    const auto db = dbc::Database::parse(readFile(CLUSTER_DBC_PATH), &error);
    check(db.has_value(), "cluster.dbc parses: " + error);
    if (!db) {
        return;
    }

    check(db->messages().size() == 6, "six messages");
    check(db->find(0x160, false) != nullptr, "lookup by id");
    check(db->find(0x160, true) == nullptr, "standard and extended ids are separate");

    expectSignal(*db, "ENGINE_1", "EngineSpeed", "03366a0100000090", 3456.75);
    expectSignal(*db, "ENGINE_1", "ThrottlePosition", "03366a0100000090", 42.4);
    expectSignal(*db, "ENGINE_1", "EngineRunning", "03366a0100000090", 1);
    expectSignal(*db, "ENGINE_1", "Engine1Counter", "03366a0100000090", 9);

    // Motorola speed, signed Intel acceleration
    expectSignal(*db, "ABS_1", "VehicleSpeed", "303905d7f60000e0", 123.45);
    expectSignal(*db, "ABS_1", "AbsFault", "303905d7f60000e0", 1);
    expectSignal(*db, "ABS_1", "EscActive", "303905d7f60000e0", 0);
    expectSignal(*db, "ABS_1", "EscOff", "303905d7f60000e0", 1);
    expectSignal(*db, "ABS_1", "LongAcceleration", "303905d7f60000e0", -2.345);
    expectSignal(*db, "ABS_1", "Abs1Counter", "303905d7f60000e0", 14);

    expectSignal(*db, "TCM_1", "GearLever", "5380000000000000", 3);
    expectSignal(*db, "TCM_1", "GearActual", "5380000000000000", 5);
    expectSignal(*db, "TCM_1", "TransOilTemp", "5380000000000000", 88);

    expectSignal(*db, "ENGINE_2", "CoolantTemp", "9e0a18740b000000", 118);
    expectSignal(*db, "ENGINE_2", "OilPressure", "9e0a18740b000000", 0.4);
    expectSignal(*db, "ENGINE_2", "FuelLevel", "9e0a18740b000000", 9.6);
    expectSignal(*db, "ENGINE_2", "BatteryVoltage", "9e0a18740b000000", 11.6);
    expectSignal(*db, "ENGINE_2", "CheckEngine", "9e0a18740b000000", 1);
    expectSignal(*db, "ENGINE_2", "OilPressureLow", "9e0a18740b000000", 1);
    expectSignal(*db, "ENGINE_2", "CoolantOverheat", "9e0a18740b000000", 0);
    expectSignal(*db, "ENGINE_2", "ChargingFault", "9e0a18740b000000", 1);

    // 24-bit Motorola odometer across three bytes
    expectSignal(*db, "BODY_1", "TurnLeft", "2d41075b59000000", 1);
    expectSignal(*db, "BODY_1", "TurnRight", "2d41075b59000000", 0);
    expectSignal(*db, "BODY_1", "HighBeam", "2d41075b59000000", 1);
    expectSignal(*db, "BODY_1", "SeatbeltUnfastened", "2d41075b59000000", 1);
    expectSignal(*db, "BODY_1", "OutsideTemp", "2d41075b59000000", -7.5);
    expectSignal(*db, "BODY_1", "Odometer", "2d41075b59000000", 48213.7);

    expectSignal(*db, "DIAG_DTC", "DtcCount", "1302170200000000", 3);
    expectSignal(*db, "DIAG_DTC", "DtcIndex", "1302170200000000", 1);
    expectSignal(*db, "DIAG_DTC", "DtcCode", "1302170200000000", 0x0217);
    expectSignal(*db, "DIAG_DTC", "DtcStatus", "1302170200000000", 2);
    expectSignal(*db, "DIAG_DTC", "DtcCode", "2340350300000000", 0x4035);

    const dbc::Signal* lever = db->find("TCM_1")->signal("GearLever");
    check(lever && lever->nameOf(3) && *lever->nameOf(3) == "D", "value table: lever 3 is D");
    check(lever && lever->nameOf(7) == nullptr, "value table: unknown raw value");

    const dbc::Signal* speed = db->find("ABS_1")->signal("VehicleSpeed");
    check(speed && speed->unit == "km/h", "unit is kept");
    const auto shortFrame = bytes("30");
    check(speed && !speed->extract(shortFrame.data(), shortFrame.size()), "short payload is rejected");
}

void handWritten()
{
    const char* text =
        "BO_ 2566844158 EXT_MSG: 8 Node\n"
        " SG_ Temp : 7|12@0- (0.5,-10) [-100|100] \"C\" Node\n"
        " SG_ Raw64 : 0|64@1+ (1,0) [0|0] \"\" Node\n"
        "\n"
        "VAL_ 2566844158 Temp 0 \"Zero\" -1 \"MinusOne\" ;\n";
    std::string error;
    const auto db = dbc::Database::parse(text, &error);
    check(db.has_value(), "hand written dbc parses: " + error);
    if (!db) {
        return;
    }
    const dbc::Message* msg = db->find(0x18FEEEFE, true);
    check(msg != nullptr, "extended id with flag bit is recognised");
    if (!msg) {
        return;
    }
    const dbc::Signal* temp = msg->signal("Temp");
    // 12-bit signed Motorola, raw -3 -> 0xFFD -> bytes FF D0
    const auto data = bytes("ffd0000000000000");
    const auto raw = temp->extract(data.data(), data.size());
    check(raw && *raw == -3, "signed motorola raw");
    check(raw && std::fabs(temp->scale(*raw) - (-11.5)) < 1e-9, "signed motorola scaled");
    check(temp->nameOf(-1) && *temp->nameOf(-1) == "MinusOne", "negative value table entry");

    const auto full = bytes("0123456789abcdef");
    const auto raw64 = msg->signal("Raw64")->extract(full.data(), full.size());
    check(raw64 && static_cast<std::uint64_t>(*raw64) == 0xefcdab8967452301ull, "64-bit intel");

    const auto bad = dbc::Database::parse("BO_ 1 MSG: 8 X\n SG_ Broken : 0|8@1+ \"\"\n", &error);
    check(!bad.has_value(), "malformed signal is reported");
    check(error.rfind("line 2", 0) == 0, "error points at the line: " + error);
}

}  // namespace

int main()
{
    clusterDbc();
    handWritten();
    std::printf("%d/%d checks passed\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
