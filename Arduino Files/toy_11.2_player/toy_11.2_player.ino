/**
 * @file main.cpp
 * @brief Top-level firmware entry point for TOY 11.2.1.
 *
 * Initialises and polls four sensors over I2C via a TCA9548A multiplexer:
 *   - MPU6050 IMU (accelerometer + gyroscope)
 *   - APDS9960 colour/proximity sensor
 *   - VL53L4CD Time-of-Flight sensor 1
 *   - VL53L4CD Time-of-Flight sensor 2
 *
 * Sensor data is fused and transmitted as OSC bundles at 100 Hz over either
 * WiFi UDP or SLIP-encoded USB Serial, selected at compile time via
 * @p SERIAL_MODE.
 *
 * @note Calibration constants (X_MAX, X_MIN, etc.) and network credentials
 *       are injected from secrets.h and osc_paths.h at compile time.
 */

/* Includes ------------------------------------------------------------------*/
#include <Arduino.h>
#include <WiFiS3.h>
#include "secrets.h"
#include <OSCMessage.h>
#include <OSCBoards.h>
#include <vl53l4cd_class.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <Adafruit_APDS9960.h>
#include "osc_paths.h"
#include <SLIPEncodedSerial.h>
#include "osc_management.h"

/* Globals ------------------------------------------------------------------*/

// ---- Communication ----

/** @brief I2C bus used for all sensors (Wire1 = second hardware I2C port). */
#define DEV_I2C Wire1

/** @brief I2C address of the TCA9548A multiplexer. */
#define TCAADDR 0x70

// ---- WiFi / UDP ----

char ssid[] = SECRET_SSID; ///< Network SSID, injected from secrets.h.
char pass[] = SECRET_PASS; ///< Network password, injected from secrets.h.
int playerNo = PLAYER_NO;  ///< Player number used to build OSC address prefix.
WiFiUDP Udp;               ///< UDP socket for OSC transmission.
IPAddress IP;              ///< Resolved destination IP address.
int status = WL_NO_MODULE; ///< WiFi connection status; initialised to no-module sentinel.

// ---- MPU6050 IMU ----

/** @brief Adafruit MPU6050 driver instance. */
Adafruit_MPU6050 mpu;

/** @brief TCA9548A channel the MPU6050 is wired to. */
int mpu_TCA_ADDR = MPU6050_TCA_ADDR;

/** @brief Sensor event containers populated by mpu.getEvent(). */
sensors_event_t a, rot, temp;

/** @brief Normalised accelerometer readings (g). */
float Ax, Ay, Az;

/** @brief Calibrated gyroscope readings (rad/s, offset-corrected). */
float Gx, Gy, Gz;

/** @brief Gyroscope-integrated roll and pitch angles (degrees). */
float rollG = 0, pitchG = 0;

/** @brief Gyroscope-integrated yaw angle (degrees). */
float yawG = 0;

/**
 * @brief Intermediate variables for the complementary filter.
 *
 * Raw accelerometer angles (rollRaw, pitchRaw) are blended with
 * gyro-integrated deltas (deltaRoll, deltaPitch) to produce
 * drift-corrected estimates (rollComp, pitchComp).
 */
float AxRaw, AyRaw, AzRaw, rollRaw, pitchRaw, pitchComp, rollComp, yawComp;

// ---- Accelerometer Calibration ----
// Min/max values measured during a full-rotation calibration pass.
// Used to correct for hard-iron offset and axis scale error.

float xMax = X_MAX; ///< Max raw X acceleration reading from calibration.
float xMin = X_MIN; ///< Min raw X acceleration reading from calibration.
float yMax = Y_MAX; ///< Max raw Y acceleration reading from calibration.
float yMin = Y_MIN; ///< Min raw Y acceleration reading from calibration.
float zMax = Z_MAX; ///< Max raw Z acceleration reading from calibration.
float zMin = Z_MIN; ///< Min raw Z acceleration reading from calibration.

/** @brief Per-axis offsets (midpoint of min/max range). */
float xOffset = (xMax + xMin) / 2;
float yOffset = (yMax + yMin) / 2;
float zOffset = (zMax + zMin) / 2;

/** @brief Per-axis scale factors to normalise readings to [-1, 1]. */
float xScale = 2 / (xMax - xMin);
float yScale = 2 / (yMax - yMin);
float zScale = 2 / (zMax - zMin);

/** @brief Single-frame angle deltas from gyro integration (degrees). */
float deltaRoll = 0, deltaPitch = 0, deltaYaw = 0;

// ---- Gyroscope Calibration ----

/** @brief Static bias offsets measured during gyro calibration at startup. */
float gXOffset, gYOffset, gZOffset;

/** @brief Timestamp of the previous loop iteration (ms), used to compute dt. */
int tStart = millis();

// ---- APDS9960 Colour Sensor ----

/** @brief Adafruit APDS9960 driver instance. */
Adafruit_APDS9960 apds;

/** @brief TCA9548A channel the APDS9960 is wired to. */
int apds_TCA_ADDR = APDS_TCA_ADDR;

/** @brief Raw RGBC colour channel readings from the APDS9960. */
uint16_t r, g, b, c;

// ---- VL53L4CD Time-of-Flight Sensors ----

/** @brief Driver instance for TOF sensor 1. */
VL53L4CD sensor_vl53l4cd_sat_1(&DEV_I2C, 0);

/** @brief TCA9548A channel TOF sensor 1 is wired to. */
int tof1_TCA_ADDR = TOF1_TCA_ADDR;

/** @brief EMA smoothing factor for TOF1 (0–1; higher = more smoothing). */
float tof1Alpha = 0.9;

/** @brief Current exponential moving average distance reading for TOF1 (mm). */
int tof1FilteredValue = 0;

/** @brief Driver instance for TOF sensor 2. */
VL53L4CD sensor_vl53l4cd_sat_2(&DEV_I2C, 0);

/** @brief TCA9548A channel TOF sensor 2 is wired to. */
int tof2_TCA_ADDR = TOF2_TCA_ADDR;

/** @brief EMA smoothing factor for TOF2 (0–1; higher = more smoothing). */
float tof2Alpha = 0.9;

/** @brief Current exponential moving average distance reading for TOF2 (mm). */
int tof2FilteredValue = 0;

/** @brief Last ranging result structs for TOF1 and TOF2. */
VL53L4CD_Result_t results1, results2;

/** @brief Ranging status codes returned by VL53L4CD_CheckForDataReady(). */
uint8_t status1, status2;

/* Setup ------------------------------------------------------------------*/

/**
 * @brief One-time hardware and software initialisation.
 *
 * Execution order:
 *   1. I2C bus and Serial port startup.
 *   2. OSC path construction and message initialisation.
 *   3. WiFi boot and UDP socket open.
 *   4. MPU6050 init, configuration, and gyro calibration.
 *   5. APDS9960 init and colour mode enable.
 *   6. VL53L4CD TOF1 and TOF2 init and ranging start.
 *
 * Status strings are sent as OSC error messages to the destination IP
 * throughout so the host can follow boot progress without a serial monitor.
 */
void setup() {
  DEV_I2C.begin();
  Serial.begin(115200);
  DEV_I2C.setClock(400000);
  DEV_I2C.setWireTimeout(3000, true);

  buildOscPaths(PLAYER_NO);
  initOSCMessages();

  while (!Serial) {
    delay(20);
  }

  initOSCSerial(115200);
  IP.fromString(DESTINATION_IP);

  Udp = bootWiFi(status, SECRET_SSID, SECRET_PASS, Udp, LOCALPORT);

  OSCMessage error_msg(getOscPath(STREAM_ERROR));

  // ---- MPU6050 ----
  tcaselect(mpu_TCA_ADDR);
  delay(10);
  if (!mpu.begin(MPU6050_I2CADDR_DEFAULT, &DEV_I2C)) {
    sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "Failed to find MPU6050 chip");
    while (1) { delay(10); }
  } else {
    sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "MPU6050 Found!");
  }

  mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
  mpu.setGyroRange(MPU6050_RANGE_2000_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "MPU6050 Booted!");
  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "Callibrating Gyro, keep the gyro stationary");

  calibrateGyro();

  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "Gyro callibrated");

  // ---- APDS9960 ----
  tcaselect(apds_TCA_ADDR);
  delay(10);
  if (!apds.begin(5, APDS9960_AGAIN_4X, APDS9960_ADDRESS, &DEV_I2C)) {
    sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "Failed to initialize APDS!");
  } else {
    sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "APDS initialized!");
  }

  apds.setADCIntegrationTime(10);
  apds.enableColor(true);

  // ---- TOF Sensor 1 ----
  tcaselect(tof1_TCA_ADDR);
  delay(10);
  sensor_vl53l4cd_sat_1.begin();
  sensor_vl53l4cd_sat_1.VL53L4CD_Off();
  sensor_vl53l4cd_sat_1.InitSensor();
  sensor_vl53l4cd_sat_1.VL53L4CD_SetRangeTiming(5, 0);
  sensor_vl53l4cd_sat_1.VL53L4CD_StartRanging();

  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "TOF Sensor 1 initialized!");

  // ---- TOF Sensor 2 ----
  tcaselect(tof2_TCA_ADDR);
  delay(10);
  sensor_vl53l4cd_sat_2.begin();
  sensor_vl53l4cd_sat_2.VL53L4CD_Off();
  sensor_vl53l4cd_sat_2.InitSensor();
  sensor_vl53l4cd_sat_2.VL53L4CD_SetRangeTiming(5, 0);
  sensor_vl53l4cd_sat_2.VL53L4CD_StartRanging();

  sendOSCString(Udp, IP, LOCALPORT, getOscPath(STREAM_ERROR), "TOF Sensor 2 initialized!");

  delay(100);
}

/* Main Loop ------------------------------------------------------------------*/

/**
 * @brief Main sensor poll and OSC transmit loop.
 *
 * Every iteration:
 *   - Reads MPU6050 and applies calibration, gyro integration, and a
 *     complementary filter to produce stable roll/pitch estimates.
 *   - Reads APDS9960 RGBC channels.
 *   - Polls TOF1 and TOF2 non-blocking; applies EMA filtering on new readings.
 *     Resets a sensor if its status indicates a fault.
 *
 * OSC transmission is rate-limited to 100 Hz (every 10 ms). All four sensor
 * payloads are packed into a single OSC bundle and sent via WiFi UDP or
 * SLIP serial depending on the @p SERIAL_MODE compile flag.
 *
 * @note Loop timing is printed to Serial each iteration for latency profiling.
 *       Remove or guard with DEBUG_MODE in production builds.
 */
void loop() {

  // ---- Timing ----
  unsigned long now = millis();
  static unsigned long lastOscSend = 0;
  static unsigned long lastLoop = 0;
  if (DEBUG_MODE) { Serial.print("Loop Time in ms: "); Serial.println(now - lastLoop); }
  lastLoop = now;

  // ---- MPU6050 ----
  tcaselect(mpu_TCA_ADDR);
  mpu.getEvent(&a, &rot, &temp);

  // Convert raw acceleration from m/s² to g
  Ax = a.acceleration.x / 9.81;
  Ay = a.acceleration.y / 9.81;
  Az = a.acceleration.z / 9.81;

  // Remove gyro bias
  Gx = rot.gyro.x - gXOffset;
  Gy = rot.gyro.y - gYOffset;
  Gz = rot.gyro.z - gZOffset;

  // Integrate gyro to get angle deltas (rad/s → degrees)
  float dt = (now - tStart) / 1000.0;
  tStart = now;

  rollG  += dt * Gy * (180.0 / M_PI);
  pitchG += dt * Gx * (180.0 / M_PI);
  yawG   += dt * Gz * (180.0 / M_PI);

  deltaRoll  = dt * Gy * (180.0 / M_PI);
  deltaPitch = dt * Gx * (180.0 / M_PI);

  // Apply accelerometer calibration (offset + scale to [-1, 1])
  Ax = xScale * (Ax - xOffset);
  Ay = yScale * (Ay - yOffset);
  Az = zScale * (Az - zOffset);

  // Derive tilt angles from calibrated accelerometer
  pitchRaw = atan2(Ay, sqrt(Az * Az + Ax * Ax)) * (180.0 / M_PI);
  rollRaw  = atan2(Ax, sqrt(Az * Az + Ay * Ay)) * (180.0 / M_PI);

  // Complementary filter: 25% accelerometer, 75% gyro integration
  rollComp  = 0.25 * rollRaw  + 0.75 * (rollComp  + deltaRoll);
  pitchComp = 0.25 * pitchRaw + 0.75 * (pitchComp + deltaPitch);

  if (DEBUG_MODE) {
    Serial.print("accel: "); Serial.println(a.acceleration.x);
    Serial.print("rotation: "); Serial.println(rot.gyro.x);
  }

  // ---- APDS9960 ----
  tcaselect(apds_TCA_ADDR);
  apds.getColorData(&r, &g, &b, &c);

  if (DEBUG_MODE) { Serial.print("clear: "); Serial.println(c); }

  // ---- TOF1 (non-blocking poll) ----
  tcaselect(tof1_TCA_ADDR);
  uint8_t NewDataReady = 0;
  status1 = sensor_vl53l4cd_sat_1.VL53L4CD_CheckForDataReady(&NewDataReady);

  if (status1 != 0) {
    // Sensor fault — cycle ranging to recover
    sensor_vl53l4cd_sat_1.VL53L4CD_StopRanging();
    delay(2);
    sensor_vl53l4cd_sat_1.VL53L4CD_StartRanging();
  } else if (NewDataReady) {
    sensor_vl53l4cd_sat_1.VL53L4CD_ClearInterrupt();
    sensor_vl53l4cd_sat_1.VL53L4CD_GetResult(&results1);
    // EMA filter: tof1Alpha controls smoothing (higher = more lag, less noise)
    tof1FilteredValue = tof1Alpha * results1.distance_mm + (1 - tof1Alpha) * tof1FilteredValue;
  }

  if (DEBUG_MODE) { Serial.print("tof1: "); Serial.println(tof1FilteredValue); }

  // ---- TOF2 (non-blocking poll) ----
  tcaselect(tof2_TCA_ADDR);
  NewDataReady = 0;
  status2 = sensor_vl53l4cd_sat_2.VL53L4CD_CheckForDataReady(&NewDataReady);

  if (status2 != 0) {
    // Sensor fault — cycle ranging to recover
    sensor_vl53l4cd_sat_2.VL53L4CD_StopRanging();
    delay(2);
    sensor_vl53l4cd_sat_2.VL53L4CD_StartRanging();
  } else if (NewDataReady) {
    sensor_vl53l4cd_sat_2.VL53L4CD_ClearInterrupt();
    sensor_vl53l4cd_sat_2.VL53L4CD_GetResult(&results2);
    tof2FilteredValue = tof2Alpha * results2.distance_mm + (1 - tof2Alpha) * tof2FilteredValue;
  }

  if (DEBUG_MODE) { Serial.print("tof2: "); Serial.println(tof2FilteredValue); }

  // ---- OSC transmit at 100 Hz ----
  if (now - lastOscSend >= 10) {
    lastOscSend = now;

    // Pack sensor readings into flat float arrays for OSC serialisation
    float mpuVals[]  = {Ax, Ay, Az, rollComp, pitchComp, Gx, Gy, Gz};
    float apdsVals[] = {(float)r, (float)g, (float)b, (float)c};
    float tof1Vals[] = {(float)results1.range_status, (float)tof1FilteredValue};
    float tof2Vals[] = {(float)results2.range_status, (float)tof2FilteredValue};

    addOSC_MPU(mpuVals, 8);
    addOSC_APDS(apdsVals, 4);
    addOSC_TOF1(tof1Vals, 2);
    addOSC_TOF2(tof2Vals, 2);

    if (SERIAL_MODE) {
      flushOSCBundle_Serial();
    } else {
      flushOSCBundle_WiFi(Udp, IP, LOCALPORT);
    }
  }
}