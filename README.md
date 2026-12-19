# Jochens-Growcontroller-ESP32-P4-C6-Waveshare-Cursor Home Assistant Ready

**Work in progress.** The panel is not finished yet. The dashboard, touch, Bluetooth advertising, and Wi-Fi join are on the device. Home Assistant control still needs a broker on the network.

Hey folks, I came up with a project and thought I'd start a grow controller on an ESP32-P4 and a C6. I'm a complete beginner in this area, so I got some AI help with Cursor, and this is what came out:

A color dashboard for a Waveshare ESP32-P4 with ESP32-C6 and a Hosyond 5-inch 800×480 MIPI-DSI touch display. The overview shows VPD, temperature, humidity, substrate moisture, and the light cycle. The settings page covers the grow day, the stage, LED power, exhaust speed, display brightness, and the light, exhaust, circulation, and watering switches.

Open `preview/index.html` in a browser to see the same layout on a computer. The firmware targets ESP-IDF 5.5 and the Waveshare ESP32-P4-WIFI6-DEV-KIT.

The firmware already brings up the Hosyond 5-inch panel, then joins 2.4 GHz Wi-Fi through the ESP32-C6 and publishes to Home Assistant over MQTT. Set the network name, the broker address, and the broker user under **Growpanel link** in `menuconfig`. Leave the Wi-Fi name empty until you know it. Entities show up by themselves when the display is running. Topic notes are in `homeassistant/growpanel.yaml`.

Improvement ideas and color theme changes are welcome. Feel free to tinker on this together here. That would make me happy.
