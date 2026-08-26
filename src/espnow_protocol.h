#pragma once

#include <cstdint>

// ShackMate ESP-NOW device discovery and control protocol - shared wire
// format for every ShackMate ESP32 device (this CYD panel, rotors, power
// controllers, SWR meters, weather stations, display/button panels, etc).
// See ESPNOW_PROTOCOL.md at the project root for the full description.
// Send/receive isn't wired up yet (see espnow_state.h) - this file is the
// data model only.
//
// ESP-NOW payloads are capped at 250 bytes, which every struct here is
// sized to respect on its own - but a device with many capabilities (a
// rotor might advertise 10 values + 6 commands) won't fit them all in one
// SM_CAPABILITIES packet. That's why SM_CapabilitiesPayload carries a
// fragment index/count: the sender splits its full capability list across
// as many packets as needed, and a receiver reassembles by deviceID.

enum SM_MessageType : uint8_t
{
    // Discovery
    SM_DISCOVER = 0x01,             // broadcast: "who's out there?"
    SM_ANNOUNCE = 0x02,             // broadcast/reply: SM_DeviceIdentity
    SM_HEARTBEAT = 0x03,            // periodic broadcast: SM_Heartbeat
    SM_CAPABILITIES = 0x04,         // reply: SM_CapabilitiesPayload (possibly fragmented)
    SM_CAPABILITIES_REQUEST = 0x05, // unicast: "send me your capabilities"

    // Data
    SM_STATUS = 0x10,      // general status payload (device-specific)
    SM_VALUE = 0x11,       // SM_ValuePayload - one named value's current reading
    SM_SUBSCRIBE = 0x12,   // SM_SubscribeRequest - "push me updates for this value"
    SM_UNSUBSCRIBE = 0x13, // SM_SubscribeRequest (rate field ignored)

    // Commands
    SM_SET_VALUE = 0x20, // SM_ValuePayload - set a writable value
    SM_COMMAND = 0x21,   // SM_CommandPayload - trigger a named action

    // Responses
    SM_ACK = 0x30,   // SM_AckPayload - acknowledges a message by sequence #
    SM_ERROR = 0x31, // SM_ErrorPayload - reports a failure
};

// What kind of ShackMate device this is. Append-only: never renumber or
// reuse a value once devices with the old numbering exist in the field.
enum SM_DeviceType : uint8_t
{
    SM_DEVICE_GENERIC = 0,
    SM_DEVICE_C64_ULTIMATE_GATEWAY = 1, // this CYD panel
    SM_DEVICE_ANTENNA_ROTOR = 2,
    SM_DEVICE_AUX_POWER_CONTROLLER = 3,
    SM_DEVICE_SWR_METER = 4,
    SM_DEVICE_WEATHER_STATION = 5,
    SM_DEVICE_MESHTASTIC_INTERFACE = 6,
    SM_DEVICE_STATUS_DISPLAY = 7,
    SM_DEVICE_BUTTON_PANEL = 8,
};

// Data type of a single capability's value. Append-only, same as above.
enum SM_ValueType : uint8_t
{
    SM_VAL_BOOL = 0,
    SM_VAL_INT32 = 1,
    SM_VAL_UINT32 = 2,
    SM_VAL_FLOAT32 = 3,
    SM_VAL_COMMAND = 4, // no value - this capability is a command, not a readable/writable value
};

// Physical unit (or lack thereof) a capability's value is expressed in.
// SM_UNIT_ENUM means the value is one of a small fixed set of integers
// specific to that capability (e.g. Direction: 0=CW, 1=CCW), not a
// physical quantity - documented per-device, not by this protocol.
enum SM_Unit : uint8_t
{
    SM_UNIT_NONE = 0,
    SM_UNIT_DEGREES = 1,
    SM_UNIT_METERS = 2,
    SM_UNIT_METERS_PER_SEC = 3,
    SM_UNIT_VOLTS = 4,
    SM_UNIT_AMPS = 5,
    SM_UNIT_WATTS = 6,
    SM_UNIT_CELSIUS = 7,
    SM_UNIT_PERCENT = 8,
    SM_UNIT_HZ = 9,
    SM_UNIT_DBM = 10,
    SM_UNIT_ENUM = 11,
    SM_UNIT_BOOLEAN = 12,
};

enum SM_CapabilityFlags : uint8_t
{
    SM_CAP_READABLE = 0x01,
    SM_CAP_WRITABLE = 0x02,
};

// How often a subscriber wants pushed updates for a value.
enum SM_UpdateRate : uint8_t
{
    SM_RATE_ON_CHANGE = 0,
    SM_RATE_1HZ = 1,
    SM_RATE_5HZ = 2,
    SM_RATE_10HZ = 3,
    SM_RATE_FAST = 4, // "as fast as reasonable while the value is actively changing"
};

// Every packet transmitted over ESP-NOW starts with this, immediately
// followed by payloadLength bytes of one of the payload structs below
// (which one is determined by messageType).
#pragma pack(push, 1)
struct SM_Header
{
    uint8_t version;      // protocol version, currently 1
    uint8_t messageType;  // SM_MessageType

    uint32_t sourceID;      // sender's persistent device ID
    uint32_t destinationID; // recipient's device ID, or 0xFFFFFFFF for broadcast

    uint16_t sequence;      // sender-assigned, increments per message
    uint16_t payloadLength; // bytes of payload following this header
};
#pragma pack(pop)

// A device's identity - carried in SM_ANNOUNCE and embedded in
// SM_Heartbeat. deviceID is derived from the device's MAC address (see
// espnow_state.h's espnow_local_device_id()) so it's persistent without
// needing to be provisioned.
#pragma pack(push, 1)
struct SM_DeviceIdentity
{
    uint32_t deviceID;
    uint8_t deviceType;           // SM_DeviceType
    uint8_t protocolVersion;
    uint8_t firmwareVersionMajor;
    uint8_t firmwareVersionMinor;
    char friendlyName[24]; // e.g. "Ultimate - 01" - null-terminated, null-padded
};
#pragma pack(pop)

#pragma pack(push, 1)
struct SM_Heartbeat
{
    SM_DeviceIdentity identity;
    uint32_t uptimeSeconds;
    uint8_t statusFlags; // device-specific (e.g. bit 0 = fault) - not yet defined
};
#pragma pack(pop)

// Describes one value or command a device exposes. minValue/maxValue only
// apply when valueType isn't SM_VAL_COMMAND; both 0 means "unbounded."
#pragma pack(push, 1)
struct SM_CapabilityDescriptor
{
    char name[16]; // e.g. "CurrentAZ", "SET_AZ" - null-terminated, null-padded
    uint8_t valueType; // SM_ValueType
    uint8_t unit;      // SM_Unit
    uint8_t flags;     // SM_CapabilityFlags bitmask
    float minValue;
    float maxValue;
};
#pragma pack(pop)

// A device's full capability list is announced as 1+ of these, all sharing
// the same deviceID, with fragmentIndex running 0..fragmentCount-1 - see
// the fragmentation note at the top of this file. Followed immediately by
// capabilityCount * SM_CapabilityDescriptor.
#pragma pack(push, 1)
struct SM_CapabilitiesPayload
{
    uint32_t deviceID;
    uint8_t fragmentIndex;
    uint8_t fragmentCount;
    uint8_t capabilityCount; // descriptors in *this* fragment
};
#pragma pack(pop)

#pragma pack(push, 1)
struct SM_SubscribeRequest
{
    uint32_t targetDeviceID;
    char capabilityName[16];
    uint8_t rate; // SM_UpdateRate - ignored for SM_UNSUBSCRIBE
};
#pragma pack(pop)

// One named value's current (or newly-requested) reading - used for both
// SM_VALUE (device -> subscriber) and SM_SET_VALUE (subscriber -> device).
// Which union member is valid is determined by the capability's valueType.
#pragma pack(push, 1)
struct SM_ValuePayload
{
    char capabilityName[16];
    uint8_t valueType; // SM_ValueType
    union
    {
        bool boolValue;
        int32_t int32Value;
        uint32_t uint32Value;
        float floatValue;
    };
};
#pragma pack(pop)

#pragma pack(push, 1)
struct SM_CommandPayload
{
    char commandName[16];
    int32_t argument; // meaning is command-specific; 0 if unused
};
#pragma pack(pop)

#pragma pack(push, 1)
struct SM_AckPayload
{
    uint16_t acknowledgedSequence;
};
#pragma pack(pop)

#pragma pack(push, 1)
struct SM_ErrorPayload
{
    uint16_t failedSequence;
    uint8_t errorCode; // not yet enumerated
    char message[32];  // null-terminated, null-padded, human-readable detail
};
#pragma pack(pop)
