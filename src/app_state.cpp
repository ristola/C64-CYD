#include "app_state.h"

#include <SD.h>
#include <SPI.h>
#include <WiFi.h>

AppConfig g_config;
bool g_sd_ready = false;

void app_wifi_apply()
{
    if (!g_config.isWifiConfigured())
        return;

    WiFi.disconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.begin(g_config.wifi_ssid.c_str(), g_config.wifi_password.c_str());
}

namespace
{
    // TF_CS/TF_SPI_* come from the board's platformio boards/esp32-8048S043C.json
    // (BOARD_HAS_TF section), so these stay correct if the board target changes.
    SPIClass s_sd_spi(HSPI);
}

bool app_sd_init()
{
#ifdef BOARD_HAS_TF
    s_sd_spi.begin(TF_SPI_SCLK, TF_SPI_MISO, TF_SPI_MOSI, TF_CS);
    g_sd_ready = SD.begin(TF_CS, s_sd_spi);
#else
    g_sd_ready = false;
#endif
    return g_sd_ready;
}
