# ShackMate ESP-NOW Device Discovery and Control Protocol

Wire protocol for ESP-NOW communication between ShackMate ESP32 devices -
this CYD panel, antenna rotors, power controllers, SWR meters, weather
stations, Meshtastic interfaces, status displays, button panels, and future
hardware. Goal: any new ShackMate device can announce "here I am, this is
what I am, these are the values I provide, and these are the commands you
can send me," with no central server, MQTT broker, or Internet connection
required.

Definitions live in [`src/espnow_protocol.h`](src/espnow_protocol.h) - this
document explains what they mean.

**Status:** discovery/presence is implemented (see
[`src/espnow_state.h`](src/espnow_state.h)) - on boot the CYD broadcasts
`SM_DISCOVER`, responds to others' `SM_DISCOVER` with `SM_ANNOUNCE`, sends
`SM_HEARTBEAT` every 10s, and tracks every device it hears from (by
`deviceID`, with last-seen time) in a local table shown on the ESP NOW page
in the hamburger drawer. Capabilities, subscriptions, and commands
(everything past "who's out there and what are they") are still data-model
only - not sent, received, or acted on yet.

## Transport

ESP-NOW is Espressif's connectionless, point-to-multipoint radio protocol.
It rides on the same 2.4GHz radio as Wi-Fi station mode and requires all
peers to be on the **same channel** - on a device that's also joined to a
Wi-Fi network, that's whatever channel its access point uses
(`WiFi.channel()`, shown on the ESP NOW page). A standalone node (no Wi-Fi
AP) will need some form of channel discovery/recovery to find the rest of
the network - not yet designed.

Every packet is an `SM_Header` immediately followed by `payloadLength`
bytes of a message-specific payload.

**250-byte payload limit.** ESP-NOW caps each packet at 250 bytes total.
A device with many capabilities (a rotor might advertise 10 values + 6
commands) won't fit its whole capability list in one `SM_CAPABILITIES`
packet - see "Capability announcement" below for how that's split.

## Device identity

```c
struct SM_DeviceIdentity {
    uint32_t deviceID;              // persistent, derived from MAC (see below)
    uint8_t  deviceType;            // SM_DeviceType
    uint8_t  protocolVersion;
    uint8_t  firmwareVersionMajor;
    uint8_t  firmwareVersionMinor;
    char     friendlyName[24];      // e.g. "Ultimate - 01"
};
```

`deviceID` is derived from the last 4 bytes of the device's Wi-Fi station
MAC address (`espnow_local_device_id()`) - persistent across reboots with
nothing to provision or store. `friendlyName` is currently hardcoded per
device (`"Ultimate - 01"` for this CYD); promoting it to a configurable,
persisted field is future work if multiple devices of the same type need
distinct names.

### Device types (`SM_DeviceType`)

Append-only - a value's meaning must never change once devices using it
exist in the field.

| Value | Name                          |
|-------|-------------------------------|
| 0     | `SM_DEVICE_GENERIC`           |
| 1     | `SM_DEVICE_C64_ULTIMATE_GATEWAY` (this CYD) |
| 2     | `SM_DEVICE_ANTENNA_ROTOR`     |
| 3     | `SM_DEVICE_AUX_POWER_CONTROLLER` |
| 4     | `SM_DEVICE_SWR_METER`         |
| 5     | `SM_DEVICE_WEATHER_STATION`   |
| 6     | `SM_DEVICE_MESHTASTIC_INTERFACE` |
| 7     | `SM_DEVICE_STATUS_DISPLAY`    |
| 8     | `SM_DEVICE_BUTTON_PANEL`      |

## Message types

### Discovery (0x01 - 0x0F)

| Value | Name                      | Payload                  | Purpose |
|-------|---------------------------|---------------------------|---------|
| 0x01  | `SM_DISCOVER`             | (none)                    | Broadcast: "who's out there?" - a freshly-powered device sends this so existing devices immediately re-announce, rather than waiting for their next heartbeat. |
| 0x02  | `SM_ANNOUNCE`              | `SM_DeviceIdentity`       | Broadcast, or unicast reply to `SM_DISCOVER`: "here I am." |
| 0x03  | `SM_HEARTBEAT`              | `SM_Heartbeat`            | Periodic broadcast: identity + uptime + status flags, so peers can track last-seen without a full re-announce. |
| 0x04  | `SM_CAPABILITIES`            | `SM_CapabilitiesPayload` + descriptors | Reply: this device's values/commands (see below). |
| 0x05  | `SM_CAPABILITIES_REQUEST`     | (none, or targeted via header's destinationID) | Unicast: "send me your capabilities." |

```c
struct SM_Heartbeat {
    SM_DeviceIdentity identity;
    uint32_t uptimeSeconds;
    uint8_t  statusFlags;   // device-specific, not yet defined
};
```

### Data (0x10 - 0x1F)

| Value | Name             | Payload               | Purpose |
|-------|------------------|-------------------------|---------|
| 0x10  | `SM_STATUS`       | device-specific         | General status, not yet formalized. |
| 0x11  | `SM_VALUE`         | `SM_ValuePayload`       | Push a single named value's current reading (e.g. in response to a subscription). |
| 0x12  | `SM_SUBSCRIBE`      | `SM_SubscribeRequest`   | "Push me updates for this capability at this rate" instead of the subscriber having to poll or the device having to broadcast everything constantly. |
| 0x13  | `SM_UNSUBSCRIBE`     | `SM_SubscribeRequest` (rate ignored) | Cancels a subscription. |

```c
enum SM_UpdateRate {
    SM_RATE_ON_CHANGE = 0,
    SM_RATE_1HZ, SM_RATE_5HZ, SM_RATE_10HZ,
    SM_RATE_FAST,   // as fast as reasonable while the value is actively changing
};

struct SM_SubscribeRequest {
    uint32_t targetDeviceID;
    char     capabilityName[16];
    uint8_t  rate;   // SM_UpdateRate
};
```

### Commands (0x20 - 0x2F)

| Value | Name          | Payload             | Purpose |
|-------|---------------|-----------------------|---------|
| 0x20  | `SM_SET_VALUE` | `SM_ValuePayload`     | Set a writable value. |
| 0x21  | `SM_COMMAND`    | `SM_CommandPayload`   | Trigger a named action (e.g. a rotor's `GO`, `STOP`, `PARK`). |

```c
struct SM_CommandPayload {
    char    commandName[16];
    int32_t argument;   // meaning is command-specific; 0 if unused
};
```

Per the original design goal, commands and configuration changes should
eventually use acknowledged, preferably encrypted unicast (ESP-NOW supports
per-peer encryption, at the cost of registering each peer) - not yet
implemented; today these message types exist only as definitions.

### Responses (0x30 - 0x3F)

| Value | Name       | Payload          | Purpose |
|-------|------------|--------------------|---------|
| 0x30  | `SM_ACK`    | `SM_AckPayload`    | Acknowledges a message by sequence number. |
| 0x31  | `SM_ERROR`   | `SM_ErrorPayload`  | Reports a failure processing a received message. |

```c
struct SM_AckPayload { uint16_t acknowledgedSequence; };

struct SM_ErrorPayload {
    uint16_t failedSequence;
    uint8_t  errorCode;   // not yet enumerated
    char     message[32];
};
```

## Capabilities

A capability is one named value or command a device exposes:

```c
struct SM_CapabilityDescriptor {
    char    name[16];      // e.g. "CurrentAZ", "SET_AZ"
    uint8_t valueType;     // SM_ValueType
    uint8_t unit;          // SM_Unit
    uint8_t flags;         // SM_CapabilityFlags bitmask
    float   minValue;      // range, if applicable; 0/0 = unbounded
    float   maxValue;
};
```

`SM_ValueType`: `SM_VAL_BOOL`, `SM_VAL_INT32`, `SM_VAL_UINT32`,
`SM_VAL_FLOAT32`, or `SM_VAL_COMMAND` (no value - this entry is an action,
not a readable/writable value).

`SM_Unit`: `SM_UNIT_NONE`, `_DEGREES`, `_METERS`, `_METERS_PER_SEC`,
`_VOLTS`, `_AMPS`, `_WATTS`, `_CELSIUS`, `_PERCENT`, `_HZ`, `_DBM`,
`_ENUM` (a small fixed set of integers specific to that capability, e.g.
Direction: 0=CW, 1=CCW - documented per-device, not by this protocol), or
`_BOOLEAN`.

`SM_CapabilityFlags`: `SM_CAP_READABLE` and/or `SM_CAP_WRITABLE`
(bitmask - a command-only entry would have neither set, or the protocol
could treat `SM_VAL_COMMAND` as implicitly neither; not yet decided).

### Capability announcement (fragmentation)

A device's full capability list may not fit in one 250-byte packet, so it's
sent as 1 or more `SM_CAPABILITIES` packets, all sharing the same
`deviceID`, `fragmentIndex` running `0 .. fragmentCount-1`:

```c
struct SM_CapabilitiesPayload {
    uint32_t deviceID;
    uint8_t  fragmentIndex;
    uint8_t  fragmentCount;
    uint8_t  capabilityCount;   // descriptors in *this* fragment
    // followed by capabilityCount * SM_CapabilityDescriptor
};
```

A receiver reassembles the full list by collecting all fragments for a
given `deviceID` before treating the capability set as complete.

### Worked example: antenna rotor

A `SM_DEVICE_ANTENNA_ROTOR` might advertise:

- Values: `CurrentAZ`, `CurrentEL` (degrees, readable), `TargetAZ`,
  `TargetEL` (degrees, readable+writable), `Moving`, `Fault`, `Parked`
  (bool, readable), `Direction`, `Speed` (enum/percent, readable).
- Commands: `SET_AZ`, `SET_EL`, `GO`, `STOP`, `PARK`, `JOG`.

A generic ShackMate display (this CYD, an M5 Dial, etc.) could discover the
rotor, read its capability list, and build a basic monitoring/control
screen automatically - without any rotor-specific code - by matching on
capability names, types, and units rather than hardcoding what a "rotor"
is.

## Local device table

Each device maintains a table of other devices it's seen (`SM_KnownDevice`
in `espnow_state.h`), keyed by `deviceID` with a last-seen timestamp,
refreshed by incoming `SM_ANNOUNCE`/`SM_HEARTBEAT` (once receive is wired
up). This is what lets an interface like the ESP NOW page show which
ShackMate devices are currently online.

## Not yet designed / open questions

- Sending/receiving `SM_CAPABILITIES` (and its fragmentation), `SM_VALUE`,
  `SM_SUBSCRIBE`/`SM_UNSUBSCRIBE`, `SM_SET_VALUE`, `SM_COMMAND`, and
  `SM_ACK`/`SM_ERROR` - discovery/presence (`SM_DISCOVER`, `SM_ANNOUNCE`,
  `SM_HEARTBEAT`) is the only part actually wired up so far.
- Encryption for unicast commands (ESP-NOW peer-encryption requires
  registering each peer, which the original design explicitly wants to
  avoid doing *permanently* for every device pair - possibly encrypt only
  while a command exchange is in progress).
- Channel auto-discovery/recovery for a standalone node with no Wi-Fi AP.
- Optional repeater/routing layer for coverage beyond direct radio range.
- `SM_STATUS` payload shape, `statusFlags` bit meanings, `errorCode`
  values.
- Bridging behavior for devices (like this CYD) that are simultaneously on
  Wi-Fi and ESP-NOW - e.g. publishing selected C64 Ultimate REST API data
  over ESP-NOW.
