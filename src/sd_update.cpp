#include "sd_update.h"
#include <mbedtls/sha256.h>
#include <algorithm>
#include <Arduino.h>
#include <SD.h>
#include <TFT_eSPI.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

extern TFT_eSPI tft;
namespace SDUpdate {
static constexpr char target[32] = "CYD-FRAME-1/" SD_UPDATE_ENV;
static constexpr char path[] = "/update.cyd";

static void status(const char *text) {
    Serial.printf("[SD update] %s\n", text);
    tft.fillScreen(TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(text, tft.width()/2, tft.height()/2, 2);
}

static bool install(File &file) {
    char header[32];
    auto running = esp_ota_get_running_partition();
    auto slot = esp_ota_get_next_update_partition(nullptr);
    if (!running || !slot || running == slot ||
        file.read(reinterpret_cast<uint8_t *>(header), sizeof(header)) != sizeof(header))
        return false;
    size_t size = file.size() - sizeof(header);
    if (!compatible(header, target, size, slot->size)) return false;

    // ESP32 app images carry their own SHA-256 trailer. Compare it before
    // erasing anything, even when the card cannot be written after reboot.
    uint8_t expected[32], current[32], app[24];
    if (file.read(app, sizeof(app)) != sizeof(app) || app[0] != 0xe9 ||
        app[12] || app[13] || app[23] != 1 || !file.seek(size) ||
        file.read(expected, 32) != 32 || !file.seek(sizeof(header)) ||
        esp_partition_get_sha256(running, current) != ESP_OK) return false;
    bool alreadyRunning = !memcmp(expected, current, 32);

    // Reject a damaged copy before erasing the inactive app slot.
    status("Checking SD update");
    uint8_t buffer[1024];
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    bool ok = mbedtls_sha256_starts_ret(&sha, 0) == 0;
    for (size_t left = size - 32; ok && left;) {
        size_t count = std::min(sizeof(buffer), left);
        ok = file.read(buffer, count) == count &&
             mbedtls_sha256_update_ret(&sha, buffer, count) == 0;
        left -= count;
        if (left % 65536 < count) delay(1);
    }
    ok = ok && mbedtls_sha256_finish_ret(&sha, current) == 0;
    mbedtls_sha256_free(&sha);
    if (!ok || memcmp(current, expected, 32) || !file.seek(sizeof(header))) return false;
    if (alreadyRunning) {
        // Only consume a fully verified package matching the running partition.
        file.close();
        if (!SD.remove(path)) {
            status("Cannot remove update.cyd");
            delay(1800);
        }
        return true;
    }
    status("Updating - keep power on");
    esp_ota_handle_t handle;
    if (esp_ota_begin(slot, size, &handle) != ESP_OK) return false;
    int last = -1;
    for (size_t done = 0; done < size;) {
        size_t count = std::min(sizeof(buffer), size - done);
        if (file.read(buffer, count) != count || esp_ota_write(handle, buffer, count) != ESP_OK) {
            esp_ota_abort(handle);
            return false;
        }
        done += count;
        int percent = done * 100 / size;
        if (percent != last) {
            last = percent;
            tft.fillRect(20, tft.height()/2 + 24, (tft.width()-40)*percent/100, 8, TFT_GREEN);
            delay(1);
        }
    }
    file.close();
    status("Verifying firmware");
    // esp_ota_end validates the embedded image checksum and SHA-256.
    if (esp_ota_end(handle) != ESP_OK || esp_partition_get_sha256(slot, current) != ESP_OK ||
        memcmp(expected, current, 32) || esp_ota_set_boot_partition(slot) != ESP_OK) return false;
    status("Update OK - restarting");
    delay(800);
    ESP.restart();
    return true;
}

bool check() {
    if (!SD.exists(path)) return true;
#if defined(TFT_BL) && TFT_BL >= 0
    analogWrite(TFT_BL, 200);
#endif
    File file = SD.open(path);
    if (!file || file.isDirectory() || !install(file)) {
        status("Update failed - keeping firmware");
        delay(3000);
        return false;
    }
    return true;
}
}
