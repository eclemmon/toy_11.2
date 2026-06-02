/**
 * @file osc_management.cpp
 * @brief OSC message construction and transmission over WiFi UDP and USB Serial.
 *
 * Provides pre-allocated OSC messages for each sensor stream (MPU, APDS, TOF1, TOF2),
 * bundle-based flushing to minimize network round-trips, and individual send helpers
 * for one-shot transmissions.
 *
 * @note Call buildOscPaths() and initOSCMessages() once during setup before
 *       using any send or flush functions.
 */

#include "osc_paths.h"
#include "osc_management.h"
#include <stdio.h>
#include <OSCMessage.h>
#include <OSCBundle.h>
#include <Arduino.h>
#include <Print.h>

/* =========================================================
   ======================= GLOBALS =========================
   ========================================================= */

/**
 * @brief Arduino Print-compatible wrapper that serializes into a fixed byte buffer.
 *
 * Used to serialize OSC messages/bundles into @p oscBuffer before handing
 * the raw bytes to UDP or any other transport. Avoids per-send heap allocation.
 */
class BufferPrint : public Print {
public:
    uint8_t* buffer; ///< Pointer to the backing byte array.
    size_t length;   ///< Number of bytes written since the last reset().

    /**
     * @brief Construct a BufferPrint backed by an external byte array.
     * @param buf Pointer to the caller-owned buffer. Must remain valid for
     *            the lifetime of this object.
     */
    BufferPrint(uint8_t* buf)
        : buffer(buf), length(0) {}

    /**
     * @brief Reset the write cursor to the beginning of the buffer.
     * Does not zero the memory; subsequent writes simply overwrite old data.
     */
    void reset() {
        length = 0;
    }

    /**
     * @brief Write a single byte into the buffer and advance the cursor.
     * @param b Byte to write.
     * @return Always 1 (number of bytes written).
     * @warning No bounds checking is performed. Ensure the backing buffer is
     *          large enough for the largest expected OSC bundle.
     */
    size_t write(uint8_t b) override {
        buffer[length++] = b;
        return 1;
    }
};

/** @brief Raw byte buffer used for OSC serialization before transmission. */
static uint8_t oscBuffer[2048];

/** @brief BufferPrint instance wrapping @p oscBuffer for OSC serialization. */
static BufferPrint oscWriter(oscBuffer);

/* =========================================================
   ======================= OSC PATHS =======================
   ========================================================= */

/**
 * @brief 2-D array storing the fully-qualified OSC path for each stream.
 *
 * Populated by buildOscPaths(). Indexed by StreamType.
 * Example: oscPath[STREAM_MPU] == "/player1/mpu/"
 */
char oscPath[STREAM_COUNT][OSC_PATH_LEN];

/** @brief Per-stream path suffixes appended after the player prefix. */
static const char* STREAM_SUFFIX[STREAM_COUNT] = {
  "error/",
  "mpu/",
  "tof1/",
  "tof2/",
  "apds/"
};

/**
 * @brief Build all OSC paths for a given player ID and store them in @p oscPath.
 *
 * @param playerId Numeric player identifier (1-based). Pass -1 to use the
 *                 "/debug/" prefix instead of "/playerN/".
 *
 * @note Must be called before initOSCMessages(), as it sets the addresses
 *       that the static OSCMessage objects will use.
 *
 * Example output for playerId = 2:
 * @code
 *   oscPath[STREAM_MPU]  == "/player2/mpu/"
 *   oscPath[STREAM_TOF1] == "/player2/tof1/"
 * @endcode
 */
void buildOscPaths(int playerId) {
  for (int i = 0; i < STREAM_COUNT; i++) {
    if (playerId == -1) {
      snprintf(oscPath[i], OSC_PATH_LEN, "/debug/%s", STREAM_SUFFIX[i]);
    } else {
      snprintf(oscPath[i], OSC_PATH_LEN, "/player%d/%s", playerId, STREAM_SUFFIX[i]);
    }
  }
}

/**
 * @brief Retrieve the OSC path string for a given stream.
 * @param stream The stream identifier (e.g. STREAM_MPU).
 * @return Pointer to the null-terminated path string. Valid until the next
 *         call to buildOscPaths().
 */
const char* getOscPath(StreamType stream) {
  return oscPath[stream];
}

/* =========================================================
   =============== USB SERIAL OSC SENDERS ==================
   ========================================================= */

#if defined(BOARD_HAS_USB_SERIAL)
  #include <SLIPEncodedUSBSerial.h>
  SLIPEncodedUSBSerial SLIPSerial(thisBoardsSerialUSB); ///< SLIP serial on native USB boards.
#else
  #include <SLIPEncodedSerial.h>
  SLIPEncodedSerial SLIPSerial(Serial); ///< SLIP serial on UART-only boards.
#endif

/**
 * @brief Initialise the SLIP-encoded serial port at the specified baud rate.
 * @param baud Baud rate (e.g. 115200). Should match the receiver configuration.
 */
void initOSCSerial(uint32_t baud) {
    SLIPSerial.begin(baud);
}

/* =========================================================
   ============= STATIC PRE-ALLOCATED MESSAGES =============
   ========================================================= */

/** @brief Pre-allocated OSC message for MPU (IMU) data. Address set by initOSCMessages(). */
static OSCMessage msg_mpu("/mpu");

/** @brief Pre-allocated OSC message for APDS gesture/proximity data. Address set by initOSCMessages(). */
static OSCMessage msg_apds("/apds");

/** @brief Pre-allocated OSC message for first Time-of-Flight sensor. Address set by initOSCMessages(). */
static OSCMessage msg_tof1("/tof1");

/** @brief Pre-allocated OSC message for second Time-of-Flight sensor. Address set by initOSCMessages(). */
static OSCMessage msg_tof2("/tof2");

/**
 * @brief Update all static OSC message addresses to the paths built by buildOscPaths().
 *
 * Call once during setup, after buildOscPaths() has been called. The placeholder
 * addresses set at construction ("/mpu", "/apds", etc.) are replaced with the
 * fully-qualified player paths.
 */
void initOSCMessages() {
    msg_mpu.setAddress(getOscPath(STREAM_MPU));
    msg_apds.setAddress(getOscPath(STREAM_APDS));
    msg_tof1.setAddress(getOscPath(STREAM_TOF1));
    msg_tof2.setAddress(getOscPath(STREAM_TOF2));
}

/* =========================================================
   ====================== ADD OSC DATA =====================
   ========================================================= */

/**
 * @brief Load float values into the MPU OSC message, replacing any previous data.
 * @param values Pointer to array of floats (e.g. accel XYZ, gyro XYZ).
 * @param count  Number of floats to add.
 */
void addOSC_MPU(const float* values, uint8_t count) {
    msg_mpu.empty();
    for (uint8_t i = 0; i < count; i++) msg_mpu.add(values[i]);
}

/**
 * @brief Load float values into the APDS OSC message, replacing any previous data.
 * @param values Pointer to array of floats (e.g. R, G, B, proximity).
 * @param count  Number of floats to add.
 */
void addOSC_APDS(const float* values, uint8_t count) {
    msg_apds.empty();
    for (uint8_t i = 0; i < count; i++) msg_apds.add(values[i]);
}

/**
 * @brief Load float values into the TOF1 OSC message, replacing any previous data.
 * @param values Pointer to array of floats (e.g. distance in mm).
 * @param count  Number of floats to add.
 */
void addOSC_TOF1(const float* values, uint8_t count) {
    msg_tof1.empty();
    for (uint8_t i = 0; i < count; i++) msg_tof1.add(values[i]);
}

/**
 * @brief Load float values into the TOF2 OSC message, replacing any previous data.
 * @param values Pointer to array of floats (e.g. distance in mm).
 * @param count  Number of floats to add.
 */
void addOSC_TOF2(const float* values, uint8_t count) {
    msg_tof2.empty();
    for (uint8_t i = 0; i < count; i++) msg_tof2.add(values[i]);
}

/* =========================================================
   ================ WIFI UDP OSC SENDERS ===================
   ========================================================= */

/**
 * @brief Serialize all four sensor messages into a single OSC bundle and
 *        transmit it as one UDP packet.
 *
 * Prefer this over calling the individual sendOSC_* functions each loop,
 * as it reduces four blocking UDP round-trips to one.
 *
 * @param udp  Reference to an initialized WiFiUDP instance.
 * @param ip   Destination IP address.
 * @param port Destination UDP port.
 *
 * @note All four static messages are emptied after transmission.
 * @note Requires oscBuffer to be large enough for the full bundle
 *       (~16 byte header + sum of all message sizes).
 */
void flushOSCBundle_WiFi(WiFiUDP& udp, IPAddress& ip, uint16_t port) {
    OSCBundle bundle;
    bundle.add(msg_mpu);
    bundle.add(msg_apds);
    bundle.add(msg_tof1);
    bundle.add(msg_tof2);

    oscWriter.reset();
    bundle.send(oscWriter);

    udp.beginPacket(ip, port);
    udp.write(oscBuffer, oscWriter.length);
    udp.endPacket();

    bundle.empty();
    msg_mpu.empty();
    msg_apds.empty();
    msg_tof1.empty();
    msg_tof2.empty();
}

/**
 * @brief Send a one-shot MPU message over WiFi UDP.
 *
 * Populates, sends, and clears msg_mpu in one call. Use when you need to
 * transmit MPU data independently rather than as part of a bundle flush.
 *
 * @param udp    Reference to an initialized WiFiUDP instance.
 * @param ip     Destination IP address.
 * @param port   Destination UDP port.
 * @param values Pointer to array of floats to send.
 * @param count  Number of floats to send.
 */
void sendOSC_MPU(WiFiUDP& udp, IPAddress& ip, uint16_t port, const float* values, uint8_t count) {
    msg_mpu.empty();
    for (uint8_t i = 0; i < count; i++) msg_mpu.add(values[i]);
    oscWriter.reset();
    msg_mpu.send(oscWriter);
    udp.beginPacket(ip, port);
    udp.write(oscBuffer, oscWriter.length);
    udp.endPacket();
    msg_mpu.empty();
}

/**
 * @brief Send a one-shot APDS message over WiFi UDP.
 * @param udp    Reference to an initialized WiFiUDP instance.
 * @param ip     Destination IP address.
 * @param port   Destination UDP port.
 * @param values Pointer to array of floats to send.
 * @param count  Number of floats to send.
 */
void sendOSC_APDS(WiFiUDP& udp, IPAddress& ip, uint16_t port, const float* values, uint8_t count) {
    msg_apds.empty();
    for (uint8_t i = 0; i < count; i++) msg_apds.add(values[i]);
    oscWriter.reset();
    msg_apds.send(oscWriter);
    udp.beginPacket(ip, port);
    udp.write(oscBuffer, oscWriter.length);
    udp.endPacket();
    msg_apds.empty();
}

/**
 * @brief Send a one-shot TOF1 message over WiFi UDP.
 * @param udp    Reference to an initialized WiFiUDP instance.
 * @param ip     Destination IP address.
 * @param port   Destination UDP port.
 * @param values Pointer to array of floats to send.
 * @param count  Number of floats to send.
 */
void sendOSC_TOF1(WiFiUDP& udp, IPAddress& ip, uint16_t port, const float* values, uint8_t count) {
    msg_tof1.empty();
    for (uint8_t i = 0; i < count; i++) msg_tof1.add(values[i]);
    oscWriter.reset();
    msg_tof1.send(oscWriter);
    udp.beginPacket(ip, port);
    udp.write(oscBuffer, oscWriter.length);
    udp.endPacket();
    msg_tof1.empty();
}

/**
 * @brief Send a one-shot TOF2 message over WiFi UDP.
 * @param udp    Reference to an initialized WiFiUDP instance.
 * @param ip     Destination IP address.
 * @param port   Destination UDP port.
 * @param values Pointer to array of floats to send.
 * @param count  Number of floats to send.
 */
void sendOSC_TOF2(WiFiUDP& udp, IPAddress& ip, uint16_t port, const float* values, uint8_t count) {
    msg_tof2.empty();
    for (uint8_t i = 0; i < count; i++) msg_tof2.add(values[i]);
    oscWriter.reset();
    msg_tof2.send(oscWriter);
    udp.beginPacket(ip, port);
    udp.write(oscBuffer, oscWriter.length);
    udp.endPacket();
    msg_tof2.empty();
}

/**
 * @brief Send a single OSC string message over WiFi UDP.
 *
 * Useful for transmitting status strings, error messages, or debug labels.
 *
 * @param udp  Reference to an initialized WiFiUDP instance.
 * @param ip   Destination IP address.
 * @param port Destination UDP port.
 * @param path OSC address pattern (e.g. "/player1/error/").
 * @param text Null-terminated string payload.
 */
void sendOSCString(WiFiUDP& udp, IPAddress& ip, uint16_t port, const char* path, const char* text) {
    static OSCMessage msg("");
    msg.empty();
    msg.setAddress(path);
    msg.add(text);
    oscWriter.reset();
    msg.send(oscWriter);
    udp.beginPacket(ip, port);
    udp.write(oscBuffer, oscWriter.length);
    udp.endPacket();
    msg.empty();
}

/* =========================================================
   =============== USB SERIAL OSC SENDERS ==================
   ========================================================= */

/**
 * @brief Serialize all four sensor messages into a single OSC bundle and
 *        transmit it as one SLIP-encoded serial packet.
 *
 * Serial equivalent of flushOSCBundle_WiFi(). Streams the bundle directly
 * to SLIPSerial without intermediate buffering, as SLIPSerial is itself
 * a Print stream.
 *
 * @note All four static messages are emptied after transmission.
 */
void flushOSCBundle_Serial() {
    OSCBundle bundle;
    bundle.add(msg_mpu);
    bundle.add(msg_apds);
    bundle.add(msg_tof1);
    bundle.add(msg_tof2);

    SLIPSerial.beginPacket();
    bundle.send(SLIPSerial);
    SLIPSerial.endPacket();

    bundle.empty();
    msg_mpu.empty();
    msg_apds.empty();
    msg_tof1.empty();
    msg_tof2.empty();
}

/**
 * @brief Send a one-shot MPU message over SLIP serial.
 * @param values Pointer to array of floats to send.
 * @param count  Number of floats to send.
 */
void sendOSCSerial_MPU(const float* values, uint8_t count) {
    msg_mpu.empty();
    for (uint8_t i = 0; i < count; i++) msg_mpu.add(values[i]);
    SLIPSerial.beginPacket();
    msg_mpu.send(SLIPSerial);
    SLIPSerial.endPacket();
    msg_mpu.empty();
}

/**
 * @brief Send a one-shot APDS message over SLIP serial.
 * @param values Pointer to array of floats to send.
 * @param count  Number of floats to send.
 */
void sendOSCSerial_APDS(const float* values, uint8_t count) {
    msg_apds.empty();
    for (uint8_t i = 0; i < count; i++) msg_apds.add(values[i]);
    SLIPSerial.beginPacket();
    msg_apds.send(SLIPSerial);
    SLIPSerial.endPacket();
    msg_apds.empty();
}

/**
 * @brief Send a one-shot TOF1 message over SLIP serial.
 * @param values Pointer to array of floats to send.
 * @param count  Number of floats to send.
 */
void sendOSCSerial_TOF1(const float* values, uint8_t count) {
    msg_tof1.empty();
    for (uint8_t i = 0; i < count; i++) msg_tof1.add(values[i]);
    SLIPSerial.beginPacket();
    msg_tof1.send(SLIPSerial);
    SLIPSerial.endPacket();
    msg_tof1.empty();
}

/**
 * @brief Send a one-shot TOF2 message over SLIP serial.
 * @param values Pointer to array of floats to send.
 * @param count  Number of floats to send.
 */
void sendOSCSerial_TOF2(const float* values, uint8_t count) {
    msg_tof2.empty();
    for (uint8_t i = 0; i < count; i++) msg_tof2.add(values[i]);
    SLIPSerial.beginPacket();
    msg_tof2.send(SLIPSerial);
    SLIPSerial.endPacket();
    msg_tof2.empty();
}

/**
 * @brief Send a single OSC string message over SLIP serial.
 * @param path OSC address pattern (e.g. "/player1/error/").
 * @param text Null-terminated string payload.
 */
void sendOSCSerial_String(const char* path, const char* text) {
    static OSCMessage msg("");
    msg.empty();
    msg.setAddress(path);
    msg.add(text);
    SLIPSerial.beginPacket();
    msg.send(SLIPSerial);
    SLIPSerial.endPacket();
    msg.empty();
}