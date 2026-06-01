#include "osc_paths.h"
#include "osc_management.h"
#include <stdio.h>
#include <OSCMessage.h>
#include <OSCBundle.h>

/* =========================================================
   ======================= OSC PATHS =======================
   ========================================================= */

// Define the storage here — only once
char oscPath[STREAM_COUNT][OSC_PATH_LEN];

// Stream suffixes — also only defined here
static const char* STREAM_SUFFIX[STREAM_COUNT] = {
  "error/",
  "mpu/",
  "tof1/",
  "tof2/",
  "apds/"
};

// Function definition — only once
void buildOscPaths(int playerId) {
  for (int i = 0; i < STREAM_COUNT; i++) {
    if (playerId == -1) {
      snprintf(oscPath[i], OSC_PATH_LEN, "/debug/%s", STREAM_SUFFIX[i]);
    } else {
      snprintf(oscPath[i], OSC_PATH_LEN, "/player%d/%s", playerId, STREAM_SUFFIX[i]);
    }
  }
}

// Accessor function
const char* getOscPath(StreamType stream) {
  return oscPath[stream];
}

/* =========================================================
   ======================= OSC BUNDLE ======================
   ========================================================= */

static OSCBundle oscBundle;

void beginOSCBundle() {
    oscBundle.empty();
}

/* =========================================================
   =============== USB SERIAL OSC SENDERS ==================
   ========================================================= */

/* -------- USB Serial transport -------- */
#if defined(BOARD_HAS_USB_SERIAL)
  #include <SLIPEncodedUSBSerial.h>
  SLIPEncodedUSBSerial SLIPSerial(thisBoardsSerialUSB);
#else
  #include <SLIPEncodedSerial.h>
  SLIPEncodedSerial SLIPSerial(Serial);
#endif

void initOSCSerial(uint32_t baud) {
    SLIPSerial.begin(baud);
}

void flushOSCBundle_Serial() {
    SLIPSerial.beginPacket();
    oscBundle.send(SLIPSerial);
    SLIPSerial.endPacket();
    oscBundle.empty();
}

/* ---------------- SEND OSC SERIAL MPU ---------------- */

void sendOSCSerial_MPU(const float* values, uint8_t count) {
    static OSCMessage msg(getOscPath(STREAM_MPU));
    msg.empty();

    for (uint8_t i = 0; i < count; i++) msg.add(values[i]);

    SLIPSerial.beginPacket();
    msg.send(SLIPSerial);
    SLIPSerial.endPacket();
}

/* ---------------- SEND OSC SERIAL APDS ---------------- */

void sendOSCSerial_APDS(const float* values, uint8_t count) {
    static OSCMessage msg(getOscPath(STREAM_APDS));
    msg.empty();

    for (uint8_t i = 0; i < count; i++) msg.add(values[i]);

    SLIPSerial.beginPacket();
    msg.send(SLIPSerial);
    SLIPSerial.endPacket();
}

/* ---------------- SEND OSC SERIAL TOF1 ---------------- */

void sendOSCSerial_TOF1(const float* values, uint8_t count) {
    static OSCMessage msg(getOscPath(STREAM_TOF1));
    msg.empty();

    for (uint8_t i = 0; i < count; i++) msg.add(values[i]);

    SLIPSerial.beginPacket();
    msg.send(SLIPSerial);
    SLIPSerial.endPacket();
}

/* ---------------- SEND OSC SERIAL TOF2 ---------------- */

void sendOSCSerial_TOF2(const float* values, uint8_t count) {
    static OSCMessage msg(getOscPath(STREAM_TOF2));
    msg.empty();

    for (uint8_t i = 0; i < count; i++) msg.add(values[i]);

    SLIPSerial.beginPacket();
    msg.send(SLIPSerial);
    SLIPSerial.endPacket();
}

/* ---------------- SEND OSC SERIAL ERROR MESSAGES ---------------- */

void sendOSCSerial_String(
    const char* path,
    const char* text
) {
    static OSCMessage msg("");  // placeholder, we set address dynamically

    msg.empty();
    msg.setAddress(path);
    msg.add(text);

    SLIPSerial.beginPacket();
    msg.send(SLIPSerial);
    SLIPSerial.endPacket();
}

/* =========================================================
   =============== WIFI UDP OSC SENDERS ====================
   ========================================================= */

void flushOSCBundle_WiFi(WiFiUDP& udp, IPAddress& ip, uint16_t port) {
    udp.beginPacket(ip, port);
    oscBundle.send(udp);
    udp.endPacket();
    oscBundle.empty();
}

/* ---------------- SEND/ADD OSC WIFI MPU ---------------- */
void sendOSC_MPU(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const float* values,
    uint8_t count
) {
    static OSCMessage msg(getOscPath(STREAM_MPU));

    msg.empty();  // important: clear arguments first

    for (uint8_t i = 0; i < count; i++) {
        msg.add(values[i]);
    }

    udp.beginPacket(ip, port);
    msg.send(udp);
    udp.endPacket();
}

void addOSC_MPU(const float* values, uint8_t count) {
    OSCMessage& msg = oscBundle.add(getOscPath(STREAM_MPU));

    for (uint8_t i = 0; i < count; i++) {
        msg.add(values[i]);
    }
}

/* ---------------- SEND/ADD OSC WIFI APDS ---------------- */
void sendOSC_APDS(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const float* values,
    uint8_t count
) {
    static OSCMessage msg(getOscPath(STREAM_APDS));

    msg.empty();

    for (uint8_t i = 0; i < count; i++) {
        msg.add(values[i]);
    }

    udp.beginPacket(ip, port);
    msg.send(udp);
    udp.endPacket();
}

void addOSC_APDS(const float* values, uint8_t count) {
    OSCMessage& msg = oscBundle.add(getOscPath(STREAM_APDS));
    for (uint8_t i = 0; i < count; i++) msg.add(values[i]);
}

/* ---------------- SEND/ADD OSC WIFI TOF 1 ---------------- */
void sendOSC_TOF1(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const float* values,
    uint8_t count
) {
    static OSCMessage msg(getOscPath(STREAM_TOF1));

    msg.empty();

    for (uint8_t i = 0; i < count; i++) {
        msg.add(values[i]);
    }

    udp.beginPacket(ip, port);
    msg.send(udp);
    udp.endPacket();
}

void addOSC_TOF1(const float* values, uint8_t count) {
    OSCMessage& msg = oscBundle.add(getOscPath(STREAM_TOF1));
    for (uint8_t i = 0; i < count; i++) msg.add(values[i]);
}

/* ---------------- SEND/ADD OSC WIFI TOF 2 ---------------- */
void sendOSC_TOF2(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const float* values,
    uint8_t count
) {
    static OSCMessage msg(getOscPath(STREAM_TOF2));

    msg.empty();

    for (uint8_t i = 0; i < count; i++) {
        msg.add(values[i]);
    }

    udp.beginPacket(ip, port);
    msg.send(udp);
    udp.endPacket();
}

void addOSC_TOF2(const float* values, uint8_t count) {
    OSCMessage& msg = oscBundle.add(getOscPath(STREAM_TOF2));
    for (uint8_t i = 0; i < count; i++) msg.add(values[i]);
}


/* ---------------- SEND/ADD OSC WIFI ERROR MESSAGES ---------------- */
void sendOSCString(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const char* path,
    const char* text
) {
    OSCMessage oscMsg(path);
    oscMsg.add(text);   // OSC string

    udp.beginPacket(ip, port);
    oscMsg.send(udp);
    udp.endPacket();
    oscMsg.empty();
}

void addOSC_String(const char* path, const char* text) {
    OSCMessage& msg = oscBundle.add(path);
    msg.add(text);
}
