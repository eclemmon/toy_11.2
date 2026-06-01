#ifndef OSC_MANAGEMENT_H
#define OSC_MANAGEMENT_H

#include <Arduino.h>
#include <WiFiUdp.h>
#include <OSCMessage.h>

void sendOSC_MPU(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const float* values,
    uint8_t count
);

void addOSC_MPU(
    const float* values, 
    uint8_t count
);

void sendOSC_APDS(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const float* values,
    uint8_t count
);

void addOSC_APDS(
    const float* values, 
    uint8_t count
);

void sendOSC_TOF1(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const float* values,
    uint8_t count
);

void addOSC_TOF1(
    const float* values, 
    uint8_t count
);

void sendOSC_TOF2(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const float* values,
    uint8_t count
);

void addOSC_TOF2(
    const float* values, 
    uint8_t count
);

void sendOSCString(
    WiFiUDP& udp,
    IPAddress& ip,
    uint16_t port,
    const char* path,
    const char* text
);

void addOSC_String(
    const char* path, 
    const char* text
);

/* -------- Transport init -------- */
void initOSCSerial(uint32_t baud);

/* -------- USB Serial OSC -------- */
void sendOSCSerial_MPU(const float* values, uint8_t count);
void sendOSCSerial_APDS(const float* values, uint8_t count);
void sendOSCSerial_TOF1(const float* values, uint8_t count);
void sendOSCSerial_TOF2(const float* values, uint8_t count);
void sendOSCSerial_String(const char* path, const char* text);

/* -------- OSC Bundle -------- */
void beginOSCBundle();
void flushOSCBundle_WiFi(WiFiUDP& udp, IPAddress& ip, uint16_t port);
void flushOSCBundle_Serial();

#endif