#include "Arduino.h"
#include <WiFi.h>
#include <NetworkClient.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <U8x8lib.h>
//#include <heltec.h>

#include <esp_task_wdt.h>

// Time (in milliseconds) before watchdog triggers reset
#define WDT_TIMEOUT_MS 300000

const char *ssid = "sew";
const char *password = "1Sgdttsa";
const char *page = "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"UTF-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\"><title>Heat pump status</title></head><body style=\"font-size: 3em;\">Voltage: %d</body></html>";

// the OLED used
U8X8_SSD1306_128X64_NONAME_SW_I2C u8x8(/* clock=*/ 15, /* data=*/ 4, /* reset=*/ 16);


WebServer server(80);

const int led = 13;

const int voltPin = 34;
char vString[1023];
char display[64];

int getVoltage()
{
  int v = analogRead(voltPin);
  sprintf(vString, page, v);
  sprintf(display, "Voltage: %d", v);
  u8x8.drawString(0, 20, display);
  return v;
}

void handleRoot() 
{
  digitalWrite(led, 1);
  getVoltage();
  server.send(200, "text/html", vString);
  digitalWrite(led, 0);
}

void handleNotFound() 
{
  digitalWrite(led, 1);
  String message = "File Not Found\n\n";
  message += "URI: ";
  message += server.uri();
  message += "\nMethod: ";
  message += (server.method() == HTTP_GET) ? "GET" : "POST";
  message += "\nArguments: ";
  message += server.args();
  message += "\n";
  for (uint8_t i = 0; i < server.args(); i++) {
    message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
  }
  server.send(404, "text/plain", message);
  digitalWrite(led, 0);
}

void setup(void) 
{
  Serial.begin(115200);

  Serial.println("\nWaiting 2 seconds.");
  delay(2000);
  Serial.flush();
  
  pinMode(led, OUTPUT);
  digitalWrite(led, 0);
  
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);


  u8x8.begin();
  //u8x8.setFont(u8x8_font_chroma48medium8_r);
  u8x8.setFont(u8x8_font_8x13B_1x2_f);

  // Wait for connection
  while (WiFi.status() != WL_CONNECTED) 
  {
    esp_task_wdt_reset();
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("Connected to ");
  Serial.println(ssid);
  Serial.print("IP address: ");
  IPAddress ip = WiFi.localIP();
  char currentIP[64];
  sprintf(currentIP, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]); // Convert IP to string
  Serial.println(currentIP);
  Serial.flush();
  u8x8.drawString(0, 0, currentIP);

  if (MDNS.begin("esp32")) 
  {
    Serial.println("MDNS responder started");
  }
  Serial.flush();
  server.on("/", handleRoot);

  server.on("/inline", []() 
    {
      server.send(200, "text/plain", "this works as well");
    }
  );

  server.onNotFound(handleNotFound);

  server.begin();
  Serial.println("HTTP server started");
  
  Serial.println("Setting up watchdog");
  Serial.flush();
  
   // 1. De-initialize any existing watchdog instance
  //    (Arduino often starts TWDT by default)
  esp_err_t err = esp_task_wdt_deinit();
  if (err == ESP_OK) {
    Serial.println("Default TWDT deinitialized successfully.");
  } else if (err == ESP_ERR_INVALID_STATE) {
    Serial.println("TWDT was not initialized or already deinitialized.");
  } else {
    Serial.printf("Unexpected error deinitializing TWDT: %s\n", esp_err_to_name(err));
  }
  
  // 2. Create and populate the watchdog config struct
  esp_task_wdt_config_t wdt_config;
  wdt_config.timeout_ms = WDT_TIMEOUT_MS; // 5-minute timeout
  wdt_config.trigger_panic = true;        // Reboot when timer elapses
  // 
  // 3. Exclude idle tasks from being monitored.
  //    If you keep them included, they will trigger the WDT if not fed,
  //    and you’ll get an immediate reset / panic in many cases.
  //    Set idle_core_mask to 0 if you don’t want ANY idle tasks monitored.
  //
  //    If you want to monitor them on one or both cores, you’d set the mask
  //    accordingly, e.g. 1 for core 0, 2 for core 1, or 3 for both. But that
  //    means you must feed them or they will trip the watchdog fairly quickly.
  //
  wdt_config.idle_core_mask = 0; // do not watch idle tasks on any core

  // 4. Re-initialize the watchdog with our config
  err = esp_task_wdt_init(&wdt_config);
  if (err == ESP_OK) {
    Serial.println("TWDT initialized successfully with custom config.");
  } else {
    Serial.printf("Failed to init TWDT: %s\n", esp_err_to_name(err));
  }

  // 5. Add the current (Arduino) task to be watched:
  err = esp_task_wdt_add(NULL);
  if (err == ESP_OK) {
    Serial.println("Main loop task added to TWDT.");
  } else {
    Serial.printf("Failed to add main task to TWDT: %s\n", esp_err_to_name(err));
  }
  Serial.flush();
}

void loop(void) 
{
  server.handleClient();
  delay(2);  //allow the cpu to switch to other tasks
}
