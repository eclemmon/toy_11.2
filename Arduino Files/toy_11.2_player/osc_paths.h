/**
 * @file osc_paths.h
 * @brief OSC address path definitions and stream type enumeration.
 *
 * Defines the StreamType enum identifying each sensor data stream,
 * declares the shared oscPath storage, and exposes the path builder
 * and accessor functions implemented in osc_management.cpp.
 *
 * Typical usage in setup():
 * @code
 *   buildOscPaths(1);           // e.g. sets "/player1/mpu/" for STREAM_MPU
 *   initOSCMessages();          // applies paths to static OSCMessage objects
 * @endcode
 */

#ifndef OSC_PATHS_H
#define OSC_PATHS_H

/**
 * @brief Identifies each sensor data stream and indexes into oscPath[][].
 *
 * STREAM_COUNT is not a real stream — it serves as a sentinel value equal
 * to the total number of streams, used to size arrays and drive loops.
 */
typedef enum {
    STREAM_ERROR, ///< Status and error string messages.
    STREAM_MPU,   ///< MPU6050 IMU (accelerometer + gyroscope).
    STREAM_TOF1,  ///< VL53L4CD Time-of-Flight sensor 1.
    STREAM_TOF2,  ///< VL53L4CD Time-of-Flight sensor 2.
    STREAM_APDS,  ///< APDS9960 colour and proximity sensor.
    STREAM_COUNT  ///< Sentinel — total number of streams, not a real stream.
} StreamType;

/** @brief Maximum length in bytes of a fully-qualified OSC path string. */
#define OSC_PATH_LEN 32

/**
 * @brief Storage for all OSC path strings, indexed by StreamType.
 *
 * Allocated once in osc_management.cpp. Populated by buildOscPaths()
 * and read via getOscPath(). Do not write to this array directly.
 */
extern char oscPath[STREAM_COUNT][OSC_PATH_LEN];

/**
 * @brief Build all OSC paths for a given player and store them in oscPath.
 * @param playerId Player number used as the address prefix (e.g. 1 → "/player1/").
 *                 Pass -1 to use the "/debug/" prefix instead.
 */
void buildOscPaths(int playerId);

/**
 * @brief Return the OSC path string for a given stream.
 * @param stream Stream identifier (e.g. STREAM_MPU).
 * @return Pointer to a null-terminated path string (e.g. "/player1/mpu/").
 *         Valid until the next call to buildOscPaths().
 */
const char* getOscPath(StreamType stream);

#endif // OSC_PATHS_H