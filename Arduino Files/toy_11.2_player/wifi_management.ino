/**
 * @brief Print current WiFi connection details to Serial.
 *
 * Prints the connected SSID, the board's assigned local IP address, and
 * the received signal strength (RSSI) in dBm. Intended as a post-connection
 * diagnostic; call after a successful WiFi.begin().
 *
 * @note Uses F() macro to store string literals in flash rather than SRAM,
 *       reducing heap pressure on memory-constrained boards.
 */
void printWifiStatus() {
  Serial.print(F("SSID: "));
  Serial.println(WiFi.SSID());

  IPAddress ip = WiFi.localIP();
  Serial.print(F("IP Address: "));
  Serial.println(ip);

  long rssi = WiFi.RSSI();
  Serial.print(F("signal strength (RSSI):"));
  Serial.print(rssi);
  Serial.println(F(" dBm"));
}

/**
 * @brief Initialise the WiFi module, connect to a WPA/WPA2 network, and
 *        open a UDP socket on the specified local port.
 *
 * Execution steps:
 *   1. Halt permanently if no WiFi module is detected.
 *   2. Warn via Serial if the module firmware is outdated.
 *   3. Retry WiFi.begin() in a 10-second loop until connected.
 *   4. Print connection details via printWifiStatus().
 *   5. Open @p Udp on @p localPort and return it to the caller.
 *
 * @param status    Initial WiFi status (typically WL_NO_MODULE or WL_IDLE_STATUS).
 * @param ssid      Null-terminated SSID string of the target network.
 * @param password  Null-terminated WPA/WPA2 passphrase.
 * @param Udp       Uninitialised WiFiUDP instance to open and return.
 * @param localPort Local UDP port to bind for OSC receive/transmit.
 * @return The opened and bound WiFiUDP instance, ready for use.
 *
 * @note This function blocks indefinitely if no WiFi module is present,
 *       and blocks for up to 10 seconds per connection attempt until
 *       the network is joined. It is intended for use in setup() only.
 * @note For open or WEP networks, replace WiFi.begin(ssid, password)
 *       with the appropriate overload.
 * @warning @p status is passed by value and not updated in the caller's
 *          scope. The caller should check WiFi.status() directly after
 *          this call if the connection state is needed externally.
 */
WiFiUDP bootWiFi(int status, char ssid[], char password[], WiFiUDP Udp, unsigned int localPort) {
  if (WiFi.status() == WL_NO_MODULE) {
    Serial.println(F("Communication with WiFi module failed!"));
    while (true);
  }

  String fv = WiFi.firmwareVersion();
  if (fv < WIFI_FIRMWARE_LATEST_VERSION) {
    Serial.println(F("Please upgrade the firmware"));
  }

  while (status != WL_CONNECTED) {
    Serial.print(F("Attempting to connect to SSID: "));
    Serial.println(ssid);
    status = WiFi.begin(ssid, password);
    delay(10000);
  }

  Serial.println(F("Connected to WiFi"));
  printWifiStatus();
  Serial.println(F("\nStarting connection to server..."));

  Udp.begin(localPort);
  return Udp;
}