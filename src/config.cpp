#include "config.h"

#include <Preferences.h>

namespace
{
    const char *kNamespace = "c64cyd";
}

bool AppConfig::findSavedPassword(const String &ssid, String &passwordOut) const
{
    for (int i = 0; i < saved_network_count; i++)
    {
        if (saved_ssids[i] == ssid)
        {
            passwordOut = saved_passwords[i];
            return true;
        }
    }
    return false;
}

void AppConfig::rememberNetwork(const String &ssid, const String &password)
{
    for (int i = 0; i < saved_network_count; i++)
    {
        if (saved_ssids[i] == ssid)
        {
            saved_passwords[i] = password;
            return;
        }
    }

    if (saved_network_count < kMaxSavedNetworks)
    {
        saved_ssids[saved_network_count] = ssid;
        saved_passwords[saved_network_count] = password;
        saved_network_count++;
        return;
    }

    // Table full and this is a new SSID: evict the oldest (index 0).
    for (int i = 1; i < kMaxSavedNetworks; i++)
    {
        saved_ssids[i - 1] = saved_ssids[i];
        saved_passwords[i - 1] = saved_passwords[i];
    }
    saved_ssids[kMaxSavedNetworks - 1] = ssid;
    saved_passwords[kMaxSavedNetworks - 1] = password;
}

void config_load(AppConfig &out)
{
    Preferences prefs;
    prefs.begin(kNamespace, /*readOnly=*/true);
    out.wifi_ssid = prefs.getString("wifi_ssid", "");
    out.wifi_password = prefs.getString("wifi_pass", "");
    out.ultimate_host = prefs.getString("u64_host", "");
    out.ultimate_password = prefs.getString("u64_pass", "");
    out.operator_callsign = prefs.getString("callsign", "");
    out.cs_cached_for = prefs.getString("cs_for", "");
    out.cs_name = prefs.getString("cs_name", "");
    out.cs_address_line1 = prefs.getString("cs_addr1", "");
    out.cs_address_line2 = prefs.getString("cs_addr2", "");
    out.cs_class = prefs.getString("cs_class", "");
    out.cs_grant_date = prefs.getString("cs_grant", "");
    out.cs_expiry_date = prefs.getString("cs_exp", "");
    out.cs_frn = prefs.getString("cs_frn", "");
    out.grid_square_for = prefs.getString("gs_for", "");
    out.grid_square = prefs.getString("gs_val", "");
    out.screensaver_enabled = prefs.getBool("ss_on", true);
    out.screensaver_timeout_sec = prefs.getInt("ss_sec", 60);
    out.espnow_friendly_name = prefs.getString("esn_name", "Ultimate - 01");

    out.saved_network_count = prefs.getInt("net_count", 0);
    if (out.saved_network_count < 0)
        out.saved_network_count = 0;
    if (out.saved_network_count > AppConfig::kMaxSavedNetworks)
        out.saved_network_count = AppConfig::kMaxSavedNetworks;
    for (int i = 0; i < out.saved_network_count; i++)
    {
        out.saved_ssids[i] = prefs.getString(("net" + String(i) + "s").c_str(), "");
        out.saved_passwords[i] = prefs.getString(("net" + String(i) + "p").c_str(), "");
    }
    prefs.end();
}

void config_save(const AppConfig &in)
{
    Preferences prefs;
    prefs.begin(kNamespace, /*readOnly=*/false);
    prefs.putString("wifi_ssid", in.wifi_ssid);
    prefs.putString("wifi_pass", in.wifi_password);
    prefs.putString("u64_host", in.ultimate_host);
    prefs.putString("u64_pass", in.ultimate_password);
    prefs.putString("callsign", in.operator_callsign);
    prefs.putString("cs_for", in.cs_cached_for);
    prefs.putString("cs_name", in.cs_name);
    prefs.putString("cs_addr1", in.cs_address_line1);
    prefs.putString("cs_addr2", in.cs_address_line2);
    prefs.putString("cs_class", in.cs_class);
    prefs.putString("cs_grant", in.cs_grant_date);
    prefs.putString("cs_exp", in.cs_expiry_date);
    prefs.putString("cs_frn", in.cs_frn);
    prefs.putString("gs_for", in.grid_square_for);
    prefs.putString("gs_val", in.grid_square);
    prefs.putBool("ss_on", in.screensaver_enabled);
    prefs.putInt("ss_sec", in.screensaver_timeout_sec);
    prefs.putString("esn_name", in.espnow_friendly_name);

    prefs.putInt("net_count", in.saved_network_count);
    for (int i = 0; i < in.saved_network_count; i++)
    {
        prefs.putString(("net" + String(i) + "s").c_str(), in.saved_ssids[i]);
        prefs.putString(("net" + String(i) + "p").c_str(), in.saved_passwords[i]);
    }
    prefs.end();
}

void config_clear()
{
    Preferences prefs;
    prefs.begin(kNamespace, /*readOnly=*/false);
    prefs.clear();
    prefs.end();
}
