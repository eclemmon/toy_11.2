/* GLOBAL VARS */
#define SECRET_SSID "" // WiFi SSID - Must be a 2.4GHz bandwidth channel!
#define SECRET_PASS "" // WiFi password
#define PLAYER_NO 6 // -1 is debug player, 1 is player1, 2 is player2, etc.
#define LOCALPORT 8000 // Some local port (make sure it's the same on Max in the host machine)
#define DESTINATION_IP "" // Target Computer Destination. See documentation for setting static IP address reservation for host computer
#define MPU6050_TCA_ADDR 4
#define APDS_TCA_ADDR 5
#define TOF1_TCA_ADDR 6
#define TOF2_TCA_ADDR 7
#define DEBUG_MODE true // Debug mode sends 
#define SERIAL_MODE false

/* MPU6050 Accelerometer Offset & Scaling Adjustments */
#define X_MAX 1.066;
#define X_MIN -.941;
#define Y_MAX .991;
#define Y_MIN -1.001;
#define Z_MAX .816;
#define Z_MIN -1.238;