#pragma once
#include <stdint.h>

// Both the captive portal and the touch picker poll from the main thread.
class NetworkScan {
    uint32_t since = 0;
    unsigned tries = 0;
    bool running = false;
    bool pending = false;
public:
    bool busy() const { return pending; }
    unsigned attempt() const { return tries; }

    void begin(uint32_t now) {
        if (pending) return;
        pending = true;
        tries = 0;
        since = now;
    }

    // Return true exactly once when results are ready for the caller to consume.
    template<class Radio>
    bool poll(Radio &radio, uint32_t now, int &count) {
        if (!pending) return false;
        if (!running) {
            // Let disconnect / STA startup finish before requesting a scan.
            if (now - since < (tries ? 500u : 300u)) return false;
            ++tries;
            // Listen for beacons on the second pass, even without probe replies.
            count = radio.scanNetworks(true, false, tries == 2, 400);
        } else {
            count = radio.scanComplete();
        }
        running = count == -1; // Arduino WIFI_SCAN_RUNNING
        if (running) return false;
        if (count <= 0 && tries < 3) {
            since = now;
            return false;
        }
        pending = false;
        return true;
    }
};
