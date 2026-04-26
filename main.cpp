#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h> 
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h> 
#include <OneWire.h>
#include <DallasTemperature.h>
#include <WiFi.h>
#include <ESP_Mail_Client.h> 
#include <time.h> 

// --- STREFA KONFIGURACJI ---

#define WIFI_SSID xxxx
#define WIFI_PASSWORD xxxx

#define SMTP_HOST "smtp.gmail.com"
#define SMTP_PORT 465

#define AUTHOR_EMAIL "megamagnus360@gmail.com"      
#define AUTHOR_PASSWORD "piig gxsq ldhm zcge"     
#define RECIPIENT_EMAIL "megamagnus360@gmail.com"   

// ==========================================

// PINY
#define LED_R_PIN 14
#define LED_G_PIN 27
#define LED_B_PIN 26
#define BUZZER_PIN 25
#define ONE_WIRE_BUS 4
#define LDR_PIN 34

// LIMITY 
const float TEMP_MIN = 20.0;
const float TEMP_MAX = 26.0;
const unsigned long ALARM_COOLDOWN = 120000; //alarm żeby nie otrzymywać maili ciągle

// OBIEKTY 
Adafruit_SH1106G display = Adafruit_SH1106G(128, 64, &Wire, -1);
Adafruit_BME280 bme; 
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

SMTPSession smtp;

bool bmeOk = false;
unsigned long lastAlarmSent = 0;

void smtpCallback(SMTP_Status status);

void sendEmailAlarm(String alarmText, float tAir, float hAir, float tWater, int light) {
  
  smtp.debug(1); 

  ESP_Mail_Session session;
  session.server.host_name = SMTP_HOST;
  session.server.port = SMTP_PORT;
  session.login.email = AUTHOR_EMAIL;
  session.login.password = AUTHOR_PASSWORD;
  session.login.user_domain = "";

  SMTP_Message message;
  message.sender.name = "Terrarium Monitor";
  message.sender.email = AUTHOR_EMAIL;
  message.subject = "ALARM Z TERRARIUM!";
  message.addRecipient("Wlasciciel", RECIPIENT_EMAIL);
  
  // Bezpieczne budowanie treści maila
  String body = "Wykryto problem w terrarium!\n\n";
  body += "Powod: ";
  body += alarmText;
  body += "\n--------------------------\n";
  body += "Aktualne odczyty:\n";
  
  body += "Powietrze: "; body += String(tAir); body += " C\n";
  body += "Wilgotnosc: "; body += String(hAir); body += " %\n";
  body += "Woda: "; body += String(tWater); body += " C\n";
  body += "Swiatlo: "; body += String(light); body += " %\n";
  
  message.text.content = body.c_str();

  Serial.println("--- Próba wysłania e-maila ---");

  if (!smtp.connect(&session)) return;

  if (!MailClient.sendMail(&smtp, &message)) {
    Serial.print("Błąd wysyłania: ");
    Serial.println(smtp.errorReason());
  }
  
  // Zamykamy sesję, żeby nie blokować pamięci
  smtp.closeSession();
}

void smtpCallback(SMTP_Status status) {
  Serial.println(status.info());
  if (status.success()) {
    Serial.println("----------------");
    Serial.println("E-mail wysłany pomyślnie!");
    Serial.println("----------------");
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000); 

  pinMode(LED_R_PIN, OUTPUT);
  pinMode(LED_G_PIN, OUTPUT);
  pinMode(LED_B_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LDR_PIN, INPUT);
  
  digitalWrite(BUZZER_PIN, HIGH); delay(50); digitalWrite(BUZZER_PIN, LOW);

  if(!display.begin(0x3C, true)) { Serial.println("OLED Error"); }
  
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(0, 20);
  display.println("Lacze z WiFi...");
  display.display();

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  display.clearDisplay();
  display.println("WiFi OK!");
  display.display();
  Serial.println("\nWiFi Connected!");

  // Pobranie czasu dla poprawnych dat w mailach
  configTime(3600, 3600, "pool.ntp.org", "time.nist.gov");

  smtp.callback(smtpCallback);

  sensors.begin(); 
  
  // Fix na startowy błąd 85 stopni DS18B20
  sensors.requestTemperatures(); delay(100);
  sensors.requestTemperatures(); delay(100);

  if (!bme.begin(0x76)) bmeOk = false; else bmeOk = true;
}

void loop() {
  float tempAir = 0, humAir = 0, pressAir = 0, tempWater = 0;
  
  if (bmeOk) {
    tempAir = bme.readTemperature();
    humAir = bme.readHumidity();
    pressAir = bme.readPressure() / 100.0F;
    if (isnan(tempAir)) tempAir = 0.0;
  }
  sensors.requestTemperatures(); 
  tempWater = sensors.getTempCByIndex(0);
  
  // Filtr błędów sondy
  if(tempWater == -127.00 || tempWater == 85.00) tempWater = 0.0; 

  int ldrRaw = analogRead(LDR_PIN);
  int lightPercent = constrain(map(ldrRaw, 0, 4095, 0, 100), 0, 100);

  bool alarmActive = false;
  String alarmText = "";
  
  if (bmeOk && tempAir != 0.0) {
    if (tempAir > TEMP_MAX) { 
      alarmActive = true; 
      alarmText = "ZA GORACO (POW)! "; alarmText += tempAir; alarmText += "C";
    }
    else if (tempAir < TEMP_MIN) { 
      alarmActive = true; 
      alarmText = "ZA ZIMNO (POW)! "; alarmText += tempAir; alarmText += "C";
    }
  }
  if (tempWater != 0.0) {
    if (tempWater > TEMP_MAX) { 
      alarmActive = true; 
      alarmText = "ZA GORACO (WODA)! "; alarmText += tempWater; alarmText += "C";
    }
    else if (tempWater < TEMP_MIN) { 
      alarmActive = true; 
      alarmText = "ZA ZIMNO (WODA)! "; alarmText += tempWater; alarmText += "C";
    }
  }

  // Wysłanie maila (po odczekaniu 10s od startu + cooldown)
  if (alarmActive) {
     unsigned long currentMillis = millis();
     if (millis() > 10000 && (currentMillis - lastAlarmSent > ALARM_COOLDOWN || lastAlarmSent == 0)) {
         sendEmailAlarm(alarmText, tempAir, humAir, tempWater, lightPercent);
         lastAlarmSent = currentMillis;
     }
  }

  if (alarmActive) {
    digitalWrite(LED_R_PIN, HIGH); digitalWrite(LED_G_PIN, LOW);
    digitalWrite(BUZZER_PIN, HIGH); delay(50); digitalWrite(BUZZER_PIN, LOW); 
  } else {
    digitalWrite(LED_R_PIN, LOW); digitalWrite(LED_G_PIN, HIGH); digitalWrite(BUZZER_PIN, LOW);
  }

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.drawLine(64, 0, 64, 52, SH110X_WHITE);

  // LEWA
  display.setTextSize(1); display.setCursor(2, 0); display.print("POWIETRZE"); 
  display.setTextSize(2); display.setCursor(2, 10); display.print(tempAir, 1);
  display.setTextSize(1); display.setCursor(52, 10); display.print("C");
  display.setCursor(2, 28); display.print("H: "); display.print(humAir, 0); display.print("%");
  display.setCursor(2, 40); display.print("P: "); display.print(pressAir, 0); 

  // PRAWA
  display.setCursor(70, 0); display.print("WODA");      
  display.setTextSize(2); display.setCursor(70, 10); display.print(tempWater, 1);
  display.setTextSize(1); display.setCursor(120, 10); display.print("C");

  // DÓŁ
  display.fillRect(0, 53, 128, 11, SH110X_WHITE);
  display.setTextColor(SH110X_BLACK, SH110X_WHITE);
  display.setCursor(2, 55);

  if (alarmActive) {
     if ((millis() / 500) % 2 == 0) {
       display.print("ALARM: "); display.print(alarmText);
    } else {
       display.print(" ! EMAIL WYSLANY !");
    }
  } else {
    display.print("SWIATLO: "); 
    display.print(lightPercent); 
    display.print("% ");
    if (lightPercent < 15) display.print("[NOC]");
    else display.print("[DZIEN]");
  }

  display.display();
}