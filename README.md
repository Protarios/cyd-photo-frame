# CYD Photo Frame · cydusb-gift

## Deutsche Anleitung für den CYD V3 mit zwei USB-Buchsen

Du liest die Anleitung für **cydusb-gift**. Dieses Projekt erweitert [nicholaswilde/cyd-photo-frame](https://github.com/nicholaswilde/cyd-photo-frame). Die folgenden drei Versionen verwenden dasselbe SD-Updateformat. Der Branch bestimmt den Funktionsumfang, die PlatformIO-Umgebung bestimmt die Hardware.

| Branch | Wann du ihn brauchst |
| --- | --- |
| [cyd2usb](https://github.com/Protarios/cyd-photo-frame/tree/cyd2usb) | Eine gemeinsame Diashow mit Bildern im Hauptverzeichnis |
| [cyd2usb-albums](https://github.com/Protarios/cyd-photo-frame/tree/cyd2usb-albums) | Zusätzlich datierte Alben, Albumauswahl am Bildschirm und Verwaltung im Browser |
| [cydusb-gift](https://github.com/Protarios/cyd-photo-frame/tree/cydusb-gift) | Zusätzlich ein zeitlich begrenztes Begrüßungsbild und ein dauerhaftes Startbild |

Alben und Geschenkmodus sind getrennte Erweiterungen. Der Wechsel der Firmware verschiebt keine Fotos. Für einen Wechsel zur Standard- oder Geschenkversion solltest du die gewünschten JPEGs ins Hauptverzeichnis kopieren.

- [Erste Installation mit VS Code und PlatformIO](#erste-installation-mit-vs-code-und-platformio)
- [Eine Karte mit Bildern und Firmware verschenken](#eine-karte-mit-bildern-und-firmware-verschenken)
- [WLAN und Startmodus pro Karte steuern](#wlan-und-startmodus-pro-karte-steuern)
- [Bedienung während der Diashow](#bedienung-während-der-diashow)
- [PIN und SD-Wartung](#pin-und-sd-wartung)
- [Startbild und Bildaufbereitung](#startbild-und-bildaufbereitung)
- [WLAN direkt am Rahmen oder mit dem Smartphone](#wlan-direkt-am-rahmen-oder-mit-dem-smartphone)
- [Zeitlich begrenztes Geschenkbild einrichten](#zeitlich-begrenztes-geschenkbild-einrichten)
- [Wenn etwas nicht funktioniert](#wenn-etwas-nicht-funktioniert)
- [English reference](#english-reference)

### Erste Installation mit VS Code und PlatformIO

1. Installiere in VS Code die Erweiterung **PlatformIO IDE**. Wähle auf GitHub den gewünschten Branch und lade ihn über **Code → Download ZIP** herunter. Entpacke die Datei.
2. Öffne in VS Code den Ordner, in dem `platformio.ini` liegt. Kopiere `config/secrets.h.example` nach `config/secrets.h`, falls die Datei fehlt. Für den Offlinebetrieb brauchst du kein WLAN einzutragen.
3. Verwende für den hier beschriebenen 2,8-Zoll-CYD V3 mit USB-C und Micro-USB **cyd_28r**. Dieses Profil verwendet ST7789, BGR-Farbreihenfolge, GPIO 21 für die Beleuchtung und den resistiven XPT2046-Touchcontroller über Software-SPI. Das Profil `cyd_28r_inv` verwendet einen anderen Displaytreiber (ILI9341).
4. Schließe das Board mit einem USB-Datenkabel an. Unter **PlatformIO → Project Tasks → cyd_28r** kompiliert **Build** die Firmware. **Upload** überträgt sie über USB. Schließe vorher einen eventuell offenen seriellen Monitor. **Monitor** zeigt danach das Startprotokoll mit 115200 Baud.

Alternativ funktionieren im PlatformIO-Terminal folgende Befehle. Ersetze `COM3` durch den Port deines Boards.

```sh
pio run -e cyd_28r
pio run -e cyd_28r -t upload --upload-port COM3
pio device monitor --port COM3 -b 115200
```

### Eine Karte mit Bildern und Firmware verschenken

Formatiere die microSD-Karte als FAT32. Sichere vorhandene Daten vorher. Für eine gewöhnliche Diashow genügen JPEGs im Hauptverzeichnis. Dieses Beispiel zeigt zusätzlich ein Update und einen einmaligen Offline-Start.

```text
/
├── update.cyd
├── offline_once.txt
├── Berge.jpg
├── See.jpg
└── boot/
    └── boot.jpg
```

1. Installiere vor dem Verschenken einmal eine Version mit SD-Updater. Bei älteren Geräten geht das über USB oder bei passendem Partitionslayout über die vorhandene Weboberfläche mit `firmware.bin`.
2. Baue für die nächste Karte den gewünschten Zielbranch mit **demselben Hardwareprofil**. Kopiere `.pio/build/cyd_28r/update.cyd` direkt ins Hauptverzeichnis. Der Web-Updater unter `/update` erwartet dagegen `firmware.bin`. Bootloader und Partitionstabelle gehören nicht auf die Karte.
3. Schalte den Rahmen aus, wechsle die Karte und schalte ihn ein. Während der Prüfung und des Schreibens muss die Stromversorgung angeschlossen bleiben. Der Fortschrittsbalken zeigt den Schreibvorgang in die zweite Firmwarepartition.
4. Nach dem Neustart prüft die laufende Firmware die Datei erneut und löscht `update.cyd`, wenn das Paket vollständig und identisch ist. Liegt dieselbe Firmware bereits auf dem Gerät, entfällt der Schreibvorgang. Ein abgelehntes Update bleibt für einen weiteren Versuch liegen.
5. Die neue Firmware liest die Fotos ein. Für eine Karte mit neuen JPEGs empfehlen sich **Normal** oder **Smart**. Der Ordner `boot` ist optional und gehört nicht zur Diashow.

**Sicherheit.** Der Rahmen verarbeitet Updates vor der PIN-Abfrage. Die SHA-256-Prüfung erkennt Übertragungsfehler. Sie bestätigt nicht, wer die Firmware erstellt hat. Verwende nur vertrauenswürdige Karten. Startet eine formal gültige Firmware nicht mehr, kann eine Wiederherstellung über USB nötig sein.

### WLAN und Startmodus pro Karte steuern

Lege eine leere Textdatei mit dem exakten Namen im Hauptverzeichnis an. Blende unter Windows die Dateinamenerweiterungen ein, damit keine doppelte Endung wie `offline.txt.txt` entsteht.

| Datei | Wirkung |
| --- | --- |
| Keine | Die gespeicherten Einstellungen gelten. Ein Firmwareupdate allein deaktiviert WLAN nicht. |
| `offline.txt` | Bei jedem Start mit dieser Karte bleibt der automatische WLAN-Start aus. Entfernen und neu starten beendet die Vorgabe. |
| `offline_once.txt` | Gilt für den nächsten Start, auch ohne Update. Nach einem erfolgreichen SD-Update zählt der erste Start der neuen Firmware. Der Rahmen löscht die Datei bei der Startprüfung. |

Beide Dateien erlauben auch bei gespeichertem **Cache**-Modus die Suche nach neuen JPEGs. **Smart** bleibt aktiv, falls ausgewählt. Die Schalter in den Einstellungen zeigen weiterhin deine gespeicherte Wahl. Wenn du etwa die Helligkeit änderst, bleiben WLAN und Startmodus erhalten. Bewusste Änderungen an diesen Einstellungen werden gespeichert.

Sind beide Dateien vorhanden, bleibt `offline.txt` wirksam. Schlägt das Update fehl, bleibt `offline_once.txt` für den nächsten Versuch erhalten. Kann die Karte nicht beschrieben werden, wiederholt sich der Offline-Start. Die Geschenkversion unterdrückt den WLAN-Start zusätzlich, solange `/boot/gift.jpg` vorhanden ist.

**Beispiel für einen Haushalt ohne WLAN.** Verwende `offline.txt`, wenn der Rahmen dauerhaft ohne Netzwerk laufen soll. Mit `offline_once.txt` kann beim zweiten Einschalten wieder das Einrichtungsportal erscheinen, falls WLAN gespeichert und das Netzwerk nicht erreichbar ist.

### Bedienung während der Diashow

| Position | Kurz tippen | Gedrückt halten |
| --- | --- | --- |
| Oben links | Heller, manuelle Regelung | 1,5 s für 100 % Helligkeit |
| Oben Mitte | Dateinamen ein- oder ausblenden | — |
| Oben rechts | Anzeigezeit um eine Sekunde erhöhen | — |
| Mitte links | Vorheriges Bild | — |
| Mitte | Pause oder Fortsetzen | Einstellungen öffnen |
| Mitte rechts | Nächstes Bild | Für spätere Downloads reserviert |
| Unten links | Dunkler, manuelle Regelung | 1,5 s für Automatik an oder aus |
| Unten Mitte | Zufallswiedergabe umschalten | — |
| Unten rechts | Anzeigezeit um eine Sekunde verringern | — |

Die Helligkeit ändert sich sofort. Im Automatikbetrieb übernimmt der Lichtsensor die Regelung. Bei Zonen mit Langdruck wird ein kurzer Tipp beim Loslassen erkannt. Die Anzeigezeit liegt zwischen 2 und 60 Sekunden. Bei aktiver Zufallswiedergabe wählt der Rahmen bereits das erste Foto zufällig. Dasselbe Foto kann dabei erneut erscheinen.

Unter **Settings → Menu hold** wählst du 1,5, 3, 5 oder 10 Sekunden für den Druck in der Mitte. Das gilt auch im Captive Portal. Ein kurzer Tipp auf den QR-Code wechselt dort die Ansicht. Wenn keine Bilder vorhanden sind, öffnet die Schaltfläche **Settings** das Menü direkt.

### PIN und SD-Wartung

- **Set PIN** verlangt zweimal dieselbe vier- bis sechsstellige Zahl. Bestätige jede Eingabe mit **OK**. Führende Nullen zählen. **Del** löscht eine Ziffer, **X** bricht ab. Nach fünf Fehlversuchen gilt eine Sperre von 30 Sekunden.
- **Change PIN** und **Remove PIN** verwalten den Schutz. Es gibt keine Master-PIN. Die PIN schützt das Gerätemenü und den Zugang zur SD-Wartung. Weboberfläche, MQTT, serielle Schnittstelle und SD-Updates bleiben davon unabhängig.
- **SD setup (restart)** startet das Wartungsmenü. Speichere vorher deine Änderungen. **Initialize /cache** legt den fehlenden Cache-Ordner an und erhält die Bilder. Eine leere Karte ist zulässig.
- **Format FAT32… → Erase entire SD** löscht alle Dateien einschließlich Startbildern und Alben. Bei einem Lesefehler formatiert der Rahmen die Karte niemals automatisch. Prüfe zuerst Sitz, Stromversorgung und Dateisystem.

### Startbild und Bildaufbereitung

| Boot mode | Ablauf und Einsatz |
| --- | --- |
| **Normal** | Prüft die Bildersammlung vor der Wiedergabe. Bei der Optimierung erscheinen Fortschritt und Bildzähler. Geeignet für neu bestückte Karten. |
| **Cache** | Verwendet vorbereitete RGB565-Dateien unter `/cache`. Neue JPEGs im Hauptverzeichnis werden in diesem Modus ohne Offline-Datei übergangen. |
| **Smart** | Nutzt nach Möglichkeit `/cache/smart.idx` für einen schnellen Start. Prüft die Sammlung während der Wiedergabe in kleinen Schritten. Beim ersten Start ist eine Verzeichnissuche nötig. |

**Bypass Image Optimization** überspringt die Vorabkonvertierung und deaktiviert die Hintergrundkonvertierung. Große JPEGs können beim direkten Anzeigen länger brauchen. Für vorbereitete Bilder werden je nach Ausrichtung unterschiedliche Abmessungen verwendet, beispielsweise `320x240` und `240x320`.

In **Cache** und **Smart** kannst du unter **Device Settings → Startup** zwischen **Status**, **Use current photo** und **Boot folder** wählen. Das aktuelle Foto wird über seinen Pfad gespeichert. Ein eigenes Startbild bleibt von der Diashow getrennt.

1. Wähle im Browser unter **Device Settings → Startup → Upload boot image** eine Datei aus. Prüfe die Vorschau und bestätige den Upload. Der Browser bereitet ein JPEG mit höchstens 960 Pixeln an der langen Seite vor.
2. Wähle **Boot folder**, stelle **Cache** oder **Smart** ein und bestätige **Save Settings & Reboot**.
3. Alternativ kopierst du `/boot/boot.jpg` direkt auf die Karte. Der Rahmen erzeugt beispielsweise `/boot/boot_320x240.raw` und eine Prüfsumme. Änderungen am Bild oder der Ausrichtung führen zur passenden Neuberechnung. Das Löschen des Diashow-Caches lässt das Startbild bestehen.

Das Startbild erscheint für mindestens 1,2 Sekunden. Fehlt es, erscheint die normale Ladeanzeige. Der gewöhnliche Foto-Upload ist für die Diashow vorgesehen.

### WLAN direkt am Rahmen oder mit dem Smartphone

Entferne vor der automatischen Verbindung eine dauerhafte Offline-Datei und beachte bei der Geschenkversion die Wirkung von `gift.jpg`.

- **Direkt am Display** über **Join WiFi (restart)** in den Einstellungen oder **Join WiFi** im Portal. Speichere andere Änderungen vorher. Der Scanner sucht nach sichtbaren 2,4-GHz-Netzen und versucht es bei Bedarf bis zu dreimal. Wähle die SSID. **1#** öffnet Ziffern und Sonderzeichen, **Show** und **Hide** wechseln zwischen Klartext und verdeckter Eingabe. Tippe auf **Connect** und nach erfolgreicher Verbindung auf **Restart**.
- **Mit dem Smartphone** über **WiFi → Save & Exit**. Ohne erreichbares gespeichertes Netz erscheint das Einrichtungsportal. Scanne den WLAN-QR-Code und tippe auf ihn, um den Code für die Portaladresse zu sehen. Bei einem geschützten Einrichtungsnetz verbindest du dich zuerst manuell. Falls das Portal nicht automatisch öffnet, rufe im Einrichtungsnetz `http://192.168.4.1/` auf.
- **Im Heimnetz** zeigt das grüne WLAN-Symbol in den Einstellungen die IP-Adresse. Öffne `http://<IP>/` im Browser. Unter `/upload` kannst du mehrere Fotos auswählen, die Warteschlange prüfen und mit **Upload All** übertragen. Warte auf **Done** und nutze **Restart Device**. Für ein Bootbild verwende den separaten Upload in den Geräteeinstellungen.

### Zeitlich begrenztes Geschenkbild einrichten

Kopiere zwei Baseline-JPEGs in den Ordner `/boot`. Für das Querformat des V3 sind 320 × 240 Pixel ideal. Die normalen Diashow-Fotos bleiben im Hauptverzeichnis.

```text
/boot/
├── gift.jpg
├── boot.jpg
└── gift.txt
```

- **gift.jpg** erscheint während der Geschenkzeit bei jedem Start für fünf Sekunden. Danach beginnt die normale Bildaufbereitung bzw. Wiedergabe. Das Geschenkbild bleibt während der Diashow ausgeblendet.
- **boot.jpg** erscheint ab dem ersten Start nach Ablauf für mindestens 1,2 Sekunden. Beide JPEGs haben getrennte RGB565-Caches. Lass beide Dateien auf der Karte, damit der dauerhafte Wechsel auch im normalen Startmodus greift.
- **gift.txt** ist optional. Trage genau einen Wert als einfachen Text ein. Ohne Datei gelten 72 Betriebsstunden. Bei einem ungültigen Wert wird das Geschenkbild übersprungen.

| Inhalt | Wirkung |
| --- | --- |
| `72h` | 72 eingeschaltete Stunden, auch über mehrere Starts verteilt |
| `48h` | 48 Betriebsstunden |
| `5x` | Die ersten fünf erfolgreichen Anzeigen des Geschenkbilds |
| `1m` | Eine Betriebsminute für einen Probelauf |

Ohne batteriegepufferte Uhr kennt das Gerät die Dauer einer Stromunterbrechung nicht. Bei täglich acht Stunden Betrieb entsprechen 72 Betriebsstunden etwa neun Nutzungstagen. Der ESP32 zählt ab der erfolgreichen Anzeige und speichert volle Minuten im internen Flash. Beim Ausschalten kann die letzte angefangene Minute verloren gehen. Während einer laufenden Diashow löst das Fristende keinen Neustart aus.

**Vor dem Verschenken testen.** Trage `1m` ein, lasse den Rahmen nach der Begrüßung etwa 75 Sekunden eingeschaltet und starte ihn neu. Jetzt sollte `boot.jpg` erscheinen. Schalte ihn aus und entferne nur `gift.txt`, um zum separaten 72-Stunden-Zähler zu wechseln. Ein bereits benutzter Zeitraum setzt seinen früheren Stand fort. `1h` und `60m` teilen sich einen Zähler. Der Austausch der SD-Karte oder des Fotos setzt ihn nicht zurück.

**WLAN im Geschenkmodus.** Solange `gift.jpg` vorhanden ist, überschreibt der Geschenkmodus das normale Startbild und verhindert den automatischen WLAN-Start auch nach Ablauf der Frist. Für die normale Weboberfläche entfernst du `gift.jpg` und gegebenenfalls die Offline-Dateien vor dem nächsten Start. Das dauerhafte Bild lässt sich dann unter **Device Settings → Startup** hochladen. Für weitere automatische Offline-Starts kannst du anschließend `gift.jpg` wieder auf die Karte kopieren.

### Wenn etwas nicht funktioniert

| Beobachtung | Prüfschritt |
| --- | --- |
| Farbiges Rauschen oder Streifen beim Start | Prüfe zuerst Displaycontroller und Hardwareprofil. Die beiden USB-Buchsen allein identifizieren den Controller nicht eindeutig. |
| Rot und Blau vertauscht, Schwarz und Weiß korrekt | Prüfe die RGB/BGR-Reihenfolge mit einem Testbild. Beim V3-Profil ist BGR bereits eingestellt. |
| `No Photos` trotz JPEGs | Prüfe Ordner, Dateiendung und Startmodus. Wähle **Normal** für den ersten Durchlauf. Verwende bei Dekodierfehlern ein kleines Baseline-JPEG. |
| Rahmen bleibt im WLAN-Portal | Tippe auf **Disable WiFi** oder verwende beim nächsten Start eine Offline-Datei. |
| SD-Update startet nicht | Prüfe die installierte Ausgangsversion, den Namen `/update.cyd`, das Hardwareprofil und das serielle Protokoll. Ein identisches Paket wird nur entfernt. |
| Einstellungen lassen sich schwer öffnen | Halte die Mitte ruhig für die eingestellte Dauer gedrückt. Die Eckgesten verwenden immer 1,5 Sekunden. |

## English reference

## Offline firmware updates by microSD

First install an SD-capable build once via USB. Existing devices with the standard two-slot `min_spiffs.csv` layout can also use their existing web updater with the application `firmware.bin`. A device without the SD updater cannot bootstrap itself from a card.

1. Build the desired branch for the same PlatformIO environment, e.g. `pio run -e cyd_28r`. Copy only `.pio/build/cyd_28r/update.cyd` to the root of a FAT32 card. All three editions (standard, albums and gift) can replace one another in either direction.
2. Add photos as usual. For a gift, add an empty `/offline.txt` to skip automatic Wi-Fi and cache-only startup while the card is inserted.
3. Insert the card with power off. Power on and leave it connected until the frame restarts. The updater checks the target and SHA-256, writes the inactive slot and verifies the app before selecting it. Settings and photos are retained.
4. After restart the running firmware verifies the complete package again and deletes `/update.cyd` if it matches the running app. An identical package is also removed without reflashing. Failed updates keep the file for retry. If removal fails, delete the file manually before reusing the card on a different version.

Use an empty `/offline_once.txt` for one offline startup. The frame consumes it after checking the update, on the new firmware's first boot if an update was installed. A failed update keeps the marker for retry. A write-protected card repeats offline mode until the marker can be removed. With both files present, `/offline.txt` continues to apply. Neither marker changes the Wi-Fi or cache preferences shown in Settings. Explicit settings edits are still saved. The gift edition also skips automatic Wi-Fi while `/boot/gift.jpg` exists.

On failure remove the card and check the package and power supply. A firmware that passes verification but fails at runtime may require USB recovery. Only use trusted cards. Updates run automatically before the settings PIN and SHA-256 detects corruption but does not authenticate the publisher.

## Offline gift edition (`cydusb-gift`)

Put regular slideshow JPEGs in the root of the FAT32 card. Add two baseline JPEGs in a folder named `boot`, ideally 320×240 in landscape orientation.

- `/boot/gift.jpg` activates offline startup and appears for five seconds on each boot during the gift period.
- `/boot/boot.jpg` replaces it for subsequent boots (1.2 seconds). Leave both files on the card. Each has a separate RGB565 cache.
- Optional `/boot/gift.txt` contains one plain text value. The default is `72h` of powered operation. Use `48h` for two days of runtime, `5x` for five successful gift displays or `1m` for a quick test. Invalid values skip the gift picture.

For a test, use `1m`, leave the frame on for 75 seconds after the greeting, then restart. Verify the permanent picture. Power off and remove only `gift.txt` to use the independent 72-hour counter. The ESP32 stores progress in NVS per duration or start count. Reusing the same duration resumes its counter even if you replace the JPEG or SD card. Erasing NVS clears all counters and settings.

Time starts when the greeting is displayed. The frame saves whole minutes, so the last partial minute can be lost when power is disconnected. Unpowered time cannot be measured. The slideshow continues normally at expiry. The next boot uses the permanent image.

While `gift.jpg` is present the frame skips automatic Wi-Fi startup and overrides the configured boot photo in every startup mode. Remove it to restore regular startup and use the web portal. Keep Normal or Smart mode for unprocessed slideshow JPEGs.

> [!WARNING]
> This project is currently in a `v0.X.X` development stage. Features and configurations are subject to change, and breaking changes may be introduced at any time.

## :hammer_and_wrench: Hardware Requirements

- **ESP32 Cheap Yellow Device (CYD)**:
  - **CYD 2.8" (Resistive)**: ESP32-2432S028R — 2.8″ 320×240 ST7789 LCD (dual-USB V3 profile) with XPT2046 resistive touch.
  - **CYD 3.5" (Capacitive)**: ESP32-3248S035C — 3.5″ 480×320 ST7796 LCD with GT911/CST820 capacitive touch.
- **Storage**: MicroSD card slot (SDHC up to 32 GB out-of-the-box; SDXC up to 2 TB supported when reformatted to FAT32).
- Micro-USB / USB-C cable for power and programming.

> [!WARNING]
> Due to SPI bus timing and hardware characteristics on the CYD board, the SD card may intermittently fail to mount on boot. Resetting or power cycling the device usually resolves the issue. See [#15](https://github.com/nicholaswilde/cyd-photo-frame/issues/15) for more details.

## :star: Features

- **High-Performance Caching:** Converts JPEGs to raw RGB565 images on boot, enabling under **60ms** rendering times.
- **Catppuccin Theme Flavors:** Fully dynamic Settings panel and slideshow background borders in Mocha, Macchiato, Frappé, or Latte.
- **Auto & Percentage-Based Brightness:** Easily control LCD backlight and onboard RGB LED brightness using percentage scales (10–100% for LCD, 0–100% for LED) across web and on-device UI, with optional room LDR light sensor auto-adjustment.
- **Wi-Fi & Captive Portal Manager:** Toggleable Wi-Fi support with automated Access Point fallback (`cyd-photo-frame-<mac>`) and Captive Portal configuration webpage (`192.168.4.1`) for setting network credentials. Includes dynamic connection status icon in the Settings panel header which opens a detailed Wi-Fi Info modal (SSID, IP, MAC address, RSSI) when tapped.
- **Remote HTTP File Upload:** Access a beautiful Catppuccin-themed webpage at `http://<device-ip>/upload` to manage files wirelessly! Supports drag-and-drop, multi-file sequential upload queues, queue removal, and on-demand device restarting to immediately render new photos. When uploading while on the "No Photos" screen, the device displays an active on-screen upload progress bar and status indicator without interrupting slideshow playback.
- **Over-The-Air (OTA) Firmware Updates:** Flash new firmware wirelessly directly from your browser at `http://<device-ip>/update` or via the web dashboard.
- **Dynamic Multi-Device Support:** Auto-detects device hardware targets (`ESP32-2432S028R` 2.8" or `ESP32-3248S035C` 3.5") across web interface headers and footers.
- **Unified Screen Design:** Consistent header typography, Catppuccin color palette, and structured vertical label layout across all system screens (Settings, Optimization, Wi-Fi Setup, SD Card Errors, Warnings, and confirmation modals).
- **Filename Banner Overlay:** Displays a clean, toggleable Catppuccin Mantle banner containing the current image name at the bottom of the screen.
- **Touch Navigation Zones:** Easily navigate images and access settings by tapping designated screen areas.
- **On-Screen Feedback Banners:** Displays a temporary top toast notification banner to confirm touch zone settings changes on-screen (e.g. brightness, interval, random mode, etc.) before auto-restoring the photo.
- **Settings Storage Management:** Clear the on-device photo cache directly from the Settings menu with an interactive confirmation prompt and visual progress bar tracking cache folder deletion.
- **Interactive Warning Screens:** Displays informative warning screens (such as "No Photos Found") equipped with a direct **⚙️ Settings** button to adjust device settings or configure Wi-Fi without rebooting.
- **REST API & Web Server Controls:** Read and update full device configurations via `/api/config` JSON endpoints, with the ability to toggle API server access on or off in the Settings panel.
- **MQTT & Home Assistant Auto-Discovery:** Full integration with Home Assistant via MQTT Discovery, exposing controls for LCD backlight, auto-brightness, random mode, filename banner overlay, inactivity sleep, bypass optimization, boot from cache, slideshow interval, theme flavor, screen orientation, playback controls (next, previous, pause/resume), and diagnostics (Wi-Fi RSSI, IP, MAC address, uptime, free heap, current image filename, and total images).

## :world_map: Touch Navigation Zones

The screen is divided into a 3x3 touch grid to control slideshow behavior and parameters directly:

| Zone | Action |
| --- | --- |
| **Middle-Left** | Show **previous** photo |
| **Middle-Right** | Show **next** photo |
| **Middle-Center (Tap)** | **Pause / Resume** slideshow |
| **Middle-Center (Long Press, default 1.5s)** | **Open Settings Menu** |
| **Top-Left (Tap)** | Increase brightness and switch to manual |
| **Top-Left (Hold 1.5s)** | Set manual brightness to 100% |
| **Bottom-Left (Hold 1.5s)** | Toggle automatic brightness |
| **Middle-Right (Hold 1.5s)** | Reserved for future downloads |
| **Bottom-Left (Tap)** | Decrease brightness and switch to manual |
| **Top-Center** | Toggle filename banner display |
| **Bottom-Center** | Toggle random slideshow mode |
| **Top-Right** | Increase slideshow interval (+1s) |
| **Bottom-Right** | Decrease slideshow interval (-1s) |

## Startup and boot image

Choose **Device Settings → Startup** in the browser or **Boot mode** in the device settings.

- **Normal** checks the library and prepares missing images before playback.
- **Cache** reads the existing RAW files in `/cache` instead of looking for JPEGs at the card root. It requires prepared photos.
- **Smart** starts from `/cache/smart.idx` when available. It falls back to a directory scan on the first run, then checks the card in small batches during playback. Size and modification time identify changed JPEGs. Smart creates per-image signatures on the first pass. Converting a large photo can briefly delay input. Touch interrupts conversion. **Bypass Image Optimization** disables background conversion.

In Cache and Smart mode the boot image replaces the loading message for at least 1.2 seconds after SD initialization. **Status** restores the standard screen. **Use current photo** stores the slideshow path when selected. **Boot folder** uses a separate picture outside the slideshow. Missing images fall back to the loading screen.

To upload a dedicated JPEG, select a file under **Device Settings → Startup → Upload boot image**, check the preview and click **Upload boot image**. The browser prepares a baseline JPEG up to 960 pixels on the long side. A successful upload immediately replaces `/boot/boot.jpg` and creates the display cache. Select **Cache** or **Smart** and click **Save Settings & Reboot** to activate the selection. The dashboard has no separate upload link for boot images.

Alternatively, place `/boot/boot.jpg` directly on the card. The frame generates `/boot/boot_320x240.raw` (or the matching display dimensions) and a checksum file. A changed JPEG or orientation causes a fresh conversion. A matching RGB565 big-endian RAW alone also works. Clearing the slideshow cache leaves the boot folder intact.

The REST API accepts `boot_mode` (Normal, Cache, Smart) and `boot_photo` (Status, Folder, Current or a slideshow path). Setting the mode restarts the frame. The old `boot_cache` boolean still selects Cache or Normal when no mode is supplied. MQTT supports `command/boot_mode` and `command/boot_photo` with corresponding state topics under `settings/`.


## :floppy_disk: SD Card Configuration

### Settings and maintenance

**Settings → Menu hold** sets the continuous center press for the slideshow and captive portal. Choose 1.5s (default), 3s, 5s or 10s and tap **Save & Exit**. The Settings button on the empty-card screen still opens with one tap. The web settings offer the same choices. Use `menu_hold_ms` (1500, 3000, 5000 or 10000) via `/api/config` or send `1.5s`, `3s`, `5s` or `10s` to MQTT `command/menu_hold` (state topic `settings/menu_hold`).

**Settings → Set PIN** protects the on-device settings menu. Enter 4–6 digits twice, pressing OK after each entry. Leading zeros count. X cancels and Del removes a digit. Changes take effect immediately. Open Settings again to use Change PIN or Remove PIN. Removal requires the current PIN. Five incorrect attempts trigger a 30-second delay. The SD setup shortcut also requests the PIN. This lock does not secure Wi-Fi, web configuration, MQTT, serial access or the removable card. There is no master PIN. Erasing ESP32 flash also clears saved settings and requires reflashing.

**Settings → SD setup (restart)** opens an offline maintenance menu. Save settings first and finish any uploads. The same button is available if mounting fails. Boot never formats automatically.

- **Initialize /cache** mounts the existing filesystem and creates the cache directory if missing. It preserves files.
- **Format FAT32...** shows a warning. **Cancel** returns without writing. **Erase entire SD** destroys all files and replaces the partition layout. Back up the card first and keep power connected until the result appears.
- **Restart** returns to the frame. An empty card still allows access to Settings.

### Preparing a card

1. Format your MicroSD card to **FAT32**.
   - **SDHC Cards (up to 32 GB):** Supported out-of-the-box when formatted as FAT32.
   - **SDXC Cards (64 GB, 128 GB, 256 GB+):** Supported on both CYD 2.8" and CYD 3.5", but **must be reformatted to FAT32** (e.g., using `FAT32 Format`, `guiformat`, or `mkfs.fat -F 32`). Standard `exFAT` or `NTFS` formats are **not supported** by the ESP32 `SD` library. Maximum FAT32 volume limit is **2 TB** (max single file size is **4 GB**).
2. Copy your images to the SD card:
   - **JPEGs (`.jpg`):** Place directly in the root directory (`/`) of the SD card.
   - **Raw RGB565 images (`.raw`):** Must be stored in the `/cache/` folder on the SD card (e.g. `/cache/image_320x240.raw`).
3. Plug the card into the CYD SD slot. In Normal mode with optimization enabled, the ESP32 will auto-detect any new JPEGs, scale them (downscaling larger images and upscaling smaller images) to fit the screen while keeping their aspect ratios, and cache them inside the `/cache/` directory.

> [!WARNING]
> **On-Device Optimization Speed & Bypass Mode:**
> On-device JPEG scaling and caching on the ESP32 takes significant time (~1 minute per photo for high-resolution images from modern phone cameras; e.g., processing 235 photos on a CYD 2.8" device took ~3 hours 49 minutes). 
> 
> You can **bypass this on-device optimization phase entirely** by toggling **Bypass Optimization** to **ON** in the Settings menu. When enabled, the device will skip boot-time scaling calculations and progress screens, booting directly into the slideshow. It is recommended to use the `scripts/prepare_images.py` script with the `--raw` flag to pre-generate and save raw RGB565 files directly into the SD card's `/cache` folder.

> [!NOTE]
> **Display Orientation & Caching:**
> The device now supports four orientations (Landscape, Portrait, Landscape Rev, Portrait Rev).
> Cached images are stored per resolution (e.g., `_320x240.raw` for landscape modes and `_240x320.raw` for portrait modes), so switching between orientations no longer requires clearing the cache. The cache can be manually cleared via the Settings menu or serial command, or automatically cleared upon theme flavor changes. 

## :signal_strength: Wi-Fi Setup & Captive Portal

**On the display:** Tap **Join WiFi** on the portal screen or **Join WiFi (restart)** in Settings, even with WiFi off. Save other edits first. The frame restarts into a dedicated picker. Enter the settings PIN if prompted before restart. Choose a visible 2.4 GHz network, type its password (use **1#** for digits and symbols) and tap **Connect**. Use **Show** and **Hide** to check the password. Open networks skip password entry. After a successful connection the frame saves the credentials and enables WiFi. Tap **Restart** to resume. **Back** returns to the list and **Cancel** restarts with existing settings.

**Using a phone:**

1. Open the **Settings** menu by long-pressing the center of the screen for the configured duration (default 1.5 seconds).
2. Toggle the **WiFi** switch to **ON**, then tap **Save & Exit**. The device will save your preference and reboot into Wi-Fi mode.
3. If no network credentials are configured yet (or if the saved network is out of range), the frame enters **Access Point (AP) Mode** and displays the setup screen on the TFT display prior to running photo calculation and optimization:
   - **AP SSID:** `cyd-photo-frame-<mac>` *(where `<mac>` is the last 4 digits of the MAC address)*
   - **IP Address:** `192.168.4.1`
4. Scan the Wi-Fi QR code on the display to join the open setup network. Tap the code to switch between Wi-Fi and the portal URL. For a password-protected setup network, join manually first. Only the URL code is displayed.
5. A captive portal page will pop up automatically (or navigate to `http://192.168.4.1/`), allowing you to scan local Wi-Fi networks and save your SSID and password.
6. Upon saving, credentials persist to NVS and the device reboots to connect to your network.
7. Wi-Fi status is displayed in real-time in the top-right header of the Settings menu:
   - **Green Icon:** Connected to Wi-Fi. Tapping the icon opens an interactive **Wi-Fi Info** screen displaying current network SSID, IP address, MAC address, and signal strength (RSSI).
   - **Yellow Icon:** Connecting or AP Mode active.
   - **Red Icon:** Disconnected or connection failed.

> [!NOTE]
> **Improv Wi-Fi Provisioning**
> The device supports [Improv Wi-Fi](https://www.improv-wifi.com/) provisioning over Serial. Please note that Improv is only active and available to detect your device when **WiFi is toggled ON** in the Settings menu.

## :cloud: Remote HTTP File Upload

The CYD Photo Frame hosts a built-in web server to allow wireless media management from your computer or smartphone when connected to Wi-Fi.

1. Turn on Wi-Fi in the Settings panel and note the **IP Address** assigned to the frame (tap the green Wi-Fi icon in the top right to view).
2. Open a web browser on any device on the same local network and navigate to: `http://<frame-ip-address>/upload`.
3. You will be greeted with a beautiful Catppuccin-themed drag-and-drop interface.
4. **Drag & Drop** multiple image files into the dashed area, or click to open your file browser.
5. The files are added to a **pending queue**. You can review the selected files and click the **"X"** button to remove any unwanted files.
6. Click **Upload All** to begin a sequential background upload directly to the device's SD Card. (If the device is currently on the "No Photos" screen, it will display a live progress bar tracking each file upload in real time.)
7. Once all uploads show as `Done` and the queue is finished, a **Restart Device** button will automatically appear. Click it to remotely reboot the frame, which forces it to rescan the SD card and instantly include your new photos in the slideshow!

## :arrows_counterclockwise: Over-The-Air (OTA) Firmware Updates

Update device firmware wirelessly without needing a USB cable.

1. Ensure Wi-Fi is enabled and connected on your CYD Photo Frame.
2. Open a web browser and navigate to `http://<frame-ip-address>/update` (or click **Firmware Update** from the web dashboard at `http://<frame-ip-address>/`).
3. Drag & drop your compiled `.bin` firmware file into the update page (or click to browse).
4. Click **Update Firmware**. A progress bar will track the upload.
5. Upon completion, the device automatically reboots into the new firmware version.

## :camera: Screenshots

### Device UI Showcase

| Screen | Landscape (320x240) |
|---|---|
| **Settings** | ![Settings](screenshots/current_settings.png) |
| **Access Point Mode** | ![AP Mode](screenshots/current_ap.png) |
| **Photo Optimization** | ![Optimization](screenshots/current_opt.png) |
| **Loading Slideshow** | ![Loading](screenshots/current_loading.png) |
| **Resuming Slideshow** | ![Resuming](screenshots/current_resuming.png) |
| **Clear Cache Prompt** | ![Clear Cache](screenshots/current_clear_cache.png) |
| **No Photos Warning** | ![Warning](screenshots/current_warn.png) |
| **SD Card Error** | ![SD Error](screenshots/current_sd_error.png) |

The device supports capturing the current screen as a standard 24-bit BMP image via HTTP or serial commands.

### Remote HTTP API & Screen Capture

> [!NOTE]
> Wi-Fi must be enabled and connected. The device IP is printed to serial on boot or displayed in the Settings screen Wi-Fi info modal.

**Capture Screenshot via HTTP:**
```bash
# Save directly to file
curl http://<CYD_DEVICE_IP>/screenshot -o screenshot.bmp

# Or run via Taskfile (requires CYD_DEVICE_IP in .env)
task screenshots
```

### REST API Settings Management

You can read and update the device configuration via the `/api/config` JSON REST API endpoint.

**GET `/api/config`**

Example response:
```json
{
  "brightness": 50,
  "auto_brightness": true,
  "slideshow_interval": 15,
  "random_mode": false,
  "show_filename": true,
  "inactivity_sleep": false,
  "theme_flavor": 0,
  "screen_orientation": 0,
  "menu_hold_ms": 1500,
  "led_brightness": 10,
  "led_enabled": true,
  "wifi_enabled": true,
  "api_server_enabled": true,
  "mqtt_enabled": false,
  "wifi_ssid": "Your_SSID",
  "wifi_password": "Your_Password",
  "bypass_opt": false,
  "boot_cache": false,
  "boot_mode": "Normal",
  "boot_photo": "Status",
  "mqtt_server": "",
  "mqtt_port": 1883,
  "mqtt_user": "",
  "mqtt_password": "",
  "ap_password": "",
  "mqtt_base_topic": "cyd/photo_frame/",
  "static_ip_enabled": false,
  "static_ip": "",
  "static_gateway": "",
  "static_subnet": "",
  "static_dns": ""
}
```

**POST `/api/config`**

Send a JSON payload with any combination of the fields above to update the configuration. The device will apply the settings and return `{"status":"ok"}`.

### Serial Commands

If the CYD is plugged into your computer via USB:
1. Open the PlatformIO Serial Device Monitor (at `115200` baud).
2. Press **`Ctrl + T`** then **`Ctrl + E`** to enable local line editing/input mode.
3. Type **`clear`** or **`clear_cache`** and press **`Enter`** to clear the image cache.
4. Type **`screenshot`** and press **`Enter`** to capture the LVGL Settings screen (saved as BMP on the SD card).
5. Type **`screenshot_tft`** and press **`Enter`** to capture the current raw TFT screen (e.g., Optimization) as BMP on the SD card.
6. The ESP32 will format/empty the `/cache` directory (for clear) or write the BMP file, then automatically reboot if the cache was cleared.

## :rocket: Getting Started

### Build this fork from source

Select the correct branch in this repository. Open its PlatformIO project and use the build commands below. Upstream web flashers may install a different build without this fork’s display profile or SD updater.

#### Environment Setup (`.env` and `config/secrets.h`)

Initialize local environment configuration by copying the templates:

```bash
task init
# Or manually:
# cp .env.example .env
# cp config/secrets.h.example config/secrets.h
```

#### Configurable Variables in `.env`:
| Variable | Default | Description |
|---|---|---|
| `PIO_ENV` | `cyd_28r` | Default PlatformIO target environment (`cyd_28r` or `cyd_35c`) |
| `CYD_DEVICE_IP` | `192.168.1.100` | Local network IP address of the CYD device (used for `task screenshots`) |
| `COVERALLS_REPO_TOKEN` | *(optional)* | Token for uploading coverage reports to Coveralls (`task coverage:upload`) |

#### MQTT & Home Assistant Configuration
MQTT can be configured either dynamically via the web settings portal (`http://<device-ip>/`) or compiled into default fallback firmware values via `config/secrets.h`:
```cpp
#define MQTT_SERVER   "192.168.1.100" // Your broker IP or hostname
#define MQTT_PORT     1883
#define MQTT_USER     "my_mqtt_username"
#define MQTT_PASSWORD "my_secure_password"
```

When MQTT is enabled:
- **Home Assistant Auto-Discovery:** Devices register automatically under the prefix `homeassistant/` with entities for LCD Brightness, Auto Brightness, Random Mode, Show Filename, Inactivity Sleep, Bypass Optimization, Boot from Cache, Slideshow Interval, Theme Flavor, Screen Orientation, Playback controls (Next, Previous, Pause/Play), and Restart.
- **Sensors & Diagnostics:** Reports device connection status, uptime, free heap memory, Wi-Fi RSSI, IP, MAC address, firmware version, current photo filename, and total images count.
- **Decoupled Publishing Cadence:**
  - **Dynamic Diagnostics & Telemetry:** Sensor and diagnostic topics (`system/uptime`, `system/free_heap`, `system/wifi_rssi`, `system/ip`, `system/version`, `system/mac`, and `state/image`) publish every 60 seconds.
  - **Operational Settings:** Device settings topics (`settings/brightness`, `settings/auto_brightness`, `settings/random_mode`, `settings/show_filename`, `settings/inactivity_sleep`, `settings/bypass_optimization`, `settings/boot_from_cache`, `settings/api_server_enabled`, `settings/slideshow_interval`, `settings/theme`, `settings/screen_orientation`) publish on a 10-minute heartbeat interval, or immediately when modified.
- **State & Command Topics:** Default base topic is `cyd/photo_frame/` (e.g. `cyd/photo_frame/state/image`, `cyd/photo_frame/command/slideshow_interval`, `cyd/photo_frame/command/theme`, etc.).

#### Build & Upload
Select the environment matching your hardware:

```bash
# For CYD 2.8" (Resistive Touch, ST7789)
pio run -e cyd_28r -t upload
# cyd_28r_inv targets ILI9341 hardware with inverted output.

# For CYD 3.5" (Capacitive Touch, ST7796)
pio run -e cyd_35c -t upload
# (Use cyd_35c_inv if your colors are inverted)

# Start the Serial Monitor
pio device monitor
```

---

## :framed_picture: Preparing Images

A helper script (`scripts/prepare_images.py`) is included to resize and optimise images before copying them to the SD card.

### Requirements
```bash
# Install dependencies from uv.lock (first time or after pulling)
uv sync
```

### Usage
```bash
# Landscape (320×240) — default
uv run scripts/prepare_images.py -i ~/Photos -o /mnt/sdcard

# Portrait (240×320)
uv run scripts/prepare_images.py -i ~/Photos -o /mnt/sdcard --orientation portrait

# Both orientations at once
# Landscape images -> /mnt/sdcard/landscape/
# Portrait images  -> /mnt/sdcard/portrait/
uv run scripts/prepare_images.py -i ~/Photos -o /mnt/sdcard --orientation both

# Crop to fill instead of letterboxing
uv run scripts/prepare_images.py -i ~/Photos -o /mnt/sdcard --orientation both --fill

# Override dimensions manually (e.g. CYD-35C landscape)
uv run scripts/prepare_images.py -i ~/Photos -o /mnt/sdcard --width 480 --height 320

# Pre-generate both JPEGs and raw RGB565 files for instant boot
uv run scripts/prepare_images.py -i ~/Photos -o /mnt/sdcard --raw
```

| Flag | Default | Description |
|---|---|---|
| `--input` / `-i` | *(required)* | Source directory of images |
| `--output` / `-o` | *(required)* | Destination directory (or SD card mount) |
| `--orientation` | `landscape` | `landscape`, `portrait`, or `both` |
| `--width` | 320 / 240 | Override target width (ignored when `--orientation both`) |
| `--height` | 240 / 320 | Override target height (ignored when `--orientation both`) |
| `--fill` | off | Crop to fill instead of fitting with black bars |
| `--raw` | off | Pre-generate raw RGB565 files into `/cache/` alongside optimized JPEGs in `--output` |

> [!TIP]
> - **File Structure**: By default, optimized `.jpg` files are placed directly in `--output` (the SD card root). When `--raw` is enabled, the script creates a `cache/` subfolder in `--output` containing matching pre-rendered `<filename>_<width>x<height>.raw` files.
> - **Orientation Subdirectories**: When using `--orientation both`, images are written into `landscape/` and `portrait/` subdirectories. If `--raw` is also passed, a `cache/` folder is placed inside each orientation subdirectory.

## :computer: Development

### Running Tests
Unit tests can be run locally on your host machine without hardware:
```bash
pio test -e native
```

## :wrench: Troubleshooting

If you encounter any issues with your screen or the software, please review the solutions below or [create an issue](https://github.com/nicholaswilde/cyd-photo-frame/issues) on GitHub if you are still stuck.

### Inverted colors and red/blue swap

Check the panel controller first. This fork uses ST7789 with TFT_BGR and inversion off for cyd_28r. The cyd_28r_inv environment targets ILI9341 with inversion on. If black and white are correct but red and blue are swapped, check TFT_RGB_ORDER in platformio.ini against a known color chart.

### Touch Calibration (Resistive Screens)
The 2.8" version (`cyd_28r`) uses a resistive touch layer which can sometimes be misaligned or mapped to inverted coordinates depending on the batch. If touches are registering in the wrong place, you may need to run a touch calibration sketch to determine the correct offsets for your specific screen.

### Backlight Pin and Polarity Differences
If your screen is completely black but the board seems to be running, it might be a backlight pin mapping issue. While most boards use GPIO 21 or 27 for the backlight (`TFT_BL`), some obscure batches might map it differently. Furthermore, some boards require `TFT_BACKLIGHT_ON=LOW` instead of `HIGH`. 

### SD Card Formatting
The CYD board can be picky about SD cards. If you encounter a "Failed to initialize SD card" error:
- Ensure the microSD card is formatted as **FAT32** (not exFAT).
- Try to use an SD card that is 32GB or smaller.
- Ensure it is inserted fully before booting the device.

### Power Delivery Glitches
Intermittent touch issues, screen flickering, or spontaneous reboots are frequently caused by inadequate power. Ensure you are using a high-quality USB power supply and a good USB cable that can supply the burst current the ESP32 and backlight need simultaneously.

### Audio Output / DAC Pins
If you ever intend to use the speaker connector on the back, be aware that the DAC pin mapping changes between board revisions. Sometimes it's mapped to GPIO 25, and sometimes GPIO 26.

### "No RAM for frame buffer; falling back to SD seek-writes"
During the on-device JPEG optimization and caching phase, the firmware attempts to allocate a full-screen frame buffer in RAM (approx. 150–300 KB depending on screen resolution) using PSRAM or free heap memory to decode images entirely in RAM and write them to the SD card in a single sequential block.

If the board lacks external PSRAM or available contiguous heap memory is insufficient (such as when network and UI services are loaded), the console displays:
```text
[System] WARNING: No RAM for frame buffer; falling back to SD seek-writes.
```
This is **safe and expected behavior**. The device automatically falls back to streaming decoded rows directly to the SD card row-by-row (`SD seek-writes`). Initial conversion of un-cached photos will take slightly longer, but the resulting `.raw` images in `/cache/` will still load and render at full speed (<60ms) on all subsequent slideshow passes. You can also skip on-device optimization entirely by toggling **Bypass Optimization** or pre-generating `.raw` files using `scripts/prepare_images.py --raw`.

## :balance_scale: License

[Apache License 2.0](LICENSE)

## :writing_hand: Author

This project was started in 2026 by [Nicholas Wilde](https://github.com/nicholaswilde/).
