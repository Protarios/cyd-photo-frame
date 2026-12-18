#pragma once

struct OfflineBoot {
    bool card = false;
    bool gift = false;
    bool wifiPreference = false;

    bool wifi() const { return wifiPreference && !card && !gift; }
    bool cache(bool configured) const { return configured && !card; }

    template<class Storage>
    bool read(Storage &sd, bool updateOK) {
        const char *once = "/offline_once.txt";
        bool single = sd.exists(once);
        card = single || sd.exists("/offline.txt");
        return !single || !updateOK || sd.remove(once);
    }
};

inline OfflineBoot &offlineBoot() {
    static OfflineBoot state;
    return state;
}
