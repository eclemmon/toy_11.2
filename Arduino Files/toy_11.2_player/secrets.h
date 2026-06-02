/**
 * @file secrets.h
 * @brief Per-device configuration and calibration constants.
 *
 * This file must be filled in before flashing. It is excluded from version
 * control — never commit populated values to a shared repository.
 *
 * Three categories of values need to be set:
 *   1. Network credentials and routing (SSID, password, IP, port).
 *   2. Device identity and mode flags (player number, debug/serial mode).
 *   3. MPU6050 accelerometer calibration (per-axis min/max from a calibration pass).
 *
 * @note WiFi must be a 2.4 GHz network. 5 GHz networks are not supported by
 *       the WiFiS3 module.
 * @note For accelerometer calibration procedure, see the project README.
 */

#ifndef SECRETS_H
#define SECRETS_H

/* -------- Network -------- */

/** @brief SSID of the target WiFi network. Must be 2.4 GHz. */
#define SECRET_SSID ""

/** @brief WPA/WPA2 password for the target WiFi network. */
#define SECRET_PASS ""

/**
 * @brief Destination IP address of the host machine running the OSC receiver.
 *
 * A static IP reservation for the host is strongly recommended to prevent
 * this value becoming stale after a DHCP lease renewal. See the project
 * README for router configuration instructions.
 */
#define DESTINATION_IP ""

/**
 * @brief UDP port used for OSC transmission.
 *
 * Must match the port configured in the OSC receiver on the host machine
 * (e.g. the Max/MSP UDP receive object).
 */
#define LOCALPORT 8000

/* -------- Device identity -------- */

/**
 * @brief Player number used to construct OSC address prefixes.
 *
 * Valid values:
 *   - @p -1  : debug mode prefix ("/debug/")
 *   - @p 1+  : player prefix ("/player1/", "/player2/", etc.)
 */
#define PLAYER_NO 1

/* -------- Mode flags -------- */

/**
 * @brief Enable verbose Serial debug output each loop iteration.
 *
 * When @p true, raw sensor values are printed to Serial each frame.
 * Disable in production to reduce loop overhead.
 */
#define DEBUG_MODE false

/**
 * @brief Select SLIP serial as the OSC transport instead of WiFi UDP.
 *
 * When @p true, OSC bundles are sent over SLIP-encoded USB Serial.
 * When @p false, OSC bundles are sent over WiFi UDP to DESTINATION_IP.
 */
#define SERIAL_MODE false

/* -------- TCA9548A I2C Multiplexer Channel Assignments -------- */

/** @brief TCA9548A channel the MPU6050 IMU is connected to (0–7). */
#define MPU6050_TCA_ADDR 4

/** @brief TCA9548A channel the APDS9960 colour sensor is connected to (0–7). */
#define APDS_TCA_ADDR 5

/** @brief TCA9548A channel Time-of-Flight sensor 1 is connected to (0–7). */
#define TOF1_TCA_ADDR 6

/** @brief TCA9548A channel Time-of-Flight sensor 2 is connected to (0–7). */
#define TOF2_TCA_ADDR 7

/* -------- MPU6050 Accelerometer Calibration -------- */
/*
 * Per-axis min/max values recorded during a full-rotation calibration pass.
 * Used in the main loop to compute per-axis offsets and scale factors that
 * normalise accelerometer readings to the [-1, 1] range.
 *
 * To recalibrate: rotate the device to all sides while
 * logging raw Ax/Ay/Az values, then update the min/max below with the
 * observed extremes. See the project README for the full procedure.
 */

#define X_MAX  1.066  ///< Maximum observed raw X acceleration (g).
#define X_MIN -0.941  ///< Minimum observed raw X acceleration (g).
#define Y_MAX  0.991  ///< Maximum observed raw Y acceleration (g).
#define Y_MIN -1.001  ///< Minimum observed raw Y acceleration (g).
#define Z_MAX  0.816  ///< Maximum observed raw Z acceleration (g).
#define Z_MIN -1.238  ///< Minimum observed raw Z acceleration (g).

#endif // SECRETS_H