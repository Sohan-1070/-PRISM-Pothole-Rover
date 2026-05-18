#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiUdp.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "soc/soc.h"           // Anti-Brownout Library 1
#include "soc/rtc_cntl_reg.h"  // Anti-Brownout Library 2

// ==========================================
// 1. CONFIGURATION
// ==========================================
const char* ssid = "Sohan ASUS";       
const char* password = "Sohan321"; 

// Motor Pins
#define IN1 13
#define IN2 12
#define IN3 2
#define IN4 4        

// --- CORRECTED HARDWARE PINS ---
#define IR_PIN 3       // U0R is Pin 3
#define BUZZER_PIN 1   // U0T is Pin 1

// I2C LCD mapped to SDA 14, SCL 15
LiquidCrystal_I2C lcd(0x27, 16, 2); 
unsigned long lastBatteryUpdate = 0;

WiFiUDP udp;
unsigned int localPort = 4210;
char packetBuffer[255]; 

// Camera Pins
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

WiFiServer server(81); 

// --- HELPER FUNCTION FOR LCD ---
void updateLCD(String msg) {
  while(msg.length() < 16) {
    msg += " "; // Pad with spaces to overwrite old text
  }
  lcd.setCursor(0, 1); 
  lcd.print(msg);
}

// ==========================================
// 2. SETUP
// ==========================================
void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); 
  
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);

  pinMode(IR_PIN, INPUT);

  Wire.begin(14, 15);
  //Wire.setClock(50000); // CRITICAL FIX: Slows down the bus so the Arduino can keep up
  
  lcd.init();
  lcd.backlight();
  
  // ==========================================
  // --- THE I2C RADAR SCANNER ---
  // ==========================================
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Scanning I2C...");
  delay(2000);
  
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Found: ");
  
  int foundCount = 0;
  for(byte address = 1; address < 127; address++ ) {
    Wire.beginTransmission(address);
    byte error = Wire.endTransmission();
    if (error == 0) {
      lcd.print(address, HEX); // Prints the device's hex address
      lcd.print(" ");
      foundCount++;
    }
  }
  
  lcd.setCursor(0, 1);
  if(foundCount == 0) {
     lcd.print("Bus is DEAD");
  } else {
     lcd.print("Total: ");
     lcd.print(foundCount);
  }
  
  delay(6000); // FREEZES the screen for 6 seconds so you can read the results!
  // ==========================================

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM; config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM; config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM; config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM; config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM; config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM; config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM; config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM; config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_VGA; 
  config.jpeg_quality = 12; 
  config.fb_count = 1;
  esp_camera_init(&config);
  
  sensor_t * s = esp_camera_sensor_get();
  s->set_vflip(s, 1);    
  s->set_hmirror(s, 1);  

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); 
  }
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Bat: Fetching..."); 
  updateLCD("Status: READY"); 

  server.begin();
  udp.begin(localPort);

  Serial.end();                  
  pinMode(BUZZER_PIN, OUTPUT);   
  digitalWrite(BUZZER_PIN, LOW); 
}

// ==========================================
// 3. THE COMMAND LISTENER
// ==========================================
void handleUDP() {
  // --- BATTERY CHECK ---
  if (millis() - lastBatteryUpdate > 3000) {
    lastBatteryUpdate = millis();
    
    Wire.requestFrom(9, 1); // Ask Arduino (Device 9) for 1 byte of data
    
    lcd.setCursor(0, 0); // Always point to the top row
    
    if (Wire.available()) {
      int currentBattery = Wire.read(); 
      lcd.print("Bat: ");
      lcd.print(currentBattery);
      lcd.print("%          "); // Extra spaces to wipe out old text
    } else {
      // IF THE ARDUINO DOES NOT ANSWER, PRINT THIS:
      lcd.print("Bat: Full    "); 
    }
  }
  // -----------------------------------------
  
  int packetSize = udp.parsePacket();
  if (packetSize) {
    int len = udp.read(packetBuffer, 255);
    if (len > 0) packetBuffer[len] = 0; 
    String cmd = String(packetBuffer);

    // Motor Commands & LCD Updates
    if (cmd.indexOf("FWD") >= 0) {
      digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
      digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
      updateLCD("Moving: FORWARD");
    } 
    else if (cmd.indexOf("REV") >= 0) {
      digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
      digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
      updateLCD("Moving: REVERSE");
    }
    else if (cmd.indexOf("LFT") >= 0) {
      digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
      digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
      updateLCD("Turning: LEFT");
    }
    else if (cmd.indexOf("RGT") >= 0) {
      digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
      digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
      updateLCD("Turning: RIGHT");
    }
    else if (cmd.indexOf("STP") >= 0) {
      digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
      digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
      updateLCD("Status: STOPPED");
    }
    // Buzzer Command & LCD Update
    else if (cmd.indexOf("BEEP") >= 0) {
      digitalWrite(BUZZER_PIN, HIGH);
      updateLCD("POTHOLE DETECTED"); 
      delay(150); 
      digitalWrite(BUZZER_PIN, LOW);
      updateLCD("Status: READY");
    }
  }
}

// ==========================================
// 4. MAIN LOOP
// ==========================================
void loop() {
  // Read the IR Sensor on U0R (Pin 3)
  int irState = digitalRead(IR_PIN);

  handleUDP(); // Check for commands when idle

  WiFiClient client = server.available();
  if (client) {
    String currentLine = "";
    while (client.connected()) {
      if (client.available()) {
        char c = client.read();
        if (c == '\n') {
          if (currentLine.length() == 0) {
            client.println("HTTP/1.1 200 OK");
            client.println("Content-Type: multipart/x-mixed-replace; boundary=frame");
            client.println();
            
            while(client.connected()) {
              handleUDP(); // Check for commands WHILE streaming video
              
              camera_fb_t * fb = esp_camera_fb_get();
              if(fb) {
                client.printf("--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", fb->len);
                client.write(fb->buf, fb->len);
                client.println();
                esp_camera_fb_return(fb);
              }
            }
            break;
          } else {
            currentLine = "";
          }
        } else if (c != '\r') {
          currentLine += c;
        }
      }
    }
    client.stop();
  }
}