#include "espnow_state.h"

#include <Arduino.h>
#include <WiFi.h>
#include <cstring>
#include <esp_now.h>
#include <lvgl.h>

#include "app_state.h"

namespace
{
    bool s_enabled = false;

    SM_KnownDevice s_known_devices[kMaxKnownDevices];
    int s_known_device_count = 0;

    constexpr uint16_t kFirmwareVersionMajor = 0;
    constexpr uint16_t kFirmwareVersionMinor = 1;

    const uint8_t kBroadcastMac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

    uint16_t s_next_sequence = 0;

    void fill_local_identity(SM_DeviceIdentity &out)
    {
        out.deviceID = espnow_local_device_id();
        out.deviceType = SM_DEVICE_C64_ULTIMATE_GATEWAY;
        out.protocolVersion = 1;
        out.firmwareVersionMajor = kFirmwareVersionMajor;
        out.firmwareVersionMinor = kFirmwareVersionMinor;
        strncpy(out.friendlyName, g_config.espnow_friendly_name.c_str(), sizeof(out.friendlyName) - 1);
        out.friendlyName[sizeof(out.friendlyName) - 1] = '\0';
    }

    // Builds header+payload into one buffer and broadcasts it. ESP-NOW caps
    // a packet at 250 bytes total; every payload struct in
    // espnow_protocol.h is sized to leave room for the 14-byte header
    // within that, so this doesn't separately re-check the limit.
    bool send_broadcast(SM_MessageType type, const void *payload, uint16_t payloadLen)
    {
        uint8_t buf[250];
        if (sizeof(SM_Header) + payloadLen > sizeof(buf))
            return false;

        SM_Header header;
        header.version = 1;
        header.messageType = type;
        header.sourceID = espnow_local_device_id();
        header.destinationID = 0xFFFFFFFF; // broadcast
        header.sequence = s_next_sequence++;
        header.payloadLength = payloadLen;

        memcpy(buf, &header, sizeof(header));
        if (payloadLen > 0)
            memcpy(buf + sizeof(header), payload, payloadLen);

        return esp_now_send(kBroadcastMac, buf, sizeof(header) + payloadLen) == ESP_OK;
    }

    void send_discover()
    {
        send_broadcast(SM_DISCOVER, nullptr, 0);
    }

    void send_announce()
    {
        SM_DeviceIdentity identity;
        fill_local_identity(identity);
        send_broadcast(SM_ANNOUNCE, &identity, sizeof(identity));
    }

    void send_heartbeat()
    {
        SM_Heartbeat hb;
        fill_local_identity(hb.identity);
        hb.uptimeSeconds = millis() / 1000;
        hb.statusFlags = 0;
        send_broadcast(SM_HEARTBEAT, &hb, sizeof(hb));
    }

    void poll_heartbeat(lv_timer_t *)
    {
        send_heartbeat();
    }

    void on_espnow_recv(const uint8_t *, const uint8_t *data, int len)
    {
        if (len < static_cast<int>(sizeof(SM_Header)))
            return;

        SM_Header header;
        memcpy(&header, data, sizeof(header));
        if (header.version != 1)
            return; // unknown protocol version - ignore rather than misparse

        // Don't note ourselves - shouldn't normally happen (a device
        // doesn't receive its own broadcasts), but cheap to guard anyway.
        if (header.sourceID == espnow_local_device_id())
            return;

        const uint8_t *payload = data + sizeof(header);
        int payloadLen = len - static_cast<int>(sizeof(header));

        switch (header.messageType)
        {
        case SM_ANNOUNCE:
        {
            if (payloadLen < static_cast<int>(sizeof(SM_DeviceIdentity)))
                return;
            SM_DeviceIdentity identity;
            memcpy(&identity, payload, sizeof(identity));
            identity.friendlyName[sizeof(identity.friendlyName) - 1] = '\0';
            espnow_note_device_seen(identity.deviceID, identity.friendlyName, identity.deviceType);
            break;
        }
        case SM_HEARTBEAT:
        {
            if (payloadLen < static_cast<int>(sizeof(SM_Heartbeat)))
                return;
            SM_Heartbeat hb;
            memcpy(&hb, payload, sizeof(hb));
            hb.identity.friendlyName[sizeof(hb.identity.friendlyName) - 1] = '\0';
            espnow_note_device_seen(hb.identity.deviceID, hb.identity.friendlyName, hb.identity.deviceType);
            break;
        }
        case SM_DISCOVER:
            // Someone's asking who's out there - let them (and everyone
            // else) know immediately rather than waiting for our next
            // periodic heartbeat.
            send_announce();
            break;
        default:
            break; // not yet handled (capabilities/values/commands/etc.)
        }
    }
}

bool espnow_init()
{
    s_enabled = (esp_now_init() == ESP_OK);
    return s_enabled;
}

bool espnow_is_enabled()
{
    return s_enabled;
}

void espnow_start_messaging()
{
    if (!s_enabled)
        return;

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, kBroadcastMac, 6);
    peer.channel = 0; // use whatever channel the STA interface is already on
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    esp_now_add_peer(&peer);

    esp_now_register_recv_cb(on_espnow_recv);

    send_discover();
    lv_timer_create(poll_heartbeat, 10000, nullptr);
}

uint32_t espnow_local_device_id()
{
    uint8_t mac[6];
    WiFi.macAddress(mac);
    return (static_cast<uint32_t>(mac[2]) << 24) | (static_cast<uint32_t>(mac[3]) << 16) |
           (static_cast<uint32_t>(mac[4]) << 8) | static_cast<uint32_t>(mac[5]);
}

const char *espnow_local_friendly_name()
{
    return g_config.espnow_friendly_name.c_str();
}

void espnow_note_device_seen(uint32_t deviceID, const char *friendlyName, uint8_t deviceType)
{
    for (int i = 0; i < s_known_device_count; i++)
    {
        if (s_known_devices[i].deviceID == deviceID)
        {
            strncpy(s_known_devices[i].friendlyName, friendlyName, sizeof(s_known_devices[i].friendlyName) - 1);
            s_known_devices[i].friendlyName[sizeof(s_known_devices[i].friendlyName) - 1] = '\0';
            s_known_devices[i].deviceType = deviceType;
            s_known_devices[i].lastSeenMs = millis();
            return;
        }
    }

    int slot;
    if (s_known_device_count < kMaxKnownDevices)
    {
        slot = s_known_device_count;
        s_known_device_count++;
    }
    else
    {
        // Table full and this is a new device - evict whichever entry was
        // seen longest ago.
        slot = 0;
        for (int i = 1; i < kMaxKnownDevices; i++)
        {
            if (s_known_devices[i].lastSeenMs < s_known_devices[slot].lastSeenMs)
                slot = i;
        }
    }

    s_known_devices[slot].deviceID = deviceID;
    strncpy(s_known_devices[slot].friendlyName, friendlyName, sizeof(s_known_devices[slot].friendlyName) - 1);
    s_known_devices[slot].friendlyName[sizeof(s_known_devices[slot].friendlyName) - 1] = '\0';
    s_known_devices[slot].deviceType = deviceType;
    s_known_devices[slot].lastSeenMs = millis();
}

int espnow_known_device_count()
{
    return s_known_device_count;
}

const SM_KnownDevice *espnow_known_device(int index)
{
    if (index < 0 || index >= s_known_device_count)
        return nullptr;
    return &s_known_devices[index];
}
