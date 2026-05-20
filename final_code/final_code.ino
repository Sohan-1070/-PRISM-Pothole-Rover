#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiUdp.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "soc/soc.h"           
#include "soc/rtc_cntl_reg.h"  
#include <mbedtls/aes.h>
#include <base64.h>

// ==========================================
// 1. CYBERSECURITY CONFIGURATION
// ==========================================
const char* SECRET_KEY = "PrismSecureKey12"; // 16 bytes
const char* SECRET_IV  = "PrismInitVector1"; // 16 bytes
const String STREAM_TOKEN = "PRISM_SECURE_789";

// ==========================================
// 2. HARDWARE CONFIGURATION
// ==========================================
const char* ssid = "Sohan ASUS";       
const char* password = "Sohan321"; 

// Motor Pins
#define IN1 13
#define IN2 12
#define IN3 2
#define IN4 4        

// --- CORRECTED HARDWARE PINS ---
#define IR_PIN 3       
#define BUZZER_PIN 1   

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

// --- DECRYPTION ENGINE ---
String decryptCommand(char* input) {
    int inputLen = strlen(input);
    String decoded = base64::decode(input);
    int decodedLen = decoded.length();
    
    unsigned char output[64];
    memset(output, 0, 64);

    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    mbedtls_aes_setkey_dec(&aes, (const unsigned char*)SECRET_KEY, 128);
    
    unsigned char iv[16];
    memcpy(iv, SECRET_IV, 16);

    mbedtls_aes_crypt_cbc(&aes, MBEDTLS_AES_DECRYPT, decodedLen, iv, (const unsigned char*)decoded.c_str(), output);
    mbedtls_aes_free(&aes);

    // Remove padding (very basic)
    String result = "";
    for(int i=0; i<64; i++) {
        if(output[i] >= 32 && output[i] <= 126) {
            result += (char)output[i];
        }
    }
    return result;
}

// --- HELPER FUNCTION FOR LCD ---
void updateLCD(String msg) {
  while(msg.length() < 16) {
    msg += " "; 
  }
  lcd.setCursor(0, 1); 
  lcd.print(msg);
}

// ==========================================
// 3. SETUP
// ==========================================
void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); 
  
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);

  pinMode(IR_PIN, INPUT);

  Wire.begin(14, 15);
  
  lcd.init();
  lcd.backlight();
  
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("SECURE BOOT...");
  delay(1000);
  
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
  lcd.print("AES-128 READY"); 
  updateLCD("Status: SECURE"); 

  server.begin();
  udp.begin(localPort);

  Serial.end();                  
  pinMode(BUZZER_PIN, OUTPUT);   
  digitalWrite(BUZZER_PIN, LOW); 
}

// ==========================================
// 4. THE COMMAND LISTENER
// ==========================================
void handleUDP() {
  if (millis() - lastBatteryUpdate > 3000) {
    lastBatteryUpdate = millis();
    Wire.requestFrom(9, 1); 
    lcd.setCursor(0, 0); 
    if (Wire.available()) {
      int currentBattery = Wire.read(); 
      lcd.print("Bat: "); lcd.print(currentBattery); lcd.print("%          "); 
    } else {
      lcd.print("Bat: Full    "); 
    }
  }
  
  int packetSize = udp.parsePacket();
  if (packetSize) {
    int len = udp.read(packetBuffer, 255);
    if (len > 0) packetBuffer[len] = 0; 
    
    // --- CYBERSECURITY: DECRYPT PACKET ---
    String cmd = decryptCommand(packetBuffer);

    if (cmd.indexOf("FWD") >= 0) {
      digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
      digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
      updateLCD("SECURE: FWD");
    } 
    else if (cmd.indexOf("REV") >= 0) {
      digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
      digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
      updateLCD("SECURE: REV");
    }
    else if (cmd.indexOf("LFT") >= 0) {
      digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
      digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
      updateLCD("SECURE: LFT");
    }
    else if (cmd.indexOf("RGT") >= 0) {
      digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
      digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
      updateLCD("SECURE: RGT");
    }
    else if (cmd.indexOf("STP") >= 0) {
      digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
      digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
      updateLCD("Status: STOPPED");
    }
    else if (cmd.indexOf("BEEP") >= 0) {
      digitalWrite(BUZZER_PIN, HIGH);
      updateLCD("ALARM: HAZARD"); 
      delay(150); 
      digitalWrite(BUZZER_PIN, LOW);
    }
  }
}

// ==========================================
// 5. MAIN LOOP
// ==========================================
void loop() {
  handleUDP(); 

  WiFiClient client = server.available();
  if (client) {
    String currentLine = "";
    bool authenticated = false;
    
    while (client.connected()) {
      if (client.available()) {
        char c = client.read();
        if (c == '\n') {
          if (currentLine.length() == 0) {
            if (authenticated) {
              client.println("HTTP/1.1 200 OK");
              client.println("Content-Type: multipart/x-mixed-replace; boundary=frame");
              client.println();
              
              while(client.connected()) {
                handleUDP(); 
                camera_fb_t * fb = esp_camera_fb_get();
                if(fb) {
                  client.printf("--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", fb->len);
                  client.write(fb->buf, fb->len);
                  client.println();
                  esp_camera_fb_return(fb);
                }
              }
            } else {
              client.println("HTTP/1.1 403 Forbidden");
              client.println("Content-Type: text/plain");
              client.println();
              client.println("Unauthorized: Secure Stream Access Denied.");
            }
            break;
          } else {
            // Check for the token in the GET request
            if (currentLine.indexOf("GET /stream?token=" + STREAM_TOKEN) >= 0) {
              authenticated = true;
            }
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