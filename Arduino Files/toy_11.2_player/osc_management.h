/**
 * @file osc_management.h
 * @brief Public API for OSC message construction and transmission.
 *
 * Declares the full OSC pipeline:
 *   - Initialisation of pre-allocated messages and serial transport.
 *   - Per-sensor data loaders that stage values into static OSCMessage objects.
 *   - Bundle flush functions that serialise all staged messages into a single
 *     packet and transmit over WiFi UDP or SLIP-encoded serial.
 *   - One-shot send helpers for individual messages and string payloads.
 *
 * Typical per-frame usage:
 * @code
 *   // Stage sensor data
 *   addOSC_MPU(mpuVals, 8);
 *   addOSC_APDS(apdsVals, 4);
 *   addOSC_TOF1(tof1Vals, 2);
 *   addOSC_TOF2(tof2Vals, 2);
 *
 *   // Transmit as a single bundle
 *   flushOSCBundle_WiFi(udp, ip, port);   // or flushOSCBundle_Serial()
 * @endcode
 *
 * @note Call buildOscPaths() then initOSCMessages() once in setup() before
 *       using any function in this header.
 */

#ifndef OSC_MANAGEMENT_H
#define OSC_MANAGEMENT_H

#include <Arduino.h>
#include <WiFiUdp.h>
#include <OSCMessage.h>
#include "osc_paths.h"

/* -------- Path init -------- */

/**
 * @brief Apply OSC paths built by buildOscPaths() to the static message objects.
 *
 * Must be called after buildOscPaths() and before any addOSC_* or send function.
 */
void initOSCMessages();

/* -------- Transport init -------- */

/**
 * @brief Initialise the SLIP-encoded serial port for OSC transmission.
 * @param baud Baud rate (e.g. 115200). Must match the receiver configuration.
 */
void initOSCSerial(uint32_t baud);

/* -------- Add OSC data -------- */

/**
 * @brief Stage float values into the MPU OSC message ready for the next flush.
 * @param values Pointer to float array (e.g. Ax, Ay, Az, roll, pitch, Gx, Gy, Gz).
 * @param count  Number of floats to load.
 */
void addOSC_MPU(const float* values, uint8_t count);

/**
 * @brief Stage float values into the APDS OSC message ready for the next flush.
 * @param values Pointer to float array (e.g. R, G, B, clear).
 * @param count  Number of floats to load.
 */
void addOSC_APDS(const float* values, uint8_t count);

/**
 * @brief Stage float values into the TOF1 OSC message ready for the next flush.
 * @param values Pointer to float array (e.g. range_status, distance_mm).
 * @param count  Number of floats to load.
 */
void addOSC_TOF1(const float* values, uint8_t count);

/**
 * @brief Stage float values into the TOF2 OSC message ready for the next flush.
 * @param values Pointer to float array (e.g. range_status, distance_mm).
 * @param count  Number of floats to load.
 */
void addOSC_TOF2(const float* values, uint8_t count);

/* -------- WiFi UDP send -------- */

/**
 * @brief Pack all four staged sensor messages into one OSC bundle and transmit
 *        over WiFi UDP in a single packet.
 *
 * Prefer this over the individual sendOSC_* functions each frame to reduce
 * four blocking UDP round-trips to one.
 *
 * @param udp  Initialised WiFiUDP socket.
 * @param ip   Destination IP address.
 * @param port Destination UDP port.
 */
void flushOSCBundle_WiFi(WiFiUDP& udp, IPAddress& ip, uint16_t port);

/**
 * @brief Populate, send, and clear the MPU message in one WiFi UDP call.
 * @param udp    Initialised WiFiUDP socket.
 * @param ip     Destination IP address.
 * @param port   Destination UDP port.
 * @param values Pointer to float array to send.
 * @param count  Number of floats to send.
 */
void sendOSC_MPU(WiFiUDP& udp, IPAddress& ip, uint16_t port, const float* values, uint8_t count);

/**
 * @brief Populate, send, and clear the APDS message in one WiFi UDP call.
 * @param udp    Initialised WiFiUDP socket.
 * @param ip     Destination IP address.
 * @param port   Destination UDP port.
 * @param values Pointer to float array to send.
 * @param count  Number of floats to send.
 */
void sendOSC_APDS(WiFiUDP& udp, IPAddress& ip, uint16_t port, const float* values, uint8_t count);

/**
 * @brief Populate, send, and clear the TOF1 message in one WiFi UDP call.
 * @param udp    Initialised WiFiUDP socket.
 * @param ip     Destination IP address.
 * @param port   Destination UDP port.
 * @param values Pointer to float array to send.
 * @param count  Number of floats to send.
 */
void sendOSC_TOF1(WiFiUDP& udp, IPAddress& ip, uint16_t port, const float* values, uint8_t count);

/**
 * @brief Populate, send, and clear the TOF2 message in one WiFi UDP call.
 * @param udp    Initialised WiFiUDP socket.
 * @param ip     Destination IP address.
 * @param port   Destination UDP port.
 * @param values Pointer to float array to send.
 * @param count  Number of floats to send.
 */
void sendOSC_TOF2(WiFiUDP& udp, IPAddress& ip, uint16_t port, const float* values, uint8_t count);

/**
 * @brief Send a single OSC string message over WiFi UDP.
 *
 * Useful for status messages, boot diagnostics, and error reporting.
 *
 * @param udp  Initialised WiFiUDP socket.
 * @param ip   Destination IP address.
 * @param port Destination UDP port.
 * @param path OSC address pattern (e.g. "/player1/error/").
 * @param text Null-terminated string payload.
 */
void sendOSCString(WiFiUDP& udp, IPAddress& ip, uint16_t port, const char* path, const char* text);

/* -------- Serial OSC send -------- */

/**
 * @brief Pack all four staged sensor messages into one OSC bundle and transmit
 *        as a single SLIP-encoded serial packet.
 *
 * Serial equivalent of flushOSCBundle_WiFi(). All four static messages are
 * emptied after transmission.
 */
void flushOSCBundle_Serial();

/**
 * @brief Populate, send, and clear the MPU message over SLIP serial.
 * @param values Pointer to float array to send.
 * @param count  Number of floats to send.
 */
void sendOSCSerial_MPU(const float* values, uint8_t count);

/**
 * @brief Populate, send, and clear the APDS message over SLIP serial.
 * @param values Pointer to float array to send.
 * @param count  Number of floats to send.
 */
void sendOSCSerial_APDS(const float* values, uint8_t count);

/**
 * @brief Populate, send, and clear the TOF1 message over SLIP serial.
 * @param values Pointer to float array to send.
 * @param count  Number of floats to send.
 */
void sendOSCSerial_TOF1(const float* values, uint8_t count);

/**
 * @brief Populate, send, and clear the TOF2 message over SLIP serial.
 * @param values Pointer to float array to send.
 * @param count  Number of floats to send.
 */
void sendOSCSerial_TOF2(const float* values, uint8_t count);

/**
 * @brief Send a single OSC string message over SLIP serial.
 * @param path OSC address pattern (e.g. "/player1/error/").
 * @param text Null-terminated string payload.
 */
void sendOSCSerial_String(const char* path, const char* text);

#endif // OSC_MANAGEMENT_H